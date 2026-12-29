/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * pointer: the mouse and every finger. A page says what it drew where (ui_hot), and a press goes to the same function the
 * pad uses. What each thing does:
 *
 *   a dial, the BPM     dragged up or to the right for more, or turned with the wheel. A tap on the BPM taps the tempo
 *   a pad, a chord      sounds as long as it is held; several fingers play several pads
 *   an arrow            one step, and on while it is held
 *   a step              tapped: on / off. Dragged up or down: its note, sideways: its velocity
 *   a list              dragged to scroll, tapped to choose
 *   a button of the bar or of a layer's panel    presses that button of the pad (layers.c)
 *
 * ui_state() and the ui_test_ functions are for the tests. */
#include "kit.h"

#define NHOT 500
#define NPTR 11
typedef struct { Rect r; int code, a, b; } Hot;
typedef struct { int used, x0, y0, x, y, done, axis, moved; int64_t id; Hot h; uint32_t t, rep; } Ptr;
static Hot hots[NHOT];
static int nhot;
static Ptr ptrs[NPTR];
static float stick[4];

void ui_clear_hot(void) { nhot = 0; }
void ui_hot(Rect r, int code, int a, int b) { if (nhot < NHOT && r.w > 0 && r.h > 0) hots[nhot++] = (Hot){r, code, a, b}; }
int ui_touch(void) { return PAD.ptr == 2; }
int ui_pointing(void) { return PAD.ptr || PAD.kb; }
float ui_stick(int i) { return stick[i & 3]; }

static Hot *hot_at(int x, int y)
{
    Hot *best = 0;
    int near = ui_touch() ? g_lay.u / 2 : 0;
    for (int i = nhot - 1; i >= 0; i--) {
        Rect r = hots[i].r;
        if (x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h) return &hots[i];
    }
    for (int i = nhot - 1; i >= 0 && near; i--) {        /* a finger that fell into a gap means what is beside it */
        Rect r = hots[i].r;
        int dx = x < r.x ? r.x - x : x >= r.x + r.w ? x - r.x - r.w + 1 : 0, dy = y < r.y ? r.y - y : y >= r.y + r.h ? y - r.y - r.h + 1 : 0;
        int d = dx > dy ? dx : dy;
        if (d < near) { near = d; best = &hots[i]; }
    }
    return best;
}
static Ptr *find(int64_t id) { for (int i = 0; i < NPTR; i++) if (ptrs[i].used && ptrs[i].id == id) return &ptrs[i]; return 0; }
static int stays_open(int code) { return code == HOT_BTN || code == HOT_LAYER || code == HOT_STICK || code == HOT_PANEL || code == HOT_PLAY || code == HOT_TEMPO || code == HOT_BPM; }
static void stick_set(Ptr *p, int on)
{
    Rect r = p->h.r;
    int i = (p->h.a & 1) * 2;
    stick[i] = on ? CLAMP((p->x - r.x - r.w / 2.f) / (r.w / 2.f), -1.f, 1.f) : 0;
    stick[i + 1] = on && p->h.b ? CLAMP((r.y + r.h / 2.f - p->y) / (r.h / 2.f), -1.f, 1.f) : 0;
}

void ui_pointer_down(int64_t id, int x, int y)
{
    Ptr *p;
    Hot *h;
    ui_mark_dirty();
    if (find(id)) ui_pointer_up(id);
    p = 0;
    for (int i = 0; i < NPTR && !p; i++) if (!ptrs[i].used) p = &ptrs[i];
    if (!p) return;
    h = hot_at(x, y);
    memset(p, 0, sizeof *p);
    p->used = 1;
    p->id = id;
    p->x0 = p->x = x;
    p->y0 = p->y = y;
    p->t = r36_ms();
    p->rep = p->t + 400;
    if (h) p->h = *h;
    if (ui_sticky() && !stays_open(p->h.code)) {        /* beside an open panel: that closes it, and nothing else */
        ui_sticky_set(LY_PLAIN);
        p->h.code = HOT_NONE;
        return;
    }
    switch (p->h.code) {
    case HOT_NONE: case HOT_PANEL: case HOT_KNOB: case HOT_TEMPO: break;
    case HOT_STEP: case HOT_SETROW: case HOT_SONG: break;        /* known when it is let go: it may become a drag */
    case HOT_TAB: tabs_enter(p->h.a); break;
    case HOT_PLAY: ui_do(ACT_PLAY); break;
    case HOT_SWITCH: tab_toggle(p->h.a); break;
    case HOT_MIDI: tabs_enter(TAB_SETTINGS); settings_midi(); break;
    case HOT_PERF: perform_pad(p->h.a, 1); break;
    case HOT_MOD: perform_mod(p->h.a, 1, 0); break;
    case HOT_BTN: ui_button(p->h.a, 1); break;
    case HOT_LAYER: ui_sticky_set(ui_layer() == p->h.a ? LY_PLAIN : p->h.a); break;
    case HOT_STICK: stick_set(p, 1); break;
    case HOT_BPM: ui_do(p->h.a > 0 ? ACT_TEMPO_UP : ACT_TEMPO_DOWN); break;
    default: tabs_hot(p->h.code, p->h.a, p->h.b, x, y); break;
    }
}
void ui_pointer_move(int64_t id, int x, int y)
{
    Ptr *p = find(id);
    int u = g_lay.u, step = u / 3 > 3 ? u / 3 : 3, dx, dy, n;
    if (!p) return;
    p->x = x;
    p->y = y;
    dx = x - p->x0;
    dy = p->y0 - y;                                      /* up is more */
    if (!p->moved && (abs(dx) > (ui_touch() ? u / 2 : u / 4) || abs(dy) > (ui_touch() ? u / 2 : u / 4))) p->moved = 1;
    switch (p->h.code) {
    case HOT_KNOB: case HOT_TEMPO:
        if (p->h.code == HOT_KNOB && tabs_current() == TAB_SONG && (p->h.a & 1)) step = u;        /* eight sections, and on / off */
        n = (dy + dx) / step - p->done;                  /* a dial at the edge of the screen has room on one side only */
        if (!n) return;
        p->done += n;
        p->moved = 1;
        if (p->h.code == HOT_KNOB) tabs_knob(p->h.a, n);
        else for (int i = 0; i < abs(n); i++) ui_do(n > 0 ? ACT_TEMPO_UP : ACT_TEMPO_DOWN);
        break;
    case HOT_STEP:                                       /* the first direction counts: it does not change halfway */
        if (!p->moved) return;
        if (!p->axis) p->axis = abs(dy) >= abs(dx) ? 1 : 2;
        n = (p->axis == 1 ? dy : dx) / (u / 2) - p->done;
        if (!n) return;
        p->done += n;
        eng_step_drag(p->h.a, p->h.b, p->axis - 1, n);
        break;
    case HOT_SETROW: case HOT_SONG:
        if (!p->moved || p->h.r.h < 1) return;
        n = (dy + (dy > 0 ? p->h.r.h / 2 : -p->h.r.h / 2)) / p->h.r.h - p->done;
        if (!n) return;
        p->done += n;
        if (p->h.code == HOT_SETROW) settings_scroll(n);
        else if (p->h.b) form_scroll(n);
        break;
    case HOT_STICK: stick_set(p, 1); break;
    default: return;
    }
    ui_mark_dirty();
}
static void let_go(Ptr *p, int tap)
{
    switch (p->h.code) {
    case HOT_STEP: case HOT_SETROW: case HOT_SONG: if (tap && !p->moved) tabs_hot(p->h.code, p->h.a, p->h.b, p->x, p->y); break;
    case HOT_KNOB: if (tap && !p->moved) tabs_tap(p->h.a); break;
    case HOT_TEMPO: if (tap && !p->moved) ui_do(ACT_TAP); break;
    case HOT_PERF: perform_pad(p->h.a, 0); break;
    case HOT_MOD: perform_mod(p->h.a, 0, r36_ms() - p->t > 350u); break;
    case HOT_BTN: ui_button(p->h.a, 0); break;
    case HOT_CHORD: eng_release_ok(); break;
    case HOT_STICK: stick_set(p, 0); break;
    default: break;
    }
    p->used = 0;
    ui_mark_dirty();
}
void ui_pointer_up(int64_t id) { Ptr *p = find(id); if (p) let_go(p, 1); }
void ui_pointer_cancel(void)                             /* the window or the app goes away: let go of all, and do nothing more */
{
    for (int i = 0; i < NPTR; i++) if (ptrs[i].used) let_go(&ptrs[i], 0);
    ui_sticky_set(LY_PLAIN);
}
/* Another page: what the old one drew is not there any more, neither for a new press nor for a finger that is still
 * down. The bar on top and the tiles are the same everywhere, and what has to be let go of stays known. */
void ui_page_changed(void)
{
    int n = 0;
    for (int i = 0; i < nhot; i++) {
        int c = hots[i].code;
        if (c == HOT_TAB || c == HOT_PLAY || c == HOT_TEMPO || c == HOT_BPM || c == HOT_MIDI) hots[n++] = hots[i];
    }
    nhot = n;
    for (int i = 0; i < NPTR; i++) {
        int c = ptrs[i].h.code;
        if (ptrs[i].used && c != HOT_BTN && c != HOT_PERF && c != HOT_MOD && c != HOT_CHORD && c != HOT_STICK) ptrs[i].h.code = HOT_NONE;
    }
}
void ui_pointer_step(uint32_t t)                         /* held arrows go on */
{
    for (int i = 0; i < NPTR; i++) {
        Ptr *p = &ptrs[i];
        if (!p->used || (p->h.code != HOT_SETVAL && p->h.code != HOT_BOX && p->h.code != HOT_BPM) || (int32_t)(t - p->rep) < 0) continue;
        p->rep = t + 90;
        if (p->h.code == HOT_BPM) ui_do(p->h.a > 0 ? ACT_TEMPO_UP : ACT_TEMPO_DOWN);
        else tabs_hot(p->h.code, p->h.a, p->h.b, p->x, p->y);
    }
}

#define MOUSE (-1)
static void mouse_used(void) { if (!PAD.ptr) { PAD.ptr = 1; ui_mark_dirty(); } }
void ui_mouse_down(int x, int y) { PAD.ptr = 1; ui_pointer_down(MOUSE, x, y); }
void ui_mouse_move(int x, int y) { mouse_used(); ui_pointer_move(MOUSE, x, y); }
void ui_mouse_up(void) { ui_pointer_up(MOUSE); }
void ui_wheel(int x, int y, int d)
{
    Hot *h = hot_at(x, y);
    mouse_used();
    if (!h || !d) return;
    if (h->code == HOT_KNOB) tabs_knob(h->a, d);
    else if (h->code == HOT_TEMPO) for (int i = 0; i < abs(d) && i < 20; i++) ui_do(d > 0 ? ACT_TEMPO_UP : ACT_TEMPO_DOWN);
    else tabs_wheel(h->code, h->a, h->b, d);
    ui_mark_dirty();
}
void ui_finger(int what, int64_t id, int x, int y)       /* 0 down, 1 move, 2 up */
{
    if (PAD.ptr != 2) { PAD.ptr = 2; ui_mark_dirty(); }  /* the bar grows with the next picture; this press means what is on the screen now */
    if (what == 0) ui_pointer_down(id, x, y);
    else if (what == 1) ui_pointer_move(id, x, y);
    else ui_pointer_up(id);
}

/* --------------------------------------------------------------------------------------------------- tests --- */
static const char *const CODE[] = {"NONE", "TAB", "PLAY", "HEAD", "SWITCH", "KNOB", "PERF", "SONG", "DRIVE", "ENG", "BOX", "STEP", "PLACE", "CHORD", "SETTAB", "SETROW",
    "SETSW", "BTN", "LAYER", "PANEL", "TEMPO", "MIDI", "MOD", "STICK", "TRACK", "SLICE", "SETVAL", "SETDO", "BPM"};
_Static_assert(sizeof CODE / sizeof CODE[0] == HOT_BPM + 1, "a name for every HOT_");
/* "KNOB:2:0" finds what was drawn with that meaning; a press in its middle must reach it. Returns 0 if it cannot */
int ui_test_find(const char *s, int *x, int *y)
{
    char n[16];
    int a = 0, b = 0, c;
    if (sscanf(s, "%15[A-Z]:%d:%d", n, &a, &b) < 1) return 0;
    for (c = 0; c < (int)(sizeof CODE / sizeof CODE[0]); c++) if (!strcmp(CODE[c], n)) break;
    for (int i = nhot - 1; i >= 0; i--) {
        Hot *h = &hots[i], *got;
        if (h->code != c || (c != HOT_PLACE && (h->a != a || (h->b != b && c != HOT_SETROW)))) continue;
        *x = h->r.x + h->r.w / 2;
        *y = h->r.y + h->r.h / 2;
        got = hot_at(*x, *y);
        if (got == h) return 1;
        r36_log("script: %s lies under %s:%d:%d", s, CODE[got->code], got->a, got->b);
        return 0;
    }
    r36_log("script: no %s on this page", s);
    return 0;
}
/* everything that can be pressed here, for the test that looks for gaps and for things that are too small */
void ui_test_list(void)
{
    printf("hots u=%d", g_lay.u);
    for (int i = 0; i < nhot; i++) printf(" %s:%d:%d:%d:%d:%d:%d", CODE[hots[i].code], hots[i].a, hots[i].b, hots[i].r.x, hots[i].r.y, hots[i].r.w, hots[i].r.h);
    printf("\n");
    fflush(stdout);
}
/* how far the picture of an engine is from both sides of its panel, read back from the pixels: over all of it, and for
 * every line of pixels that crosses something wider than a word of two letters (a die) */
void ui_test_ink(void)
{
    int x0 = 0, y0 = 0, w = 0, end = 0, l0 = 1 << 20, r0 = 1 << 20;
    for (int i = 0; i < nhot; i++) if (hots[i].code == HOT_ENG && hots[i].a == 3) { x0 = hots[i].r.x + 4; y0 = hots[i].r.y; w = hots[i].r.w - 8; end = y0 + hots[i].r.h - 4; }
    for (int i = 0; i < nhot; i++) if ((hots[i].code == HOT_BOX || hots[i].code == HOT_CHORD) && hots[i].r.y - 2 < end) end = hots[i].r.y - 2;
    if (!w) { r36_log("script: no picture here, cannot do ink"); return; }
    uint32_t panel = CV.px[(y0 + 4) * CV.w + x0 + w / 2];
    printf("ink u=%d rows=", g_lay.u);
    for (int y = y0 + g_lay.u * 2; y < end; y++) {
        int l = -1, r = -1, run = 0;
        for (int x = 0; x < w; x++) {
            if (CV.px[y * CV.w + x0 + x] == panel) { run = 0; continue; }
            if (x < l0) l0 = x;
            if (w - 1 - x < r0) r0 = w - 1 - x;
            if (++run < g_lay.u * 3 / 2) continue;
            if (l < 0) l = x - run + 1;
            r = w - 1 - x;
        }
        if (l >= 0) printf("%d:%d:%d,", l, r, end - y);
    }
    printf(" all=%d:%d\n", l0, r0);
    fflush(stdout);
}
/* one line with what the current page holds, for the tests (S4A_SCRIPT "...:state") */
void ui_state(void)
{
    static const char *const N[NPB] = {"A", "B", "X", "Y", "UP", "DOWN", "LEFT", "RIGHT", "L1", "R1", "L2", "R2", "L3", "R3", "START", "SELECT"};
    int t = tabs_current();
    printf("state tab=%s|on=%d|live=%d|ch=%d|oct=%d|play=%d|pulse=%u|bpm=%d|energy=%d|layer=%d|ptr=%d|quit=%d|toast=%s;%s", tab_name(t), tab_on(t), tab_live(t),
           tab_channel(t), tab_octave(t), T.running, (unsigned)clock_now(), T.bpm10, T.energy, ui_layer(), PAD.ptr, R36_QUIT, shell_toast_a(), shell_toast_b());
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
