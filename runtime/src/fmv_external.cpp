/* fmv_external.cpp -- enhanced FMV present source (see fmv_external.h).
 *
 * Design (deliberately guest-safe):
 *   - the guest keeps reading the retail STR and decoding it through the real
 *     MDEC, so every completion/timing/trigger stays bit-identical;
 *   - only the presented pixels are replaced, once the guest's SetLoc LBA falls
 *     inside a manifest range;
 *   - the frame clock is the guest's own MDEC colour-decode count plus the
 *     in-frame cycle fraction, so a stalled/loading guest freezes the video
 *     instead of desyncing it;
 *   - no match / no file / no FFmpeg / decode not ready => caller falls back to
 *     the native present for that frame.
 */
#include "fmv_external.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

extern "C" {
#include "mdec.h"
#include "psx_cyc.h"
}

#if defined(PSX_EXTERNAL_FMV)
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libswscale/swscale.h>
}
#endif

namespace {

struct Entry {
    std::string name, file;
    uint32_t lba0 = 0, lba1 = 0;
    int fps = 15, frames = 0, width = 0, height = 0;
    bool bad = false;   /* decoder refused it this session (no retry storm) */
};

struct Frame {
    int idx = -1;
    int w = 0, h = 0;
    std::vector<uint8_t> bgra;
};

/* ---- manifest (tiny fixed-shape parser for our own file) ---------------- */
static std::string find_str(const std::string& obj, const char* key) {
    std::string pat = std::string("\"") + key + "\"";
    size_t p = obj.find(pat);
    if (p == std::string::npos) return {};
    p = obj.find(':', p + pat.size());
    if (p == std::string::npos) return {};
    size_t q = obj.find('"', p + 1);
    if (q == std::string::npos) return {};
    size_t e = obj.find('"', q + 1);
    if (e == std::string::npos) return {};
    return obj.substr(q + 1, e - q - 1);
}
static long find_int(const std::string& obj, const char* key, long def) {
    std::string pat = std::string("\"") + key + "\"";
    size_t p = obj.find(pat);
    if (p == std::string::npos) return def;
    p = obj.find(':', p + pat.size());
    if (p == std::string::npos) return def;
    return std::strtol(obj.c_str() + p + 1, nullptr, 10);
}

static bool load_manifest(const std::string& path, std::vector<Entry>& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::string text((std::istreambuf_iterator<char>(in)),
                     std::istreambuf_iterator<char>());
    size_t p = 0;
    while ((p = text.find('{', p)) != std::string::npos) {
        size_t e = text.find('}', p);
        if (e == std::string::npos) break;
        std::string obj = text.substr(p, e - p + 1);
        p = e + 1;
        Entry en;
        en.file = find_str(obj, "file");
        if (en.file.empty()) continue;   /* header object */
        en.name = find_str(obj, "name");
        en.lba0 = (uint32_t)find_int(obj, "lba0", 0);
        en.lba1 = (uint32_t)find_int(obj, "lba1", 0);
        en.fps = (int)find_int(obj, "fps", 15);
        en.frames = (int)find_int(obj, "frames", 0);
        en.width = (int)find_int(obj, "width", 0);
        en.height = (int)find_int(obj, "height", 0);
        out.push_back(std::move(en));
    }
    return !out.empty();
}

#if defined(PSX_EXTERNAL_FMV)
/* ----------------------------------------------------------------------- */
class Decoder {
public:
    ~Decoder() { close(); }

    bool open(const std::string& path, int fps, int frames) {
        close();
        path_ = path;
        fps_ = fps > 0 ? fps : 15;
        frames_ = frames;
        if (avformat_open_input(&fmt_, path.c_str(), nullptr, nullptr) < 0) {
            std::fprintf(stderr, "psxrecomp: fmv: cannot open %s\n", path.c_str());
            fmt_ = nullptr;
            return false;
        }
        if (avformat_find_stream_info(fmt_, nullptr) < 0) { close(); return false; }
        vs_ = av_find_best_stream(fmt_, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        if (vs_ < 0) { close(); return false; }
        const AVCodec* dec = avcodec_find_decoder(fmt_->streams[vs_]->codecpar->codec_id);
        if (!dec) { close(); return false; }
        codec_ = avcodec_alloc_context3(dec);
        if (!codec_ || avcodec_parameters_to_context(codec_, fmt_->streams[vs_]->codecpar) < 0) {
            close();
            return false;
        }
        codec_->thread_count = 4;   /* 2K H.264 at >=60 fps on a modern CPU */
        if (avcodec_open2(codec_, dec, nullptr) < 0) { close(); return false; }
        tb_ = fmt_->streams[vs_]->time_base;
        pkt_ = av_packet_alloc();
        frm_ = av_frame_alloc();
        if (!pkt_ || !frm_) { close(); return false; }
        want_.store(-1);
        need_seek_.store(true);
        quit_.store(false);
        decoded_upto_ = -1;
        thread_ = std::thread([this] { run(); });
        ready_ = true;
        std::fprintf(stdout, "psxrecomp: fmv: playing %s (%d fps, %d frames)\n",
                     path.c_str(), fps_, frames_);
        return true;
    }

    void set_want(int idx) {
        if (!ready_) return;
        int cur = want_.load(std::memory_order_relaxed);
        if (idx != cur) {
            want_.store(idx, std::memory_order_relaxed);
            /* Jumping back or far forward: resync the container. */
            if (idx + 2 < cur || idx > cur + 30) need_seek_.store(true);
            cv_.notify_all();
        }
    }

    std::shared_ptr<Frame> get(int* w, int* h) {
        std::lock_guard<std::mutex> lk(m_);
        int want = want_.load(std::memory_order_relaxed);
        std::shared_ptr<Frame> best;
        for (auto& f : q_)
            if (f->idx <= want && (!best || f->idx > best->idx)) best = f;
        while (q_.size() > 2 && q_.front()->idx + 2 < want) q_.pop_front();
        if (!best) return nullptr;
        if (w) *w = best->w;
        if (h) *h = best->h;
        return best;
    }

    void close() {
        if (!ready_ && !fmt_) { quit_.store(false); return; }
        quit_.store(true);
        cv_.notify_all();
        if (thread_.joinable()) thread_.join();
        ready_ = false;
        {
            std::lock_guard<std::mutex> lk(m_);
            q_.clear();
        }
        if (sws_) { sws_freeContext(sws_); sws_ = nullptr; }
        if (pkt_) { av_packet_free(&pkt_); pkt_ = nullptr; }
        if (frm_) { av_frame_free(&frm_); frm_ = nullptr; }
        if (codec_) { avcodec_free_context(&codec_); codec_ = nullptr; }
        if (fmt_) { avformat_close_input(&fmt_); fmt_ = nullptr; }
        pkt_ = nullptr;
        pkt_valid_ = false;
        decoded_upto_ = -1;
    }

private:
    void decode_step() {
        int r = av_read_frame(fmt_, pkt_);
        if (r < 0) { finished_ = true; return; }
        if (pkt_->stream_index != vs_) { av_packet_unref(pkt_); return; }
        r = avcodec_send_packet(codec_, pkt_);
        av_packet_unref(pkt_);
        if (r < 0 && r != AVERROR(EAGAIN)) return;
        for (;;) {
            r = avcodec_receive_frame(codec_, frm_);
            if (r == AVERROR(EAGAIN) || r == AVERROR_EOF || r < 0) break;
            int idx;
            if (frm_->pts != AV_NOPTS_VALUE)
                idx = (int)av_rescale_q(frm_->pts, tb_, AVRational{1, fps_});
            else
                idx = decoded_upto_ + 1;
            if (idx < 0) idx = 0;
            decoded_upto_ = idx;
            if (idx >= std::max(0, want_.load() - 2)) push_frame(frm_, idx);
            av_frame_unref(frm_);
        }
    }

    void push_frame(AVFrame* frm, int idx) {
        if (!sws_ || frm->width != sw_w_ || frm->height != sw_h_ ||
            (AVPixelFormat)frm->format != sw_fmt_) {
            if (sws_) sws_freeContext(sws_);
            sw_w_ = frm->width; sw_h_ = frm->height; sw_fmt_ = (AVPixelFormat)frm->format;
            sws_ = sws_getContext(sw_w_, sw_h_, (AVPixelFormat)sw_fmt_,
                                  sw_w_, sw_h_, AV_PIX_FMT_BGRA,
                                  SWS_FAST_BILINEAR, nullptr, nullptr, nullptr);
        }
        if (!sws_) return;
        auto f = std::make_shared<Frame>();
        f->idx = idx;
        f->w = sw_w_;
        f->h = sw_h_;
        f->bgra.resize((size_t)sw_w_ * sw_h_ * 4);
        uint8_t* dst[1] = { f->bgra.data() };
        int dst_stride[1] = { sw_w_ * 4 };
        sws_scale(sws_, frm->data, frm->linesize, 0, sw_h_, dst, dst_stride);
        std::lock_guard<std::mutex> lk(m_);
        if (!q_.empty() && q_.back()->idx == f->idx) return;
        q_.push_back(std::move(f));
        if (q_.size() > 12) q_.pop_front();
    }

    void seek_to(int idx) {
        int64_t ts = av_rescale_q(idx, AVRational{1, fps_}, tb_);
        if (av_seek_frame(fmt_, vs_, ts, AVSEEK_FLAG_BACKWARD) < 0) return;
        avcodec_flush_buffers(codec_);
        decoded_upto_ = idx - 1;
        finished_ = false;
        std::lock_guard<std::mutex> lk(m_);
        q_.clear();
    }

    void run() {
        while (!quit_.load()) {
            {
                std::unique_lock<std::mutex> lk(m_);
                cv_.wait_for(lk, std::chrono::milliseconds(150), [&] {
                    return quit_.load() || need_seek_.load() || (int)q_.size() < 8;
                });
                if (quit_.load()) break;
            }
            int want = want_.load();
            if (need_seek_.exchange(false)) seek_to(std::max(0, want - 2));
            if (finished_) { std::this_thread::sleep_for(std::chrono::milliseconds(5)); continue; }
            {
                std::lock_guard<std::mutex> lk(m_);
                if (decoded_upto_ >= want + 4 && (int)q_.size() >= 4) continue;
            }
            decode_step();
        }
    }

    std::string path_;
    int fps_ = 15, frames_ = 0;
    AVFormatContext* fmt_ = nullptr;
    AVCodecContext* codec_ = nullptr;
    AVPacket* pkt_ = nullptr;
    AVFrame* frm_ = nullptr;
    AVPixelFormat sw_fmt_ = AV_PIX_FMT_NONE;
    int vs_ = -1, pkt_stream_ = -1, decoded_upto_ = -1;
    bool pkt_valid_ = false, finished_ = false, ready_ = false;
    AVRational tb_{1, 30};
    SwsContext* sws_ = nullptr;
    int sw_w_ = 0, sw_h_ = 0;
    std::thread thread_;
    std::mutex m_;
    std::condition_variable cv_;
    std::atomic<bool> quit_{false}, need_seek_{false};
    std::atomic<int> want_{-1};
    std::deque<std::shared_ptr<Frame>> q_;
};
#else
class Decoder {
public:
    bool open(const std::string&, int, int) { return false; }
    void set_want(int) {}
    std::shared_ptr<Frame> get(int*, int*) { return nullptr; }
    void close() {}
};
#endif

struct State {
    std::vector<Entry> entries;
    std::string dir;
    Decoder dec;
    int enabled = 0;
    int available = 0;
    int active = -1;          /* index into entries, -1 none */
    uint64_t base_decodes = 0;
    int native_fps = 15;
    int last_index = -1;
    int idle_updates = 0;
    int out_of_range = 0;   /* presents with the LBA outside every range */
    int stall_updates = 0;  /* presents without the shown index advancing */
    int want_now = -1;
    int shown_now = -1;
    uint32_t last_lba = 0;
    int cand_idx = -1, cand_frames = 0;
    uint64_t cand_base = 0;
    uint64_t presented = 0, native_fallbacks = 0;
    uint32_t generation = 0;
    int no_interp = 0;
    std::shared_ptr<Frame> last;
    std::string status = "off";
    std::mutex copy_m;
};
State g;

static const Entry* entry_for_lba(uint32_t lba) {
    for (const auto& e : g.entries)
        if (!e.bad && lba >= e.lba0 && lba <= e.lba1) return &e;
    return nullptr;
}

}  // namespace

extern "C" int fmv_external_init(const char* exe_dir) {
    g.dec.close();
    g.entries.clear();
    g.dir.clear();
    g.active = -1;
    g.last.reset();
    g.last_index = -1;
    g.available = 0;
    g.status = "off";
    if (!exe_dir || !*exe_dir) return 0;
    const char* env = std::getenv("PSX_EXTERNAL_FMV");
    g.enabled = env ? (std::atoi(env) != 0) : 1;
    /* Default: native cadence (no interpolation) — RIFE can shimmer on fast
     * motion; smooth playback is opt-in. */
    const char* ni = std::getenv("PSX_FMV_NO_INTERP");
    g.no_interp = ni ? (std::atoi(ni) != 0) : 1;
    g.dir = std::string(exe_dir) + "/fmv";
    const std::string manifest = g.dir + "/manifest.json";
    if (!load_manifest(manifest, g.entries)) {
        g.status = "no manifest";
        g.available = 0;
        return 0;
    }
    /* Keep only entries whose file exists. */
    g.entries.erase(std::remove_if(g.entries.begin(), g.entries.end(),
        [](const Entry& e) {
            std::ifstream f(g.dir + "/" + e.file, std::ios::binary);
            return !f.good();
        }), g.entries.end());
    if (g.entries.empty()) {
        g.status = "no videos";
        g.available = 0;
        return 0;
    }
    g.available = 1;
    g.status = "ready";
    std::fprintf(stdout, "psxrecomp: enhanced FMV assets: %d stream(s) in %s%s\n",
                 (int)g.entries.size(), g.dir.c_str(),
                 g.enabled ? "" : " (disabled)");
    return 1;
}

extern "C" void fmv_external_shutdown(void) {
    g.dec.close();
    g.entries.clear();
    g.active = -1;
    g.last.reset();
    g.last_index = -1;
    g.available = 0;
    g.enabled = 0;
    g.status = "off";
}

extern "C" int fmv_external_available(void) { return g.available; }
extern "C" void fmv_external_set_enabled(int on) { g.enabled = on ? 1 : 0; }
extern "C" int fmv_external_enabled(void) { return g.enabled; }
extern "C" void fmv_external_set_interp(int on) { g.no_interp = on ? 0 : 1; }
extern "C" int fmv_external_interp(void) { return g.no_interp ? 0 : 1; }
extern "C" int fmv_external_active(void) {
    return g.available && g.enabled && g.active >= 0 ? 1 : 0;
}
extern "C" const char* fmv_external_status(void) { return g.status.c_str(); }

extern "C" int fmv_external_update(uint32_t lba, uint64_t colour_decodes,
                                   uint64_t colour_age_cycles) {
    if (!g.available || !g.enabled) return 0;
    /* Sparse-activity handling: a 15 fps movie decodes every 4 vblanks, so a
     * short window flaps; keep the position across short gaps and only tear
     * down after a sustained stop (the guest left the movie). */
    if (mdec_recently_active(24)) g.idle_updates = 0;
    else if (++g.idle_updates > 180) {
        if (g.active >= 0) {
            g.dec.close();
            g.active = -1;
            g.last.reset();
            g.last_index = -1;
            g.status = "idle";
        }
        return 0;
    }
    if (!mdec_recently_active(24)) return 0;
    /* Sticky selection. Disc reads during a movie include overlay/code loads
     * whose LBAs match no video range; dropping the stream for those made the
     * picture alternate with the native frame. Only switch when a different
     * range is seen consistently, and keep the current movie otherwise. */
    const uint32_t prev_lba = g.last_lba;
    g.last_lba = lba;
    const Entry* e = entry_for_lba(lba);
    if (e) {
        g.out_of_range = 0;
        const int cand_idx = (int)(e - g.entries.data());
        if (g.active == cand_idx) {
            g.cand_idx = -1; g.cand_frames = 0;
            /* Loop/restart: delivered LBA jumped back inside the same range. */
            if (prev_lba > lba && prev_lba - lba > 1000 && g.active >= 0) {
                g.base_decodes = colour_decodes;
                g.generation++;
                g.last.reset();
                g.last_index = -1;
                g.dec.set_want(0);
                g.dec.set_want(0);
            }
        } else {
            if (g.cand_idx != cand_idx) {
                g.cand_idx = cand_idx;
                g.cand_frames = 0;
                /* Anchor on the first sighting, not on confirmation, so the
                 * movie does not start a few frames late. */
                g.cand_base = colour_decodes;
            }
            if (++g.cand_frames >= 6) {
                g.cand_frames = 0;
                g.cand_idx = -1;
                if (!g.dec.open(g.dir + "/" + e->file, e->fps * 2, e->frames * 2)) {
                    g.entries[cand_idx].bad = true;   /* do not retry this session */
                    g.active = -1;
                    g.status = std::string("decode failed: ") + e->name;
                    return 0;
                }
                g.active = cand_idx;
                g.generation++;
                g.base_decodes = g.cand_base;
                g.native_fps = e->fps > 0 ? e->fps : 15;
                g.last.reset();
                g.last_index = -1;
                char buf[160];
                std::snprintf(buf, sizeof buf, "playing %s lba=%u", e->name.c_str(), lba);
                g.status = buf;
            }
        }
    } else if (g.active >= 0) {
        /* The drive is reading something that is not one of our movies (battle
         * spell effects, overlays, code). Keep the cinematic for a short grace
         * (brief overlay reads during a movie are normal) but drop it quickly:
         * a stale stream used to keep overriding the native present, which is
         * the battle "shiver". */
        if (++g.out_of_range >= 12) {
            g.dec.close();
            g.active = -1;
            g.last.reset();
            g.last_index = -1;
            g.status = "idle";
            return 0;
        }
    }
    if (g.active < 0) return 0;
    const int idx = g.active;
    /* Guest frame fraction: 0..1 of the current native frame, from guest
     * cycles since the last colour decode. A stall (load) freezes it. */
    const uint64_t frame_cycles = 33868800ull / (uint64_t)(g.native_fps > 0 ? g.native_fps : 15);
    double frac = 0.0;
    if (colour_age_cycles < frame_cycles)
        frac = (double)colour_age_cycles / (double)frame_cycles;
    else
        frac = 0.999;   /* stalled mid-frame: hold the next interpolated frame */
    double native_pos = (double)(colour_decodes - g.base_decodes) + frac;
    int want = g.no_interp ? (int)((double)(colour_decodes - g.base_decodes)) * 2
                           : (int)(native_pos * 2.0);
    if (want < 0) want = 0;
    const int total = g.entries[idx].frames * 2;
    if (total > 0 && want >= total) want = total - 1;
    g.want_now = want;
    g.dec.set_want(want);
    auto f = g.dec.get(nullptr, nullptr);
    if (!f) {
        if (!g.last) g.native_fallbacks++;
        return g.last ? 1 : 0;   /* never alternate with the native frame */
    }
    /* Stall watchdog: the decoder must keep producing frames the clock wants.
     * If it falls >30 frames behind for ~1 s of presents, hand the picture back
     * to the native path instead of freezing on an old frame. */
    g.shown_now = f->idx;
    if (f->idx == g.last_index && want > f->idx + 30) {
        if (++g.stall_updates > 60) {
            std::fprintf(stderr,
                "psxrecomp: fmv: decoder stalled on %s (want %d shown %d); "
                "falling back to native\n",
                g.entries[idx].name.c_str(), want, f->idx);
            g.dec.close();
            g.active = -1;
            g.last.reset();
            g.last_index = -1;
            g.stall_updates = 0;
            g.status = std::string("stalled: ") + g.entries[idx].name;
            return 0;
        }
    } else {
        g.stall_updates = 0;
    }
    if (f != g.last || f->idx != g.last_index) {
        g.last = f;          /* shared_ptr keeps the buffer alive */
        g.last_index = f->idx;
        g.presented++;
        char buf[192];
        std::snprintf(buf, sizeof buf,
                      "playing %s [%d/%d want=%d] lba=%u g=%u ext=%llu nat=%llu",
                      g.entries[idx].name.c_str(), f->idx, total, want, lba,
                      g.generation, (unsigned long long)g.presented,
                      (unsigned long long)g.native_fallbacks);
        g.status = buf;
    }
    return 1;
}

extern "C" int64_t fmv_external_frame_index(void) {
    return g.last ? (int64_t)g.last->idx : -1;
}

extern "C" uint32_t fmv_external_generation(void) { return g.generation; }

extern "C" int fmv_external_want(void) { return g.want_now; }
extern "C" int fmv_external_shown(void) { return g.shown_now; }
extern "C" int fmv_external_lag(void) {
    if (g.want_now < 0 || g.shown_now < 0) return 0;
    return g.want_now > g.shown_now ? g.want_now - g.shown_now : 0;
}

extern "C" const uint8_t* fmv_external_frame(int* w, int* h) {
    if (!g.last) return nullptr;
    if (w) *w = g.last->w;
    if (h) *h = g.last->h;
    return g.last->bgra.data();
}
