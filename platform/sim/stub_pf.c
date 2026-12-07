/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * stub_pf: do-nothing platform functions for the unit tests (MIDI goes to a counter, storage to memory). */
#include <string.h>
#include "s4a.h"

uint32_t test_ms;
long test_midi_count;
uint8_t test_last_midi[3];
static uint8_t store[OBJ_COUNT][3840];
static int store_n[OBJ_COUNT];

uint32_t pf_ms(void) { return test_ms; }
void pf_midi(uint32_t ports, uint8_t st, uint8_t d1, uint8_t d2)
{
    if (st == 0xF8) return;
    test_midi_count++;
    test_last_midi[0] = st; test_last_midi[1] = d1; test_last_midi[2] = d2;
}
void pf_blit(int y, int h, const uint16_t *px) { (void)y; (void)h; (void)px; }
void pf_leds(uint32_t buttons, uint32_t keys) { (void)buttons; (void)keys; }
int pf_store_save(int obj, const void *p, int n)
{
    if (obj < 0 || obj >= OBJ_COUNT || n < 0 || n > 3840) return -1;
    memcpy(store[obj], p, (size_t)n);
    store_n[obj] = n;
    return 0;
}
int pf_store_load(int obj, void *p, int max)
{
    if (obj < 0 || obj >= OBJ_COUNT || !store_n[obj]) return -1;
    int n = store_n[obj] < max ? store_n[obj] : max;
    memcpy(p, store[obj], (size_t)n);
    return n;
}
uint32_t pf_lock(void) { return 0; }
void pf_unlock(uint32_t f) { (void)f; }
void pf_backlight(int level) { (void)level; }
int pf_ble_on(void) { return 1; }
void pf_ble_enable(int on) { (void)on; }
int pf_ble_connected(void) { return 0; }
int pf_bledev_state(void) { return 0; }
void pf_bledev_scan(int on) { (void)on; }
int pf_bledev_found(int i, char name[24]) { (void)i; (void)name; return 0; }
void pf_bledev_connect(int i) { (void)i; }
void pf_bledev_disconnect(void) {}
int pf_usb_host_state(void) { return 0; }
void pf_usb_host(int on) { (void)on; }
const char *pf_usb_host_name(void) { return ""; }
int pf_battery(void) { return 4; }
