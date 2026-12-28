/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * midi: Linux's raw MIDI devices, read and written as bytes (/dev/snd/midiC*D*, no ALSA library). Whatever the
 * R36 exposes is used: a USB MIDI keyboard in host mode, a synth on a USB interface, or the R36 itself as a USB
 * MIDI device to a computer (load the gadget first, as the r36midi scripts do). A controller plugged in later is
 * found by itself. The core sends all musical output through pf_midi -> here; what
 * comes in goes to midi_map.c. */
#include "r36.h"

#define MAXNODES 12
typedef struct {
    char path[64];
    char name[64];
} MNode;
static MNode nodes[MAXNODES];
static int n_nodes;
static int out_fd = -1, in_fd = -1;
static int out_sel = -1, in_sel = -1;   /* index into nodes, -1 auto, -2 none */
static uint32_t scan_ms, sent_count;

static const char *card_name(int card, char *out, size_t n)
{
    char p[64], id[40] = "";
    FILE *f;
    snprintf(p, sizeof p, "/proc/asound/card%d/id", card);
    f = fopen(p, "r");
    if (f) {
        if (!fgets(id, sizeof id, f)) id[0] = 0;
        fclose(f);
        id[strcspn(id, "\r\n")] = 0;
    }
    snprintf(out, n, "%s", id[0] ? id : "USB MIDI");
    for (char *q = out; *q; q++) *q = (char)(*q >= 'a' && *q <= 'z' ? *q - 32 : *q);
    return out;
}
static void scan_nodes(void)
{
    n_nodes = 0;
    for (int c = 0; c < 8 && n_nodes < MAXNODES; c++)
        for (int d = 0; d < 4 && n_nodes < MAXNODES; d++) {
            char p[64], nm[48];
            snprintf(p, sizeof p, "/dev/snd/midiC%dD%d", c, d);
            if (access(p, F_OK) != 0) continue;
            snprintf(nodes[n_nodes].path, sizeof nodes[n_nodes].path, "%s", p);
            card_name(c, nm, sizeof nm);                /* apart from the target: snprintf into its own source gives nothing */
            if (d) snprintf(nodes[n_nodes].name, sizeof nodes[n_nodes].name, "%s (%d)", nm, d + 1);
            else snprintf(nodes[n_nodes].name, sizeof nodes[n_nodes].name, "%s", nm);
            n_nodes++;
        }
    scan_ms = r36_ms() | 1u;
}
int midi_out_count(void) { return n_nodes; }
int midi_in_count(void) { return n_nodes; }
const char *midi_out_name(int i) { return i >= 0 && i < n_nodes ? nodes[i].name : "-"; }
const char *midi_in_name(int i) { return i >= 0 && i < n_nodes ? nodes[i].name : "-"; }
int midi_out_current(void) { return out_fd >= 0 ? (out_sel >= 0 ? out_sel : 0) : -1; }
int midi_in_current(void) { return in_fd >= 0 ? (in_sel >= 0 ? in_sel : 0) : -1; }
uint32_t midi_out_sent(void) { return sent_count; }

static int open_node(int idx, int write_side)
{
    char path[80];
    int fd;
    if (idx < 0 || idx >= n_nodes) return -1;
    snprintf(path, sizeof path, "%s", nodes[idx].path);
    fd = open(path, (write_side ? O_WRONLY : O_RDONLY) | O_NONBLOCK);
    return fd;
}
int midi_out_open(int idx)
{
    char path[80];
    const char *env = getenv("S4A_MIDI_OUT");
    if (out_fd >= 0) { close(out_fd); out_fd = -1; }
    out_sel = idx;
    if (env && *env) {
        if (!strcmp(env, "none")) { out_sel = -2; return -1; }
        snprintf(path, sizeof path, "%s", env);
        out_fd = open(path, O_WRONLY | O_NONBLOCK | O_CREAT, 0644);
        if (out_fd >= 0) r36_log("midi out: %s", path);
        return out_fd;
    }
    if (!n_nodes) scan_nodes();
    if (idx >= 0) {
        out_fd = open_node(idx, 1);
    } else {
        for (int i = 0; i < n_nodes && out_fd < 0; i++) out_fd = open_node(i, 1);
        if (out_fd >= 0) out_sel = -1;
    }
    if (out_fd >= 0) r36_log("midi out: %s", nodes[out_sel >= 0 ? out_sel : 0].name);
    return out_fd;
}
int midi_in_open(int idx)
{
    char path[80];
    const char *env = getenv("S4A_MIDI_IN");
    if (in_fd >= 0) { close(in_fd); in_fd = -1; }
    in_sel = idx;
    if (env && *env) {
        if (!strcmp(env, "none")) { in_sel = -2; return -1; }
        snprintf(path, sizeof path, "%s", env);
        in_fd = open(path, O_RDONLY | O_NONBLOCK);
        if (in_fd >= 0) r36_log("midi in: %s", path);
        return in_fd;
    }
    if (!n_nodes) scan_nodes();
    if (idx >= 0) {
        in_fd = open_node(idx, 0);
    } else {
        for (int i = 0; i < n_nodes && in_fd < 0; i++) in_fd = open_node(i, 0);
        if (in_fd >= 0) in_sel = -1;
    }
    if (in_fd >= 0) r36_log("midi in: %s", nodes[in_sel >= 0 ? in_sel : 0].name);
    return in_fd;
}
void midi_rescan(void)
{
    scan_nodes();
    if (out_fd < 0 && out_sel != -2) midi_out_open(out_sel >= 0 ? out_sel : -1);
    if (in_fd < 0 && in_sel != -2) midi_in_open(in_sel >= 0 ? in_sel : -1);
}
void midi_sys_shutdown(void)
{
    if (out_fd >= 0) close(out_fd);
    if (in_fd >= 0) close(in_fd);
    out_fd = in_fd = -1;
}
void midi_sys_init(void)
{
    scan_nodes();
    midi_out_open(-1);
    midi_in_open(-1);
}

void midi_out(uint32_t ports, uint8_t st, uint8_t d1, uint8_t d2)
{
    uint8_t m[3];
    int n = midi_pack(m, st, d1, d2);
    if (!(ports & S4A_PORT_USB)) return;
    sent_count++;
    if (out_fd >= 0) {
        if (write(out_fd, m, (size_t)n) < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
            r36_log("midi out lost (%s)", strerror(errno));
            close(out_fd);
            out_fd = -1;
        }
    }
}


void midi_watch(void)
{
    if (!n_nodes || (out_fd < 0 && out_sel != -2) || (in_fd < 0 && in_sel != -2)) {
        if ((int32_t)(r36_ms() - scan_ms) > 2000) midi_rescan();
    }
}
void midi_poll(void)
{
    uint8_t buf[512];
    ssize_t n, i;
    if (in_fd < 0) return;
    while ((n = read(in_fd, buf, sizeof buf)) > 0)
        for (i = 0; i < n; i++) midi_byte(buf[i]);
    if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
        r36_log("midi in lost (%s)", strerror(errno));
        close(in_fd);
        in_fd = -1;
    }
}
