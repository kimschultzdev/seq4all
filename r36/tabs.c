/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * tabs: the nine pages and how the gamepad plays them. PERFORM is the instrument (only there do the face buttons,
 * the D-pad and the stick presses play notes); every other tab is a video-game menu around the engine's own knobs,
 * with the sticks turning them. L1 / R1 change tab, START is the transport, SELECT is panic. */
#include "r36.h"

enum { TR_FX_ = 0, TR_SEL_ = 1, TR_ENV_ = 2, TR_LFO_ = 3, TR_EDIT_ = 4, TR_GLO_ = 5, TR_ARP_ = 6, TR_SEQ_ = 7 };

static const char *const TN_N[NTABS] = {"PERFORM", "SONG", "STEPS", "BUBBLES", "MOODS", "TUNES", "DICE", "SETTINGS"};
static const char *const TN_X[NTABS] = {"PERFORM", "SONG", "SEQUENCER", "PARTICLES", "HARMONY", "MELODY", "ALEATORIC", "SETTINGS"};
static const char *const TS[NTABS] = {"PERF", "SONG", "STEP", "PART", "HARM", "MEL", "DICE", "SET"};
static const int TM[NTABS] = {-1, -1, M_STEPS, M_BUBBLES, M_MOODS, M_TUNES, M_DICE, -1};

static int current = TAB_PERFORM;
static uint32_t now;
static char title_buf[48], sub_buf[128];
static int overlay, ov_sel, ov_param;
static int learn_into = -1;

const char *tab_name(int t) { return t >= 0 && t < NTABS ? (S.nerd ? TN_X[t] : TN_N[t]) : ""; }
const char *tab_short(int t) { return t >= 0 && t < NTABS ? TS[t] : ""; }
int tab_mode(int t) { return t >= 0 && t < NTABS ? TM[t] : -1; }
int tab_for_mode(int mode)
{
    switch (mode) {
    case M_STEPS: return TAB_STEPS;
    case M_BUBBLES: return TAB_BUBBLES;
    case M_MOODS: return TAB_MOODS;
    case M_TUNES: return TAB_TUNES;
    case M_DICE: return TAB_DICE;
    case M_SONG: return TAB_SONG;
    default: return -1;
    }
}
int tab_octave(int t) { return t >= 0 && t < NTABS ? CFG.tab_oct[t] : 0; }
void tab_octave_step(int dir)
{
    int t = current;
    if (t == TAB_SETTINGS) { toast("OCTAVE", "not on SETTINGS"); return; }
    CFG.tab_oct[t] = (int8_t)CLAMP((int)CFG.tab_oct[t] + dir, -3, 3);
    cfg_save();
    {
        char b[16];
        snprintf(b, sizeof b, "%+d", CFG.tab_oct[t]);
        toast("OCTAVE", b);
    }
    ui_mark_dirty();
}
int tab_part(int t)
{
    switch (t) {
    case TAB_PERFORM: return PART_LEAD;
    case TAB_BUBBLES: return PART_BUBBLES;
    case TAB_MOODS: return PART_CHORDS;
    case TAB_TUNES: return PART_LEAD;
    case TAB_DICE: return PART_DICE;
    default: return -1;                      /* SONG is the master; STEPS is multi-part; SETTINGS has no MIDI */
    }
}
int tab_on(int t) { return t >= 0 && t < NTABS ? CFG.tab_on[t] != 0 : 0; }
int tab_channel(int t)
{
    int p = tab_part(t);
    return p >= 0 ? S.part[p].ch + 1 : 0;
}
static void tab_channel_toast(int t)
{
    if (t == TAB_SONG) toast(tab_name(t), "MASTER · no MIDI channel");
    else if (t == TAB_SETTINGS) toast(tab_name(t), "no MIDI channel");
    else toast(tab_name(t), "MULTI · see PARTS & CHANNELS");
}
void tab_set_channel(int t, int ch)
{
    int p = tab_part(t);
    if (p < 0) { tab_channel_toast(t); return; }
    S.part[p].ch = (uint8_t)((ch % 16 + 16) % 16);
    settings_save();
    {
        char b[12];
        s4_fmt(b, sizeof b, "CH %d", S.part[p].ch + 1);
        toast(tab_name(t), b);
    }
    ui_mark_dirty();
}
void tab_channel_step(int dir)
{
    int t = current, p = tab_part(t);
    if (p < 0) { tab_channel_toast(t); return; }
    tab_set_channel(t, S.part[p].ch + dir);
}
void tab_toggle(int t)
{
    int on;
    if (t < 0 || t >= NTABS) return;
    if (t == TAB_SETTINGS) { toast("SETTINGS", "always on"); return; }
    on = !CFG.tab_on[t];
    CFG.tab_on[t] = (uint8_t)on;
    if (!on) {
        if (t == TAB_PERFORM) tabs_panic();
        if (t == TAB_SONG)
            for (int k = TAB_STEPS; k <= TAB_DICE; k++)
                if (TM[k] >= 0) shell_engine_force(TM[k], 0);
        if (TM[t] >= 0) engine_set_running(TM[t], 0);
        toast(tab_name(t), "OFF");
    } else {
        if (TM[t] >= 0 && t == current) shell_enter_mode(TM[t]);   /* a background tab starts when it is entered */
        else if (TM[t] >= 0 && t >= TAB_STEPS && t <= TAB_DICE && T.running) shell_engine_force(TM[t], 1);
        toast(tab_name(t), "ON");
    }
    cfg_save();
    ui_mark_dirty();
}
int tabs_current(void) { return current; }
const char *tabs_title(void) { return title_buf; }
const char *tabs_subtitle(void) { return sub_buf; }
Col tabs_accent(void) { return tab_accent(current); }
void tabs_learn_into(int idx) { learn_into = idx; }

/* ----------------------------------------------------------------------------------------------- helpers --- */
static int wrapi(int v, int n) { v %= n; return v < 0 ? v + n : v; }
int wrapi_pub(int v, int n) { return wrapi(v, n); }
static float st_prev[8];
static uint32_t st_t[8];
static int st_arm[8] = {1, 1, 1, 1, 1, 1, 1, 1};
static int turn_step(int i, float v)
{
    float a = fabsf(v);
    if (a < 0.34f) { st_arm[i] = 1; st_prev[i] = 0; return 0; }
    if (v * st_prev[i] < 0) st_arm[i] = 1;
    st_prev[i] = v;
    uint32_t gap = a > 0.85f ? 52 : a > 0.62f ? 82 : 120;
    if (st_arm[i] || now - st_t[i] >= gap) {
        st_arm[i] = 0;
        st_t[i] = now;
        return v > 0 ? 1 : -1;
    }
    return 0;
}
static Input mk_in(void)
{
    Input in;
    memset(&in, 0, sizeof in);
    in.master = 2048;
    for (int k = 0; k < NKEYS; k++) in.vel[k] = 100;
    return in;
}
static void engine_enc(int mode, int e, int d)
{
    Input in = mk_in();
    in.enc[e] = (int16_t)d;
    shell_feed(mode, &in, 0, 0, 0, 0);
}
static void engine_btn(int mode, int bit)
{
    Input in = mk_in();
    shell_feed(mode, &in, BIT(bit), 0, 0, 0);
}
static void engine_key(int mode, int k, int down)
{
    Input in = mk_in();
    uint32_t b = BIT(k);
    if (down) in.keys = b;
    shell_feed(mode, &in, 0, 0, down ? b : 0, down ? 0 : b);
}
static void engine_tap_key(int mode, int k)
{
    engine_key(mode, k, 1);
    engine_key(mode, k, 0);
}
static const char *key_note(int key)
{
    static char b[8];
    note_name(key, H.key, b, 1);
    return b;
}
static const char *note_at(int note)
{
    static char b[8];
    note_name(note, H.key, b, 1);
    return b;
}
const char *key_name_short(void)
{
    static char b[8];
    note_name(H.key, H.key, b, 0);
    return b;
}
const char *scale_name_short(void)
{
    static char b[40];
    snprintf(b, sizeof b, "%s", S.nerd ? SCALES[H.scale].nerd : SCALES[H.scale].normal);
    return b;
}
static const char *scale_label(void)
{
    static char b[40];
    snprintf(b, sizeof b, "%s", S.nerd ? SCALES[H.scale].nerd : SCALES[H.scale].normal);
    return b;
}

/* --------------------------------------------------------------------------------------------- PERFORM --- */
typedef struct { int n; uint8_t part[8]; uint8_t note[8]; } PHold;
static struct {
    int octave, colour, vel, latch;
    int chord_mod, bass_mod;
    PHold h[8];
    uint8_t latch_on[8];
    uint32_t flash[8];
    uint8_t cc_last[4];
    int cc_ok;
} PF;
static int pf_prev[8], pf_nprev;
static void pf_release(int i);
void tabs_perf_sync(void)
{
    PF.octave = CFG.octave;
    PF.colour = CFG.colour;
    PF.vel = CFG.velocity;
    if (!CFG.latch) { for (int i = 0; i < 8; i++) pf_release(i); }
    PF.latch = CFG.latch;
    H.key = CFG.key;
    H.scale = CFG.scale;
    ui_mark_dirty();
}


static void pf_release(int i)
{
    if (i < 0 || i > 7) return;
    for (int k = 0; k < PF.h[i].n; k++) out_live_off(PF.h[i].part[k], PF.h[i].note[k]);
    PF.h[i].n = 0;
    PF.latch_on[i] = 0;
}
static void pf_release_all(void)
{
    for (int i = 0; i < 8; i++) pf_release(i);
}
static void pf_note_add(int i, int part, int note)
{
    if (PF.h[i].n < 8) {
        PF.h[i].part[PF.h[i].n] = (uint8_t)part;
        PF.h[i].note[PF.h[i].n] = (uint8_t)note;
        PF.h[i].n++;
    }
    out_live_on(part, note, PF.vel);
}
static int pf_root(int i) { return scale_degree_note(H.key, H.scale, i, PF.octave + 1); }
static void pf_start_inner(int i, int vel)
{
    int root, q, notes[8], nn;
    if (!CFG.tab_on[TAB_PERFORM]) return;
    if (PF.latch && PF.latch_on[i]) { pf_release(i); ui_mark_dirty(); return; }
    pf_release(i);
    PF.vel = vel;
    root = pf_root(i);
    if (PF.chord_mod) {
        q = diatonic_quality(H.key, H.scale, i % 7, PF.colour);
        q = quality_color(q, PF.colour, 0);
        nn = voice_chord(root % 12, q, -1, VOICE_CLOSE, 60, pf_prev, pf_nprev, notes);
        for (int k = 0; k < nn; k++) pf_note_add(i, PART_CHORDS, notes[k]);
        for (int k = 0; k < nn; k++) pf_prev[k] = notes[k];
        pf_nprev = nn;
    } else if (PF.bass_mod) {
        int n = scale_degree_note(H.key, H.scale, i, PF.octave > 0 ? PF.octave : 1);
        pf_note_add(i, PART_BASS, n);
    } else {
        pf_note_add(i, S.keys_part, root);
    }
    if (PF.latch) PF.latch_on[i] = 1;
    PF.flash[i] = now;
    ui_mark_dirty();
}
static void pf_start(int i, int vel)
{
    out_set_oct(CFG.tab_oct[TAB_PERFORM] * 12);
    pf_start_inner(i, vel);
    out_set_oct(0);
}
static void pf_panic(void)
{
    pf_release_all();
    panic();
    toast("ALL NOTES OFF", "performance released");
    ui_mark_dirty();
}
static void pf_cc_axes(float lx, float ly, float rx, float ry)
{
    int ch = S.part[PART_CHORDS].ch & 15;
    float v[4] = {lx, ly, rx, ry};
    for (int i = 0; i < 4; i++) {
        if (!CFG.cc_stick[i]) continue;
        int x = (int)((v[i] + 1.0f) * 63.5f);
        if (x < 0) x = 0;
        if (x > 127) x = 127;
        if (!PF.cc_ok || x != PF.cc_last[i]) {
            pf_midi(PORT_USB, (uint8_t)(0xB0 | ch), CFG.cc_stick[i], (uint8_t)x);
            PF.cc_last[i] = (uint8_t)x;
        }
    }
    PF.cc_ok = 1;
}
static int perf_pad_for(int p) { return cfg_action(p) >= PA_PAD1 && cfg_action(p) <= PA_PAD8 ? cfg_action(p) - PA_PAD1 : -1; }
static void perform_press(int p)
{
    int a = cfg_action(p);
    if (a >= PA_PAD1 && a <= PA_PAD8) { pf_start(a - PA_PAD1, PF.vel); return; }
    switch (a) {
    case PA_CHORD: PF.chord_mod = 1; ui_mark_dirty(); break;
    case PA_BASS: PF.bass_mod = 1; ui_mark_dirty(); break;
    case PA_LATCH:
        PF.latch ^= 1;
        if (!PF.latch) { for (int i = 0; i < 8; i++) pf_release(i); }
        CFG.latch = (uint8_t)PF.latch;
        toast(PF.latch ? "LATCH ON" : "LATCH OFF", PF.latch ? "pads stay until pressed again" : "pads release");
        ui_mark_dirty();
        break;
    case PA_PANIC: pf_panic(); break;
    case PA_PLAY: shell_transport_toggle(); ui_mark_dirty(); break;
    case PA_OCTDN: if (PF.octave > 1) PF.octave--; ui_mark_dirty(); break;
    case PA_OCTUP: if (PF.octave < 7) PF.octave++; ui_mark_dirty(); break;
    case PA_TABNEXT: tabs_tab(1); break;
    case PA_TABPREV: tabs_tab(-1); break;
    default: break;
    }
}
static void perform_release(int p)
{
    int a = cfg_action(p);
    if (a >= PA_PAD1 && a <= PA_PAD8) {
        int i = a - PA_PAD1;
        if (!PF.latch) pf_release(i);
    } else if (a == PA_CHORD) { PF.chord_mod = 0; ui_mark_dirty(); }
    else if (a == PA_BASS) { PF.bass_mod = 0; ui_mark_dirty(); }
}
static void perform_frame(uint32_t dt, float lx, float ly, float rx, float ry)
{
    (void)dt;
    if (!CFG.tab_on[TAB_PERFORM]) return;
    if (PF.chord_mod || PF.bass_mod) { pf_cc_axes(lx, ly, rx, ry); return; }
    int d;
    if ((d = turn_step(0, lx))) { H.key = wrapi(H.key + d, 12); CFG.key = (uint8_t)H.key; ui_mark_dirty(); }
    if ((d = turn_step(1, ly))) { PF.octave = CLAMP(PF.octave + d, 1, 7); CFG.octave = (uint8_t)PF.octave; ui_mark_dirty(); }
    if ((d = turn_step(2, rx))) { PF.colour = CLAMP(PF.colour + d, 0, 3); CFG.colour = (uint8_t)PF.colour; ui_mark_dirty(); }
    if ((d = turn_step(3, ry))) { PF.vel = CLAMP(PF.vel + d * 3, 1, 127); CFG.velocity = (uint8_t)PF.vel; ui_mark_dirty(); }
}
static void perform_draw(Rect c)
{
    Col ac = tab_accent(TAB_PERFORM);
    int gap = L.gap;
    int head_h = CLAMP(c.h * 26 / 100, 46, 140);
    Rect head = R(c.x, c.y, c.w, head_h);
    char b[96], cb[24] = "—";
    int shown_chord = H.has_chord, q0;
    snprintf(title_buf, sizeof title_buf, "PERFORM");
    if (H.has_chord) chord_symbol(H.root, H.q, -1, H.key, cb);
    else {
        q0 = quality_color(diatonic_quality(H.key, H.scale, 0, PF.colour), PF.colour, 0);
        chord_symbol(H.key, q0, -1, H.key, cb);
        shown_chord = 1;
    }
    snprintf(sub_buf, sizeof sub_buf, "live pads · %s · %s · sticks KEY/OCTAVE/COLOUR/VELOCITY", key_name_short(), scale_label());

    d_rrect(head, L.rad, C_PANEL, 255);
    d_rrect_line(head, L.rad, C_LINE, 255);
    int pad = L.panel_pad;
    d_text(head.x + pad, head.y + pad - 2, L.fs_tiny, "KEY", C_FAINT, 255, 0);
    int kx = head.x + pad;
    int ks = d_text_fit(L.fs_title, key_name_short(), head.w * 14 / 100, 1);
    d_text(kx, head.y + pad + L.fs_tiny, ks, key_name_short(), C_TEXT, 255, 1);
    d_text(head.x + pad + d_textw(L.fs_title, "A", 1) + 10, head.y + pad + L.fs_tiny, L.fs_small, scale_label(), C_DIM, 255, 0);
    /* the chord the engine says it is */
    int cx = head.x + head.w / 2;
    d_text_c(cx, head.y + pad - 2, L.fs_tiny, H.has_chord ? "CHORD" : "PAD I CHORD", C_FAINT, 255, 0);
    int cs = d_text_fit(L.fs_big, cb, head.w * 26 / 100, 1);
    d_text_c(cx, head.y + head.h - L.fs_big - pad - L.fs_tiny + 4, cs, cb, C_TEXT, 255, 1);
    if (shown_chord && H.has_chord) {
        snprintf(b, sizeof b, "%s", FN_NERD[H.fn]);
        d_text_c(cx, head.y + head.h - L.fs_tiny - pad - 2, L.fs_tiny, b, ac, 255, 0);
    }
    /* the modifiers, on the right */
    int rx = head.x + head.w - pad;
    int pdl = L.fs_tiny + 10, pdw = d_textw(L.fs_tiny, "CHORD", 1) + 18;
    Rect ch = R(rx - pdw, head.y + pad, pdw, pdl);
    w_chip(ch, "CHORD", ac, PF.chord_mod);
    Rect ba = R(rx - pdw, head.y + pad + pdl + 4, pdw, pdl);
    w_chip(ba, "BASS", ac, PF.bass_mod);
    if (PF.latch) {
        char lt[24];
        snprintf(lt, sizeof lt, "LATCH %d", PF.latch_on[0] + PF.latch_on[1] + PF.latch_on[2] + PF.latch_on[3] +
                                      PF.latch_on[4] + PF.latch_on[5] + PF.latch_on[6] + PF.latch_on[7]);
        d_text_r(rx, head.y + pad + 2 * (pdl + 4), L.fs_tiny, lt, C_OK, 255, 0);
    }
    /* the eight pads: A B X Y then the D-pad */
    int gy = head.y + head_h + gap, gh = c.y + c.h - gy;
    int cols = (gh > c.w * 105 / 100 && c.w > 380) ? 2 : 4;
    int rows = 8 / cols;
    int pw = (c.w - (cols - 1) * gap) / cols, ph = (gh - (rows - 1) * gap) / rows;
    if (ph > pw * 13 / 10) ph = pw * 13 / 10;
    static const int PADBTN[8] = {PB_A, PB_B, PB_X, PB_Y, PB_UP, PB_LEFT, PB_RIGHT, PB_DOWN};
    static const char *const ROM[8] = {"I", "II", "III", "IV", "V", "VI", "VII", "VIII"};
    for (int i = 0; i < 8; i++) {
        int col = i % cols, row = i / cols;
        Rect r = R(c.x + col * (pw + gap), gy + row * (ph + gap), pw, ph);
        int on = PF.h[i].n > 0, flash = now - PF.flash[i] < 140;
        int note = pf_root(i);
        d_rrect(r, L.rad, on ? ac : C_PANEL, 255);
        if (!on) d_rrect_line(r, L.rad, C_LINE, 255);
        if (flash) d_rrect_line(r, L.rad, C_WHITE, 180);
        int ip = L.panel_pad;
        /* which physical button plays it */
        int pb = PADBTN[i];
        w_glyph(r.x + ip, r.y + ip, L.fs_small + 10, pb, on ? C_BLACK : ac);
        d_text_r(r.x + r.w - ip, r.y + ip - 1, L.fs_tiny, ROM[i], on ? C_BLACK : C_FAINT, 255, 0);
        int ns = d_text_fit(L.fs_title, note_at(note), r.w - 2 * ip, 1);
        d_text(r.x + ip, r.y + r.h - ns - ip - L.fs_tiny - 2, ns, note_at(note), on ? C_BLACK : C_TEXT, 255, 1);
        if (PF.chord_mod) {
            int q = quality_color(diatonic_quality(H.key, H.scale, i % 7, PF.colour), PF.colour, 0);
            snprintf(b, sizeof b, "%s", S.br_symbols ? QUAL[q].br : QUAL[q].us);
            d_text(r.x + ip + d_textw(ns, note_at(note), 1) + 6, r.y + r.h - ns - ip - L.fs_tiny - 2, L.fs_small, b,
                   on ? C_BLACK : C_DIM, 255, 0);
        } else if (PF.bass_mod) {
            d_text(r.x + ip + d_textw(ns, note_at(note), 1) + 6, r.y + r.h - ns - ip - L.fs_tiny - 2, L.fs_small, "BASS",
                   on ? C_BLACK : C_DIM, 255, 0);
        }
        ui_hot(r, HOT_PERF, i, 0);
        if (PF.latch_on[i]) d_circle(r.x + r.w - ip - 4, r.y + r.h - ip - 4, 4, on ? C_BLACK : ac, 255);
    }
}
static void perform_knobs(KnobBar *kb)
{
    char b[16];
    kb->color = 0;
    snprintf(b, sizeof b, "%s", key_name_short());
    ui_knob_val(kb, 0, "KEY", b, H.key * 100 / 11);
    snprintf(b, sizeof b, "%d", PF.octave);
    ui_knob_val(kb, 1, "OCTAVE", b, (PF.octave - 1) * 100 / 6);
    static const char *const COL[4] = {"TRIAD", "7TH", "9TH", "LUSH"};
    ui_knob_val(kb, 2, "COLOUR", COL[PF.colour & 3], PF.colour * 100 / 3);
    snprintf(b, sizeof b, "%d", PF.vel);
    ui_knob_val(kb, 3, "VELOCITY", b, PF.vel * 100 / 127);
}

/* ------------------------------------------------------------------------------------------------ STEPS --- */
static int st_cursor = 0;              /* 0..15, the step of the page */
static int st_held_key = -1;           /* the key A holds down */
static int st_btn_held = 0;            /* L2/R2 pressed: their bit goes down until released */
static void steps_draw(Rect c)
{
    S4ASeqView v;
    int gap = L.gap;
    Col ac = tab_accent(TAB_STEPS);
    seq_view(&v);
    snprintf(title_buf, sizeof title_buf, "%s", S.nerd ? E_STEPS.nerd : E_STEPS.normal);
    const S4ATrackView *sel = &v.tr[v.sel & 7];
    snprintf(sub_buf, sizeof sub_buf, "track %d · %s · page %d/4 · %d steps · %s", v.sel + 1,
             sel->type == 1 ? DV_NAME[sel->voice % NDV] : PART_NAME[sel->part % NPARTS], v.page + 1, sel->len,
             sel->mute ? "muted" : "live");
    int info_h = CLAMP(c.h * 9 / 100, 20, 46);
    int labelw = c.w * 22 / 100;
    int gw = c.w - labelw - gap;
    int cw = gw / 16, rh = (c.h - info_h - gap) / 8;
    /* info line: page, the cursor's state */
    char b[64];
    d_text(c.x, c.y, L.fs_small, "STEP GRID", C_DIM, 255, 0);
    snprintf(b, sizeof b, "%d–%d", v.page * 16 + 1, v.page * 16 + 16);
    d_text_r(c.x + c.w, c.y, L.fs_small, b, C_FAINT, 255, 0);
    for (int i = 0; i < 8; i++) {
        const S4ATrackView *t = &v.tr[i];
        Rect row = R(c.x, c.y + info_h + gap + i * rh, c.w, rh);
        int is = i == (v.sel & 7);
        if (is) {
            d_rrect(R(row.x, row.y + 1, row.w, row.h - 2), L.rad / 2, C_PANEL, 255);
            d_rrect_line(R(row.x, row.y + 1, row.w, row.h - 2), L.rad / 2, ac, 120);
        }
        char nm[24];
        if (t->type == 1) snprintf(nm, sizeof nm, "%d %s", i + 1, DV_NAME[t->voice % NDV]);
        else snprintf(nm, sizeof nm, "%d %s", i + 1, PART_NAME[t->part % NPARTS]);
        d_text_clip(row.x + 6, row.y + (rh - L.fs_small) / 2 - 1, L.fs_small, nm, labelw - 12,
                    t->mute ? C_FAINT : is ? C_TEXT : C_DIM, 255, is);
        if (t->mute) d_text(row.x + labelw - 34, row.y + (rh - L.fs_tiny) / 2, L.fs_tiny, "M", C_RED, 255, 1);
        if (t->solo) d_text(row.x + labelw - 20, row.y + (rh - L.fs_tiny) / 2, L.fs_tiny, "S", C_WARN, 255, 1);
        for (int s = 0; s < 16; s++) {
            int pos = v.page * 16 + s;
            const S4AStepView *st = &v.st[i][pos % 64];
            Rect cr = R(c.x + labelw + s * cw, row.y + 3, cw - 2, rh - 6);
            int inloop = pos < t->len;
            int on = inloop && st->on;
            int live = v.play_live[i] && v.play_pos[i] == pos;
            if (on) {
                int a = 80 + st->vel * 175 / 127;
                d_rrect(cr, cr.w > 8 ? 4 : 2, t->mute ? COL(80, 50, 50) : ac, a);
                if (st->accent) d_fill(R(cr.x + cr.w / 2 - 1, cr.y + cr.h - 4, 2, 2), C_BLACK, 220);
            } else {
                d_rrect(cr, cr.w > 8 ? 4 : 2, inloop ? C_PANEL2 : C_BG2, 255);
                if (inloop) d_rrect_line(cr, cr.w > 8 ? 4 : 2, C_LINE, 255);
            }
            if (i == (v.sel & 7) && s == st_cursor) d_rrect_line(R(cr.x - 1, cr.y - 1, cr.w + 2, cr.h + 2), 4, C_WHITE, 255);
            if (live) d_rrect_line(R(cr.x - 1, cr.y - 1, cr.w + 2, cr.h + 2), 4, C_WHITE, 160);
            ui_hot(cr, HOT_STEP, i, pos);
            if (s % 4 == 0 && i == 0) d_vline(cr.x - 1, row.y, row.y + rh - 1, C_LINE2, 80);
        }
    }
}
static void steps_press(int p)
{
    int mode = M_STEPS;
    S4ASeqView v;
    seq_view(&v);
    switch (p) {
    case PB_UP: engine_enc(mode, E_SELECT, -1); break;
    case PB_DOWN: engine_enc(mode, E_SELECT, 1); break;
    case PB_LEFT: st_cursor = (st_cursor + 15) % 16; break;
    case PB_RIGHT: st_cursor = (st_cursor + 1) % 16; break;
    case PB_A:
        st_held_key = WHITE_KEY[st_cursor];
        engine_key(mode, st_held_key, 1);
        break;

    case PB_X: engine_enc(mode, E_PRESET, 1); break;
    case PB_L2: st_btn_held = B_OCTDN; engine_btn(mode, B_OCTDN); break;
    case PB_R2: st_btn_held = B_OCTUP; engine_btn(mode, B_OCTUP); break;
    case PB_L3: seq_toggle_mute(v.sel); toast("TRACK MUTE", v.tr[v.sel & 7].type == 1 ? DV_NAME[v.tr[v.sel & 7].voice % NDV] : PART_NAME[v.tr[v.sel & 7].part % NPARTS]); break;
    case PB_R3: seq_toggle_solo(v.sel); toast("TRACK SOLO", v.tr[v.sel & 7].type == 1 ? DV_NAME[v.tr[v.sel & 7].voice % NDV] : PART_NAME[v.tr[v.sel & 7].part % NPARTS]); break;
    default: break;
    }
    ui_mark_dirty();
}
static void steps_release(int p)
{
    if (p == PB_A && st_held_key >= 0) {
        engine_key(M_STEPS, st_held_key, 0);
        st_held_key = -1;
    }
    if (p == PB_L2 || p == PB_R2) st_btn_held = 0;
    ui_mark_dirty();
}

/* -------------------------------------------------------------------------------------------- PARTICLES --- */
static int bub_sel = 8;
static float bub_last_lx;
static void bub_draw(Rect c)
{
    S4APartView v;
    Col ac = tab_accent(TAB_BUBBLES);
    particles_view(&v);
    snprintf(title_buf, sizeof title_buf, "%s", S.nerd ? E_BUBBLES.nerd : E_BUBBLES.normal);
    static const char *const WN[6][2] = {{"BOX", "BOX"}, {"PLINKO", "GALTON BOARD"}, {"ORBIT", "ORBIT"},
                                         {"WIND", "WIND TUNNEL"}, {"ZERO-G", "ZERO GRAVITY"}, {"RAIN", "RAIN"}};
    static const char *const PN[6][2] = {{"BUBBLE", "BUBBLE"}, {"MARBLE", "MARBLE"}, {"SPARK", "SPARK"},
                                         {"DRUM", "DRUM BALL"}, {"COMET", "COMET"}, {"SEED", "SEED"}};
    int world = v.world % 6, type = v.type % 6;
    snprintf(sub_buf, sizeof sub_buf, "%s · %s · left stick wind+gravity · right stick count/bounce",
             WN[world][S.nerd], PN[type][S.nerd]);
    Rect box = R(c.x, c.y, c.w, c.h);
    d_rrect(box, L.rad, C_BG2, 255);
    d_rrect_line(box, L.rad, C_LINE, 255);
    ui_hot(box, HOT_PART, box.x, box.w);
    float rx0 = 6, rx1 = 234, ry0 = 40, ry1 = 194;
    /* the floor is a keyboard in the scale */
    const Scale *sc = &SCALES[H.scale];
    int nk = sc->n * (v.octaves ? v.octaves : 1);
    for (int k = 0; k < nk; k++) {
        int x = box.x + (int)((k / (float)nk) * (box.w - 2));
        int w = (int)((box.w - 2) / (float)nk);
        d_fill(R(x, box.y + box.h - 6, w > 1 ? w - 1 : 1, 4), k % sc->n == 0 ? ac : C_LINE2, k % sc->n == 0 ? 220 : 160);
    }
    if (v.pegs_n && v.world == 1) {
        for (int k = 0; k < v.pegs_n; k++) {
            int x = box.x + (int)((v.pegs[k][0] - rx0) / (rx1 - rx0) * box.w);
            int y = box.y + (int)((v.pegs[k][1] - ry0) / (ry1 - ry0) * box.h);
            d_circle(x, y, 2, C_FAINT, 200);
        }
    }
    for (int i = 0; i < v.n; i++) {
        S4APtView *p = &v.pt[i];
        if (!p->alive) continue;
        int x = box.x + (int)((p->x - rx0) / (rx1 - rx0) * box.w);
        int y = box.y + (int)((p->y - ry0) / (ry1 - ry0) * box.h);
        if (x < box.x + 3 || x > box.x + box.w - 4 || y < box.y + 3 || y > box.y + box.h - 4) continue;
        Col pc = p->type == 3 ? COL(255, 120, 80) : p->type == 2 ? COL(255, 220, 120) : p->type == 4 ? COL(140, 200, 255) :
                 p->type == 5 ? COL(140, 230, 120) : ac;
        if (p->flash) {
            d_circle(x, y, L.s * 15 / 720 + 4, pc, 70);
            d_circle(x, y, L.s * 8 / 720 + 3, C_WHITE, 160);
        }
        d_circle(x, y, L.s * 7 / 720 + 3, pc, 255);
    }
    /* where A drops one */
    int sx = box.x + (int)((bub_sel / 15.0f) * (box.w - 2));
    d_vline(sx, box.y + 4, box.y + box.h - 8, C_WHITE, 90);
    d_tri(sx - 5, box.y + 2, sx + 5, box.y + 2, sx, box.y + 10, ac, 255);
    char b[48];
    snprintf(b, sizeof b, "%d", v.count);
    d_text(box.x + L.panel_pad, box.y + L.panel_pad, L.fs_tiny, "COUNT", C_FAINT, 255, 0);
    d_text(box.x + L.panel_pad + d_textw(L.fs_tiny, "COUNT", 0) + 8, box.y + L.panel_pad, L.fs_small, b, C_TEXT, 255, 1);
    snprintf(b, sizeof b, "GRAVITY %d", v.grav);
    d_text_r(box.x + box.w - L.panel_pad, box.y + L.panel_pad, L.fs_tiny, b, C_FAINT, 255, 0);
    if (fabsf(bub_last_lx) > 0.2f)
        d_text_c(box.x + box.w / 2, box.y + box.h - L.fs_small - 12, L.fs_tiny, "WIND", ac, 200, 0);
}
static void bub_press(int p)
{
    S4APartView v;
    particles_view(&v);
    switch (p) {
    case PB_LEFT: bub_sel = (bub_sel + 15) % 16; break;
    case PB_RIGHT: bub_sel = (bub_sel + 1) % 16; break;
    case PB_UP: engine_enc(M_BUBBLES, E_SELECT, -1); break;
    case PB_DOWN: engine_enc(M_BUBBLES, E_SELECT, 1); break;
    case PB_A: engine_tap_key(M_BUBBLES, WHITE_KEY[bub_sel]); break;
    case PB_X: particles_clear(); toast("CLEAR", "the box is empty"); break;
    case PB_B: break;
    case PB_L3: engine_enc(M_BUBBLES, E_PRESET, -1); break;   /* range */
    case PB_R3: engine_enc(M_BUBBLES, E_ALGO, 1); break;       /* world */
    case PB_L2: engine_enc(M_BUBBLES, E_K3, -1); break;        /* bounce */
    case PB_R2: engine_enc(M_BUBBLES, E_K3, 1); break;
    default: break;
    }
    (void)v;
    ui_mark_dirty();
}

/* ----------------------------------------------------------------------------------------------- MOODS --- */
static int moods_sel;
static int moods_key = -1;
static void moods_draw(Rect c)
{
    S4AMoodsView v;
    Col ac = tab_accent(TAB_MOODS);
    moods_view(&v);
    snprintf(title_buf, sizeof title_buf, "%s", S.nerd ? E_MOODS.nerd : E_MOODS.normal);
    snprintf(sub_buf, sizeof sub_buf, "%s · %s · %s", PROGS[MC.prog].normal, key_name_short(), scale_label());
    int gap = L.gap;
    int head = CLAMP(c.h * 33 / 100, 70, 200);
    Rect h = R(c.x, c.y, c.w, head);
    char sym[24] = "—", b[96];
    int shown = v.has_chord;
    if (shown) snprintf(sym, sizeof sym, "%s", v.symbol);
    else if (v.nprog > 0) {
        int idx = (v.ci >= 0 ? v.ci : moods_sel) % v.nprog;
        int root = (H.key + v.step_root[idx] + 120) % 12;
        chord_symbol(root, v.step_q[idx], -1, H.key, sym);
        shown = 1;
    }
    d_rrect(h, L.rad, C_PANEL, 255);
    d_rrect_line(h, L.rad, C_LINE, 255);
    int pad = L.panel_pad;
    d_text(h.x + pad, h.y + pad - 2, L.fs_tiny, "NOW", C_FAINT, 255, 0);
    int ss = d_text_fit(L.fs_huge, sym, h.w * 45 / 100, 1);
    d_text(h.x + pad, h.y + pad + L.fs_tiny, ss, sym, C_TEXT, 255, 1);
    if (shown) {
        if (v.has_chord) snprintf(b, sizeof b, "%s  %s", v.roman, FN_NERD[v.fn % NFN]);
        else snprintf(b, sizeof b, "%s", v.running ? "..." : CFG.tab_on[TAB_MOODS] ? "QUEUED · START THE TRANSPORT" : "TAB OFF");
        d_text(h.x + pad, h.y + h.h - L.fs_small - pad, L.fs_small, b, ac, 255, 0);
        snprintf(b, sizeof b, "%d", v.nprog);
        d_text_r(h.x + h.w - pad, h.y + pad, L.fs_big, b, C_FAINT, 255, 1);
        d_text_r(h.x + h.w - pad, h.y + pad + L.fs_big, L.fs_tiny, "CHORDS", C_FAINT, 255, 0);
        /* the voices */
        int nx = h.x + h.w * 55 / 100;
        for (int i = 0; i < (v.has_chord ? v.ntones : 0) && i < 8; i++) {
            char nb[8];
            note_name(v.tones[i], H.key, nb, 0);
            int tw = d_textw(L.fs_body, nb, 1) + pad;
            d_rrect(R(nx + i * (tw + 4), h.y + h.h / 2 - L.fs_body / 2 - 4, tw, L.fs_body + 8), L.rad / 2, C_PANEL2, 255);
            d_text_c(nx + i * (tw + 4) + tw / 2, h.y + h.h / 2 - L.fs_body / 2, L.fs_body, nb, C_TEXT, 255, 1);
        }
    }
    /* the progression: a card a chord */
    int gy = c.y + head + gap, gh = c.y + c.h - gy;
    int cols = c.w > c.h ? 4 : 3;
    int rows = (v.nprog + cols - 1) / cols;
    int cw = (c.w - (cols - 1) * gap) / cols, ch = (gh - (rows - 1) * gap) / (rows ? rows : 1);
    for (int i = 0; i < v.nprog; i++) {
        int col = i % cols, row = i / cols;
        Rect r = R(c.x + col * (cw + gap), gy + row * (ch + gap), cw, ch);
        int on = i == (v.ci >= 0 ? v.ci : moods_sel), sel = i == moods_sel;
        char s2[24];
        int root = (H.key + v.step_root[i] + 120) % 12;
        chord_symbol(root, v.step_q[i], -1, H.key, s2);
        d_rrect(r, L.rad, on ? ac : C_PANEL, 255);
        if (!on) d_rrect_line(r, L.rad, sel ? C_WHITE : C_LINE, 255);
        d_text_c(r.x + r.w / 2, r.y + r.h / 2 - L.fs_big / 2, d_text_fit(L.fs_big, s2, r.w - 10, 1), s2,
                 on ? C_BLACK : C_TEXT, 255, 1);
        if (sel) d_rrect(R(r.x + 6, r.y + r.h - 6, r.w - 12, 3), 2, on ? C_BLACK : ac, 255);
        ui_hot(r, HOT_MOOD, i, 0);
    }
}
static void moods_press(int p)
{
    S4AMoodsView v;
    moods_view(&v);
    switch (p) {
    case PB_LEFT: if (v.nprog) moods_sel = (moods_sel + v.nprog - 1) % v.nprog; break;
    case PB_RIGHT: if (v.nprog) moods_sel = (moods_sel + 1) % v.nprog; break;
    case PB_UP: if (v.nprog) moods_sel = (moods_sel + v.nprog - 3) % v.nprog; break;
    case PB_DOWN: if (v.nprog) moods_sel = (moods_sel + 3) % v.nprog; break;
    case PB_A:
        if (moods_sel < 8) { moods_key = WHITE_KEY[8 + moods_sel]; engine_key(M_MOODS, moods_key, 1); }
        else toast("ONLY THE FIRST 8", "the engine's progression keys");
        break;
    case PB_X: shell_engine_toggle(M_MOODS); break;
    case PB_L2: engine_enc(M_MOODS, E_PRESET, -1); break;
    case PB_R2: engine_enc(M_MOODS, E_PRESET, 1); break;
    default: break;
    }
    ui_mark_dirty();
}
static void moods_release(int p)
{
    if (p == PB_A && moods_key >= 0) { engine_key(M_MOODS, moods_key, 0); moods_key = -1; }
}

/* ----------------------------------------------------------------------------------------------- TUNES --- */
static void tunes_draw(Rect c)
{
    S4ATunesView v;
    Col ac = tab_accent(TAB_TUNES);
    tunes_view(&v);
    snprintf(title_buf, sizeof title_buf, "%s", S.nerd ? E_TUNES.nerd : E_TUNES.normal);
    static const char *const STN[] = {"SINGER", "BLUES", "JAZZ", "ACID", "TRANCE", "CHORO", "ANIME", "LIQUID", "MINIMAL"};
    snprintf(sub_buf, sizeof sub_buf, "%s · %d BAR PHRASE · follows %s", STN[v.style % 9], v.phrase ? v.phrase : 1,
             H.has_chord ? "the harmony" : "the scale");
    int gap = L.gap;
    int head = CLAMP(c.h * 22 / 100, L.panel_pad * 2 + L.fs_small + L.fs_big + 10, 150);
    Rect h = R(c.x, c.y, c.w, head);
    d_rrect(h, L.rad, C_PANEL, 255);
    d_rrect_line(h, L.rad, C_LINE, 255);
    char b[64];
    snprintf(b, sizeof b, "%d NOTES", v.n);
    d_text(h.x + L.panel_pad, h.y + L.panel_pad, L.fs_small, "MOTIF", C_FAINT, 255, 0);
    d_text(h.x + L.panel_pad, h.y + L.panel_pad + L.fs_small + 2, L.fs_big, b, C_TEXT, 255, 1);
    snprintf(b, sizeof b, "%d BARS · %s", v.phrase ? v.phrase : 1, v.running ? "PLAYING" : "READY");
    d_text_r(h.x + h.w - L.panel_pad, h.y + L.panel_pad, L.fs_small, b, v.running ? C_OK : C_DIM, 255, 0);
    /* the piano roll */
    Rect pr = R(c.x, c.y + head + gap, c.w, c.h - head - gap);
    d_rrect(pr, L.rad, C_BG2, 255);
    d_rrect_line(pr, L.rad, C_LINE, 255);
    int lo = 99, hi = -99;
    for (int i = 0; i < v.n; i++) { if (v.phr[i].deg < lo) lo = v.phr[i].deg; if (v.phr[i].deg > hi) hi = v.phr[i].deg; }
    if (hi <= lo) { lo = -2; hi = 12; }
    int span = hi - lo + 1;
    int ph = v.len ? v.len : PBAR * 2;
    for (int i = 0; i < v.n; i++) {
        int x = pr.x + 8 + (int)((float)v.phr[i].at / ph * (pr.w - 16));
        int w = 4 + (int)((float)v.phr[i].len / ph * (pr.w - 16));
        int y = pr.y + 8 + (int)((1.0f - (float)(v.phr[i].deg - lo) / span) * (pr.h - 20));
        d_rrect(R(x, y, w, CLAMP(L.fs_small, 4, 10)), 2, ac, 220);
    }
    if (v.len) {
        int px = pr.x + 8 + (int)((float)v.play / v.len * (pr.w - 16));
        d_vline(px, pr.y + 4, pr.y + pr.h - 6, C_WHITE, 180);
    }
    /* the beat lines */
    for (int i = 0; i <= 8; i++) d_vline(pr.x + 8 + (pr.w - 16) * i / 8, pr.y + 4, pr.y + pr.h - 4, C_LINE, 70);
    d_text(pr.x + 8, pr.y + 4, L.fs_tiny, "PHRASE", C_FAINT, 200, 0);
}
static void tunes_press(int p)
{
    switch (p) {
    case PB_A: shell_trick(M_TUNES, TR_EDIT_); break;
    case PB_LEFT: engine_enc(M_TUNES, E_SELECT, -1); break;
    case PB_RIGHT: engine_enc(M_TUNES, E_SELECT, 1); break;
    case PB_L2: engine_enc(M_TUNES, E_SELECT, -1); break;
    case PB_R2: engine_enc(M_TUNES, E_SELECT, 1); break;
    case PB_UP: engine_enc(M_TUNES, E_PRESET, -1); break;
    case PB_DOWN: engine_enc(M_TUNES, E_PRESET, 1); break;
    case PB_X: shell_engine_toggle(M_TUNES); break;
    default: break;
    }
    ui_mark_dirty();
}

/* ------------------------------------------------------------------------------------------------ DICE --- */
static void dice_draw(Rect c)
{
    S4ADiceView v;
    Col ac = tab_accent(TAB_DICE);
    dice_view(&v);
    snprintf(title_buf, sizeof title_buf, "%s", S.nerd ? E_DICE.nerd : E_DICE.normal);
    static const char *const AN[6][2] = {{"MEMORY", "TURING"}, {"HABITS", "MARKOV"}, {"NATURE", "PINK 1/F"},
                                         {"WANDER", "BROWNIAN"}, {"RAIN", "SPARSE RAIN"}, {"CHORD DICE", "FUNCTIONAL DICE"}};
    snprintf(sub_buf, sizeof sub_buf, "%s · lock %d%% · density %d · range %d oct · %s", AN[v.algo % 6][S.nerd], v.lock,
             v.dens, v.range, v.running ? "playing" : "stopped");
    int gap = L.gap;
    int head = CLAMP(c.h * 15 / 100, L.panel_pad * 2 + L.fs_tiny + L.fs_big + 10, 120);
    Rect h = R(c.x, c.y, c.w, head);
    d_rrect(h, L.rad, C_PANEL, 255);
    d_rrect_line(h, L.rad, C_LINE, 255);
    d_text(h.x + L.panel_pad, h.y + L.panel_pad, L.fs_tiny, "ALGORITHM", C_FAINT, 255, 0);
    d_text(h.x + L.panel_pad, h.y + L.panel_pad + L.fs_tiny, L.fs_big, AN[v.algo % 6][S.nerd], C_TEXT, 255, 1);
    char b[32];
    snprintf(b, sizeof b, "%d STEPS", v.n);
    d_text_r(h.x + h.w - L.panel_pad, h.y + L.panel_pad, L.fs_small, b, C_DIM, 255, 0);
    Rect g = R(c.x, c.y + head + gap, c.w, c.h - head - gap);
    int n = v.n ? v.n : 16;
    int bw = (g.w - (n - 1) * 3) / n;
    int base = g.y + g.h * 3 / 4;
    for (int i = 0; i < n; i++) {
        int x = g.x + i * (bw + 3);
        int on = v.on[i];
        int deg = v.deg[i];
        int hgt = CLAMP((deg + 12) * (g.h * 3 / 5) / 24, 3, g.h * 3 / 4);
        Rect r = R(x, base - hgt, bw, hgt);
        d_rrect(r, 2, on ? ac : C_PANEL2, on ? 230 : 180);
        if (i == v.pos) d_rrect_line(R(x - 1, base - g.h * 3 / 4 - 2, bw + 2, g.h * 3 / 4 + 4), 3, C_WHITE, 200);
        if (i % 4 == 0) d_vline(x - 2, base - 4, base + 4, C_LINE2, 180);
    }
    d_hline(g.x, g.x + g.w - 1, base + 2, C_LINE, 200);
}
static void dice_press(int p)
{
    switch (p) {
    case PB_A: shell_engine_toggle(M_DICE); break;
    case PB_LEFT: engine_enc(M_DICE, E_SELECT, -1); break;
    case PB_RIGHT: engine_enc(M_DICE, E_SELECT, 1); break;
    case PB_UP: engine_enc(M_DICE, E_PRESET, -1); break;
    case PB_DOWN: engine_enc(M_DICE, E_PRESET, 1); break;
    case PB_X: shell_trick(M_DICE, TR_FX_); break;
    case PB_L3: shell_trick(M_DICE, TR_SEL_); break;
    case PB_L2: engine_enc(M_DICE, E_ALGO, -1); break;
    case PB_R2: engine_enc(M_DICE, E_ALGO, 1); break;
    default: break;
    }
    ui_mark_dirty();
}

/* ----------------------------------------------------------------------------------------------- clicking --- */
static int mouse_pad = -1;
static uint32_t mouse_pad_t;
static int mouse_mood = -1;
static uint32_t mouse_mood_t;

static void perform_click(int i)
{
    if (!CFG.tab_on[TAB_PERFORM] || i < 0 || i > 7) return;
    if (mouse_pad >= 0 && !PF.latch) pf_release(mouse_pad);
    mouse_pad = -1;
    pf_start(i, PF.vel);
    if (!PF.latch) { mouse_pad = i; mouse_pad_t = shell_now() + 180; }
    ui_mark_dirty();
}
static void steps_click(int track, int pos)
{
    S4ASeqView v;
    seq_view(&v);
    int d = (track & 7) - (v.sel & 7);
    if (d) engine_enc(M_STEPS, E_SELECT, d);
    seq_view(&v);
    d = (pos / 16) - v.page;
    if (d) engine_enc(M_STEPS, E_PRESET, d);
    st_cursor = pos & 15;
    engine_key(M_STEPS, WHITE_KEY[st_cursor], 1);
    engine_key(M_STEPS, WHITE_KEY[st_cursor], 0);
    ui_mark_dirty();
}
static void bub_click(int mx, int x0, int w)
{
    int col = w > 0 ? (mx - x0) * 16 / w : 0;
    bub_sel = CLAMP(col, 0, 15);
    engine_tap_key(M_BUBBLES, WHITE_KEY[bub_sel]);
    ui_mark_dirty();
}
static void moods_click(int i, int act)
{
    S4AMoodsView v;
    moods_view(&v);
    if (i < 0 || i >= v.nprog) return;
    moods_sel = i;
    if (act) {
        if (i < 8) {
            if (mouse_mood >= 0) engine_key(M_MOODS, mouse_mood, 0);
            mouse_mood = WHITE_KEY[8 + i];
            engine_key(M_MOODS, mouse_mood, 1);
            mouse_mood_t = shell_now() + 350;
        } else toast("ONLY THE FIRST 8", "the engine's progression keys");
    }
    ui_mark_dirty();
}
void tabs_hot(int code, int a, int b, int mx, int my, int act)
{
    if (tabs_overlay()) return;
    if (code == HOT_TAB) {
        if (a >= 0 && a < NTABS) tabs_enter(a, 1);
        return;
    }
    if (!CFG.tab_on[current]) return;
    switch (code) {
    case HOT_SET: settings_tab_hot(a, b, act); break;
    case HOT_SONG: form_click(a, act); break;
    case HOT_PERF: perform_click(a); break;
    case HOT_STEP: steps_click(a, b); break;
    case HOT_PART: bub_click(mx, a, b); break;
    case HOT_MOOD: moods_click(a, act); break;
    default: break;
    }
}
/* ------------------------------------------------------------------------------------------------- tabs --- */
int tabs_overlay(void) { return overlay; }
void tabs_init(void)
{
    PF.octave = CFG.octave ? CFG.octave : 5;
    PF.colour = CFG.colour;
    PF.vel = CFG.velocity ? CFG.velocity : 100;
    PF.latch = CFG.latch;
    H.key = CFG.key;
    H.scale = CFG.scale;
    current = CFG.tab < NTABS ? CFG.tab : TAB_PERFORM;
    form_init();
    snprintf(title_buf, sizeof title_buf, "%s", tab_name(current));
    snprintf(sub_buf, sizeof sub_buf, "seq4all engine · %s", S.nerd ? "music nerd" : "normal");
    settings_tab_init();
    if (TM[current] >= 0 && CFG.tab_on[current]) shell_enter_mode(TM[current]);
    else cur_mode = M_HUB;
}
void tabs_enter(int tab, int reveal)
{
    if (tab < 0) tab = 0;
    if (tab >= NTABS) tab = NTABS - 1;
    if (tab != current) {
        pf_release_all();
        overlay = 0;
        current = tab;
        CFG.tab = (uint8_t)tab;
        if (TM[tab] >= 0 && CFG.tab_on[tab]) shell_enter_mode(TM[tab]);
        else if (TM[tab] >= 0) { engine_set_running(TM[tab], 0); cur_mode = M_HUB; }
        else shell_enter_mode(M_HUB);
        if (tab == TAB_BUBBLES && CFG.tab_on[tab]) particles_fill();
        if (TM[tab] >= 0 && CFG.tab_on[tab] && ENG[TM[tab]] && !ENG[TM[tab]]->running)
            toast(tab_name(tab), "starts at the next launch point");
    }
    ui_mark_dirty();
    (void)reveal;
}
void tabs_tab(int delta)
{
    int t = (current + delta) % NTABS;
    if (t < 0) t += NTABS;
    tabs_enter(t, 1);
}
void tabs_panic(void)
{
    pf_release_all();
    PF.chord_mod = PF.bass_mod = 0;
}
void tabs_press(int p)
{
    if (current == TAB_SETTINGS) { settings_tab_press(p); return; }
    if (!CFG.tab_on[current]) { toast(tab_name(current), "OFF · SELECT+A turns it on"); return; }
    if (p == PB_B && current != TAB_PERFORM) { tabs_tab(-1); return; }
    if (p == PB_Y && TM[current] >= 0) {
        overlay = 1;
        ov_sel = 0;
        ov_param = 0;
        ui_mark_dirty();
        return;
    }
    switch (current) {
    case TAB_PERFORM: perform_press(p); break;
    case TAB_STEPS: steps_press(p); break;
    case TAB_BUBBLES: bub_press(p); break;
    case TAB_MOODS: moods_press(p); break;
    case TAB_TUNES: tunes_press(p); break;
    case TAB_SONG: form_press(p); break;
    case TAB_DICE: dice_press(p); break;
    default: break;
    }
    ui_mark_dirty();
}
void tabs_release(int p)
{
    if (current == TAB_SETTINGS) { settings_tab_release(p); return; }
    switch (current) {
    case TAB_PERFORM: perform_release(p); break;
    case TAB_STEPS: steps_release(p); break;
    case TAB_MOODS: moods_release(p); break;
    default: break;
    }
    ui_mark_dirty();
}
void tabs_frame(uint32_t dt, float lx, float ly, float rx, float ry)
{
    form_poll(dt);
    if (mouse_pad >= 0 && shell_now() >= mouse_pad_t) { if (!PF.latch) pf_release(mouse_pad); mouse_pad = -1; }
    if (mouse_mood >= 0 && shell_now() >= mouse_mood_t) { engine_key(M_MOODS, mouse_mood, 0); mouse_mood = -1; }
    now = shell_now();
    if (current != TAB_SETTINGS && !CFG.tab_on[current]) return;
    if (overlay) {
        int d;
        if (TM[current] < 0) { overlay = 0; return; }
        if ((d = turn_step(0, lx))) shell_trick_param(TM[current], ov_sel, ov_param, d);
        if ((d = turn_step(2, rx))) shell_trick_param(TM[current], ov_sel, ov_param, d);
        if ((d = turn_step(1, ly))) { ov_sel = (ov_sel + (d > 0 ? 7 : 1)) % 8; ui_mark_dirty(); }
        if ((d = turn_step(3, ry))) { ov_sel = (ov_sel + (d > 0 ? 7 : 1)) % 8; ui_mark_dirty(); }
        return;
    }
    switch (current) {
    case TAB_PERFORM: perform_frame(dt, lx, ly, rx, ry); break;
    case TAB_STEPS: {
        int mode = M_STEPS, any = 0;
        Input in = mk_in();
        for (int i = 0; i < 4; i++) {
            int d = turn_step(i, i == 0 ? lx : i == 1 ? ly : i == 2 ? rx : ry);
            if (d) { in.enc[E_K1 + i] = (int16_t)d; any = 1; }
        }
        if (st_held_key >= 0) {                /* A held: the engine must keep seeing the key when the sticks turn */
            in.keys = BIT(st_held_key);
            any = 1;
        }
        if (any) shell_feed(mode, &in, 0, 0, 0, 0);
        break;
    }
    case TAB_BUBBLES: {
        int d;
        bub_last_lx = lx;
        if (fabsf(lx) > 0.2f) particles_wind(lx * 0.10f, 0.0f);
        if ((d = turn_step(1, ly))) particles_gravity(CLAMP((int)(ly * 100.0f) + d * 2, -100, 100));
        if ((d = turn_step(2, rx))) engine_enc(M_BUBBLES, E_K1, d);
        if ((d = turn_step(3, ry))) engine_enc(M_BUBBLES, E_K4, d);   /* energy */
        if (fabsf(lx) > 0.2f || d) ui_mark_dirty();
        break;
    }
    case TAB_MOODS: case TAB_TUNES: case TAB_DICE: {
        int mode = TM[current];
        for (int i = 0; i < 4; i++) {
            int d = turn_step(i, i == 0 ? lx : i == 1 ? ly : i == 2 ? rx : ry);
            if (d) engine_enc(mode, E_K1 + i, d);
        }
        break;
    }
    case TAB_SONG: form_frame(lx, ly, rx, ry); break;
    case TAB_SETTINGS: settings_tab_frame(dt, lx, ly, rx, ry); break;
    default: break;
    }
}
void tabs_knobs(KnobBar *kb)
{
    memset(kb, 0, sizeof *kb);
    switch (current) {
    case TAB_PERFORM: perform_knobs(kb); break;
    case TAB_SONG: form_knobs(kb); break;
    case TAB_SETTINGS: settings_tab_knobs(kb); break;
    default:
        if (TM[current] >= 0) shell_knobs(TM[current], kb);
        break;
    }
    if (!kb->color) kb->color = 0;
}
void tabs_draw(Rect c)
{
    switch (current) {
    case TAB_PERFORM: perform_draw(c); break;
    case TAB_STEPS: steps_draw(c); break;
    case TAB_BUBBLES: bub_draw(c); break;
    case TAB_MOODS: moods_draw(c); break;
    case TAB_TUNES: tunes_draw(c); break;
    case TAB_SONG:
        snprintf(title_buf, sizeof title_buf, "%s", tab_name(TAB_SONG));
        snprintf(sub_buf, sizeof sub_buf, "%s", form_subtitle());
        form_draw(c);
        break;
    case TAB_DICE: dice_draw(c); break;
    case TAB_SETTINGS:
        settings_tab_draw(c);
        snprintf(title_buf, sizeof title_buf, "%s", settings_tab_title());
        snprintf(sub_buf, sizeof sub_buf, "%s", settings_tab_subtitle());
        break;
    default: break;
    }
    if (current >= TAB_STEPS && current <= TAB_DICE && TM[current] >= 0 && T.running) {
        char t2[160];
        snprintf(t2, sizeof t2, "%s · %s", sub_buf, ENG[TM[current]]->running ? "RUNNING" : "STOPPED");
        snprintf(sub_buf, sizeof sub_buf, "%s", t2);
    }
    if (current != TAB_SETTINGS && !CFG.tab_on[current]) {
        int pad = L.panel_pad, fs1 = L.fs_big, fs2 = L.fs_small, fs3 = L.fs_tiny;
        int w = c.w * 66 / 100, h = fs1 + fs2 + fs3 + 2 * pad + 14;
        Rect r = R(c.x + (c.w - w) / 2, c.y + (c.h - h) / 2, w, h);
        d_fill(c, C_BG, 165);
        d_rrect(r, L.rad, C_PANEL, 255);
        d_rrect_line(r, L.rad, C_WARN, 230);
        d_text_c(r.x + r.w / 2, r.y + pad, fs1, "TAB OFF", C_WARN, 255, 1);
        d_text_c(r.x + r.w / 2, r.y + pad + fs1 + 4, fs2, "SELECT+A turns it on", C_DIM, 255, 0);
        d_text_c(r.x + r.w / 2, r.y + pad + fs1 + fs2 + 8, fs3, "or SETTINGS > TABS: ON/OFF & CH", C_FAINT, 255, 0);
    }
}

/* ----------------------------------------------------------------------------------------------- overlay --- */
void tabs_overlay_key(int p, int down)
{
    if (!down || !overlay) return;
    if (p == PB_B) { overlay = 0; ui_mark_dirty(); return; }
    if (p == PB_UP) { ov_sel = (ov_sel + 7) % 8; ui_mark_dirty(); return; }
    if (p == PB_DOWN) { ov_sel = (ov_sel + 1) % 8; ui_mark_dirty(); return; }
    if (p == PB_LEFT) { ov_param = (ov_param + 3) % 4; ui_mark_dirty(); return; }
    if (p == PB_RIGHT) { ov_param = (ov_param + 1) % 4; ui_mark_dirty(); return; }
    if (p == PB_A) {
        if (TM[current] >= 0) shell_trick(TM[current], ov_sel);
        ui_mark_dirty();
    }
}
void tabs_overlay_draw(void)
{
    int mode = TM[current];
    if (mode < 0) { overlay = 0; return; }
    Engine *e = ENG[mode];
    d_fill(R(0, 0, CV.w, CV.h), C_BLACK, 150);
    int w = CV.w * 72 / 100, h = CV.h * 68 / 100;
    Rect p = R((CV.w - w) / 2, (CV.h - h) / 2, w, h);
    d_rrect(p, L.rad + 2, C_PANEL, 255);
    d_rrect_line(p, L.rad + 2, tabs_accent(), 200);
    int pad = L.panel_pad;
    d_text(p.x + pad, p.y + pad, L.fs_big, "TRICKS", C_TEXT, 255, 1);
    d_text_r(p.x + p.w - pad, p.y + pad + 4, L.fs_tiny, "A ON/OFF  ·  B CLOSE", C_FAINT, 255, 0);
    int rh = (h - 3 * pad - L.fs_big) / 10;
    for (int i = 0; i < 8; i++) {
        Rect r = R(p.x + pad, p.y + pad + L.fs_big + pad + i * rh, p.w - 2 * pad, rh - 3);
        int on = e->ts[i].on, sel = i == ov_sel;
        d_rrect(r, L.rad / 2, on ? col565(e->tricks[i].color) : sel ? C_PANEL2 : C_PANEL, 255);
        if (!on) d_rrect_line(r, L.rad / 2, sel ? C_WHITE : C_LINE, 255);
        const char *nm = S.nerd ? e->tricks[i].nerd : e->tricks[i].normal;
        const char *st = e->tricks[i].kind == TK_ONESHOT ? "GO" : on ? "ON" : "OFF";
        d_text(r.x + 10, r.y + (r.h - L.fs_small) / 2 - 1, L.fs_small, nm, on ? C_BLACK : C_TEXT, 255, 1);
        d_text_r(r.x + r.w - 10, r.y + (r.h - L.fs_small) / 2 - 1, L.fs_tiny, st, on ? C_BLACK : C_FAINT, 255, 0);
        if (sel) d_rrect(R(r.x + 4, r.y + r.h - 6, r.w - 8, 2), 1, on ? C_BLACK : tabs_accent(), 255);
    }
    /* the selected trick's four parameters */
    const TrickDef *d = &e->tricks[ov_sel];
    int y = p.y + h - pad - rh - L.fs_small - 6;
    char b[64];
    snprintf(b, sizeof b, "K%d: %s", ov_param + 1, d->pn[ov_param][S.nerd] ? d->pn[ov_param][S.nerd] : "—");
    d_text(p.x + pad, y, L.fs_small, b, C_DIM, 255, 0);
    int v = e->ts[ov_sel].p[ov_param];
    snprintf(b, sizeof b, "%d", v);
    d_text(p.x + p.w * 55 / 100, y, L.fs_small, b, C_TEXT, 255, 1);
    w_meter(R(p.x + pad, y + L.fs_small + 4, p.w - 2 * pad, 4), d->hi[ov_param] > d->lo[ov_param] ?
            (v - d->lo[ov_param]) * 100 / (d->hi[ov_param] - d->lo[ov_param]) : 0, tabs_accent());
    d_text(p.x + pad, y - L.fs_small - 6, L.fs_tiny, "K1-K4 PARAM · LEFT/RIGHT PICKS · STICKS TURN", C_FAINT, 255, 0);
}

/* ------------------------------------------------------------------------------------------------ MIDI in --- */
void tabs_midi_action(int act, int on, int val)
{
    if (current != TAB_PERFORM &&
        ((act >= PA_PAD1 && act <= PA_BASS) || act == PA_LATCH || act == PA_OCTDN || act == PA_OCTUP))
        return;   /* the performance-only actions: whatever tab you are on, the pads stay on PERFORM */
    if (act >= PA_PAD1 && act <= PA_LATCH && !CFG.tab_on[TAB_PERFORM]) return;
    if (act >= PA_PAD1 && act <= PA_PAD8) {
        int i = act - PA_PAD1;
        if (on) pf_start(i, val ? val : PF.vel);
        else if (!PF.latch) pf_release(i);
        return;
    }
    switch (act) {
    case PA_CHORD: PF.chord_mod = on; break;
    case PA_BASS: PF.bass_mod = on; break;
    case PA_LATCH:
        if (on) { PF.latch ^= 1; CFG.latch = (uint8_t)PF.latch; if (!PF.latch) pf_release_all(); }
        break;
    case PA_PANIC: if (on) pf_panic(); break;
    case PA_PLAY: if (on) shell_transport_toggle(); break;
    case PA_OCTDN: if (on && PF.octave > 1) PF.octave--; break;
    case PA_OCTUP: if (on && PF.octave < 7) PF.octave++; break;
    case PA_TABNEXT: if (on) tabs_tab(1); break;
    case PA_TABPREV: if (on) tabs_tab(-1); break;
    default: break;
    }
    ui_mark_dirty();
}
void tabs_midi_learned(int type, int ch, int num)
{
    int t = type == MIDI_CC ? 1 : 0;
    if (learn_into >= 0 && learn_into < CFG.n_midi) {
        CFG.midi[learn_into].type = (uint8_t)t;
        CFG.midi[learn_into].ch = (uint8_t)ch;
        CFG.midi[learn_into].num = (uint8_t)num;
    } else if (CFG.n_midi < NMREC) {
        CFG.midi[CFG.n_midi].type = (uint8_t)t;
        CFG.midi[CFG.n_midi].ch = (uint8_t)ch;
        CFG.midi[CFG.n_midi].num = (uint8_t)num;
        CFG.midi[CFG.n_midi].act = PA_PAD1;
        learn_into = CFG.n_midi;
        CFG.n_midi++;
    }
    learn_into = -1;
    cfg_save();
    toast("MIDI LEARNED", t ? "CC " : "NOTE ");
    ui_mark_dirty();
}
