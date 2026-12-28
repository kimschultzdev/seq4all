/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * midi_mac.c: CoreMIDI for the Mac build. Same API as the Linux raw-MIDI backend: the settings list every source
 * and destination, the core sends through pf_midi, and input is learned the same way. No ALSA, no /dev nodes. */
#define Rect MacRect
#include <CoreMIDI/CoreMIDI.h>
#include <CoreFoundation/CoreFoundation.h>
#undef Rect
#include <pthread.h>
#include "r36.h"

#define MAXN 24
typedef struct { MIDIEndpointRef ep; char name[64]; } MNode;
static MNode outs[MAXN], ins[MAXN];
static int n_out, n_in;
static MIDIClientRef client;
static MIDIPortRef in_port, out_port;
static MIDIEndpointRef out_ep, in_ep;
static int out_sel = -1, in_sel = -1;   /* -1 auto, -2 none */
static uint32_t activity_ms, sent_count, scan_ms;
static char last_text[40];
static int learn_arm;
static uint8_t in_st, in_d[2], in_nd, in_sx;

#define RB 4096
static uint8_t rb[RB];
static int rb_head, rb_tail;
static pthread_mutex_t rb_mu = PTHREAD_MUTEX_INITIALIZER;

static void midi_byte(uint8_t b);

static void endpoint_name(MIDIEndpointRef ep, char *out, size_t n)
{
    CFStringRef s = NULL;
    out[0] = 0;
    if (MIDIObjectGetStringProperty(ep, kMIDIPropertyDisplayName, &s) == noErr && s) {
        CFStringGetCString(s, out, (CFIndex)n, kCFStringEncodingUTF8);
        CFRelease(s);
    }
    if (!out[0]) snprintf(out, n, "MIDI ENDPOINT");
}
static void scan_nodes(void)
{
    n_out = n_in = 0;
    ItemCount n = MIDIGetNumberOfDestinations();
    for (ItemCount i = 0; i < n && n_out < MAXN; i++) {
        outs[n_out].ep = MIDIGetDestination(i);
        endpoint_name(outs[n_out].ep, outs[n_out].name, sizeof outs[n_out].name);
        n_out++;
    }
    n = MIDIGetNumberOfSources();
    for (ItemCount i = 0; i < n && n_in < MAXN; i++) {
        ins[n_in].ep = MIDIGetSource(i);
        endpoint_name(ins[n_in].ep, ins[n_in].name, sizeof ins[n_in].name);
        n_in++;
    }
    scan_ms = r36_ms() | 1u;
}
int midi_out_count(void) { return n_out; }
int midi_in_count(void) { return n_in; }
const char *midi_out_name(int i) { return i >= 0 && i < n_out ? outs[i].name : "-"; }
const char *midi_in_name(int i) { return i >= 0 && i < n_in ? ins[i].name : "-"; }
int midi_out_current(void) { return out_ep ? (out_sel >= 0 ? out_sel : 0) : -1; }
int midi_in_current(void) { return in_ep ? (in_sel >= 0 ? in_sel : 0) : -1; }
uint32_t midi_activity(void) { return activity_ms; }
uint32_t midi_out_sent(void) { return sent_count; }
const char *midi_last_text(void) { return last_text; }
int midi_writable_node(int i) { return i >= 0 && i < n_out; }
int midi_readable_node(int i) { return i >= 0 && i < n_in; }

static void input_proc(const MIDIPacketList *list, void *ref, void *src)
{
    (void)ref; (void)src;
    const MIDIPacket *p = &list->packet[0];
    pthread_mutex_lock(&rb_mu);
    for (UInt32 i = 0; i < list->numPackets; i++) {
        for (UInt16 k = 0; k < p->length; k++) {
            int next = (rb_head + 1) % RB;
            if (next == rb_tail) break;
            rb[rb_head] = p->data[k];
            rb_head = next;
        }
        p = MIDIPacketNext(p);
    }
    pthread_mutex_unlock(&rb_mu);
}
int midi_out_open(int idx)
{
    const char *env = getenv("S4A_MIDI_OUT");
    if (env && *env) {
        if (!strcmp(env, "none")) { out_sel = -2; out_ep = 0; return -1; }
        /* a path is the Linux backend's world; on the Mac just use the default port */
    }
    out_sel = idx;
    if (idx == -2) { out_ep = 0; return -1; }
    if (!n_out) scan_nodes();
    if (idx < 0) {
        idx = n_out ? 0 : -1;
        out_sel = -1;
    }
    if (idx < 0 || idx >= n_out) { out_ep = 0; return -1; }
    out_ep = outs[idx].ep;
    out_sel = idx;
    r36_log("midi out: %s", outs[idx].name);
    return idx;
}
int midi_in_open(int idx)
{
    const char *env = getenv("S4A_MIDI_IN");
    if (env && *env && !strcmp(env, "none")) { in_sel = -2; in_ep = 0; return -1; }
    in_sel = idx;
    if (idx == -2) { in_ep = 0; return -1; }
    if (!n_in) scan_nodes();
    if (idx < 0) { idx = n_in ? 0 : -1; in_sel = -1; }
    if (idx < 0 || idx >= n_in) { in_ep = 0; return -1; }
    if (in_ep) MIDIPortDisconnectSource(in_port, in_ep);
    in_ep = ins[idx].ep;
    MIDIPortConnectSource(in_port, in_ep, NULL);
    in_sel = idx;
    r36_log("midi in: %s", ins[idx].name);
    return idx;
}
void midi_rescan(void)
{
    scan_nodes();
    if (!out_ep && out_sel != -2) midi_out_open(out_sel >= 0 ? out_sel : -1);
    if (!in_ep && in_sel != -2) midi_in_open(in_sel >= 0 ? in_sel : -1);
}
void midi_init(void)
{
    MIDIClientCreate(CFSTR("seq4all"), NULL, NULL, &client);
    MIDIInputPortCreate(client, CFSTR("seq4all in"), input_proc, NULL, &in_port);
    MIDIOutputPortCreate(client, CFSTR("seq4all out"), &out_port);
    scan_nodes();
    midi_out_open(-1);
    midi_in_open(-1);
}
void midi_shutdown(void)
{
    if (in_ep && in_port) MIDIPortDisconnectSource(in_port, in_ep);
    if (in_port) { MIDIPortDispose(in_port); in_port = 0; }
    if (out_port) { MIDIPortDispose(out_port); out_port = 0; }
    if (client) { MIDIClientDispose(client); client = 0; }
    in_ep = out_ep = 0;
}
void midi_test_bytes(const char *hex)
{
    char *e;
    long v;
    while (*hex && (v = strtol(hex, &e, 16), e != hex)) { midi_byte((uint8_t)v); hex = e; }
}
void midi_out(uint32_t ports, uint8_t st, uint8_t d1, uint8_t d2)
{
    uint8_t m[3];
    int n = 1;
    if (!(ports & S4A_PORT_USB) || !out_port || !out_ep) return;
    if (st < 0xF0u) {
        m[0] = st; m[1] = d1;
        n = ((st & 0xF0u) == 0xC0u || (st & 0xF0u) == 0xD0u) ? 2 : 3;
        if (n == 3) m[2] = d2;
    } else if (st == 0xF2u) { m[0] = st; m[1] = d1; m[2] = d2; n = 3; }
    else if (st == 0xF1u || st == 0xF3u) { m[0] = st; m[1] = d1; n = 2; }
    else m[0] = st;
    {
        union { MIDIPacketList list; Byte bytes[256]; } pkt;
        MIDIPacket *p = MIDIPacketListInit(&pkt.list);
        p = MIDIPacketListAdd(&pkt.list, sizeof pkt.bytes, p, 0, (ByteCount)n, m);
        if (p) { MIDISend(out_port, out_ep, &pkt.list); sent_count++; }
    }
}
void midi_send_note(int ch, int note, int vel, int on) { midi_out(S4A_PORT_USB, (uint8_t)((on ? 0x90 : 0x80) | (ch & 15)), (uint8_t)note, (uint8_t)vel); }
void midi_send_cc(int ch, int cc, int val) { midi_out(S4A_PORT_USB, (uint8_t)(0xB0 | (ch & 15)), (uint8_t)cc, (uint8_t)val); }
void midi_learn_start(void) { learn_arm = 1; snprintf(last_text, sizeof last_text, "PLAY A NOTE OR TURN A KNOB"); }
int midi_learn_armed(void) { return learn_arm; }
void midi_learn_stop(void) { learn_arm = 0; }

static void midi_message(uint8_t st, uint8_t d1, uint8_t d2)
{
    uint32_t t = r36_ms();
    activity_ms = t;
    if (st >= 0xF0u) { s4a_midi_in(st, 0, 0, 0); return; }
    int ch = st & 15;
    int type = (st & 0xF0u) == 0x90u ? (d2 ? MIDI_NOTE : 0) : (st & 0xF0u) == 0x80u ? MIDI_NOTE : (st & 0xF0u) == 0xB0u ? MIDI_CC : 0;
    int on = (st & 0xF0u) == 0x90u ? d2 > 0 : (st & 0xF0u) == 0x80u ? 0 : d2 >= 64;
    snprintf(last_text, sizeof last_text, "%s %d %03d %03d", type == MIDI_NOTE ? "NOTE" : type == MIDI_CC ? "CC" : "MSG", ch + 1, d1, d2);
    if (learn_arm && type) { learn_arm = 0; tabs_midi_learned(type, ch, d1); return; }
    if (CFG.midi_in_on && type && (CFG.midi_in_ch == 255 || CFG.midi_in_ch == ch))
        for (int i = 0; i < CFG.n_midi; i++) {
            MMap *m = &CFG.midi[i];
            if (m->type != (uint8_t)(type == MIDI_NOTE ? 0 : 1) || m->num != d1) continue;
            if (m->ch != 255 && m->ch != ch) continue;
            tabs_midi_action(m->act, on, type == MIDI_CC ? d2 : d2);
            return;
        }
    s4a_midi_in(st, d1, d2, 0);
}
static void midi_byte(uint8_t b)
{
    static const uint8_t LEN[8] = {2, 2, 2, 2, 1, 1, 2, 0};
    if (b >= 0xF8u) { midi_message(b, 0, 0); return; }
    if (b == 0xF0u) { in_sx = 1; return; }
    if (b >= 0x80u) { in_sx = 0; in_nd = 0; in_st = b >= 0xF0u ? 0 : b; return; }
    if (in_sx || !in_st) return;
    in_d[in_nd++] = b;
    if (in_nd >= LEN[(in_st >> 4) & 7u]) { midi_message(in_st, in_d[0], in_nd > 1 ? in_d[1] : 0); in_nd = 0; }
}
void midi_watch(void)
{
    if ((!n_out && out_sel != -2) || (!n_in && in_sel != -2)) {
        if (r36_ms() - scan_ms > 2000u) midi_rescan();
    }
}
void midi_poll(void)
{
    uint8_t b;
    int got;
    for (;;) {
        pthread_mutex_lock(&rb_mu);
        got = rb_head != rb_tail;
        b = rb[rb_tail];
        if (got) rb_tail = (rb_tail + 1) % RB;
        pthread_mutex_unlock(&rb_mu);
        if (!got) break;
        midi_byte(b);
    }
}
