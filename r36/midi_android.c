/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * midi_android: Android's MIDI service, through platform/android/Midi.java. Opening a device takes Android a moment and
 * ends on another thread, so what is open is asked for four times a second and kept here. */
#ifdef __ANDROID__
#include <jni.h>
#include <SDL_system.h>
#include "r36.h"

#define MAXN 24
static char outs[MAXN][64], ins[MAXN][64];
static int n_out, n_in, out_sel = -1, in_sel = -1, out_cur = -1, in_cur = -1, changes = -1;     /* -1 auto, -2 none */
static uint32_t sent, watch_ms;
static jclass cls;
static jmethodID m_list, m_open, m_state, m_changes, m_send;
#define RB 8192                                         /* Android's MIDI thread writes, the timing thread reads */
static uint8_t rb[RB];
static SDL_atomic_t rb_head, rb_tail;

static JNIEnv *jni(void) { return cls ? (JNIEnv *)SDL_AndroidGetJNIEnv() : 0; }
static void clear(JNIEnv *e) { if ((*e)->ExceptionCheck(e)) { (*e)->ExceptionDescribe(e); (*e)->ExceptionClear(e); } }
JNIEXPORT void JNICALL Java_br_com_kimschultz_seq4all_Midi_received(JNIEnv *e, jclass c, jbyteArray a, jint from, jint n)
{
    (void)c;
    while (n > 0) {
        jbyte b[256];
        int k = n < 256 ? n : 256, head = SDL_AtomicGet(&rb_head);
        (*e)->GetByteArrayRegion(e, a, from, k, b);
        if ((*e)->ExceptionCheck(e)) { (*e)->ExceptionClear(e); return; }
        for (int i = 0; i < k; i++) {
            int next = (head + 1) % RB;
            if (next == SDL_AtomicGet(&rb_tail)) break;
            rb[head] = (uint8_t)b[i];
            head = next;
        }
        SDL_AtomicSet(&rb_head, head);
        from += k;
        n -= k;
    }
}
static int list(JNIEnv *e, int out, char to[][64])
{
    jobjectArray a = (jobjectArray)(*e)->CallStaticObjectMethod(e, cls, m_list, (jboolean)out);
    int n = 0;
    clear(e);
    if (!a) return 0;
    for (int i = 0; i < (*e)->GetArrayLength(e, a) && n < MAXN; i++) {
        jstring s = (jstring)(*e)->GetObjectArrayElement(e, a, i);
        const char *u = s ? (*e)->GetStringUTFChars(e, s, 0) : 0;
        snprintf(to[n++], 64, "%s", u ? u : "MIDI");
        if (u) (*e)->ReleaseStringUTFChars(e, s, u);
        if (s) (*e)->DeleteLocalRef(e, s);
    }
    (*e)->DeleteLocalRef(e, a);
    return n;
}
static void state(JNIEnv *e)
{
    jint s = (*e)->CallStaticIntMethod(e, cls, m_state);        /* what is open: (out + 1) << 8 | (in + 1) */
    clear(e);
    out_cur = (s >> 8 & 255) - 1;
    in_cur = (s & 255) - 1;
    if (out_cur >= n_out) out_cur = -1;
    if (in_cur >= n_in) in_cur = -1;
}
static int open_port(int out, int idx)
{
    const char *env = getenv(out ? "S4A_MIDI_OUT" : "S4A_MIDI_IN");
    int *sel = out ? &out_sel : &in_sel, n = out ? n_out : n_in, k;
    JNIEnv *e = jni();
    *sel = env && !strcmp(env, "none") ? -2 : idx;
    if (!e) return -1;
    /* auto: Midi.java lists what is plugged in first, and OTHER APPS last */
    k = *sel == -2 ? -1 : *sel < 0 ? (n ? 0 : -1) : *sel < n ? *sel : -1;
    (*e)->CallStaticVoidMethod(e, cls, m_open, (jboolean)out, (jint)k);
    clear(e);
    state(e);
    if (k >= 0) r36_log("midi %s: %s", out ? "out" : "in", out ? outs[k] : ins[k]);
    return k;
}
int midi_out_open(int idx) { return open_port(1, idx); }
int midi_in_open(int idx) { return open_port(0, idx); }

static int by_name(char names[][64], int n, const char *want)
{
    for (int i = 0; i < n; i++) if (!strcmp(names[i], want)) return i;
    return -1;
}
static void scan(JNIEnv *e)                             /* a chosen device keeps its choice when another one comes or goes */
{
    char o[64] = "", i[64] = "";
    if (out_sel >= 0 && out_sel < n_out) snprintf(o, sizeof o, "%s", outs[out_sel]);
    if (in_sel >= 0 && in_sel < n_in) snprintf(i, sizeof i, "%s", ins[in_sel]);
    n_out = list(e, 1, outs);
    n_in = list(e, 0, ins);
    if (o[0] && by_name(outs, n_out, o) >= 0) out_sel = by_name(outs, n_out, o);
    if (i[0] && by_name(ins, n_in, i) >= 0) in_sel = by_name(ins, n_in, i);
}
void midi_sys_init(void)
{
    JNIEnv *e = (JNIEnv *)SDL_AndroidGetJNIEnv();
    jobject act = e ? (jobject)SDL_AndroidGetActivity() : 0;
    jclass a;
    if (!act) return;
    if (cls) { (*e)->DeleteGlobalRef(e, cls); cls = 0; }
    n_out = n_in = 0;
    out_sel = in_sel = out_cur = in_cur = -1;
    a = (*e)->GetObjectClass(e, act);                   /* the app's own class loader: FindClass does not see it from here */
    jmethodID get = (*e)->GetMethodID(e, a, "midiClass", "()Ljava/lang/Class;");
    jclass c = get ? (jclass)(*e)->CallObjectMethod(e, act, get) : 0;
    clear(e);
    if (c) {
        m_list = (*e)->GetStaticMethodID(e, c, "list", "(Z)[Ljava/lang/String;");
        m_open = (*e)->GetStaticMethodID(e, c, "open", "(ZI)V");
        m_state = (*e)->GetStaticMethodID(e, c, "state", "()I");
        m_changes = (*e)->GetStaticMethodID(e, c, "changes", "()I");
        m_send = (*e)->GetStaticMethodID(e, c, "send", "(II)V");
        clear(e);
        if (m_list && m_open && m_state && m_changes && m_send) cls = (jclass)(*e)->NewGlobalRef(e, c);
        (*e)->DeleteLocalRef(e, c);
    }
    (*e)->DeleteLocalRef(e, a);
    (*e)->DeleteLocalRef(e, act);
    if (!cls) { r36_log("no MIDI: Midi.java is missing"); return; }
    changes = (*e)->CallStaticIntMethod(e, cls, m_changes);
    clear(e);
    scan(e);
    midi_out_open(-1);
    midi_in_open(-1);
}
void midi_sys_shutdown(void)
{
    JNIEnv *e = jni();
    if (!e) return;
    for (int out = 0; out < 2; out++) { (*e)->CallStaticVoidMethod(e, cls, m_open, (jboolean)out, (jint)-1); clear(e); }
    out_cur = in_cur = -1;
}
void midi_watch(void)
{
    JNIEnv *e = jni();
    if (!e || (int32_t)(r36_ms() - watch_ms) < 250) return;
    watch_ms = r36_ms();
    int now = (*e)->CallStaticIntMethod(e, cls, m_changes), o = out_cur, i = in_cur;
    clear(e);
    shell_lock();
    if (now != changes) {
        changes = now;
        scan(e);
        if (out_sel != -2) midi_out_open(out_sel);
        if (in_sel != -2) midi_in_open(in_sel);
    }
    state(e);
    if (o != out_cur || i != in_cur) ui_mark_dirty();
    shell_unlock();
}
void midi_poll(void)
{
    int tail = SDL_AtomicGet(&rb_tail);
    while (tail != SDL_AtomicGet(&rb_head)) {
        uint8_t b = rb[tail];
        tail = (tail + 1) % RB;
        SDL_AtomicSet(&rb_tail, tail);
        midi_byte(b);
    }
}
void midi_out(uint32_t ports, uint8_t st, uint8_t a, uint8_t b)
{
    uint8_t m[3];
    JNIEnv *e;
    if (!(ports & S4A_PORT_USB) || out_cur < 0 || !(e = jni())) return;
    int n = midi_pack(m, st, a, b);
    (*e)->CallStaticVoidMethod(e, cls, m_send, (jint)(st | a << 8 | b << 16), (jint)n);
    clear(e);
    sent++;
}
int midi_out_count(void) { return n_out; }
int midi_in_count(void) { return n_in; }
const char *midi_out_name(int i) { return i >= 0 && i < n_out ? outs[i] : "-"; }
const char *midi_in_name(int i) { return i >= 0 && i < n_in ? ins[i] : "-"; }
int midi_out_current(void) { return out_cur; }
int midi_in_current(void) { return in_cur; }
uint32_t midi_out_sent(void) { return sent; }
#endif
