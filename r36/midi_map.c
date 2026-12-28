/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * midi_map: what comes in, the same on every system. The bytes become messages, a message is learned, or played by the
 * map of SETTINGS > MIDI IN, or goes on to the engine (clock, thru). The ports themselves are in midi.c (Linux),
 * midi_mac.c, midi_win.c and midi_none.c (Switch). */
#include "r36.h"

static uint8_t st, data[2], nd, sysex;
static char last[40];
static int armed;

void midi_init(void) { midi_sys_init(); }
void midi_shutdown(void) { midi_sys_shutdown(); }
const char *midi_last_text(void) { return last; }
void midi_learn_start(void) { armed = 1; }
void midi_learn_stop(void) { armed = 0; }
int midi_learn_armed(void) { return armed; }

static void message(uint8_t s, uint8_t a, uint8_t b)
{
    int ch = s & 15, kind = s & 0xF0, cc = kind == 0xB0, note = kind == 0x90 || kind == 0x80;
    int on = cc ? b >= 64 : kind == 0x90 && b > 0;      /* a note-on with velocity 0 is a note-off */
    if (s >= 0xF0) { s4a_midi_in(s, a, b, 0); return; }
    snprintf(last, sizeof last, "%s %d = %d, CH %d", cc ? "CC" : note ? "NOTE" : "MESSAGE", a, b, ch + 1);
    if (armed && (cc || (note && on))) {
        armed = 0;
        tabs_midi_learned(cc ? MIDI_CC : MIDI_NOTE, ch, a);
        return;
    }
    if (CFG.midi_in_on && (cc || note) && (CFG.midi_in_ch == 255 || CFG.midi_in_ch == ch))
        for (int i = 0; i < CFG.n_midi; i++) {
            MMap *m = &CFG.midi[i];
            if (m->type != cc || m->num != a || (m->ch != 255 && m->ch != ch)) continue;
            tabs_midi_action(m->act, on, b);
            return;
        }
    s4a_midi_in(s, a, b, 0);
}
void midi_byte(uint8_t b)                               /* timing thread, or the script; locked */
{
    if (b >= 0xF8) { message(b, 0, 0); return; }
    if (b >= 0x80) {
        sysex = b == 0xF0;
        nd = 0;
        st = b == 0xF0 || b > 0xF3 ? 0 : b;
        return;
    }
    if (sysex || !st) return;
    data[nd++] = b;
    int need = (st & 0xF0) == 0xC0 || (st & 0xF0) == 0xD0 || st == 0xF1 || st == 0xF3 ? 1 : 2;
    if (nd < need) return;
    message(st, data[0], need > 1 ? data[1] : 0);
    nd = 0;
    if (st >= 0xF0) st = 0;                             /* no running status for system messages */
}
void midi_test_bytes(const char *hex)
{
    char *e;
    for (long v; *hex && (v = strtol(hex, &e, 16), e != hex); hex = e) midi_byte((uint8_t)v);
}
/* how many bytes a message has, and the bytes */
int midi_pack(uint8_t m[3], uint8_t s, uint8_t a, uint8_t b)
{
    m[0] = s; m[1] = a; m[2] = b;
    if (s >= 0xF0) return s == 0xF2 ? 3 : s == 0xF1 || s == 0xF3 ? 2 : 1;
    return (s & 0xF0) == 0xC0 || (s & 0xF0) == 0xD0 ? 2 : 3;
}
