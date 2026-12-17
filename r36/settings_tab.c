/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * settings_tab.c: the last tab. MIDI out and in (the USB raw MIDI device, clock, transport, per-part channels),
 * the button map for PERFORM, the performance's own knobs, projects and about. A plain game menu: D-pad moves,
 * left/right changes a value, A does the action, B goes back. */
#include "r36.h"

enum { PG_ROOT, PG_OUT, PG_IN, PG_BUTTONS, PG_TABS, PG_THEME, PG_PERF, PG_PARTS, PG_PROJECTS, PG_ABOUT, NPG };
static int page, row;
static char title_buf[40], sub_buf[128];

static const char *const PG_NAME[NPG] = {"SETTINGS", "MIDI OUT", "MIDI IN", "BUTTONS", "TABS", "THEME", "PERFORMANCE",
                                         "PARTS", "PROJECTS", "ABOUT"};
const char *settings_tab_title(void) { return title_buf; }
const char *settings_tab_subtitle(void) { return sub_buf; }

static const char *const ROOT_ITEMS[] = {"MIDI OUT", "MIDI IN & LEARN", "BUTTONS", "TABS: ON/OFF & CH", "THEME", "PERFORMANCE",
                                         "PARTS & CHANNELS", "PROJECTS", "ABOUT", "QUIT"};
#define NROOT 10
static const int ROOT_PAGE[NROOT] = {PG_OUT, PG_IN, PG_BUTTONS, PG_TABS, PG_THEME, PG_PERF, PG_PARTS, PG_PROJECTS, PG_ABOUT, -1};

static const char *const CLKO[] = {"OFF", "WHILE PLAYING", "ALWAYS"};
static const char *const CLKI[] = {"INTERNAL", "AUTO", "USB", "BLUETOOTH", "TRS"};
static const char *const LAUNCH[] = {"NOW", "BEAT", "BAR", "2 BARS", "4 BARS"};
static const char *const REMAP[12] = {"A", "B", "X", "Y", "UP", "DOWN", "LEFT", "RIGHT", "L2", "R2", "L3", "R3"};
static const int REMAP_PB[12] = {PB_A, PB_B, PB_X, PB_Y, PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT, PB_L2, PB_R2, PB_L3, PB_R3};

static char *dev_label(int sel, int out)
{
    static char b[64];
    if (sel == 255) snprintf(b, sizeof b, "AUTO (%s)", out ? (midi_out_current() >= 0 ? midi_out_name(midi_out_current()) : "NONE")
                                                        : (midi_in_current() >= 0 ? midi_in_name(midi_in_current()) : "NONE"));
    else if (sel == 254) snprintf(b, sizeof b, "NONE");
    else if (sel < (out ? midi_out_count() : midi_in_count())) snprintf(b, sizeof b, "%s", out ? midi_out_name(sel) : midi_in_name(sel));
    else snprintf(b, sizeof b, "AUTO");
    return b;
}
static int out_dev_apply(int sel)
{
    CFG.midi_out_sel = (uint8_t)sel;
    midi_out_open(sel == 255 ? -1 : sel == 254 ? -2 : sel);
    cfg_save();
    return sel;
}
static int in_dev_apply(int sel)
{
    CFG.midi_in_sel = (uint8_t)sel;
    midi_in_open(sel == 255 ? -1 : sel == 254 ? -2 : sel);
    cfg_save();
    return sel;
}
static void dev_cycle(int dir, int out)
{
    int n = out ? midi_out_count() : midi_in_count();
    int sel = out ? CFG.midi_out_sel : CFG.midi_in_sel;
    if (sel == 255) sel = dir > 0 ? 0 : 254;
    else if (sel == 254) sel = dir > 0 ? 255 : (n ? n - 1 : 255);
    else {
        sel += dir;
        if (sel >= n) sel = 254;
        if (sel < 0) sel = 255;
    }
    if (out) out_dev_apply(sel);
    else in_dev_apply(sel);
}

static int nrows(void)
{
    switch (page) {
    case PG_ROOT: return NROOT;
    case PG_OUT: return 10;
    case PG_IN: return 4 + CFG.n_midi + 1;
    case PG_BUTTONS: return 13;
    case PG_TABS: return NTABS;
    case PG_THEME: return theme_count();
    case PG_PERF: return 12;
    case PG_PARTS: return NPARTS;
    case PG_PROJECTS: return NPROJ;
    case PG_ABOUT: return 10;
    default: return 0;
    }
}
static int row_fill(int i, char *label, char *val, int *kind, Col *col)
{
    label[0] = val[0] = 0;
    *kind = 0;
    *col = C_TEXT;
    switch (page) {
    case PG_ROOT:
        snprintf(label, 40, "%s", ROOT_ITEMS[i]);
        if (i == 0) snprintf(val, 40, "%s", midi_out_current() >= 0 ? midi_out_name(midi_out_current()) : "NO DEVICE");
        if (i == 1) snprintf(val, 40, "%s", CFG.midi_in_on ? (midi_in_current() >= 0 ? midi_in_name(midi_in_current()) : "ON") : "OFF");
        if (i == 2) snprintf(val, 40, "%s", "PERFORM MAP");
        if (i == 3) snprintf(val, 40, "%s", "ON/OFF & CHANNELS");
        if (i == 4) snprintf(val, 40, "%s", theme_name(CFG.theme));
        if (i == 5) snprintf(val, 40, "%s", scale_name_short());
        if (i == 6) snprintf(val, 40, "%s", "8 PARTS");
        if (i == 7) snprintf(val, 40, "%s", "SAVE / LOAD");
        if (i == 8) snprintf(val, 40, "%s", R36_VERSION);
        if (i == 9) { snprintf(val, 40, "%s", "A QUITS"); *kind = 1; }
        *kind |= 2;
        return 1;
    case PG_OUT:
        switch (i) {
        case 0: snprintf(label, 40, "DEVICE"); snprintf(val, 40, "%s", dev_label(CFG.midi_out_sel, 1)); break;
        case 1: snprintf(label, 40, "CLOCK OUT"); snprintf(val, 40, "%s", CLKO[S.clock_out % 3]); break;
        case 2: snprintf(label, 40, "TRANSPORT OUT"); snprintf(val, 40, "%s", S.transport_out ? "ON" : "OFF"); break;
        case 3: snprintf(label, 40, "MIDI THRU"); snprintf(val, 40, "%s", S.thru ? "ON" : "OFF"); break;
        case 4: snprintf(label, 40, "CLOCK IN"); snprintf(val, 40, "%s", CLKI[S.clock_src % NCLKSRC]); break;
        case 5: snprintf(label, 40, "LAUNCH QUANTISE"); snprintf(val, 40, "%s", LAUNCH[S.launch_q % 5]); break;
        case 6: snprintf(label, 40, "LEFT STICK X CC"); snprintf(val, 40, "%s", CFG.cc_stick[0] ? "" : "OFF"); if (CFG.cc_stick[0]) snprintf(val, 40, "CC %d", CFG.cc_stick[0]); break;
        case 7: snprintf(label, 40, "LEFT STICK Y CC"); snprintf(val, 40, "%s", CFG.cc_stick[1] ? "" : "OFF"); if (CFG.cc_stick[1]) snprintf(val, 40, "CC %d", CFG.cc_stick[1]); break;
        case 8: snprintf(label, 40, "RIGHT STICK X CC"); snprintf(val, 40, "%s", CFG.cc_stick[2] ? "" : "OFF"); if (CFG.cc_stick[2]) snprintf(val, 40, "CC %d", CFG.cc_stick[2]); break;
        case 9: snprintf(label, 40, "RIGHT STICK Y CC"); snprintf(val, 40, "%s", CFG.cc_stick[3] ? "" : "OFF"); if (CFG.cc_stick[3]) snprintf(val, 40, "CC %d", CFG.cc_stick[3]); break;
        }
        return 1;
    case PG_IN:
        if (i == 0) { snprintf(label, 40, "DEVICE"); snprintf(val, 40, "%s", dev_label(CFG.midi_in_sel, 0)); *kind = 2; return 1; }
        if (i == 1) { snprintf(label, 40, "MIDI IN"); snprintf(val, 40, "%s", CFG.midi_in_on ? "ON" : "OFF"); *kind = 2; return 1; }
        if (i == 2) { snprintf(label, 40, "CHANNEL"); snprintf(val, 40, "%s", CFG.midi_in_ch == 255 ? "ALL" : "");
                      if (CFG.midi_in_ch != 255) snprintf(val, 40, "%d", CFG.midi_in_ch + 1); *kind = 2; return 1; }
        if (i == 3) { snprintf(label, 40, "LEARN A NEW ONE"); snprintf(val, 40, "%s", midi_learn_armed() ? "LISTENING" : "A TO ARM");
                      *kind = 3; *col = midi_learn_armed() ? C_WARN : C_TEXT; return 1; }
        if (i == 4 + CFG.n_midi) {
            snprintf(label, 40, "+ ADD (LEARN)"); snprintf(val, 40, "%s", midi_last_text()); *kind = 3; return 1;
        }
        if (i >= 4 && i < 4 + CFG.n_midi) {
            MMap *m = &CFG.midi[i - 4];
            snprintf(label, 40, "%s %d  CH %s", m->type ? "CC" : "NOTE", m->num, m->ch == 255 ? "ALL" : "");
            if (m->ch != 255) snprintf(label, sizeof(char) * 40, "%s %d  CH %d", m->type ? "CC" : "NOTE", m->num, m->ch + 1);
            snprintf(val, 40, "%s", pa_name(m->act));
            *kind = 2;
            return 1;
        }
        return 0;
    case PG_TABS:
        snprintf(label, 40, "%s", tab_name(i));
        if (i == TAB_SETTINGS) snprintf(val, 40, "%s", "ALWAYS");
        else if (i == TAB_SONG) snprintf(val, 40, "%s · MASTER", CFG.tab_on[i] ? "ON" : "OFF");
        else if (tab_part(i) < 0) snprintf(val, 40, "%s · MULTI", CFG.tab_on[i] ? "ON" : "OFF");
        else snprintf(val, 40, "%s · CH %d", CFG.tab_on[i] ? "ON" : "OFF", tab_channel(i));
        *col = (CFG.tab_on[i] || i == TAB_SETTINGS) ? C_TEXT : C_FAINT;
        *kind = 2;
        return 1;
    case PG_THEME:
        snprintf(label, 40, "%s", theme_name(i));
        snprintf(val, 40, "%s", CFG.theme == i ? "CURRENT" : "A APPLY");
        *col = theme_accent(i, TAB_PERFORM);
        *kind = 2;
        return 1;
    case PG_BUTTONS:
        if (i < 12) {
            snprintf(label, 40, "%s", REMAP[i]);
            snprintf(val, 40, "%s", pa_name(cfg_action(REMAP_PB[i])));
            *kind = 2;
        } else {
            snprintf(label, 40, "RESET THE MAP"); snprintf(val, 40, "A NOW"); *kind = 3;
        }
        return 1;
    case PG_PERF:
        switch (i) {
        case 0: snprintf(label, 40, "KEY"); snprintf(val, 40, "%s", key_name_short()); break;
        case 1: snprintf(label, 40, "SCALE"); snprintf(val, 40, "%s", scale_name_short()); break;
        case 2: snprintf(label, 40, "OCTAVE"); snprintf(val, 40, "%d", CFG.octave); break;
        case 3: snprintf(label, 40, "CHORD COLOUR"); snprintf(val, 40, "%s", CFG.colour == 0 ? "TRIAD" : CFG.colour == 1 ? "7TH" : CFG.colour == 2 ? "9TH" : "LUSH"); break;
        case 4: snprintf(label, 40, "VELOCITY"); snprintf(val, 40, "%d", CFG.velocity); break;
        case 5: snprintf(label, 40, "LATCH"); snprintf(val, 40, "%s", CFG.latch ? "ON" : "OFF"); break;
        case 6: snprintf(label, 40, "TEMPO"); snprintf(val, 40, "%d.%d", T.bpm10 / 10, T.bpm10 % 10); break;
        case 7: snprintf(label, 40, "SWING"); snprintf(val, 40, "%d%%", T.swing); break;
        case 8: snprintf(label, 40, "ENERGY"); snprintf(val, 40, "%d%%", T.energy); break;
        case 9: snprintf(label, 40, "LAUNCH QUANTISE"); snprintf(val, 40, "%s", LAUNCH[S.launch_q % 5]); break;
        case 10: snprintf(label, 40, "WORDS"); snprintf(val, 40, "%s", S.nerd ? "MUSIC NERD" : "NORMAL"); break;
        case 11: snprintf(label, 40, "PANIC"); snprintf(val, 40, "A NOW"); break;
        }
        *kind = 2;
        return 1;
    case PG_PARTS: {
        PartCfg *pc = &S.part[i];
        snprintf(label, 40, "%s", PART_NAME[i]);
        snprintf(val, 40, "CH %d%s", pc->ch + 1, pc->mute ? "  MUTED" : "");
        *col = pc->mute ? C_FAINT : C_TEXT;
        *kind = 2;
        return 1;
    }
    case PG_PROJECTS:
        snprintf(label, 40, "SLOT %d", i + 1);
        snprintf(val, 40, "%s", shell_project_exists(i) ? "SAVED  (A SAVE / X LOAD)" : "EMPTY  (A SAVE)");
        *kind = 4;
        return 1;
    case PG_ABOUT: {
        static const char *const L[10] = {"SEQ4ALL " R36_VERSION " FOR THE R36 ULTRA",
                                          "the seq4all engine recompiled for Linux",
                                          "MIDI sequencer, harmony, melody, particles,",
                                          "aleatoric music and breakbeats.",
                                          "Kim Schultz · @kimschultz.jpg",
                                          "kimschultz.com.br",
                                          "GPL-3.0-or-later. Built on fm1-base",
                                          "(MPL-2.0) by Charles Vestal.",
                                          "PAD: %s",
                                          "MIDI OUT: %s"};
        if (i == 8) snprintf(label, 40, "%s", "PAD"); 
        else if (i == 9) snprintf(label, 40, "%s", "MIDI OUT");
        else snprintf(label, 40, "%s", L[i]);
        if (i == 8) snprintf(val, 40, "%s", pad_name());
        if (i == 9) snprintf(val, 40, "%s", midi_out_current() >= 0 ? midi_out_name(midi_out_current()) : "NONE");
        *kind = 0;
        return 1;
    }
    default: return 0;
    }
}
static int rn;
static void set_row(int r)
{
    rn = nrows();
    if (r < 0) r = 0;
    if (r >= rn) r = rn - 1;
    row = r;
}
static void change(int dir)
{
    int kind = 0;
    Col c = C_TEXT;
    char a[40], b[40];
    if (!row_fill(row, a, b, &kind, &c)) return;
    switch (page) {
    case PG_ROOT:
        if (row == 2) { /* buttons */ }
        return;
    case PG_OUT:
        if (row == 0) dev_cycle(dir, 1);
        else if (row == 1) { S.clock_out = (uint8_t)CLAMP(S.clock_out + dir, 0, 2); settings_touch(); }
        else if (row == 2) { S.transport_out = (uint8_t)!S.transport_out; settings_touch(); }
        else if (row == 3) { S.thru = (uint8_t)!S.thru; settings_touch(); }
        else if (row == 4) { S.clock_src = (uint8_t)CLAMP(S.clock_src + dir, 0, NCLKSRC - 1); settings_touch(); }
        else if (row == 5) { S.launch_q = (uint8_t)CLAMP(S.launch_q + dir, 0, 4); settings_touch(); }
        else if (row >= 6 && row <= 9) {
            int i = row - 6, v = CFG.cc_stick[i] + dir;
            CFG.cc_stick[i] = (uint8_t)(v < 0 ? 127 : v > 127 ? 0 : v);
            cfg_save();
        }
        break;
    case PG_IN:
        if (row == 0) dev_cycle(dir, 0);
        else if (row == 1) { CFG.midi_in_on = (uint8_t)!CFG.midi_in_on; cfg_save(); }
        else if (row == 2) {
            if (CFG.midi_in_ch == 255) CFG.midi_in_ch = dir > 0 ? 0 : 15;
            else { int v = (int)CFG.midi_in_ch + dir; CFG.midi_in_ch = (uint8_t)(v < 0 ? 255 : v > 15 ? 255 : v); }
            cfg_save();
        } else if (row >= 4 && row < 4 + CFG.n_midi) {
            int i = row - 4;
            CFG.midi[i].act = (uint8_t)wrapi_pub(CFG.midi[i].act + dir, NPA);
            cfg_save();
        }
        break;
    case PG_BUTTONS:
        if (row < 12) {
            cfg_set_action(REMAP_PB[row], wrapi_pub(cfg_action(REMAP_PB[row]) + dir, NPA));
        }
        break;
    case PG_TABS:
        if (dir && row != TAB_SETTINGS) {
            if (row == TAB_SONG) toast(tab_name(row), "MASTER · no MIDI channel");
            else if (tab_part(row) < 0) toast(tab_name(row), "MULTI · see PARTS & CHANNELS");
            else tab_set_channel(row, S.part[tab_part(row)].ch + dir);
        }
        break;
    case PG_THEME:
        if (dir) {
            CFG.theme = (uint8_t)row;
            theme_apply(CFG.theme);
            cfg_save();
            toast("THEME", theme_name(CFG.theme));
        }
        break;
    case PG_PERF:
        if (row == 11) { if (dir || 1) { tabs_panic(); shell_panic_all(); } break; }
        if (row == 0) { CFG.key = (uint8_t)wrapi_pub(CFG.key + dir, 12); H.key = CFG.key; cfg_save(); }
        else if (row == 1) { CFG.scale = (uint8_t)wrapi_pub(CFG.scale + dir, NSCALES); H.scale = CFG.scale; cfg_save(); }
        else if (row == 2) { CFG.octave = (uint8_t)CLAMP(CFG.octave + dir, 2, 6); cfg_save(); }
        else if (row == 3) { CFG.colour = (uint8_t)wrapi_pub(CFG.colour + dir, 4); cfg_save(); }
        else if (row == 4) { CFG.velocity = (uint8_t)CLAMP(CFG.velocity + dir * 4, 1, 127); cfg_save(); }
        else if (row == 5) { CFG.latch = (uint8_t)!CFG.latch; cfg_save(); }
        else if (row == 6) { clock_set_bpm10(T.bpm10 + dir * 10); }
        else if (row == 7) { T.swing = (uint8_t)CLAMP(T.swing + dir, 50, 75); }
        else if (row == 8) { T.energy = (uint8_t)CLAMP(T.energy + dir * 5, 25, 150); }
        else if (row == 9) { S.launch_q = (uint8_t)CLAMP(S.launch_q + dir, 0, 4); settings_touch(); }
        else if (row == 10) { S.nerd = (uint8_t)!S.nerd; settings_touch(); }
        tabs_perf_sync();
        break;
    case PG_PARTS:
        if (dir) { S.part[row].ch = (uint8_t)wrapi_pub(S.part[row].ch + dir, 16); settings_touch(); }
        break;
    default: break;
    }
    ui_mark_dirty();
}
static void action(void)
{
    int kind = 0;
    Col c = C_TEXT;
    char a[40], b[40];
    if (!row_fill(row, a, b, &kind, &c)) return;
    switch (page) {
    case PG_ROOT:
        if (ROOT_PAGE[row] >= 0) { page = ROOT_PAGE[row]; row = 0; }
        else ui_quit_request();
        break;
    case PG_IN:
        if (row == 3 || row == 4 + CFG.n_midi) {
            tabs_learn_into(-1);
            midi_learn_start();
            toast("MIDI LEARN", "play a note or turn a knob");
        } else if (row >= 4 && row < 4 + CFG.n_midi) {
            tabs_learn_into(row - 4);
            midi_learn_start();
            toast("RELEARN", "play a note or turn a knob");
        }
        break;
    case PG_BUTTONS:
        if (row == 12) { cfg_reset_perf_map(); tabs_perf_sync(); toast("BUTTONS", "defaults back"); }
        break;
    case PG_TABS:
        tab_toggle(row);
        break;
    case PG_THEME:
        CFG.theme = (uint8_t)row;
        theme_apply(CFG.theme);
        cfg_save();
        toast("THEME", theme_name(CFG.theme));
        break;
    case PG_PARTS:
        S.part[row].mute ^= 1;
        settings_touch();
        break;
    case PG_PERF:
        if (row == 11) { tabs_panic(); shell_panic_all(); }
        break;
    case PG_PROJECTS:
        toast(shell_project_save(row) ? "PROJECT SAVED" : "SAVE FAILED", "");
        break;
    default: break;
    }
    ui_mark_dirty();
}
static void action_second(void)   /* X */
{
    if (page == PG_PROJECTS) {
        toast(shell_project_load(row) ? "PROJECT LOADED" : "SLOT IS EMPTY", "");
        ui_mark_dirty();
    } else if (page == PG_IN && row >= 4 && row < 4 + CFG.n_midi) {
        int i = row - 4;
        for (int k = i; k < CFG.n_midi - 1; k++) CFG.midi[k] = CFG.midi[k + 1];
        CFG.n_midi--;
        cfg_save();
        toast("MAPPING REMOVED", "");
        ui_mark_dirty();
    }
}

/* --------------------------------------------------------------------------------------------------- draw --- */
static void draw_row(Rect r, const char *label, const char *value, int sel, int kind, Col col, int fs)
{
    if (sel) {
        d_rrect(r, L.rad / 2 + 2, C_PANEL2, 255);
        d_rrect_line(r, L.rad / 2 + 2, tabs_accent(), 200);
    } else {
        d_rrect(r, L.rad / 2 + 2, C_PANEL, 255);
        d_rrect_line(r, L.rad / 2 + 2, C_LINE, 200);
    }
    int pad = L.panel_pad / 2 + 4;
    int lw = r.w * (kind ? 58 : 70) / 100;
    d_text_clip(r.x + pad, r.y + (r.h - fs) / 2 - 1, fs, label, lw, sel ? C_TEXT : col, 255, sel);
    if (value && value[0])
        d_text_clip(r.x + pad + lw + 4, r.y + (r.h - fs) / 2 - 1, fs, value, r.w - lw - 2 * pad - 4,
                    sel ? tabs_accent() : C_DIM, 255, 0);
    if (kind & 2 && sel) {   /* a chevron: left/right can change it */
        int x = r.x + r.w - pad, y = r.y + r.h / 2;
        d_tri(x - 8, y - 5, x - 8, y + 5, x - 1, y, tabs_accent(), 255);
    }
}
void settings_tab_hot(int pg, int r, int act)
{
    if (pg < 0 || pg >= NPG) return;
    page = pg;
    set_row(r);
    if (act) action();
    ui_mark_dirty();
}
void settings_tab_draw(Rect c)
{
    snprintf(title_buf, sizeof title_buf, "%s", PG_NAME[page]);
    if (page == PG_ROOT)
        snprintf(sub_buf, sizeof sub_buf, "midi, buttons, themes, performance · %s", S.nerd ? "music nerd" : "normal");
    else if (page == PG_IN)
        snprintf(sub_buf, sizeof sub_buf, "%s · last in: %s", CFG.midi_in_on ? "on" : "off", midi_last_text());
    else if (page == PG_TABS)
        snprintf(sub_buf, sizeof sub_buf, "A: tab on/off · left/right: its MIDI channel · SELECT+A on the tab");
    else if (page == PG_THEME)
        snprintf(sub_buf, sizeof sub_buf, "A: apply · up/down: listen to the palette · left/right also applies");
    else
        snprintf(sub_buf, sizeof sub_buf, "D-pad moves · left/right changes · A does it · B back");
    rn = nrows();
    if (row >= rn) row = rn ? rn - 1 : 0;
    int gap = L.gap / 2 + 2;
    int top = 0, bottom = c.h;
    int rh = (bottom - top - (rn - 1) * gap) / (rn ? rn : 1);
    int maxrh = CLAMP(L.s * 9 / 100, 24, 64);
    if (rh > maxrh) rh = maxrh;
    int total = rn * rh + (rn - 1) * gap;
    int scroll = row * (rh + gap) - (c.h * 60 / 100);
    if (total <= c.h) scroll = 0;
    if (scroll < 0) scroll = 0;
    if (total > c.h && scroll > total - c.h) scroll = total - c.h;
    for (int i = 0; i < rn; i++) {
        int y = c.y + i * (rh + gap) - scroll;
        if (y + rh < c.y - 2 || y > c.y + c.h) continue;
        char a[40], b[40];
        int kind = 0;
        Col col = C_TEXT;
        if (!row_fill(i, a, b, &kind, &col)) continue;
        if (page == PG_ABOUT) {
            if (i < 8) d_text(c.x + 4, y, L.fs_small, a, i == 0 ? C_TEXT : C_DIM, 255, i == 0);
            else d_text(c.x + 4, y, L.fs_small, a, C_DIM, 255, 0);
            if (i >= 8) d_text(c.x + c.w * 30 / 100, y, L.fs_small, b, C_TEXT, 255, 1);
            continue;
        }
        {
            Rect rr = R(c.x, y, c.w, rh);
            ui_hot(rr, HOT_SET, page, i);
            draw_row(rr, a, b, i == row, kind, col, L.fs_small);
        }
    }
    if (page == PG_IN && midi_learn_armed())
        d_text_r(c.x + c.w, c.y + c.h - L.fs_tiny, L.fs_tiny, "LISTENING…", C_WARN, 255, 0);
}
void settings_tab_knobs(KnobBar *kb)
{
    char b[16];
    snprintf(b, sizeof b, "%s", "A");
    note_name(H.key, H.key, b, 0);
    ui_knob_val(kb, 0, "KEY", b, H.key * 100 / 11);
    snprintf(b, sizeof b, "%s", S.nerd ? SCALES[H.scale].nerd : SCALES[H.scale].normal);
    ui_knob_val(kb, 1, "SCALE", b, H.scale * 100 / (NSCALES - 1));
    snprintf(b, sizeof b, "%d", T.bpm10 / 10);
    ui_knob_val(kb, 2, "TEMPO", b, (T.bpm10 - 400) / 26);
    snprintf(b, sizeof b, "%d%%", T.energy);
    ui_knob_val(kb, 3, "ENERGY", b, (T.energy - 25) * 100 / 125);
}

/* -------------------------------------------------------------------------------------------------- input --- */
void settings_tab_press(int p)
{
    switch (p) {
    case PB_UP: set_row(row - 1); break;
    case PB_DOWN: set_row(row + 1); break;
    case PB_LEFT: change(-1); break;
    case PB_RIGHT: change(1); break;
    case PB_A: action(); break;
    case PB_B:
        if (page != PG_ROOT) { page = PG_ROOT; row = 0; }
        else { tabs_tab(-1); }
        break;
    case PB_X: action_second(); break;
    default: break;
    }
    ui_mark_dirty();
}
void settings_tab_release(int p) { (void)p; }
void settings_tab_frame(uint32_t dt, float lx, float ly, float rx, float ry)
{
    (void)dt;
    int d;
    if ((d = turn_step4(0, lx))) change(d);
    if ((d = turn_step4(2, rx))) change(d);
    if ((d = turn_step4(1, ly))) set_row(row + (d > 0 ? -1 : 1));
    if ((d = turn_step4(3, ry))) set_row(row + (d > 0 ? -1 : 1));
}
static float s4_prev[4];
static uint32_t s4_t[4];
static int s4_arm[4] = {1, 1, 1, 1};
int turn_step4(int i, float v)
{
    float a = fabsf(v);
    if (a < 0.34f) { s4_arm[i] = 1; s4_prev[i] = 0; return 0; }
    if (v * s4_prev[i] < 0) s4_arm[i] = 1;
    s4_prev[i] = v;
    uint32_t gap = a > 0.85f ? 52 : a > 0.62f ? 82 : 120;
    if (s4_arm[i] || shell_now() - s4_t[i] >= gap) { s4_arm[i] = 0; s4_t[i] = shell_now(); return v > 0 ? 1 : -1; }
    return 0;
}
void settings_tab_init(void)
{
    page = PG_ROOT;
    row = 0;
    snprintf(title_buf, sizeof title_buf, "%s", PG_NAME[page]);
}
