/* psx_shortcut_menu.c - in-game shortcut menu (generic list renderer).
 *
 * The host owns the page graph and builds the rows for the current page; this
 * module stores the selection and draws a centred, category-style list with a
 * title bar, value column and footer. Rendering mirrors psx_savestate_menu.c
 * so it composites through the same full-screen host-overlay slot.
 */

#include "psx_shortcut_menu.h"

#include <stdio.h>
#include <string.h>

#define PSM_W 640
#define PSM_H 480
#define PSM_MAX_ROWS 16
#define PSM_TITLE_MAX 64

/* Public-domain 8x8 ASCII 32..90 subset from font8x8_basic. */
static const uint8_t FONT8[59][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, {0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x00},
    {0x36,0x36,0x00,0x00,0x00,0x00,0x00,0x00}, {0x36,0x36,0x7F,0x36,0x7F,0x36,0x36,0x00},
    {0x0C,0x3E,0x03,0x1E,0x30,0x1F,0x0C,0x00}, {0x00,0x63,0x33,0x18,0x0C,0x66,0x63,0x00},
    {0x1C,0x36,0x1C,0x6E,0x3B,0x33,0x6E,0x00}, {0x06,0x06,0x03,0x00,0x00,0x00,0x00,0x00},
    {0x18,0x0C,0x06,0x06,0x06,0x0C,0x18,0x00}, {0x06,0x0C,0x18,0x18,0x18,0x0C,0x06,0x00},
    {0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00}, {0x00,0x0C,0x0C,0x3F,0x0C,0x0C,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C,0x06}, {0x00,0x00,0x00,0x3F,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C,0x00}, {0x60,0x30,0x18,0x0C,0x06,0x03,0x01,0x00},
    {0x3E,0x63,0x73,0x7B,0x6F,0x67,0x3E,0x00}, {0x0C,0x0E,0x0C,0x0C,0x0C,0x0C,0x3F,0x00},
    {0x1E,0x33,0x30,0x1C,0x06,0x33,0x3F,0x00}, {0x1E,0x33,0x30,0x1C,0x30,0x33,0x1E,0x00},
    {0x38,0x3C,0x36,0x33,0x7F,0x30,0x78,0x00}, {0x3F,0x03,0x1F,0x30,0x30,0x33,0x1E,0x00},
    {0x1C,0x06,0x03,0x1F,0x33,0x33,0x1E,0x00}, {0x3F,0x33,0x30,0x18,0x0C,0x0C,0x0C,0x00},
    {0x1E,0x33,0x33,0x1E,0x33,0x33,0x1E,0x00}, {0x1E,0x33,0x33,0x3E,0x30,0x18,0x0E,0x00},
    {0x00,0x0C,0x0C,0x00,0x00,0x0C,0x0C,0x00}, {0x00,0x0C,0x0C,0x00,0x00,0x0C,0x0C,0x06},
    {0x18,0x0C,0x06,0x03,0x06,0x0C,0x18,0x00}, {0x00,0x00,0x3F,0x00,0x00,0x3F,0x00,0x00},
    {0x06,0x0C,0x18,0x30,0x18,0x0C,0x06,0x00}, {0x1E,0x33,0x30,0x18,0x0C,0x00,0x0C,0x00},
    {0x3E,0x63,0x7B,0x7B,0x7B,0x03,0x1E,0x00}, {0x0C,0x1E,0x33,0x33,0x3F,0x33,0x33,0x00},
    {0x3F,0x66,0x66,0x3E,0x66,0x66,0x3F,0x00}, {0x3C,0x66,0x03,0x03,0x03,0x66,0x3C,0x00},
    {0x1F,0x36,0x66,0x66,0x66,0x36,0x1F,0x00}, {0x7F,0x06,0x06,0x3E,0x06,0x06,0x7F,0x00},
    {0x7F,0x06,0x06,0x3E,0x06,0x06,0x06,0x00}, {0x3C,0x66,0x03,0x03,0x73,0x66,0x7C,0x00},
    {0x33,0x33,0x33,0x3F,0x33,0x33,0x33,0x00}, {0x1E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0x00},
    {0x78,0x30,0x30,0x30,0x33,0x33,0x1E,0x00}, {0x67,0x66,0x36,0x1E,0x36,0x66,0x67,0x00},
    {0x06,0x06,0x06,0x06,0x06,0x06,0x7F,0x00}, {0x63,0x77,0x7F,0x7F,0x6B,0x63,0x63,0x00},
    {0x63,0x67,0x6F,0x7B,0x73,0x63,0x63,0x00}, {0x1C,0x36,0x63,0x63,0x63,0x36,0x1C,0x00},
    {0x3F,0x66,0x66,0x3E,0x06,0x06,0x06,0x00}, {0x1E,0x33,0x33,0x33,0x3B,0x1E,0x38,0x00},
    {0x3F,0x66,0x66,0x3E,0x36,0x66,0x67,0x00}, {0x1E,0x33,0x07,0x0E,0x38,0x33,0x1E,0x00},
    {0x3F,0x2D,0x0C,0x0C,0x0C,0x0C,0x1E,0x00}, {0x33,0x33,0x33,0x33,0x33,0x33,0x3F,0x00},
    {0x33,0x33,0x33,0x33,0x33,0x1E,0x0C,0x00}, {0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0x00},
    {0x63,0x63,0x36,0x1C,0x1C,0x36,0x63,0x00}, {0x33,0x33,0x33,0x1E,0x0C,0x0C,0x1E,0x00},
    {0x7F,0x63,0x31,0x18,0x4C,0x66,0x7F,0x00},
};

static int      s_open;
static int      s_page;
static int      s_selected;
static int      s_dirty = 1;
static uint32_t s_panel[PSM_W * PSM_H];

static char     s_title[PSM_TITLE_MAX];
static PsmRow   s_rows[PSM_MAX_ROWS];
static int      s_row_count;
static char     s_capturing[96];
static char     s_hint[96];

static void fill_rect(uint32_t *dst, int x0, int y0, int w, int h, uint32_t col)
{
    int x, y;
    if (x0 < 0) { w += x0; x0 = 0; }
    if (y0 < 0) { h += y0; y0 = 0; }
    if (x0 + w > PSM_W) w = PSM_W - x0;
    if (y0 + h > PSM_H) h = PSM_H - y0;
    if (w <= 0 || h <= 0) return;
    for (y = y0; y < y0 + h; y++)
        for (x = x0; x < x0 + w; x++)
            dst[y * PSM_W + x] = col;
}

static void stroke_rect(uint32_t *dst, int x, int y, int w, int h, uint32_t col)
{
    fill_rect(dst, x, y, w, 1, col);
    fill_rect(dst, x, y + h - 1, w, 1, col);
    fill_rect(dst, x, y, 1, h, col);
    fill_rect(dst, x + w - 1, y, 1, h, col);
}

static void draw_char(uint32_t *dst, int x0, int y0, char c,
                      uint32_t col, int scale)
{
    int x, y, sx, sy;
    const uint8_t *g;
    if (c >= 'a' && c <= 'z') c = (char)(c - 32);
    if (c < 32 || c > 90) c = '?';
    g = FONT8[(int)c - 32];
    for (y = 0; y < 8; y++) {
        uint8_t row = g[y];
        for (x = 0; x < 8; x++) {
            if ((row & (1u << x)) == 0) continue;
            for (sy = 0; sy < scale; sy++)
                for (sx = 0; sx < scale; sx++) {
                    int dx = x0 + x * scale + sx;
                    int dy = y0 + y * scale + sy;
                    if ((unsigned)dx < PSM_W && (unsigned)dy < PSM_H)
                        dst[dy * PSM_W + dx] = col;
                }
        }
    }
}

static void draw_text(uint32_t *dst, int x, int y, const char *s,
                      uint32_t col, int scale)
{
    if (!s) return;
    while (*s) {
        draw_char(dst, x, y, *s++, col, scale);
        x += 8 * scale;
    }
}

/* Lay the rows out to always fit the panel: the row height shrinks as the
 * page grows (so long pages like VIDEO never lose their bottom rows), and is
 * capped at 40 for short pages. */
#define PSM_AREA_TOP 84
#define PSM_AREA_BOTTOM 428

static void choose_layout(int *out_row_h, int *out_gap)
{
    int n = s_row_count > 0 ? s_row_count : 1;
    int avail = PSM_AREA_BOTTOM - PSM_AREA_TOP;
    int gap = (n > 10) ? 2 : (n > 6 ? 4 : 6);
    int h = (avail - (n - 1) * gap) / n;
    if (h > 40) h = 40;
    if (h < 12) h = 12;   /* pathological page: drop the gap instead */
    *out_row_h = h;
    *out_gap = gap;
}

/* ---- glass-purple chrome helpers ---- */
static int psm_isqrt(int v)
{
    int r = 0;
    while ((r + 1) * (r + 1) <= v) r++;
    return r;
}

static void fill_round_rect(uint32_t *dst, int x, int y, int w, int h, int r, uint32_t col)
{
    int row;
    if (r < 1) r = 1;
    if (w <= 0 || h <= 0) return;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    for (row = 0; row < h; row++) {
        int inset = 0;
        if (row < r) {
            int dy = r - row;
            inset = r - psm_isqrt(r * r - dy * dy);
        } else if (row >= h - r) {
            int dy = row - (h - r - 1);
            inset = r - psm_isqrt(r * r - dy * dy);
        }
        fill_rect(dst, x + inset, y + row, w - 2 * inset, 1, col);
    }
}

static void glass_panel(uint32_t *dst, int x, int y, int w, int h, int r,
                        uint32_t fill, uint32_t border)
{
    fill_round_rect(dst, x, y, w, h, r, border);
    fill_round_rect(dst, x + 1, y + 1, w - 2, h - 2, r > 1 ? r - 1 : 1, fill);
}

/* Vertical gradient (top colour to bottom colour). */
static void vgrad(uint32_t *dst, int x, int y, int w, int h, uint32_t top, uint32_t bot)
{
    int row;
    for (row = 0; row < h; row++) {
        unsigned t = (unsigned)(row * 255 / (h > 1 ? h - 1 : 1));
        unsigned a = ((top >> 24) * (255 - t) + (bot >> 24) * t) / 255;
        unsigned r = (((top >> 16) & 0xFF) * (255 - t) + ((bot >> 16) & 0xFF) * t) / 255;
        unsigned g = (((top >> 8) & 0xFF) * (255 - t) + ((bot >> 8) & 0xFF) * t) / 255;
        unsigned b = ((top & 0xFF) * (255 - t) + (bot & 0xFF) * t) / 255;
        fill_rect(dst, x, y + row, w, 1, (a << 24) | (r << 16) | (g << 8) | b);
    }
}

/* Palette from danyboy666/Modern-UI (Material-3 dark): slate surfaces,
 * purple secondary container, cyan primary accents. */
#define PSM_C_BG_TOP    0xE80F131Cu
#define PSM_C_BG_BOT    0xE80A0E17u
#define PSM_C_GLASS     0xC8181B25u
#define PSM_C_GLASS_HI  0xD01C1F29u
#define PSM_C_ROW       0xC8181B25u
#define PSM_C_ROW_SEL   0xD8571BC1u
#define PSM_C_BORDER    0xB03B494Bu
#define PSM_C_BORDER_SEL 0xFFD0BCFFu
#define PSM_C_ACCENT    0xFF00F0FFu
#define PSM_C_TITLE     0xFFDFE2EFu
#define PSM_C_TEXT      0xFFDFE2EFu
#define PSM_C_DIM       0xFF849495u
#define PSM_C_VALUE     0xFFB9CACBu
#define PSM_C_VALUE_SEL 0xFF7DF4FFu

static void rasterize_panel(void)
{
    int i, row_h, gap;
    int block, y0;

    choose_layout(&row_h, &gap);
    block = s_row_count * (row_h + gap) - gap;
    y0 = PSM_AREA_TOP + (PSM_AREA_BOTTOM - PSM_AREA_TOP - block) / 2;
    if (y0 < 76) y0 = 76;

    /* Deep-purple glass backdrop. */
    vgrad(s_panel, 0, 0, PSM_W, PSM_H, PSM_C_BG_TOP, PSM_C_BG_BOT);

    /* Header glass bar + accent underline. */
    glass_panel(s_panel, 20, 12, PSM_W - 40, 54, 12, PSM_C_GLASS_HI, PSM_C_BORDER);
    vgrad(s_panel, 21, 13, PSM_W - 42, 2, 0xFF00F0FFu, 0x0000F0FFu);
    draw_text(s_panel, 40, 28, s_title[0] ? s_title : "DW7 MENU", PSM_C_TITLE, 2);
    draw_text(s_panel, PSM_W - 40 - 9 * 8, 40, "F1  TOGGLE", PSM_C_DIM, 1);
    draw_text(s_panel, 40, 48, "DW7 // SHORTCUTS", PSM_C_DIM, 1);
    fill_rect(s_panel, 20, 68, PSM_W - 40, 1, 0x803B494Bu);

    for (i = 0; i < s_row_count; i++) {
        const PsmRow *r = &s_rows[i];
        int y = y0 + i * (row_h + gap);
        int sel = (i == s_selected) && r->enabled;
        uint32_t fg = !r->enabled ? PSM_C_DIM : (sel ? 0xFFF3EEFFu : PSM_C_TEXT);
        uint32_t fill = sel ? PSM_C_ROW_SEL : PSM_C_ROW;
        uint32_t border = sel ? PSM_C_BORDER_SEL : PSM_C_BORDER;
        int rr = (row_h >= 28) ? 8 : 5;

        if (sel) {
            /* Soft glow: a slightly larger translucent card behind the row. */
            fill_round_rect(s_panel, 54, y - 1, 532, row_h + 2, rr + 2, 0x4000F0FFu);
        }
        glass_panel(s_panel, 60, y, 520, row_h, rr, fill, border);
        if (sel) {
            fill_round_rect(s_panel, 64, y + 4, 4, row_h - 8, 2, PSM_C_ACCENT);
            draw_text(s_panel, 74, y + (row_h - 8) / 2, ">", PSM_C_ACCENT, 1);
            fg = 0xFFF3EEFFu;
        }
        draw_text(s_panel, sel ? 92 : 84, y + (row_h - 8) / 2, r->label, fg, 1);
        if (r->value && r->value[0]) {
            int vw = (int)strlen(r->value) * 8;
            draw_text(s_panel, 60 + 520 - 16 - vw, y + (row_h - 8) / 2, r->value,
                      sel ? PSM_C_VALUE_SEL : PSM_C_VALUE, 1);
        }
    }

    /* Footer glass bar. */
    glass_panel(s_panel, 20, PSM_H - 52, PSM_W - 40, 36, 12, PSM_C_GLASS, PSM_C_BORDER);
    draw_text(s_panel, 40, PSM_H - 38,
              s_hint[0] ? s_hint
                        : "UP/DOWN MOVE   ENTER/X SELECT   ESC/B BACK",
              PSM_C_DIM, 1);

    if (s_capturing[0]) {
        glass_panel(s_panel, 110, 190, 420, 96, 16, PSM_C_GLASS_HI, PSM_C_BORDER_SEL);
        fill_rect(s_panel, 110, 190, 420, 3, PSM_C_ACCENT);
        draw_text(s_panel, 132, 214, s_capturing, PSM_C_TITLE, 1);
        draw_text(s_panel, 132, 240, "PRESS A KEY OR BUTTON (ESC CANCEL)", PSM_C_VALUE, 1);
    }
    s_dirty = 0;
}

void psx_shortcut_menu_set_open(int open)
{
    if (s_open != (open ? 1 : 0)) {
        s_open = open ? 1 : 0;
        s_dirty = 1;
    }
}

int  psx_shortcut_menu_is_open(void) { return s_open; }
int  psx_shortcut_menu_page(void)    { return s_page; }
int  psx_shortcut_menu_selected(void){ return s_selected; }
int  psx_shortcut_menu_count(void)   { return s_row_count; }

void psx_shortcut_menu_set_page(int page)
{
    s_page = page;
    s_selected = 0;
    s_dirty = 1;
    /* Skip a leading info row. */
    if (s_row_count > 0 && s_rows[0].enabled && s_rows[0].action == PSM_ACT_NONE)
        s_selected = (s_row_count > 1) ? 1 : 0;
}

void psx_shortcut_menu_move(int delta)
{
    int n = s_row_count, guard = 0;
    if (n <= 0) return;
    do {
        s_selected += delta;
        while (s_selected < 0) s_selected += n;
        while (s_selected >= n) s_selected -= n;
        guard++;
    } while (!s_rows[s_selected].enabled && guard <= n);
    s_dirty = 1;
}

int psx_shortcut_menu_action_at(int index)
{
    if (index < 0 || index >= s_row_count) return PSM_ACT_NONE;
    return s_rows[index].enabled ? s_rows[index].action : PSM_ACT_NONE;
}

int psx_shortcut_menu_action(void) { return psx_shortcut_menu_action_at(s_selected); }

void psx_shortcut_menu_set_title(const char *title)
{
    snprintf(s_title, sizeof(s_title), "%s", title ? title : "");
    s_dirty = 1;
}

void psx_shortcut_menu_set_hint(const char *hint)
{
    snprintf(s_hint, sizeof(s_hint), "%s", hint ? hint : "");
    s_dirty = 1;
}

void psx_shortcut_menu_set_rows(const PsmRow *rows, int count)
{
    int i;
    if (count < 0) count = 0;
    if (count > PSM_MAX_ROWS) count = PSM_MAX_ROWS;
    for (i = 0; i < count; i++) s_rows[i] = rows[i];
    s_row_count = count;
    if (s_selected >= count) s_selected = count > 0 ? count - 1 : 0;
    s_dirty = 1;
}

void psx_shortcut_menu_set_capturing(const char *prompt)
{
    snprintf(s_capturing, sizeof(s_capturing), "%s", prompt ? prompt : "");
    s_dirty = 1;
}

const char *psx_shortcut_menu_capturing(void) { return s_capturing[0] ? s_capturing : NULL; }

void psx_shortcut_menu_refresh(void) { s_dirty = 1; }

int psx_shortcut_menu_needs_present(void) { return s_open; }

int psx_shortcut_menu_overlay_image(const uint32_t **pixels, int *w, int *h)
{
    if (!s_open) {
        if (pixels) *pixels = NULL;
        if (w) *w = 0;
        if (h) *h = 0;
        return 0;
    }
    if (s_dirty)
        rasterize_panel();
    if (pixels) *pixels = s_panel;
    if (w) *w = PSM_W;
    if (h) *h = PSM_H;
    return 1;
}
