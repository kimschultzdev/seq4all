/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * plugin: seq4all as a VST3 instrument. One object is component, processor and controller. It has a silent stereo output,
 * because DAWs want one of an instrument, a MIDI input and a MIDI output.
 *
 * Every instance copies the engine library into a folder of its own and loads that copy, so each has its own globals.
 * Two locks: `gate` is held by the audio thread for a block (it never waits: a block without the engine is silent), `ui` by
 * the window and by saving. Loading a state swaps the engine and takes both. */
#if !defined(_WIN32) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE                                     /* dladdr */
#endif
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vst3_c_api.h"
#include "plugin.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <direct.h>
#define EXPORT __declspec(dllexport)
#define ENGINE_FILE "seq4all-engine.dll"
#define SLASH "\\"                                     /* LoadLibrary takes no other */
#define COPY "engine.dll"                              /* and to a name without a dot it adds .dll */
typedef CRITICAL_SECTION Mutex;
#define mutex_init(m) InitializeCriticalSection(m)
#define mutex_free(m) DeleteCriticalSection(m)
#define mutex_lock(m) EnterCriticalSection(m)
#define mutex_try(m) TryEnterCriticalSection(m)
#define mutex_unlock(m) LeaveCriticalSection(m)
typedef HMODULE Lib;
#define lib_open(f) LoadLibraryA(f)
#define lib_fn(l) ((S4AEngineFn)(void *)GetProcAddress(l, "s4a_engine"))
#define lib_close(l) FreeLibrary(l)
#define ref_add(p) ((uint32_t)InterlockedIncrement((volatile LONG *)(p)))
#define ref_sub(p) ((uint32_t)InterlockedDecrement((volatile LONG *)(p)))
#else
#include <dlfcn.h>
#include <pthread.h>
#include <sys/stat.h>
#include <unistd.h>
#define EXPORT __attribute__((visibility("default")))
#ifdef __APPLE__
#define ENGINE_FILE "../Frameworks/seq4all-engine.dylib"
#else
#define ENGINE_FILE "seq4all-engine.so"
#endif
#define SLASH "/"
#define COPY "engine"
typedef pthread_mutex_t Mutex;
#define mutex_init(m) pthread_mutex_init(m, 0)
#define mutex_free(m) pthread_mutex_destroy(m)
#define mutex_lock(m) pthread_mutex_lock(m)
#define mutex_try(m) (pthread_mutex_trylock(m) == 0)
#define mutex_unlock(m) pthread_mutex_unlock(m)
typedef void *Lib;
#define lib_open(f) dlopen(f, RTLD_NOW | RTLD_LOCAL)
#define lib_fn(l) ((S4AEngineFn)dlsym(l, "s4a_engine"))
#define lib_close(l) dlclose(l)
#define ref_add(p) ((uint32_t)__atomic_add_fetch(p, 1, __ATOMIC_ACQ_REL))
#define ref_sub(p) ((uint32_t)__atomic_sub_fetch(p, 1, __ATOMIC_ACQ_REL))
#endif

#define CALL SMTG_STDMETHODCALLTYPE
#define OK Steinberg_kResultOk
#define NO Steinberg_kResultFalse
#define NOT_IMPL Steinberg_kNotImplemented
typedef Steinberg_tresult Res;
typedef Steinberg_int32 I32;
typedef Steinberg_uint32 U32;
static const Steinberg_TUID CID = SMTG_INLINE_UID(0x5345513A, 0x344B494D, 0x9D2C41B7, 0xA0E35C12);

typedef struct { Lib lib; const S4AEngine *e; char dir[700]; } Engine;
struct Plug {
    const Steinberg_Vst_IComponentVtbl *comp;
    const Steinberg_Vst_IAudioProcessorVtbl *proc;
    const Steinberg_Vst_IEditControllerVtbl *ctrl;
    const Steinberg_Vst_IProcessContextRequirementsVtbl *reqs;
    int32_t refs;
    Mutex gate, ui;
    Engine en;
    double rate;
    S4AEv in[1024], out[S4A_MAX_EV];
    uint8_t on[16][128];                                /* what the DAW believes is sounding (audio thread) */
    int swapped;                                        /* a state was loaded: the old engine cannot close its notes any more */
};
#define FROM(T, field, ptr) ((T *)((char *)(ptr) - offsetof(T, field)))

/* ----------------------------------------------------------------------------- a private copy of the engine --- */
static const char HERE = 0;
static int home(char *out, int n)                       /* the folder this library is in, with a slash */
{
#ifdef _WIN32
    HMODULE m = 0;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, &HERE, &m)) return 0;
    DWORD k = GetModuleFileNameA(m, out, (DWORD)n);
    if (!k || (int)k >= n) return 0;
#else
    Dl_info d;
    if (!dladdr(&HERE, &d) || !d.dli_fname || (int)strlen(d.dli_fname) >= n) return 0;
    strcpy(out, d.dli_fname);
#endif
    char *a = strrchr(out, '/'), *b = strrchr(out, '\\');
    if (b > a) a = b;
    if (!a) return 0;
    a[1] = 0;
    return 1;
}
static int copy_file(const char *from, const char *to)
{
    char b[65536];
    size_t n;
    int ok = 1;
    FILE *i = fopen(from, "rb"), *o = i ? fopen(to, "wb") : 0;
    if (o) while ((n = fread(b, 1, sizeof b, i)) > 0) if (fwrite(b, 1, n, o) != n) { ok = 0; break; }
    if (!i || !o || ferror(i)) ok = 0;
    if (i) fclose(i);
    if (o && fclose(o) != 0) ok = 0;
    return ok;
}
static int new_dir(char *d, int n)
{
#ifdef _WIN32
    static volatile LONG count;
    char t[MAX_PATH + 2];
    DWORD k = GetTempPathA(sizeof t, t);
    if (!k || k >= sizeof t) return 0;
    for (int i = 0; i < 100; i++) {
        snprintf(d, (size_t)n, "%sseq4all-%lu-%lu-%ld", t, GetCurrentProcessId(), GetTickCount(), InterlockedIncrement(&count));
        if (_mkdir(d) == 0) return 1;
    }
    return 0;
#else
    const char *t = getenv("TMPDIR");
    snprintf(d, (size_t)n, "%s/seq4all-XXXXXX", t && *t && strlen(t) < 500 ? t : "/tmp");
    return mkdtemp(d) != 0;
#endif
}
/* the only files the app writes there. A state may bring no other name */
static const char *const NAMED[] = {"port.conf", "autosave.bin"};
#define NFILES (2 + 100)
static void file_name(char *b, size_t n, int i) { if (i < 2) snprintf(b, n, "%s", NAMED[i]); else snprintf(b, n, "obj%02d.bin", i - 2); }
static void path_of(char *b, size_t n, const Engine *en, const char *file) { snprintf(b, n, "%s" SLASH "%s", en->dir, file); }
static void engine_free(Engine *en)
{
    char f[800], nm[24];
    if (en->e) en->e->close();
    if (en->lib) lib_close(en->lib);
    if (en->dir[0]) {
        for (int i = 0; i < NFILES; i++) { file_name(nm, sizeof nm, i); path_of(f, sizeof f, en, nm); remove(f); }
        path_of(f, sizeof f, en, COPY);
        remove(f);
#ifdef _WIN32
        _rmdir(en->dir);
#else
        rmdir(en->dir);
#endif
    }
    memset(en, 0, sizeof *en);
}
static int engine_load(Engine *en)                      /* the files of a state are already in en->dir */
{
    char from[1100], to[800];
    path_of(to, sizeof to, en, COPY);
    if (!home(from, 1000)) return 0;
    strcat(from, ENGINE_FILE);
    if (!copy_file(from, to)) return 0;
    en->lib = lib_open(to);
    S4AEngineFn f = en->lib ? lib_fn(en->lib) : 0;
    en->e = f ? f() : 0;
    if (!en->e || en->e->api != S4A_ENGINE_API) { en->e = 0; return 0; }
    en->e->open(en->dir);
    return 1;
}
static void engine_swap(Plug *p, Engine *to)            /* p gets `to`, and `to` what p had */
{
    Engine t;
    mutex_lock(&p->ui);
    mutex_lock(&p->gate);
    t = p->en;
    p->en = *to;
    *to = t;
    p->swapped = 1;
    mutex_unlock(&p->gate);
    mutex_unlock(&p->ui);
}

/* ----------------------------------------------------------------------------------------------- the state --- */
#define MAX_FILE (4 << 20)
static int st_write(struct Steinberg_IBStream *s, const void *b, int n)
{
    I32 w = 0;
    return n == 0 || (s->lpVtbl->write(s, (void *)b, n, &w) == OK && w == n);
}
static int st_read(struct Steinberg_IBStream *s, void *b, int n)
{
    int got = 0;
    while (got < n) {
        I32 r = 0;
        if (s->lpVtbl->read(s, (char *)b + got, n - got, &r) != OK || r <= 0) return 0;
        got += r;
    }
    return 1;
}
static void put32(uint8_t *b, uint32_t v) { for (int i = 0; i < 4; i++) b[i] = (uint8_t)(v >> (8 * i)); }
static uint32_t get32(const uint8_t *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }
/* "S4AV", version, then for every file: its number + 1, its size, its bytes; a 0 ends it */
static Res state_get(Plug *p, struct Steinberg_IBStream *s)
{
    uint8_t h[8] = {'S', '4', 'A', 'V'};
    int ok;
    char f[800], nm[24];
    if (!s) return Steinberg_kInvalidArgument;
    mutex_lock(&p->ui);
    if (!p->en.e) { mutex_unlock(&p->ui); return NO; }
    p->en.e->save();
    put32(h + 4, 1);
    ok = st_write(s, h, 8);
    for (int i = 0; ok && i < NFILES; i++) {
        file_name(nm, sizeof nm, i);
        path_of(f, sizeof f, &p->en, nm);
        FILE *in = fopen(f, "rb");
        if (!in) continue;
        fseek(in, 0, SEEK_END);
        long n = ftell(in);
        rewind(in);
        uint8_t *b = n >= 0 && n <= MAX_FILE ? malloc((size_t)n + 1) : 0;
        if (b && fread(b, 1, (size_t)n, in) == (size_t)n) {
            put32(h, (uint32_t)i + 1);
            put32(h + 4, (uint32_t)n);
            ok = st_write(s, h, 8) && st_write(s, b, (int)n);
        }
        free(b);
        fclose(in);
    }
    put32(h, 0);
    if (ok) ok = st_write(s, h, 4);
    mutex_unlock(&p->ui);
    return ok ? OK : NO;
}
static Res state_set(Plug *p, struct Steinberg_IBStream *s)
{
    uint8_t h[8];
    char f[800], nm[24];
    Engine en;
    int ok = 1;
    if (!s) return Steinberg_kInvalidArgument;
    if (!st_read(s, h, 8) || memcmp(h, "S4AV", 4) || get32(h + 4) != 1) return NO;
    memset(&en, 0, sizeof en);
    if (!new_dir(en.dir, sizeof en.dir)) return NO;
    for (;;) {
        if (!st_read(s, h, 4)) { ok = 0; break; }
        uint32_t i = get32(h), n;
        if (!i) break;
        if (i > NFILES || !st_read(s, h, 4) || (n = get32(h)) > MAX_FILE) { ok = 0; break; }
        uint8_t *b = malloc(n + 1u);
        file_name(nm, sizeof nm, (int)i - 1);
        path_of(f, sizeof f, &en, nm);
        FILE *o = b && st_read(s, b, (int)n) ? fopen(f, "wb") : 0;
        ok = o && fwrite(b, 1, n, o) == n;
        if (o && fclose(o) != 0) ok = 0;
        free(b);
        if (!ok) break;
    }
    if (ok) ok = engine_load(&en);
    if (ok) engine_swap(p, &en);                        /* a damaged state changes nothing */
    engine_free(&en);
    return ok ? OK : NO;
}

/* -------------------------------------------------------------------------------------- for the window --- */
const uint32_t *plug_frame(Plug *p, int w, int h, int force)
{
    const uint32_t *px = 0;                             /* stays valid: only this thread draws, and it holds the window */
    mutex_lock(&p->ui);
    if (p->en.e && w > 15 && h > 15) px = p->en.e->frame(w, h, force);
    mutex_unlock(&p->ui);
    return px;
}
int plug_key(Plug *p, int sym, int down)
{
    int r = 0;
    mutex_lock(&p->ui);
    if (p->en.e) r = p->en.e->key(sym, down);
    mutex_unlock(&p->ui);
    return r;
}
void plug_mouse(Plug *p, int what, int x, int y, int d)
{
    mutex_lock(&p->ui);
    if (p->en.e) p->en.e->mouse(what, x, y, d);
    mutex_unlock(&p->ui);
}
void plug_blur(Plug *p)
{
    mutex_lock(&p->ui);
    if (p->en.e) p->en.e->blur();
    mutex_unlock(&p->ui);
}

/* -------------------------------------------------------------------------------------------- FUnknown --- */
static int same(const Steinberg_TUID a, const Steinberg_TUID b) { return memcmp(a, b, 16) == 0; }
static U32 plug_add(Plug *p) { return ref_add(&p->refs); }
static U32 plug_release(Plug *p)
{
    U32 n = ref_sub(&p->refs);
    if (n) return n;
    engine_free(&p->en);
    mutex_free(&p->gate);
    mutex_free(&p->ui);
    free(p);
    return 0;
}
static Res plug_query(Plug *p, const Steinberg_TUID iid, void **obj)
{
    *obj = 0;
    if (same(iid, Steinberg_FUnknown_iid) || same(iid, Steinberg_IPluginBase_iid) || same(iid, Steinberg_Vst_IComponent_iid)) *obj = &p->comp;
    else if (same(iid, Steinberg_Vst_IAudioProcessor_iid)) *obj = &p->proc;
    else if (same(iid, Steinberg_Vst_IEditController_iid)) *obj = &p->ctrl;
    else if (same(iid, Steinberg_Vst_IProcessContextRequirements_iid)) *obj = &p->reqs;
    if (!*obj) return Steinberg_kNoInterface;
    plug_add(p);
    return OK;
}
#define UNKNOWN(pre, field)                                                                                              \
    static Res CALL pre##_query(void *t, const Steinberg_TUID iid, void **o) { return plug_query(FROM(Plug, field, t), iid, o); } \
    static U32 CALL pre##_add(void *t) { return plug_add(FROM(Plug, field, t)); }                                        \
    static U32 CALL pre##_release(void *t) { return plug_release(FROM(Plug, field, t)); }
UNKNOWN(comp, comp)
UNKNOWN(proc, proc)
UNKNOWN(ctrl, ctrl)
UNKNOWN(reqs, reqs)

static void wide(Steinberg_char16 *to, const char *s, int n) { int i = 0; for (; s[i] && i < n - 1; i++) to[i] = (Steinberg_char16)s[i]; to[i] = 0; }

/* ------------------------------------------------------------------------------------------ the component --- */
static Res plug_init(Plug *p)
{
    if (p->en.e) return OK;                             /* the controller is the same object */
    if (!new_dir(p->en.dir, sizeof p->en.dir)) { p->en.dir[0] = 0; return NO; }
    if (engine_load(&p->en)) return OK;
    engine_free(&p->en);
    return NO;
}
static Res plug_end(Plug *p)
{
    Engine none;
    memset(&none, 0, sizeof none);
    engine_swap(p, &none);
    engine_free(&none);
    return OK;
}
static Res CALL comp_init(void *t, struct Steinberg_FUnknown *c) { (void)c; return plug_init(FROM(Plug, comp, t)); }
static Res CALL comp_end(void *t) { return plug_end(FROM(Plug, comp, t)); }
static Res CALL comp_ctrl_id(void *t, Steinberg_TUID id) { (void)t; (void)id; return NOT_IMPL; }       /* the same object */
static Res CALL comp_io(void *t, Steinberg_Vst_IoMode m) { (void)t; (void)m; return NOT_IMPL; }
static I32 CALL comp_buses(void *t, Steinberg_Vst_MediaType type, Steinberg_Vst_BusDirection dir)
{
    (void)t;
    return type == Steinberg_Vst_MediaTypes_kEvent ? 1 : type == Steinberg_Vst_MediaTypes_kAudio && dir == Steinberg_Vst_BusDirections_kOutput;
}
static Res CALL comp_bus(void *t, Steinberg_Vst_MediaType type, Steinberg_Vst_BusDirection dir, I32 i, struct Steinberg_Vst_BusInfo *b)
{
    if (i < 0 || i >= comp_buses(t, type, dir) || !b) return Steinberg_kInvalidArgument;
    memset(b, 0, sizeof *b);
    b->mediaType = type;
    b->direction = dir;
    b->channelCount = type == Steinberg_Vst_MediaTypes_kEvent ? 16 : 2;
    b->busType = Steinberg_Vst_BusTypes_kMain;
    b->flags = Steinberg_Vst_BusInfo_BusFlags_kDefaultActive;
    wide(b->name, type == Steinberg_Vst_MediaTypes_kAudio ? "Silent" : dir == Steinberg_Vst_BusDirections_kInput ? "MIDI In" : "MIDI Out", 128);
    return OK;
}
static Res CALL comp_route(void *t, struct Steinberg_Vst_RoutingInfo *a, struct Steinberg_Vst_RoutingInfo *b) { (void)t; (void)a; (void)b; return NOT_IMPL; }
static Res CALL comp_bus_on(void *t, Steinberg_Vst_MediaType type, Steinberg_Vst_BusDirection dir, I32 i, Steinberg_TBool on)
{
    (void)on;
    return i >= 0 && i < comp_buses(t, type, dir) ? OK : Steinberg_kInvalidArgument;
}
static Res CALL comp_active(void *t, Steinberg_TBool on)
{
    Plug *p = FROM(Plug, comp, t);
    if (!on) {
        mutex_lock(&p->gate);
        if (p->en.e) p->en.e->silence();
        mutex_unlock(&p->gate);
    }
    return OK;
}
static Res CALL comp_set(void *t, struct Steinberg_IBStream *s) { return state_set(FROM(Plug, comp, t), s); }
static Res CALL comp_get(void *t, struct Steinberg_IBStream *s) { return state_get(FROM(Plug, comp, t), s); }
static const Steinberg_Vst_IComponentVtbl COMPONENT = {comp_query, comp_add, comp_release, comp_init, comp_end, comp_ctrl_id, comp_io, comp_buses, comp_bus, comp_route,
    comp_bus_on, comp_active, comp_set, comp_get};

/* ------------------------------------------------------------------------------------------ the processor --- */
static Res CALL proc_arrange(void *t, Steinberg_Vst_SpeakerArrangement *in, I32 ni, Steinberg_Vst_SpeakerArrangement *out, I32 no)
{
    (void)t; (void)in;
    return ni == 0 && no == 1 && out && out[0] == Steinberg_Vst_SpeakerArr_kStereo ? OK : NO;
}
static Res CALL proc_arrangement(void *t, Steinberg_Vst_BusDirection dir, I32 i, Steinberg_Vst_SpeakerArrangement *a)
{
    (void)t;
    if (dir != Steinberg_Vst_BusDirections_kOutput || i || !a) return Steinberg_kInvalidArgument;
    *a = Steinberg_Vst_SpeakerArr_kStereo;
    return OK;
}
static Res CALL proc_size(void *t, I32 s) { (void)t; return s == Steinberg_Vst_SymbolicSampleSizes_kSample32 || s == Steinberg_Vst_SymbolicSampleSizes_kSample64 ? OK : NO; }
static U32 CALL proc_latency(void *t) { (void)t; return 0; }
static U32 CALL proc_tail(void *t) { (void)t; return 0; }
static Res CALL proc_setup(void *t, struct Steinberg_Vst_ProcessSetup *s)
{
    if (!s || proc_size(t, s->symbolicSampleSize) != OK) return NO;
    FROM(Plug, proc, t)->rate = s->sampleRate;
    return OK;
}
static Res CALL proc_on(void *t, Steinberg_TBool on) { (void)t; (void)on; return OK; }
static int note_in(const struct Steinberg_Vst_Event *e, S4AEv *o)
{
    int off = e->type == Steinberg_Vst_Event_EventTypes_kNoteOffEvent;
    int ch = off ? e->Steinberg_Vst_Event_noteOff.channel : e->Steinberg_Vst_Event_noteOn.channel;
    int n = off ? e->Steinberg_Vst_Event_noteOff.pitch : e->Steinberg_Vst_Event_noteOn.pitch, v = off ? 0 : (int)(e->Steinberg_Vst_Event_noteOn.velocity * 127.0f + 0.5f);
    if ((!off && e->type != Steinberg_Vst_Event_EventTypes_kNoteOnEvent) || n < 0 || n > 127) return 0;
    if (!off && v < 1) v = 1;
    *o = (S4AEv){e->sampleOffset < 0 ? 0 : (uint32_t)e->sampleOffset, (uint8_t)((off ? 0x80 : 0x90) | (ch & 15)), (uint8_t)n, (uint8_t)(v > 127 ? 127 : v)};
    return 1;
}
static void event_out(Plug *p, struct Steinberg_Vst_IEventList *l, const S4AEv *m)
{
    struct Steinberg_Vst_Event e;
    int kind = m->st & 0xF0, ch = m->st & 15;
    memset(&e, 0, sizeof e);
    e.sampleOffset = (I32)m->at;
    if (kind == 0x90 || kind == 0x80) p->on[ch][m->a & 127] = kind == 0x90 && m->b;
    if (kind == 0x90 && m->b) {
        e.type = Steinberg_Vst_Event_EventTypes_kNoteOnEvent;
        e.Steinberg_Vst_Event_noteOn.channel = (Steinberg_int16)ch;
        e.Steinberg_Vst_Event_noteOn.pitch = m->a;
        e.Steinberg_Vst_Event_noteOn.velocity = (float)m->b / 127.0f;
        e.Steinberg_Vst_Event_noteOn.noteId = -1;
    } else if (kind == 0x90 || kind == 0x80) {
        e.type = Steinberg_Vst_Event_EventTypes_kNoteOffEvent;
        e.Steinberg_Vst_Event_noteOff.channel = (Steinberg_int16)ch;
        e.Steinberg_Vst_Event_noteOff.pitch = m->a;
        e.Steinberg_Vst_Event_noteOff.noteId = -1;
    } else {
        e.type = Steinberg_Vst_Event_EventTypes_kLegacyMIDICCOutEvent;
        e.Steinberg_Vst_Event_midiCCOut.channel = (Steinberg_int8)ch;
        if (kind == 0xB0) { e.Steinberg_Vst_Event_midiCCOut.controlNumber = m->a; e.Steinberg_Vst_Event_midiCCOut.value = (Steinberg_int8)m->b; }
        else if (kind == 0xE0) { e.Steinberg_Vst_Event_midiCCOut.controlNumber = 129; e.Steinberg_Vst_Event_midiCCOut.value = (Steinberg_int8)m->a; e.Steinberg_Vst_Event_midiCCOut.value2 = (Steinberg_int8)m->b; }
        else if (kind == 0xC0) { e.Steinberg_Vst_Event_midiCCOut.controlNumber = 130; e.Steinberg_Vst_Event_midiCCOut.value = (Steinberg_int8)m->a; }
        else return;
    }
    l->lpVtbl->addEvent(l, &e);
}
static Res CALL proc_run(void *t, struct Steinberg_Vst_ProcessData *d)
{
    Plug *p = FROM(Plug, proc, t);
    const struct Steinberg_Vst_ProcessContext *c;
    S4ABlock b = {0};
    int n_in = 0, n = 0, swapped;
    if (!d) return Steinberg_kInvalidArgument;
    for (I32 o = 0; o < d->numOutputs && d->outputs; o++) {
        struct Steinberg_Vst_AudioBusBuffers *a = &d->outputs[o];
        int wide_ = d->symbolicSampleSize == Steinberg_Vst_SymbolicSampleSizes_kSample64;
        void **ch = wide_ ? (void **)a->Steinberg_Vst_AudioBusBuffers_channelBuffers64 : (void **)a->Steinberg_Vst_AudioBusBuffers_channelBuffers32;
        for (I32 k = 0; ch && k < a->numChannels; k++) if (ch[k] && d->numSamples > 0) memset(ch[k], 0, (size_t)d->numSamples * (wide_ ? 8 : 4));
        a->silenceFlags = a->numChannels >= 64 ? ~(uint64_t)0 : ((uint64_t)1 << a->numChannels) - 1;
    }
    if (d->numSamples <= 0) return OK;                  /* only parameters, and there are none */
    if (!mutex_try(&p->gate)) return OK;                /* a state is being loaded */
    swapped = p->swapped;
    p->swapped = 0;
    if (p->en.e) {
        if (d->inputEvents) {
            I32 k = d->inputEvents->lpVtbl->getEventCount(d->inputEvents);
            for (I32 i = 0; i < k && n_in < 1024; i++) {
                struct Steinberg_Vst_Event e;
                if (d->inputEvents->lpVtbl->getEvent(d->inputEvents, i, &e) == OK && note_in(&e, &p->in[n_in])) n_in++;
            }
        }
        b.frames = d->numSamples;
        b.rate = p->rate > 0 ? p->rate : 44100;
        b.bpm = 120;
        c = d->processContext;
        if (c) {
            if (c->sampleRate > 0) b.rate = c->sampleRate;
            if (c->state & Steinberg_Vst_ProcessContext_StatesAndFlags_kTempoValid) b.bpm = c->tempo;
            b.playing = (c->state & Steinberg_Vst_ProcessContext_StatesAndFlags_kPlaying) != 0;
            b.beats = c->state & Steinberg_Vst_ProcessContext_StatesAndFlags_kProjectTimeMusicValid ? c->projectTimeMusic
                                                                                                   : (double)c->projectTimeSamples / b.rate * b.bpm / 60.0;
        }
        n = p->en.e->process(&b, p->in, n_in, p->out);
    }
    mutex_unlock(&p->gate);
    if (d->outputEvents) {
        if (swapped)
            for (int k = 0; k < 16 * 128; k++)
                if (p->on[k / 128][k % 128]) event_out(p, d->outputEvents, &(S4AEv){0, (uint8_t)(0x80 | k / 128), (uint8_t)(k % 128), 0});
        for (int i = 0; i < n; i++) event_out(p, d->outputEvents, &p->out[i]);
    }
    return OK;
}
static const Steinberg_Vst_IAudioProcessorVtbl PROCESSOR = {proc_query, proc_add, proc_release, proc_arrange, proc_arrangement, proc_size, proc_latency, proc_setup, proc_on,
    proc_run, proc_tail};
static U32 CALL reqs_get(void *t)
{
    (void)t;
    return Steinberg_Vst_IProcessContextRequirements_Flags_kNeedProjectTimeMusic | Steinberg_Vst_IProcessContextRequirements_Flags_kNeedTempo |
           Steinberg_Vst_IProcessContextRequirements_Flags_kNeedTransportState;
}
static const Steinberg_Vst_IProcessContextRequirementsVtbl REQS = {reqs_query, reqs_add, reqs_release, reqs_get};

/* --------------------------------------------------------------------------------------------- the window --- */
typedef struct {
    const Steinberg_IPlugViewVtbl *view;
    const Steinberg_IPlugViewContentScaleSupportVtbl *scale;
    int32_t refs;
    Plug *p;
    void *win;
    struct Steinberg_IPlugFrame *frame;
    int w, h;
    float sc;
} View;
static Res CALL view_removed(void *t)
{
    View *v = FROM(View, view, t);
    if (v->win) win_close(v->win);
    v->win = 0;
    return OK;
}
static U32 view_add_(View *v) { return ref_add(&v->refs); }
static U32 view_release_(View *v)
{
    U32 n = ref_sub(&v->refs);
    if (n) return n;
    view_removed(&v->view);
    plug_release(v->p);
    free(v);
    return 0;
}
static Res view_query_(View *v, const Steinberg_TUID iid, void **o)
{
    *o = 0;
    if (same(iid, Steinberg_FUnknown_iid) || same(iid, Steinberg_IPlugView_iid)) *o = &v->view;
    else if (same(iid, Steinberg_IPlugViewContentScaleSupport_iid)) *o = &v->scale;
    if (!*o) return Steinberg_kNoInterface;
    view_add_(v);
    return OK;
}
#define UNKNOWN_V(pre, field)                                                                                            \
    static Res CALL pre##_query(void *t, const Steinberg_TUID iid, void **o) { return view_query_(FROM(View, field, t), iid, o); } \
    static U32 CALL pre##_add(void *t) { return view_add_(FROM(View, field, t)); }                                       \
    static U32 CALL pre##_release(void *t) { return view_release_(FROM(View, field, t)); }
UNKNOWN_V(view, view)
UNKNOWN_V(scale, scale)
static Res CALL view_type(void *t, Steinberg_FIDString s) { (void)t; return s && !strcmp(s, WIN_TYPE) ? OK : NO; }
static Res CALL view_attached(void *t, void *parent, Steinberg_FIDString type)
{
    View *v = FROM(View, view, t);
    if (!parent || v->win || view_type(t, type) != OK) return NO;
    v->win = win_open(v->p, parent, v->w, v->h, v->frame);
    return v->win ? OK : NO;
}
static Res CALL view_wheel(void *t, float d) { (void)t; (void)d; return NO; }          /* these come to the window itself */
static Res CALL view_key(void *t, Steinberg_char16 k, Steinberg_int16 c, Steinberg_int16 m) { (void)t; (void)k; (void)c; (void)m; return NO; }
static Res CALL view_get(void *t, struct Steinberg_ViewRect *r)
{
    View *v = FROM(View, view, t);
    if (!r) return Steinberg_kInvalidArgument;
    *r = (struct Steinberg_ViewRect){0, 0, v->w, v->h};
    return OK;
}
static Res CALL view_size(void *t, struct Steinberg_ViewRect *r)
{
    View *v = FROM(View, view, t);
    if (!r) return Steinberg_kInvalidArgument;
    v->w = r->right - r->left;
    v->h = r->bottom - r->top;
    if (v->win) win_size(v->win, v->w, v->h);
    return OK;
}
static Res CALL view_focus(void *t, Steinberg_TBool on) { if (!on) plug_blur(FROM(View, view, t)->p); return OK; }
static Res CALL view_frame(void *t, struct Steinberg_IPlugFrame *f) { FROM(View, view, t)->frame = f; return OK; }
static Res CALL view_resizes(void *t) { (void)t; return OK; }
static Res CALL view_check(void *t, struct Steinberg_ViewRect *r)
{
    View *v = FROM(View, view, t);
    int w = (int)(480 * v->sc), h = (int)(400 * v->sc);
    if (!r) return Steinberg_kInvalidArgument;
    if (r->right - r->left < w) r->right = r->left + w;
    if (r->bottom - r->top < h) r->bottom = r->top + h;
    return OK;
}
static const Steinberg_IPlugViewVtbl VIEW = {view_query, view_add, view_release, view_type, view_attached, view_removed, view_wheel, view_key, view_key, view_get,
    view_size, view_focus, view_frame, view_resizes, view_check};
static Res CALL scale_set(void *t, Steinberg_IPlugViewContentScaleSupport_ScaleFactor f)
{
    View *v = FROM(View, scale, t);
#ifdef __APPLE__
    (void)v; (void)f;                                   /* a Mac counts in points */
    return NO;
#else
    if (f < 0.5f || f > 8 || f == v->sc) return OK;
    v->w = (int)((float)v->w * f / v->sc + 0.5f);
    v->h = (int)((float)v->h * f / v->sc + 0.5f);
    v->sc = f;
    if (v->frame && v->win) {
        struct Steinberg_ViewRect r = {0, 0, v->w, v->h};
        v->frame->lpVtbl->resizeView(v->frame, (struct Steinberg_IPlugView *)&v->view, &r);
    }
    return OK;
#endif
}
static const Steinberg_IPlugViewContentScaleSupportVtbl SCALE = {scale_query, scale_add, scale_release, scale_set};

/* ------------------------------------------------------------------------------------------ the controller --- */
static Res CALL ctrl_init(void *t, struct Steinberg_FUnknown *c) { (void)c; return plug_init(FROM(Plug, ctrl, t)); }
static Res CALL ctrl_end(void *t) { return plug_end(FROM(Plug, ctrl, t)); }
static Res CALL ctrl_state(void *t, struct Steinberg_IBStream *s) { (void)t; (void)s; return OK; }      /* the component's is all there is */
static I32 CALL ctrl_count(void *t) { (void)t; return 0; }
static Res CALL ctrl_info(void *t, I32 i, struct Steinberg_Vst_ParameterInfo *o) { (void)t; (void)i; (void)o; return Steinberg_kInvalidArgument; }
static Res CALL ctrl_str(void *t, Steinberg_Vst_ParamID i, double v, Steinberg_Vst_String128 s) { (void)t; (void)i; (void)v; (void)s; return Steinberg_kInvalidArgument; }
static Res CALL ctrl_val(void *t, Steinberg_Vst_ParamID i, Steinberg_Vst_TChar *s, double *v) { (void)t; (void)i; (void)s; (void)v; return Steinberg_kInvalidArgument; }
static double CALL ctrl_plain(void *t, Steinberg_Vst_ParamID i, double v) { (void)t; (void)i; return v; }
static double CALL ctrl_norm(void *t, Steinberg_Vst_ParamID i) { (void)t; (void)i; return 0; }
static Res CALL ctrl_put(void *t, Steinberg_Vst_ParamID i, double v) { (void)t; (void)i; (void)v; return Steinberg_kInvalidArgument; }
static Res CALL ctrl_handler(void *t, struct Steinberg_Vst_IComponentHandler *h) { (void)t; (void)h; return OK; }
static struct Steinberg_IPlugView *CALL ctrl_view(void *t, Steinberg_FIDString name)
{
    View *v;
    if (!name || strcmp(name, "editor") || !(v = calloc(1, sizeof *v))) return 0;
    v->view = &VIEW;
    v->scale = &SCALE;
    v->refs = 1;
    v->p = FROM(Plug, ctrl, t);
    v->w = 860;
    v->h = 690;
    v->sc = 1;
    plug_add(v->p);
    return (struct Steinberg_IPlugView *)&v->view;
}
static const Steinberg_Vst_IEditControllerVtbl CONTROLLER = {ctrl_query, ctrl_add, ctrl_release, ctrl_init, ctrl_end, ctrl_state, ctrl_state, ctrl_state, ctrl_count, ctrl_info,
    ctrl_str, ctrl_val, ctrl_plain, ctrl_plain, ctrl_norm, ctrl_put, ctrl_handler, ctrl_view};

/* --------------------------------------------------------------------------------------------- the factory --- */
static Res CALL fac_query(void *t, const Steinberg_TUID iid, void **o)
{
    int ok = same(iid, Steinberg_FUnknown_iid) || same(iid, Steinberg_IPluginFactory_iid) || same(iid, Steinberg_IPluginFactory2_iid) || same(iid, Steinberg_IPluginFactory3_iid);
    *o = ok ? t : 0;
    return ok ? OK : Steinberg_kNoInterface;
}
static U32 CALL fac_ref(void *t) { (void)t; return 1; }                                /* it is static */
static Res CALL fac_info(void *t, struct Steinberg_PFactoryInfo *i)
{
    (void)t;
    memset(i, 0, sizeof *i);
    strcpy(i->vendor, "Kim Schultz");
    strcpy(i->url, "https://kimschultz.com.br");
    i->flags = Steinberg_PFactoryInfo_FactoryFlags_kUnicode;
    return OK;
}
static I32 CALL fac_count(void *t) { (void)t; return 1; }
static Res CALL fac_class(void *t, I32 n, struct Steinberg_PClassInfo *i)
{
    (void)t;
    if (n || !i) return Steinberg_kInvalidArgument;
    memset(i, 0, sizeof *i);
    memcpy(i->cid, CID, 16);
    i->cardinality = Steinberg_PClassInfo_ClassCardinality_kManyInstances;
    strcpy(i->category, "Audio Module Class");
    strcpy(i->name, "seq4all");
    return OK;
}
static Res CALL fac_class2(void *t, I32 n, struct Steinberg_PClassInfo2 *i)
{
    struct Steinberg_PClassInfo a;
    if (!i || fac_class(t, n, &a) != OK) return Steinberg_kInvalidArgument;
    memset(i, 0, sizeof *i);
    memcpy(i->cid, a.cid, 16);
    i->cardinality = a.cardinality;
    strcpy(i->category, a.category);
    strcpy(i->name, a.name);
    strcpy(i->subCategories, "Instrument");
    strcpy(i->vendor, "Kim Schultz");
    strcpy(i->version, S4A_PLUGIN_VERSION);
    strcpy(i->sdkVersion, "VST 3.8.1");
    return OK;
}
static Res CALL fac_classw(void *t, I32 n, struct Steinberg_PClassInfoW *i)
{
    struct Steinberg_PClassInfo2 a;
    if (!i || fac_class2(t, n, &a) != OK) return Steinberg_kInvalidArgument;
    memset(i, 0, sizeof *i);
    memcpy(i->cid, a.cid, 16);
    i->cardinality = a.cardinality;
    strcpy(i->category, a.category);
    strcpy(i->subCategories, a.subCategories);
    wide(i->name, a.name, 64);
    wide(i->vendor, a.vendor, 64);
    wide(i->version, a.version, 64);
    wide(i->sdkVersion, a.sdkVersion, 64);
    return OK;
}
static Res CALL fac_create(void *t, Steinberg_FIDString cid, Steinberg_FIDString iid, void **o)
{
    Plug *p;
    Res r;
    (void)t;
    *o = 0;
    if (!same(cid, CID) || !(p = calloc(1, sizeof *p))) return Steinberg_kNoInterface;
    p->comp = &COMPONENT;
    p->proc = &PROCESSOR;
    p->ctrl = &CONTROLLER;
    p->reqs = &REQS;
    p->refs = 1;
    mutex_init(&p->gate);
    mutex_init(&p->ui);
    r = plug_query(p, iid, o);
    plug_release(p);
    return r;
}
static Res CALL fac_context(void *t, struct Steinberg_FUnknown *c) { (void)t; (void)c; return OK; }
static const Steinberg_IPluginFactory3Vtbl FAC = {fac_query, fac_ref, fac_ref, fac_info, fac_count, fac_class, fac_create, fac_class2, fac_classw, fac_context};
static const Steinberg_IPluginFactory3Vtbl *const FACTORY = &FAC;
EXPORT void *CALL GetPluginFactory(void) { return (void *)&FACTORY; }
#if defined(_WIN32)
EXPORT int InitDll(void) { return 1; }
EXPORT int ExitDll(void) { return 1; }
#elif defined(__APPLE__)
EXPORT int bundleEntry(void *b) { (void)b; return 1; }
EXPORT int bundleExit(void) { return 1; }
#else
EXPORT int ModuleEntry(void *m) { (void)m; return 1; }
EXPORT int ModuleExit(void) { return 1; }
#endif
