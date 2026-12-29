/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * daw: a small DAW for the tests. It loads the plug-in the way a real one does, plays it, loops, stops, saves, and looks at
 * every note that comes out. usage: daw <the plug-in's library> */
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#define dlopen(f, m) ((void *)LoadLibraryA(f))
#define dlsym(l, n) ((void *)GetProcAddress((HMODULE)(l), n))
#define dlerror() "LoadLibrary"
#define usleep(n) Sleep((n) / 1000 + 1)
#else
#include <dlfcn.h>
#include <unistd.h>
#endif
#include "../engine.h"
#include "vst3_c_api.h"

static int checks, bad;
#define CHECK(ok, ...) do { checks++; if (!(ok)) { bad++; printf("FAILED  "); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define CALL SMTG_STDMETHODCALLTYPE

/* ---- the note list the DAW hands in and gets back ---- */
typedef struct Steinberg_Vst_Event Ev;
typedef struct { const Steinberg_Vst_IEventListVtbl *v; Ev e[8192]; int n; } List;
static Steinberg_tresult CALL l_q(void *t, const Steinberg_TUID i, void **o) { (void)t; (void)i; *o = 0; return Steinberg_kNoInterface; }
static Steinberg_uint32 CALL l_r(void *t) { (void)t; return 1; }
static Steinberg_int32 CALL l_count(void *t) { return ((List *)t)->n; }
static Steinberg_tresult CALL l_get(void *t, Steinberg_int32 i, Ev *e) { List *l = t; if (i < 0 || i >= l->n) return 1; *e = l->e[i]; return 0; }
static Steinberg_tresult CALL l_add(void *t, Ev *e) { List *l = t; if (l->n < 8192) l->e[l->n++] = *e; return 0; }
static const Steinberg_Vst_IEventListVtbl LV = {l_q, l_r, l_r, l_count, l_get, l_add};

/* ---- a stream in memory ---- */
typedef struct { const Steinberg_IBStreamVtbl *v; uint8_t *b; int n, at, cap; } Mem;
static Steinberg_tresult CALL m_read(void *t, void *b, Steinberg_int32 n, Steinberg_int32 *r) { Mem *m = t; int k = m->n - m->at; if (k > n) k = n; if (k > 7000) k = 7000; memcpy(b, m->b + m->at, (size_t)k); m->at += k; if (r) *r = k; return 0; }
static Steinberg_tresult CALL m_write(void *t, void *b, Steinberg_int32 n, Steinberg_int32 *w)
{
    Mem *m = t;
    if (m->at + n > m->cap) { m->cap = (m->at + n) * 2; m->b = realloc(m->b, (size_t)m->cap); }
    memcpy(m->b + m->at, b, (size_t)n);
    m->at += n;
    if (m->at > m->n) m->n = m->at;
    if (w) *w = n;
    return 0;
}
static Steinberg_tresult CALL m_seek(void *t, Steinberg_int64 p, Steinberg_int32 mode, Steinberg_int64 *r) { Mem *m = t; m->at = (int)(mode == 0 ? p : mode == 1 ? m->at + p : m->n + p); if (r) *r = m->at; return 0; }
static Steinberg_tresult CALL m_tell(void *t, Steinberg_int64 *p) { *p = ((Mem *)t)->at; return 0; }
static const Steinberg_IBStreamVtbl MV = {l_q, l_r, l_r, m_read, m_write, m_seek, m_tell};

/* ---- one plug-in, and what it played ---- */
typedef struct { long at; int st, note, vel; } Note;
typedef struct { Steinberg_Vst_IComponent *c; Steinberg_Vst_IAudioProcessor *a; Note n[60000]; int nn; long now; double beats; int on[16][128]; int late; } Track;
static const Steinberg_IPluginFactory3Vtbl **fac;
#define RATE 48000.0

static Track *track(void)
{
    Track *t = calloc(1, sizeof *t);
    struct Steinberg_PClassInfo ci;
    struct Steinberg_Vst_ProcessSetup s = {0, 0, 4096, RATE};
    (*fac)->getClassInfo((void *)fac, 0, &ci);
    (*fac)->createInstance((void *)fac, ci.cid, Steinberg_Vst_IComponent_iid, (void **)&t->c);
    if (!t->c || t->c->lpVtbl->initialize(t->c, 0) != 0) { printf("FAILED  the plug-in does not start\n"); exit(1); }
    t->c->lpVtbl->queryInterface(t->c, Steinberg_Vst_IAudioProcessor_iid, (void **)&t->a);
    t->a->lpVtbl->setupProcessing(t->a, &s);
    t->c->lpVtbl->setActive(t->c, 1);
    t->a->lpVtbl->setProcessing(t->a, 1);
    return t;
}
static void untrack(Track *t)
{
    t->a->lpVtbl->setProcessing(t->a, 0);
    t->c->lpVtbl->setActive(t->c, 0);
    t->a->lpVtbl->release(t->a);
    t->c->lpVtbl->terminate(t->c);
    t->c->lpVtbl->release(t->c);
    free(t);
}
static List in_list = {&LV, {{0}}, 0};
static void block(Track *t, int frames, double bpm, int playing)
{
    static float L[8192], R_[8192];
    float *ch[2] = {L, R_};
    static List out;
    struct Steinberg_Vst_AudioBusBuffers o;
    struct Steinberg_Vst_ProcessContext c;
    struct Steinberg_Vst_ProcessData d;
    memset(&o, 0, sizeof o); memset(&c, 0, sizeof c); memset(&d, 0, sizeof d);
    out.v = &LV;
    out.n = 0;
    L[0] = R_[frames - 1] = 1;
    o.numChannels = 2;
    o.Steinberg_Vst_AudioBusBuffers_channelBuffers32 = ch;
    c.state = (playing ? 2 : 0) | 1 << 9 | 1 << 10;
    c.sampleRate = RATE;
    c.tempo = bpm;
    c.projectTimeMusic = t->beats;
    d.numSamples = frames;
    d.numOutputs = 1;
    d.outputs = &o;
    d.inputEvents = (struct Steinberg_Vst_IEventList *)&in_list;
    d.outputEvents = (struct Steinberg_Vst_IEventList *)&out;
    d.processContext = &c;
    t->a->lpVtbl->process(t->a, &d);
    in_list.n = 0;
    if (L[0] != 0 || R_[frames - 1] != 0) t->late++;
    for (int i = 0, last = 0; i < out.n; i++) {
        Ev *e = &out.e[i];
        if (e->sampleOffset < last || e->sampleOffset >= frames) t->late++;       /* out of order, or outside the block */
        last = e->sampleOffset;
        if (e->type > 1 || t->nn >= 60000) continue;
        int off = e->type == 1, chn = off ? e->Steinberg_Vst_Event_noteOff.channel : e->Steinberg_Vst_Event_noteOn.channel;
        int note = off ? e->Steinberg_Vst_Event_noteOff.pitch : e->Steinberg_Vst_Event_noteOn.pitch;
        t->n[t->nn++] = (Note){t->now + e->sampleOffset, (off ? 0x80 : 0x90) | chn, note, off ? 0 : (int)(e->Steinberg_Vst_Event_noteOn.velocity * 127 + 0.5f)};
        t->on[chn & 15][note & 127] = !off;
    }
    t->now += frames;
    if (playing) t->beats += frames * bpm / 60 / RATE;
}
static void play(Track *t, double beats, int frames, double bpm)
{
    double from = t->beats;
    long all = (long)floor(beats * 60 / bpm * RATE + 1e-6), done = 0;
    while (done < all) {
        int f = all - done < frames ? (int)(all - done) : frames;
        t->beats = from + (double)done * bpm / 60 / RATE;
        block(t, f, bpm, 1);
        done += f;
    }
    t->beats = from + beats;
}
static int hanging(Track *t) { int n = 0; for (int c = 0; c < 16; c++) for (int k = 0; k < 128; k++) n += t->on[c][k]; return n; }
static int ons(Track *t, int ch) { int n = 0; for (int i = 0; i < t->nn; i++) n += t->n[i].st == (0x90 | ch); return n; }
static void clear(Track *t) { t->nn = 0; t->now = 0; t->beats = 0; t->late = 0; }

/* ---- states made by hand: the settings file only ---- */
static void put(Mem *m, uint32_t v) { uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)}; m_write(m, b, 4, 0); }
static Mem conf(const char *tabs, const char *song)     /* tabs: "1" or "0" for each of the nine */
{
    Mem m = {&MV, 0, 0, 0, 0};
    char t[2000];
    int n = snprintf(t, sizeof t, "version=3\ntab=2\nkey=9\nscale=9\n");
    for (int i = 0; i < 9; i++) n += snprintf(t + n, sizeof t - (size_t)n, "tab_on.%d=%c\n", i, tabs[i]);
    n += snprintf(t + n, sizeof t - (size_t)n, "%s", song);
    m_write(&m, "S4AV", 4, 0);
    put(&m, 1); put(&m, 1); put(&m, (uint32_t)n);
    m_write(&m, t, n, 0);
    put(&m, 0);
    m.at = 0;
    return m;
}
static int load(Track *t, Mem *m) { m->at = 0; return t->c->lpVtbl->setState(t->c, (struct Steinberg_IBStream *)m) == 0; }
static Mem save(Track *t) { Mem m = {&MV, 0, 0, 0, 0}; t->c->lpVtbl->getState(t->c, (struct Steinberg_IBStream *)&m); m.at = 0; return m; }

static volatile int stop_ui;
static void *saver(void *p) { Track *t = p; while (!stop_ui) { Mem m = save(t); load(t, &m); free(m.b); usleep(3000); } return 0; }

int main(int c, char **v)
{
    void *lib = c > 1 ? dlopen(v[1], RTLD_NOW) : 0;
    if (!lib) { printf("FAILED  %s\n", dlerror()); return 1; }
    int (*entry)(void *) = (int (*)(void *))dlsym(lib, "bundleEntry");
    if (!entry) entry = (int (*)(void *))dlsym(lib, "ModuleEntry");
    if (entry) entry(lib);
    fac = ((const Steinberg_IPluginFactory3Vtbl **(*)(void))dlsym(lib, "GetPluginFactory"))();
    const char *no_song = "", *STEPS = "001000001", *MANY = "001010001";
    Mem steps = conf(STEPS, no_song), many = conf(MANY, no_song);

    /* the grid: STEPS plays straight sixteenths; every note must lie on one, to the sample */
    Track *t = track();
    CHECK(load(t, &steps), "a state loads");
    play(t, 16, 512, 120);
    int off_grid = 0, first_kick = -1;
    for (int i = 0; i < t->nn; i++)
        if (t->n[i].st == 0x99) {
            double g = t->n[i].at / 6000.0;             /* a sixteenth at 120 BPM and 48 kHz */
            if (fabs(g - floor(g + 0.5)) * 6000 > 1.01) off_grid++;
            if (t->n[i].note == 36 && first_kick < 0) first_kick = (int)t->n[i].at;
        }
    CHECK(ons(t, 9) > 20 && !off_grid, "STEPS plays on the DAW's grid, to the sample (%d notes, %d beside it)", ons(t, 9), off_grid);
    CHECK(first_kick == 0, "the first kick is on the first sample (%d)", first_kick);
    block(t, 512, 120, 0);
    CHECK(!hanging(t) && !t->late, "stopping the DAW closes every note (%d on), events in order, silent audio (%d wrong)", hanging(t), t->late);
    int before = t->nn;
    for (int i = 0; i < 200; i++) block(t, 512, 120, 0);
    CHECK(t->nn == before, "a stopped DAW hears nothing");

    /* the same song whatever the block size, and at any tempo */
    static const int SIZES[] = {64, 333, 1024, 4096, 1};
    Track *a = track(), *b = track();
    CHECK(load(a, &many), "a second state loads");
    play(a, 32, 512, 133.7);
    for (int s = 0; s < 5; s++) {
        clear(b);
        CHECK(load(b, &many), "state again");
        play(b, SIZES[s] == 1 ? 2 : 32, SIZES[s], 133.7);
        int same = 0, n = b->nn, n_a = 0;
        for (int i = 0; i < a->nn; i++) n_a += a->n[i].at < b->now;
        for (int i = 0; i < n && i < a->nn; i++) same += labs(a->n[i].at - b->n[i].at) <= 1 && a->n[i].st == b->n[i].st && a->n[i].note == b->n[i].note && a->n[i].vel == b->n[i].vel;
        CHECK(n > 10 && same == n && n == n_a, "blocks of %d play what blocks of 512 play (%d of %d, %d expected)", SIZES[s], same, n, n_a);
        block(b, 64, 133.7, 0);
    }

    /* loops and jumps */
    clear(a);
    CHECK(load(a, &many), "state for the loop");
    int per[6];
    for (int r = 0; r < 6; r++) { int was = ons(a, 9); a->beats = 4; play(a, 4, 441, 120); per[r] = ons(a, 9) - was; }
    CHECK(per[0] > 3 && per[1] == per[0] && per[5] == per[0], "a loop of one bar plays the same drums every time (%d %d %d %d)", per[0], per[1], per[2], per[5]);
    for (int r = 0; r < 200; r++) { a->beats = (r * 37 % 64) * 0.37; block(a, 700, 90 + r, 1); }
    block(a, 512, 120, 0);
    CHECK(!hanging(a) && !a->late, "200 jumps leave no note on (%d)", hanging(a));
    a->beats = -4;
    clear(a);
    a->beats = -4;
    play(a, 4, 512, 120);
    int pre = ons(a, 9);
    play(a, 4, 512, 120);
    CHECK(pre == 0 && ons(a, 9) > 3, "a count-in is silent, then it starts (%d, %d)", pre, ons(a, 9));

    /* SONG lies on the DAW's timeline */
    Mem song = conf("011000101", "nsong=2\nsong_loop=1\nsong.0=4,1,4,100\nsong.1=0,1,64,100\n");       /* a bar of STEPS, a bar of ALEATORIC */
    CHECK(load(a, &song), "state with a song");
    int drums[4], dice[4];
    for (int bar = 0; bar < 4; bar++) {                 /* from the last bar to the first, one at a time */
        clear(a);
        a->beats = 4 * (3 - bar);
        play(a, 4, 512, 120);
        drums[3 - bar] = ons(a, 9);
        dice[3 - bar] = ons(a, 4);
        block(a, 512, 120, 0);
    }
    CHECK(drums[0] > 3 && drums[2] > 3 && !drums[1] && !drums[3] && !dice[0] && !dice[2] && dice[1] && dice[3], "bar n of the DAW is bar n of the song (drums %d %d %d %d, dice %d %d %d %d)",
          drums[0], drums[1], drums[2], drums[3], dice[0], dice[1], dice[2], dice[3]);

    /* another state while the notes of the first still sound */
    clear(a);
    CHECK(load(a, &many), "state before the swap");
    play(a, 1.6, 512, 120);
    int open_ = hanging(a);
    CHECK(load(a, &song), "state while it plays");
    a->beats = 4;
    block(a, 512, 120, 0);
    CHECK(open_ > 0 && !hanging(a), "loading a state while it plays closes the old notes (%d were on, %d stay)", open_, hanging(a));

    /* two on two tracks */
    Mem none = conf("000000001", no_song);
    clear(a); clear(b);
    CHECK(load(a, &steps) && load(b, &none), "two states");
    for (int i = 0; i < 300; i++) { block(a, 512, 120, 1); block(b, 512, 120, 1); }
    CHECK(ons(a, 9) > 10 && b->nn == 0, "two seq4alls do not disturb each other (%d, %d)", ons(a, 9), b->nn);

    /* the project file */
    clear(a);
    CHECK(load(a, &many), "state to save");
    play(a, 8, 512, 120);
    Mem s1 = save(a);
    CHECK(s1.n > 1000 && load(b, &s1), "what is saved loads (%d bytes)", s1.n);
    Mem s2 = save(b);
    CHECK(s1.n == s2.n && !memcmp(s1.b, s2.b, (size_t)s1.n), "saving again gives the same file (%d, %d bytes)", s1.n, s2.n);
    block(a, 512, 120, 0);
    clear(a); clear(b);
    play(a, 16, 512, 120); play(b, 16, 512, 120);
    int same = 0, n9a = 0, n9b = 0;
    for (int i = 0; i < a->nn; i++) n9a += a->n[i].st == 0x99;
    for (int i = 0; i < b->nn; i++) n9b += b->n[i].st == 0x99;
    for (int i = 0; i < a->nn && i < b->nn; i++) same += a->n[i].at == b->n[i].at && a->n[i].note == b->n[i].note;
    CHECK(n9a == n9b && n9a > 10, "the copy plays the same drums (%d, %d; %d of %d notes equal)", n9a, n9b, same, a->nn);
    srand(4);
    int took = 0;
    for (int i = 0; i < 60; i++) {
        Mem m = {&MV, malloc((size_t)s1.n), s1.n, 0, s1.n};
        memcpy(m.b, s1.b, (size_t)s1.n);
        if (i < 20) m.n = rand() % s1.n;                /* cut */
        else if (i < 40) for (int k = 0; k < 40; k++) m.b[rand() % s1.n] = (uint8_t)rand();
        else for (int k = 8; k < s1.n; k++) m.b[k] = (uint8_t)rand();
        took += load(b, &m);
        b->beats = 0;
        play(b, 1, 512, 120);
        free(m.b);
    }
    clear(b);
    CHECK(load(b, &steps), "after 60 damaged states (%d taken) a good one loads", took);
    play(b, 4, 512, 120);
    CHECK(ons(b, 9) > 3, "and plays");

    /* saving and loading while the audio runs */
    pthread_t th;
    clear(a);
    CHECK(load(a, &many), "state for the race");
    pthread_create(&th, 0, saver, a);
    for (int i = 0; i < 4000; i++) { if (a->beats > 64) a->beats = 0; block(a, 256, 120, 1); usleep(150); }
    stop_ui = 1;
    pthread_join(th, 0);
    CHECK(a->late == 0, "saving and loading while it plays (%d)", a->late);

    /* a keyboard on the plug-in's track plays the pads of PERFORM */
    Mem perf = conf("100000001", no_song);
    char *tab = strstr((char *)perf.b + 16, "tab=2");
    tab[4] = '0';
    CHECK(load(b, &perf), "state for the pads");
    block(b, 512, 120, 0);                              /* closes what the last test left on */
    clear(b);
    for (int k = 0; k < 2; k++) {
        Ev e;
        memset(&e, 0, sizeof e);
        e.type = (Steinberg_uint16)k;
        e.sampleOffset = 100;
        if (k) e.Steinberg_Vst_Event_noteOff.pitch = 36;
        else { e.Steinberg_Vst_Event_noteOn.pitch = 36; e.Steinberg_Vst_Event_noteOn.velocity = 0.5f; }
        l_add(&in_list, &e);
        block(b, 512, 120, 0);
    }
    CHECK(b->nn == 2 && b->n[0].at == 100 && b->n[0].vel == 64 && b->n[1].at == 612 && !hanging(b), "a key plays a pad, at its sample and its velocity (%d notes, at %ld, vel %d)", b->nn, b->n[0].at, b->n[0].vel);

    untrack(t); untrack(a); untrack(b);
    for (int i = 0; i < 40; i++) untrack(track());
    t = track();
    CHECK(load(t, &steps), "after 40 tracks came and went");
    play(t, 4, 512, 120);
    CHECK(ons(t, 9) > 3, "it still plays");
    untrack(t);
    printf("the plug-in in a DAW: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
