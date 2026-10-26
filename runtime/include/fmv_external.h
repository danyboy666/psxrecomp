/* fmv_external.h -- enhanced (AI-upscaled) FMV playback.
 *
 * The guest keeps running its retail CD/MDEC movie path unchanged; this module
 * only replaces what is PRESENTED, clocked by the guest's own MDEC colour
 * decodes. Assets are user-generated from their own disc (BYOD) into
 * <exe>/fmv/ (mp4 + manifest.json); when absent or disabled, callers fall back
 * to the native present and nothing changes.
 */
#ifndef PSXRECOMP_FMV_EXTERNAL_H
#define PSXRECOMP_FMV_EXTERNAL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Loads <exe_dir>/fmv/manifest.json. Safe to call once at boot. Returns 1 when
 * at least one entry is usable (FFmpeg build + files present). */
int  fmv_external_init(const char* exe_dir);
void fmv_external_shutdown(void);

/* 1 = built with FFmpeg AND a manifest was found. */
int  fmv_external_available(void);
/* Player/launcher switch (default on when available). */
void fmv_external_set_enabled(int on);
int  fmv_external_enabled(void);
/* 1 = interpolate the 2x-frame assets (smooth), 0 = native cadence. */
void fmv_external_set_interp(int on);
int  fmv_external_interp(void);

/* Per presented frame, while the guest is showing a movie:
 *   lba             - guest SetLoc LBA (cdrom_get_setloc_lba())
 *   colour_decodes  - mdec_color_decode_count()
 *   colour_age      - mdec_color_age_cycles()
 * Returns 1 when an enhanced frame is ready for this presentation. */
int  fmv_external_update(uint32_t lba, uint64_t colour_decodes,
                         uint64_t colour_age_cycles);

/* Latest frame as BGRA (matches gl_renderer_present's GL_BGRA upload).
 * The pointer stays valid until the next update or shutdown. */
const uint8_t* fmv_external_frame(int* w, int* h);
/* Decoded frame index (monotonic within the stream) for present caching. */
int64_t fmv_external_frame_index(void);
uint32_t fmv_external_generation(void);   /* bumps on stream switch/loop */
/* Diagnostics: decoder target index, shown index, and their lag. */
int fmv_external_want(void);
int fmv_external_shown(void);
int fmv_external_lag(void);
int  fmv_external_active(void);

/* One-line status for the debug server / OSD. */
const char* fmv_external_status(void);

#ifdef __cplusplus
}
#endif

#endif
