#ifndef WS_MARGIN_DIAG_H
#define WS_MARGIN_DIAG_H
#include <stdint.h>

/* [widescreen][diag] Read-only instrumentation of the reveal-margin and
 * full-screen-overlay paths. Counters are dumped by the ws_margin_diag
 * debug command; the first occurrence of each event also writes a one-shot
 * line to wsdbg.log with the guest frame number, so a live capture shows
 * which path blacked the margins or missed a canonical flash. */
enum {
    WS_MD_CLEAR_ALL = 0,        /* ws_clear_all_reveal_margins (display disable) */
    WS_MD_CLEAR_ALL_MMX6,      /* ws_clear_all_reveal_margins (stage init) */
    WS_MD_WIDE_CLEAR,          /* gr_wide_clear from a GP0 fill */
    WS_MD_WIDE_CLEAR_SKIP,     /* black-clear guard kept the margins */
    WS_MD_WIDE_CLEAR_MARGINS,  /* glb_wide_clear_margins executed */
    WS_MD_OVERLAY,             /* gpu_flat_rect detected a full-width overlay */
    WS_MD_OVERLAY_DIRECT,      /* wide_flat_rect_direct drew a full-width rect */
    WS_MD_GPU_FILL,            /* GP0 fill rect through gpu_fill */
    WS_MD_GPU_FILL_FULL,       /* ... spanning the canonical 4:3 width */
    WS_MD_SNAP_SAVE,           /* margin_snapshot_save called */
    WS_MD_SNAP_REFILL,         /* wide_copy_margins_from_scaled refill ran */
    WS_MD_REFILL_SKIP_CANON,   /* refill skipped: centre not canonical */
    WS_MD_REFILL_SKIP_RECENT,  /* refill skipped: displayed base had 3D draw */
    WS_MD_REFILL_SKIP_INVALID, /* refill skipped: no valid snapshot */
    WS_MD_N
};

void ws_margin_diag_note(int ev, int a, int b);
uint64_t ws_margin_diag_get(int ev);
const char *ws_margin_diag_name(int ev);
int ws_margin_diag_count(void);
void ws_margin_diag_reset(void);

#endif
