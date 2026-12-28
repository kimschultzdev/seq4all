/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * engine: stands where main.c, input.c and the MIDI port stand in the app. The DAW's playhead drives the pulses, time is
 * counted in samples (so a bounce that runs faster than life sounds the same), and what the app would send goes into a list. */
#include "r36.h"
#include "engine.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#define EXPORT __declspec(dllexport)
struct SDL_mutex { CRITICAL_SECTION c; };
SDL_mutex *SDL_CreateMutex(void) { SDL_mutex *m = malloc(sizeof *m); if (m) InitializeCriticalSection(&m->c); return m; }
int SDL_LockMutex(SDL_mutex *m) { EnterCriticalSection(&m->c); return 0; }
int SDL_UnlockMutex(SDL_mutex *m) { LeaveCriticalSection(&m->c); return 0; }
static double real_ms(void) { LARGE_INTEGER f, c; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return (double)c.QuadPart * 1000.0 / (double)f.QuadPart; }
#else
#include <pthread.h>
#include <time.h>
#define EXPORT __attribute__((visibility("default")))
struct SDL_mutex { pthread_mutex_t m; };
SDL_mutex *SDL_CreateMutex(void)
{
    SDL_mutex *m = malloc(sizeof *m);
    pthread_mutexattr_t a;
    if (!m) return 0;
    pthread_mutexattr_init(&a);
    pthread_mutexattr_settype(&a, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutexattr_setprotocol(&a, PTHREAD_PRIO_INHERIT);       /* the audio thread may wait for the window's */
    int e = pthread_mutex_init(&m->m, &a);
    if (e) {                                            /* a system without it refuses the whole lock: a plain one, then */
        pthread_mutexattr_setprotocol(&a, PTHREAD_PRIO_NONE);
        e = pthread_mutex_init(&m->m, &a);
    }
    pthread_mutexattr_destroy(&a);
    if (e) { free(m); return 0; }
    return m;
}
int SDL_LockMutex(SDL_mutex *m) { return pthread_mutex_lock(&m->m); }
int SDL_UnlockMutex(SDL_mutex *m) { return pthread_mutex_unlock(&m->m); }
static double real_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec * 1000.0 + (double)t.tv_nsec / 1e6; }
#endif

void clock_follow_start(uint32_t p);                     /* clock.c: the pulses come from outside */
void clock_follow(uint32_t p);

char R36_DATA[1024] = "", R36_DIR[1024] = "";
int R36_W, R36_H, R36_QUIT;
Pad PAD;
static volatile uint32_t vms = 1000;                    /* the app's milliseconds: samples while the DAW plays audio, else real */
static volatile double last_block;                      /* the last real time a block came */
uint32_t r36_ms(void) { return vms; }
void r36_log(const char *fmt, ...) { (void)fmt; }
void pad_init(void) {}
void pad_event(const SDL_Event *e) { (void)e; }
void pad_frame(void) {}
void pad_shutdown(void) {}
const char *pad_name(void) { return "the DAW's keyboard"; }

/* ---------------------------------------------------------------------------------------------- the port --- */
static S4AEv q[S4A_MAX_EV];
static int nq, lost;
static uint32_t cur_at;                                 /* the sample that is being worked on; 0 for what a click sends */
void midi_sys_init(void) {}
void midi_sys_shutdown(void) {}
void midi_poll(void) {}
void midi_watch(void) {}
void midi_out(uint32_t ports, uint8_t st, uint8_t a, uint8_t b)
{
    if (!(ports & S4A_PORT_USB) || st >= 0xF0) return;  /* the DAW has the clock */
    if (nq < S4A_MAX_EV - 16) q[nq++] = (S4AEv){cur_at, st, a, b};
    else lost = 1;
}
int midi_out_open(int i) { (void)i; return 0; }
int midi_in_open(int i) { (void)i; return 0; }
int midi_out_count(void) { return 1; }
int midi_in_count(void) { return 1; }
const char *midi_out_name(int i) { (void)i; return "THE DAW"; }
const char *midi_in_name(int i) { (void)i; return "THE DAW"; }
int midi_out_current(void) { return 0; }
int midi_in_current(void) { return 0; }
uint32_t midi_out_sent(void) { return 0; }

/* --------------------------------------------------------------------------------------------- the clock --- */
static int was, jump, followed;
static int64_t next_pulse;
static double ms_acc;
static void pulse(uint32_t p)
{
    if (jump || (T.running && !followed)) {             /* the DAW started, looped or jumped; or START was pressed here */
        clock_follow_start(p);
        jump = 0;
        followed = 1;
    }
    if (!T.running) { followed = 0; return; }           /* stopped here, or a SONG that does not loop is over */
    T.ext_locked = 1;
    clock_follow(p);
}
static int e_process(const S4ABlock *b, const S4AEv *in, int n_in, S4AEv *out)
{
    const double never = 1e18;
    int i = 0, n;
    pf_lock();
    last_block = real_ms();
    double bpm = b->bpm > 1 ? b->bpm : 120.0, rate = b->rate > 1 ? b->rate : 44100.0, inc = bpm / 60.0 * PPQN / rate, ms = 1000.0 / rate;
    double pos = b->beats * PPQN, f_ms = (1.0 - ms_acc) / ms, f_pulse = never;
    int64_t first = (int64_t)ceil(pos - 1e-6);
    T.bpm10 = (uint16_t)CLAMP((int)(bpm * 10 + 0.5), 400, 3000);
    if (b->playing) {
        int64_t gap = first - next_pulse;
        if (!was || gap > 1 || gap < -1) jump = 1;
        else first = next_pulse;                        /* rounding: no pulse twice, none left out */
        f_pulse = (double)first <= pos ? 0 : ((double)first - pos) / inc;
    } else if (was) {
        if (T.running) clock_stop();
        followed = jump = 0;
    }
    was = b->playing;
    for (;;) {
        double f_in = i < n_in ? in[i].at : never, f = f_ms < f_pulse ? f_ms : f_pulse;
        if (f_in < f) f = f_in;
        if (f >= b->frames) break;
        cur_at = (uint32_t)f;
        if (f_in <= f) {
            uint8_t m[3];
            int k = midi_pack(m, in[i].st, in[i].a, in[i].b);
            for (int j = 0; j < k; j++) midi_byte(m[j]);
            i++;
        } else if (f_pulse <= f) {
            if (first >= 0) pulse((uint32_t)first);     /* a count-in has negative time */
            first++;
            f_pulse = ((double)first - pos) / inc;
        } else {
            vms++;
            f_ms += 1.0 / ms;
            if (T.running && !b->playing) clock_tick(); /* START was pressed here while the DAW stands still */
            s4a_input(0);
        }
    }
    next_pulse = first;
    ms_acc = 1.0 - (f_ms - b->frames) * ms;
    cur_at = 0;
    if (lost)                                           /* a flood: better silence than notes without an end */
        for (int ch = 0; ch < 16; ch++) q[nq++] = (S4AEv){b->frames > 0 ? (uint32_t)b->frames - 1 : 0, (uint8_t)(0xB0 | ch), 123, 0};
    lost = 0;
    n = nq;
    memcpy(out, q, (size_t)n * sizeof *q);
    nq = 0;
    pf_unlock(0);
    return n;
}
static void e_silence(void)
{
    pf_lock();
    tabs_panic();
    if (T.running) clock_stop();
    was = followed = jump = 0;
    pf_unlock(0);
}

/* -------------------------------------------------------------------------------------------- the window --- */
static const uint32_t *e_frame(int w, int h, int force)
{
    static double last;
    double now = real_ms();
    shell_lock();
    if (now - last_block > 100.0) {                     /* the DAW sends no audio: the app's time goes on by itself */
        double d = now - last;
        vms += (uint32_t)(d < 1 ? 1 : d > 200 ? 200 : d);
        s4a_input(0);
    }
    last = now;
    ui_step();
    if (R36_QUIT) { R36_QUIT = 0; toast("CLOSE IT IN THE DAW", ""); }
    shell_unlock();
    shell_flush();
    if (w != CV.w || h != CV.h) { draw_init(w, h); R36_W = w; R36_H = h; force = 1; }
    if (force) { ui_draw_all(); return CV.px; }
    return ui_frame() ? CV.px : 0;
}
static int e_key(int k, int down)
{
    static const struct { int k, b; } K[] = {{SK_UP, PB_UP}, {SK_DOWN, PB_DOWN}, {SK_LEFT, PB_LEFT}, {SK_RIGHT, PB_RIGHT}, {'z', PB_A}, {'x', PB_B}, {'s', PB_X},
        {'a', PB_Y}, {'q', PB_L1}, {'w', PB_R1}, {'1', PB_L2}, {'2', PB_R2}, {'3', PB_L3}, {'4', PB_R3}, {SK_ENTER, PB_START}, {SK_SHIFT, PB_SELECT}};
    static const char ST[] = "jlkifhgt";                /* left stick, right stick: down and up of each axis */
    static uint8_t held[8];
    const char *s = k > 0 && k < 128 ? strchr(ST, k) : 0;
    PAD.kb = 1;
    if (s) {
        float *ax[4] = {&PAD.lx, &PAD.ly, &PAD.rx, &PAD.ry};
        int i = (int)(s - ST);
        held[i] = (uint8_t)(down != 0);
        *ax[i / 2] = (float)(held[i | 1] - held[i & ~1]) * 0.75f;
        return 1;
    }
    for (int i = 0; i < (int)(sizeof K / sizeof K[0]); i++)
        if (K[i].k == k) {
            shell_lock();
            if (down) ui_press(K[i].b);
            else ui_release(K[i].b);
            shell_unlock();
            return 1;
        }
    return 0;
}
static void e_mouse(int what, int x, int y, int d)
{
    shell_lock();
    if (what == SM_DOWN) ui_mouse_down(x, y);
    else if (what == SM_MOVE) ui_mouse_move(x, y);
    else if (what == SM_UP) ui_mouse_up();
    else ui_wheel(x, y, d);
    shell_unlock();
}
static void e_blur(void)
{
    static const int all[] = {SK_UP, SK_DOWN, SK_LEFT, SK_RIGHT, SK_ENTER, 'z', 'x', 's', 'a', 'q', 'w', '1', '2', '3', '4', SK_SHIFT, 'j', 'l', 'i', 'k', 'f', 'h', 't', 'g'};
    for (int i = 0; i < (int)(sizeof all / sizeof all[0]); i++)
        if (all[i] != SK_ENTER || ui_down(PB_START)) e_key(all[i], 0);
    shell_lock();
    ui_pointer_cancel();
    shell_unlock();
}
static void e_open(const char *dir)
{
    snprintf(R36_DATA, sizeof R36_DATA, "%s", dir);
    PAD.kb = 1;
    form_host = midi_no_echo = 1;
    font_load();
    cfg_load();
    theme_apply(CFG.theme);
    midi_init();
    shell_init();
    shell_start();                                      /* here only the lock: the DAW is the clock */
    tabs_init();
    draw_init(320, 240);
    ui_init();
    nq = 0;
}
static void e_save(void)
{
    shell_lock();
    shell_autosave();
    shell_save_settings();
    cfg_flush(1);
    shell_unlock();
}
static void e_close(void) { draw_free(); }

EXPORT const S4AEngine *s4a_engine(void)
{
    static const S4AEngine E = {S4A_ENGINE_API, e_open, e_close, e_save, e_process, e_silence, e_frame, e_key, e_mouse, e_blur};
    return &E;
}
