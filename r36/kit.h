/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * kit: the 4all family's look -- daw4all's palette, grid and widgets, drawn on this app's own canvas. The names and
 * the measures are daw4all's (src/ui/base.c there), so a picture drawn here is the picture drawn there. */
#pragma once
#include "r36.h"

/* a colour carries its alpha in the top byte */
static inline Col alpha(Col c, int a) { return (c & 0xFFFFFFu) | (uint32_t)a << 24; }
static inline Col mixc(Col a, Col b, float t)
{
    int ar = a >> 16 & 255, ag = a >> 8 & 255, ab = a & 255, br = b >> 16 & 255, bg = b >> 8 & 255, bb = b & 255;
    return COL((int)(ar + (br - ar) * t), (int)(ag + (bg - ag) * t), (int)(ab + (bb - ab) * t));
}
typedef struct {
    Col bg, panel, panel2, line, line2, text, dim, faint, accent, play;
    Col warn, rec, mute, solo, info, purple, pink, green;
    Col edit_bg, edit_fg, proj_bg, proj_fg;
    Col track[16];
} Theme;
extern Theme g_theme;
#define BG      (g_theme.bg)
#define PANEL   (g_theme.panel)
#define PANEL2  (g_theme.panel2)
#define LINE    (g_theme.line)
#define LINE2   (g_theme.line2)
#define TEXT    (g_theme.text)
#define DIM     (g_theme.dim)
#define FAINT   (g_theme.faint)
#define ACCENT  (g_theme.accent)
#define PLAYC   (g_theme.play)
#define WARN    (g_theme.warn)
#define RECC    (g_theme.rec)
#define MUTEC   (g_theme.mute)
#define SOLOC   (g_theme.solo)
#define INFO    (g_theme.info)
#define PURPLE  (g_theme.purple)
#define PINK    (g_theme.pink)
#define GREEN   (g_theme.green)
#define TRACKC  (g_theme.track)

typedef struct { int W, H, u, pad, top_h, hint_h; Rect tabs, body; } Grid;
extern Grid g_lay;
void kit_layout(int w, int h);

enum { F_SEMI, F_BOLD };
enum { S_SM, S_MD, S_LG, S_XL, NSIZES };
extern int g_size_px[NSIZES];

void fill(int x, int y, int w, int h, Col c);
void frame(int x, int y, int w, int h, int t, Col c);
void rbox(int x, int y, int w, int h, int r, Col c);
void tri(float x0, float y0, float x1, float y1, float x2, float y2, Col c);
void arc(float cx, float cy, float r, float th, float a0, float a1, Col c);   /* radians, 0 = up, clockwise */
void disc(float cx, float cy, float r, Col c);
void thick(float x0, float y0, float x1, float y1, float w, Col c);
static inline void vline(int x, int y, int h, Col c) { fill(x, y, 1, h, c); }
static inline void hline(int x, int y, int w, Col c) { fill(x, y, w, 1, c); }
static inline void ring(float x, float y, float r, float th, Col c) { arc(x, y, r, th, 0, 6.2831853f, c); }

static inline int text_h(int s) { return g_size_px[s]; }
static inline float text_w(int f, int s, const char *t) { return (float)d_textw(g_size_px[s], t, f); }
float text(int f, int s, float x, float y, Col c, const char *t);
static inline void text_c(int f, int s, float xc, float y, Col c, const char *t) { text(f, s, xc - text_w(f, s, t) / 2, y, c, t); }
static inline void text_r(int f, int s, float xr, float y, Col c, const char *t) { text(f, s, xr - text_w(f, s, t), y, c, t); }
static inline float vcen(int s, int y, int h) { return y + (h - text_h(s)) / 2.f - text_h(s) * 0.06f; }
void text_fit(int f, int s, float x, float y, float maxw, Col c, const char *t);
void text_mid(int size, Rect a, Col c, const char *s);
int axis_tag(int cx, int y, int axis, Col c);
int hint_chip(int x, int y, int h, const char *btn, const char *what, Col c);
int chip_w(const char *btn, const char *what, int h);
void key_box(Rect r, int lit, Col c);
void arrow(Rect r, int dir, Col c);
int arrows(int right, int y, int h, int code, int a);
void draw_stick(Rect r, int i, int both, const char *name);

/* shared by the pages (ui.c, engine_tab.c) */
void draw_switch(int x, int y, int w, int h, int on, Col c);
int page_head(int t, int y, int sel, const char *title, const char *status);
void page_off(int t, int y, int h);
void knob_card(Rect a, int axis, const char *lab, const char *val, const char *name, int pct, Col c, int foc);
