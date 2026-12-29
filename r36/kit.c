/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br) */
#include "kit.h"

Theme g_theme;
Grid g_lay;
int g_size_px[NSIZES];

void kit_layout(int w, int h)
{
    int m = w < h * 5 / 4 ? w : h * 5 / 4, u = m / 36 < 10 ? 10 : m / 36;
    g_lay.W = w; g_lay.H = h; g_lay.u = u;
    g_lay.pad = u / 4 < 2 ? 2 : u / 4;
    g_lay.top_h = u * 2;
    g_lay.hint_h = ui_touch() ? u * 3 : u * 8 / 5;
    g_lay.tabs = R(0, g_lay.top_h, w, g_lay.pad + u * 9 / 4 + 1);
    g_lay.body = R(0, g_lay.tabs.y + g_lay.tabs.h, w, h - g_lay.tabs.y - g_lay.tabs.h - g_lay.hint_h);
    g_size_px[S_SM] = u * 3 / 4 < 12 ? 12 : u * 3 / 4;
    g_size_px[S_MD] = u * 9 / 10 < 13 ? 13 : u * 9 / 10;
    g_size_px[S_LG] = u * 115 / 100;
    g_size_px[S_XL] = u * 3 / 2;
}

static inline void px(int x, int y, Col c, float cov)
{
    if (cov <= 0) return;
    int a = (int)((c >> 24) * (cov >= 1 ? 1.f : cov) + 0.5f);
    if ((unsigned)x >= (unsigned)CV.w || (unsigned)y >= (unsigned)CV.h || a <= 0) return;
    uint32_t *p = &CV.px[y * CV.w + x];
    if (a >= 255) { *p = c | 0xFF000000u; return; }
    uint32_t d = *p, ia = 255u - (uint32_t)a;
    uint32_t r = ((c >> 16 & 255u) * a + (d >> 16 & 255u) * ia) / 255u;
    uint32_t g = ((c >> 8 & 255u) * a + (d >> 8 & 255u) * ia) / 255u;
    uint32_t b = ((c & 255u) * a + (d & 255u) * ia) / 255u;
    *p = 0xFF000000u | r << 16 | g << 8 | b;
}
void fill(int x, int y, int w, int h, Col c)
{
    if (w <= 0 || h <= 0) return;
    if (c >> 24 == 255) d_fill_solid(R(x, y, w, h), c);
    else d_fill(R(x, y, w, h), c, (int)(c >> 24));
}
void frame(int x, int y, int w, int h, int t, Col c)
{
    fill(x, y, w, t, c); fill(x, y + h - t, w, t, c);
    fill(x, y + t, t, h - 2 * t, c); fill(x + w - t, y + t, t, h - 2 * t, c);
}
void rbox(int x, int y, int w, int h, int r, Col c) { if (w > 0 && h > 0) d_rrect(R(x, y, w, h), r, c, (int)(c >> 24)); }
void tri(float x0, float y0, float x1, float y1, float x2, float y2, Col c)
{
    float X[3] = {x0, x1, x2}, Y[3] = {y0, y1, y2}, lo = fminf(y0, fminf(y1, y2)), hi = fmaxf(y0, fmaxf(y1, y2));
    for (int y = (int)ceilf(lo - 0.5f); y + 0.5f < hi; y++) {
        float yc = y + 0.5f, a = 1e9f, b = -1e9f;
        for (int i = 0; i < 3; i++) {
            int j = (i + 1) % 3;
            if ((Y[i] <= yc) == (Y[j] <= yc)) continue;
            float x = X[i] + (yc - Y[i]) * (X[j] - X[i]) / (Y[j] - Y[i]);
            if (x < a) a = x;
            if (x > b) b = x;
        }
        if (b <= a) continue;
        int i0 = (int)ceilf(a - 0.5f), i1 = (int)ceilf(b - 0.5f);
        for (int x = i0; x < i1; x++) px(x, y, c, 1);
    }
}
/* a ring segment, anti-aliased: only its own bounding box is visited, and the angle is two half-planes, not an atan2 */
void arc(float cx, float cy, float r, float th, float a0, float a1, Col c)
{
    float span = a1 - a0, ri = r - th, x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    int whole = span >= 6.283f;
    if (r <= 0 || span <= 0) return;
    if (ri < 0) ri = 0;
    if (whole) { x0 = -r; y0 = -r; x1 = r; y1 = r; }
    else {
        float q = 1.5707963f;
        for (int k = -1; k <= 8; k++) {
            float a = k == -1 ? a0 : k == 0 ? a1 : (ceilf(a0 / q) + (k - 1)) * q;
            if (k > 0 && a > a1) break;
            float s = sinf(a), o = -cosf(a);
            x0 = fminf(x0, fminf(s * r, s * ri)); x1 = fmaxf(x1, fmaxf(s * r, s * ri));
            y0 = fminf(y0, fminf(o * r, o * ri)); y1 = fmaxf(y1, fmaxf(o * r, o * ri));
        }
    }
    float s0 = sinf(a0), c0 = -cosf(a0), s1 = sinf(a1), c1 = -cosf(a1), out2 = (r + 1) * (r + 1), in2 = ri > 1 ? (ri - 1) * (ri - 1) : -1;
    int ya = (int)floorf(cy + y0 - 1), yb = (int)ceilf(cy + y1 + 1), xa = (int)floorf(cx + x0 - 1), xb = (int)ceilf(cx + x1 + 1);
    if (ya < 0) ya = 0;
    if (xa < 0) xa = 0;
    if (yb > CV.h) yb = CV.h;
    if (xb > CV.w) xb = CV.w;
    for (int y = ya; y < yb; y++) {
        float dy = y + 0.5f - cy;
        for (int x = xa; x < xb; x++) {
            float dx = x + 0.5f - cx, d2 = dx * dx + dy * dy;
            if (d2 > out2 || d2 < in2) continue;
            float d = sqrtf(d2), cov = fminf(r - d + 0.5f, ri > 0 ? d - ri + 0.5f : 1.f);
            if (!whole) {
                float e0 = s0 * dy - c0 * dx + 0.5f, e1 = c1 * dx - s1 * dy + 0.5f;
                cov = fminf(cov, span <= 3.1415927f ? fminf(e0, e1) : fmaxf(e0, e1));
            }
            px(x, y, c, cov);
        }
    }
}
void disc(float cx, float cy, float r, Col c) { arc(cx, cy, r, r, 0, 6.2831853f, c); }
void thick(float x0, float y0, float x1, float y1, float w, Col c)
{
    float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy, hw = w / 2, len = sqrtf(l2);
    if (len < 0.5f) return;
    int ya = (int)floorf(fminf(y0, y1) - hw - 1), yb = (int)ceilf(fmaxf(y0, y1) + hw + 1);
    for (int y = ya; y <= yb; y++) {
        float yc = y + 0.5f, xa = fminf(x0, x1) - hw - 1, xb = fmaxf(x0, x1) + hw + 1;
        if (fabsf(dy) > 0.01f) {               /* only the pixels of this row that the line can touch */
            float xm = x0 + (yc - y0) * dx / dy, e = (hw + 1) * len / fabsf(dy);
            xa = fmaxf(xa, xm - e); xb = fminf(xb, xm + e);
        }
        for (int x = (int)floorf(xa); x <= (int)ceilf(xb); x++) {
            float px_ = x + 0.5f - x0, py = yc - y0, t = (px_ * dx + py * dy) / l2;
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            float ex = px_ - t * dx, ey = py - t * dy;
            px(x, y, c, hw + 0.5f - sqrtf(ex * ex + ey * ey));
        }
    }
}

float text(int f, int s, float x, float y, Col c, const char *t)
{
    int x0 = (int)floorf(x);
    return (float)(d_text(x0, (int)floorf(y + 0.5f), g_size_px[s], t, c, (int)(c >> 24), f) - x0);
}
void text_fit(int f, int s, float x, float y, float maxw, Col c, const char *t)
{
    char b[160];
    size_t n = strlen(t);
    if (text_w(f, s, t) <= maxw) { text(f, s, x, y, c, t); return; }
    if (n > sizeof b - 4) n = sizeof b - 4;
    memcpy(b, t, n); b[n] = 0;
    while (n > 0) {
        n--;
        while (n > 0 && ((unsigned char)b[n] & 0xC0) == 0x80) n--;
        memcpy(b + n, "\xE2\x80\xA6", 4);
        if (text_w(f, s, b) <= maxw) break;
    }
    text(f, s, x, y, c, b);
}
void text_mid(int size, Rect a, Col c, const char *s)
{
    float w = text_w(F_BOLD, size, s);
    if (w <= a.w - 8) text_c(F_BOLD, size, a.x + a.w / 2.f, vcen(size, a.y, a.h), c, s);
    else if (size > S_SM) text_mid(S_SM, a, c, s);
    else text_fit(F_BOLD, size, a.x + 4, vcen(size, a.y, a.h), a.w - 8, c, s);
}
int axis_tag(int cx, int y, int axis, Col c)
{
    if (axis < 0 || axis > 3) return 0;
    int h = text_h(S_SM), lw = (int)text_w(F_BOLD, S_SM, "L"), aw = h * 3 / 4, g = h / 6 + 1, w = lw + g + aw, x = cx - w / 2;
    text(F_BOLD, S_SM, x, y, c, axis < 2 ? "L" : "R");
    float ax = x + lw + g, my = y + h * 0.52f, hd = h * 0.22f + 1;
    if (axis % 2 == 0) {
        fill((int)(ax + hd), (int)my - 1, aw - (int)(2 * hd), 2, c);
        tri(ax, my, ax + hd, my - hd, ax + hd, my + hd, c);
        tri(ax + aw, my, ax + aw - hd, my - hd, ax + aw - hd, my + hd, c);
    } else {
        float mx = ax + aw / 2.f, ya = y + h * 0.12f, yb = y + h * 0.92f;
        fill((int)mx - 1, (int)(ya + hd), 2, (int)(yb - ya - 2 * hd), c);
        tri(mx, ya, mx - hd, ya + hd, mx + hd, ya + hd, c);
        tri(mx, yb, mx - hd, yb - hd, mx + hd, yb - hd, c);
    }
    return w;
}
int chip_w(const char *btn, const char *what, int h)
{
    int u = g_lay.u, bw = (int)text_w(F_BOLD, S_SM, btn) + u / 2;
    return (bw < h ? h : bw) + u / 5 + (int)text_w(F_SEMI, S_SM, what);
}
void key_box(Rect r, int lit, Col c) { rbox(r.x, r.y, r.w, r.h, g_lay.u / 4, lit ? c : LINE); }
void arrow(Rect r, int dir, Col c)
{
    float s = g_lay.u * 0.32f, x = r.x + r.w / 2.f, y = r.y + r.h / 2.f;
    tri(x - dir * s * 0.8f, y - s, x - dir * s * 0.8f, y + s, x + dir * s, y, c);
}
/* two arrows that end at `right`: less and more. Returns the x left of them */
int arrows(int right, int y, int h, int code, int a)
{
    int u = g_lay.u, w = ui_touch() ? u * 3 : u * 2, m = ui_touch() ? 3 : h / 5;
    for (int i = 1; i >= 0; i--) {
        Rect r = R(right - (2 - i) * w + 2, y + m, w - 4, h - 2 * m);
        key_box(r, 0, 0);
        arrow(r, i ? 1 : -1, TEXT);
        ui_hot(R(right - (2 - i) * w, y, w, h), code, a, i ? 1 : -1);
    }
    return right - 2 * w - u / 3;
}
/* a stick to pull with a finger or the mouse; `both` = up and down too */
void draw_stick(Rect r, int i, int both, const char *name)
{
    float x = r.x + r.w / 2.f * (1 + ui_stick(i * 2)), y = r.y + r.h / 2.f * (1 - ui_stick(i * 2 + 1));
    rbox(r.x, r.y, r.w, r.h, 5, mixc(BG, LINE, 0.7f));
    hline(r.x + 4, r.y + r.h / 2, r.w - 8, LINE2);
    if (both) vline(r.x + r.w / 2, r.y + 4, r.h - 8, LINE2);
    text(F_SEMI, S_SM, r.x + 5, r.y + 2, DIM, name);
    disc(CLAMP(x, r.x + 8.f, r.x + r.w - 8.f), CLAMP(y, r.y + 8.f, r.y + r.h - 8.f), g_lay.u * 0.38f, ACCENT);
    ui_hot(r, HOT_STICK, i, both);
}
int hint_chip(int x, int y, int h, const char *btn, const char *what, Col c)
{
    int u = g_lay.u, bw = (int)text_w(F_BOLD, S_SM, btn) + u / 2;
    if (bw < h) bw = h;
    rbox(x, y, bw, h, u / 5, LINE2);
    text_c(F_BOLD, S_SM, x + bw / 2.f, vcen(S_SM, y, h), TEXT, btn);
    x += bw + u / 5;
    x += (int)text(F_SEMI, S_SM, x, vcen(S_SM, y, h), c, what);
    return x + u / 2 + u / 6;
}
