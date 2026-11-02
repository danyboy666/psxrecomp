/* psx_ui.c - shared Modern-UI toolkit.
 *
 * Canvas-based primitives + stb_truetype text so overlays can render at the
 * drawable size. Ported from the in-game shortcut menu renderer so every
 * host overlay (save states, rewind) matches its look.
 */

#include "psx_ui.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STB_TRUETYPE_IMPLEMENTATION
#include "../third_party/stb_truetype.h"

typedef struct {
    unsigned char *data;
    stbtt_fontinfo info;
    int ok;
} UiFont;

static UiFont s_font[PSX_UI_FONT_COUNT];
static int    s_ready;
static char   s_asset_dir[512];

static int load_font(UiFont *f, const char *path)
{
    FILE *fp = fopen(path, "rb");
    long n;
    int off;
    if (!fp) return 0;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return 0; }
    n = ftell(fp);
    if (n <= 0) { fclose(fp); return 0; }
    if (fseek(fp, 0, SEEK_SET) != 0) { fclose(fp); return 0; }
    f->data = (unsigned char *)malloc((size_t)n);
    if (!f->data) { fclose(fp); return 0; }
    if (fread(f->data, 1, (size_t)n, fp) != (size_t)n) {
        free(f->data);
        f->data = NULL;
        fclose(fp);
        return 0;
    }
    fclose(fp);
    off = stbtt_GetFontOffsetForIndex(f->data, 0);
    f->ok = off >= 0 && stbtt_InitFont(&f->info, f->data, off);
    return f->ok;
}

int psx_ui_init(const char *asset_dir)
{
    static const struct { int idx; const char *file; } files[PSX_UI_FONT_COUNT] = {
        { PSX_UI_SANS_R,  "Inter-Regular.ttf" },
        { PSX_UI_SANS_SB, "Inter-SemiBold.ttf" },
        { PSX_UI_MONO_R,  "JetBrainsMono-Regular.ttf" },
        { PSX_UI_MONO_B,  "JetBrainsMono-Bold.ttf" },
        { PSX_UI_ICON,    "MaterialSymbolsOutlined-subset.ttf" },
    };
    char p[640];
    int loaded = 0;

    if (s_ready) return 1;
    snprintf(s_asset_dir, sizeof(s_asset_dir), "%s", asset_dir ? asset_dir : "");
    if (!s_asset_dir[0]) return 0;
    for (int i = 0; i < PSX_UI_FONT_COUNT; i++) {
        snprintf(p, sizeof(p), "%s/%s", s_asset_dir, files[i].file);
        if (load_font(&s_font[files[i].idx], p)) loaded++;
    }
    s_ready = loaded == PSX_UI_FONT_COUNT;
    if (!s_ready)
        fprintf(stderr, "psxrecomp: UI fonts missing under %s (%d/%d)\n",
                s_asset_dir, loaded, PSX_UI_FONT_COUNT);
    return s_ready;
}

int psx_ui_ready(void) { return s_ready; }

float psx_ui_scale_for_height(int h)
{
    float s = (float)h / 1080.0f;
    if (s < 0.75f) s = 0.75f;
    if (s > 2.0f) s = 2.0f;
    return s;
}

void psx_ui_canvas(PsxUiCanvas *c, uint32_t *px, int w, int h)
{
    if (!c) return;
    c->px = px;
    c->w = w > 0 ? w : 0;
    c->h = h > 0 ? h : 0;
}

static void blend(PsxUiCanvas *c, int x, int y, uint32_t col)
{
    unsigned sa, da, inv, r, g, b, oa;
    uint32_t *d;
    uint32_t dst;
    if (!c || !c->px || x < 0 || y < 0 || x >= c->w || y >= c->h) return;
    sa = (col >> 24) & 0xFFu;
    if (!sa) return;
    d = &c->px[(size_t)y * (size_t)c->w + (size_t)x];
    dst = *d;
    da = (dst >> 24) & 0xFFu;
    inv = 255u - sa;
    r = (((col >> 16) & 0xFFu) * sa + ((dst >> 16) & 0xFFu) * inv) / 255u;
    g = (((col >> 8) & 0xFFu) * sa + ((dst >> 8) & 0xFFu) * inv) / 255u;
    b = ((col & 0xFFu) * sa + (dst & 0xFFu) * inv) / 255u;
    oa = sa + da * inv / 255u;
    *d = (oa << 24) | (r << 16) | (g << 8) | b;
}

void psx_ui_clear(PsxUiCanvas *c, uint32_t col)
{
    size_t n;
    if (!c || !c->px) return;
    n = (size_t)c->w * (size_t)c->h;
    for (size_t i = 0; i < n; i++) c->px[i] = col;
}

void psx_ui_rect(PsxUiCanvas *c, int x, int y, int w, int h, uint32_t col)
{
    int x0, y0, x1, y1;
    if (!c || !c->px || w <= 0 || h <= 0) return;
    x0 = x < 0 ? 0 : x;
    y0 = y < 0 ? 0 : y;
    x1 = x + w > c->w ? c->w : x + w;
    y1 = y + h > c->h ? c->h : y + h;
    for (int yy = y0; yy < y1; yy++)
        for (int xx = x0; xx < x1; xx++) blend(c, xx, yy, col);
}

void psx_ui_round_rect(PsxUiCanvas *c, int x, int y, int w, int h, int r,
                       uint32_t col)
{
    float cx, cy, hx, hy;
    if (!c || !c->px || w <= 0 || h <= 0) return;
    if (r < 0) r = (w < h ? w : h) / 2;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    cx = (float)x + (float)w * 0.5f;
    cy = (float)y + (float)h * 0.5f;
    hx = (float)w * 0.5f - (float)r;
    hy = (float)h * 0.5f - (float)r;
    for (int yy = y; yy < y + h; yy++) {
        for (int xx = x; xx < x + w; xx++) {
            float dx = fabsf((float)xx + 0.5f - cx) - hx;
            float dy = fabsf((float)yy + 0.5f - cy) - hy;
            float d, cov;
            unsigned a;
            if (dx < 0.f) dx = 0.f;
            if (dy < 0.f) dy = 0.f;
            d = sqrtf(dx * dx + dy * dy) - (float)r;
            cov = 0.5f - d;
            if (cov <= 0.f) continue;
            if (cov > 1.f) cov = 1.f;
            a = (unsigned)((float)((col >> 24) & 0xFFu) * cov);
            blend(c, xx, yy, (col & 0x00FFFFFFu) | (a << 24));
        }
    }
}

void psx_ui_ring(PsxUiCanvas *c, int x, int y, int w, int h, int r,
                 uint32_t col, int bw)
{
    float cx, cy, hx, hy, fw;
    if (!c || !c->px || w <= 0 || h <= 0 || bw <= 0) return;
    if (r < 0) r = (w < h ? w : h) / 2;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    cx = (float)x + (float)w * 0.5f;
    cy = (float)y + (float)h * 0.5f;
    hx = (float)w * 0.5f - (float)r;
    hy = (float)h * 0.5f - (float)r;
    fw = (float)bw;
    for (int yy = y; yy < y + h; yy++) {
        for (int xx = x; xx < x + w; xx++) {
            float dx = fabsf((float)xx + 0.5f - cx) - hx;
            float dy = fabsf((float)yy + 0.5f - cy) - hy;
            float d, cov, inner;
            unsigned a;
            if (dx < 0.f) dx = 0.f;
            if (dy < 0.f) dy = 0.f;
            d = sqrtf(dx * dx + dy * dy) - (float)r;
            if (d > 0.5f) continue;
            cov = 0.5f - d;
            inner = d + fw;
            if (-inner > 0.5f) continue;
            if (cov > -inner) cov = -inner;
            if (cov <= 0.f) continue;
            if (cov > 1.f) cov = 1.f;
            a = (unsigned)((float)((col >> 24) & 0xFFu) * cov);
            blend(c, xx, yy, (col & 0x00FFFFFFu) | (a << 24));
        }
    }
}

void psx_ui_card(PsxUiCanvas *c, int x, int y, int w, int h, int r,
                 uint32_t fill, uint32_t border, int bw)
{
    psx_ui_round_rect(c, x, y, w, h, r, fill);
    if (bw > 0) psx_ui_ring(c, x, y, w, h, r, border, bw);
}

void psx_ui_grad(PsxUiCanvas *c, int x, int y, int w, int h,
                 uint32_t top, uint32_t bot)
{
    for (int row = 0; row < h; row++) {
        int t = (h > 1) ? row * 255 / (h - 1) : 0;
        unsigned a = ((top >> 24) * (255 - t) + (bot >> 24) * t) / 255;
        unsigned r = (((top >> 16) & 0xFF) * (255 - t) + ((bot >> 16) & 0xFF) * t) / 255;
        unsigned g = (((top >> 8) & 0xFF) * (255 - t) + ((bot >> 8) & 0xFF) * t) / 255;
        unsigned b = ((top & 0xFF) * (255 - t) + (bot & 0xFF) * t) / 255;
        psx_ui_rect(c, x, y + row, w, 1, (a << 24) | (r << 16) | (g << 8) | b);
    }
}

/* ---------- text ---------- */
static const char *next_cp(const char *s, int *cp)
{
    const unsigned char *p = (const unsigned char *)s;
    if (!*p) { *cp = 0; return NULL; }
    if (p[0] < 0x80) { *cp = p[0]; return s + 1; }
    if ((p[0] & 0xE0) == 0xC0 && p[1]) {
        *cp = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F);
        return s + 2;
    }
    if ((p[0] & 0xF0) == 0xE0 && p[1] && p[2]) {
        *cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
        return s + 3;
    }
    if ((p[0] & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) {
        *cp = ((p[0] & 0x07) << 18) | ((p[1] & 0x3F) << 12) |
              ((p[2] & 0x3F) << 6) | (p[3] & 0x3F);
        return s + 4;
    }
    *cp = '?';
    return s + 1;
}

static float font_scale(int font, int px)
{
    return stbtt_ScaleForPixelHeight(&s_font[font].info, (float)px);
}

int psx_ui_text_w(int font, int px, const char *s, float track)
{
    float sc, w = 0.f;
    int cp;
    if (!s_ready || !s || font < 0 || font >= PSX_UI_FONT_COUNT) return 0;
    sc = font_scale(font, px);
    while ((s = next_cp(s, &cp)) != NULL && cp) {
        int adv = 0, lsb = 0;
        stbtt_GetCodepointHMetrics(&s_font[font].info, cp, &adv, &lsb);
        w += (float)adv * sc + track;
    }
    return (int)(w + 0.5f);
}

void psx_ui_text(PsxUiCanvas *c, int font, int px, int x, int baseline,
                 uint32_t col, const char *s, float track)
{
    float sc;
    int cp, pen;
    if (!c || !c->px || !s_ready || !s || font < 0 || font >= PSX_UI_FONT_COUNT)
        return;
    sc = font_scale(font, px);
    pen = x;
    while ((s = next_cp(s, &cp)) != NULL && cp) {
        int adv = 0, lsb = 0;
        int x0, y0, x1, y1, gw, gh;
        stbtt_GetCodepointHMetrics(&s_font[font].info, cp, &adv, &lsb);
        stbtt_GetCodepointBitmapBox(&s_font[font].info, cp, sc, sc,
                                    &x0, &y0, &x1, &y1);
        gw = x1 - x0;
        gh = y1 - y0;
        if (gw > 0 && gh > 0 && gw <= 96 && gh <= 96) {
            unsigned char bmp[96 * 96];
            stbtt_MakeCodepointBitmap(&s_font[font].info, bmp, gw, gh, gw,
                                      sc, sc, cp);
            for (int j = 0; j < gh; j++) {
                for (int i = 0; i < gw; i++) {
                    unsigned a = bmp[j * gw + i];
                    unsigned ca;
                    if (!a) continue;
                    ca = (unsigned)(((col >> 24) & 0xFFu) * a / 255u);
                    blend(c, pen + x0 + i, baseline + y0 + j,
                          (col & 0x00FFFFFFu) | (ca << 24));
                }
            }
        }
        pen += (int)((float)adv * sc + track + 0.5f);
    }
}

int psx_ui_baseline_center(int font, int px, int cy)
{
    float sc;
    int asc = 0, desc = 0, gap = 0, h;
    if (!s_ready || font < 0 || font >= PSX_UI_FONT_COUNT) return cy;
    sc = font_scale(font, px);
    stbtt_GetFontVMetrics(&s_font[font].info, &asc, &desc, &gap);
    h = (int)((float)(asc - desc) * sc);
    return cy - h / 2 + (int)((float)asc * sc);
}

void psx_ui_text_fitted(PsxUiCanvas *c, int font, int px, int x, int baseline,
                        uint32_t col, const char *s, int maxw, float track)
{
    char buf[512];
    int n, keep;
    if (!s || maxw <= 0) return;
    if (psx_ui_text_w(font, px, s, track) <= maxw) {
        psx_ui_text(c, font, px, x, baseline, col, s, track);
        return;
    }
    n = (int)strlen(s);
    keep = n;
    while (keep > 0) {
        snprintf(buf, sizeof(buf), "...%s", s + (n - keep));
        if (psx_ui_text_w(font, px, buf, track) <= maxw) break;
        keep--;
    }
    if (keep <= 0) snprintf(buf, sizeof(buf), "...");
    psx_ui_text(c, font, px, x, baseline, col, buf, track);
}

void psx_ui_icon(PsxUiCanvas *c, int bx, int by, int bw, int bh, int font_px,
                 uint32_t col, unsigned cp)
{
    float sc;
    int adv = 0, lsb = 0, asc = 0, desc = 0, gap = 0;
    int x0, y0, x1, y1, gw, gh, pen, baseline, gx;
    if (!c || !c->px || !s_ready) return;
    sc = font_scale(PSX_UI_ICON, font_px);
    stbtt_GetCodepointHMetrics(&s_font[PSX_UI_ICON].info, (int)cp, &adv, &lsb);
    stbtt_GetFontVMetrics(&s_font[PSX_UI_ICON].info, &asc, &desc, &gap);
    stbtt_GetCodepointBitmapBox(&s_font[PSX_UI_ICON].info, (int)cp, sc, sc,
                                &x0, &y0, &x1, &y1);
    gw = x1 - x0;
    gh = y1 - y0;
    pen = bx + (bw - (int)((float)adv * sc + 0.5f)) / 2;
    baseline = by + bh / 2 + (int)((float)(asc + desc) * sc * 0.5f);
    gx = pen + x0;
    if (gw > 0 && gh > 0 && gw <= 96 && gh <= 96) {
        unsigned char bmp[96 * 96];
        stbtt_MakeCodepointBitmap(&s_font[PSX_UI_ICON].info, bmp, gw, gh, gw,
                                  sc, sc, (int)cp);
        for (int j = 0; j < gh; j++) {
            for (int i = 0; i < gw; i++) {
                unsigned a = bmp[j * gw + i];
                unsigned ca;
                if (!a) continue;
                ca = (unsigned)(((col >> 24) & 0xFFu) * a / 255u);
                blend(c, gx + i, baseline + j,
                      (col & 0x00FFFFFFu) | (ca << 24));
            }
        }
    }
}

void psx_ui_chip(PsxUiCanvas *c, int x, int y, int h, uint32_t fill,
                 uint32_t border, const char *text, int px, uint32_t fg)
{
    int pad = px / 2;
    int tw, w, r, ty;
    if (!c || !c->px) return;
    tw = psx_ui_text_w(PSX_UI_MONO_B, px, text, 1.0f);
    w = tw + pad * 2;
    r = h / 2 > 8 ? 8 : h / 2;
    psx_ui_card(c, x, y, w, h, r, fill, border, 1);
    ty = psx_ui_baseline_center(PSX_UI_MONO_B, px, y + h / 2);
    psx_ui_text(c, PSX_UI_MONO_B, px, x + pad, ty, fg, text, 1.0f);
}

int psx_ui_chip_w(const char *text, int px)
{
    return psx_ui_text_w(PSX_UI_MONO_B, px, text, 1.0f) + px;
}

void psx_ui_blit(PsxUiCanvas *c, int x, int y, int w, int h,
                 const uint32_t *src, int sw, int sh)
{
    int sx0, gx0;
    if (!c || !c->px || !src || w <= 0 || h <= 0 || sw <= 0 || sh <= 0) return;
    sx0 = x < 0 ? -x : 0;
    gx0 = x < 0 ? 0 : x;
    for (int yy = 0; yy < h; yy++) {
        int syy = yy * sh / h;
        int dyy = y + yy;
        if (dyy < 0 || dyy >= c->h) continue;
        for (int xx = sx0; xx < w; xx++) {
            int sxx = xx * sw / w;
            int dxx = gx0 + (xx - sx0);
            uint32_t p;
            if (dxx >= c->w) break;
            if (dxx < 0) continue;
            p = src[(size_t)syy * (size_t)sw + (size_t)sxx];
            if (!(p & 0xFF000000u)) continue;
            c->px[(size_t)dyy * (size_t)c->w + (size_t)dxx] = p | 0xFF000000u;
        }
    }
}
