/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * midi_log: the MIDI port of the test build. Everything the app sends goes to the file S4A_MIDI_LOG, one message a line:
 * "ms pulse status data1 data2". What comes in is the script's "midi=90 24 64", through the same parser as the real ports. */
#include "r36.h"

static FILE *f;
static uint32_t sent;
void midi_sys_init(void) { const char *p = getenv("S4A_MIDI_LOG"); if (p && *p) f = fopen(p, "w"); }
void midi_sys_shutdown(void) { if (f) fclose(f); f = 0; }
void midi_poll(void) {}
void midi_watch(void) {}
void midi_out(uint32_t ports, uint8_t st, uint8_t a, uint8_t b)
{
    if (!(ports & S4A_PORT_USB)) return;
    sent++;
    if (f) fprintf(f, "%u %u %02X %d %d\n", r36_ms(), (unsigned)clock_now(), st, a, b);
}
int midi_out_open(int i) { return i < 0 ? 0 : i; }
int midi_in_open(int i) { return i; }
int midi_out_count(void) { return 1; }
int midi_in_count(void) { return 0; }
const char *midi_out_name(int i) { (void)i; return "TEST LOG"; }
const char *midi_in_name(int i) { (void)i; return "-"; }
int midi_out_current(void) { return 0; }
int midi_in_current(void) { return -1; }
uint32_t midi_out_sent(void) { return sent; }
