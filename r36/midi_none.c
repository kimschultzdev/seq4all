/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * midi_none: a system without MIDI ports for homebrew (the Switch). The app runs, and nothing can sound. */
#include "r36.h"
void midi_sys_init(void) {}
void midi_sys_shutdown(void) {}
void midi_poll(void) {}
void midi_watch(void) {}
void midi_out(uint32_t ports, uint8_t st, uint8_t a, uint8_t b) { (void)ports; (void)st; (void)a; (void)b; }
int midi_out_open(int i) { (void)i; return -1; }
int midi_in_open(int i) { (void)i; return -1; }
int midi_out_count(void) { return 0; }
int midi_in_count(void) { return 0; }
const char *midi_out_name(int i) { (void)i; return "-"; }
const char *midi_in_name(int i) { (void)i; return "-"; }
int midi_out_current(void) { return -1; }
int midi_in_current(void) { return -1; }
uint32_t midi_out_sent(void) { return 0; }
