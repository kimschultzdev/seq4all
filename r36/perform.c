/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * perform: the PERFORM tab is an instrument. Eight pads play the scale; held modifiers make them chords or bass notes.
 * Only here do the plain buttons play instead of navigating (SETTINGS > BUTTONS maps them); the held layers still work. */
#include "kit.h"
#include "engine_view.h"

typedef struct { int n; uint8_t part[8], note[8]; } Held;
static struct {
    int octave, colour, vel, latch, chord, bass;
    Held h[8];
    uint8_t latched[8], cc_last[4];
    uint32_t flash[8];
    int cc_ok;
} PF;
static int prev_notes[8], prev_n;

static void release(int i)
{
    if (i < 0 || i > 7) return;
    for (int k = 0; k < PF.h[i].n; k++) out_live_off(PF.h[i].part[k], PF.h[i].note[k]);
    PF.h[i].n = 0;
    PF.latched[i] = 0;
}
static void release_all(void) { for (int i = 0; i < 8; i++) release(i); }
static void add(int i, int part, int note, int vel)
{
    Held *h = &PF.h[i];
    if (h->n >= 8) return;
    h->part[h->n] = (uint8_t)part;
    h->note[h->n++] = (uint8_t)note;
    out_live_on(part, note, vel);
}
static int pad_root(int i) { return scale_degree_note(H.key, H.scale, i, PF.octave + 1); }
static int pad_quality(int i) { return quality_color(diatonic_quality(H.key, H.scale, i % 7, PF.colour), PF.colour, 0); }
static void start(int i, int vel)
{
    if (!tab_on(TAB_PERFORM) || i < 0 || i > 7) return;
    if (PF.latch && PF.latched[i]) { release(i); return; }
    release(i);
    out_set_oct(CFG.tab_oct[TAB_PERFORM] * 12);
    if (PF.chord) {
        int notes[8], n = voice_chord(pad_root(i) % 12, pad_quality(i), -1, VOICE_CLOSE, 60, prev_notes, prev_n, notes);
        for (int k = 0; k < n; k++) { add(i, PART_CHORDS, notes[k], vel); prev_notes[k] = notes[k]; }
        prev_n = n;
    } else if (PF.bass) add(i, PART_BASS, scale_degree_note(H.key, H.scale, i, PF.octave > 0 ? PF.octave : 1), vel);
    else add(i, S.keys_part, pad_root(i), vel);
    out_set_oct(0);
    PF.latched[i] = (uint8_t)PF.latch;
    PF.flash[i] = r36_ms();
}
void perform_pad(int i, int down) { if (down) start(i, PF.vel); else if (!PF.latch) release(i); ui_mark_dirty(); }
void perform_latch(void)
{
    PF.latch ^= 1;
    if (!PF.latch) release_all();
    CFG.latch = (uint8_t)PF.latch;
    cfg_save();
    toast(PF.latch ? "LATCH ON" : "LATCH OFF", PF.latch ? "a pad sounds until it is pressed again" : "");
    ui_mark_dirty();
}
void perform_release_all(void) { release_all(); PF.chord = PF.bass = 0; }
void perform_sync(void)                                 /* SETTINGS changed CFG */
{
    PF.octave = CLAMP((int)CFG.octave, 1, 7);
    PF.colour = CFG.colour & 3;
    PF.vel = CLAMP((int)CFG.velocity, 1, 127);
    PF.latch = CFG.latch != 0;
    if (!PF.latch) release_all();
    ui_mark_dirty();
}
int perform_live(void) { for (int i = 0; i < 8; i++) if (PF.h[i].n) return 1; return 0; }

static void action(int a, int on, int vel)
{
    if (a >= PA_PAD1 && a <= PA_PAD8) { if (on) start(a - PA_PAD1, vel); else if (!PF.latch) release(a - PA_PAD1); }
    else if (a == PA_CHORD) PF.chord = on;
    else if (a == PA_BASS) PF.bass = on;
    else if (!on) return;
    else if (a == PA_LATCH) perform_latch();
    else if (a == PA_PANIC) ui_do(ACT_PANIC);
    else if (a == PA_PLAY) ui_do(ACT_PLAY);
    else if (a == PA_OCTDN) perform_knob(1, -1);
    else if (a == PA_OCTUP) perform_knob(1, 1);
    else if (a == PA_TABNEXT) tabs_tab(1);
    else if (a == PA_TABPREV) tabs_tab(-1);
    ui_mark_dirty();
}
/* CHORD and BASS on the screen: a tap keeps them, held longer they end with the finger. LATCH is a switch anyway */
void perform_mod(int a, int down, int held)
{
    if (!tab_on(TAB_PERFORM)) return;
    if (a == PA_LATCH) { if (down) perform_latch(); return; }
    int *m = a == PA_CHORD ? &PF.chord : &PF.bass, *other = a == PA_CHORD ? &PF.bass : &PF.chord;
    if (down) { *m = !*m; if (*m) *other = 0; }
    else if (held) *m = 0;
    ui_mark_dirty();
}
int perform_button(int p, int down)                     /* 1 = the button is part of the instrument */
{
    int a = cfg_action(p);
    if (a == PA_NONE || p == PB_L1 || p == PB_R1) return 0;
    action(a, down, PF.vel);
    return 1;
}
void perform_midi(int a, int on, int val) { action(a, on, val ? val : PF.vel); }

void perform_knob(int k, int d)
{
    if (!tab_on(TAB_PERFORM)) return;
    if (k == 0) { H.key = wrapi_pub(H.key + d, 12); CFG.key = (uint8_t)H.key; }
    if (k == 1) { PF.octave = CLAMP(PF.octave + d, 1, 7); CFG.octave = (uint8_t)PF.octave; }
    if (k == 2) { PF.colour = CLAMP(PF.colour + d, 0, 3); CFG.colour = (uint8_t)PF.colour; }
    if (k == 3) { PF.vel = CLAMP(PF.vel + d * 3, 1, 127); CFG.velocity = (uint8_t)PF.vel; }
    cfg_save();
    ui_mark_dirty();
}
void perform_frame(uint32_t dt, const float ax[4])
{
    if (!tab_on(TAB_PERFORM) || ui_layer() != LY_PLAIN) return;
    if (!PF.chord && !PF.bass) {
        for (int i = 0; i < 4; i++) { int d = axis_turn(i, ax[i], dt); if (d) perform_knob(i, d); }
        return;
    }
    for (int i = 0; i < 4; i++) {                        /* with CHORD or BASS held, the sticks send their CC */
        int x = CLAMP((int)((ax[i] + 1.0f) * 63.5f), 0, 127);
        if (!CFG.cc_stick[i] || (PF.cc_ok && x == PF.cc_last[i])) continue;
        pf_midi(PORT_USB, (uint8_t)(0xB0 | (S.part[PART_CHORDS].ch & 15)), CFG.cc_stick[i], (uint8_t)x);
        PF.cc_last[i] = (uint8_t)x;
    }
    PF.cc_ok = 1;
}

/* ---------------------------------------------------------------------------------------------------- draw --- */
static const char *button_of(int action_)                /* the button that is mapped to it now, not the factory one */
{
    for (int p = 0; p < NPB; p++) if (p != PB_START && p != PB_SELECT && p != PB_L1 && p != PB_R1 && cfg_action(p) == action_) return ui_button_name(p);
    return "";
}
static const char *note_text(int note)
{
    static char b[16];
    note_name(note, H.key, b, 1);
    engine_plain(b);
    return b;
}
static void modifier(Rect r, const char *name, int act, int on)
{
    int u = g_lay.u;
    const char *b = button_of(act);
    rbox(r.x, r.y, r.w, r.h, 5, on ? ACCENT : PANEL);
    text(F_BOLD, S_MD, r.x + u / 2, vcen(S_MD, r.y, r.h), on ? BG : TEXT, name);
    if (!ui_touch()) text_r(F_BOLD, S_SM, r.x + r.w - u / 2, vcen(S_SM, r.y, r.h), on ? BG : DIM, b[0] ? b : "--");
    ui_hot(r, HOT_MOD, act, 0);
}
void perform_draw(Rect b)
{
    static const char *const EXT[4] = {"TRIADS", "7THS", "9THS", "11/13"};
    static const char *const ROM[8] = {"I", "II", "III", "IV", "V", "VI", "VII", "VIII"};
    int u = g_lay.u, p = g_lay.pad, x0 = p, w = g_lay.W - 2 * p, cw = u * 6, on = tab_on(TAB_PERFORM), y, h, kh;
    Col c = tab_accent(TAB_PERFORM);
    char s[96], v[24], sym[24] = "";
    snprintf(s, sizeof s, "CH %d   \xC2\xB7   %s %s   \xC2\xB7   OCT %+d", tab_channel(TAB_PERFORM), key_name_short(), scale_name_short(), tab_octave(TAB_PERFORM));
    y = page_head(TAB_PERFORM, b.y + p, 0, "PERFORM", s);
    h = b.y + b.h - p - y;
    kh = (h - 3 * p) / 4;
    const int pct[4] = {H.key * 100 / 11, (PF.octave - 1) * 100 / 6, PF.colour * 100 / 3, PF.vel * 100 / 127};
    static const char *const LAB[4] = {"KEY", "OCTAVE", "EXTENSIONS", "VELOCITY"};
    for (int k = 0; k < 4; k++) {
        Rect a = R(x0, y + k * (kh + p), cw, kh);
        if (k == 0) snprintf(v, sizeof v, "%s", key_name_short());
        else if (k == 2) snprintf(v, sizeof v, "%s", EXT[PF.colour]);
        else snprintf(v, sizeof v, "%d", k == 1 ? PF.octave : PF.vel);
        knob_card(a, k, LAB[k], v, "", pct[k], c, 0);
        ui_hot(a, HOT_KNOB, k, 0);
    }
    /* what sounds now, then the three modifiers */
    int x = x0 + cw + p, rw = w - cw - p, ch = u * 4, mh = u * 2, mw = (rw - 2 * p) / 3;
    rbox(x, y, rw, ch, 6, PANEL);
    if (H.has_chord) { chord_symbol(H.root, H.q, -1, H.key, sym); engine_plain(sym); }
    text(F_SEMI, S_SM, x + u / 2, y + u / 3, DIM, "HARMONY NOW");
    text(F_BOLD, S_XL, x + u / 2, y + ch - text_h(S_XL) - u / 2, H.has_chord ? TEXT : FAINT, H.has_chord ? sym : "--");
    int sticks = ui_pointing() && on && (PF.chord || PF.bass), sw = rw * 3 / 10;       /* then the sticks send controllers */
    for (int k = 0; k < 2 && sticks; k++) {
        snprintf(v, sizeof v, "CC %d / %d", CFG.cc_stick[k * 2], CFG.cc_stick[k * 2 + 1]);
        draw_stick(R(x + rw - (2 - k) * (sw + p), y + p, sw, ch - 2 * p), k, 1, v);
    }
    if (H.has_chord) text_r(F_BOLD, S_MD, x + rw - u / 2 - (sticks ? 2 * (sw + p) : 0), y + ch - text_h(S_MD) - u * 0.6f, c, FN_NERD[H.fn % NFN]);
    modifier(R(x, y + ch + p, mw, mh), "CHORD", PA_CHORD, PF.chord);
    modifier(R(x + mw + p, y + ch + p, mw, mh), "BASS", PA_BASS, PF.bass);
    modifier(R(x + 2 * (mw + p), y + ch + p, rw - 2 * (mw + p), mh), "LATCH", PA_LATCH, PF.latch);
    int gy = y + ch + mh + 2 * p, gh = y + h - gy, pw = (rw - 3 * p) / 4, ph = (gh - p) / 2;
    for (int i = 0; i < 8; i++) {
        Rect r = R(x + i % 4 * (pw + p), gy + i / 4 * (ph + p), pw, ph);
        int lit = PF.h[i].n > 0, root = pad_root(i);
        const char *btn = button_of(PA_PAD1 + i);
        rbox(r.x, r.y, r.w, r.h, 6, lit ? c : PANEL);
        if (r36_ms() - PF.flash[i] < 140u) frame(r.x, r.y, r.w, r.h, 2, TEXT);
        else if (PF.latched[i]) frame(r.x, r.y, r.w, r.h, 2, ACCENT);
        if (!ui_touch()) text(F_BOLD, S_MD, r.x + u / 2, r.y + u / 2, lit ? BG : c, btn[0] ? btn : "--");
        text_r(F_SEMI, S_SM, r.x + r.w - u / 2, r.y + u / 2, lit ? BG : DIM, ROM[i]);
        if (PF.chord) { chord_symbol(root % 12, pad_quality(i), -1, H.key, v); engine_plain(v); }
        else snprintf(v, sizeof v, "%s", note_text(PF.bass ? scale_degree_note(H.key, H.scale, i, PF.octave) : root));
        int size = text_w(F_BOLD, S_XL, v) <= r.w - u / 2 ? S_XL : S_MD;
        text_c(F_BOLD, size, r.x + r.w / 2.f, r.y + r.h - text_h(size) - u * 0.7f, lit ? BG : TEXT, v);
        ui_hot(r, HOT_PERF, i, 0);
    }
    if (!on) page_off(TAB_PERFORM, y, h);
}
void perform_hints(void)
{
    ui_hint("STICKS", PF.chord || PF.bass ? "send CC" : "turn the dials");
    ui_hint("L1 R1", "tabs");
}
void perform_state(void)
{
    printf("|fn=%s", H.has_chord ? H.fn < NFN ? FN_NERD[H.fn] : "NONSENSE" : "-");
    printf("|key=%d|octave=%d|ext=%d|vel=%d|latch=%d|chord=%d|bass=%d|held=", H.key, PF.octave, PF.colour, PF.vel, PF.latch, PF.chord, PF.bass);
    for (int i = 0; i < 8; i++) printf("%d", PF.h[i].n);
}
