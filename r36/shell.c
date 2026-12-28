/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * shell: the seq4all engine's side of the port. It is the firmware's app.c without the FM-1's screen and panel:
 * the mode scheduler, the tricks, live keys, the project blobs, the store and the MIDI output. The engines
 * (src/core) are recompiled as they are; this file only gives them a Linux handheld to live on. */
#ifdef __ANDROID__
#include <sys/resource.h>
#endif
#if defined(__APPLE__) && !defined(S4A_PLUGIN)
#define panic mach_panic                 /* the engine has a panic() too */
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/thread_policy.h>
#undef panic
#endif
#include "r36.h"
#include "ui.h"

uint16_t s4a_band[240 * S4A_BAND_H];
uint32_t now_ms, frame_no;
int cur_mode = M_HUB;
Engine *ENG[NMODES] = {&E_STEPS, &E_BUBBLES, &E_MOODS, &E_TUNES, &E_SONG, &E_DICE, &E_BREAKS, 0};

/* ------------------------------------------------------------------------------------------ lock and files --- */
/* one recursive lock between the timing thread and the main one. Files are written without it: a slow card must
 * never hold the clock. */
static SDL_mutex *mu;
static int main_has;                     /* the main thread is inside shell_lock() */
uint32_t pf_lock(void) { if (mu) SDL_LockMutex(mu); return 0; }
void pf_unlock(uint32_t f) { (void)f; if (mu) SDL_UnlockMutex(mu); }
void shell_lock(void) { pf_lock(); main_has = 1; }
void shell_unlock(void) { main_has = 0; pf_unlock(0); }
static int io_begin(void) { int h = main_has; if (h) shell_unlock(); return h; }
static void io_end(int h) { if (h) shell_lock(); }
int file_replace(const char *tmp, const char *dst)
{
    if (rename(tmp, dst) == 0) return 0;
    remove(dst);                         /* Windows and the Switch do not rename over a file */
    return rename(tmp, dst);
}
static int file_write(const char *path, const void *p, int n)
{
    char tmp[1400];
    int ok;
    FILE *f;
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    f = fopen(tmp, "wb");
    if (!f) return -1;
    ok = n <= 0 || fwrite(p, 1, (size_t)n, f) == (size_t)n;
    if (fclose(f) != 0) ok = 0;
    if (!ok) { remove(tmp); return -1; }
    return file_replace(tmp, path);
}

/* ------------------------------------------------------------------------------------------------ the toast --- */
static char toast_a[40], toast_b[48];
static uint32_t toast_until;
void toast(const char *a, const char *b)
{
    s4_strncpy(toast_a, a ? a : "", sizeof toast_a - 1);
    s4_strncpy(toast_b, b ? b : "", sizeof toast_b - 1);
    toast_until = now_ms + 1800;
}
void shell_toast(const char *a, const char *b) { toast(a, b); }
const char *shell_toast_a(void) { return toast_a; }
const char *shell_toast_b(void) { return toast_b; }
uint32_t shell_toast_until(void) { return toast_until; }
uint32_t shell_now(void) { return now_ms; }

/* ---------------------------------------------------------------------------------------------- the engines --- */
static uint8_t pending_on[NMODES];
int app_launch_pulses(void)
{
    static const int q[5] = {0, PPQN, PBAR, 2 * PBAR, 4 * PBAR};
    return q[S.launch_q % 5];
}
void engine_set_running(int m, int on)
{
    if (m < 0 || m >= NMODES || !ENG[m]) return;
    Engine *e = ENG[m];
    if (on) {
        if (e->running || pending_on[m]) return;
        if (!T.running || app_launch_pulses() == 0) {
            e->running = 1;
            if (T.running && e->start) e->start();
        } else pending_on[m] = 1;
    } else {
        pending_on[m] = 0;
        if (!e->running) return;
        e->running = 0;
        if (e->stop) e->stop();
    }
}
void shell_engine_force(int m, int on)      /* the song form's start/stop: at once, not at the next launch */
{
    if (m < 0 || m >= NMODES || !ENG[m]) return;
    pending_on[m] = 0;
    if (on) {
        if (!ENG[m]->running) {
            ENG[m]->running = 1;
            if (T.running && ENG[m]->start) ENG[m]->start();
        }
    } else if (ENG[m]->running) {
        ENG[m]->running = 0;
        if (ENG[m]->stop) ENG[m]->stop();
    }
}
int app_engine_visible(const Engine *e) { return cur_mode < NMODES && ENG[cur_mode] == e; }
int app_trick_held(void) { return -1; }
int shell_running(int m) { return m >= 0 && m < NMODES && ENG[m] ? (ENG[m]->running || pending_on[m]) : 0; }

void app_pulse(uint32_t p)
{
    if (form_pulse(p)) return;
    int q = app_launch_pulses();
    if (q == 0 || p % (uint32_t)q == 0)
        for (int m = 0; m < NMODES; m++)
            if (pending_on[m]) {
                pending_on[m] = 0;
                ENG[m]->running = 1;
                if (ENG[m]->start) ENG[m]->start();
            }
    for (int m = 0; m < NMODES; m++) {
        Engine *e = ENG[m];
        if (e && e->running && e->pulse) {
            int tab = tab_for_mode(m);
            out_src = e->src;
            out_set_oct(tab >= 0 ? CFG.tab_oct[tab] * 12 : 0);
            e->pulse(p);
            out_set_oct(0);
        }
    }
}
void app_transport(int running)
{
    form_transport(running, clock_gen());
    for (int m = 0; m < NMODES; m++) {
        Engine *e = ENG[m];
        if (!e) continue;
        if (pending_on[m] && running) { pending_on[m] = 0; e->running = 1; }
        if (!e->running) continue;
        if (running && e->start) e->start();
        if (!running && e->stop) e->stop();
    }
}
void shell_feed(int mode, const Input *in, uint32_t pressed, uint32_t released, uint32_t kdown, uint32_t kup)
{
    if (mode < 0 || mode >= NMODES || !ENG[mode] || !ENG[mode]->input) return;
    {
        int tab = tab_for_mode(mode);
        out_set_oct(tab >= 0 ? CFG.tab_oct[tab] * 12 : 0);
        ENG[mode]->input(in, pressed, released, kdown, kup);
        out_set_oct(0);
    }
}
int shell_trick_on(int mode, int t)
{
    if (mode < 0 || mode >= NMODES || !ENG[mode] || t < 0 || t >= NTRICK) return 0;
    return ENG[mode]->ts[t].on;
}
void shell_trick(int mode, int t)
{
    if (mode < 0 || mode >= NMODES || !ENG[mode] || t < 0 || t >= NTRICK) return;
    Engine *e = ENG[mode];
    if (e->tricks[t].kind == TK_ONESHOT) {
        if (e->trick) { e->trick(t, TEV_PRESS); e->trick(t, TEV_RELEASE); }
        toast(S.nerd ? e->tricks[t].nerd : e->tricks[t].normal, "ONE SHOT");
    } else {
        e->ts[t].on ^= 1;
        if (e->trick) e->trick(t, e->ts[t].on ? TEV_PRESS : TEV_RELEASE);
        toast(S.nerd ? e->tricks[t].nerd : e->tricks[t].normal, e->ts[t].on ? "ON" : "OFF");
    }
}
void shell_trick_param(int mode, int t, int k, int delta)
{
    if (mode < 0 || mode >= NMODES || !ENG[mode] || t < 0 || t >= NTRICK || k < 0 || k > 3) return;
    Engine *e = ENG[mode];
    const TrickDef *d = &e->tricks[t];
    int v = e->ts[t].p[k] + delta;
    v = v < d->lo[k] ? d->lo[k] : v > d->hi[k] ? d->hi[k] : v;
    e->ts[t].p[k] = (int8_t)v;
    if (e->trick) e->trick(t, TEV_PARAM);
}
void shell_transport_toggle(void)
{
    clock_toggle();
}
void shell_panic_all(void)
{
    panic();
    toast("ALL NOTES OFF", "panic");
}

/* --------------------------------------------------------------------------------------------- live keys --- */
static int8_t live_note[NKEYS], live_part[NKEYS];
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

/* ------------------------------------------------------------------------------------------------ capture --- */
void capture_to_steps(int src, int drums)
{
    static CapEv ev[256];
    uint32_t now = clock_now(), bar0 = now / PBAR * PBAR;
    int bars = S.capture_bars ? S.capture_bars : 2;
    uint32_t span = (uint32_t)bars * PBAR, from, to = bar0;
    int n, k = 0, tr;
    char b[28];
    if (!T.running) { toast("PRESS PLAY FIRST", "a capture needs a run"); return; }
    if (bar0 < span) { from = 0; to = bar0 ? bar0 : now; } else from = bar0 - span;
    n = capture_collect(from, to, src, ev, COUNT(ev));
    for (int i = 0; i < n; i++) if (ev[i].drum == drums) ev[k++] = ev[i];
    if (!k) { toast("NOTHING YET", "let it play a bar"); return; }
    tr = seq_capture(ev, k, from, bars, drums);
    if (drums) s4_fmt(b, 28, "into tracks 1-4, %d bars", bars);
    else s4_fmt(b, 28, "into track %d, %d bars", tr + 1, bars);
    toast("SAVED TO STEPS", b);
}
int shell_capture(int src, int drums) { capture_to_steps(src, drums); return 1; }

/* ------------------------------------------------------------------------------------------------ projects --- */
#define P_MAGIC 0x53345031u
#define PROJ_BYTES (3 * 3840)
#define AUTOSAVE_FILE "autosave.bin"
static int8_t proj_has[NPROJ] = {-1, -1, -1, -1, -1, -1, -1, -1};
static int project_blob(uint8_t *b, int max)
{
    int n = 8;
    uint32_t magic = P_MAGIC;
    memcpy(b, &magic, 4);
    b[n++] = H.key; b[n++] = H.scale;
    memcpy(b + n, &T.bpm10, 2); n += 2;
    b[n++] = T.swing; b[n++] = T.energy;
    for (int m = 0; m < NMODES; m++) {
        Engine *e = ENG[m];
        int len = e && e->save ? e->save(b + n + 3, max - n - 7) : 0;
        if (len < 0) len = 0;
        b[n] = (uint8_t)m; b[n + 1] = (uint8_t)(len & 255); b[n + 2] = (uint8_t)(len >> 8);
        n += 3 + len;
    }
    uint32_t total = (uint32_t)n + 4;
    memcpy(b + 4, &total, 4);
    uint32_t c = s4_crc32(b, n);
    memcpy(b + n, &c, 4);
    return n + 4;
}
int shell_project_save(int slot)
{
    uint8_t *b = (uint8_t *)s4a_band;
    int n, h, ok = 1;
    if (slot < 0 || slot >= NPROJ) return 0;
    n = project_blob(b, PROJ_BYTES);
    h = io_begin();
    for (int k = 0; k < PROJ_OBJS && ok; k++) {
        int off = k * 3840, len = CLAMP(n - off, 0, 3840);
        ok = pf_store_save(OBJ_PROJ0 + slot * PROJ_OBJS + k, len ? b + off : b, len) == 0;
    }
    io_end(h);
    proj_has[slot] = (int8_t)(ok ? 1 : -1);
    return ok;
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
int shell_project_load(int slot)
{
    uint8_t *b = (uint8_t *)s4a_band;
    int total, n = 8;
    if (slot < 0 || slot >= NPROJ) return 0;
    total = project_read(slot, b);
    if (!total) return 0;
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
static int autosave_write(void)
{
    char p[1200];
    uint8_t *b = (uint8_t *)s4a_band;
    int n;
    pf_lock();
    n = project_blob(b, PROJ_BYTES);
    pf_unlock(0);
    snprintf(p, sizeof p, "%s/" AUTOSAVE_FILE, R36_DATA);
    return file_write(p, b, n) == 0;
}
static int autosave_read(void)
{
    char p[1400];
    uint8_t *b = (uint8_t *)s4a_band;
    FILE *f;
    int n, total, k = 8;
    snprintf(p, sizeof p, "%s/" AUTOSAVE_FILE, R36_DATA);
    f = fopen(p, "rb");
    if (!f) return 0;
    n = (int)fread(b, 1, PROJ_BYTES, f);
    fclose(f);
    if (n < 16) return 0;
    uint32_t magic, tot, crc;
    memcpy(&magic, b, 4);
    memcpy(&tot, b + 4, 4);
    if (magic != P_MAGIC || tot > (uint32_t)n || tot < 16) return 0;
    memcpy(&crc, b + tot - 4, 4);
    if (s4_crc32(b, (int)tot - 4) != crc) return 0;
    total = (int)tot;
    H.key = b[k++] % 12;
    H.scale = b[k++] % NSCALES;
    uint16_t bpm;
    memcpy(&bpm, b + k, 2); k += 2;
    clock_set_bpm10(bpm);
    T.swing = (uint8_t)CLAMP(b[k], 50, 75); k++;
    T.energy = (uint8_t)CLAMP(b[k], 25, 150); k++;
    harmony_default_chord();
    while (k + 3 <= total - 4) {
        int m = b[k], len = b[k + 1] | (b[k + 2] << 8);
        k += 3;
        if (k + len > total - 4) break;
        if (m < NMODES && ENG[m] && ENG[m]->load) ENG[m]->load(b + k, len);
        k += len;
    }
    return 1;
}
void shell_autosave(void) { autosave_write(); }
void shell_autoload(void) { autosave_read(); }
int shell_project_exists(int slot)
{
    if (slot < 0 || slot >= NPROJ) return 0;
    if (proj_has[slot] < 0) {
        uint32_t magic = 0;
        uint8_t b[8];
        proj_has[slot] = (int8_t)(pf_store_load(OBJ_PROJ0 + slot * PROJ_OBJS, b, 8) >= 8 && (memcpy(&magic, b, 4), magic == P_MAGIC));
    }
    return proj_has[slot];
}

/* ------------------------------------------------------------------------------------------- platform: pf_* --- */
uint32_t pf_ms(void) { return r36_ms(); }
extern int engine_quiet;                 /* engine_view.c */
void pf_midi(uint32_t ports, uint8_t st, uint8_t d1, uint8_t d2)
{
    if (engine_quiet && (st & 0xF0) == 0x90 && d2) return;
    if (ports & PORT_USB) midi_sent(st, d1, d2);
    midi_out(ports, st, d1, d2);
}
void pf_blit(int y, int h, const uint16_t *px)
{
    (void)y; (void)h; (void)px;
}
void pf_leds(uint32_t b, uint32_t k) { (void)b; (void)k; }
void pf_backlight(int level) { (void)level; }
static void obj_path(char *p, size_t n, int obj) { snprintf(p, n, "%s/obj%02d.bin", R36_DATA, obj); }
int pf_store_save(int obj, const void *p, int n)
{
    char path[1200];
    obj_path(path, sizeof path, obj);
    return file_write(path, p, n);
}
int pf_store_load(int obj, void *p, int max)
{
    char path[1200];
    FILE *f;
    int n;
    obj_path(path, sizeof path, obj);
    f = fopen(path, "rb");
    if (!f) return -1;
    n = (int)fread(p, 1, (size_t)max, f);
    fclose(f);
    return n;
}
int pf_ble_on(void) { return 0; }
void pf_ble_enable(int on) { (void)on; }
int pf_ble_connected(void) { return 0; }
int pf_bledev_state(void) { return 0; }
void pf_bledev_scan(int on) { (void)on; }
int pf_bledev_found(int i, char name[24]) { (void)i; if (name) name[0] = 0; return 0; }
void pf_bledev_connect(int i) { (void)i; }
void pf_bledev_disconnect(void) {}
int pf_usb_host_state(void) { return 0; }
void pf_usb_host(int on) { (void)on; }
const char *pf_usb_host_name(void) { return ""; }
int pf_battery(void)
{
#ifdef __ANDROID__
    int pc = -1;                                        /* an app may not read /sys there */
    SDL_PowerState ps = SDL_GetPowerInfo(0, &pc);
    return ps == SDL_POWERSTATE_CHARGING || ps == SDL_POWERSTATE_CHARGED ? 4 : pc < 0 ? -1 : pc >= 80 ? 3 : pc >= 50 ? 2 : pc >= 20 ? 1 : 0;
#endif
    static const char *const cap[] = {"/sys/class/power_supply/battery/capacity", "/sys/class/power_supply/BAT0/capacity"};
    for (int i = 0; i < 2; i++) {
        FILE *f = fopen(cap[i], "r");
        int v = -1;
        if (f) {
            if (fscanf(f, "%d", &v) != 1) v = -1;
            fclose(f);
        }
        if (v >= 0) {
            FILE *s = fopen("/sys/class/power_supply/battery/status", "r");
            char b[32] = "";
            if (s) { if (!fgets(b, sizeof b, s)) b[0] = 0; fclose(s); }
            if (strstr(b, "Charg") || strstr(b, "Full")) return 4;
            return v >= 80 ? 3 : v >= 50 ? 2 : v >= 20 ? 1 : 0;
        }
    }
    return -1;
}

/* the firmware's app.c widgets, for the engine draw functions (never called on the R36) */
uint16_t ui_ink(void) { return TH->text; }
uint16_t ui_ink_dim(void) { return TH->dim; }
void ui_panel_tint(int x, int y, int w, int h, uint16_t t, int a) { (void)x; (void)y; (void)w; (void)h; (void)t; (void)a; }
void ui_panel(int x, int y, int w, int h) { (void)x; (void)y; (void)w; (void)h; }
void ui_knob_val(KnobBar *kb, int i, const char *label, const char *val, int pct)
{
    if (!kb || i < 0 || i > 3) return;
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
int ui_chip_w(const char *s) { return (int)strlen(s) * 6 + 10; }
int ui_chip(int x, int y, const char *s, uint16_t c, int lit) { (void)x; (void)y; (void)s; (void)c; (void)lit; return 0; }
void ui_row(int y, int h, const char *label, const char *val, int sel, uint16_t c)
{ (void)y; (void)h; (void)label; (void)val; (void)sel; (void)c; }
void ui_meter(int x, int y, int w, int h, int pct, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)pct; (void)c; }
void ui_header(const char *title, const char *sub, uint16_t c) { (void)title; (void)sub; (void)c; }
void ui_dots(int cx, int y, int n, int cur, uint16_t c) { (void)cx; (void)y; (void)n; (void)cur; (void)c; }
void ui_help_lines(const char *const *lines, int n) { (void)lines; (void)n; }

/* -------------------------------------------------------------------------------------------------- the core --- */
void s4a_init(void)
{
    settings_defaults();
    settings_load();
    theme_set(S.theme);
    clock_init();
    harmony_default_chord();
    for (int m = 0; m < NMODES; m++) {
        Engine *e = ENG[m];
        if (!e) continue;
        for (int t = 0; t < NTRICK; t++)
            for (int k = 0; k < 4; k++) e->ts[t].p[k] = e->tricks[t].def[k];
        if (e->init) e->init();
    }
    now_ms = pf_ms();
    for (int p = 0; p < NPARTS; p++)
        if (S.part[p].prog < 128 && S.part[p].ports) pf_midi(S.part[p].ports, (uint8_t)(0xC0 | S.part[p].ch), S.part[p].prog, 0);
}
void s4a_tick(void) { clock_tick(); }
void s4a_midi_in(uint8_t st, uint8_t d1, uint8_t d2, int port) { clock_midi_in(st, d1, d2, port); }
void s4a_panic(void) { panic(); }
void s4a_say(const char *a, const char *b) { toast(a, b); }
void s4a_input(const Input *in)
{
    (void)in;
    now_ms = pf_ms();
    clock_service();
    form_service();
    for (int m = 0; m < NMODES; m++) {
        if (!ENG[m] || !ENG[m]->bg) continue;
        if (!T.running && cur_mode != m) continue;      /* physics nobody hears or sees */
        int tab = tab_for_mode(m);          /* PARTICLES plays from here: its octave has to be set here too */
        out_set_oct(tab >= 0 ? CFG.tab_oct[tab] * 12 : 0);
        ENG[m]->bg(now_ms);
        out_set_oct(0);
    }
}
void s4a_loop(const Input *in) { s4a_input(in); }

#ifdef S4A_PLUGIN
void shell_start(void) { if (!mu) mu = SDL_CreateMutex(); }      /* the DAW is the clock */
void shell_stop(void) {}
#else
/* The clock has a thread of its own. Up to 0.11 it ran between two frames, so a slow picture made the MIDI clock and
 * the notes late. */
static SDL_Thread *th;
static SDL_atomic_t th_go;
static int timing_main(void *u)
{
    uint64_t f = SDL_GetPerformanceFrequency(), from = SDL_GetPerformanceCounter(), done = 0;
    (void)u;
    if (SDL_SetThreadPriority(SDL_THREAD_PRIORITY_TIME_CRITICAL) != 0) SDL_SetThreadPriority(SDL_THREAD_PRIORITY_HIGH);
#ifdef __ANDROID__
    setpriority(PRIO_PROCESS, 0, -19);      /* what audio threads have there. SDL asks for something Android refuses */
#endif
#ifdef __APPLE__
    {   /* what a DAW's MIDI thread asks for: a busy Mac may not make the clock late */
        mach_timebase_info_data_t tb;
        mach_timebase_info(&tb);
        double ms = 1e6 * tb.denom / tb.numer;
        thread_time_constraint_policy_data_t p = {(uint32_t)ms, (uint32_t)(ms * 0.2), (uint32_t)(ms * 0.6), 1};
        thread_policy_set(mach_thread_self(), THREAD_TIME_CONSTRAINT_POLICY, (thread_policy_t)&p, THREAD_TIME_CONSTRAINT_POLICY_COUNT);
    }
#endif
    while (SDL_AtomicGet(&th_go)) {
        uint64_t due = (SDL_GetPerformanceCounter() - from) * 1000u / f;
        if (due > done) {
            if (due - done > 200) done = due - 200;      /* the machine was asleep: do not race through it */
            pf_lock();
            midi_poll();
            for (; done < due; done++) clock_tick();
            s4a_input(0);
            pf_unlock(0);
        }
        SDL_Delay(1);
    }
    return 0;
}
void shell_start(void)
{
    if (th) return;
    if (!mu) mu = SDL_CreateMutex();
    SDL_AtomicSet(&th_go, 1);
    th = SDL_CreateThread(timing_main, "timing", 0);
    if (!th) r36_log("no timing thread: %s", SDL_GetError());
}
void shell_stop(void)
{
    if (!th) return;
    SDL_AtomicSet(&th_go, 0);
    SDL_WaitThread(th, 0);
    th = 0;
}
#endif
void shell_flush(void)
{
    if (settings_dirty()) settings_save();
    cfg_flush(0);
}
void shell_init(void)
{
    s4a_init();
    S.nerd = 1;                             /* the technical names, as everywhere in the 4all family */
    if (S.clock_src > CLK_AUTO) S.clock_src = CLK_AUTO;      /* the FM-1's Bluetooth and TRS sockets do not exist here */
    if (autosave_read()) { CFG.key = (uint8_t)H.key; CFG.scale = (uint8_t)H.scale; }
    now_ms = pf_ms();
    cur_mode = M_HUB;
}
void shell_save_settings(void) { settings_save(); }
