/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * midi_win: Windows MIDI (WinMM). A port that is plugged in later is found within two seconds. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include "r36.h"

#define MAXN 24
typedef struct { char name[MAXPNAMELEN * 3]; } MNode;
static MNode outs[MAXN], ins[MAXN];
static int n_out, n_in, out_sel = -1, in_sel = -1, out_cur = -1, in_cur = -1;     /* -1 auto, -2 none */
static HMIDIOUT hout;
static HMIDIIN hin;
static uint32_t sent, scan_ms;
#define RB 1024
static volatile DWORD rb[RB];
static volatile LONG rb_head, rb_tail;                  /* Windows' own thread writes, the timing thread reads */

static void utf8(char *out, int n, const WCHAR *w) { if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, out, n, 0, 0)) snprintf(out, (size_t)n, "MIDI"); }
static void scan(void)
{
    MIDIOUTCAPSW o;
    MIDIINCAPSW i;
    UINT no = midiOutGetNumDevs(), ni = midiInGetNumDevs();
    n_out = n_in = 0;
    for (UINT k = 0; k < no && n_out < MAXN; k++) {
        if (midiOutGetDevCapsW(k, &o, sizeof o) != MMSYSERR_NOERROR) snprintf(outs[n_out].name, sizeof outs[0].name, "PORT %u", k + 1);
        else utf8(outs[n_out].name, sizeof outs[0].name, o.szPname);
        n_out++;
    }
    for (UINT k = 0; k < ni && n_in < MAXN; k++) {
        if (midiInGetDevCapsW(k, &i, sizeof i) != MMSYSERR_NOERROR) snprintf(ins[n_in].name, sizeof ins[0].name, "PORT %u", k + 1);
        else utf8(ins[n_in].name, sizeof ins[0].name, i.szPname);
        n_in++;
    }
    scan_ms = r36_ms() | 1u;
}
static void CALLBACK in_proc(HMIDIIN h, UINT msg, DWORD_PTR ref, DWORD_PTR p1, DWORD_PTR p2)
{
    LONG head = rb_head, next = (head + 1) % RB;
    (void)h; (void)ref; (void)p2;
    if (msg != MIM_DATA || next == rb_tail) return;
    rb[head] = (DWORD)p1;
    InterlockedExchange(&rb_head, next);
}
static void out_close(void) { if (hout) { midiOutReset(hout); midiOutClose(hout); } hout = 0; out_cur = -1; }
static void in_close(void) { if (hin) { midiInStop(hin); midiInReset(hin); midiInClose(hin); } hin = 0; in_cur = -1; }
int midi_out_open(int idx)
{
    const char *env = getenv("S4A_MIDI_OUT");
    out_close();
    out_sel = env && !strcmp(env, "none") ? -2 : idx;
    if (out_sel == -2) return -1;
    if (!n_out) scan();
    /* auto: the first real port. Windows' own GS synth is always port 0, and late: only when it is alone */
    for (int k = idx >= 0 ? idx : n_out > 1 && strstr(outs[0].name, "GS Wavetable") ? 1 : 0; k < n_out; k++) {
        if (midiOutOpen(&hout, (UINT)k, 0, 0, CALLBACK_NULL) == MMSYSERR_NOERROR) { out_cur = k; r36_log("midi out: %s", outs[k].name); return k; }
        hout = 0;
        if (idx >= 0) break;
    }
    return -1;
}
int midi_in_open(int idx)
{
    const char *env = getenv("S4A_MIDI_IN");
    in_close();
    in_sel = env && !strcmp(env, "none") ? -2 : idx;
    if (in_sel == -2) return -1;
    if (!n_in) scan();
    for (int k = idx >= 0 ? idx : 0; k < n_in; k++) {
        if (midiInOpen(&hin, (UINT)k, (DWORD_PTR)in_proc, 0, CALLBACK_FUNCTION) == MMSYSERR_NOERROR) {
            midiInStart(hin);
            in_cur = k;
            r36_log("midi in: %s", ins[k].name);
            return k;
        }
        hin = 0;
        if (idx >= 0) break;
    }
    return -1;
}
void midi_sys_init(void) { scan(); midi_out_open(-1); midi_in_open(-1); }
void midi_sys_shutdown(void) { out_close(); in_close(); }
void midi_watch(void)
{
    if ((int32_t)(r36_ms() - scan_ms) < 2000) return;
    scan_ms = r36_ms() | 1u;
    if ((int)midiOutGetNumDevs() == n_out && (int)midiInGetNumDevs() == n_in) return;
    shell_lock();
    int o = out_sel, i = in_sel;
    scan();
    if (o != -2) midi_out_open(o);
    if (i != -2) midi_in_open(i);
    shell_unlock();
}
void midi_poll(void)
{
    while (rb_tail != rb_head) {
        DWORD m = rb[rb_tail];
        uint8_t s = (uint8_t)m, b[3];
        InterlockedExchange(&rb_tail, (rb_tail + 1) % RB);
        int n = midi_pack(b, s, (uint8_t)(m >> 8), (uint8_t)(m >> 16));
        for (int k = 0; k < n; k++) midi_byte(b[k]);
    }
}
void midi_out(uint32_t ports, uint8_t st, uint8_t a, uint8_t b)
{
    if (!(ports & S4A_PORT_USB) || !hout) return;
    midiOutShortMsg(hout, (DWORD)st | (DWORD)a << 8 | (DWORD)b << 16);
    sent++;
}
int midi_out_count(void) { return n_out; }
int midi_in_count(void) { return n_in; }
const char *midi_out_name(int i) { return i >= 0 && i < n_out ? outs[i].name : "-"; }
const char *midi_in_name(int i) { return i >= 0 && i < n_in ? ins[i].name : "-"; }
int midi_out_current(void) { return out_cur; }
int midi_in_current(void) { return in_cur; }
uint32_t midi_out_sent(void) { return sent; }
#endif
