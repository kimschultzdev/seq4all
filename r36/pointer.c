/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * pointer: the mouse and the touch screen. A page says what it drew where (ui_hot), and a press goes to the same
 * function the pad uses. A dial is dragged up and down, or turned with the wheel. ui_state() is for the tests. */
#include "kit.h"

#define NHOT 400
typedef struct { Rect r; int code, a, b; } Hot;
static Hot hots[NHOT];
static int nhot, drag_k = -1, drag_y, held_pad = -1;

void ui_clear_hot(void) { nhot = 0; }
void ui_hot(Rect r, int code, int a, int b) { if (nhot < NHOT) hots[nhot++] = (Hot){r, code, a, b}; }
static Hot *hot_at(int x, int y)
{
    for (int i = nhot - 1; i >= 0; i--) {
        Rect r = hots[i].r;
        if (x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h) return &hots[i];
    }
    return 0;
}
void ui_mouse_down(int x, int y)
{
    Hot *h = hot_at(x, y);
    ui_mark_dirty();
    if (!h) return;
    switch (h->code) {
    case HOT_TAB: tabs_enter(h->a); break;
    case HOT_PLAY: ui_do(ACT_PLAY); break;
    case HOT_SWITCH: tab_toggle(h->a); break;
    case HOT_KNOB: drag_k = h->a; drag_y = y; break;
    case HOT_PERF: held_pad = h->a; perform_pad(h->a, 1); break;
    default: tabs_hot(h->code, h->a, h->b, x, y); break;
    }
}
void ui_mouse_move(int x, int y)
{
    int step = g_lay.u / 3 > 3 ? g_lay.u / 3 : 3, n;
    (void)x;
    if (drag_k < 0) return;
    n = (drag_y - y) / step;
    if (!n) return;
    drag_y -= n * step;
    tabs_knob(drag_k, n);
    ui_mark_dirty();
}
void ui_mouse_up(void)
{
    drag_k = -1;
    if (held_pad >= 0) perform_pad(held_pad, 0);
    held_pad = -1;
    eng_release_ok();
    ui_mark_dirty();
}
void ui_wheel(int x, int y, int d)
{
    Hot *h = hot_at(x, y);
    if (!h || !d) return;
    if (h->code == HOT_KNOB) tabs_knob(h->a, d);
    else tabs_wheel(h->code, h->a, h->b, d);
    ui_mark_dirty();
}

/* one line with what the current page holds, for the tests (S4A_SCRIPT "...:state") */
void ui_state(void)
{
    static const char *const N[NPB] = {"A", "B", "X", "Y", "UP", "DOWN", "LEFT", "RIGHT", "L1", "R1", "L2", "R2", "L3", "R3", "START", "SELECT"};
    int t = tabs_current();
    printf("state tab=%s|on=%d|live=%d|ch=%d|oct=%d|play=%d|pulse=%u|bpm=%d|energy=%d|layer=%d|quit=%d|toast=%s;%s", tab_name(t), tab_on(t), tab_live(t),
           tab_channel(t), tab_octave(t), T.running, (unsigned)clock_now(), T.bpm10, T.energy, ui_layer(), R36_QUIT, shell_toast_a(), shell_toast_b());
    printf("|lives=");
    for (int i = 0; i < NTABS; i++) printf("%d", tab_live(i));
    printf("|ons=");
    for (int i = 0; i < NTABS; i++) printf("%d", tab_on(i));
    for (int l = LY_EDIT; l <= LY_PROJECT; l++) {
        printf("|%s=", l == LY_EDIT ? "help" : "project");
        for (int p = 0; p < NPB; p++) if (ui_action_for(l, p)) printf("%s ", N[p]);
    }
    if (tab_mode(t) >= 0) eng_state();
    else if (t == TAB_SONG) form_state();
    else if (t == TAB_SETTINGS) settings_state();
    else perform_state();
    printf("\n");
    fflush(stdout);
}
