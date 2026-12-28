/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * layers: what the buttons do. The grammar is daw4all's:
 *
 *   plain          the button's own action
 *   hold SELECT    editing: the tab on / off, its channel, its octave ...
 *   hold START     transport and project: tempo, song blocks, settings, panic ...
 *   tap START      play / stop
 *   SELECT + START held for one second: quit
 *
 * With the mouse or a finger a layer is opened and stays open (ui_sticky), and the buttons of its panel are pressed
 * there: they arrive here as the pad's own.
 *
 * The layer is taken when a button goes down. The panel a held layer shows, the hints and the dispatch all read
 * ui_action_for(), so they cannot disagree. */
#include "r36.h"

static uint8_t down[NPB], layer_at[NPB], raw[NPB];
static int act_at[NPB];
static uint32_t t_down[NPB], rep_next[NPB], quit_t, last_step;
static int ok_pending, ok_down, start_used, sticky, on_screen;

int ui_layer(void)
{
    if (down[PB_SELECT] && !down[PB_START]) return LY_EDIT;
    if (down[PB_START] && !down[PB_SELECT]) return LY_PROJECT;
    return down[PB_START] ? LY_PLAIN : sticky;
}
int ui_sticky(void) { return sticky; }
void ui_sticky_set(int l) { sticky = l; ui_mark_dirty(); }
uint32_t ui_layer_ms(void) { int l = ui_layer(); return l == LY_PLAIN ? 0 : sticky == l ? 1000 : r36_ms() - t_down[l == LY_EDIT ? PB_SELECT : PB_START]; }
int ui_down(int p) { return p >= 0 && p < NPB && down[p]; }
int ui_ok_held(void) { return ok_down && down[PB_A]; }
void ui_cancel_ok(void) { ok_pending = 0; }

/* the same speed as daw4all's: up to 16 detents a second */
int axis_turn(int i, float v, uint32_t dt)
{
    static float acc[4];
    int n;
    if (fabsf(v) < 0.02f) { acc[i] = 0; return 0; }
    acc[i] += (v < 0 ? -1.f : 1.f) * (0.3f + 0.7f * v * v) * 16.0f * (float)dt / 1000.0f;
    n = (int)acc[i];
    acc[i] -= (float)n;
    return n;
}

static int plain_action(int b)
{
    static const int P[NPB] = {[PB_A] = ACT_OK, [PB_B] = ACT_BACK, [PB_X] = ACT_ALT, [PB_Y] = ACT_MENU, [PB_UP] = ACT_UP,
        [PB_DOWN] = ACT_DOWN, [PB_LEFT] = ACT_LEFT, [PB_RIGHT] = ACT_RIGHT, [PB_L1] = ACT_TAB_PREV, [PB_R1] = ACT_TAB_NEXT,
        [PB_L2] = ACT_MINUS, [PB_R2] = ACT_PLUS};
    return P[b];
}
static int project_action(int b)
{
    int song = form_active();
    switch (b) {
    case PB_X: return tabs_current() == TAB_SETTINGS ? ACT_NONE : ACT_SETTINGS;
    case PB_Y: return ACT_PROJECTS;
    case PB_UP: return ACT_TEMPO_UP;
    case PB_DOWN: return ACT_TEMPO_DOWN;
    case PB_LEFT: return song ? ACT_BLOCK_PREV : ACT_NONE;
    case PB_RIGHT: return song ? ACT_BLOCK_NEXT : ACT_NONE;
    case PB_L2: return ACT_TO_START;
    case PB_R2: return song ? ACT_LOOP : ACT_NONE;
    case PB_L3: return ACT_TAP;
    case PB_R3: return ACT_PANIC;
    default: return ACT_NONE;
    }
}
static int edit_action(int b)
{
    int t = tabs_current(), m = tab_mode(t);
    if (t == TAB_SETTINGS) return ACT_NONE;
    if (b == PB_A) return ACT_ONOFF;
    if (b == PB_LEFT || b == PB_RIGHT) return tab_part(t) < 0 ? ACT_NONE : b == PB_LEFT ? ACT_CH_DOWN : ACT_CH_UP;
    if (!tab_on(t)) return ACT_NONE;
    switch (b) {
    case PB_UP: return t == TAB_SONG ? ACT_MOVE_UP : m == M_BREAKS ? ACT_NONE : ACT_OCT_UP;
    case PB_DOWN: return t == TAB_SONG ? ACT_MOVE_DOWN : m == M_BREAKS ? ACT_NONE : ACT_OCT_DOWN;
    case PB_B: return t == TAB_SONG || m == M_BUBBLES ? ACT_ERASE : ACT_NONE;
    case PB_X: return m == M_STEPS ? ACT_SOLO : t == TAB_PERFORM ? ACT_LATCH : ACT_NONE;
    case PB_Y: return m == M_STEPS ? ACT_KNOB_PAGE : m >= 0 ? ACT_TO_STEPS : ACT_NONE;
    default: return ACT_NONE;
    }
}
int ui_action_for(int layer, int b)
{
    if (b < 0 || b >= NPB || b == PB_START || b == PB_SELECT) return ACT_NONE;
    return layer == LY_PLAIN ? plain_action(b) : layer == LY_PROJECT ? project_action(b) : edit_action(b);
}
const char *ui_action_name(int a)
{
    int t = tabs_current();
    switch (a) {
    case ACT_ONOFF: return tab_on(t) ? "turn this tab off" : "turn this tab on";
    case ACT_CH_DOWN: return "MIDI channel -";
    case ACT_CH_UP: return "MIDI channel +";
    case ACT_OCT_DOWN: return "octave down";
    case ACT_OCT_UP: return "octave up";
    case ACT_TO_STEPS: return "copy into STEPS";
    case ACT_KNOB_PAGE: return "next knob page";
    case ACT_SOLO: return "solo track";
    case ACT_ERASE: return t == TAB_SONG ? "delete block" : "empty the box";
    case ACT_MOVE_UP: return "move block up";
    case ACT_MOVE_DOWN: return "move block down";
    case ACT_LATCH: return "latch";
    case ACT_SETTINGS: return "settings";
    case ACT_PROJECTS: return "projects";
    case ACT_TEMPO_UP: return "tempo +";
    case ACT_TEMPO_DOWN: return "tempo -";
    case ACT_BLOCK_PREV: return "previous block";
    case ACT_BLOCK_NEXT: return "next block";
    case ACT_TO_START: return "to start";
    case ACT_LOOP: return "loop the song";
    case ACT_TAP: return "tap tempo";
    case ACT_PANIC: return "all notes off";
    default: return 0;
    }
}
static int repeats(int a)
{
    return (a >= ACT_UP && a <= ACT_RIGHT) || a == ACT_MINUS || a == ACT_PLUS || a == ACT_TEMPO_UP || a == ACT_TEMPO_DOWN;
}
static void say_bpm(const char *what)
{
    char b[16];
    snprintf(b, sizeof b, "%d BPM", T.bpm10 / 10);
    toast(what, b);
}
void ui_do(int a)
{
    int t = tabs_current();
    ui_mark_dirty();
    switch (a) {
    case ACT_NONE: return;
    case ACT_TAB_PREV: tabs_tab(-1); return;
    case ACT_TAB_NEXT: tabs_tab(1); return;
    case ACT_PLAY: shell_transport_toggle(); return;
    case ACT_ONOFF: tab_toggle(t); return;
    case ACT_CH_DOWN: tab_channel_step(-1); return;
    case ACT_CH_UP: tab_channel_step(1); return;
    case ACT_OCT_DOWN: tab_octave_step(-1); return;
    case ACT_OCT_UP: tab_octave_step(1); return;
    case ACT_TO_STEPS: shell_capture(ENG[tab_mode(t)]->src, tab_mode(t) == M_BREAKS); return;
    case ACT_SETTINGS: sticky = LY_PLAIN; tabs_enter(TAB_SETTINGS); return;
    case ACT_PROJECTS: sticky = LY_PLAIN; tabs_enter(TAB_SETTINGS); settings_projects(); return;
    case ACT_TEMPO_UP: clock_set_bpm10(T.bpm10 / 10 * 10 + 10); say_bpm("TEMPO"); return;
    case ACT_TEMPO_DOWN: clock_set_bpm10((T.bpm10 + 9) / 10 * 10 - 10); say_bpm("TEMPO"); return;
    case ACT_BLOCK_PREV: form_step(-1); return;
    case ACT_BLOCK_NEXT: form_step(1); return;
    case ACT_TO_START: form_rewind(); toast("TO START", ""); return;
    case ACT_LOOP: form_loop_toggle(); return;
    case ACT_TAP: clock_tap(); say_bpm("TAP TEMPO"); return;
    case ACT_PANIC: tabs_panic(); shell_panic_all(); return;
    default: tabs_action(a); return;
    }
}
void ui_press(int p)
{
    uint32_t t = r36_ms();
    int l, a;
    if (p < 0 || p >= NPB || down[p]) return;
    if (sticky && !on_screen) {                         /* the pad again: its own layers are held */
        ui_sticky_set(LY_PLAIN);
        if (p == PB_B) return;
    }
    down[p] = 1;
    t_down[p] = t;
    act_at[p] = ACT_NONE;
    raw[p] = 0;
    ui_mark_dirty();
    if (p != PB_A) ok_pending = 0;                     /* A was held for another button: letting it go is not a tap */
    if (p == PB_SELECT || p == PB_START) {
        if (down[PB_SELECT] && down[PB_START]) { quit_t = t | 1u; start_used = 1; }
        else if (p == PB_START) start_used = 0;
        return;
    }
    if (down[PB_SELECT] && down[PB_START]) return;
    if (down[PB_START]) start_used = 1;
    l = ui_layer();
    layer_at[p] = (uint8_t)l;
    if (l == LY_PLAIN && tabs_raw(p, 1)) { raw[p] = 1; return; }
    a = ui_action_for(l, p);
    act_at[p] = a;
    rep_next[p] = t + 350;
    if (l == LY_PLAIN && a == ACT_OK) {
        ok_down = 1;
        if (tabs_ok_waits()) { ok_pending = 1; return; }
    }
    ui_do(a);
}
void ui_release(int p)
{
    if (p < 0 || p >= NPB || !down[p]) return;
    ui_mark_dirty();
    if (p == PB_A) {
        int tap = ok_pending;
        ok_pending = ok_down = 0;
        if (tap) ui_do(ACT_OK);
        eng_release_ok();
    }
    down[p] = 0;
    if (raw[p]) { raw[p] = 0; tabs_raw(p, 0); }
    if (p == PB_SELECT || p == PB_START) quit_t = 0;
    if (p == PB_START && !start_used && !down[PB_SELECT]) ui_do(ACT_PLAY);
}
void ui_button(int p, int on)
{
    on_screen = 1;
    if (on) ui_press(p);
    else ui_release(p);
    on_screen = 0;
}
void ui_step(void)
{
    uint32_t t = r36_ms(), dt = last_step ? t - last_step : 16;
    float ax[4] = {PAD.lx, PAD.ly, PAD.rx, PAD.ry};
    last_step = t;
    if (dt > 100) dt = 100;
    for (int i = 0; i < 4; i++) if (ui_stick(i) != 0) ax[i] = ui_stick(i);
    ui_pointer_step(t);
    if (quit_t && (int32_t)(t - quit_t) >= 1000) { quit_t = 0; R36_QUIT = 1; }
    for (int p = 0; p < NPB; p++)
        if (down[p] && !raw[p] && repeats(act_at[p]) && (int32_t)(t - rep_next[p]) >= 0 && layer_at[p] == ui_layer()) {
            rep_next[p] = t + 70;
            ui_do(act_at[p]);
        }
    tabs_frame(dt, ax);
}
