/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * ui: what is around the pages, in daw4all's look. The transport bar, the nine tabs as tiles (a colour = on, dark with a
 * red OFF = off, PLAYING when it sounds), the hints, the panel of a held layer and the messages. layers.c has the buttons,
 * pointer.c the mouse. */
#include "kit.h"

static int dirty = 1;
static uint32_t last_draw, draw_ms, batt_ms;
static int batt = -1;

void ui_mark_dirty(void) { dirty = 1; }
void ui_quit_request(void) { R36_QUIT = 1; }
Col tab_accent(int tab) { return tab >= 0 && tab < NTABS ? PAL.accent[tab] : TEXT; }

/* ----------------------------------------------------------------------------------------- what pages share --- */
void draw_switch(int x, int y, int w, int h, int on, Col c)
{
    rbox(x, y, w, h, h / 2, on ? c : LINE);
    if (!on) d_rrect_line(R(x, y, w, h), h / 2, LINE2, 255);
    disc(on ? x + w - h / 2.f : x + h / 2.f, y + h / 2.f, h / 2.f - 3, on ? BG : DIM);
    text_c(F_BOLD, S_SM, on ? x + (w - h) / 2.f + 2 : x + h + (w - h) / 2.f - 2, vcen(S_SM, y, h), on ? theme_ink(c) : TEXT, on ? "ON" : "OFF");
}
/* the card on top of a page: its name, its switch and its state. Returns the y under it */
int page_head(int t, int y, int sel, const char *title, const char *status)
{
    int u = g_lay.u, p = g_lay.pad, w = g_lay.W - 2 * p, hh = u * 5 / 2, on = tab_on(t), swh = u * 13 / 10, sww = u * 7 / 2;
    Col c = tab_accent(t);
    float x = p + u, room, sw;
    rbox(p, y, w, hh, 5, sel ? PANEL2 : PANEL);
    if (sel) frame(p, y, w, hh, 2, ACCENT);
    fill(p, y + 4, 5, hh - 8, on ? c : FAINT);
    ui_hot(R(p, y, w, hh), HOT_HEAD, t, 0);
    x += text(F_BOLD, S_XL, x, vcen(S_XL, y, hh), on ? c : FAINT, title) + u;
    draw_switch((int)x, y + (hh - swh) / 2, sww, swh, on, c);
    ui_hot(R((int)x - u / 2, y, sww + u, hh), HOT_SWITCH, t, 0);
    room = p + w - u / 2 - (x + sww + u);
    sw = text_w(F_BOLD, S_SM, status);
    if (sw <= room) text_r(F_BOLD, S_SM, p + w - u / 2, vcen(S_SM, y, hh), on ? DIM : FAINT, status);
    else text_fit(F_BOLD, S_SM, x + sww + u, vcen(S_SM, y, hh), room, on ? DIM : FAINT, status);
    return y + hh + p;
}
void page_off(int t, int y, int h)
{
    int u = g_lay.u, bw = u * 17, bh = u * 5, bx = (g_lay.W - bw) / 2, by = y + (h - bh) / 2;
    char s[48];
    fill(0, y - 1, g_lay.W, h + 2, alpha(BG, 190));
    rbox(bx, by, bw, bh, 6, PANEL2);
    frame(bx, by, bw, bh, 2, RECC);
    snprintf(s, sizeof s, "%s IS OFF", tab_name(t));
    text_mid(S_XL, R(bx, by + u / 2, bw, u * 2), TEXT, s);
    snprintf(s, sizeof s, ui_touch() ? "Touch to turn it on" : "Press %s to turn it on", ui_button_name(PB_A));
    text_c(F_SEMI, S_MD, g_lay.W / 2.f, by + u * 3, DIM, s);
    ui_hot(R(0, y, g_lay.W, h), HOT_SWITCH, t, 0);
}

/* ---------------------------------------------------------------------------------------------- the top bar --- */
static void draw_top(void)
{
    int u = g_lay.u, h = g_lay.top_h, W = g_lay.W, right = W - g_lay.pad * 2, mo = midi_out_current();
    char pos[32], bpm[16], s[96];
    uint32_t b = clock_now();
    const char *unit = T.ext_locked ? "EXT" : "BPM";
    int aw = ui_pointing() && !T.ext_locked && !form_host ? (ui_touch() ? u * 9 / 4 : u * 3 / 2) : 0;      /* - and + beside the tempo */
    fill(0, 0, W, h, PANEL);
    hline(0, h - 1, W, LINE);
    right -= aw;
    snprintf(pos, sizeof pos, "%03d.%d.%d", (int)(b / PBAR) + 1, (int)(b % PBAR / PPQN) + 1, (int)(b % PPQN / P16) + 1);
    if (T.bpm10 % 10) snprintf(bpm, sizeof bpm, "%d.%d", T.bpm10 / 10, T.bpm10 % 10);
    else snprintf(bpm, sizeof bpm, "%d", T.bpm10 / 10);
    float wpos = text_w(F_BOLD, S_LG, "000.0.0"), wbpm = text_w(F_BOLD, S_LG, bpm), wl = text_w(F_SEMI, S_SM, unit);
    float w3 = text_w(F_BOLD, S_LG, "000");
    if (wbpm < w3) wbpm = w3;
    text_r(F_SEMI, S_SM, right, vcen(S_SM, 0, h) + u * 0.12f, T.ext_locked ? PLAYC : DIM, unit);
    text_r(F_BOLD, S_LG, right - wl - u / 4, vcen(S_LG, 0, h), TEXT, bpm);
    int px = right - (int)(wl + wbpm + wpos) - u - aw, ix = px - u, iy = h / 2, ir = u * 2 / 5;
    text(F_BOLD, S_LG, px, vcen(S_LG, 0, h), TEXT, pos);
    if (T.running) tri(ix - ir * 0.8f, iy - ir, ix - ir * 0.8f, iy + ir, ix + ir, iy, PLAYC);
    else fill(ix - ir + 1, iy - ir + 1, ir * 2 - 2, ir * 2 - 2, DIM);
    ui_hot(R(ix - u, 0, (int)(px - ix + u + wpos), h), HOT_PLAY, 0, 0);
    ui_hot(R((int)(px + wpos), 0, W - (int)(px + wpos), h), HOT_TEMPO, 0, 0);
    for (int i = 0; i < 2 && aw; i++) {
        Rect r = R(i ? right + u / 4 : right - (int)(wl + wbpm) - u / 2 - aw + u / 4, 4, aw - u / 4, h - 8);
        key_box(r, 0, 0);
        arrow(r, i ? 1 : -1, TEXT);
        ui_hot(i ? R(r.x, 0, W - r.x, h) : R(r.x - 2, 0, r.w + 4, h), HOT_BPM, i ? 1 : -1, 0);
    }
    float x = g_lay.pad * 3;
    x += text(F_BOLD, S_LG, x, vcen(S_LG, 0, h), ACCENT, "seq4all") + u;
    /* the app is silent without a synth on its MIDI port: that is worth a word */
    if (mo >= 0) snprintf(s, sizeof s, "MIDI  %s", midi_out_name(mo));
    else snprintf(s, sizeof s, "NO MIDI OUT");
    text_fit(F_SEMI, S_SM, x, vcen(S_SM, 0, h) + u * 0.12f, ix - u * 2 - x, mo >= 0 ? DIM : WARN, s);
    ui_hot(R(0, 0, ix - u, h), HOT_MIDI, 0, 0);
}
static void draw_tabs(void)
{
    int W = g_lay.W, p = g_lay.pad, y = g_lay.tabs.y + p, th = g_lay.tabs.h - p - 1, w = (W - p * (NTABS + 1)) / NTABS;
    for (int t = 0; t < NTABS; t++) {
        int x = p + t * (w + p), cur = t == tabs_current(), set = t == TAB_SETTINGS, on = set || tab_on(t);
        int fs = g_size_px[S_SM], keep = fs;
        rbox(x, y, w, th, 5, set || !on ? PANEL : tab_accent(t));
        if (!on) frame(x, y, w, th, 1, LINE2);
        while (fs > 9 && d_textw(fs, tab_name(t), 1) > w - 8) fs--;
        g_size_px[S_SM] = fs;
        text_c(F_BOLD, S_SM, x + w / 2.f, vcen(S_SM, set ? y : y + 2, set ? th : th / 2), set ? (cur ? TEXT : DIM) : on ? theme_ink(tab_accent(t)) : FAINT, tab_name(t));
        g_size_px[S_SM] = keep;
        if (!set) text_c(F_BOLD, S_SM, x + w / 2.f, vcen(S_SM, y + th / 2 - 1, th / 2), on ? theme_ink(tab_accent(t)) : RECC, !on ? "OFF" : tab_live(t) ? "PLAYING" : "ON");
        if (cur) frame(x - 2, y - 2, w + 4, th + 4, 3, TEXT);
        ui_hot(R(x, y, w, th), HOT_TAB, t, 0);
    }
}

/* ------------------------------------------------------------------------------------------- hints and panel --- */
static const char *const BTN[NPB] = {"A", "B", "X", "Y", "UP", "DOWN", "LEFT", "RIGHT", "L1", "R1", "L2", "R2", "L3", "R3", "START", "SELECT"};
static const char *const KEYN[NPB] = {"Z", "X", "S", "A", "UP", "DOWN", "LEFT", "RIGHT", "Q", "W", "1", "2", "3", "4", "ENTER", "SHIFT"};
const char *ui_button_name(int p) { return p < 0 || p >= NPB ? "" : PAD.kb ? KEYN[p] : BTN[p]; }
static int hx, hy, hh_, hlim;
/* which buttons a hint speaks of: it can be pressed with the mouse or a finger too. -1 none, -2 a finger has it elsewhere */
static const struct { const char *name; int8_t a, b; } CHIP[] = {{"A", PB_A, -1}, {"B", PB_B, -1}, {"X", PB_X, -1}, {"Y", PB_Y, -1}, {"L2 R2", PB_L2, PB_R2},
    {"<>", PB_LEFT, PB_RIGHT}, {"UP DOWN", PB_DOWN, PB_UP}, {"L1 R1", PB_L1, PB_R1}, {"hold A", -2, -1}, {"STICKS", -2, -1}, {"DRAG", -1, -1}};
static void touch_hint(int a, int b, const char *what)
{
    int u = g_lay.u, tw = (int)text_w(F_BOLD, S_MD, what), w = b >= 0 ? tw + u * 5 : tw + u * 2;
    if (a == -2 || a == PB_L1) return;                   /* the tiles and the dials are there to be touched */
    if (a < 0) { if (hx + tw < hlim) hx += (int)text(F_SEMI, S_SM, hx, vcen(S_SM, hy, hh_), DIM, what) + u; return; }
    if (w < u * 5) w = u * 5;
    if (hx + w > hlim) return;
    Rect r = R(hx, hy, w, hh_);
    key_box(r, ui_down(a) || (b >= 0 && ui_down(b)), ACCENT);
    text_mid(S_MD, r, ui_down(a) || (b >= 0 && ui_down(b)) ? theme_ink(ACCENT) : TEXT, what);
    if (b < 0) ui_hot(R(hx, g_lay.H - g_lay.hint_h, w, g_lay.hint_h), HOT_BTN, a, 0);
    else {
        arrow(R(hx, hy, u * 5 / 2, hh_), -1, TEXT);
        arrow(R(hx + w - u * 5 / 2, hy, u * 5 / 2, hh_), 1, TEXT);
        ui_hot(R(hx, g_lay.H - g_lay.hint_h, w / 2, g_lay.hint_h), HOT_BTN, a, 0);
        ui_hot(R(hx + w / 2, g_lay.H - g_lay.hint_h, w - w / 2, g_lay.hint_h), HOT_BTN, b, 0);
    }
    hx += w + g_lay.pad * 2;
}
static const char *key_name(const char *btn)             /* on a keyboard the hints name its keys */
{
    static const char *const KEYS[][2] = {{"A", "Z"}, {"B", "X"}, {"X", "S"}, {"Y", "A"}, {"L1 R1", "Q W"}, {"L2 R2", "1 2"}, {"hold A", "hold Z"},
        {"SELECT", "SHIFT"}, {"START", "ENTER"}, {"STICKS", "IJKL TFGH"}, {"L2", "1"}, {"R2", "2"}, {"L3", "3"}, {"R3", "4"}};
    for (int i = 0; i < (int)(sizeof KEYS / sizeof KEYS[0]) && PAD.kb; i++) if (!strcmp(btn, KEYS[i][0])) return KEYS[i][1];
    return btn;
}
void ui_hint(const char *btn, const char *what)
{
    int w, a = -1, b = -1, x = hx;
    for (int i = 0; i < (int)(sizeof CHIP / sizeof CHIP[0]); i++) if (!strcmp(btn, CHIP[i].name)) { a = CHIP[i].a; b = CHIP[i].b; }
    if (ui_touch()) { touch_hint(a, b, what); return; }
    btn = key_name(btn);
    w = chip_w(btn, what, hh_);
    if (hx + w > hlim) return;
    hx = hint_chip(hx, hy, hh_, btn, what, DIM);
    if (a < 0) return;
    if (b < 0) { ui_hot(R(x, hy, w, hh_), HOT_BTN, a, 0); return; }
    int bw = w - g_lay.u / 5 - (int)text_w(F_SEMI, S_SM, what);        /* a pair: its two halves, and the words count as more */
    ui_hot(R(x, hy, bw / 2, hh_), HOT_BTN, a, 0);
    ui_hot(R(x + bw / 2, hy, w - bw / 2, hh_), HOT_BTN, b, 0);
}
/* SELECT and START at the right end, where the mouse and a finger always find them */
static void layer_buttons(int l)
{
    static const struct { const char *btn, *what, *touch; int layer; } L[2] = {{"START", "play / project", "PROJECT", LY_PROJECT}, {"SELECT", "edit", "EDIT", LY_EDIT}};
    int u = g_lay.u, y0 = g_lay.H - g_lay.hint_h, set = tabs_current() == TAB_SETTINGS;
    for (int i = 0; i < 2 - set; i++) {
        int lit = l == L[i].layer, w = ui_touch() ? (i ? u * 5 : u * 7) : chip_w(key_name(L[i].btn), L[i].what, hh_);
        Rect r = R(hlim - w, hy, w, hh_);
        if (ui_touch()) {
            Col c = i ? g_theme.edit_fg : g_theme.proj_fg;
            key_box(r, 1, lit ? c : i ? g_theme.edit_bg : g_theme.proj_bg);
            if (!lit) frame(r.x, r.y, r.w, r.h, 1, c);
            text_mid(S_MD, r, lit ? BG : c, L[i].touch);
        } else hint_chip(r.x, hy, hh_, key_name(L[i].btn), L[i].what, lit ? TEXT : DIM);
        ui_hot(R(r.x - u / 6, y0, w + u / 6, g_lay.hint_h), HOT_LAYER, L[i].layer, 0);
        hlim -= w + u / 2;
    }
}
static void draw_hints(void)
{
    static const char *const BAT[5] = {"BAT LOW", "BAT 30%", "BAT 65%", "BAT 90%", "USB"};
    int u = g_lay.u, h = g_lay.hint_h, W = g_lay.W, y0 = g_lay.H - h, l = ui_layer(), t = tabs_current();
    char s[128];
    fill(0, y0, W, h, l == LY_EDIT ? g_theme.edit_bg : l == LY_PROJECT ? g_theme.proj_bg : PANEL);
    hline(0, y0, W, LINE);
    hh_ = h - g_lay.pad * 2 - 2;
    hy = y0 + (h - hh_) / 2;
    hx = g_lay.pad * 2;
    hlim = W - u / 2;
    if (batt >= 0) {
        const char *q = BAT[CLAMP(batt, 0, 4)];
        text_r(F_SEMI, S_SM, W - u / 2, vcen(S_SM, hy, hh_), batt == 0 ? RECC : FAINT, q);
        hlim -= (int)text_w(F_SEMI, S_SM, q) + u / 2;
    }
    if (ui_pointing()) layer_buttons(l);
    if (l == LY_EDIT) {
        if (tab_part(t) < 0) snprintf(s, sizeof s, "EDIT   %s", tab_name(t));
        else snprintf(s, sizeof s, "EDIT   %s   \xC2\xB7   CH %d   \xC2\xB7   OCT %+d", tab_name(t), tab_channel(t), tab_octave(t));
        text_fit(F_BOLD, S_SM, hx, vcen(S_SM, hy, hh_), hlim - hx, g_theme.edit_fg, s);
    } else if (l == LY_PROJECT) {
        snprintf(s, sizeof s, "PROJECT   %d BPM   \xC2\xB7   %s", T.bpm10 / 10, form_status_text());
        text_fit(F_BOLD, S_SM, hx, vcen(S_SM, hy, hh_), hlim - hx, g_theme.proj_fg, s);
    } else {
        tabs_hints();
        if (ui_pointing()) return;
        if (t != TAB_SETTINGS) ui_hint("SELECT", "edit");
        ui_hint("START", "play / project");
    }
}
/* the held layer's buttons: only those that do something here. Each of them can be pressed */
static void draw_panel(void)
{
    static const int ORDER[14] = {PB_A, PB_B, PB_X, PB_Y, PB_L1, PB_R1, PB_L2, PB_R2, PB_L3, PB_R3, PB_LEFT, PB_RIGHT, PB_UP, PB_DOWN};
    int l = ui_layer(), u = g_lay.u, p = g_lay.pad, cell[20], n = 0, t = tabs_current(), big = ui_touch(), open = ui_sticky() != LY_PLAIN;
    char s[64];
    if (l == LY_PLAIN || ui_layer_ms() < 130u) return;                     /* a tap on START shows nothing */
    for (int i = 0; i < 14; i++) {
        if (i >= 4 && i % 2 == 0 && n % 2) cell[n++] = -1;                 /* pairs stay side by side */
        int b = ORDER[i];
        if (ui_pointing() && i >= 12 && !(l == LY_EDIT && t == TAB_SONG)) b = i == 12 ? PB_DOWN : PB_UP;      /* less on the left, more on the right */
        if (ui_action_for(l, b)) cell[n++] = b;
    }
    if (l == LY_EDIT && tab_mode(t) == M_BUBBLES && tab_on(t)) { if (n % 2) cell[n++] = -1; cell[n++] = -2; }
    if (!n) return;
    if (n % 2) cell[n++] = -1;
    int rows = n / 2, rh = big ? u * 5 / 2 : u * 3 / 2, w = g_lay.W - 6 * p, x = 3 * p;
    if (rh * (rows + 1) + 5 * p > g_lay.body.h) rh = (g_lay.body.h - 5 * p) / (rows + 1);
    if (w > 32 * u) { w = 32 * u; x = (g_lay.W - w) / 2; }
    int h = rh * (rows + 1) + 4 * p, y = g_lay.H - g_lay.hint_h - h - p;
    Col c = l == LY_EDIT ? g_theme.edit_fg : g_theme.proj_fg;
    rbox(x, y, w, h, u / 3, PANEL);
    frame(x, y, w, h, 1, LINE2);
    fill(x, y, w, 3, c);
    ui_hot(R(x, y, w, h), HOT_PANEL, 0, 0);
    snprintf(s, sizeof s, "%s EDIT", tab_name(t));
    text(F_BOLD, S_MD, x + u / 2, vcen(S_MD, y + p, rh), c, l == LY_EDIT ? s : "TRANSPORT");
    text_r(F_SEMI, S_SM, x + w - u / 2, vcen(S_SM, y + p, rh), DIM, open ? "press beside it to close" : l == LY_EDIT ? "SELECT + START for 1 s quits" : "tap START: play / stop");
    hline(x + u / 2, y + rh + 2 * p, w - u, LINE);
    for (int i = 0; i < n; i++) {
        int k = cell[i], cw = w / 2, xx = x + cw * (i % 2) + u / 2, yy = y + 3 * p + rh * (1 + i / 2), a, lit;
        if (k == -1) continue;
        a = k < 0 ? 0 : ui_action_for(l, k);
        lit = k < 0 ? ui_stick(0) != 0 : ui_down(k) || (a == ACT_LOOP && CFG.song_loop) || (a == ACT_LATCH && CFG.latch);
        if (k == -2 && ui_pointing()) { draw_stick(R(xx, yy, cw - u, rh - p), 0, 0, "wind"); continue; }
        if (k >= 0) ui_hot(R(xx - u / 2, yy, cw, rh), HOT_BTN, k, 0);
        if (big) {
            Rect r = R(xx, yy, cw - u, rh - p);
            key_box(r, lit, c);
            text_mid(S_MD, r, lit ? BG : TEXT, ui_action_name(a));
            continue;
        }
        rbox(xx, yy, 3 * u, rh - p, u / 5, lit ? c : LINE);
        text_c(F_BOLD, S_SM, xx + 1.5f * u, vcen(S_SM, yy, rh - p), lit ? BG : TEXT, k < 0 ? "STICK" : ui_button_name(k));
        text_fit(F_SEMI, S_SM, xx + 3 * u + p, vcen(S_SM, yy, rh - p), w / 2 - 5 * u, lit ? c : TEXT, k < 0 ? "wind" : ui_action_name(a));
    }
}
static void draw_toast(void)
{
    const char *a = shell_toast_a(), *b = shell_toast_b();
    int u = g_lay.u, h = u * 2, w, x, y;
    char s[128];
    if (!a[0] || (int32_t)(shell_toast_until() - r36_ms()) <= 0) return;
    snprintf(s, sizeof s, b[0] ? "%s   \xC2\xB7   %s" : "%s", a, b);
    w = (int)text_w(F_BOLD, S_MD, s) + u * 2;
    if (w > g_lay.W - u) w = g_lay.W - u;
    x = (g_lay.W - w) / 2;                              /* a held layer covers the foot of the page: the message goes above it */
    y = ui_layer() == LY_PLAIN ? g_lay.H - g_lay.hint_h - h - u : g_lay.body.y + u * 3;
    rbox(x, y, w, h, u / 3, PANEL2);
    frame(x, y, w, h, 1, LINE2);
    text_fit(F_BOLD, S_MD, x + u, vcen(S_MD, y, h), w - 2 * u + 1, TEXT, s);
}

/* --------------------------------------------------------------------------------------------------- frame --- */
void ui_init(void) { dirty = 1; batt_ms = 0; }
void ui_draw_all(void)
{
    kit_layout(CV.w, CV.h);
    ui_clear_hot();
    fill(0, 0, CV.w, CV.h, BG);
    tabs_draw(g_lay.body);
    draw_top();
    draw_tabs();
    draw_panel();
    draw_hints();
    draw_toast();
}
int ui_frame(void)
{
    uint32_t t = r36_ms(), gap;
    int busy;
    if (!batt_ms || (int32_t)(t - batt_ms) > 5000) { batt = pf_battery(); batt_ms = t | 1u; }
    busy = T.running || (int32_t)(shell_toast_until() + 100u - t) > 0 || ui_layer() != LY_PLAIN || tab_mode(tabs_current()) == M_BUBBLES;
    gap = busy ? 33u : 500u;
    if (gap < draw_ms * 2) gap = draw_ms * 2;          /* a slow screen gets fewer pictures, never a busy CPU */
    if (t - last_draw < (dirty ? draw_ms : gap)) return 0;
    dirty = 0;
    last_draw = t;
    ui_draw_all();
    draw_ms = r36_ms() - t;
    return 1;
}
