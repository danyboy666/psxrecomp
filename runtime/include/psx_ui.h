#ifndef PSXRECOMP_PSX_UI_H
#define PSXRECOMP_PSX_UI_H

/* Shared Modern-UI toolkit (Material-3 dark, Inter/JetBrains Mono via
 * stb_truetype). Canvas-based so any host overlay can render at the
 * drawable size instead of scaling a 640x480 bitmap. */

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    PSX_UI_SANS_R, PSX_UI_SANS_SB, PSX_UI_MONO_R, PSX_UI_MONO_B,
    PSX_UI_ICON, PSX_UI_FONT_COUNT
};

typedef struct {
    uint32_t *px;
    int w, h;
} PsxUiCanvas;

/* Palette (sampled from the Modern-UI project). */
#define PSX_UI_SCRIM       0xE80F131Cu
#define PSX_UI_BG_TOP      0xFF0F131Cu
#define PSX_UI_BG_BOT      0xFF0A0E17u
#define PSX_UI_SIDEBAR     0xFF141822u
#define PSX_UI_CARD        0xF2181B25u
#define PSX_UI_CARD_HI     0xFF1C1F29u
#define PSX_UI_ELEV        0xFF262A34u
#define PSX_UI_BORDER      0x663B494Bu
#define PSX_UI_BORDER_HI   0x9A3B494Bu
#define PSX_UI_TEXT        0xFFDFE2EFu
#define PSX_UI_MUTED       0xFF849495u
#define PSX_UI_DIM         0xFF5B6869u
#define PSX_UI_CYAN        0xFF00F0FFu
#define PSX_UI_CYAN_SOFT   0xFF7DF4FFu
#define PSX_UI_SEL_FILL    0x2600F0FFu
#define PSX_UI_SEL_BORDER  0xFF00F0FFu
#define PSX_UI_TEAL        0xFF6FFBBEu
#define PSX_UI_PURPLE      0xFFD0BCFFu
#define PSX_UI_TRACK       0xFF31353Fu
#define PSX_UI_BAD         0xFFFFB4ABu

/* Load fonts from <asset_dir> (Inter/JetBrains Mono/Material Symbols subset).
 * Idempotent. Returns 1 when every font loaded. */
int  psx_ui_init(const char *asset_dir);
int  psx_ui_ready(void);
float psx_ui_scale_for_height(int h);

/* Bind a render target. w/h are its pixel dimensions. */
void psx_ui_canvas(PsxUiCanvas *c, uint32_t *px, int w, int h);

void psx_ui_clear(PsxUiCanvas *c, uint32_t col);
void psx_ui_rect(PsxUiCanvas *c, int x, int y, int w, int h, uint32_t col);
void psx_ui_round_rect(PsxUiCanvas *c, int x, int y, int w, int h, int r,
                       uint32_t col);
void psx_ui_ring(PsxUiCanvas *c, int x, int y, int w, int h, int r,
                 uint32_t col, int bw);
void psx_ui_card(PsxUiCanvas *c, int x, int y, int w, int h, int r,
                 uint32_t fill, uint32_t border, int bw);
void psx_ui_grad(PsxUiCanvas *c, int x, int y, int w, int h,
                 uint32_t top, uint32_t bot);

int  psx_ui_text_w(int font, int px, const char *s, float track);
void psx_ui_text(PsxUiCanvas *c, int font, int px, int x, int baseline,
                 uint32_t col, const char *s, float track);
void psx_ui_text_fitted(PsxUiCanvas *c, int font, int px, int x, int baseline,
                        uint32_t col, const char *s, int maxw, float track);
int  psx_ui_baseline_center(int font, int px, int cy);
void psx_ui_icon(PsxUiCanvas *c, int bx, int by, int bw, int bh, int font_px,
                 uint32_t col, unsigned cp);
void psx_ui_chip(PsxUiCanvas *c, int x, int y, int h, uint32_t fill,
                 uint32_t border, const char *text, int px, uint32_t fg);
int  psx_ui_chip_w(const char *text, int px);
void psx_ui_blit(PsxUiCanvas *c, int x, int y, int w, int h,
                 const uint32_t *src, int sw, int sh);

#ifdef __cplusplus
}
#endif

#endif /* PSXRECOMP_PSX_UI_H */
