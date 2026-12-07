/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * app: the shell. Boot (splash + NORMAL / MUSIC NERD), the hub, the global controls, the trick buttons,
 * the top bar and the knob bar, overlays (toast, control map), projects, LEDs and the band-by-band frame. */
#include "s4a.h"
#include "ui.h"

uint32_t now_ms, frame_no;
int cur_mode = M_BOOT;
uint16_t s4a_band[240 * 24];
Engine *ENG[NMODES] = {&E_STEPS, &E_BUBBLES, &E_MOODS, &E_TUNES, &E_SONG, &E_DICE, &E_BREAKS, 0};
static const char *const SETTINGS_NAME[2] = {"SETTINGS", "SETTINGS"};
static const uint8_t MODE_ICON[NMODES] = {ICON_STEPS, ICON_BUBBLES, ICON_MOODS, ICON_TUNES, ICON_SONG, ICON_DICE, ICON_DRUM, ICON_GEAR};
static const uint16_t MODE_HUE[NMODES] = {205, 175, 270, 330, 15, 45, 100, 220};
static const uint8_t JUMP_BTN[8] = {B_SEQ, B_FX, B_EDIT, B_ARP, B_ENV, B_LFO, B_GLO, B_SEL};   /* HOME + button -> mode */

static uint16_t mode_color(int m) { return hsv565(MODE_HUE[m % NMODES], 200, 245); }
/* the hub and the top bar use short names; in nerd mode the engines' full names (STEP SEQUENCER...) are too wide */
static const char *const NERD_SHORT[NMODES] = {"SEQUENCER", "PARTICLES", "HARMONY", "MELODY", "HARM+MEL", "ALEATORIC", "BREAKBEAT", "SETTINGS"};
static const char *mode_name(int m) { return m == M_SETTINGS ? SETTINGS_NAME[S.nerd] : (S.nerd ? NERD_SHORT[m] : ENG[m]->normal); }
const char *app_mode_name(int m) { return mode_name(m % NMODES); }

/* ------------------------------------------------------------------ small services --- */
static char toast_a[24], toast_b[28];
static uint32_t toast_until;
void toast(const char *a, const char *b)
{
    s4_strncpy(toast_a, a ? a : "", sizeof toast_a - 1);
    s4_strncpy(toast_b, b ? b : "", sizeof toast_b - 1);
    toast_until = now_ms + 1300;
}
void ui_knob_val(KnobBar *kb, int i, const char *label, const char *val, int pct)
{
    kb->label[i] = label;
    s4_strncpy(kb->value[i], val ? val : "", 11);
    kb->value[i][11] = 0;
    kb->pct[i] = (uint8_t)CLAMP(pct, 0, 100);
}
void ui_knob_int(KnobBar *kb, int i, const char *label, int v, int lo, int hi)
{
    char b[12];
    s4_fmt(b, 12, "%d", v);
    ui_knob_val(kb, i, label, b, hi > lo ? (v - lo) * 100 / (hi - lo) : 0);
}
int app_launch_pulses(void)
{
    static const int q[5] = {0, PPQN, PBAR, 2 * PBAR, 4 * PBAR};
    return q[S.launch_q % 5];
}

/* ------------------------------------------------------------------ engines --- */
static uint8_t pending_on[NMODES];
void engine_set_running(int m, int on)
{
    if (m < 0 || m >= NMODES || !ENG[m]) return;
    Engine *e = ENG[m];
    if (on) {
        if (e->running || pending_on[m]) return;
        if (!T.running || app_launch_pulses() == 0) {
            e->running = 1;
            if (T.running && e->start) e->start();
        } else {
            pending_on[m] = 1;                       /* starts on the next launch point */
        }
    } else {
        pending_on[m] = 0;
        if (!e->running) return;
        e->running = 0;
        if (e->stop) e->stop();
    }
}
int app_engine_visible(const Engine *e) { return cur_mode < NMODES && ENG[cur_mode] == e; }

static int queued_project = -1;
void app_pulse(uint32_t p)
{
    int q = app_launch_pulses();
    if (q == 0 || p % (uint32_t)q == 0) {
        for (int m = 0; m < NMODES; m++)
            if (pending_on[m]) {
                pending_on[m] = 0;
                ENG[m]->running = 1;
                if (ENG[m]->start) ENG[m]->start();
            }
        if (queued_project >= 0) {
            int slot = queued_project;
            queued_project = -1;
            if (project_load(slot)) toast("PROJECT", "LOADED");
        }
    }
    for (int m = 0; m < NMODES; m++) {
        Engine *e = ENG[m];
        if (e && e->running && e->pulse) {
            out_src = e->src;
            e->pulse(p);
        }
    }
}
void app_transport(int running)
{
    for (int m = 0; m < NMODES; m++) {
        Engine *e = ENG[m];
        if (!e) continue;
        if (pending_on[m] && running) { pending_on[m] = 0; e->running = 1; }
        if (!e->running) continue;
        if (running && e->start) e->start();
        if (!running && e->stop) e->stop();
    }
}

/* ------------------------------------------------------------------ tricks --- */
static int held_trick = -1;
static int trick_mode = -1;                 /* the page the held trick belongs to */
static int key_mode = -1;                   /* the page the held keys belong to */
static uint32_t swallow_keys;               /* keys held across a page change: their release is the old page's */
static int banner_trick = -1, banner_on;   /* the trick named on screen: while held, and a moment after a tap */
static uint32_t banner_until;
int trick_active(const Engine *e, int t) { return e->ts[t].on; }
int trick_p(const Engine *e, int t, int k) { return e->ts[t].p[k]; }
int app_trick_held(void) { return held_trick; }
static void trick_defaults(Engine *e, int t)
{
    for (int k = 0; k < 4; k++) e->ts[t].p[k] = e->tricks[t].def[k];
}
static void trick_press(Engine *e, int t)
{
    TrickState *s = &e->ts[t];
    s->held = 1;
    s->turned = 0;
    s->was = s->on;
    s->down_ms = now_ms;
    held_trick = t;
    trick_mode = cur_mode;
    banner_trick = t;
    banner_until = 0xFFFFFFFF;
    if (e->tricks[t].kind == TK_LATCH) s->on = 1;
    if (e->trick) e->trick(t, TEV_PRESS);
}
static void trick_release(Engine *e, int t)
{
    TrickState *s = &e->ts[t];
    s->held = 0;
    if (held_trick == t) held_trick = -1;
    if (e->tricks[t].kind == TK_ONESHOT) {
        if (banner_trick == t) { banner_on = 2; banner_until = now_ms + 600; }
        if (e->trick) e->trick(t, TEV_RELEASE);
        return;
    }
    int tap = !s->turned && now_ms - s->down_ms < 350;
    s->on = tap ? !s->was : s->was;
    if (banner_trick == t) { banner_on = s->on; banner_until = tap ? now_ms + 900 : now_ms; }
    if (e->trick) e->trick(t, tap ? TEV_TAP : TEV_RELEASE);
}

/* ------------------------------------------------------------------ keys as a keyboard --- */
static int8_t live_note[NKEYS], live_part[NKEYS];   /* what each key played, so its release matches it */
void app_keys_play(const Input *in, uint32_t kdown, uint32_t kup, int part, int transpose)
{
    for (int k = 0; k < NKEYS; k++) {
        if (kdown & BIT(k)) {
            int v = S.key_vel_fixed ? S.key_vel : in->vel[k];
            live_note[k] = (int8_t)CLAMP(KEY_NOTE0 + k + transpose, 0, 127);
            live_part[k] = (int8_t)part;
            if (part == PART_DRUMS) out_live_drum(k % NDV, v);
            else out_live_on(part, live_note[k], v);
        }
        if ((kup & BIT(k)) && live_part[k] != PART_DRUMS) out_live_off(live_part[k], live_note[k]);
    }
}

/* ------------------------------------------------------------------ projects --- */
#define P_MAGIC 0x53345031u          /* "S4P1" */
#define PROJ_BYTES (3 * 3840)
static int8_t proj_has[NPROJ] = {-1, -1, -1, -1, -1, -1, -1, -1};   /* -1 = not looked yet */
static int project_blob(uint8_t *b, int max)
{
    int n = 0;
    uint32_t magic = P_MAGIC;
    memcpy(b, &magic, 4); n = 8;                    /* magic, length (later) */
    b[n++] = H.key; b[n++] = H.scale;
    memcpy(b + n, &T.bpm10, 2); n += 2;
    b[n++] = T.swing; b[n++] = T.energy;
    for (int m = 0; m < NMODES; m++) {
        Engine *e = ENG[m];
        b[n] = (uint8_t)m;
        int len = e && e->save ? e->save(b + n + 3, max - n - 3 - 4) : 0;
        if (len < 0) len = 0;
        b[n + 1] = (uint8_t)(len & 255);
        b[n + 2] = (uint8_t)(len >> 8);
        n += 3 + len;
    }
    uint32_t total = (uint32_t)n + 4;
    memcpy(b + 4, &total, 4);
    uint32_t c = s4_crc32(b, n);
    memcpy(b + n, &c, 4);
    return n + 4;
}
int project_save(int slot)
{
    uint8_t *b = (uint8_t *)s4a_band;
    int n = project_blob(b, PROJ_BYTES);
    for (int k = 0; k < PROJ_OBJS; k++) {
        int off = k * 3840, len = MIN(3840, n - off);
        if (len <= 0) { pf_store_save(OBJ_PROJ0 + slot * PROJ_OBJS + k, b, 0); continue; }
        if (pf_store_save(OBJ_PROJ0 + slot * PROJ_OBJS + k, b + off, len) != 0) { proj_has[slot] = -1; return 0; }
    }
    proj_has[slot] = 1;
    return 1;
}
static int project_read(int slot, uint8_t *b)
{
    int n = 0;
    for (int k = 0; k < PROJ_OBJS; k++) {
        int r = pf_store_load(OBJ_PROJ0 + slot * PROJ_OBJS + k, b + k * 3840, 3840);
        if (r <= 0) break;
        n = k * 3840 + r;
        if (r < 3840) break;
    }
    uint32_t magic, total, c;
    if (n < 16) return 0;
    memcpy(&magic, b, 4);
    memcpy(&total, b + 4, 4);
    if (magic != P_MAGIC || total > (uint32_t)n || total < 16) return 0;
    memcpy(&c, b + total - 4, 4);
    return s4_crc32(b, (int)total - 4) == c ? (int)total : 0;
}
int project_exists(int slot)
{
    if (proj_has[slot] < 0) {
        uint32_t magic = 0;
        uint8_t b[8];
        proj_has[slot] = (int8_t)(pf_store_load(OBJ_PROJ0 + slot * PROJ_OBJS, b, 8) >= 8 && (memcpy(&magic, b, 4), magic == P_MAGIC));
    }
    return proj_has[slot];
}

/* REC in a generator: its last bars become a STEPS track (drums: four tracks) */
void capture_to_steps(int src, int drums)
{
    static CapEv ev[256];
    uint32_t now = clock_now(), bar0 = now / PBAR * PBAR;
    int bars = S.capture_bars ? S.capture_bars : 2;
    uint32_t span = (uint32_t)bars * PBAR, from, to = bar0;
    if (!T.running) { toast(NN("PRESS PLAY FIRST", "TRANSPORT STOPPED"), NN("then REC grabs the last bars", "capture needs a run")); return; }
    if (bar0 < span) { from = 0; to = bar0 ? bar0 : now; }  /* early in the run: what there is */
    else from = bar0 - span;
    int n = capture_collect(from, to, src, ev, COUNT(ev)), k = 0;
    for (int i = 0; i < n; i++) if (ev[i].drum == drums) ev[k++] = ev[i];
    if (!k) { toast(NN("NOTHING YET", "NOTHING CAPTURED"), NN("let it play a bar", "no events in range")); return; }
    int tr = seq_capture(ev, k, from, bars, drums);
    char b[28];
    if (drums) s4_fmt(b, 28, NN("into tracks 1-4", "tracks 1-4, %d bars"), bars);
    else s4_fmt(b, 28, NN("into track %d", "track %d, %d bars"), tr + 1, bars);
    toast(NN("SAVED TO STEPS", "CAPTURED"), b);
}
int project_load(int slot)
{
    uint8_t *b = (uint8_t *)s4a_band;
    int total = project_read(slot, b);
    if (!total) return 0;
    int n = 8;
    H.key = b[n++] % 12;
    H.scale = b[n++] % NSCALES;
    uint16_t bpm;
    memcpy(&bpm, b + n, 2); n += 2;
    clock_set_bpm10(bpm);
    T.swing = (uint8_t)CLAMP(b[n], 50, 75); n++;
    T.energy = (uint8_t)CLAMP(b[n], 25, 150); n++;
    harmony_default_chord();
    while (n + 3 <= total - 4) {
        int m = b[n], len = b[n + 1] | (b[n + 2] << 8);
        n += 3;
        if (n + len > total - 4) break;
        if (m < NMODES && ENG[m] && ENG[m]->load) ENG[m]->load(b + n, len);
        n += len;
    }
    return 1;
}

/* ------------------------------------------------------------------ input --- */
static Input prev_in;
static int boot_choice, hub_sel, save_sel, back_mode = M_STEPS;
static uint32_t boot_ms, play_down_ms, home_down_ms, save_down_ms;
static uint8_t play_combo, home_combo, save_combo;
static uint16_t master_last = 0xFFFF;
static uint32_t ui_dirty = 1;

static void go_mode(int m)
{
    banner_trick = -1;
    if (m == M_SETTINGS) { settings_page_open(); cur_mode = M_SETTINGS; return; }
    if (m < 0 || m >= NMODES) return;
    if (S.stop_others)
        for (int k = 0; k < NMODES; k++)
            if (k != m && ENG[k] && !(m == M_SONG && (k == M_MOODS || k == M_TUNES))) engine_set_running(k, 0);
    if (m == M_SONG) { engine_set_running(M_MOODS, 0); engine_set_running(M_TUNES, 0); }
    if (m == M_MOODS || m == M_TUNES) engine_set_running(M_SONG, 0);
    engine_set_running(m, 1);
    cur_mode = m;
    back_mode = m;
    banner_trick = -1;
}

static void master_knob(uint16_t v)
{
    int x = v * 128 / 4096;
    if (master_last != 0xFFFF && x == master_last) return;
    int first = master_last == 0xFFFF;
    master_last = (uint16_t)x;
    if (first) return;                               /* don't jump the synth at boot */
    if (S.master_fn == MASTER_CC) {
        PartCfg *c = &S.part[S.master_part];
        if (!c->mute) pf_midi(c->ports, (uint8_t)(0xB0 | c->ch), S.master_cc, (uint8_t)CLAMP(x, 0, 127));
    } else if (S.master_fn == MASTER_ENERGY) {
        T.energy = (uint8_t)(25 + x * 125 / 127);
    }
}

static void boot_input(const Input *in, uint32_t pressed, uint32_t kdown)
{
    if (now_ms - boot_ms < 900) return;
    int d = 0;
    for (int i = 0; i < NENC; i++) d += in->enc[i];
    if (d > 0) boot_choice = 1;
    if (d < 0) boot_choice = 0;
    for (int k = 0; k < NKEYS; k++)
        if (kdown & BIT(k)) { boot_choice = k >= 13; pressed |= BIT(B_PLAY); }
    if (pressed & BIT(B_OCTDN)) boot_choice = 0;
    if (pressed & BIT(B_OCTUP)) boot_choice = 1;
    if (pressed & (BIT(B_PLAY) | BIT(B_HOME) | BIT(B_SEL) | BIT(B_REC))) {
        if (S.nerd != boot_choice) { S.nerd = (uint8_t)boot_choice; settings_touch(); }
        cur_mode = M_HUB;
        play_combo = home_combo = save_combo = 1;    /* the release of this press belongs to the chooser */
        toast(S.nerd ? "MUSIC NERD" : "NORMAL", S.nerd ? "names from the books" : "feelings, no jargon");
    }
}

static void hub_input(const Input *in, uint32_t pressed, uint32_t kdown)
{
    int d = in->enc[E_SELECT] + in->enc[E_K1] + in->enc[E_ALGO];
    if (d) enc_wrap(&hub_sel, d, NMODES);
    for (int k = 0; k < NKEYS; k++) {
        if (!(kdown & BIT(k))) continue;
        int w = white_index(k), b = black_index(k);
        if (w >= 0 && w < NMODES) { hub_sel = w; go_mode(w); return; }
        if (b >= 0 && b < NMODES - 1) engine_set_running(b, !(ENG[b]->running || pending_on[b]));
    }
    if (pressed & BIT(B_SEL)) {
        if (hub_sel < M_SETTINGS) engine_set_running(hub_sel, !(ENG[hub_sel]->running || pending_on[hub_sel]));
    }
    if (pressed & (BIT(B_REC) | BIT(B_SEQ))) go_mode(hub_sel);
    if (in->enc[E_PRESET]) { int t = S.theme; enc_wrap(&t, in->enc[E_PRESET], NTHEMES); S.theme = (uint8_t)t; theme_set(t); settings_touch(); }
}

static void save_input(const Input *in, uint32_t pressed, uint32_t kdown)
{
    int d = in->enc[E_SELECT] + in->enc[E_K1];
    if (d) enc_wrap(&save_sel, d, NPROJ);
    for (int k = 0; k < NKEYS; k++) {
        int w = white_index(k);
        if ((kdown & BIT(k)) && w >= 0 && w < NPROJ) save_sel = w;
    }
    if (pressed & BIT(B_SAVE)) toast(project_save(save_sel) ? "SAVED" : "SAVE FAILED", "");
    if (pressed & BIT(B_REC)) {
        if (!project_exists(save_sel)) toast("EMPTY SLOT", "");
        else if (T.running && app_launch_pulses()) { queued_project = save_sel; toast("LOADING", "AT THE NEXT LAUNCH"); }
        else toast(project_load(save_sel) ? "LOADED" : "LOAD FAILED", "");
    }
}

static void handle_input(const Input *in)
{
    uint32_t pressed = in->btn & ~prev_in.btn, released = ~in->btn & prev_in.btn;
    uint32_t kdown = in->keys & ~prev_in.keys, kup = ~in->keys & prev_in.keys & ~swallow_keys;
    swallow_keys &= in->keys;
    int turned = 0;
    for (int i = 0; i < NENC; i++) turned |= in->enc[i] != 0;
    if (pressed || released || kdown || kup || turned) ui_dirty = 1;
    if (in->master != prev_in.master) master_knob(in->master);

    if (cur_mode == M_BOOT) { boot_input(in, pressed, kdown); prev_in = *in; return; }

    /* keys held while their page was left: the old page hears them released now, so no note is left hanging */
    if (cur_mode != key_mode) {
        uint32_t held = prev_in.keys & ~swallow_keys;
        if (held && key_mode >= 0 && key_mode < NMODES && ENG[key_mode] && ENG[key_mode]->input) {
            Input z = *in;
            memset(z.enc, 0, sizeof z.enc);
            z.keys = 0;
            ENG[key_mode]->input(&z, 0, 0, 0, held);
        }
        swallow_keys |= held;
        kup &= ~held;
        key_mode = cur_mode;
    }
    /* releases go to the page first, whatever else is held (HOME, SAVE, panic): a lost release is a hanging note */
    if (kup && cur_mode < NMODES && ENG[cur_mode] && ENG[cur_mode]->input) {
        Input z = *in;
        memset(z.enc, 0, sizeof z.enc);
        ENG[cur_mode]->input(&z, 0, 0, 0, kup);
        kup = 0;
    }
    /* a trick held while its page was left (HOME, SAVE...): let it go there, as a hold ends (momentary) */
    if (held_trick >= 0 && cur_mode != trick_mode) {
        int t = held_trick;
        if (trick_mode >= 0 && trick_mode < NMODES && ENG[trick_mode]) {
            ENG[trick_mode]->ts[t].turned = 1;
            trick_release(ENG[trick_mode], t);
        }
        held_trick = -1;
        released &= ~BIT(TRICK_BTN[t]);
    }

    /* panic: both octave buttons */
    if ((pressed & (BIT(B_OCTDN) | BIT(B_OCTUP))) && (in->btn & BIT(B_OCTDN)) && (in->btn & BIT(B_OCTUP))) {
        panic();
        toast("ALL NOTES OFF", NN("phew", "PANIC"));
        prev_in = *in;
        return;
    }

    Input mine = *in;                                /* what the page gets */
    /* PLAY: tap = start/stop on release (so PLAY + knob can set the tempo first); + knobs: tempo swing launch energy */
    if (pressed & BIT(B_PLAY)) { play_down_ms = now_ms; play_combo = 0; }
    if (in->btn & BIT(B_PLAY)) {
        if (in->enc[E_K1] || in->enc[E_SELECT]) { clock_set_bpm10(T.bpm10 + enc_accel(in->enc[E_K1] + in->enc[E_SELECT]) * 10); play_combo = 1; }
        if (in->enc[E_K2]) { int s = T.swing; enc_add(&s, in->enc[E_K2], 50, 75); T.swing = (uint8_t)s; play_combo = 1; }
        if (in->enc[E_K3]) { int q = S.launch_q; enc_add(&q, in->enc[E_K3], 0, 4); S.launch_q = (uint8_t)q; settings_touch(); play_combo = 1; }
        if (in->enc[E_K4]) { int e = T.energy; enc_add(&e, in->enc[E_K4] * 5, 25, 150); T.energy = (uint8_t)e; play_combo = 1; }
        if (pressed & BIT(B_REC)) { clock_tap(); play_combo = 1; }
        memset(mine.enc, 0, sizeof mine.enc);
        pressed &= ~BIT(B_REC);
    }
    if (released & BIT(B_PLAY)) { if (!play_combo) clock_toggle(); }

    /* HOME: tap = hub, hold = control map, + white key / trick button = jump */
    if (pressed & BIT(B_HOME)) { home_down_ms = now_ms; home_combo = 0; }
    if (in->btn & BIT(B_HOME)) {
        for (int k = 0; k < NKEYS; k++) {
            int w = white_index(k);
            if ((kdown & BIT(k)) && w >= 0 && w < NMODES) { go_mode(w); home_combo = 1; }
        }
        for (int j = 0; j < 8; j++)
            if (pressed & BIT(JUMP_BTN[j])) { go_mode(j); home_combo = 1; }
        prev_in = *in;
        return;
    }
    if (released & BIT(B_HOME)) {
        if (!home_combo && now_ms - home_down_ms < 400) cur_mode = cur_mode == M_HUB ? back_mode : M_HUB;
        prev_in = *in;
        return;
    }

    /* SAVE: tap = projects page; hold + white key = queue that project */
    if (pressed & BIT(B_SAVE)) { save_down_ms = now_ms; save_combo = 0; }
    if ((in->btn & BIT(B_SAVE)) && cur_mode != M_SAVE && held_trick < 0) {
        for (int k = 0; k < NKEYS; k++) {
            int w = white_index(k);
            if ((kdown & BIT(k)) && w >= 0 && w < NPROJ) {
                save_combo = 1;
                if (!project_exists(w)) toast("EMPTY SLOT", "");
                else if (T.running && app_launch_pulses()) { queued_project = w; toast("QUEUED", "PROJECT"); }
                else toast(project_load(w) ? "LOADED" : "LOAD FAILED", "");
            }
        }
        prev_in = *in;
        return;
    }
    if ((released & BIT(B_SAVE)) && held_trick < 0 && cur_mode != M_SAVE) {
        if (!save_combo) { save_sel = 0; cur_mode = M_SAVE; }
        prev_in = *in;
        return;
    }

    switch (cur_mode) {
    case M_HUB: hub_input(&mine, pressed, kdown); break;
    case M_SAVE: save_input(&mine, pressed, kdown); break;
    case M_SETTINGS: settings_page_input(&mine, pressed, kdown); break;
    default: {
        Engine *e = ENG[cur_mode];
        /* trick buttons */
        for (int t = 0; t < NTRICK; t++) {
            if (pressed & BIT(TRICK_BTN[t])) trick_press(e, t);
            if (released & BIT(TRICK_BTN[t])) trick_release(e, t);
        }
        if (held_trick >= 0) {
            TrickState *s = &e->ts[held_trick];
            const TrickDef *d = &e->tricks[held_trick];
            for (int k = 0; k < 4; k++) {
                int dk = mine.enc[E_K1 + k];
                if (!dk) continue;
                int v = s->p[k];
                enc_add(&v, dk, d->lo[k], d->hi[k]);
                s->p[k] = (int8_t)v;
                s->turned = 1;
                if (e->trick) e->trick(held_trick, TEV_PARAM);
            }
            if (pressed & BIT(B_REC)) { trick_defaults(e, held_trick); s->turned = 1; if (e->trick) e->trick(held_trick, TEV_RESET); }
            if (pressed & BIT(B_SAVE)) { s->turned = 1; if (e->trick) e->trick(held_trick, TEV_COMMIT); }
            for (int k = 0; k < 4; k++) mine.enc[E_K1 + k] = 0;
            pressed &= ~(BIT(B_REC) | BIT(B_SAVE));
        }
        uint32_t tb = 0;
        for (int t = 0; t < NTRICK; t++) tb |= BIT(TRICK_BTN[t]);
        if (e->input) e->input(&mine, pressed & ~tb, released & ~tb, kdown, kup);
        break;
    }
    }
    prev_in = *in;
}

/* ------------------------------------------------------------------ widgets --- */
uint16_t ui_ink(void) { return TH->text; }
uint16_t ui_ink_dim(void) { return TH->dim; }
void ui_panel_tint(int x, int y, int w, int h, uint16_t tint, int a) { gfx_glass(x, y, w, h, 7, tint, a); }
void ui_panel(int x, int y, int w, int h) { gfx_glass(x, y, w, h, 7, TH->glass, TH->dark ? 150 : 175); }
int ui_chip_w(const char *s) { return gfx_text_w(s, 1) + 10; }
int ui_chip(int x, int y, const char *s, uint16_t c, int lit)
{
    int w = ui_chip_w(s);
    gfx_pill(x, y, w, 13, c, lit);
    gfx_text_out(x + 5, y + 3, s, 1, WHITE, darken(c, 120));
    return w;
}
void ui_row(int y, int h, const char *label, const char *val, int sel, uint16_t c)
{
    if (!gfx_rows(y - 2, h + 4)) return;
    if (sel) gfx_pill(8, y, 224, h - 2, c, 0);
    uint16_t ink = sel ? WHITE : TH->text;
    if (sel) {
        gfx_text_out(14, y + (h - 9) / 2, label, 1, WHITE, darken(c, 120));
        gfx_text_out(226 - gfx_text_w(val, 1), y + (h - 9) / 2, val, 1, WHITE, darken(c, 120));
    } else {
        gfx_text(14, y + (h - 9) / 2, label, 1, TH->dim);
        gfx_text_r(226, y + (h - 9) / 2, val, 1, ink);
    }
}
void ui_meter(int x, int y, int w, int h, int pct, uint16_t c)
{
    gfx_round(x, y, w, h, h / 2, TH->dark ? RGB(20, 30, 50) : RGB(255, 255, 255), 140);
    int f = w * CLAMP(pct, 0, 100) / 100;
    if (f > 1) {
        gfx_round_grad(x, y, f, h, h / 2, lighten(c, 60), c, 255);
        gfx_round(x + 1, y, MAX(1, f - 2), h / 2, h / 4, WHITE, 90);
    }
}
void ui_header(const char *title, const char *sub, uint16_t c)
{
    if (!gfx_rows(CY, 18)) return;
    int sw = sub && *sub ? gfx_text_w(sub, 1) + 10 : 0, room = 224 - sw;
    int sc = gfx_text_fit(title, 2, MIN(room, 200));
    gfx_text_out(8, CY + (sc == 2 ? 1 : 4), title, sc, WHITE, darken(c, 110));
    if (sw) gfx_text_r(232, CY + 5, sub, 1, TH->dim);
}
void ui_dots(int cx, int y, int n, int cur, uint16_t c)
{
    if (!gfx_rows(y - 3, 7)) return;
    int x0 = cx - (n - 1) * 4;
    for (int i = 0; i < n; i++) gfx_circle(x0 + i * 8, y, i == cur ? 3 : 2, i == cur ? c : TH->dim, i == cur ? 255 : 150);
}
void ui_help_lines(const char *const *lines, int n)
{
    gfx_fill_a(0, 0, 240, 240, BLACK, 110);
    gfx_glass(6, 26, 228, 176, 9, TH->glass, 235);
    int y = 32;
    for (int i = 0; i < n && y < 196; i++, y += 11) {
        const char *l = lines[i];
        if (l[0] == '#') { gfx_text(12, y, l + 1, 1, TH->accent); continue; }   /* a heading line */
        gfx_text(12, y, l, 1, TH->text);
    }
}

/* ------------------------------------------------------------------ bars --- */
static void draw_top(void)
{
    if (!gfx_rows(0, TOP_H + 2)) return;
    gfx_vgrad(0, 0, 240, TOP_H, lighten(TH->glass, TH->dark ? 30 : 120), TH->glass, TH->dark ? 150 : 170);
    gfx_fill_a(0, 0, 240, 1, WHITE, 120);
    gfx_fill_a(0, TOP_H - 1, 240, 1, TH->dark ? BLACK : darken(TH->glass, 60), 120);
    gfx_fill_a(0, TOP_H, 240, 2, BLACK, 25);
    int m = cur_mode < NMODES ? cur_mode : (cur_mode == M_SAVE ? -2 : -1);
    uint16_t mc = m >= 0 ? mode_color(m) : TH->accent;
    gfx_bubble(11, 10, 8, mc);
    gfx_icon(11, 10, 4, m >= 0 ? MODE_ICON[m] : (m == -2 ? ICON_SAVE : ICON_BUBBLES), WHITE);
    const char *name = m >= 0 ? mode_name(m) : (m == -2 ? NN("MY SONGS", "PROJECTS") : S4A_NAME);
    int sc = gfx_text_fit(name, 2, 108);
    gfx_text_out(23, sc == 2 ? 3 : 6, name, sc, WHITE, darken(mc, 120));
    /* running engines */
    int x = 136;
    for (int k = 0; k < M_SETTINGS; k++)
        if (ENG[k]->running || pending_on[k]) {
            int blink = pending_on[k] && (now_ms / 250) % 2;
            gfx_circle(x, 10, 3, mode_color(k), blink ? 90 : 255);
            gfx_circle(x - 1, 9, 1, WHITE, 180);
            x += 7;
        }
    /* tempo */
    char b[8];
    s4_fmt(b, 8, "%d", T.bpm10 / 10);
    gfx_text_out(215 - gfx_text_w(b, 2), 3, b, 2, WHITE, darken(TH->accent, 110));
    if (T.ext_locked) gfx_text(178, 1, "EXT", 1, TH->dim);
    /* play button with the bar's progress around it */
    uint16_t pc = T.running ? RGB(60, 210, 90) : RGB(160, 170, 185);
    gfx_bubble(229, 10, 8, pc);
    if (T.running) {
        uint32_t p = clock_now() % PBAR;
        gfx_arc(229, 10, 9, -90, -90 + (int)(p * 360 / PBAR), 2, WHITE, 230);
        gfx_text(227, 7, CH_PLAY, 1, WHITE);
    } else {
        gfx_fill(226, 7, 6, 6, WHITE);
    }
}

static void draw_knobs(KnobBar *kb)
{
    if (!gfx_rows(KNOB_Y - 2, 240 - KNOB_Y + 2)) return;
    gfx_fill_a(0, KNOB_Y - 2, 240, 2, BLACK, 25);
    gfx_vgrad(0, KNOB_Y, 240, 240 - KNOB_Y, TH->glass, lighten(TH->glass, TH->dark ? 20 : 90), TH->dark ? 160 : 185);
    gfx_fill_a(0, KNOB_Y, 240, 1, WHITE, 160);
    for (int i = 0; i < 4; i++) {
        int x = 2 + i * 59, w = 56;
        const char *l = kb->label[i];
        if (!l || !*l) continue;
        uint16_t c = kb->color ? kb->color : TH->accent;
        gfx_text_c(x + w / 2, KNOB_Y + 3, l, 1, TH->dim);
        int sc = gfx_text_fit(kb->value[i], 2, w - 2);
        gfx_text_out(x + w / 2 - gfx_text_w(kb->value[i], sc) / 2, KNOB_Y + (sc == 2 ? 13 : 16), kb->value[i], sc, WHITE, darken(c, 100));
        ui_meter(x + 4, 236, w - 8, 3, kb->pct[i], c);
    }
}

static void knobs_for_page(KnobBar *kb)
{
    memset(kb, 0, sizeof *kb);
    if (prev_in.btn & BIT(B_PLAY)) {
        char b[12];
        static const char *const LQ[5] = {"NOW", "BEAT", "BAR", "2 BARS", "4 BARS"};
        kb->color = RGB(60, 200, 90);
        s4_fmt(b, 12, "%d.%d", T.bpm10 / 10, T.bpm10 % 10);
        ui_knob_val(kb, 0, NN("SPEED", "TEMPO"), b, (T.bpm10 - 400) / 26);
        ui_knob_int(kb, 1, "SWING", T.swing, 50, 75);
        ui_knob_val(kb, 2, NN("CHANGES ON", "LAUNCH Q"), LQ[S.launch_q % 5], S.launch_q * 25);
        ui_knob_int(kb, 3, NN("ENERGY", "VEL SCALE"), T.energy, 25, 150);
        return;
    }
    if (cur_mode == M_SETTINGS) { settings_page_knobs(kb); return; }
    if (cur_mode == M_HUB) {
        ui_knob_val(kb, 0, "PICK", mode_name(hub_sel), hub_sel * 100 / 7);
        ui_knob_val(kb, 2, "THEME", TH->name, S.theme * 100 / (NTHEMES - 1));
        kb->color = mode_color(hub_sel);
        return;
    }
    if (cur_mode == M_SAVE) {
        char b[12];
        s4_fmt(b, 12, "%d", save_sel + 1);
        ui_knob_val(kb, 0, "SLOT", b, save_sel * 100 / 7);
        ui_knob_val(kb, 2, "SAVE", "SAVE", 0);
        ui_knob_val(kb, 3, "LOAD", "REC", 0);
        return;
    }
    if (cur_mode >= NMODES) return;
    Engine *e = ENG[cur_mode];
    if (e->knobs) e->knobs(kb);
    if (held_trick >= 0 && !kb->label[0]) {          /* the held trick's knobs, unless the engine named them */
        const TrickDef *d = &e->tricks[held_trick];
        kb->color = d->color;
        for (int k = 0; k < 4; k++)
            if (d->pn[k][0]) ui_knob_int(kb, k, d->pn[k][S.nerd], e->ts[held_trick].p[k], d->lo[k], d->hi[k]);
    }
    if (!kb->color) kb->color = mode_color(cur_mode);
}

/* ------------------------------------------------------------------ pages --- */
static void draw_boot(void)
{
    uint32_t t = now_ms - boot_ms;
    gfx_text_out_c(120, 30, S4A_NAME, 4, WHITE, darken(TH->accent, 100));
    gfx_text_c(120, 70, "a MIDI sequencer for the FM-1", 1, TH->text);
    if (t < 900) {
        for (int i = 0; i < 5; i++) gfx_bubble(40 + i * 40, 140 + (i & 1) * 16, 9 + (i % 3) * 3, theme_track_color(i * 2));
    } else {
        gfx_text_c(120, 90, "how should I talk to you?", 1, TH->text);
        for (int c = 0; c < 2; c++) {
            int x = 14 + c * 112, sel = boot_choice == c;
            if (sel) gfx_glow(x + 50, 150, 66, c ? TH->accent2 : TH->accent, 110);
            gfx_glass(x, 108, 100, 92, 12, sel ? (c ? TH->accent2 : TH->accent) : TH->glass, sel ? 230 : 160);
            gfx_face(x + 50, 136, 17, c ? FACE_COOL : FACE_HAPPY);
            uint16_t o = darken(sel ? (c ? TH->accent2 : TH->accent) : TH->dim, 90);
            gfx_text_out_c(x + 50, 156, c ? "NERD" : "NORMAL", 2, WHITE, o);
            gfx_text_c(x + 50, 175, c ? "music names" : "feelings,", 1, sel ? WHITE : TH->text);
            gfx_text_c(x + 50, 186, c ? "from the books" : "no jargon", 1, sel ? WHITE : TH->text);
        }
        gfx_text_c(120, 206, "turn a knob, press PLAY", 1, TH->dim);
    }
    gfx_text_c(120, 220, S4A_CREDIT " " CH_DOT " " S4A_CREDIT2, 1, TH->text);
    gfx_text_c(120, 230, S4A_CREDIT3, 1, TH->dim);
}

static void draw_hub(void)
{
    char kn[8];
    note_name(H.key, H.key, kn, 0);
    if (gfx_rows(CY, 20)) {
        const char *sc = NN(SCALES[H.scale].normal, SCALES[H.scale].nerd);
        gfx_face(14, CY + 9, 8, SCALES[H.scale].face);
        int x = 26 + ui_chip(26, CY + 2, kn, TH->accent2, 0);
        gfx_text_out(x + 4, CY + 2, sc, gfx_text_fit(sc, 2, 236 - x - 4), WHITE, darken(TH->accent, 110));
    }
    for (int i = 0; i < NMODES; i++) {
        int cx = 31 + (i % 4) * 59, cy = CY + 52 + (i / 4) * 78, sel = i == hub_sel;
        int run = i < M_SETTINGS && (ENG[i]->running || pending_on[i]);
        uint16_t c = mode_color(i);
        if (!gfx_rows(cy - 30, 70)) continue;
        if (run) {
            int beat = T.running ? (int)(clock_now() % PPQN) : PPQN;
            gfx_glow(cx, cy, 30 - beat * 6 / PPQN, c, 150);
        }
        if (sel) gfx_ring(cx, cy, 26, 2, WHITE, 230);
        gfx_bubble(cx, cy, sel ? 23 : 21, run ? c : mix565(c, TH->glass, 110));
        gfx_icon(cx, cy, 9, MODE_ICON[i], WHITE);
        const char *nm = mode_name(i);
        int sc = 1;
        gfx_text_out_c(cx, cy + 27, nm, sc, sel ? WHITE : TH->text, sel ? darken(c, 110) : (TH->dark ? BLACK : WHITE));
        if (i < M_SETTINGS) {                         /* the black key that layers it */
            if (run) gfx_sparkle(cx + 16, cy - 16, 5, WHITE, 230);
        }
    }
    gfx_text_c(120, CB - 10, NN("white key: open " CH_DOT " black key: layer on/off", "white: open " CH_DOT " black: run in background"), 1, TH->dim);
}

static void draw_save(void)
{
    ui_header(NN("MY SONGS", "PROJECTS"), "", TH->accent);
    for (int i = 0; i < NPROJ; i++) {
        int x = 8 + (i % 4) * 57, y = CY + 26 + (i / 4) * 78, sel = i == save_sel;
        if (!gfx_rows(y - 4, 80)) continue;
        int has = project_exists(i);
        gfx_glass(x, y, 52, 70, 9, sel ? TH->accent : TH->glass, sel ? 230 : 160);
        char b[4];
        s4_fmt(b, 4, "%d", i + 1);
        gfx_text_out_c(x + 26, y + 8, b, 3, WHITE, darken(sel ? TH->accent : TH->accent2, 100));
        if (has) gfx_heart(x + 26, y + 50, 7, RGB(255, 80, 130));
        else gfx_text_c(x + 26, y + 48, "empty", 1, sel ? WHITE : TH->dim);
    }
}

/* the trick's name over the page title: [FX] STUTTER  HOLD / ON / OFF */
static void draw_banner(void)
{
    if (cur_mode >= NMODES || !ENG[cur_mode] || banner_trick < 0 || now_ms >= banner_until || !gfx_rows(CY - 1, 21)) return;
    static const char *const BN[NTRICK] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "ARP", "SEQ"};
    const TrickDef *d = &ENG[cur_mode]->tricks[banner_trick];
    int held = held_trick == banner_trick;
    gfx_glass(2, CY - 1, 236, 20, 9, d->color, 240);
    int x = 6 + ui_chip(6, CY + 2, BN[banner_trick], darken(d->color, 90), 1) + 6;
    const char *st = held ? (d->kind == TK_ONESHOT ? "GO" : NN("HOLD", "MOMENTARY")) : banner_on == 2 ? "GO" : banner_on ? "ON" : "OFF";
    int sw = gfx_text_w(st, 1);
    const char *nm = S.nerd ? d->nerd : d->normal;
    int sc = gfx_text_fit(nm, 2, 228 - x - sw - 12);
    gfx_text_out(x, CY + (sc == 2 ? 1 : 4), nm, sc, WHITE, darken(d->color, 120));
    gfx_text_r(232, CY + 5, st, 1, WHITE);
}

static void draw_toast(void)
{
    if (now_ms >= toast_until || !gfx_rows(84, 60)) return;
    int w = MAX(gfx_text_w(toast_a, 2), gfx_text_w(toast_b, 1)) + 28;
    w = MIN(w, 232);
    gfx_glass(120 - w / 2, 88, w, toast_b[0] ? 46 : 32, 12, TH->accent, 240);
    gfx_text_out_c(120, 96, toast_a, gfx_text_fit(toast_a, 2, w - 8), WHITE, darken(TH->accent, 120));
    if (toast_b[0]) gfx_text_c(120, 117, toast_b, 1, WHITE);
}

static void draw_page(void)
{
    switch (cur_mode) {
    case M_BOOT: draw_boot(); return;
    case M_HUB: draw_hub(); break;
    case M_SAVE: draw_save(); break;
    case M_SETTINGS: settings_page_draw(); break;
    default: if (ENG[cur_mode]->draw) ENG[cur_mode]->draw(); break;
    }
}

static void draw_help(void)
{
    static const char *const hub_help[] = {
        "#THE HUB", "white keys 1-8: open a mode", "black keys: run a mode in the background", "SEL: run / stop the picked one",
        "PRESET knob: theme", "#EVERYWHERE", "PLAY: start / stop", "PLAY + K1..K4: tempo swing launch energy",
        "PLAY + REC taps: tap tempo", "HOME hold + white key: jump", "SAVE: projects  OCT- + OCT+: panic"};
    const char *lines[18];
    int n = 0;
    if (cur_mode < NMODES && cur_mode != M_SETTINGS && ENG[cur_mode]->help) ENG[cur_mode]->help(lines, &n);
    if (!n) { ui_help_lines(hub_help, COUNT(hub_help)); return; }
    ui_help_lines(lines, n);
}

/* ------------------------------------------------------------------ LEDs --- */
static uint32_t led_btn_last = 0xFFFFFFFF, led_key_last = 0xFFFFFFFF;
static void leds(void)
{
    uint32_t b = 0, k = 0;
    if (S.leds) {
        if (T.running && clock_now() % PPQN < PPQN / 4) b |= BIT(B_PLAY);
        if (!T.running) b |= BIT(B_PLAY) * ((now_ms / 600) % 2);
        if (cur_mode < NMODES && cur_mode != M_SETTINGS) {
            Engine *e = ENG[cur_mode];
            for (int t = 0; t < NTRICK; t++)
                if (e->ts[t].on) b |= BIT(TRICK_BTN[t]);
            if (e->leds) e->leds(&b, &k);
        }
        if (cur_mode == M_HUB)
            for (int m = 0; m < M_SETTINGS; m++) {
                if (ENG[m]->running) k |= BIT(BLACK_KEY[m]);
                if (m == hub_sel) k |= BIT(WHITE_KEY[m]);
            }
    }
    if (b != led_btn_last || k != led_key_last) {
        pf_leds(b, k);
        led_btn_last = b;
        led_key_last = k;
    }
}

/* ------------------------------------------------------------------ frame --- */
_Static_assert(BAND_H == S4A_BAND_H, "the band height the platform blits");
static uint32_t band_hash[NBANDS];
static uint32_t last_draw;
static void frame(void)
{
    KnobBar kb;
    knobs_for_page(&kb);
    int help = (prev_in.btn & BIT(B_HOME)) && now_ms - home_down_ms > 350 && cur_mode != M_BOOT;
    for (int b = 0; b < NBANDS; b++) {
        int y = b * BAND_H;
        gfx_band(s4a_band, y, BAND_H);
        theme_bg(now_ms);
        if (cur_mode == M_BOOT) {
            draw_page();
        } else {
            draw_page();
            draw_top();
            draw_knobs(&kb);
            draw_banner();
            if (help) draw_help();
            draw_toast();
        }
        uint32_t h = 2166136261u;
        const uint32_t *w = (const uint32_t *)s4a_band;
        for (int i = 0; i < 240 * BAND_H / 2; i++) h = (h ^ w[i]) * 16777619u;
        if (h != band_hash[b]) {
            band_hash[b] = h;
            pf_blit(y, BAND_H, s4a_band);
        }
        clock_service();                             /* keep the scheduler fed between bands */
    }
    frame_no++;
}

/* ------------------------------------------------------------------ the platform entry points --- */
void s4a_init(void)
{
    font_init();
    settings_defaults();
    settings_load();
    theme_set(S.theme);
    clock_init();
    harmony_default_chord();
    for (int m = 0; m < NMODES; m++) {
        Engine *e = ENG[m];
        if (!e) continue;
        for (int t = 0; t < NTRICK; t++) trick_defaults(e, t);
        if (e->init) e->init();
    }
    now_ms = pf_ms();
    boot_ms = now_ms;
    boot_choice = S.nerd;
    cur_mode = M_BOOT;
    pf_backlight(S.backlight);
    pf_ble_enable(S.ble_on);
    if (S.usb_host) pf_usb_host(1);
    for (int p = 0; p < NPARTS; p++)
        if (S.part[p].prog < 128 && S.part[p].ports) pf_midi(S.part[p].ports, (uint8_t)(0xC0 | S.part[p].ch), S.part[p].prog, 0);
}

void s4a_tick(void) { clock_tick(); }
void s4a_midi_in(uint8_t st, uint8_t d1, uint8_t d2, int port) { clock_midi_in(st, d1, d2, port); }
void s4a_panic(void) { panic(); }
void s4a_say(const char *a, const char *b) { toast(a, b); }

void s4a_input(const Input *in)
{
    now_ms = pf_ms();
    handle_input(in);
    if (cur_mode == M_BOOT && !S.ask_boot && now_ms - boot_ms > 900) cur_mode = M_HUB;
    clock_service();
    for (int m = 0; m < NMODES; m++)
        if (ENG[m] && ENG[m]->bg) ENG[m]->bg(now_ms);
    if (settings_dirty() && !T.running) settings_save();   /* a flash write while playing could hold the clock up */
    leds();
}
void s4a_loop(const Input *in)
{
    s4a_input(in);
    int anim = T.running || S.anim == ANIM_FULL || cur_mode == M_BOOT || now_ms < toast_until + 50 ||
               (banner_trick >= 0 && banner_until != 0xFFFFFFFF && now_ms < banner_until + 50) ||
               (cur_mode == M_BUBBLES && ENG[M_BUBBLES]->running) || (prev_in.btn & BIT(B_HOME));
    uint32_t gap = ui_dirty ? 20 : anim ? 33 : 250;
    if (now_ms - last_draw >= gap) {
        last_draw = now_ms;
        ui_dirty = 0;
        frame();
    }
}
