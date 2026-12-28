/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * engine_view: what the pages show and turn of an engine. The snapshots, the technical names, the settings without a
 * knob and the step cursor are daw4all's (its src/gen_core.c), so both apps read an engine the same way. */
#include "s4a.h"
#include "gfx.h"
#include "ui.h"
#include "engine_view.h"
#include <string.h>

int engine_quiet;                         /* an edit is running: its preview notes are not played */
#define g_quiet engine_quiet
static void plain(char *s);

static void gc_knobs(int m, char label[4][16], char value[4][16], int pct[4]) {
    KnobBar kb;
    memset(&kb, 0, sizeof kb);
    if (m >= 0 && m < NMODES && ENG[m] && ENG[m]->knobs) ENG[m]->knobs(&kb);
    for (int i = 0; i < 4; i++) {
        s4_strncpy(label[i], kb.label[i] ? kb.label[i] : "--", 15);
        s4_strncpy(value[i], kb.value[i], 15);
        pct[i] = kb.pct[i];
    }
    if (m == M_MOODS) {                   /* the progression by its degrees, not by its nickname */
        s4_strncpy(label[0], "PROGRESSION", 15);
        s4_strncpy(value[0], PROGS[MC.prog].nerd, 15);
        s4_strncpy(label[1], "EXTENSIONS", 15);
    }
    for (int i = 0; i < 4; i++) {
        label[i][15] = value[i][15] = 0;
        plain(label[i]); plain(value[i]);
        if (!value[i][0]) s4_fmt(value[i], 16, "%d%%", pct[i]);
    }
}
/* knob 0..3 = K1..K4, 4 = SELECT, 5 = ALGO, 6 = PRESET (the FM-1's seven encoders) */
static void gc_turn(int m, int knob, int delta) {
    static const int ENC[7] = { E_K1, E_K2, E_K3, E_K4, E_SELECT, E_ALGO, E_PRESET };
    if (m < 0 || m >= NMODES || !ENG[m] || !ENG[m]->input || knob < 0 || knob > 6) return;
    Input in;
    memset(&in, 0, sizeof in);
    in.enc[ENC[knob]] = (int16_t)delta;
    in.master = 4095;
    g_quiet = 1;
    ENG[m]->input(&in, 0, 0, 0, 0);
    g_quiet = 0;
}
static void gc_page(int m, int dir) {   /* the FM-1's OCT- / OCT+ buttons: pages in most engines */
    if (m < 0 || m >= NMODES || !ENG[m] || !ENG[m]->input) return;
    Input in;
    memset(&in, 0, sizeof in);
    in.master = 4095;
    uint32_t b = BIT(dir < 0 ? B_OCTDN : B_OCTUP);
    in.btn = b;
    ENG[m]->input(&in, b, 0, 0, 0);
    in.btn = 0;
    ENG[m]->input(&in, 0, b, 0, 0);
}
static const char *gc_trick_name(int m, int t) {
    if (m < 0 || m >= NMODES || !ENG[m] || !ENG[m]->tricks || t < 0 || t >= NTRICK) return "--";
    if (m == M_BUBBLES && t == TR_SEL) return "NEXT PARTICLE";
    if (m == M_DICE && t == TR_ARP) return "RATCHET";
    return ENG[m]->tricks[t].nerd;
}
/* ---- the picture of an engine: a snapshot, its settings, the step cursor ----------------------- */
/* seq4all's font has its own codes for flat, sharp, dim and half-dim: plain letters, never longer
 * than the buffer they came in (a name that grows past it is cut) */
static void plain_n(char *s, int max) {
    char o[48];
    int n = 0;
    for (const char *p = s; *p && n < (int)sizeof o - 5; p++) {
        const char *w = 0;
        if (*p == CH_FLAT[0]) w = "b";
        else if (*p == CH_SHARP[0]) w = "#";
        else if (*p == CH_DEG[0]) w = "dim";
        else if (*p == CH_HALFDIM[0]) w = "m7b5";
        if (w) while (*w) o[n++] = *w++;
        else if ((unsigned char)*p >= 32 && (unsigned char)*p < 127) o[n++] = *p;
    }
    if (n > max - 1) n = max - 1;
    o[n] = 0;
    memcpy(s, o, (size_t)n + 1);
}
static void plain(char *s) { plain_n(s, 16); }
static void put(char *to, int max, const char *from) { s4_strncpy(to, from, max - 1); to[max - 1] = 0; plain_n(to, max); }

static const char *const PHYSICS_N[] = { "CLOSED BOX", "PEG GRID", "CENTRAL PULL", "CROSSWIND", "ZERO GRAVITY", "FREE FALL" };
static const char *const PARTICLE_N[] = { "BUOYANT", "STANDARD", "DECAYING", "PERCUSSIVE", "ORBITAL", "REPLICATING" };
static const char *const OCTAVE_N[] = { "1 OCT", "2 OCT", "3 OCT", "4 OCT" };
static const char *const VOICING_N[] = { "CLOSE", "OPEN", "DROP 2", "SPREAD", "SHELL", "QUARTAL", "POWER" };
static const char *const CHORDLEN_N[] = { "1/2 BAR", "1 BAR", "2 BARS" };
static const char *const BASS_N[] = { "OFF", "ROOTS", "OCTAVES", "ROOT-FIFTH", "WALKING", "OFFBEAT", "SUSTAINED" };
static const char *const STYLE_N[] = { "CANTABILE", "BLUES", "BEBOP", "ACID 303", "ARPEGGIO", "CHORO", "J-POP", "LEGATO", "MINIMAL" };
static const char *const PHRASE_N[] = { "2 BARS", "4 BARS", "8 BARS" };
static const char *const ALGO_N[] = { "SHIFT REGISTER", "MARKOV CHAIN", "PINK NOISE 1/F", "RANDOM WALK", "SPARSE RANDOM", "CHORD TONES" };
static const char *const STEPRATE_N[] = { "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/4" };
static const char *const LOOPLEN_N[] = { "1 BAR", "2 BARS", "3 BARS", "4 BARS" };
static const char *const FUNCTION_N[] = { "TONIC", "TONIC RELATIVE", "SUBDOMINANT", "SUBDOM. RELATIVE", "DOMINANT", "SECONDARY DOM.",
                                          "TRITONE SUB", "MODAL INTERCHANGE", "PASSING DIM.", "CHROMATIC" };

/* a setting without a knob: the FM-1 encoder that turns it (gc_turn's numbers), or its OCT buttons */
enum { BY_SELECT = 4, BY_ALGO, BY_PRESET, BY_OCT };
typedef struct { const char *label; int by, n; const char *const *name; } Setting;
#define NAMES(a) COUNT(a), a
static const Setting SETTING[NMODES][GEN_SETS] = {
    [M_BUBBLES] = { { "PHYSICS", BY_ALGO, NAMES(PHYSICS_N) }, { "PARTICLE", BY_SELECT, NAMES(PARTICLE_N) }, { "RANGE", BY_PRESET, NAMES(OCTAVE_N) } },
    [M_MOODS] = { { "VOICING", BY_ALGO, NAMES(VOICING_N) }, { "CHORD LENGTH", BY_PRESET, NAMES(CHORDLEN_N) }, { "BASS PATTERN", BY_OCT, NAMES(BASS_N) } },
    [M_TUNES] = { { "STYLE", BY_SELECT, NAMES(STYLE_N) }, { "PHRASE LENGTH", BY_PRESET, NAMES(PHRASE_N) } },
    [M_DICE] = { { "ALGORITHM", BY_SELECT, NAMES(ALGO_N) }, { "STEP RATE", BY_PRESET, NAMES(STEPRATE_N) } },
    [M_BREAKS] = { { "LOOP LENGTH", BY_ALGO, NAMES(LOOPLEN_N) } },
};
static void gc_set_turn(int m, int i, int dir) {
    if (m < 0 || m >= NMODES || i < 0 || i >= GEN_SETS || !SETTING[m][i].label) return;
    if (SETTING[m][i].by == BY_OCT) gc_page(m, dir);
    else gc_turn(m, SETTING[m][i].by, dir);
}

/* chords.c keeps these two to itself: is the scale a major one, and does a major chord on this root take a flat seventh */
static int harmony_major(void) { return !scale_has(0, H.scale, 3) || scale_has(0, H.scale, 4); }
static int harmony_dominant(int root, int q) {
    int t[8];
    chord_notes(0, q, t);
    if (t[1] == 3) return 0;
    if ((root - H.key + 12) % 12 == 7) return 1;
    return scale_has(H.key, H.scale, root) && scale_has(H.key, H.scale, (root + 10) % 12) && !scale_has(H.key, H.scale, (root + 11) % 12);
}

static void gc_view(int m, GenView *v) {
    int val[GEN_SETS] = { 0 };
    memset(v, 0, sizeof *v);
    v->mode = m;
    switch (m) {
    case M_STEPS:
        seq_view(&v->e.seq);
        for (int i = 0; i < S4AV_TRACKS; i++) {
            const S4ATrackView *t = &v->e.seq.tr[i];
            put(v->name[i], 16, t->type ? DV_NAME[t->voice % NDV] : PART_NAME[t->part % NPARTS]);
        }
        put(v->info, sizeof v->info, "HEIGHT = VELOCITY");
        break;
    case M_BUBBLES: {
        S4APartView *p = &v->e.part;
        particles_view(p);
        v->box[0] = 6; v->box[1] = CY + 18; v->box[2] = 234; v->box[3] = CB - 10;   /* particles.c X0 Y0 X1 Y1 */
        v->scale_n = SCALES[H.scale].n;
        val[0] = p->world; val[1] = p->type; val[2] = p->octaves - 1;
        s4_fmt(v->title, sizeof v->title, "%d PARTICLES", p->count);
        put(v->info, sizeof v->info, "POSITION = PITCH");
        break;
    }
    case M_MOODS: {
        S4AMoodsView *c = &v->e.moods;
        moods_view(c);
        plain_n(c->roman, sizeof c->roman); plain_n(c->symbol, sizeof c->symbol);
        for (int i = 0; i < c->nprog && i < 16; i++) {   /* as the engine will play it, EXTENSIONS included */
            int root = (H.key + c->step_root[i]) % 12, next = (H.key + c->step_root[(i + 1) % c->nprog]) % 12, bass = PROGS[MC.prog].c[i].bass;
            int q = MC.colour ? quality_color(c->step_q[i], MC.colour, harmony_dominant(root, c->step_q[i])) : c->step_q[i];
            char b[24] = "";
            ChordInfo info;
            bass = bass < 0 ? -1 : (H.key + bass) % 12;
            chord_symbol(root, q, bass, H.key, b);
            put(v->name[i], 16, b);
            chord_analyse(H.key, harmony_major(), root, q, bass, next, &info);
            put(v->degree[i], 12, info.roman);
        }
        for (int i = 0; i < 12; i++) { char b[12] = ""; note_name(i, H.key, b, 0); put(v->name[16 + i], 16, b); }
        val[0] = MC.voicing; val[1] = MC.len; val[2] = MC.bass;
        put(v->title, sizeof v->title, c->has_chord ? FUNCTION_N[c->fn % COUNT(FUNCTION_N)] : "READY");
        put(v->info, sizeof v->info, PROGS[MC.prog].nerd);
        put(v->nickname, sizeof v->nickname, PROGS[MC.prog].normal);
        break;
    }
    case M_TUNES: {
        S4ATunesView *t = &v->e.tunes;
        tunes_view(t);
        val[0] = t->style; val[1] = t->phrase;
        if (t->len) s4_fmt(v->title, sizeof v->title, "%d-BAR PHRASE", t->len / (4 * PPQN));
        else put(v->title, sizeof v->title, "READY");
        if (t->cur_note >= 0) {
            char b[12] = "";
            note_name(t->cur_note, H.key, b, 1);
            put(v->name[0], 16, b);
            s4_fmt(v->info, sizeof v->info, "NOTE %s", v->name[0]);
        }
        break;
    }
    case M_DICE: {
        S4ADiceView *d = &v->e.dice;
        dice_view(d);
        for (int i = 0; i < d->n && i < 32; i++) {
            char b[12] = "";
            note_name(scale_degree_note(H.key, H.scale, d->deg[i], (48 + (d->range <= 1 ? 12 : 0)) / 12), H.key, b, 1);
            put(v->name[i], 16, b);
        }
        val[0] = d->algo; val[1] = d->rate;
        s4_fmt(v->title, sizeof v->title, "%d STEPS", d->n);
        put(v->info, sizeof v->info, "DOTS = VELOCITY");
        break;
    }
    case M_BREAKS:
        breaks_view(&v->e.brk);
        val[0] = v->e.brk.n16 / 16 - 1;
        put(v->title, sizeof v->title, v->e.brk.name);
        put(v->info, sizeof v->info, v->e.brk.credit);
        break;
    }
    for (int i = 0; i < GEN_SETS && m >= 0 && m < NMODES && SETTING[m][i].label; i++) {
        const Setting *s = &SETTING[m][i];
        put(v->set_label[i], sizeof v->set_label[i], s->label);
        put(v->set_value[i], sizeof v->set_value[i], s->name[CLAMP(val[i], 0, s->n - 1)]);
        v->nset = i + 1;
    }
}

/* The FM-1 edits a step while its white key is held. The cursor holds that key; letting it go would
 * switch the step, so it is dropped the way the FM-1 does it too: by turning SELECT away and back. */
static int seq_focus = -1;
static void seq_input(int select, uint32_t btn, uint32_t kdown, uint32_t kup) {
    Input in;
    memset(&in, 0, sizeof in);
    in.master = 4095;
    in.enc[E_SELECT] = (int16_t)select;
    in.btn = btn; in.keys = kdown;
    g_quiet = 1;
    E_STEPS.input(&in, btn, 0, kdown, kup);
    g_quiet = 0;
}
static void seq_goto(int track, int step) {      /* no step held, this track, this page of 16 */
    static S4ASeqView v;
    seq_input(1, 0, 0, 0); seq_input(-1, 0, 0, 0);
    seq_view(&v);
    if (track != v.sel) seq_input(track - v.sel, 0, 0, 0);
    for (int p = v.page; p < step / 16; p++) seq_input(0, BIT(B_OCTUP), 0, 0);
    for (int p = v.page; p > step / 16; p--) seq_input(0, BIT(B_OCTDN), 0, 0);
    seq_focus = -1;
}
static int gc_seq_focused(void) { return seq_focus; }
static void gc_seq_focus(int track, int step) {
    int want = track < 0 || track >= S4AV_TRACKS || step < 0 || step >= S4AV_STEPS ? -1 : track * S4AV_STEPS + step;
    if (want == seq_focus) return;
    if (want < 0) { seq_input(1, 0, 0, 0); seq_input(-1, 0, 0, 0); }
    else { seq_goto(track, step); seq_input(0, 0, BIT(WHITE_KEY[step & 15]), 0); }
    seq_focus = want;
}
static void gc_seq_toggle(int track, int step) {
    if (track < 0 || track >= S4AV_TRACKS || step < 0 || step >= S4AV_STEPS) return;
    uint32_t key = BIT(WHITE_KEY[step & 15]);
    seq_goto(track, step);
    seq_input(0, 0, key, 0);
    seq_input(0, 0, 0, key);
}
static void gc_seq_mute(int track) { seq_toggle_mute(track); }
static int gc_seq_note(int track, int step, int *part) {
    static S4ASeqView v;
    if (track < 0 || track >= S4AV_TRACKS || step < 0 || step >= S4AV_STEPS) return -1;
    seq_view(&v);
    const S4AStepView *s = &v.st[track][step];
    int ch;
    *part = v.tr[track].part;
    if (!s->on) return -1;
    return v.tr[track].type ? out_drum_note(s->note % NDV, &ch) : CLAMP(s->note + v.tr[track].transpose, 0, 127);
}

void engine_view(int m, GenView *v) { pf_lock(); gc_view(m, v); pf_unlock(0); }
void engine_knobs(int m, char l[4][16], char v[4][16], int p[4]) { pf_lock(); gc_knobs(m, l, v, p); pf_unlock(0); }
void engine_turn(int m, int k, int d) { pf_lock(); gc_turn(m, k, d); pf_unlock(0); }
void engine_set_turn(int m, int i, int d) { pf_lock(); gc_set_turn(m, i, d); pf_unlock(0); }
const char *engine_trick_name(int m, int t) { return gc_trick_name(m, t); }
void engine_seq_focus(int t, int s) { pf_lock(); gc_seq_focus(t, s); pf_unlock(0); }
void engine_seq_toggle(int t, int s) { pf_lock(); gc_seq_toggle(t, s); pf_unlock(0); }
void engine_seq_mute(int t) { pf_lock(); gc_seq_mute(t); pf_unlock(0); }
int engine_seq_note(int t, int s, int *part) { int n; pf_lock(); n = gc_seq_note(t, s, part); pf_unlock(0); return n; }
void engine_plain(char *s) { plain(s); }
