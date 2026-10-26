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
static uint32_t s_panel[PSM_W * PSM_H];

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
    case PSM_PAGE_VIDEO: return 1;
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

static void rasterize_panel(void)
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

int psx_shortcut_menu_overlay_image(const uint32_t **pixels, int *w, int *h)
{
    if (!s_open) {
        if (pixels) *pixels = NULL;
        if (w) *w = 0;
        if (h) *h = 0;
        return 0;
    }
    if (s_dirty) rasterize_panel();
    if (pixels) *pixels = s_panel;
    if (w) *w = PSM_W;
    if (h) *h = PSM_H;
    return 1;
}
