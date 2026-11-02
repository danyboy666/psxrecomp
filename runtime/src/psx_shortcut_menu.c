/* psx_shortcut_menu.c - in-game shortcut menu (Modern-UI styled).
 *
 * Layout mirrors danyboy666/Modern-UI: a left navigation sidebar with the
 * game badge and category tabs, and a content panel whose rows the host
 * builds. Colours are that project's Material-3 dark palette (slate
 * surfaces, cyan primary, purple secondary, teal status).
 */

#include "psx_shortcut_menu.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

#include "../third_party/stb_truetype.h"   /* implementation lives in psx_ui.c */

#define PSM_W 640
#define PSM_H 480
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

/* Modern-UI palette (Material-3 dark). */
#define PSM_C_BG_TOP    0xFF0F131Cu
#define PSM_C_BG_BOT    0xFF0A0E17u
#define PSM_C_SIDEBAR   0xEE0A0E17u
#define PSM_C_CARD      0xE8181B25u
#define PSM_C_CARD_HI   0xF01C1F29u
#define PSM_C_BORDER    0xB03B494Bu
#define PSM_C_PRIMARY   0xFF00F0FFu   /* cyan */
#define PSM_C_PRIMARY_D 0xFF00363Au
#define PSM_C_SECOND    0xFFD0BCFFu   /* purple */
#define PSM_C_TERTIARY  0xFF65F2B5u   /* teal */
#define PSM_C_TEXT      0xFFDFE2EFu
#define PSM_C_DIM       0xFF849495u
#define PSM_C_VALUE     0xFFB9CACBu
#define PSM_C_SEL_FILL  0xF01E2433u
#define PSM_C_SEL_BORDER 0xFF00F0FFu

static int      s_open;
static int      s_page;
static int      s_selected;
static int      s_dirty = 1;
static uint32_t *s_panel;            /* legacy: 640x480, modern: window-sized */
static int       s_pw, s_ph;         /* current buffer size */
static int       s_view_w, s_view_h; /* requested window size */

static char     s_title[PSM_TITLE_MAX];
static char     s_tag[48];
static char     s_badge_name[40];
static char     s_badge_sub[40];
static char     s_hint[96];
static char     s_capturing[96];
static PsmRow   s_rows[PSM_MAX_ROWS];
static int      s_row_count;

/* ---- primitives ---- */
static void fill_rect(uint32_t *d, int x0, int y0, int w, int h, uint32_t c)
{
    int x, y;
    if (x0 < 0) { w += x0; x0 = 0; }
    if (y0 < 0) { h += y0; y0 = 0; }
    if (x0 + w > PSM_W) w = PSM_W - x0;
    if (y0 + h > PSM_H) h = PSM_H - y0;
    if (w <= 0 || h <= 0) return;
    for (y = y0; y < y0 + h; y++)
        for (x = x0; x < x0 + w; x++)
            d[y * PSM_W + x] = c;
}

static int isqrt_i(int v) { int r = 0; while ((r + 1) * (r + 1) <= v) r++; return r; }

static void fill_round(uint32_t *d, int x, int y, int w, int h, int r, uint32_t c)
{
    int row;
    if (r < 1) r = 1;
    if (w <= 0 || h <= 0) return;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    for (row = 0; row < h; row++) {
        int in = 0;
        if (row < r) { int dy = r - row; in = r - isqrt_i(r * r - dy * dy); }
        else if (row >= h - r) { int dy = row - (h - r - 1); in = r - isqrt_i(r * r - dy * dy); }
        fill_rect(d, x + in, y + row, w - 2 * in, 1, c);
    }
}

static void card(uint32_t *d, int x, int y, int w, int h, int r, uint32_t fill, uint32_t border)
{
    fill_round(d, x, y, w, h, r, border);
    fill_round(d, x + 1, y + 1, w - 2, h - 2, r > 1 ? r - 1 : 1, fill);
}

static void hline(uint32_t *d, int x, int y, int w, uint32_t c) { fill_rect(d, x, y, w, 1, c); }

static void vgrad(uint32_t *d, int x, int y, int w, int h, uint32_t top, uint32_t bot)
{
    int row;
    for (row = 0; row < h; row++) {
        int t = row * 255 / (h > 1 ? h - 1 : 1);
        unsigned a = ((top >> 24) * (255 - t) + (bot >> 24) * t) / 255;
        unsigned r = (((top >> 16) & 0xFF) * (255 - t) + ((bot >> 16) & 0xFF) * t) / 255;
        unsigned g = (((top >> 8) & 0xFF) * (255 - t) + ((bot >> 8) & 0xFF) * t) / 255;
        unsigned b = ((top & 0xFF) * (255 - t) + (bot & 0xFF) * t) / 255;
        fill_rect(d, x, y + row, w, 1, (a << 24) | (r << 16) | (g << 8) | b);
    }
}

static void draw_char(uint32_t *d, int x0, int y0, char c, uint32_t col, int sc)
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
            for (sy = 0; sy < sc; sy++)
                for (sx = 0; sx < sc; sx++) {
                    int dx = x0 + x * sc + sx, dy = y0 + y * sc + sy;
                    if ((unsigned)dx < PSM_W && (unsigned)dy < PSM_H)
                        d[dy * PSM_W + dx] = col;
                }
        }
    }
}

static void draw_text(uint32_t *d, int x, int y, const char *s, uint32_t col, int sc)
{
    if (!s) return;
    while (*s) { draw_char(d, x, y, *s++, col, sc); x += 8 * sc; }
}

static int text_w(const char *s, int sc) { return s ? (int)strlen(s) * 8 * sc : 0; }

/* Draw at most `maxw` pixels of text (no spill into the content panel). */
static void draw_text_clip(uint32_t *d, int x, int y, const char *s,
                           uint32_t col, int sc, int maxw)
{
    int used = 0;
    if (!s) return;
    while (*s && used + 8 * sc <= maxw) {
        draw_char(d, x + used, y, *s++, col, sc);
        used += 8 * sc;
    }
}

/* Fit a right-aligned value into `maxw` pixels. Values can be full filesystem
 * paths (MEMORY CARDS); show the tail so the file name stays readable and the
 * text never spills out of the card. UI font is 8-px monospace, ASCII only. */
static void draw_value_fitted(uint32_t *d, int x, int y, const char *s,
                              uint32_t col, int maxw)
{
    if (!s || maxw <= 0) return;
    const int max_chars = maxw / 8;
    if (max_chars <= 0) return;
    const int n = (int)strlen(s);
    if (n <= max_chars) { draw_text(d, x, y, s, col, 1); return; }
    if (max_chars <= 3) {
        draw_text_clip(d, x, y, s + (n - max_chars), col, 1, max_chars * 8);
        return;
    }
    char buf[600];
    int keep = max_chars - 3;
    if (keep > (int)sizeof(buf) - 4) keep = (int)sizeof(buf) - 4;
    snprintf(buf, sizeof(buf), "...%s", s + n - keep);
    draw_text_clip(d, x, y, buf, col, 1, max_chars * 8);
}

/* ---- state ---- */
int psx_shortcut_menu_category(void)
{
    switch (s_page) {
    case PSM_PAGE_VIDEO: case PSM_PAGE_PERF: return 1;
    case PSM_PAGE_CONTROLLER: case PSM_PAGE_KEYS: case PSM_PAGE_PADKEYS: return 2;
    default: return 0;
    }
}

void psx_shortcut_menu_set_open(int open)
{
    if (s_open != (open ? 1 : 0)) { s_open = open ? 1 : 0; s_dirty = 1; }
}
int  psx_shortcut_menu_is_open(void) { return s_open; }
int  psx_shortcut_menu_page(void) { return s_page; }
int  psx_shortcut_menu_selected(void) { return s_selected; }
int  psx_shortcut_menu_count(void) { return s_row_count; }

void psx_shortcut_menu_set_page(int page)
{
    s_page = page;
    s_selected = 0;
    s_dirty = 1;
    if (s_row_count > 0 && !s_rows[0].enabled) s_selected = (s_row_count > 1) ? 1 : 0;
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

int psx_shortcut_menu_action_at(int i)
{
    if (i < 0 || i >= s_row_count) return PSM_ACT_NONE;
    return s_rows[i].enabled ? s_rows[i].action : PSM_ACT_NONE;
}
int psx_shortcut_menu_action(void) { return psx_shortcut_menu_action_at(s_selected); }

void psx_shortcut_menu_set_title(const char *t)
{ snprintf(s_title, sizeof(s_title), "%s", t ? t : ""); s_dirty = 1; }
void psx_shortcut_menu_set_page_tag(const char *t)
{ snprintf(s_tag, sizeof(s_tag), "%s", t ? t : ""); s_dirty = 1; }
void psx_shortcut_menu_set_game_badge(const char *n, const char *sub)
{
    snprintf(s_badge_name, sizeof(s_badge_name), "%s", n ? n : "");
    snprintf(s_badge_sub, sizeof(s_badge_sub), "%s", sub ? sub : "");
    s_dirty = 1;
}
void psx_shortcut_menu_set_hint(const char *h)
{ snprintf(s_hint, sizeof(s_hint), "%s", h ? h : ""); s_dirty = 1; }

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

void psx_shortcut_menu_set_capturing(const char *p)
{ snprintf(s_capturing, sizeof(s_capturing), "%s", p ? p : ""); s_dirty = 1; }
const char *psx_shortcut_menu_capturing(void) { return s_capturing[0] ? s_capturing : NULL; }
void psx_shortcut_menu_refresh(void) { s_dirty = 1; }
int  psx_shortcut_menu_needs_present(void) { return s_open; }

/* ---- rendering ---- */
#define NAV_X 8
#define NAV_Y 8
#define NAV_W 180
#define NAV_H 464
#define CONT_X 196
#define CONT_W 436

static int toggle_style(const char *v)
{
    if (!v) return 0;
    if (!strcmp(v, "ON") || !strcmp(v, "ANALOG") || !strcmp(v, "BORDERLESS") ||
        !strcmp(v, "EXCLUSIVE") || !strcmp(v, "KEYBOARD")) return 1;
    return 0;
}

static void draw_nav_item(uint32_t *d, int y, const char *label, char icon,
                          int active, uint32_t accent)
{
    int h = 34;
    if (active) {
        fill_round(d, NAV_X + 8, y, NAV_W - 16, h, 8, accent);
        fill_rect(d, NAV_X + 12, y + 8, 3, h - 16, PSM_C_PRIMARY_D);
        fill_round(d, NAV_X + 20, y + 8, 18, 18, 4, PSM_C_PRIMARY_D);
        draw_char(d, NAV_X + 26, y + 12, icon, accent, 1);
        draw_text(d, NAV_X + 44, y + 13, label, PSM_C_PRIMARY_D, 1);
    } else {
        fill_round(d, NAV_X + 8, y, NAV_W - 16, h, 8, 0x30181B25u);
        fill_round(d, NAV_X + 20, y + 8, 18, 18, 4, (accent & 0x00FFFFFFu) | 0x40000000u);
        draw_char(d, NAV_X + 26, y + 12, icon, accent, 1);
        draw_text(d, NAV_X + 44, y + 13, label, PSM_C_VALUE, 1);
    }
}

static void rasterize_panel_legacy(void)
{
    int i, cat = psx_shortcut_menu_category();
    int row_h, gap, block, y0;
    int area_top = 62, area_bottom = 438;
    int n = s_row_count > 0 ? s_row_count : 1;

    vgrad(s_panel, 0, 0, PSM_W, PSM_H, PSM_C_BG_TOP, PSM_C_BG_BOT);

    /* ---- sidebar ---- */
    card(s_panel, NAV_X, NAV_Y, NAV_W, NAV_H, 12, PSM_C_SIDEBAR, PSM_C_BORDER);

    /* game badge */
    card(s_panel, NAV_X + 8, NAV_Y + 8, NAV_W - 16, 46, 8, PSM_C_CARD, PSM_C_BORDER);
    fill_round(s_panel, NAV_X + 14, NAV_Y + 14, 32, 32, 7, 0x3300F0FFu);
    /* disc glyph */
    fill_round(s_panel, NAV_X + 22, NAV_Y + 22, 16, 16, 8, PSM_C_PRIMARY);
    fill_round(s_panel, NAV_X + 26, NAV_Y + 26, 8, 8, 4, 0xFF0A0E17u);
    draw_text_clip(s_panel, NAV_X + 48, NAV_Y + 18,
                   s_badge_name[0] ? s_badge_name : "DW7", PSM_C_TEXT, 1,
                   NAV_W - 16 - 48 + 8);
    draw_text_clip(s_panel, NAV_X + 48, NAV_Y + 34,
                   s_badge_sub[0] ? s_badge_sub : "PSX", PSM_C_TERTIARY, 1,
                   NAV_W - 16 - 48 + 8);

    draw_text(s_panel, NAV_X + 14, NAV_Y + 66, "SHORTCUTS", PSM_C_DIM, 1);

    draw_nav_item(s_panel, NAV_Y + 82, "GAME & SAVES", 'G', cat == 0, PSM_C_PRIMARY);
    draw_nav_item(s_panel, NAV_Y + 122, "VIDEO", 'V', cat == 1, PSM_C_PRIMARY);
    draw_nav_item(s_panel, NAV_Y + 162, "CONTROLLER", 'C', cat == 2, PSM_C_SECOND);

    hline(s_panel, NAV_X + 12, NAV_Y + 214, NAV_W - 24, 0x603B494Bu);
    draw_text(s_panel, NAV_X + 14, NAV_Y + 224, "QUICK KEYS", PSM_C_DIM, 1);
    draw_text(s_panel, NAV_X + 14, NAV_Y + 242, "F1  MENU", PSM_C_VALUE, 1);
    draw_text(s_panel, NAV_X + 14, NAV_Y + 258, "F7  SAVE STATES", PSM_C_VALUE, 1);
    draw_text(s_panel, NAV_X + 14, NAV_Y + 274, "F6  SCANLINES", PSM_C_VALUE, 1);
    draw_text(s_panel, NAV_X + 14, NAV_Y + 290, "F9  FAST FWD", PSM_C_VALUE, 1);

    draw_text(s_panel, NAV_X + 14, NAV_Y + NAV_H - 26, "F1 CLOSE", PSM_C_DIM, 1);

    /* ---- content header ---- */
    card(s_panel, CONT_X, NAV_Y, CONT_W, 46, 10, PSM_C_CARD, PSM_C_BORDER);
    draw_text(s_panel, CONT_X + 14, NAV_Y + 14, s_title[0] ? s_title : "MENU", PSM_C_TEXT, 2);
    if (s_tag[0])
        draw_text(s_panel, CONT_X + CONT_W - 14 - text_w(s_tag, 1), NAV_Y + 18, s_tag,
                  cat == 2 ? PSM_C_SECOND : PSM_C_PRIMARY, 1);
    hline(s_panel, CONT_X + 12, NAV_Y + 40, CONT_W - 24, 0x403B494Bu);

    /* ---- rows ---- */
    gap = (n > 10) ? 2 : 4;
    row_h = (area_bottom - area_top - (n - 1) * gap) / n;
    if (row_h > 38) row_h = 38;
    if (row_h < 12) row_h = 12;
    block = n * (row_h + gap) - gap;
    y0 = area_top + (area_bottom - area_top - block) / 2;
    if (y0 < area_top) y0 = area_top;

    for (i = 0; i < s_row_count; i++) {
        const PsmRow *r = &s_rows[i];
        int y = y0 + i * (row_h + gap);
        int sel = (i == s_selected) && r->enabled;
        uint32_t fg = !r->enabled ? PSM_C_DIM : PSM_C_TEXT;
        int rr = (row_h >= 26) ? 8 : 5;

        card(s_panel, CONT_X, y, CONT_W, row_h, rr,
             sel ? PSM_C_SEL_FILL : PSM_C_CARD,
             sel ? PSM_C_SEL_BORDER : PSM_C_BORDER);
        if (sel) fill_round(s_panel, CONT_X + 4, y + 4, 3, row_h - 8, 2, PSM_C_PRIMARY);
        draw_text(s_panel, CONT_X + (sel ? 16 : 14), y + (row_h - 8) / 2, r->label, fg, 1);

        if (r->value && r->value[0]) {
            /* Keep the value inside the card: it must start after the label
             * plus a gap. Long values (memcard paths) are tail-ellipsized. */
            const int label_x = CONT_X + (sel ? 16 : 14);
            const int label_r = label_x + text_w(r->label, 1) + 12;
            int max_vw = (CONT_X + CONT_W - 12 - 8) - label_r;
            if (max_vw < 24) max_vw = 24;
            int vw = text_w(r->value, 1);
            if (vw > max_vw) vw = max_vw;
            int px = CONT_X + CONT_W - 12 - vw - 8;
            if (px < label_r) px = label_r;
            int tcol = PSM_C_VALUE;
            if (sel) tcol = PSM_C_PRIMARY;
            if (toggle_style(r->value)) tcol = sel ? PSM_C_TERTIARY : 0xFF9BE7C4u;
            else if (!strcmp(r->value, "OFF")) tcol = PSM_C_DIM;
            /* value pill */
            if (row_h >= 22) {
                fill_round(s_panel, px - 4, y + (row_h - 14) / 2, vw + 12, 14, 6, 0x401C1F29u);
            }
            draw_value_fitted(s_panel, px + 2, y + (row_h - 8) / 2, r->value,
                              tcol, max_vw);
        }
    }

    /* ---- footer hint ---- */
    if (s_hint[0])
        draw_text(s_panel, CONT_X + 2, 448, s_hint, PSM_C_DIM, 1);

    /* ---- capture dialog ---- */
    if (s_capturing[0]) {
        card(s_panel, 140, 190, 360, 92, 14, PSM_C_CARD_HI, PSM_C_SEL_BORDER);
        fill_rect(s_panel, 140, 190, 360, 3, PSM_C_PRIMARY);
        draw_text(s_panel, 160, 212, s_capturing, PSM_C_TEXT, 1);
        draw_text(s_panel, 160, 236, "PRESS A KEY OR BUTTON", PSM_C_DIM, 1);
        draw_text(s_panel, 160, 254, "ESC CANCELS", PSM_C_DIM, 1);
    }
    s_dirty = 0;
}


/* ====================================================================== */
/* Modern-UI renderer (fonts via stb_truetype, ported metrics/palette)    */
/* ====================================================================== */

typedef struct {
    unsigned char *data;
    stbtt_fontinfo info;
    int ok;
} UiFont;

enum { UI_SANS_R, UI_SANS_SB, UI_MONO_R, UI_MONO_B, UI_ICON, UI_FONT_COUNT };

static UiFont s_ui_font[UI_FONT_COUNT];
static int    s_ui_ready;
static char   s_asset_dir[512];
static unsigned char *s_cover_rgba;   /* optional assets/menu/cover.* (BYOD) */
static int    s_cover_w, s_cover_h;
int psx_menu_cover_load(const char *path, unsigned char **out, int *w, int *h);

/* Palette (Material-3 dark, sampled from Modern-UI-main). */
#define UI_C_SCRIM     0xE80F131C
#define UI_C_SIDEBAR   0xFF141822
#define UI_C_CARD      0xF2181B25
#define UI_C_CARD_HI   0xFF1C1F29
#define UI_C_ELEV      0xFF262A34
#define UI_C_BORDER    0x663B494B
#define UI_C_BORDER_HI 0x9A3B494B
#define UI_C_TEXT      0xFFDFE2EF
#define UI_C_MUTED     0xFF849495
#define UI_C_DIM       0xFF5B6869
#define UI_C_CYAN      0xFF00F0FF
#define UI_C_CYAN_SOFT 0xFF7DF4FF
#define UI_C_SEL_FILL  0x2600F0FF
#define UI_C_SEL_BORDER 0xFF00F0FF
#define UI_C_TEAL      0xFF6FFBBE
#define UI_C_PURPLE    0xFFD0BCFF
#define UI_C_TRACK     0xFF31353F
#define UI_C_BAD       0xFFFFB4AB

static int ui_load_font(UiFont *f, const char *path) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return 0;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return 0; }
    long n = ftell(fp);
    if (n <= 0) { fclose(fp); return 0; }
    if (fseek(fp, 0, SEEK_SET) != 0) { fclose(fp); return 0; }
    f->data = (unsigned char *)malloc((size_t)n);
    if (!f->data) { fclose(fp); return 0; }
    if (fread(f->data, 1, (size_t)n, fp) != (size_t)n) {
        free(f->data); f->data = NULL; fclose(fp); return 0;
    }
    fclose(fp);
    int off = stbtt_GetFontOffsetForIndex(f->data, 0);
    f->ok = off >= 0 && stbtt_InitFont(&f->info, f->data, off);
    return f->ok;
}

void psx_shortcut_menu_init(const char *asset_dir) {
    if (s_ui_ready) return;
    snprintf(s_asset_dir, sizeof(s_asset_dir), "%s", asset_dir ? asset_dir : "");
    if (!s_asset_dir[0]) return;
    char p[640];
    struct { int idx; const char *file; } files[UI_FONT_COUNT] = {
        { UI_SANS_R,  "Inter-Regular.ttf" },
        { UI_SANS_SB, "Inter-SemiBold.ttf" },
        { UI_MONO_R,  "JetBrainsMono-Regular.ttf" },
        { UI_MONO_B,  "JetBrainsMono-Bold.ttf" },
        { UI_ICON,    "MaterialSymbolsOutlined-subset.ttf" },
    };
    int loaded = 0;
    for (int i = 0; i < UI_FONT_COUNT; i++) {
        snprintf(p, sizeof(p), "%s/%s", s_asset_dir, files[i].file);
        if (ui_load_font(&s_ui_font[files[i].idx], p)) loaded++;
    }
    s_ui_ready = loaded == UI_FONT_COUNT;
    if (!s_ui_ready)
        fprintf(stderr, "psxrecomp: menu fonts missing under %s (%d/%d); "
                        "using the legacy menu renderer\n",
                s_asset_dir, loaded, UI_FONT_COUNT);
    /* Optional box art (never shipped: game art is BYOD). */
    static const char *const covers[] = {
        "cover.png", "cover.jpg", "cover.jpeg"
    };
    for (size_t i = 0; i < sizeof(covers) / sizeof(covers[0]) && !s_cover_rgba; i++) {
        snprintf(p, sizeof(p), "%s/%s", s_asset_dir, covers[i]);
        if (psx_menu_cover_load(p, &s_cover_rgba, &s_cover_w, &s_cover_h)) {
            fprintf(stdout, "psxrecomp: menu cover art %s (%dx%d)\n",
                    covers[i], s_cover_w, s_cover_h);
        }
    }
}

void psx_shortcut_menu_set_viewport(int w, int h) {
    if (w < 320 || h < 240) return;
    if (w == s_view_w && h == s_view_h) return;
    s_view_w = w;
    s_view_h = h;
    s_dirty = 1;
}

/* ---------- primitives (source-over, alpha aware) ---------- */
static void ui_blend(int x, int y, uint32_t c) {
    if (x < 0 || y < 0 || x >= s_pw || y >= s_ph) return;
    unsigned sa = (c >> 24) & 0xFFu;
    if (!sa) return;
    uint32_t *d = &s_panel[y * s_pw + x];
    uint32_t dst = *d;
    unsigned da = (dst >> 24) & 0xFFu;
    unsigned inv = 255u - sa;
    unsigned r = (((c >> 16) & 0xFFu) * sa + ((dst >> 16) & 0xFFu) * inv) / 255u;
    unsigned g = (((c >> 8) & 0xFFu) * sa + ((dst >> 8) & 0xFFu) * inv) / 255u;
    unsigned b = ((c & 0xFFu) * sa + (dst & 0xFFu) * inv) / 255u;
    unsigned oa = sa + da * inv / 255u;
    *d = (oa << 24) | (r << 16) | (g << 8) | b;
}

static void ui_rect(int x, int y, int w, int h, uint32_t col) {
    if (w <= 0 || h <= 0) return;
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > s_pw ? s_pw : x + w;
    int y1 = y + h > s_ph ? s_ph : y + h;
    for (int yy = y0; yy < y1; yy++)
        for (int xx = x0; xx < x1; xx++) ui_blend(xx, yy, col);
}

/* Rounded rect with 1px analytic anti-aliasing. radius<0 => pill. */
static void ui_round_rect(int x, int y, int w, int h, int r, uint32_t col) {
    if (w <= 0 || h <= 0) return;
    if (r < 0) r = (w < h ? w : h) / 2;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    float cx = (float)x + (float)w * 0.5f;
    float cy = (float)y + (float)h * 0.5f;
    float hx = (float)w * 0.5f - (float)r;
    float hy = (float)h * 0.5f - (float)r;
    for (int yy = y; yy < y + h; yy++) {
        for (int xx = x; xx < x + w; xx++) {
            float dx = fabsf((float)xx + 0.5f - cx) - hx;
            float dy = fabsf((float)yy + 0.5f - cy) - hy;
            if (dx < 0.f) dx = 0.f;
            if (dy < 0.f) dy = 0.f;
            float d = sqrtf(dx * dx + dy * dy) - (float)r;
            float cov = 0.5f - d;
            if (cov <= 0.f) continue;
            if (cov > 1.f) cov = 1.f;
            unsigned a = (unsigned)((float)((col >> 24) & 0xFFu) * cov);
            ui_blend(xx, yy, (col & 0x00FFFFFFu) | (a << 24));
        }
    }
}

/* Stroke a rounded-rect ring of width `bw` (anti-aliased). The fill is drawn
 * first and the ring on top: drawing the ring as a filled rect under a
 * translucent fill made every selected card read as solid accent colour. */
static void ui_ring(int x, int y, int w, int h, int r, uint32_t col, int bw) {
    if (w <= 0 || h <= 0 || bw <= 0) return;
    if (r < 0) r = (w < h ? w : h) / 2;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    float cx = (float)x + (float)w * 0.5f;
    float cy = (float)y + (float)h * 0.5f;
    float hx = (float)w * 0.5f - (float)r;
    float hy = (float)h * 0.5f - (float)r;
    float fw = (float)bw;
    for (int yy = y; yy < y + h; yy++) {
        for (int xx = x; xx < x + w; xx++) {
            float dx = fabsf((float)xx + 0.5f - cx) - hx;
            float dy = fabsf((float)yy + 0.5f - cy) - hy;
            if (dx < 0.f) dx = 0.f;
            if (dy < 0.f) dy = 0.f;
            float d = sqrtf(dx * dx + dy * dy) - (float)r;   /* <0 inside */
            if (d > 0.5f) continue;                          /* outside */
            float cov = 0.5f - d;                            /* outer edge AA */
            float inner = d + fw;                            /* <0 => ring body */
            if (-inner > 0.5f) continue;                     /* too far inside */
            if (cov > -inner) cov = -inner;
            if (cov <= 0.f) continue;
            if (cov > 1.f) cov = 1.f;
            unsigned a = (unsigned)((float)((col >> 24) & 0xFFu) * cov);
            ui_blend(xx, yy, (col & 0x00FFFFFFu) | (a << 24));
        }
    }
}

static void ui_card(int x, int y, int w, int h, int r, uint32_t fill,
                    uint32_t border, int bw) {
    ui_round_rect(x, y, w, h, r, fill);
    if (bw > 0) ui_ring(x, y, w, h, r, border, bw);
}

/* ---------- text ---------- */
static const char *ui_next_cp(const char *s, int *cp) {
    const unsigned char *p = (const unsigned char *)s;
    if (!*p) { *cp = 0; return NULL; }
    if (p[0] < 0x80) { *cp = p[0]; return s + 1; }
    if ((p[0] & 0xE0) == 0xC0 && p[1]) { *cp = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F); return s + 2; }
    if ((p[0] & 0xF0) == 0xE0 && p[1] && p[2]) {
        *cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F); return s + 3;
    }
    if ((p[0] & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) {
        *cp = ((p[0] & 0x07) << 18) | ((p[1] & 0x3F) << 12) |
              ((p[2] & 0x3F) << 6) | (p[3] & 0x3F); return s + 4;
    }
    *cp = '?'; return s + 1;
}

static float ui_scale(int font, int px) {
    return stbtt_ScaleForPixelHeight(&s_ui_font[font].info, (float)px);
}

static int ui_text_w(int font, int px, const char *s, float track) {
    if (!s_ui_ready || !s) return 0;
    float sc = ui_scale(font, px);
    float w = 0.f;
    int cp;
    while ((s = ui_next_cp(s, &cp)) != NULL && cp) {
        int adv = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(&s_ui_font[font].info, cp, &adv, &lsb);
        w += (float)adv * sc + track;
    }
    return (int)(w + 0.5f);
}

static void ui_draw_text(int font, int px, int x, int baseline, uint32_t col,
                         const char *s, float track) {
    if (!s_ui_ready || !s) return;
    float sc = ui_scale(font, px);
    int cp;
    int pen = x;
    while ((s = ui_next_cp(s, &cp)) != NULL && cp) {
        int adv = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(&s_ui_font[font].info, cp, &adv, &lsb);
        int x0, y0, x1, y1;
        stbtt_GetCodepointBitmapBox(&s_ui_font[font].info, cp, sc, sc,
                                    &x0, &y0, &x1, &y1);
        int gw = x1 - x0, gh = y1 - y0;
        if (gw > 0 && gh > 0 && gw <= 96 && gh <= 96) {
            unsigned char bmp[96 * 96];
            stbtt_MakeCodepointBitmap(&s_ui_font[font].info, bmp, gw, gh, gw,
                                      sc, sc, cp);
            for (int j = 0; j < gh; j++) {
                for (int i = 0; i < gw; i++) {
                    unsigned a = bmp[j * gw + i];
                    if (!a) continue;
                    unsigned ca = (unsigned)(((col >> 24) & 0xFFu) * a / 255u);
                    ui_blend(pen + x0 + i, baseline + y0 + j,
                             (col & 0x00FFFFFFu) | (ca << 24));
                }
            }
        }
        pen += (int)((float)adv * sc + track + 0.5f);
    }
}

static int ui_baseline_center(int font, int px, int cy) {
    if (!s_ui_ready) return cy;
    float sc = ui_scale(font, px);
    int asc = 0, desc = 0, gap = 0;
    stbtt_GetFontVMetrics(&s_ui_font[font].info, &asc, &desc, &gap);
    int h = (int)((float)(asc - desc) * sc);
    return cy - h / 2 + (int)((float)asc * sc);
}

/* Tail-ellipsis fitted to max px. */
static void ui_text_fitted(int font, int px, int x, int baseline, uint32_t col,
                           const char *s, int maxw, float track) {
    if (!s || maxw <= 0) return;
    if (ui_text_w(font, px, s, track) <= maxw) {
        ui_draw_text(font, px, x, baseline, col, s, track);
        return;
    }
    char buf[512];
    int n = (int)strlen(s);
    int keep = n;
    while (keep > 0) {
        snprintf(buf, sizeof(buf), "...%s", s + (n - keep));
        if (ui_text_w(font, px, buf, track) <= maxw) break;
        keep--;
    }
    if (keep <= 0) {
        snprintf(buf, sizeof(buf), "...");
    }
    ui_draw_text(font, px, x, baseline, col, buf, track);
}

/* Draw a material-symbols glyph centred in a box. */
static void ui_icon_box(int bx, int by, int bw, int bh, int font_px,
                        uint32_t col, int cp) {
    if (!s_ui_ready) return;
    float sc = ui_scale(UI_ICON, font_px);
    int adv = 0, lsb = 0;
    stbtt_GetCodepointHMetrics(&s_ui_font[UI_ICON].info, cp, &adv, &lsb);
    int asc = 0, desc = 0, gap = 0;
    stbtt_GetFontVMetrics(&s_ui_font[UI_ICON].info, &asc, &desc, &gap);
    int x0, y0, x1, y1;
    stbtt_GetCodepointBitmapBox(&s_ui_font[UI_ICON].info, cp, sc, sc,
                                &x0, &y0, &x1, &y1);
    int gw = x1 - x0, gh = y1 - y0;
    /* Centre the glyph's advance box horizontally and its em box vertically. */
    int pen = bx + (bw - (int)((float)adv * sc + 0.5f)) / 2;
    int baseline = by + bh / 2 + (int)((float)(asc + desc) * sc * 0.5f);
    int gx = pen + x0;
    int gy = baseline + y0;
    if (gw > 0 && gh > 0 && gw <= 96 && gh <= 96) {
        unsigned char bmp[96 * 96];
        stbtt_MakeCodepointBitmap(&s_ui_font[UI_ICON].info, bmp, gw, gh, gw,
                                  sc, sc, cp);
        for (int j = 0; j < gh; j++)
            for (int i = 0; i < gw; i++) {
                unsigned a = bmp[j * gw + i];
                if (!a) continue;
                unsigned ca = (unsigned)(((col >> 24) & 0xFFu) * a / 255u);
                ui_blend(gx + i, baseline + j, (col & 0x00FFFFFFu) | (ca << 24));
            }
    }
}

/* Category/page icons (Material Symbols codepoints from the subset). */
static int ui_cat_icon(int cat) {
    switch (cat) {
    case 1: return 0xEB97; /* display_settings */
    case 2: return 0xEA28; /* sports_esports */
    default: return 0xE338; /* videogame_asset */
    }
}
static int ui_page_icon(int page) {
    switch (page) {
    case PSM_PAGE_VIDEO: return 0xEB97;
    case PSM_PAGE_CONTROLLER: case PSM_PAGE_PADKEYS: return 0xE30F; /* gamepad */
    case PSM_PAGE_KEYS: return 0xE312; /* keyboard */
    case PSM_PAGE_MEMCARDS: return 0xE623; /* sd_card */
    case PSM_PAGE_PERF: return 0xE9E4; /* speed */
    default: return 0xE161; /* save */
    }
}

static void ui_chip(int x, int y, int h, uint32_t fill, uint32_t border,
                    const char *text, int px, uint32_t fg) {
    int pad = px / 2;
    int tw = ui_text_w(UI_MONO_B, px, text, 1.0f);
    int w = tw + pad * 2;
    int r = h / 2 > 8 ? 8 : h / 2;
    ui_card(x, y, w, h, r, fill, border, 1);
    int ty = ui_baseline_center(UI_MONO_B, px, y + h / 2);
    ui_draw_text(UI_MONO_B, px, x + pad, ty, fg, text, 1.0f);
}
static int ui_chip_w(const char *text, int px) {
    return ui_text_w(UI_MONO_B, px, text, 1.0f) + px;
}

/* Draw the optional cover art "object-fit: cover" inside a rounded box. */
static void ui_cover(int bx, int by, int bw, int bh, int radius) {
    if (!s_cover_rgba || s_cover_w <= 0 || s_cover_h <= 0 || bw <= 0 || bh <= 0) return;
    float sx = (float)bw / (float)s_cover_w;
    float sy = (float)bh / (float)s_cover_h;
    float sc = sx > sy ? sx : sy;
    float src_w = (float)bw / sc, src_h = (float)bh / sc;
    float ox = ((float)s_cover_w - src_w) * 0.5f;
    float oy = ((float)s_cover_h - src_h) * 0.5f;
    float cx = (float)bx + (float)bw * 0.5f;
    float cy = (float)by + (float)bh * 0.5f;
    float hx = (float)bw * 0.5f - (float)radius;
    float hy = (float)bh * 0.5f - (float)radius;
    for (int y = 0; y < bh; y++) {
        for (int x = 0; x < bw; x++) {
            float dx = fabsf((float)(bx + x) + 0.5f - cx) - hx;
            float dy = fabsf((float)(by + y) + 0.5f - cy) - hy;
            if (dx < 0.f) dx = 0.f;
            if (dy < 0.f) dy = 0.f;
            float d = sqrtf(dx * dx + dy * dy) - (float)radius;
            float cov = 0.5f - d;
            if (cov <= 0.f) continue;
            if (cov > 1.f) cov = 1.f;
            int sxp = (int)(ox + ((float)x + 0.5f) / sc);
            int syp = (int)(oy + ((float)y + 0.5f) / sc);
            if (sxp < 0) sxp = 0;
            if (syp < 0) syp = 0;
            if (sxp >= s_cover_w) sxp = s_cover_w - 1;
            if (syp >= s_cover_h) syp = s_cover_h - 1;
            const unsigned char *p = s_cover_rgba + ((size_t)syp * (size_t)s_cover_w + (size_t)sxp) * 4u;
            unsigned a = (unsigned)((float)p[3] * cov);
            ui_blend(bx + x, by + y, (a << 24) | ((unsigned)p[0] << 16) |
                                      ((unsigned)p[1] << 8) | (unsigned)p[2]);
        }
    }
}

static void rasterize_panel_modern(void) {
    int W = s_pw, H = s_ph;
    float s = (float)H / 1080.0f;
    if (s < 0.75f) s = 0.75f;
    if (s > 2.0f) s = 2.0f;
#define S(v) ((int)((float)(v) * s + 0.5f))
    int M = S(24);
    int cat = psx_shortcut_menu_category();

    /* Every redraw must start from a clean buffer: the scrim and the card
     * fills are translucent source-over blends, so painting over the previous
     * frame left the old page's rows ghosting behind the new one. */
    memset(s_panel, 0, (size_t)W * (size_t)H * sizeof(uint32_t));

    ui_rect(0, 0, W, H, UI_C_SCRIM);

    /* ---- sidebar ---- */
    int sbx = M, sby = M, sbw = S(300), sbh = H - 2 * M;
    ui_card(sbx, sby, sbw, sbh, S(16), UI_C_SIDEBAR, UI_C_BORDER, 1);

    /* brand */
    {
        int bx = sbx + S(12), by = sby + S(12), bw = sbw - S(24), bh = S(64);
        ui_card(bx, by, bw, bh, S(12), UI_C_CARD_HI, UI_C_BORDER, 1);
        int ibw = s_cover_rgba ? S(46) : S(44);
        int ibh = s_cover_rgba ? S(52) : S(44);
        int ix = bx + S(10), iy = by + (bh - ibh) / 2;
        ui_card(ix, iy, ibw, ibh, S(9), UI_C_ELEV, 0x667DF4FFu, 1);
        if (s_cover_rgba)
            ui_cover(ix, iy, ibw, ibh, S(9));
        else
            ui_icon_box(ix, iy, ibw, ibh, S(24), UI_C_CYAN_SOFT, 0xE019 /* album */);
        int ib = ibw;
        int tx = ix + ib + S(12);
        int tmax = bx + bw - S(10) - tx;
        ui_text_fitted(UI_SANS_SB, S(15), tx,
                       ui_baseline_center(UI_SANS_SB, S(15), by + S(24)),
                       UI_C_TEXT, s_badge_name[0] ? s_badge_name : "DW7", tmax, 0.2f);
        ui_text_fitted(UI_MONO_R, S(10), tx,
                       ui_baseline_center(UI_MONO_R, S(10), by + S(46)),
                       UI_C_TEAL, s_badge_sub[0] ? s_badge_sub : "SLUS-01206", tmax, 1.2f);
    }

    /* section label */
    {
        int lx = sbx + S(18), ly = sby + S(96);
        char up[32]; int k = 0;
        const char *t = "SHORTCUTS";
        for (; t[k] && k < 31; k++) up[k] = (char)((t[k] >= 'a' && t[k] <= 'z') ? t[k] - 32 : t[k]);
        up[k] = 0;
        ui_draw_text(UI_MONO_B, S(10), lx,
                     ui_baseline_center(UI_MONO_B, S(10), ly + S(8)), UI_C_MUTED, up, 2.0f);
    }

    /* tabs */
    {
        const char *names[3] = { "GAME & SAVES", "VIDEO", "CONTROLLER" };
        for (int i = 0; i < 3; i++) {
            int tx = sbx + S(12);
            int ty = sby + S(112) + i * S(66);
            int tw = sbw - S(24);
            int th = S(56);
            int active = (cat == i);
            ui_card(tx, ty, tw, th, S(10),
                    active ? UI_C_SEL_FILL : UI_C_CARD,
                    active ? UI_C_SEL_BORDER : UI_C_BORDER, 1);
            int ib = S(34);
            int ix = tx + S(10);
            int iy = ty + (th - ib) / 2;
            ui_card(ix, iy, ib, ib, S(8),
                    active ? 0x4000F0FFu : UI_C_ELEV,
                    0, 0);
            ui_icon_box(ix, iy, ib, ib, S(20),
                        active ? UI_C_CYAN_SOFT : (i == 2 ? UI_C_PURPLE : UI_C_MUTED),
                        ui_cat_icon(i));
            ui_text_fitted(UI_SANS_SB, S(13), ix + ib + S(10),
                           ui_baseline_center(UI_SANS_SB, S(13), ty + th / 2),
                           active ? UI_C_CYAN_SOFT : UI_C_TEXT,
                           names[i], tx + tw - S(10) - (ix + ib + S(10)), 0.3f);
        }
    }

    /* quick keys */
    {
        int qy = sby + S(112) + 3 * S(66) + S(8);
        ui_rect(sbx + S(16), qy, sbw - S(32), 1, UI_C_BORDER_HI);
        qy += S(14);
        ui_draw_text(UI_MONO_B, S(10), sbx + S(18),
                     ui_baseline_center(UI_MONO_B, S(10), qy + S(8)),
                     UI_C_MUTED, "QUICK KEYS", 2.0f);
        qy += S(22);
        static const char *keys[4][2] = {
            { "F1", "MENU" }, { "F7", "SAVE STATES" },
            { "F6", "SCANLINES" }, { "F9", "FAST FWD" } };
        for (int i = 0; i < 4; i++) {
            int rowy = qy + i * S(26);
            int kw = ui_text_w(UI_MONO_B, S(10), keys[i][0], 1.0f) + S(12);
            ui_card(sbx + S(18), rowy + S(4), kw, S(18), S(5),
                    UI_C_CARD_HI, UI_C_BORDER, 1);
            ui_draw_text(UI_MONO_B, S(10), sbx + S(18) + S(6),
                         ui_baseline_center(UI_MONO_B, S(10), rowy + S(13)),
                         UI_C_CYAN_SOFT, keys[i][0], 1.0f);
            ui_draw_text(UI_MONO_R, S(10), sbx + S(18) + kw + S(8),
                         ui_baseline_center(UI_MONO_R, S(10), rowy + S(13)),
                         UI_C_MUTED, keys[i][1], 1.0f);
        }
    }

    /* footer */
    ui_draw_text(UI_MONO_R, S(10), sbx + S(18),
                 sby + sbh - S(22), UI_C_DIM, "F1 CLOSE", 1.0f);

    /* ---- content ---- */
    int cx = sbx + sbw + S(16);
    int cy = M;
    int cw = W - cx - M;
    int ch = H - 2 * M;

    /* header */
    {
        int hh = S(72);
        ui_card(cx, cy, cw, hh, S(14), UI_C_CARD, UI_C_BORDER, 1);
        int ib = S(44);
        int ix = cx + S(12), iy = cy + (hh - ib) / 2;
        ui_card(ix, iy, ib, ib, S(10), UI_C_ELEV, 0x667DF4FFu, 1);
        ui_icon_box(ix, iy, ib, ib, S(24), UI_C_CYAN_SOFT, ui_page_icon(s_page));
        int tx = ix + ib + S(14);
        uint32_t tcol = (cat == 2) ? UI_C_PURPLE : UI_C_CYAN_SOFT;
        ui_text_fitted(UI_SANS_SB, S(20), tx,
                       ui_baseline_center(UI_SANS_SB, S(20), cy + hh / 2),
                       UI_C_TEXT, s_title[0] ? s_title : "MENU",
                       cw - (tx - cx) - S(24) - (s_tag[0] ? ui_chip_w(s_tag, S(11)) + S(16) : 0),
                       0.2f);
        if (s_tag[0]) {
            int pxx = S(11);
            int tw = ui_text_w(UI_MONO_B, pxx, s_tag, 1.0f) + pxx;
            int chipx = cx + cw - S(14) - tw;
            ui_chip(chipx, cy + (hh - S(24)) / 2, S(24), UI_C_CARD_HI,
                    UI_C_BORDER, s_tag, pxx, tcol);
        }
        cy += hh + S(14);
    }

    /* rows */
    {
        int hint_h = S(28);
        int area_h = H - M - cy - hint_h;
        int n = s_row_count > 0 ? s_row_count : 1;
        int gap = S(8);
        int rh = S(52);
        if (rh < S(36)) rh = S(36);
        if (n * (rh + gap) - gap > area_h) {
            gap = S(4);
            rh = (area_h - (n - 1) * gap) / (n > 0 ? n : 1);
            if (rh < S(30)) rh = S(30);
        }
        for (int i = 0; i < s_row_count; i++) {
            const PsmRow *r = &s_rows[i];
            int y = cy + i * (rh + gap);
            if (y + rh > H - M - hint_h) break;
            int sel = (i == s_selected) && r->enabled;
            ui_card(cx, y, cw, rh, S(10),
                    sel ? UI_C_SEL_FILL : UI_C_CARD,
                    sel ? UI_C_SEL_BORDER : UI_C_BORDER, 1);
            int lx = cx + S(16);
            int lab_r = lx;
            uint32_t fg = !r->enabled ? UI_C_DIM : (sel ? 0xFFFFFFFFu : UI_C_TEXT);
            int lpx = S(13);
            int lbase = ui_baseline_center(sel ? UI_SANS_SB : UI_SANS_R, lpx, y + rh / 2);
            ui_text_fitted(sel ? UI_SANS_SB : UI_SANS_R, lpx, lx, lbase, fg,
                           r->label, cw - S(220), 0.2f);
            lab_r = lx + ui_text_w(sel ? UI_SANS_SB : UI_SANS_R, lpx, r->label, 0.2f) + S(12);

            if (r->value && r->value[0]) {
                int vpx = S(11);
                int vmax = cx + cw - S(14) - lab_r - S(8);
                if (vmax < S(40)) vmax = S(40);
                int tw = ui_text_w(UI_MONO_R, vpx, r->value, 1.0f);
                int vw = tw < vmax ? tw : vmax;
                uint32_t vfg = UI_C_MUTED;
                if (toggle_style(r->value)) vfg = UI_C_TEAL;
                else if (!strcmp(r->value, "OFF")) vfg = UI_C_DIM;
                if (sel) vfg = UI_C_CYAN;
                int pillh = S(24);
                int pillx = cx + cw - S(14) - vw - S(10);
                if (pillx < lab_r) pillx = lab_r;
                ui_card(pillx, y + (rh - pillh) / 2, vw + S(20), pillh, S(6),
                        UI_C_CARD_HI, UI_C_BORDER, 1);
                ui_text_fitted(UI_MONO_R, vpx, pillx + S(10),
                               ui_baseline_center(UI_MONO_R, vpx, y + rh / 2),
                               vfg, r->value, vmax, 1.0f);
            }
        }
    }

    /* hint */
    if (s_hint[0])
        ui_draw_text(UI_MONO_R, S(10), cx + S(2), H - M - S(10),
                     UI_C_MUTED, s_hint, 1.0f);

    /* capture dialog */
    if (s_capturing[0]) {
        int dw = S(520), dh = S(150);
        if (dw > W - S(80)) dw = W - S(80);
        int dx = (W - dw) / 2, dy = (H - dh) / 2;
        ui_rect(0, 0, W, H, 0x66000000);
        ui_card(dx, dy, dw, dh, S(16), UI_C_CARD_HI, UI_C_SEL_BORDER, 1);
        ui_rect(dx + S(16), dy, dw - S(32), S(3), UI_C_CYAN);
        ui_text_fitted(UI_SANS_SB, S(16), dx + S(22),
                       ui_baseline_center(UI_SANS_SB, S(16), dy + S(36)),
                       UI_C_TEXT, s_capturing, dw - S(44), 0.2f);
        ui_draw_text(UI_MONO_R, S(11), dx + S(22),
                     ui_baseline_center(UI_MONO_R, S(11), dy + S(78)),
                     UI_C_MUTED, "PRESS A KEY OR BUTTON", 1.0f);
        ui_draw_text(UI_MONO_R, S(11), dx + S(22),
                     ui_baseline_center(UI_MONO_R, S(11), dy + S(102)),
                     UI_C_DIM, "ESC CANCELS", 1.0f);
    }

    s_dirty = 0;
#undef S
}

static int ui_ensure_buffer(int w, int h) {
    if (w <= 0 || h <= 0) return 0;
    if (s_panel && s_pw == w && s_ph == h) return 1;
    uint32_t *p = (uint32_t *)realloc(s_panel, (size_t)w * (size_t)h * sizeof(uint32_t));
    if (!p) return 0;
    s_panel = p;
    s_pw = w;
    s_ph = h;
    memset(s_panel, 0, (size_t)w * (size_t)h * sizeof(uint32_t));
    s_dirty = 1;
    return 1;
}

int psx_shortcut_menu_overlay_image(const uint32_t **pixels, int *w, int *h)
{
    if (!s_open) {
        if (pixels) *pixels = NULL;
        if (w) *w = 0;
        if (h) *h = 0;
        return 0;
    }
    if (s_ui_ready) {
        int tw = s_view_w > 0 ? s_view_w : 1280;
        int th = s_view_h > 0 ? s_view_h : 720;
        if (ui_ensure_buffer(tw, th)) {
            if (s_dirty) rasterize_panel_modern();
            if (pixels) *pixels = s_panel;
            if (w) *w = s_pw;
            if (h) *h = s_ph;
            return 1;
        }
    }
    /* Legacy fallback (bitmap font). */
    if (!ui_ensure_buffer(PSM_W, PSM_H)) {
        if (pixels) *pixels = NULL;
        if (w) *w = 0;
        if (h) *h = 0;
        return 0;
    }
    if (s_dirty) rasterize_panel_legacy();
    if (pixels) *pixels = s_panel;
    if (w) *w = PSM_W;
    if (h) *h = PSM_H;
    return 1;
}
