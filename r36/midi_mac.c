/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * midi_mac.c: CoreMIDI for the Mac build. Same API as the Linux raw-MIDI backend: the settings list every source
 * and destination, the core sends through pf_midi; what comes in goes to midi_map.c. No ALSA, no /dev nodes. */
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
static int out_auto = 1, in_auto = 1;
static uint32_t sent_count, scan_ms;

#define RB 4096
static uint8_t rb[RB];
static int rb_head, rb_tail;
static pthread_mutex_t rb_mu = PTHREAD_MUTEX_INITIALIZER;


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
uint32_t midi_out_sent(void) { return sent_count; }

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
    out_auto = idx == -1;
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
    in_auto = idx == -1;
    if (in_ep) { MIDIPortDisconnectSource(in_port, in_ep); in_ep = 0; }
    if (env && !strcmp(env, "none")) idx = -2;
    in_sel = idx;
    if (idx == -2) return -1;
    if (!n_in) scan_nodes();
    if (idx < 0) idx = 0;
    if (idx >= n_in) return -1;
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
void midi_sys_init(void)
{
    MIDIClientCreate(CFSTR("seq4all"), NULL, NULL, &client);
    MIDIInputPortCreate(client, CFSTR("seq4all in"), input_proc, NULL, &in_port);
    MIDIOutputPortCreate(client, CFSTR("seq4all out"), &out_port);
    scan_nodes();
    midi_out_open(-1);
    midi_in_open(-1);
}
void midi_sys_shutdown(void)
{
    if (in_ep && in_port) MIDIPortDisconnectSource(in_port, in_ep);
    if (in_port) { MIDIPortDispose(in_port); in_port = 0; }
    if (out_port) { MIDIPortDispose(out_port); out_port = 0; }
    if (client) { MIDIClientDispose(client); client = 0; }
    in_ep = out_ep = 0;
}
void midi_out(uint32_t ports, uint8_t st, uint8_t d1, uint8_t d2)
{
    uint8_t m[3];
    int n = midi_pack(m, st, d1, d2);
    if (!(ports & S4A_PORT_USB) || !out_port || !out_ep) return;
    {
        union { MIDIPacketList list; Byte bytes[256]; } pkt;
        MIDIPacket *p = MIDIPacketListInit(&pkt.list);
        p = MIDIPacketListAdd(&pkt.list, sizeof pkt.bytes, p, 0, (ByteCount)n, m);
        if (p) { MIDISend(out_port, out_ep, &pkt.list); sent_count++; }
    }
}

void midi_watch(void)
{
    if ((int32_t)(r36_ms() - scan_ms) < 2000) return;
    scan_ms = r36_ms() | 1u;
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0, false);       /* macOS tells about new ports only through here */
    if ((int)MIDIGetNumberOfDestinations() == n_out && (int)MIDIGetNumberOfSources() == n_in) return;
    shell_lock();
    int o = out_auto ? -1 : out_sel, i = in_auto ? -1 : in_sel;
    scan_nodes();
    if (o != -2) midi_out_open(o);
    if (i != -2) midi_in_open(i);
    shell_unlock();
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
