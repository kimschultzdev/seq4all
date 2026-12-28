/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * engine_tab: the page of an engine, laid out and played as daw4all's GEN tab. The head is on top; under it KNOBS (four
 * parameters, one per stick direction), the PICTURE (the engine itself) and TRICKS (eight switches) stand side by side.
 * A enters the picture and B leaves it. Inside, STEP SEQUENCER edits its steps and the others the settings that have no
 * knob, and A plays: a particle, a chord, a new motif, new dice, a slice of the break. */
#include "kit.h"
#include "engine_view.h"

enum { ER_HEAD, ER_KNOBS, ER_TRICKS, ER_PICTURE };
typedef struct { int row, col, in, box, step, trk, at; } EState;
static EState es[NTABS];
static int et = TAB_STEPS;
#define ES (es[et])
#include "stage.inc"

static int key_down = -1, key_mode;                    /* the engine key A holds */
static int hear_part = -1, hear_note;
static uint32_t hear_until;

static int inside(void) { return ES.in && tab_on(et); }
int eng_inside(void) { return inside(); }
/* the sequencer's own step cursor follows ours, and lets go when we are somewhere else */
static void follow(void)
{
    int in = tabs_current() == et && inside() && tab_mode(et) == M_STEPS;
    engine_seq_focus(in ? ES.trk : -1, in ? ES.step : -1);
}
static void key(int mode, int k, int down)
{
    Input in;
    memset(&in, 0, sizeof in);
    in.master = 4095;
    for (int i = 0; i < NKEYS; i++) in.vel[i] = 100;
    if (down) in.keys = BIT(k);
    shell_feed(mode, &in, 0, 0, down ? BIT(k) : 0, down ? 0 : BIT(k));
}
static void key_release(void)
{
    if (key_down >= 0) key(key_mode, key_down, 0);
    key_down = -1;
}
static void hear_off(void)
{
    if (hear_part >= 0) out_live_off(hear_part, hear_note);
    hear_part = -1;
}
/* stopped: hear the step that changed. Playing: the sequencer does it */
static void hear_step(void)
{
    static GenView v;
    if (T.running) return;
    engine_view(M_STEPS, &v);
    const S4AStepView *s = &v.e.seq.st[ES.trk][ES.step];
    const S4ATrackView *t = &v.e.seq.tr[ES.trk];
    if (!s->on) return;
    hear_off();
    if (t->type) { out_live_drum(s->note % NDV, s->vel); return; }
    hear_part = t->part;
    hear_note = CLAMP(s->note + t->transpose, 0, 127);
    hear_until = r36_ms() + 220;
    out_set_oct(tab_octave(et) * 12);
    out_live_on(hear_part, hear_note, s->vel);
    out_set_oct(0);
}
void eng_enter(int t) { if (tab_mode(t) >= 0) et = t; }
void eng_leave(void) { key_release(); hear_off(); ES.in = 0; engine_seq_focus(-1, -1); }

/* how many places L2 / R2 step through inside the picture */
static int places(int m)
{
    if (m == M_BUBBLES || m == M_BREAKS) return 16;
    if (m == M_MOODS) return PROGS[MC.prog].n;
    return 0;
}
static void steps_action(int a)
{
    static GenView v;
    int d = a == ACT_RIGHT || a == ACT_UP || a == ACT_PLUS ? 1 : -1;
    if (ui_ok_held() && (a == ACT_UP || a == ACT_DOWN)) { engine_turn(M_STEPS, 0, d); hear_step(); return; }
    if (ui_ok_held() && (a == ACT_LEFT || a == ACT_RIGHT)) { engine_turn(M_STEPS, 1, d); return; }
    engine_view(M_STEPS, &v);
    const S4ATrackView *tr = v.e.seq.tr;
    switch (a) {
    case ACT_UP: ES.trk--; break;
    case ACT_DOWN: ES.trk++; break;
    case ACT_LEFT: case ACT_RIGHT: ES.step += d; break;
    case ACT_MINUS: case ACT_PLUS: {
        int len = tr[ES.trk].len, to = ES.step + d * 16;
        if (to >= 0 && to / 16 * 16 < len) ES.step = to;
        else if (d > 0 && len <= 16) toast("ONE PAGE", "LENGTH (B, then the left stick sideways) adds steps");
        break;
    }
    case ACT_OK: engine_seq_toggle(ES.trk, ES.step); hear_step(); break;
    case ACT_ALT: engine_seq_mute(ES.trk); toast(v.name[ES.trk], tr[ES.trk].mute ? "plays" : "muted"); break;
    default: break;
    }
    ES.trk = CLAMP(ES.trk, 0, S4AV_TRACKS - 1);
    ES.step = CLAMP(ES.step, 0, CLAMP((int)tr[ES.trk].len, 1, S4AV_STEPS) - 1);
}
static void play_place(int m)
{
    switch (m) {
    case M_BUBBLES: case M_BREAKS: key(m, WHITE_KEY[ES.at & 15], 1); key(m, WHITE_KEY[ES.at & 15], 0); break;
    case M_MOODS:
        if (ES.at > 7) { toast("ONLY THE FIRST 8", "chords can be played by hand"); break; }
        key_release();
        key_mode = m;
        key_down = WHITE_KEY[8 + ES.at];
        key(m, key_down, 1);
        break;
    case M_TUNES: shell_trick(m, TR_EDIT); break;
    case M_DICE: shell_trick(m, TR_FX); break;
    default: break;
    }
}
static void picture_action(int m, int a)
{
    static GenView v;
    if (a == ACT_BACK) { key_release(); ES.in = 0; return; }
    if (m == M_STEPS) { steps_action(a); return; }
    if (a == ACT_OK) { play_place(m); return; }
    engine_view(m, &v);
    if (a == ACT_LEFT) ES.box--;
    if (a == ACT_RIGHT) ES.box++;
    ES.box = CLAMP(ES.box, 0, v.nset > 0 ? v.nset - 1 : 0);
    if (a == ACT_UP || a == ACT_DOWN) engine_set_turn(m, ES.box, a == ACT_UP ? 1 : -1);
    int n = places(m);
    if (n && (a == ACT_MINUS || a == ACT_PLUS)) ES.at = (ES.at + (a == ACT_PLUS ? 1 : n - 1)) % n;
}
static void picture_enter(int m)
{
    ES.row = ER_PICTURE;
    ES.col = 0;
    ES.in = 1;
    ES.box = 0;
    if (places(m) && ES.at >= places(m)) ES.at = 0;
    if (m == M_STEPS) steps_action(ACT_NONE);           /* the cursor inside the track, whatever its length is now */
}
static void turn(int k, int d)                          /* a stick, a dragged dial, L2 / R2: the knob shown at k */
{
    int m = tab_mode(et);
    if (m < 0 || !tab_on(et)) return;
    if (ES.row == ER_TRICKS) { shell_trick_param(m, ES.col, k, d); return; }
    engine_turn(m, k, d);
}
static void act(int a)
{
    int m = tab_mode(et), row = CLAMP(ES.row, 0, ER_PICTURE), ncol = row == ER_KNOBS ? 4 : row == ER_TRICKS ? 8 : 1;
    int col = CLAMP(ES.col, 0, ncol - 1);
    if (m < 0) return;
    if (a == ACT_KNOB_PAGE) { engine_turn(m, 6, 1); return; }
    if (a == ACT_SOLO) {
        static GenView v;
        engine_view(m, &v);
        int t = inside() ? ES.trk : v.e.seq.sel & 7;
        pf_lock(); seq_toggle_solo(t); pf_unlock(0);
        toast(v.name[t], v.e.seq.tr[t].solo ? "solo off" : "solo");
        return;
    }
    if (a == ACT_ERASE) { if (m == M_BUBBLES) { particles_clear(); toast("CLEARED", "the box is empty"); } return; }
    if (inside()) { picture_action(m, a); return; }
    if (ui_ok_held() && row == ER_KNOBS && (a == ACT_LEFT || a == ACT_RIGHT || a == ACT_UP || a == ACT_DOWN)) {
        turn(col, a == ACT_RIGHT || a == ACT_UP ? 1 : -1);
        return;
    }
    switch (a) {
    case ACT_UP:                                        /* KNOBS and TRICKS are columns */
        if (col > 0) ES.col = col - 1;
        else { ES.row = ER_HEAD; ES.col = 0; }
        break;
    case ACT_DOWN:
        if (row == ER_HEAD) { ES.row = ER_PICTURE; ES.col = 0; }
        else ES.col = CLAMP(col + 1, 0, ncol - 1);
        break;
    case ACT_LEFT: case ACT_RIGHT: {
        static const int ORDER[3] = {ER_KNOBS, ER_PICTURE, ER_TRICKS};
        int d = a == ACT_RIGHT ? 1 : -1, at;
        if (row == ER_HEAD) { tab_channel_step(d); break; }
        at = CLAMP((row == ER_KNOBS ? 0 : row == ER_PICTURE ? 1 : 2) + d, 0, 2);
        if (ORDER[at] != row) { ES.row = ORDER[at]; ES.col = 0; }
        break;
    }
    case ACT_OK:
        if (row == ER_HEAD) tab_toggle(et);
        else if (row == ER_TRICKS) shell_trick(m, col);
        else if (row == ER_PICTURE) picture_enter(m);
        else toast("KNOBS", "the sticks turn all four; hold A + LEFT / RIGHT turns this one");
        break;
    case ACT_MINUS: case ACT_PLUS:
        if (row != ER_KNOBS && row != ER_TRICKS) { ES.row = ER_KNOBS; ES.col = col = 0; }
        turn(row == ER_TRICKS ? 0 : col, a == ACT_PLUS ? 1 : -1);
        break;
    case ACT_MENU: if (m != M_STEPS) shell_capture(ENG[m]->src, m == M_BREAKS); break;
    default: break;
    }
}
void eng_action(int a) { follow(); act(a); follow(); ui_mark_dirty(); }
void eng_release_ok(void) { key_release(); ui_mark_dirty(); }
/* A plays at once in these pictures; everywhere else it acts when it is let go, so it can also be held */
int eng_ok_now(void) { return inside() && tab_mode(et) != M_STEPS; }

void eng_frame(uint32_t dt, const float ax[4])
{
    int m = tab_mode(et), any = 0;
    if (hear_part >= 0 && (int32_t)(r36_ms() - hear_until) >= 0) hear_off();
    if (m < 0 || !tab_on(et)) return;
    follow();
    if (ui_layer() == LY_EDIT) {                        /* SELECT + left stick: wind */
        if (m == M_BUBBLES && fabsf(ax[0]) > 0.05f) { particles_wind(ax[0] * 0.10f, 0.0f); ui_mark_dirty(); }
        return;
    }
    if (ui_layer() != LY_PLAIN) return;
    for (int i = 0; i < 4; i++) {
        int n = axis_turn(i, ax[i], dt);
        if (!n) continue;
        turn(i, n);
        any = 1;
        if (m == M_STEPS && inside()) { ui_cancel_ok(); if (i == 0) hear_step(); }
    }
    if (any) ui_mark_dirty();
}
void eng_knob(int k, int d) { turn(k, d); ui_mark_dirty(); }

/* what SELECT + button does here, for the panel and the test; the names ui.c does not know */
const char *eng_place_name(void)
{
    static char b[24];
    switch (tab_mode(et)) {
    case M_BUBBLES: return "drop one";
    case M_MOODS: return "play chord";
    case M_TUNES: return "new motif";
    case M_DICE: return "reroll";
    case M_BREAKS: snprintf(b, sizeof b, "slice %d", (ES.at & 15) + 1); return b;
    default: return "step";
    }
}
void eng_hints(void)
{
    int m = tab_mode(et);
    if (inside() && m == M_STEPS) {
        ui_hint("A", "step"); ui_hint("B", "done"); ui_hint("X", "mute"); ui_hint("L2 R2", "16 steps"); ui_hint("hold A", "note / velocity");
    } else if (inside()) {
        ui_hint("A", eng_place_name());
        if (places(m)) ui_hint("L2 R2", m == M_MOODS ? "chord" : m == M_BREAKS ? "slice" : "where");
        ui_hint("<>", "setting"); ui_hint("UP DOWN", "change"); ui_hint("B", "done");
    } else if (ES.row == ER_HEAD) {
        ui_hint("A", "on / off");
        if (tab_part(et) >= 0) ui_hint("<>", "MIDI channel");
    } else if (ES.row == ER_KNOBS) { ui_hint("hold A", "turn"); ui_hint("L2 R2", "turn"); }
    else if (ES.row == ER_TRICKS) { ui_hint("A", "trick"); ui_hint("STICKS", "shape it"); }
    else ui_hint("A", "edit");
    if (!inside() && m != M_STEPS) ui_hint("Y", "to STEPS");
}

/* ------------------------------------------------------------------------------------------------- picture --- */
void knob_card(Rect a, int axis, const char *lab, const char *val, const char *name, int pct, Col c, int foc)
{
    int u = g_lay.u;
    rbox(a.x, a.y, a.w, a.h, 5, foc ? PANEL2 : PANEL);
    if (foc) frame(a.x, a.y, a.w, a.h, 2, ACCENT);
    text_fit(F_BOLD, S_SM, a.x + 6, a.y + 5, a.w - u * 3 / 2, foc ? TEXT : DIM, lab);
    axis_tag(a.x + a.w - u * 3 / 4, a.y + 5, axis, DIM);
    int top = a.y + 5 + text_h(S_SM) + 4, bot = a.y + a.h - text_h(S_MD) - 8;
    float r = (a.w - u < bot - top ? a.w - u : bot - top) * 0.5f, cx = a.x + a.w / 2.f;
    float cy = top + (bot - top) / 2.f + (name[0] ? 0 : r * 0.12f);
    if (r > 8) {
        arc(cx, cy, r, 6, -2.3f, 2.3f, LINE2);
        if (pct > 0) arc(cx, cy, r, 6, -2.3f, -2.3f + 4.6f * CLAMP(pct, 0, 100) / 100, c);
    }
    if (!name[0]) { text_mid(S_MD, R(a.x, bot, a.w, a.y + a.h - bot), TEXT, val); return; }
    int low = a.y + a.h - text_h(S_SM) - 4, vy = low - text_h(S_MD) + 1;
    text_mid(S_MD, R(a.x, vy, a.w, text_h(S_MD)), TEXT, val);
    if (text_w(F_SEMI, S_SM, name) <= a.w - 8) text_c(F_SEMI, S_SM, cx, low, DIM, name);
    else text_fit(F_SEMI, S_SM, a.x + 4, low, a.w - 8, DIM, name);
}
/* the marks only this app has: where A drops a particle, which chord A plays; and what a mouse can hit */
static void marks(int m, const GenView *v, Rect a, Col c)
{
    int u = g_lay.u;
    if (m == M_STEPS) {
        int lw = u * 7 / 2, gx = a.x + lw, gw = a.w - lw - u / 2, top = a.y + u * 2, rh = (a.h - u * 5 / 2) / 8, cw = gw / 16;
        int from = inside() ? ES.step / 16 * 16 : 0;
        for (int i = 0; i < S4AV_TRACKS; i++) {
            const S4ASeqView *q = &v->e.seq;
            int pos = q->play_live[i] ? q->play_pos[i] : -1, first = inside() ? from : pos >= 16 ? pos / 16 * 16 : 0;
            if (q->tr[i].solo) text_r(F_BOLD, S_SM, gx - 4, vcen(S_SM, top + i * rh, rh - 2), SOLOC, "S");
            for (int k = 0; k < 16; k++) ui_hot(R(gx + k * cw, top + i * rh, cw, rh), HOT_STEP, i, first + k);
        }
    } else if (m == M_BUBBLES) {
        Rect b = R(a.x + u / 2, a.y + u * 2, a.w - u, a.y + a.h - a.y - u * 2 - u - u / 2);
        ui_hot(b, HOT_PLACE, b.x, b.w);
        if (inside()) {
            float x = b.x + (ES.at + 0.5f) * b.w / 16;
            vline((int)x, b.y, b.h, alpha(TEXT, 60));
            tri(x - u * 0.45f, b.y, x + u * 0.45f, b.y, x, b.y + u * 0.6f, ACCENT);
        }
    } else if (m == M_MOODS) {
        int np = v->e.moods.nprog > 16 ? 16 : v->e.moods.nprog, cols = np > 5 ? (np + 1) / 2 : np ? np : 1, rows = np > 5 ? 2 : 1;
        int card = rows == 2 ? u * 9 / 5 : u * 9 / 4, y0 = a.y + a.h - card * rows - u / 2, cw = (a.w - u) / cols;
        for (int i = 0; i < np; i++) {
            Rect k = R(a.x + u / 2 + i % cols * cw + 2, y0 + i / cols * card, cw - 4, card - 3);
            if (inside() && i == ES.at) frame(k.x - 1, k.y - 1, k.w + 2, k.h + 2, 2, ACCENT);
            ui_hot(k, HOT_CHORD, i, 0);
        }
    }
    (void)c;
}
void eng_draw(Rect b, int t)
{
    static GenView v;
    int m = tab_mode(t), u = g_lay.u, p = g_lay.pad, x0 = b.x + p, w = b.w - 2 * p, on = tab_on(t), y;
    char s[64], lab[4][16], val[4][16];
    int pct[4];
    et = t;
    if (!on) { ES.row = ER_HEAD; ES.in = 0; }
    if (tab_part(t) < 0) snprintf(s, sizeof s, "8 TRACKS   \xC2\xB7   %s   \xC2\xB7   OCT %+d", tab_state(t), tab_octave(t));
    else if (m == M_BREAKS) snprintf(s, sizeof s, "CH %d   \xC2\xB7   %s", tab_channel(t), tab_state(t));
    else snprintf(s, sizeof s, "CH %d   \xC2\xB7   %s   \xC2\xB7   OCT %+d", tab_channel(t), tab_state(t), tab_octave(t));
    y = page_head(t, b.y + p, ES.row == ER_HEAD, m == M_STEPS ? "STEP SEQUENCER" : tab_name(t), s);
    engine_view(m, &v);
    engine_knobs(m, lab, val, pct);
    Col c = tab_accent(t);
    int cw = u * 6, h = b.y + b.h - p - y, kh = (h - 3 * p) / 4, th = (h - 7 * p) / 8;
    const TrickDef *td = ES.row == ER_TRICKS ? &ENG[m]->tricks[CLAMP(ES.col, 0, 7)] : 0;
    int shapes = 0;
    if (td) for (int k = 0; k < 4; k++) shapes += td->pn[k][1] != 0;
    for (int k = 0; k < 4; k++) {
        Rect a = R(x0, y + k * (kh + p), cw, kh);
        if (shapes) {                                   /* on a trick, the dials are the trick's own */
            const char *n = td->pn[k][1];
            int q = ENG[m]->ts[ES.col].p[k], lo = td->lo[k], hi = td->hi[k];
            if (!n) { rbox(a.x, a.y, a.w, a.h, 5, PANEL); continue; }
            snprintf(s, sizeof s, "%d", q);
            knob_card(a, k, n, s, "", hi > lo ? (q - lo) * 100 / (hi - lo) : 0, ACCENT, 0);
        } else {
            int nick = k == 0 && v.nickname[0];
            knob_card(a, k, lab[k], nick ? v.info : val[k], nick ? v.nickname : "", pct[k], c, ES.row == ER_KNOBS && ES.col == k);
        }
        ui_hot(a, HOT_KNOB, k, 0);
    }
    for (int k = 0; k < 8; k++) {
        Rect a = R(x0 + w - cw, y + k * (th + p), cw, th);
        int lit = shell_trick_on(m, k), foc = ES.row == ER_TRICKS && ES.col == k;
        rbox(a.x, a.y, a.w, a.h, 5, lit ? c : foc ? PANEL2 : PANEL);
        if (foc) frame(a.x, a.y, a.w, a.h, 2, ACCENT);
        text_mid(S_SM, a, lit ? BG : foc ? TEXT : DIM, engine_trick_name(m, k));
        ui_hot(a, HOT_ENG, ER_TRICKS, k);
    }
    Rect a = R(x0 + cw + p, y, w - 2 * (cw + p), h);
    rbox(a.x, a.y, a.w, a.h, 6, PANEL);
    if (ES.row == ER_PICTURE) frame(a.x, a.y, a.w, a.h, 2, inside() ? mixc(PANEL, ACCENT, 0.5f) : ACCENT);
    ui_hot(a, HOT_ENG, ER_PICTURE, 0);
    {
        Rect f = a;
        a = stage_settings(&v, a, c, inside());
        int bh = u * 5 / 2, bw = v.nset ? (f.w - u) / v.nset : 0;
        for (int i = 0; i < v.nset; i++) ui_hot(R(f.x + u / 2 + i * bw, f.y + f.h - bh - u / 3, bw, bh), HOT_BOX, i, 0);
    }
    switch (m) {
    case M_STEPS: stage_steps(&v, a, c, inside()); break;
    case M_BUBBLES: stage_particles(&v, a, c); break;
    case M_MOODS: stage_harmony(&v, a, c); break;
    case M_TUNES: stage_melody(&v, a, c); break;
    case M_DICE: stage_aleatoric(&v, a, c); break;
    case M_BREAKS: stage_breakbeat(&v, a, c); break;
    default: break;
    }
    marks(m, &v, a, c);
    if (!on) page_off(t, y, h);
}

/* ------------------------------------------------------------------------------------------ mouse and touch --- */
void eng_hot(int code, int a, int b, int mx, int my)
{
    int m = tab_mode(et);
    (void)my;
    if (m < 0 || !tab_on(et)) return;
    switch (code) {
    case HOT_ENG:
        ES.in = 0;
        ES.row = a;
        ES.col = b;
        if (a == ER_TRICKS) shell_trick(m, b);
        else if (a == ER_PICTURE) picture_enter(m);
        break;
    case HOT_BOX: ES.row = ER_PICTURE; ES.in = 1; ES.box = a; engine_set_turn(m, a, 1); break;
    case HOT_STEP: ES.row = ER_PICTURE; ES.in = 1; ES.trk = a; ES.step = b; follow(); steps_action(ACT_OK); break;
    case HOT_PLACE: ES.row = ER_PICTURE; ES.in = 1; ES.at = CLAMP(b > 0 ? (mx - a) * 16 / b : 0, 0, 15); play_place(m); break;
    case HOT_CHORD: ES.row = ER_PICTURE; ES.in = 1; ES.at = a; play_place(m); break;
    default: break;
    }
    follow();
    ui_mark_dirty();
}
void eng_wheel(int code, int a, int d)
{
    int m = tab_mode(et);
    if (m < 0 || !tab_on(et)) return;
    if (code == HOT_KNOB) turn(a, d);
    if (code == HOT_BOX) engine_set_turn(m, a, d > 0 ? 1 : -1);
    ui_mark_dirty();
}
void eng_state(void)
{
    static GenView v;
    char lab[4][16], val[4][16];
    int pct[4], m = tab_mode(et);
    engine_view(m, &v);
    engine_knobs(m, lab, val, pct);
    printf("|row=%d|col=%d|in=%d|box=%d|at=%d|trk=%d|step=%d|knobs=", ES.row, ES.col, inside(), ES.box, ES.at, ES.trk, ES.step);
    for (int k = 0; k < 4; k++) printf("%s:%s;", lab[k], val[k]);
    printf("|sets=");
    for (int i = 0; i < v.nset; i++) printf("%s:%s;", v.set_label[i], v.set_value[i]);
    printf("|tricks=");
    for (int k = 0; k < 8; k++) printf("%d", shell_trick_on(m, k));
    printf("|shape=");
    for (int k = 0; k < 4; k++) printf("%d,", ENG[m]->ts[CLAMP(ES.col, 0, 7)].p[k]);
    if (m == M_STEPS) {
        const S4AStepView *s = &v.e.seq.st[ES.trk][ES.step];
        uint32_t hash = s4_crc32(v.e.seq.st, sizeof v.e.seq.st);
        printf("|step_on=%d|note=%d|vel=%d|mute=%d|solo=%d|len=%d|hash=%08x", s->on, s->note, s->vel, v.e.seq.tr[ES.trk].mute, v.e.seq.tr[ES.trk].solo,
               v.e.seq.tr[ES.trk].len, (unsigned)hash);
    }
    if (m == M_BUBBLES) {
        int n = 0;
        for (int i = 0; i < v.e.part.n; i++) n += v.e.part.pt[i].alive;
        printf("|alive=%d", n);
    }
}
