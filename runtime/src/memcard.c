/*
 * memcard.c -- PS1 memory card image I/O
 *
 * 128KB per card, organized as 1024 sectors of 128 bytes each.
 * Stored as raw .mcd files on disk.
 *
 * Pure hardware simulation. No BIOS state, no HLE, no stubs.
 *
 * Ported from v3 with audit:
 *   - Removed all fprintf (CLAUDE.md rule #3)
 *   - No BIOS manipulation found (clean)
 *   - No fake events found (clean)
 */

#include "memcard.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif

#define MAX_CARDS 2

typedef struct {
    uint8_t data[MEMCARD_SIZE];
    char filepath[512];
    int present;
    int dirty;
} MemCard;

static MemCard cards[MAX_CARDS];

/* XOR checksum of bytes 0x00-0x7E, stored at 0x7F. */
static uint8_t frame_checksum(const uint8_t *frame) {
    uint8_t xor_val = 0;
    for (int i = 0; i < 127; i++)
        xor_val ^= frame[i];
    return xor_val;
}

/* Format a 128KB card image to match a real PS1 blank card.
 * Layout verified against DuckStation's MemoryCardImage::Format(). */
static void memcard_format(uint8_t *data) {
    memset(data, 0xFF, MEMCARD_SIZE);

    /* Frame 0: Header ("MC" magic) */
    memset(&data[0], 0x00, 128);
    data[0] = 'M';
    data[1] = 'C';
    data[0x7F] = frame_checksum(&data[0]);

    /* Frames 1-15: Directory entries (all free) */
    for (int s = 1; s <= 15; s++) {
        int off = s * 128;
        memset(&data[off], 0x00, 128);
        data[off + 0] = 0xA0;  /* status: free/available */
        data[off + 8] = 0xFF;  /* next block pointer = none */
        data[off + 9] = 0xFF;
        data[off + 0x7F] = frame_checksum(&data[off]);
    }

    /* Frames 16-35: Broken sector list (no broken sectors) */
    for (int s = 16; s <= 35; s++) {
        int off = s * 128;
        memset(&data[off], 0x00, 128);
        data[off + 0] = 0xFF;
        data[off + 1] = 0xFF;
        data[off + 2] = 0xFF;
        data[off + 3] = 0xFF;
        data[off + 8] = 0xFF;
        data[off + 9] = 0xFF;
        data[off + 0x7F] = frame_checksum(&data[off]);
    }

    /* Frames 36-62: Broken sector replacement data + unused */
    for (int s = 36; s <= 62; s++) {
        memset(&data[s * 128], 0x00, 128);
    }

    /* Frame 63: Write test frame (copy of frame 0) */
    memcpy(&data[63 * 128], &data[0], 128);
}

/* mkdir -p: create each path component (guest sandbox is <memcard>/netplay). */
static void memcard_ensure_dir(const char* dir) {
    char tmp[512];
    size_t len;
    size_t i;
    if (!dir || !dir[0]) return;
    strncpy(tmp, dir, sizeof(tmp) - 1);
    tmp[sizeof(tmp) - 1] = '\0';
    len = strlen(tmp);
    while (len > 1 && (tmp[len - 1] == '/' || tmp[len - 1] == '\\')) {
        tmp[--len] = '\0';
    }
    for (i = 1; i < len; i++) {
        if (tmp[i] == '/' || tmp[i] == '\\') {
#ifdef _WIN32
            if (i == 2 && tmp[1] == ':')
                continue;
#endif
            tmp[i] = '\0';
#ifdef _WIN32
            (void)_mkdir(tmp);
#else
            (void)mkdir(tmp, 0755);
#endif
            tmp[i] = '/';
        }
    }
#ifdef _WIN32
    (void)_mkdir(tmp);
#else
    (void)mkdir(tmp, 0755);
#endif
}

void memcard_init_slots(const char* dir, const MemcardSlotConfig slots[2]) {
    memset(cards, 0, sizeof(cards));
    memcard_ensure_dir(dir);

    for (int i = 0; i < MAX_CARDS; i++) {
        cards[i].present = 0;
        cards[i].dirty = 0;

        const int enabled = slots ? slots[i].enabled : 1;
        const char* path  = slots ? slots[i].path : NULL;
        if (!enabled) continue;  /* slot empty: no card inserted */

        if (path && path[0]) {
            snprintf(cards[i].filepath, sizeof(cards[i].filepath), "%s", path);
        } else if (dir) {
            snprintf(cards[i].filepath, sizeof(cards[i].filepath),
                     "%s/card%d.mcd", dir, i + 1);
        } else {
            continue;  /* no path and no dir: cannot resolve a file */
        }

        FILE* f = fopen(cards[i].filepath, "rb");
        if (f) {
            size_t n = fread(cards[i].data, 1, MEMCARD_SIZE, f);
            fclose(f);
            if (n == MEMCARD_SIZE) {
                cards[i].present = 1;
            }
        } else {
            memcard_format(cards[i].data);
            f = fopen(cards[i].filepath, "wb");
            if (f) {
                size_t n = fwrite(cards[i].data, 1, MEMCARD_SIZE, f);
                int flush_ok = (fflush(f) == 0);
                int close_ok = (fclose(f) == 0);
                if (n == MEMCARD_SIZE && flush_ok && close_ok) {
                    cards[i].present = 1;
                }
            }
        }
    }
}

void memcard_init(const char* dir) {
    const MemcardSlotConfig both[2] = { { NULL, 1 }, { NULL, 1 } };
    memcard_init_slots(dir, both);
}

int memcard_format_file(const char* path) {
    if (!path || !path[0]) return -1;
    uint8_t* data = (uint8_t*)malloc(MEMCARD_SIZE);
    if (!data) return -1;
    memcard_format(data);
    FILE* f = fopen(path, "wb");
    int ok = 0;
    if (f) {
        size_t n = fwrite(data, 1, MEMCARD_SIZE, f);
        int flush_ok = (fflush(f) == 0);
        int close_ok = (fclose(f) == 0);
        ok = (n == MEMCARD_SIZE && flush_ok && close_ok);
    }
    free(data);
    return ok ? 0 : -1;
}

int memcard_summary_path(const char* path, MemcardSummary* out) {
    if (!out) return -1;
    memset(out, 0, sizeof(*out));
    out->total_blocks = 15;
    if (!path || !path[0]) return 0;

    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    out->exists = 1;

    uint8_t* data = (uint8_t*)malloc(MEMCARD_SIZE);
    if (!data) { fclose(f); return 0; }
    size_t n = fread(data, 1, MEMCARD_SIZE, f);
    fclose(f);
    out->size_bytes = (long long)n;

    if (n == MEMCARD_SIZE && data[0] == 'M' && data[1] == 'C') {
        out->valid = 1;
        /* Directory frames 1..15: byte 0 is the block-allocation status.
         * 0xA0 = free; 0x51/0x52/0x53 = occupied (first/middle/last). */
        for (int s = 1; s <= 15; s++) {
            const uint8_t status = data[s * 128];
            const int used = ((status & 0xF0) == 0x50);
            out->block_used[s - 1] = (uint8_t)(used ? 1 : 0);
            if (used) out->used_blocks++;
        }
    }
    free(data);

#ifdef _WIN32
    struct _stat64 st;
    if (_stat64(path, &st) == 0) out->mtime = (long long)st.st_mtime;
#else
    struct stat st;
    if (stat(path, &st) == 0) out->mtime = (long long)st.st_mtime;
#endif
    return 0;
}

int memcard_read_sector(int card, int sector, uint8_t* buf) {
    if (card < 0 || card >= MAX_CARDS) return -1;
    if (!cards[card].present) return -1;
    if (sector < 0 || sector >= MEMCARD_SECTORS) return -1;

    memcpy(buf, cards[card].data + sector * MEMCARD_SECTOR_SIZE, MEMCARD_SECTOR_SIZE);
    return 0;
}

int memcard_write_sector(int card, int sector, const uint8_t* buf) {
    if (card < 0 || card >= MAX_CARDS) return -1;
    if (!cards[card].present) return -1;
    if (sector < 0 || sector >= MEMCARD_SECTORS) return -1;

    memcpy(cards[card].data + sector * MEMCARD_SECTOR_SIZE, buf, MEMCARD_SECTOR_SIZE);
    cards[card].dirty = 1;
    return 0;
}

void memcard_flush(int card) {
    if (card < 0 || card >= MAX_CARDS) return;
    if (!cards[card].dirty) return;
    if (cards[card].filepath[0] == '\0') return;

    FILE* f = fopen(cards[card].filepath, "wb");
    if (f) {
        size_t n = fwrite(cards[card].data, 1, MEMCARD_SIZE, f);
        int flush_ok = (fflush(f) == 0);
        int close_ok = (fclose(f) == 0);
        if (n == MEMCARD_SIZE && flush_ok && close_ok) {
            cards[card].dirty = 0;
        }
    }
}

void memcard_flush_all(void) {
    for (int i = 0; i < MAX_CARDS; i++) {
        memcard_flush(i);
    }
}

int memcard_is_present(int card) {
    if (card < 0 || card >= MAX_CARDS) return 0;
    return cards[card].present;
}

int memcard_debug_info(int card, const char **path_out,
                       uint8_t magic_out[2], int *present_out,
                       int *dirty_out) {
    if (card < 0 || card >= MAX_CARDS) return -1;
    if (path_out)    *path_out    = cards[card].filepath;
    if (magic_out)   { magic_out[0] = cards[card].data[0];
                       magic_out[1] = cards[card].data[1]; }
    if (present_out) *present_out = cards[card].present;
    if (dirty_out)   *dirty_out   = cards[card].dirty;
    return 0;
}

int memcard_debug_read_buffer(int card, uint32_t offset, uint32_t len,
                              uint8_t *dst) {
    if (card < 0 || card >= MAX_CARDS) return 0;
    if (!cards[card].present) return 0;
    if (!dst || len == 0) return 0;
    if (offset >= MEMCARD_SIZE) return 0;
    uint32_t avail = (uint32_t)MEMCARD_SIZE - offset;
    if (len > avail) len = avail;
    memcpy(dst, cards[card].data + offset, len);
    return (int)len;
}

int memcard_export_raw(int card, uint8_t *dst) {
    if (card < 0 || card >= MAX_CARDS || !dst) return -1;
    if (!cards[card].present) return -1;
    memcpy(dst, cards[card].data, MEMCARD_SIZE);
    return 0;
}

int memcard_import_raw(int card, const uint8_t *src) {
    if (card < 0 || card >= MAX_CARDS || !src) return -1;
    if (cards[card].filepath[0] == '\0') return -1;
    memcpy(cards[card].data, src, MEMCARD_SIZE);
    cards[card].present = 1;
    cards[card].dirty = 1;
    memcard_flush(card);
    return 0;
}

int memcard_rebind_dir(const char *dir) {
    int i;
    if (!dir || !dir[0]) return -1;
    memcard_ensure_dir(dir);
    for (i = 0; i < MAX_CARDS; i++) {
        if (!cards[i].present && cards[i].filepath[0] == '\0')
            continue;
        snprintf(cards[i].filepath, sizeof(cards[i].filepath),
                 "%s/card%d.mcd", dir, i + 1);
        /* Force a flush of current RAM into the sandbox path when dirty or
         * when establishing the guest mirror for the first time. */
        cards[i].dirty = 1;
        memcard_flush(i);
    }
    return 0;
}

int memcard_rebind_paths(const char *path0, const char *path1) {
    if (path0 && path0[0]) {
        snprintf(cards[0].filepath, sizeof(cards[0].filepath), "%s", path0);
    }
    if (path1 && path1[0]) {
        snprintf(cards[1].filepath, sizeof(cards[1].filepath), "%s", path1);
    }
    return 0;
}

int memcard_rebind_path(int card, const char *path) {
    if (card < 0 || card >= MAX_CARDS) return -1;
    if (path && path[0]) {
        snprintf(cards[card].filepath, sizeof(cards[card].filepath), "%s", path);
        /* The first flush must not fail on a missing directory (the host's
         * netplay/ dir does not exist until a guest card is bound there). */
        {
            char dir[sizeof(cards[card].filepath)];
            size_t n;
            snprintf(dir, sizeof(dir), "%s", path);
            n = strlen(dir);
            while (n > 0 && dir[n - 1] != '/' && dir[n - 1] != '\\') --n;
            if (n > 1) {
                dir[n - 1] = '\0';
                memcard_ensure_dir(dir);
            }
        }
    } else {
        cards[card].filepath[0] = '\0';
        cards[card].present = 0;
        cards[card].dirty = 0;
    }
    return 0;
}

int memcard_reload_bound(void) {
    int i;
    for (i = 0; i < MAX_CARDS; i++) {
        FILE *f;
        if (cards[i].filepath[0] == '\0') {
            cards[i].present = 0;
            cards[i].dirty = 0;
            continue;
        }
        f = fopen(cards[i].filepath, "rb");
        if (!f) {
            cards[i].present = 0;
            cards[i].dirty = 0;
            continue;
        }
        if (fread(cards[i].data, 1, MEMCARD_SIZE, f) == MEMCARD_SIZE) {
            cards[i].present = 1;
            cards[i].dirty = 0;
        } else {
            cards[i].present = 0;
            cards[i].dirty = 0;
        }
        fclose(f);
    }
    return 0;
}

/* ------------------------------------------------------------------------
 * External card / save import
 *
 * Card layout (verified against real cards and DuckStation's reader):
 *   frame 0        "MC" magic, XOR checksum in byte 0x7F
 *   frames 1..15   directory, one entry per 8KB data block
 *   frames 16..35  broken-sector list
 *   frames 64..    the 15 data blocks (block N starts at frame N*64)
 *
 * Directory entry (128 bytes):
 *   0x00 u32 state  0x51 first / 0x52 middle / 0x53 last, (state&0xF0)==0xA0 free
 *   0x04 u32 size   logical file size in bytes
 *   0x08 u16 next   next block index - 1, 0xFFFF = end
 *   0x0A char name[20]  region + serial + save name, NUL padded
 *   0x7F u8  checksum  XOR of bytes 0x00..0x7E
 * ------------------------------------------------------------------------ */

#define MC_FRAME_SIZE   128
#define MC_BLOCK_SIZE   8192
#define MC_MAX_BLOCKS   15
#define MC_DF_STATE     0x00
#define MC_DF_SIZE      0x04
#define MC_DF_NEXT      0x08
#define MC_DF_NAME      0x0A
#define MC_DF_NAME_MAX  20
#define MC_DF_CHECKSUM  0x7F

static uint32_t mc_rd32(const uint8_t* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void mc_wr32(uint8_t* p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
    p[2] = (uint8_t)((v >> 16) & 0xFF);
    p[3] = (uint8_t)((v >> 24) & 0xFF);
}

static void mc_wr16(uint8_t* p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)((v >> 8) & 0xFF);
}

/* A card image starts with "MC" followed by a valid frame checksum. */
static int mc_looks_like_card(const uint8_t* p, size_t avail) {
    if (avail < MEMCARD_SIZE) return 0;
    if (p[0] != 'M' || p[1] != 'C') return 0;
    return frame_checksum(p) == p[MC_DF_CHECKSUM];
}

/* Locate the 128KB card inside a file: bare, or behind a small container
 * header (DexDrive .gme 0xF40, VGS .vgs/.mem 64, pSX .psx 256, ...). */
static int mc_find_card_offset(const uint8_t* buf, size_t len) {
    size_t off;
    size_t limit;
    if (len < MEMCARD_SIZE) return -1;
    limit = len - MEMCARD_SIZE;
    if (limit > 4096) limit = 4096;
    for (off = 0; off <= limit; off++) {
        if (mc_looks_like_card(buf + off, len - off)) return (int)off;
    }
    return -1;
}

static int mc_entry_free(const uint8_t* f) {
    return (mc_rd32(f + MC_DF_STATE) & 0xF0u) == 0xA0u;
}

static int mc_entry_head(const uint8_t* f) {
    return mc_rd32(f + MC_DF_STATE) == 0x51u;
}

static int mc_name_eq(const uint8_t* f, const char* name) {
    int i;
    for (i = 0; i < MC_DF_NAME_MAX; i++) {
        const char a = (char)f[MC_DF_NAME + i];
        const char b = name[i];
        if (a != b) return 0;
        if (a == '\0') return 1;
    }
    return name[MC_DF_NAME_MAX] == '\0';
}

/* Copy a save name from an import path (MemcardRex raw exports are named
 * after the directory entry). Drops the extension and sanitizes. */
static void mc_name_from_path(const char* path, char* out, size_t cap) {
    const char* base = path ? path : "";
    const char* q;
    size_t n = 0;
    for (q = base; *q; q++) {
        if (*q == '/' || *q == '\\') base = q + 1;
    }
    for (q = base; *q && *q != '.'; q++) {
        unsigned char c = (unsigned char)*q;
        if (cap == 0 || n + 1 >= cap) break;
        if (c < 32 || c > 126) c = '_';
        out[n++] = (char)c;
    }
    if (n == 0) {
        snprintf(out, cap, "IMPORTED");
        return;
    }
    out[n] = '\0';
}

/* Place `nblocks` 8KB save blocks into free directory entries, building the
 * chain and per-entry checksums. The block payload (title/icon frames and
 * save data) is copied verbatim; only directory entries are generated. */
static int mc_insert_blocks(uint8_t* card, const char* name,
                            const uint8_t* blocks, int nblocks,
                            char* err, size_t errcap) {
    int free_slots[MC_MAX_BLOCKS];
    int nfree = 0;
    int i;

    if (nblocks < 1 || nblocks > MC_MAX_BLOCKS) {
        snprintf(err, errcap, "Save is too large for a PS1 memory card");
        return -1;
    }
    for (i = 1; i <= MC_MAX_BLOCKS; i++) {
        const uint8_t* f = card + i * MC_FRAME_SIZE;
        if (mc_entry_free(f)) free_slots[nfree++] = i;
    }
    if (nfree < nblocks) {
        snprintf(err, errcap,
                 "Not enough free space: needs %d block%s, card has %d free",
                 nblocks, nblocks == 1 ? "" : "s", nfree);
        return -1;
    }
    for (i = 1; i <= MC_MAX_BLOCKS; i++) {
        const uint8_t* f = card + i * MC_FRAME_SIZE;
        if (mc_entry_head(f) && mc_name_eq(f, name)) {
            snprintf(err, errcap,
                     "A save named \"%.*s\" is already on this card",
                     MC_DF_NAME_MAX, name);
            return -1;
        }
    }
    for (i = 0; i < nblocks; i++) {
        uint8_t* f = card + free_slots[i] * MC_FRAME_SIZE;
        memset(f, 0, MC_FRAME_SIZE);
        if (i == 0) {
            mc_wr32(f + MC_DF_STATE, 0x51u);
            mc_wr32(f + MC_DF_SIZE, (uint32_t)nblocks * MC_BLOCK_SIZE);
            snprintf((char*)f + MC_DF_NAME, MC_DF_NAME_MAX + 1, "%s", name);
        } else {
            mc_wr32(f + MC_DF_STATE, (i == nblocks - 1) ? 0x53u : 0x52u);
        }
        if (i + 1 < nblocks)
            mc_wr16(f + MC_DF_NEXT, (uint16_t)(free_slots[i + 1] - 1));
        else
            mc_wr16(f + MC_DF_NEXT, 0xFFFFu);
        f[MC_DF_CHECKSUM] = frame_checksum(f);
        memcpy(card + (size_t)free_slots[i] * MC_BLOCK_SIZE,
               blocks + (size_t)i * MC_BLOCK_SIZE, MC_BLOCK_SIZE);
    }
    return 0;
}

int memcard_import_external(int card, const char *path, int want, int *kind_out,
                            char *name_out, size_t namecap,
                            char *err_out, size_t errcap) {
    FILE* f;
    uint8_t* buf;
    long size;
    size_t nread;
    int card_off;
    int nblocks = 0;
    size_t body_off = 0;
    char name[MC_DF_NAME_MAX + 1];
    char dummy_err[1];
    int rc = -1;

    if (!err_out || errcap == 0) { err_out = dummy_err; errcap = sizeof(dummy_err); }
    err_out[0] = '\0';
    if (name_out && namecap) name_out[0] = '\0';
    if (kind_out) *kind_out = MEMCARD_IMPORT_KIND_CARD;
    if (card < 0 || card >= MAX_CARDS) {
        snprintf(err_out, errcap, "Invalid memory-card slot");
        return -1;
    }
    if (!path || !path[0]) {
        snprintf(err_out, errcap, "No file selected");
        return -1;
    }
    f = fopen(path, "rb");
    if (!f) {
        snprintf(err_out, errcap, "Cannot open the selected file");
        return -1;
    }
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); snprintf(err_out, errcap, "Cannot read the selected file"); return -1; }
    size = ftell(f);
    if (size <= 0) { fclose(f); snprintf(err_out, errcap, "The selected file is empty"); return -1; }
    if (size > 8 * 1024 * 1024) {
        fclose(f);
        snprintf(err_out, errcap,
                 "That is a PS2 card (too large); PS1 cards are 128 KB");
        return -1;
    }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); snprintf(err_out, errcap, "Cannot read the selected file"); return -1; }
    buf = (uint8_t*)malloc((size_t)size);
    if (!buf) { fclose(f); snprintf(err_out, errcap, "Out of memory"); return -1; }
    nread = fread(buf, 1, (size_t)size, f);
    fclose(f);
    if (nread != (size_t)size) {
        free(buf);
        snprintf(err_out, errcap, "Cannot read the selected file");
        return -1;
    }

    /* 1. Whole card (bare or with a container header). */
    card_off = mc_find_card_offset(buf, (size_t)size);
    if (card_off >= 0 && want == MEMCARD_IMPORT_SAVE_ONLY) {
        free(buf);
        snprintf(err_out, errcap,
                 "That is a memory card image - use MEMORY CARDS to load it");
        return -1;
    }
    if (card_off >= 0) {
        memcpy(cards[card].data, buf + card_off, MEMCARD_SIZE);
        cards[card].present = 1;
        cards[card].dirty = 1;
        memcard_flush(card);
        if (kind_out) *kind_out = MEMCARD_IMPORT_KIND_CARD;
        if (name_out && namecap) snprintf(name_out, namecap, "CARD IMAGE");
        free(buf);
        return 0;
    }

    /* 2. .mcs: 128-byte directory frame followed by whole 8KB blocks. */
    if (size > MC_FRAME_SIZE &&
        (size - MC_FRAME_SIZE) % MC_BLOCK_SIZE == 0) {
        const int nb = (int)((size - MC_FRAME_SIZE) / MC_BLOCK_SIZE);
        const uint32_t fsz = mc_rd32(buf + MC_DF_SIZE);
        const int body_sc = (size >= MC_FRAME_SIZE + 2 &&
                             buf[MC_FRAME_SIZE] == 'S' &&
                             buf[MC_FRAME_SIZE + 1] == 'C');
        const uint32_t head = mc_rd32(buf + MC_DF_STATE) & 0xF0u;
        const int head_ok = (head == 0x50u || head == 0x40u);
        if (nb >= 1 && nb <= MC_MAX_BLOCKS && body_sc && head_ok &&
            (fsz == 0 || fsz == (uint32_t)nb * MC_BLOCK_SIZE)) {
            memcpy(name, buf + MC_DF_NAME, MC_DF_NAME_MAX);
            name[MC_DF_NAME_MAX] = '\0';
            if (!name[0]) mc_name_from_path(path, name, sizeof(name));
            nblocks = nb;
            body_off = MC_FRAME_SIZE;
        }
    }

    /* 3. Raw single save: N*8KB blocks starting with a save title frame. */
    if (nblocks == 0 &&
        size % MC_BLOCK_SIZE == 0 && size / MC_BLOCK_SIZE >= 1 &&
        size / MC_BLOCK_SIZE <= MC_MAX_BLOCKS &&
        buf[0] == 'S' && buf[1] == 'C') {
        nblocks = (int)(size / MC_BLOCK_SIZE);
        body_off = 0;
        mc_name_from_path(path, name, sizeof(name));
    }

    if (nblocks > 0 && want == MEMCARD_IMPORT_CARD_ONLY) {
        free(buf);
        snprintf(err_out, errcap,
                 "That is a single save - use LOAD EXTERNAL SAVE for it");
        return -1;
    }

    if (nblocks == 0) {
        snprintf(err_out, errcap,
                 "Not a PS1 card image or save file (use .mcd/.mcr/.gme/"
                 ".vm1/.mcs or a MemcardRex raw save)");
        free(buf);
        return -1;
    }

    /* An unformatted live card would fail the directory walk: start blank. */
    if (!mc_looks_like_card(cards[card].data, MEMCARD_SIZE))
        memcard_format(cards[card].data);

    rc = mc_insert_blocks(cards[card].data, name, buf + body_off, nblocks,
                          err_out, errcap);
    free(buf);
    if (rc != 0) return -1;

    cards[card].present = 1;
    cards[card].dirty = 1;
    memcard_flush(card);
    if (kind_out) *kind_out = MEMCARD_IMPORT_KIND_SAVE;
    if (name_out && namecap) snprintf(name_out, namecap, "%s", name);
    return 0;
}
