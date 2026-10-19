/* psx_shortcut_menu.c - in-game shortcut menu.
 *
 * A host-drawn, full-screen menu opened from within the game (default F1).
 * Two pages: quick actions (save states, disc, display toggles, screenshot,
 * quit) and a virtual memory-card manager (format / import / export the
 * slot .mcd images). Rendering mirrors psx_savestate_menu.c so it composites
 * through the same full-screen host-overlay slot.
 */

#include "psx_shortcut_menu.h"

#include "host_keymap.h"
#include "memcard.h"
#include "savestate.h"

#include <stdio.h>
#include <string.h>

#define PSM_W 640
#define PSM_H 480
#define PSM_ROW_H 40
#define PSM_ROW_GAP 4
#define PSM_ROWS_X 60
#define PSM_ROWS_W 520
#define PSM_ROWS_Y 96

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

/* Actions page row table. */
typedef struct { int action; const char *label; } PsmRow;
static const PsmRow kActions[] = {
    { PSM_ACT_QUICK_SAVE,   "QUICK SAVE (SLOT 1)" },
    { PSM_ACT_QUICK_LOAD,   "QUICK LOAD (SLOT 1)" },
    { PSM_ACT_SAVE_MENU,    "SAVE STATES..." },
    { PSM_ACT_MEMCARDS,     "MEMORY CARDS..." },
    { PSM_ACT_DISC,         "CHANGE DISC" },
    { PSM_ACT_SCANLINES,    "SCANLINES" },
    { PSM_ACT_FASTFWD,      "FAST FORWARD" },
    { PSM_ACT_FULLSCREEN,   "FULLSCREEN" },
    { PSM_ACT_QUIT,         "QUIT TO DESKTOP" },
};
static const PsmRow kMemcards[] = {
    { PSM_ACT_NONE,         "CARD 1" },
    { PSM_ACT_NONE,         "CARD 2" },
    { PSM_ACT_MC_FORMAT1,   "FORMAT CARD 1" },
    { PSM_ACT_MC_FORMAT2,   "FORMAT CARD 2" },
    { PSM_ACT_MC_IMPORT1,   "IMPORT CARD 1 (.MCD)..." },
    { PSM_ACT_MC_EXPORT1,   "EXPORT CARD 1 (.MCD)..." },
    { PSM_ACT_MC_IMPORT2,   "IMPORT CARD 2 (.MCD)..." },
    { PSM_ACT_MC_EXPORT2,   "EXPORT CARD 2 (.MCD)..." },
    { PSM_ACT_MC_BACK,      "BACK" },
};

static int s_open;
static int s_page;         /* 0 = actions, 1 = memory cards */
static int s_selected;
static int s_dirty = 1;
static uint32_t s_panel[PSM_W * PSM_H];

/* Host status. */
static int s_scanlines, s_fastfwd, s_fullscreen;
static int s_disc_count = 1, s_disc_mounted = 1;
static char s_card[2][512];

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

static int rows_count(void)
{
    if (s_page == 1) return (int)(sizeof(kMemcards) / sizeof(kMemcards[0]));
    return (int)(sizeof(kActions) / sizeof(kActions[0]));
}

static const PsmRow *rows_table(void)
{
    return (s_page == 1) ? kMemcards : kActions;
}

/* Human-readable one-line summary of a .mcd path, e.g. "3/15 BLOCKS". */
static void card_status(const char *path, char *out, size_t cap)
{
    MemcardSummary s;
    if (!out || cap == 0) return;
    if (!path || !path[0]) { snprintf(out, cap, "EMPTY"); return; }
    memcard_summary_path(path, &s);
    if (!s.exists)      { snprintf(out, cap, "NO FILE"); return; }
    if (!s.valid)       { snprintf(out, cap, "INVALID"); return; }
    snprintf(out, cap, "%d/15 BLOCKS USED", s.used_blocks);
}

static const char *onoff(int v) { return v ? "ON" : "OFF"; }

static void row_value(int action, char *out, size_t cap)
{
    switch (action) {
    case PSM_ACT_SCANLINES:  snprintf(out, cap, "%s", onoff(s_scanlines)); break;
    case PSM_ACT_FASTFWD:    snprintf(out, cap, "%s", onoff(s_fastfwd)); break;
    case PSM_ACT_FULLSCREEN: snprintf(out, cap, "%s", onoff(s_fullscreen)); break;
    case PSM_ACT_DISC:
        if (s_disc_count > 1)
            snprintf(out, cap, "DISC %d/%d", s_disc_mounted, s_disc_count);
        else
            snprintf(out, cap, "SINGLE DISC");
        break;
    default: out[0] = '\0'; break;
    }
}

static void rasterize_panel(void)
{
    int i, n = rows_count();
    char buf[128], key[32];

    for (i = 0; i < PSM_W * PSM_H; i++)
        s_panel[i] = 0xE00B0D14u;

    fill_rect(s_panel, 0, 0, PSM_W, 74, 0xE0171B25u);
    draw_text(s_panel, 28, 22, "DW7 SHORTCUT MENU", 0xFFFFD24Du, 2);
    host_keymap_label(HOST_KEYMAP_SHORTCUT_MENU, key, sizeof(key));
    snprintf(buf, sizeof(buf), "%s TOGGLE", key[0] ? key : "F1");
    draw_text(s_panel, 420, 28, buf, 0xFFB8BDC8u, 1);

    for (i = 0; i < n; i++) {
        const PsmRow *r = &rows_table()[i];
        int y = PSM_ROWS_Y + i * (PSM_ROW_H + PSM_ROW_GAP);
        int sel = (i == s_selected);
        int is_info = (s_page == 1 && i < 2) || (r->action == PSM_ACT_NONE);
        uint32_t bg = sel ? 0xFF3A2F12u : 0xFF141822u;
        uint32_t fg = sel ? 0xFFFFD24Du : 0xFFDDE1E8u;
        char val[128];

        fill_rect(s_panel, PSM_ROWS_X, y, PSM_ROWS_W, PSM_ROW_H, bg);
        stroke_rect(s_panel, PSM_ROWS_X, y, PSM_ROWS_W, PSM_ROW_H,
                    sel ? 0xFFFFD24Du : 0xFF262D3Au);

        if (s_page == 1 && i < 2) {
            /* Card info rows: label + summary. */
            draw_text(s_panel, PSM_ROWS_X + 16, y + 6, r->label, fg, 1);
            card_status(s_card[i], val, sizeof(val));
            draw_text(s_panel, PSM_ROWS_X + 16, y + 20, val, 0xFF9AA3B2u, 1);
        } else {
            draw_text(s_panel, PSM_ROWS_X + 16, y + 14, r->label, fg, 1);
            row_value(r->action, val, sizeof(val));
            if (val[0])
                draw_text(s_panel, PSM_ROWS_X + PSM_ROWS_W - 16 - (int)strlen(val) * 8,
                          y + 14, val, sel ? 0xFFFFE7A0u : 0xFF9AA3B2u, 1);
        }
        if (sel && !is_info)
            draw_text(s_panel, PSM_ROWS_X + 6, y + 14, ">", 0xFFFFD24Du, 1);
    }

    fill_rect(s_panel, 0, PSM_H - 44, PSM_W, 44, 0xE0171B25u);
    draw_text(s_panel, 28, PSM_H - 30,
              "UP/DOWN MOVE   ENTER/X SELECT   ESC/B BACK", 0xFFB8BDC8u, 1);
    s_dirty = 0;
}

void psx_shortcut_menu_set_open(int open)
{
    if (s_open != (open ? 1 : 0)) {
        s_open = open ? 1 : 0;
        if (s_open) { s_page = 0; s_selected = 0; }
        s_dirty = 1;
    }
}

int psx_shortcut_menu_is_open(void) { return s_open; }
int psx_shortcut_menu_page(void)    { return s_page; }
int psx_shortcut_menu_selected(void){ return s_selected; }
int psx_shortcut_menu_count(void)   { return rows_count(); }

int psx_shortcut_menu_action_at(int index)
{
    int n = rows_count();
    if (index < 0 || index >= n) return PSM_ACT_NONE;
    return rows_table()[index].action;
}

int psx_shortcut_menu_action(void)
{
    return psx_shortcut_menu_action_at(s_selected);
}

void psx_shortcut_menu_move(int delta)
{
    int n = rows_count();
    if (n <= 0) return;
    s_selected += delta;
    while (s_selected < 0) s_selected += n;
    while (s_selected >= n) s_selected -= n;
    s_dirty = 1;
}

void psx_shortcut_menu_set_page(int page)
{
    s_page = (page == 1) ? 1 : 0;
    s_selected = 0;
    s_dirty = 1;
}

void psx_shortcut_menu_refresh(void) { s_dirty = 1; }

void psx_shortcut_menu_set_status(int scanlines_on, int fastfwd_on,
                                  int fullscreen_on, int disc_count,
                                  int disc_mounted)
{
    s_scanlines = scanlines_on ? 1 : 0;
    s_fastfwd = fastfwd_on ? 1 : 0;
    s_fullscreen = fullscreen_on ? 1 : 0;
    s_disc_count = disc_count > 0 ? disc_count : 1;
    s_disc_mounted = disc_mounted > 0 ? disc_mounted : 1;
    s_dirty = 1;
}

void psx_shortcut_menu_set_memcard_paths(const char *slot1, const char *slot2)
{
    snprintf(s_card[0], sizeof(s_card[0]), "%s", slot1 ? slot1 : "");
    snprintf(s_card[1], sizeof(s_card[1]), "%s", slot2 ? slot2 : "");
    s_dirty = 1;
}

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
