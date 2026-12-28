/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * tabs: the nine tabs, what on and off mean, and which page gets an action. A tab that is on plays when the transport
 * runs; with SONG on, only while the current block asks for it. Looking at a tab never starts or stops anything. */
#include "kit.h"
#include "engine_view.h"

static const char *const NAME[NTABS] = {"PERFORM", "SONG", "STEPS", "PARTICLES", "HARMONY", "MELODY", "ALEATORIC", "BREAKBEAT", "SETTINGS"};
static const char *const SHORT[NTABS] = {"PERF", "SONG", "STEP", "PART", "HARM", "MEL", "ALEA", "BRK", "SET"};
static const int MODE[NTABS] = {-1, -1, M_STEPS, M_BUBBLES, M_MOODS, M_TUNES, M_DICE, M_BREAKS, -1};
static int current = TAB_PERFORM, learn_into = -1;

const char *tab_name(int t) { return t >= 0 && t < NTABS ? NAME[t] : ""; }
const char *tab_short(int t) { return t >= 0 && t < NTABS ? SHORT[t] : ""; }
int tab_mode(int t) { return t >= 0 && t < NTABS ? MODE[t] : -1; }
int tab_for_mode(int m) { for (int t = 0; t < NTABS; t++) if (MODE[t] == m && m >= 0) return t; return -1; }
int tabs_current(void) { return current; }
int tab_on(int t) { return t >= 0 && t < NTABS ? CFG.tab_on[t] != 0 : 0; }
int tab_octave(int t) { return t >= 0 && t < NTABS ? CFG.tab_oct[t] : 0; }
int tab_part(int t)
{
    switch (t) {
    case TAB_PERFORM: case TAB_TUNES: return PART_LEAD;
    case TAB_BUBBLES: return PART_BUBBLES;
    case TAB_MOODS: return PART_CHORDS;
    case TAB_DICE: return PART_DICE;
    case TAB_BREAKS: return PART_DRUMS;
    default: return -1;                      /* SONG drives the others; STEPS has a part per track */
    }
}
int tab_channel(int t) { int p = tab_part(t); return p >= 0 ? S.part[p].ch + 1 : 0; }
int tab_live(int t)
{
    int m = tab_mode(t);
    if (!tab_on(t)) return 0;
    if (t == TAB_PERFORM) return perform_live();
    if (t == TAB_SONG) return T.running != 0;
    return m >= 0 && T.running && ENG[m]->running;
}
const char *tab_state(int t)
{
    int m = tab_mode(t);
    if (!tab_on(t)) return "SILENT";
    if (tab_live(t)) return "PLAYING";
    if (m >= 0 && T.running) return shell_running(m) ? "NEXT BAR" : "NOT IN THIS BLOCK";
    return "READY";
}

/* what should run now: every tab that is on, or with SONG playing the ones its block asks for */
void tabs_sync(void)
{
    for (int t = 0; t < NTABS; t++) {
        int m = tab_mode(t);
        if (m < 0) continue;
        int want = tab_on(t) && (!T.running || !form_active() || form_wants(t));
        if (want) engine_set_running(m, 1);
        else if (shell_running(m)) {
            if (T.running) out_cancel(ENG[m]->src, clock_now() + 1);
            shell_engine_force(m, 0);
        }
    }
    cur_mode = tab_on(current) && tab_mode(current) >= 0 ? tab_mode(current) : M_HUB;
}
void tab_toggle(int t)
{
    if (t < 0 || t >= TAB_SETTINGS) return;
    CFG.tab_on[t] = !CFG.tab_on[t];
    if (!CFG.tab_on[t]) {
        if (t == TAB_PERFORM) perform_release_all();
        if (t == current) eng_leave();
    }
    tabs_sync();
    toast(tab_name(t), CFG.tab_on[t] ? "ON" : "OFF");
    cfg_save();
    ui_mark_dirty();
}
void tab_channel_set(int t, int dir)
{
    int p = tab_part(t);
    char b[16];
    if (p < 0) return;
    S.part[p].ch = (uint8_t)wrapi_pub(S.part[p].ch + dir, 16);
    settings_touch();
    snprintf(b, sizeof b, "CH %d", S.part[p].ch + 1);
    toast(tab_name(t), b);
    ui_mark_dirty();
}
void tab_channel_step(int dir) { tab_channel_set(current, dir); }
void tab_octave_step(int dir)
{
    char b[16];
    if (current == TAB_SETTINGS || current == TAB_SONG) return;
    CFG.tab_oct[current] = (int8_t)CLAMP((int)CFG.tab_oct[current] + dir, -3, 3);
    cfg_save();
    snprintf(b, sizeof b, "OCTAVE %+d", CFG.tab_oct[current]);
    toast(tab_name(current), b);
    ui_mark_dirty();
}

int wrapi_pub(int v, int n) { v %= n; return v < 0 ? v + n : v; }
const char *key_name_short(void)
{
    static char b[16];
    note_name(H.key, H.key, b, 0);
    engine_plain(b);
    return b;
}
const char *scale_name_short(void) { return SCALES[H.scale].nerd; }

/* ------------------------------------------------------------------------------------------------- moving --- */
void tabs_enter(int t)
{
    t = CLAMP(t, 0, NTABS - 1);
    if (t == current) return;
    ui_page_changed();
    perform_release_all();
    eng_leave();
    if (t == TAB_SETTINGS) settings_from(current);
    current = t;
    CFG.tab = (uint8_t)t;
    cfg_save();
    if (tab_mode(t) >= 0) eng_enter(t);
    if (t == TAB_SETTINGS) settings_enter();
    cur_mode = tab_on(t) && tab_mode(t) >= 0 ? tab_mode(t) : M_HUB;
    if (cur_mode == M_BUBBLES) particles_fill();
    ui_mark_dirty();
}
void tabs_tab(int d) { tabs_enter(wrapi_pub(current + d, NTABS)); }
void tabs_panic(void) { perform_release_all(); eng_release_ok(); }
void tabs_init(void)
{
    H.key = CFG.key % 12;
    H.scale = CFG.scale % NSCALES;
    current = CFG.tab < NTABS ? CFG.tab : TAB_PERFORM;
    perform_sync();
    form_init();
    if (tab_mode(current) >= 0) eng_enter(current);
    tabs_sync();
}

/* ------------------------------------------------------------------------------------- who gets the action --- */
/* PERFORM's buttons are the instrument. The release goes back to where the press went */
int tabs_raw(int p, int down)
{
    if (!down) { perform_button(p, 0); return 1; }
    return current == TAB_PERFORM && tab_on(current) ? perform_button(p, 1) : 0;
}
/* A waits for its release where it can also be held for a chord with another button */
int tabs_ok_waits(void) { return tab_mode(current) >= 0 && tab_on(current) && !eng_ok_now(); }
void tabs_action(int a)
{
    if (current == TAB_SETTINGS) { settings_action(a); return; }
    if (!tab_on(current)) { if (a == ACT_OK) tab_toggle(current); return; }
    if (a == ACT_LATCH) { perform_latch(); return; }
    if (current == TAB_SONG) form_action(a);
    else if (tab_mode(current) >= 0) eng_action(a);
}
void tabs_frame(uint32_t dt, const float ax[4])
{
    if (current == TAB_PERFORM) perform_frame(dt, ax);
    else if (current == TAB_SONG) form_frame(dt, ax);
    else if (current == TAB_SETTINGS) settings_frame(dt, ax);
    else eng_frame(dt, ax);
}
void tabs_knob(int k, int d)
{
    if (current == TAB_PERFORM) perform_knob(k, d);
    else if (current == TAB_SONG) form_knob(k, d);
    else if (tab_mode(current) >= 0) eng_knob(k, d);
}
void tabs_tap(int k)
{
    if (current == TAB_SONG && k == 3 && tab_on(current)) form_loop_toggle();
    else if (tab_mode(current) >= 0) eng_tap(k);
}
void tabs_hot(int code, int a, int b, int mx, int my)
{
    if (current == TAB_SETTINGS) settings_hot(code, a, b);
    else if (!tab_on(current)) return;
    else if (current == TAB_SONG) form_hot(code, a, b);
    else if (tab_mode(current) >= 0) eng_hot(code, a, b, mx, my);
}
void tabs_wheel(int code, int a, int b, int d)
{
    if (current == TAB_SETTINGS) settings_wheel(d);
    else if (current == TAB_SONG) form_wheel(d);
    else if (tab_mode(current) >= 0) eng_wheel(code, a, d);
    (void)b;
}
void tabs_draw(Rect b)
{
    if (current == TAB_PERFORM) perform_draw(b);
    else if (current == TAB_SONG) form_draw(b);
    else if (current == TAB_SETTINGS) settings_draw(b);
    else eng_draw(b, current);
}
void tabs_hints(void)
{
    if (current == TAB_SETTINGS) settings_hints();
    else if (!tab_on(current)) { ui_hint("A", "turn it on"); ui_hint("L1 R1", "tabs"); }
    else if (current == TAB_PERFORM) perform_hints();
    else if (current == TAB_SONG) form_hints();
    else eng_hints();
}

/* ------------------------------------------------------------------------------------------------ MIDI in --- */
void tabs_learn_into(int idx) { learn_into = idx; }
void tabs_midi_action(int act, int on, int val)
{
    int pads = (act >= PA_PAD1 && act <= PA_LATCH) || act == PA_OCTDN || act == PA_OCTUP;
    if (pads && on && (current != TAB_PERFORM || !tab_on(TAB_PERFORM))) return;   /* the pads are PERFORM's; a release always counts */
    perform_midi(act, on, val);
}
void tabs_midi_learned(int type, int ch, int num)
{
    int i = learn_into >= 0 && learn_into < CFG.n_midi ? learn_into : CFG.n_midi;
    char b[24];
    learn_into = -1;
    if (i >= NMREC) { toast("THE MIDI MAP IS FULL", ""); return; }
    if (i == CFG.n_midi) { CFG.n_midi++; CFG.midi[i].act = PA_PAD1; }
    CFG.midi[i].type = type == MIDI_CC;
    CFG.midi[i].ch = (uint8_t)ch;
    CFG.midi[i].num = (uint8_t)num;
    cfg_save();
    snprintf(b, sizeof b, "%s %d, CH %d", type == MIDI_CC ? "CC" : "NOTE", num, ch + 1);
    toast("MIDI LEARNED", b);
    ui_mark_dirty();
}
