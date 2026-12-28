/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * settings: the last tab, built as daw4all's settings: categories on top (L2 / R2), a list under them. Up / down move,
 * left / right change, A does it, B goes back to the tab you came from. */
#include "kit.h"

enum { SG_TABS, SG_OUT, SG_IN, SG_BUTTONS, SG_PARTS, SG_PLAY, SG_PROJECTS, SG_THEME, SG_ABOUT, NSG };
static const char *const CAT[NSG] = {"TABS", "MIDI OUT", "MIDI IN", "BUTTONS", "PARTS", "PLAY", "PROJECTS", "THEME", "ABOUT"};
static const char *const CLKO[] = {"OFF", "WHILE PLAYING", "ALWAYS"};
static const char *const LAUNCH[] = {"NOW", "NEXT BEAT", "NEXT BAR", "2 BARS", "4 BARS"};
static const char *const DRUMS[NDMAP] = {"GM", "TR-8S", "VOLCA BEATS", "A CHANNEL PER DRUM", "CUSTOM"};
static const char *const EXT[4] = {"TRIADS", "7THS", "9THS", "11/13"};
static const int REMAP[12] = {PB_A, PB_B, PB_X, PB_Y, PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT, PB_L2, PB_R2, PB_L3, PB_R3};
static const char *const REMAP_N[12] = {"A", "B", "X", "Y", "UP", "DOWN", "LEFT", "RIGHT", "L2", "R2", "L3", "R3"};
enum { K_NONE, K_VALUE, K_SWITCH, K_DO };               /* what a row is: text, a value, a switch, something A does */
static int cat, row, top, free_, from = TAB_PERFORM, ask;      /* ask: 1 load, 2 save over, waiting for the second press */
static uint32_t ask_ms;

/* the parts by the names of the tabs that play them */
static const char *part_label(int i) { return i == PART_BUBBLES ? "PARTICLES" : i == PART_DICE ? "ALEATORIC" : i == PART_CHORDS ? "HARMONY" : PART_NAME[i]; }
static int nrows(void)
{
    static const int N[NSG] = {TAB_SETTINGS, 11, 0, 13, NPARTS, 11, NPROJ, 0, 7};
    return cat == SG_IN ? 4 + CFG.n_midi : cat == SG_THEME ? theme_count() : N[cat];
}
static const char *device(int out)
{
    static char b[80];
    int sel = out ? CFG.midi_out_sel : CFG.midi_in_sel, cur = out ? midi_out_current() : midi_in_current();
    const char *n = cur < 0 ? "none found" : out ? midi_out_name(cur) : midi_in_name(cur);
    if (sel == 254) return "NONE";
    if (sel == 255) { snprintf(b, sizeof b, "AUTO: %s", n); return b; }
    return n;
}
static void device_step(int out, int d)                 /* AUTO, each device, NONE */
{
    int n = out ? midi_out_count() : midi_in_count(), sel = out ? CFG.midi_out_sel : CFG.midi_in_sel;
    int at = sel == 255 ? 0 : sel == 254 ? n + 1 : CLAMP(sel, 0, n) + 1;
    at = CLAMP(at + d, 0, n + 1);
    sel = at == 0 ? 255 : at == n + 1 ? 254 : at - 1;
    if (out) { CFG.midi_out_sel = (uint8_t)sel; panic(); midi_out_open(sel == 255 ? -1 : sel == 254 ? -2 : sel); }
    else { CFG.midi_in_sel = (uint8_t)sel; midi_in_open(sel == 255 ? -1 : sel == 254 ? -2 : sel); }
    cfg_save();
}
/* one row: its name, its value and its kind; *on for a switch */
static int row_get(int i, char l[48], char v[80], int *on)
{
    l[0] = v[0] = 0;
    *on = 0;
#define L_(...) snprintf(l, 48, __VA_ARGS__)
#define V_(...) snprintf(v, 80, __VA_ARGS__)
    switch (cat) {
    case SG_OUT:
        if (i == 0) { L_("DEVICE"); V_("%s", device(1)); return K_VALUE; }
        if (i == 1) { L_("CLOCK OUT"); V_("%s", CLKO[S.clock_out % 3]); return K_VALUE; }
        if (i == 2) { L_("START / STOP OUT"); *on = S.transport_out; return K_SWITCH; }
        if (i == 3) { L_("THRU: MIDI IN TO MIDI OUT"); *on = S.thru; return K_SWITCH; }
        if (i == 4) { L_("FOLLOW THE CLOCK OF MIDI IN"); *on = S.clock_src != CLK_INTERNAL; return K_SWITCH; }
        if (i == 5) { L_("A TAB SWITCHED ON STARTS"); V_("%s", LAUNCH[S.launch_q % 5]); return K_VALUE; }
        if (i == 6) { L_("DRUM NOTES"); V_("%s", DRUMS[S.drum_map % NDMAP]); return K_VALUE; }
        L_("%s STICK %s  (CHORD OR BASS HELD)", i < 9 ? "LEFT" : "RIGHT", i % 2 ? "SIDEWAYS" : "UP / DOWN");
        if (CFG.cc_stick[i - 7]) V_("CC %d", CFG.cc_stick[i - 7]); else V_("OFF");
        return K_VALUE;
    case SG_IN:
        if (i == 0) { L_("DEVICE"); V_("%s", device(0)); return K_VALUE; }
        if (i == 1) { L_("USE THE MAP BELOW"); *on = CFG.midi_in_on; return K_SWITCH; }
        if (i == 2) { L_("CHANNEL"); if (CFG.midi_in_ch == 255) V_("ALL"); else V_("%d", CFG.midi_in_ch + 1); return K_VALUE; }
        if (i == 3) { L_("LEARN A NEW NOTE OR KNOB"); V_("%s", midi_learn_armed() ? "LISTENING ..." : midi_last_text()); return K_DO; }
        {
            MMap *m = &CFG.midi[i - 4];
            if (m->ch == 255) L_("%s %d, any channel", m->type ? "CC" : "NOTE", m->num);
            else L_("%s %d, CH %d", m->type ? "CC" : "NOTE", m->num, m->ch + 1);
            V_("%s", pa_name(m->act));
        }
        return K_VALUE;
    case SG_BUTTONS:
        if (i == 12) { L_("BACK TO THE FACTORY MAP"); return K_DO; }
        L_("%s ON PERFORM", REMAP_N[i]); V_("%s", pa_name(cfg_action(REMAP[i])));
        return K_VALUE;
    case SG_PARTS: L_("%s", part_label(i)); V_("CH %d", S.part[i].ch + 1); *on = !S.part[i].mute; return K_SWITCH;
    case SG_PLAY:
        switch (i) {
        case 0: L_("KEY"); V_("%s", key_name_short()); break;
        case 1: L_("SCALE"); V_("%s", scale_name_short()); break;
        case 2: L_("OCTAVE OF THE PADS"); V_("%d", CFG.octave); break;
        case 3: L_("EXTENSIONS OF THE CHORDS"); V_("%s", EXT[CFG.colour & 3]); break;
        case 4: L_("VELOCITY OF THE PADS"); V_("%d", CFG.velocity); break;
        case 5: L_("LATCH"); *on = CFG.latch; return K_SWITCH;
        case 6: L_("TEMPO"); V_("%d.%d BPM", T.bpm10 / 10, T.bpm10 % 10); break;
        case 7: L_("SWING"); V_("%d%%", T.swing); break;
        case 8: L_("ENERGY"); V_("%d%%", T.energy); break;
        case 9: L_("BARS COPIED INTO STEPS"); V_("%d", S.capture_bars ? S.capture_bars : 2); break;
        default: L_("ALL NOTES OFF"); return K_DO;
        }
        return K_VALUE;
    case SG_PROJECTS: L_("SLOT %d", i + 1); V_("%s", shell_project_exists(i) ? "SAVED" : "EMPTY"); return K_DO;
    case SG_THEME: L_("%s", theme_name(i)); if (CFG.theme == i) V_("IN USE"); return K_DO;
    case SG_ABOUT:
        switch (i) {
        case 0: L_("SEQ4ALL " R36_VERSION); V_("a MIDI sequencer: it needs a synth"); break;
        case 1: L_("BY"); V_("Kim Schultz  @kimschultz.jpg"); break;
        case 2: L_("WEB"); V_("kimschultz.com.br"); break;
        case 3: L_("LICENCE"); V_("GPL-3.0-or-later. FM-1 base (MPL-2.0): Charles Vestal"); break;
        case 4: L_("GAMEPAD"); V_("%s", pad_name()); break;
        case 5: L_("DATA"); V_("%s", R36_DATA); break;
        default: L_("QUIT"); V_("saves first"); return K_DO;
        }
        return K_NONE;
    default: return K_NONE;
    }
#undef L_
#undef V_
}
static void go(int c, int r) { ui_page_changed(); free_ = 0; cat = wrapi_pub(c, NSG); row = CLAMP(cat == SG_THEME ? CFG.theme : r, 0, nrows() - 1); top = 0; ask = 0; midi_learn_stop(); ui_mark_dirty(); }
static void change(int d)
{
    ask = 0;
    switch (cat) {
    case SG_TABS: tab_channel_set(row, d); break;
    case SG_OUT:
        if (row == 0) device_step(1, d);
        if (row == 1) S.clock_out = (uint8_t)CLAMP(S.clock_out + d, 0, 2);
        if (row == 2) S.transport_out = d > 0;
        if (row == 3) S.thru = d > 0;
        if (row == 4) S.clock_src = d > 0 ? CLK_AUTO : CLK_INTERNAL;
        if (row == 5) S.launch_q = (uint8_t)CLAMP(S.launch_q + d, 0, 4);
        if (row == 6) S.drum_map = (uint8_t)CLAMP(S.drum_map + d, 0, NDMAP - 1);
        if (row >= 7) { CFG.cc_stick[row - 7] = (uint8_t)CLAMP(CFG.cc_stick[row - 7] + d, 0, 127); cfg_save(); }
        settings_touch();
        break;
    case SG_IN:
        if (row == 0) device_step(0, d);
        if (row == 1) CFG.midi_in_on = d > 0;
        if (row == 2) { int c = CLAMP((CFG.midi_in_ch == 255 ? -1 : CFG.midi_in_ch) + d, -1, 15); CFG.midi_in_ch = (uint8_t)(c < 0 ? 255 : c); }
        if (row >= 4) CFG.midi[row - 4].act = (uint8_t)wrapi_pub(CFG.midi[row - 4].act + d, NPA);
        cfg_save();
        break;
    case SG_BUTTONS: if (row < 12) cfg_set_action(REMAP[row], wrapi_pub(cfg_action(REMAP[row]) + d, NPA)); break;
    case SG_PARTS: S.part[row].ch = (uint8_t)wrapi_pub(S.part[row].ch + d, 16); settings_touch(); break;
    case SG_PLAY:
        if (row == 0) { H.key = wrapi_pub(H.key + d, 12); CFG.key = (uint8_t)H.key; }
        if (row == 1) { H.scale = wrapi_pub(H.scale + d, NSCALES); CFG.scale = (uint8_t)H.scale; }
        if (row == 2) CFG.octave = (uint8_t)CLAMP(CFG.octave + d, 1, 7);
        if (row == 3) CFG.colour = (uint8_t)CLAMP(CFG.colour + d, 0, 3);
        if (row == 4) CFG.velocity = (uint8_t)CLAMP(CFG.velocity + d * 3, 1, 127);
        if (row == 5) CFG.latch = d > 0;
        if (row == 6) clock_set_bpm10(T.bpm10 + d * 10);
        if (row == 7) T.swing = (uint8_t)CLAMP(T.swing + d, 50, 75);
        if (row == 8) T.energy = (uint8_t)CLAMP(T.energy + d * 5, 25, 150);
        if (row == 9) { S.capture_bars = (uint8_t)CLAMP((S.capture_bars ? S.capture_bars : 2) + d, 1, 4); settings_touch(); }
        perform_sync();
        cfg_save();
        break;
    case SG_THEME: row = CLAMP(row + d, 0, nrows() - 1); CFG.theme = (uint8_t)row; theme_apply(row); cfg_save(); break;
    default: break;
    }
    ui_mark_dirty();
}
static void project(int save)                            /* anything that would lose work asks for a second press */
{
    int has = shell_project_exists(row), sure = ask == 1 + save && r36_ms() - ask_ms < 4000u;
    if (!save && !has) save = 1;                         /* A on an empty slot saves into it */
    if (has && !sure) {
        ask = 1 + save;
        ask_ms = r36_ms();
        toast(save ? "SAVE OVER THIS SLOT?" : "LOAD? WHAT PLAYS NOW IS REPLACED", PAD.ptr ? "press it again" : save ? "X again" : "A again");
        return;
    }
    ask = 0;
    if (save) { toast(shell_project_save(row) ? "PROJECT SAVED" : "CANNOT WRITE THE FILE", ""); return; }
    if (!shell_project_load(row)) { toast("THIS SLOT CANNOT BE READ", ""); return; }
    CFG.key = (uint8_t)H.key;
    CFG.scale = (uint8_t)H.scale;
    cfg_save();
    toast("PROJECT LOADED", "");
}
static void ok(void)
{
    char l[48], v[80];
    int on;
    switch (cat) {
    case SG_TABS: tab_toggle(row); break;
    case SG_IN:
        if (row >= 3) { tabs_learn_into(row > 3 ? row - 4 : -1); midi_learn_start(); toast("LISTENING", "play a note or turn a knob"); break; }
        if (row == 1) change(CFG.midi_in_on ? -1 : 1);
        break;
    case SG_BUTTONS: if (row == 12) { cfg_reset_perf_map(); cfg_save(); toast("BUTTONS", "factory map"); } break;
    case SG_PARTS: S.part[row].mute ^= 1; if (S.part[row].mute) out_release_part(row); settings_touch(); break;
    case SG_PLAY: if (row == 10) { ui_do(ACT_PANIC); break; } /* fall through */
    case SG_OUT: if (row_get(row, l, v, &on) == K_SWITCH) change(on ? -1 : 1); break;
    case SG_PROJECTS: project(0); break;
    case SG_THEME: change(0); break;
    case SG_ABOUT: if (row == 6) ui_quit_request(); break;
    default: break;
    }
}
void settings_enter(void) { ask = 0; }
/* what the mouse and a finger can press in a row: what A does, and what X does */
static void row_does(int i, const char *do_[2])
{
    do_[0] = do_[1] = 0;
    if (cat == SG_PROJECTS) { if (shell_project_exists(i)) do_[0] = "LOAD"; do_[1] = "SAVE"; }
    if (cat == SG_THEME && CFG.theme != i) do_[0] = "USE";
    if (cat == SG_BUTTONS && i == 12) do_[0] = "RESET";
    if (cat == SG_PLAY && i == 10) do_[0] = "DO IT";
    if (cat == SG_ABOUT && i == 6) do_[0] = "QUIT";
    if (cat == SG_IN && i == 3) do_[0] = midi_learn_armed() ? "STOP" : "LEARN";
    if (cat == SG_IN && i > 3) { do_[0] = "LEARN"; do_[1] = "REMOVE"; }
}
void settings_projects(void) { go(SG_PROJECTS, 0); }
void settings_midi(void) { go(SG_OUT, 0); }
void settings_scroll(int n) { top += n; free_ = 1; ui_mark_dirty(); }       /* dragged: it does not follow the chosen row */
void settings_action(int a)
{
    if (tabs_current() != TAB_SETTINGS) return;
    free_ = 0;
    switch (a) {
    case ACT_UP: row = CLAMP(row - 1, 0, nrows() - 1); ask = 0; break;
    case ACT_DOWN: row = CLAMP(row + 1, 0, nrows() - 1); ask = 0; break;
    case ACT_LEFT: change(-1); break;
    case ACT_RIGHT: change(1); break;
    case ACT_MINUS: go(cat - 1, 0); break;
    case ACT_PLUS: go(cat + 1, 0); break;
    case ACT_OK: ok(); break;
    case ACT_BACK: if (midi_learn_armed()) midi_learn_stop(); else tabs_enter(from); break;
    case ACT_ALT:
        if (cat == SG_PROJECTS) project(1);
        if (cat == SG_IN && row >= 4) {
            memmove(&CFG.midi[row - 4], &CFG.midi[row - 3], (size_t)(CFG.n_midi - row + 3) * sizeof CFG.midi[0]);
            CFG.n_midi--;
            row = CLAMP(row, 0, nrows() - 1);
            cfg_save();
        }
        break;
    default: break;
    }
    ui_mark_dirty();
}
void settings_from(int t) { from = t; }
void settings_frame(uint32_t dt, const float ax[4])
{
    static int acc[2];
    for (int i = 0; i < 2 && ui_layer() == LY_PLAIN; i++) {
        acc[i] += axis_turn(i, ax[i], dt);
        if (acc[i] / 2) { int d = acc[i] > 0 ? 1 : -1; acc[i] = 0; settings_action(i ? (d > 0 ? ACT_UP : ACT_DOWN) : d > 0 ? ACT_RIGHT : ACT_LEFT); }
    }
}
void settings_hot(int code, int a, int b)
{
    if (code == HOT_SETTAB) go(a, 0);
    if (code == HOT_SETTAB) { ui_mark_dirty(); return; }
    if (a < 0 || a >= nrows()) return;                   /* a row that was removed in the meantime */
    if (row != a) ask = 0;
    row = a;
    if (code == HOT_SETROW && cat == SG_THEME) change(0);
    if (code == HOT_SETSW) ok();
    if (code == HOT_SETVAL) change(b);
    if (code == HOT_SETDO) {
        if (cat == SG_IN && row == 3 && midi_learn_armed()) midi_learn_stop();
        else if (b) settings_action(ACT_ALT);
        else ok();
    }
    ui_mark_dirty();
}
void settings_wheel(int d) { settings_action(d > 0 ? ACT_UP : ACT_DOWN); }
#include "settings_draw.inc"
