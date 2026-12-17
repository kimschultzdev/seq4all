/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * draw: the port's own framebuffer (ARGB8888), its primitives and its text. The look is flat and quiet: one
 * background, cards with a hairline, a single accent per page, Barlow Semi Condensed for the words. It is
 * resolution-free: every primitive takes pixels, every size comes from layout_compute(). */
#include "r36.h"

Canvas CV;
static uint32_t *cv_px;
static int cv_w, cv_h;

void draw_init(int w, int h)
{
    cv_w = w;
    cv_h = h;
    cv_px = (uint32_t *)realloc(cv_px, (size_t)w * (size_t)h * 4u);
    CV.px = cv_px;
    CV.w = w;
    CV.h = h;
}
void draw_free(void) { free(cv_px); cv_px = 0; CV.px = 0; }
void draw_begin(void)
{
    int n = cv_w * cv_h;
    for (int i = 0; i < n; i++) cv_px[i] = C_BG;
}
void draw_present(SDL_Renderer *ren, SDL_Texture *tex)
{
    SDL_UpdateTexture(tex, NULL, cv_px, cv_w * 4);
    SDL_RenderClear(ren);
    SDL_RenderCopy(ren, tex, NULL, NULL);
    SDL_RenderPresent(ren);
}

static inline void blend(int x, int y, Col c, int a)
{
    if ((unsigned)x >= (unsigned)cv_w || (unsigned)y >= (unsigned)cv_h || a <= 0) return;
    uint32_t *p = &cv_px[y * cv_w + x];
    if (a >= 255) { *p = (uint32_t)c | 0xFF000000u; return; }
    uint32_t d = *p, s = (uint32_t)c;
    uint32_t ia = (uint32_t)(255 - a);
    uint32_t r = ((s >> 16 & 255u) * (uint32_t)a + (d >> 16 & 255u) * ia) / 255u;
    uint32_t g = ((s >> 8 & 255u) * (uint32_t)a + (d >> 8 & 255u) * ia) / 255u;
    uint32_t b = ((s & 255u) * (uint32_t)a + (d & 255u) * ia) / 255u;
    *p = 0xFF000000u | r << 16 | g << 8 | b;
}
static inline void clamprect(Rect *r)
{
    if (r->x < 0) { r->w += r->x; r->x = 0; }
    if (r->y < 0) { r->h += r->y; r->y = 0; }
    if (r->x + r->w > cv_w) r->w = cv_w - r->x;
    if (r->y + r->h > cv_h) r->h = cv_h - r->y;
    if (r->w < 0) r->w = 0;
    if (r->h < 0) r->h = 0;
}
void d_fill(Rect r, Col c, int a)
{
    clamprect(&r);
    if (a <= 0) return;
    for (int y = r.y; y < r.y + r.h; y++)
        for (int x = r.x; x < r.x + r.w; x++) blend(x, y, c, a);
}
void d_fill_solid(Rect r, Col c)
{
    clamprect(&r);
    for (int y = r.y; y < r.y + r.h; y++) {
        uint32_t *p = &cv_px[y * cv_w + r.x];
        for (int x = 0; x < r.w; x++) p[x] = (uint32_t)c | 0xFF000000u;
    }
}
void d_hline(int x0, int x1, int y, Col c, int a)
{
    if (y < 0 || y >= cv_h) return;
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    for (int x = x0; x <= x1; x++) blend(x, y, c, a);
}
void d_vline(int x, int y0, int y1, Col c, int a)
{
    if (x < 0 || x >= cv_w) return;
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    for (int y = y0; y <= y1; y++) blend(x, y, c, a);
}
void d_rect(Rect r, Col c, int a)
{
    d_hline(r.x, r.x + r.w - 1, r.y, c, a);
    d_hline(r.x, r.x + r.w - 1, r.y + r.h - 1, c, a);
    d_vline(r.x, r.y, r.y + r.h - 1, c, a);
    d_vline(r.x + r.w - 1, r.y, r.y + r.h - 1, c, a);
}
static void span_aa(int y, float xl, float xr, Col c, int a)
{
    /* one row of a rounded rectangle: the inside in one go, the two edges blended by their coverage */
    if (xr <= xl) return;
    int i0 = (int)ceilf(xl), i1 = (int)ceilf(xr);
    int lx = (int)floorf(xl), rx = (int)floorf(xr);
    if (i0 < i1)
        for (int x = i0; x < i1; x++) blend(x, y, c, a);
    if (lx < i0) {
        float cov = (float)(lx + 1) - xl;
        if (cov > 0) blend(lx, y, c, (int)((float)a * cov + 0.5f));
    }
    if (rx >= i1) {
        float cov = xr - (float)rx;
        if (cov > 0) blend(rx, y, c, (int)((float)a * cov + 0.5f));
    }
}
void d_rrect(Rect r, int rad, Col c, int a)
{
    clamprect(&r);
    if (r.w <= 0 || r.h <= 0 || a <= 0) return;
    if (rad > r.h / 2) rad = r.h / 2;
    if (rad > r.w / 2) rad = r.w / 2;
    if (rad <= 0) { d_fill(r, c, a); return; }
    float rr = (float)rad;
    for (int j = 0; j < r.h; j++) {
        float yy = (float)(r.y + j) + 0.5f, xl = (float)r.x, xr = (float)(r.x + r.w);
        if (yy < (float)(r.y + rad)) {
            float dy = (float)(r.y + rad) - yy;
            float s = sqrtf(rr * rr - dy * dy);
            xl = (float)(r.x + rad) - s;
            xr = (float)(r.x + r.w - rad) + s;
        } else if (yy > (float)(r.y + r.h - rad)) {
            float dy = yy - (float)(r.y + r.h - rad);
            float s = sqrtf(rr * rr - dy * dy);
            xl = (float)(r.x + rad) - s;
            xr = (float)(r.x + r.w - rad) + s;
        }
        span_aa(r.y + j, xl, xr, c, a);
    }
}
static void arc_aa(int cx, int cy, int rad, int sx, int sy, Col c, int a)
{
    /* a quarter of a 1px circle, anti-aliased: the coverage is 1 on the ring and fades over half a pixel */
    for (int dy = -rad; dy <= rad; dy++) {
        if ((sy < 0 && dy > 0) || (sy > 0 && dy < 0)) continue;
        for (int dx = -rad; dx <= rad; dx++) {
            float d, cov;
            if ((sx < 0 && dx > 0) || (sx > 0 && dx < 0)) continue;
            d = sqrtf((float)(dx * dx + dy * dy)) - (float)rad;
            cov = 1.0f - fabsf(d) * 2.0f;
            if (cov > 0) blend(cx + dx, cy + dy, c, (int)((float)a * (cov > 1 ? 1 : cov) + 0.5f));
        }
    }
}
void d_rrect_line(Rect r, int rad, Col c, int a)
{
    if (r.w < 2 || r.h < 2 || a <= 0) return;
    if (rad > r.h / 2) rad = r.h / 2;
    if (rad > r.w / 2) rad = r.w / 2;
    if (rad <= 0) { d_rect(r, c, a); return; }
    d_hline(r.x + rad, r.x + r.w - 1 - rad, r.y, c, a);
    d_hline(r.x + rad, r.x + r.w - 1 - rad, r.y + r.h - 1, c, a);
    d_vline(r.x, r.y + rad, r.y + r.h - 1 - rad, c, a);
    d_vline(r.x + r.w - 1, r.y + rad, r.y + r.h - 1 - rad, c, a);
    arc_aa(r.x + rad, r.y + rad, rad, -1, -1, c, a);
    arc_aa(r.x + r.w - 1 - rad, r.y + rad, rad, 1, -1, c, a);
    arc_aa(r.x + r.w - 1 - rad, r.y + r.h - 1 - rad, rad, 1, 1, c, a);
    arc_aa(r.x + rad, r.y + r.h - 1 - rad, rad, -1, 1, c, a);
}
void d_line(int x0, int y0, int x1, int y1, Col c, int a)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (;;) {
        blend(x0, y0, c, a);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
void d_circle(int cx, int cy, int rad, Col c, int a)
{
    for (int y = -rad; y <= rad; y++) {
        int w = (int)sqrtf((float)(rad * rad - y * y));
        d_hline(cx - w, cx + w, cy + y, c, a);
    }
}
void d_ring(int cx, int cy, int rad, int th, Col c, int a)
{
    for (int y = -rad; y <= rad; y++)
        for (int x = -rad; x <= rad; x++) {
            int d2 = x * x + y * y;
            if (d2 <= rad * rad && d2 >= (rad - th) * (rad - th)) blend(cx + x, cy + y, c, a);
        }
}
void d_tri(int x0, int y0, int x1, int y1, int x2, int y2, Col c, int a)
{
    int minx = x0 < x1 ? (x0 < x2 ? x0 : x2) : (x1 < x2 ? x1 : x2);
    int maxx = x0 > x1 ? (x0 > x2 ? x0 : x2) : (x1 > x2 ? x1 : x2);
    int miny = y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2);
    int maxy = y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2);
    int area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
    if (!area) return;
    for (int y = miny; y <= maxy; y++)
        for (int x = minx; x <= maxx; x++) {
            int w0 = (x1 - x0) * (y - y0) - (x - x0) * (y1 - y0);
            int w1 = (x2 - x1) * (y - y1) - (x - x1) * (y2 - y1);
            int w2 = (x0 - x2) * (y - y2) - (x - x2) * (y0 - y2);
            if ((w0 >= 0 && w1 >= 0 && w2 >= 0) || (w0 <= 0 && w1 <= 0 && w2 <= 0)) blend(x, y, c, a);
        }
}
void d_shade(Rect r, Col top, Col bottom, int a)
{
    clamprect(&r);
    for (int y = 0; y < r.h; y++) {
        int t = r.h > 1 ? y * 255 / (r.h - 1) : 0;
        Col c = COL(((top >> 16 & 255) * (255 - t) + (bottom >> 16 & 255) * t) / 255,
                    ((top >> 8 & 255) * (255 - t) + (bottom >> 8 & 255) * t) / 255,
                    ((top & 255) * (255 - t) + (bottom & 255) * t) / 255);
        d_hline(r.x, r.x + r.w - 1, r.y + y, c, a);
    }
}
void d_dither(Rect r, Col c, int a)
{
    clamprect(&r);
    for (int y = r.y; y < r.y + r.h; y++)
        for (int x = r.x + ((y & 1) ? 1 : 0); x < r.x + r.w; x += 2) blend(x, y, c, a);
}

/* ---------------------------------------------------------------------------------------------------- text --- */
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

static stbtt_fontinfo FI[2];
static int font_ok[2];
static int g_px[2];

typedef struct Glyph {
    int size, face, cp;
    int w, h, xoff, yoff;
    int adv;
    uint8_t *bm;
    struct Glyph *next;
} Glyph;
#define GHASH 2048
static Glyph *gcache[GHASH];
static int gcount;

static unsigned ghash(int face, int size, int cp) { return ((unsigned)cp * 2654435761u + (unsigned)size * 97u + (unsigned)face * 7u) % GHASH; }

static void font_try(int face, const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *buf = (unsigned char *)malloc((size_t)n);
    if (buf && fread(buf, 1, (size_t)n, f) == (size_t)n && stbtt_InitFont(&FI[face], buf, stbtt_GetFontOffsetForIndex(buf, 0))) {
        font_ok[face] = 1;
        r36_log("font: %s", path);
    } else {
        free(buf);
        r36_log("font: cannot read %s", path);
    }
    fclose(f);
}
void font_load(const char *dir)
{
    static const char *const bold[] = {"BarlowSemiCondensed-Bold.ttf", "BarlowCondensed-Bold.ttf"};
    static const char *const semi[] = {"BarlowSemiCondensed-SemiBold.ttf", "BarlowCondensed-SemiBold.ttf"};
    char p[1400];
    for (int v = 0; v < 2; v++) {
        const char *const *names = v ? bold : semi;
        int face = v ? 1 : 0;
        for (int i = 0; i < 2 && !font_ok[face]; i++) {
            snprintf(p, sizeof p, "%s/fonts/%s", dir, names[i]);
            font_try(face, p);
            if (font_ok[face]) break;
            snprintf(p, sizeof p, "%s/assets/fonts/%s", dir, names[i]);
            font_try(face, p);
            if (font_ok[face]) break;
            snprintf(p, sizeof p, "%s/../Resources/fonts/%s", dir, names[i]);
            font_try(face, p);
            if (font_ok[face]) break;
            snprintf(p, sizeof p, "assets/fonts/%s", names[i]);
            font_try(face, p);
            if (font_ok[face]) break;
            snprintf(p, sizeof p, "r36/assets/fonts/%s", names[i]);
            font_try(face, p);
        }
        if (!font_ok[face]) r36_log("font: no %s, text will be blank", v ? "bold" : "semi");
    }
    for (int i = 0; i < 2; i++) {
        int asc, desc, gap;
        stbtt_GetFontVMetrics(&FI[i], &asc, &desc, &gap);
        g_px[i] = asc - desc;
    }
}
static Glyph *glyph_get(int face, int size, int cp)
{
    if (!font_ok[face] || size < 4) return 0;
    unsigned h = ghash(face, size, cp);
    for (Glyph *g = gcache[h]; g; g = g->next)
        if (g->size == size && g->face == face && g->cp == cp) return g;
    if (gcount > 6000) return 0;
    Glyph *g = (Glyph *)calloc(1, sizeof *g);
    if (!g) return 0;
    float sc = stbtt_ScaleForPixelHeight(&FI[face], (float)size);
    int adv, lsb;
    stbtt_GetCodepointHMetrics(&FI[face], cp, &adv, &lsb);
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    stbtt_GetCodepointBitmapBox(&FI[face], cp, sc, sc, &x0, &y0, &x1, &y1);
    g->w = x1 - x0;
    g->h = y1 - y0;
    g->xoff = x0;
    g->yoff = y0;
    g->adv = (int)(adv * sc + 0.5f);
    g->size = size;
    g->face = face;
    g->cp = cp;
    if (g->w > 0 && g->h > 0) {
        g->bm = (uint8_t *)calloc((size_t)g->w * (size_t)g->h, 1);
        if (g->bm) stbtt_MakeCodepointBitmap(&FI[face], g->bm, g->w, g->h, g->w, sc, sc, cp);
    }
    g->next = gcache[h];
    gcache[h] = g;
    gcount++;
    return g;
}
static int ascent(int face, int size)
{
    int a, d, g;
    stbtt_GetFontVMetrics(&FI[face], &a, &d, &g);
    return (int)(a * stbtt_ScaleForPixelHeight(&FI[face], (float)size) + 0.5f);
}
static int kern(int face, int cp1, int cp2, float sc)
{
    if (!font_ok[face] || cp1 < 0 || cp2 < 0) return 0;
    return (int)(stbtt_GetCodepointKernAdvance(&FI[face], cp1, cp2) * sc + 0.5f);
}
/* a run of UTF-8: our words are ASCII, but the settings can show a device name with anything in it */
static int next_cp(const char **s)
{
    const unsigned char *p = (const unsigned char *)*s;
    int c;
    if (!*p) return -1;
    if (p[0] < 0x80) { c = p[0]; *s += 1; return c; }
    if ((p[0] & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) { c = ((p[0] & 31) << 6) | (p[1] & 63); *s += 2; return c; }
    if ((p[0] & 0xF0) == 0xE0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) {
        c = ((p[0] & 15) << 12) | ((p[1] & 63) << 6) | (p[2] & 63);
        *s += 3;
        return c;
    }
    *s += 1;
    return '?';
}
int d_textw(int px, const char *s, int bold)
{
    int face = bold ? 1 : 0, w = 0, prev = -1;
    float sc = stbtt_ScaleForPixelHeight(&FI[face], (float)px);
    if (!font_ok[face] || !s) return px / 2 * (int)strlen(s ? s : "");
    while (*s) {
        int cp = next_cp(&s);
        if (cp < 0) break;
        Glyph *g = glyph_get(face, px, cp);
        if (!g) continue;
        w += g->adv + (prev >= 0 ? kern(face, prev, cp, sc) : 0);
        prev = cp;
    }
    return w;
}
int d_text(int x, int y, int px, const char *s, Col c, int a, int bold)
{
    int face = bold ? 1 : 0, baseline, prev = -1;
    float sc;
    if (!s) return x;
    if (!font_ok[face]) return x;
    sc = stbtt_ScaleForPixelHeight(&FI[face], (float)px);
    baseline = y + ascent(face, px);
    while (*s) {
        int cp = next_cp(&s);
        if (cp < 0) break;
        if (prev >= 0) x += kern(face, prev, cp, sc);
        Glyph *g = glyph_get(face, px, cp);
        if (g) {
            for (int gy = 0; gy < g->h; gy++)
                for (int gx = 0; gx < g->w; gx++) {
                    int al = g->bm[gy * g->w + gx];
                    if (al) blend(x + g->xoff + gx, baseline + g->yoff + gy, c, al * a / 255);
                }
            x += g->adv;
        }
        prev = cp;
    }
    return x;
}
void d_text_c(int cx, int y, int px, const char *s, Col c, int a, int bold)
{
    d_text(cx - d_textw(px, s, bold) / 2, y, px, s, c, a, bold);
}
void d_text_r(int rx, int y, int px, const char *s, Col c, int a, int bold)
{
    d_text(rx - d_textw(px, s, bold), y, px, s, c, a, bold);
}
int d_text_fit(int px, const char *s, int w, int bold)
{
    int p = px;
    while (p > 7 && d_textw(p, s, bold) > w) p--;
    return p;
}
int d_text_clip(int x, int y, int px, const char *s, int maxw, Col c, int a, int bold)
{
    int face = bold ? 1 : 0, prev = -1, x0 = x;
    float sc = stbtt_ScaleForPixelHeight(&FI[face], (float)px);
    if (!font_ok[face]) return x;
    int baseline = y + ascent(face, px);
    while (*s) {
        int cp = next_cp(&s);
        if (cp < 0) break;
        int k = prev >= 0 ? kern(face, prev, cp, sc) : 0;
        Glyph *g = glyph_get(face, px, cp);
        if (!g) continue;
        if (x + k + g->adv > x0 + maxw) break;
        x += k;
        for (int gy = 0; gy < g->h; gy++)
            for (int gx = 0; gx < g->w; gx++) {
                int al = g->bm[gy * g->w + gx];
                if (al) blend(x + g->xoff + gx, baseline + g->yoff + gy, c, al * a / 255);
            }
        x += g->adv;
        prev = cp;
    }
    return x;
}
