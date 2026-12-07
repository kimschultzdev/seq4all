/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * seq4all on the FM-1: fm1-base's contract on one side (plat.h, lcd_blit, touch.h), the core's pf_* functions on the
 * other (src/core/s4a_platform.h). This file is compiled inside fm1-base's unity build, after the platform; the core
 * is not (its names would clash with the platform's), it comes in as separate units. */
#include "app.h"
#include "touch.h"
#include "s4a_platform.h"

_Static_assert(OBJ_NOBJ == S4A_OBJ_COUNT, "app.h's store objects are the core's");
_Static_assert(NB == S4A_NBTN && NE == S4A_NENC && NKEYS == S4A_NKEYS, "the panel is the core's");

static S4AInput in;
static uint8_t ready;                       /* s4a_init done: the tick may run the clock */
static uint16_t stage[240 * S4A_BAND_H];    /* a band, byte-swapped for the panel, sent by DMA while the next is drawn */

/* ------------------------------------------------------------------ pf_*: what the core asks of the FM-1 --- */
uint32_t pf_ms(void) { return plat_ms(); }

static uint32_t to_ports(uint32_t p)
{
    return (p & S4A_PORT_USB ? TO_USB : 0u) | (p & S4A_PORT_BLE ? TO_BLE_HOST : 0u) | (p & S4A_PORT_BLEDEV ? TO_BLE_DEV : 0u);
}
void pf_midi(uint32_t ports, uint8_t st, uint8_t d1, uint8_t d2)
{
    uint32_t cin;
    if (st >= 0xF8u) cin = 0x0Fu;                   /* real time: one byte */
    else if (st == 0xF2u) cin = 0x03u;              /* song position: three */
    else if (st >= 0x80u && st < 0xF0u) cin = st >> 4;
    else return;
    if ((st & 0xE0u) == 0xC0u) d2 = 0;              /* program change, channel pressure: two bytes */
    if (st >= 0xF8u) d1 = d2 = 0;
    uint32_t to = to_ports(ports);
    if (to) plat_midi_send(cin | (uint32_t)st << 8 | (uint32_t)d1 << 16 | (uint32_t)d2 << 24, to);
}

void pf_blit(int y, int h, const uint16_t *px)
{
    uint32_t n = 240u * (uint32_t)h;
    lcd_sync();                                     /* the previous band's DMA is done with stage */
    for (uint32_t i = 0; i < n; i++) stage[i] = (uint16_t)(px[i] >> 8 | px[i] << 8);
    lcd_blit(0, (uint32_t)y, 240, (uint32_t)h, stage);
}

void pf_leds(uint32_t buttons, uint32_t keys) { plat_leds(buttons, keys); }

int pf_store_save(int obj, const void *p, int n) { return plat_store_save((uint32_t)obj, p, (uint32_t)n); }
int pf_store_load(int obj, void *p, int max)
{
    int size = plat_store_size((uint32_t)obj);
    if (size < 0) return -1;
    if (size > max) return plat_store_head((uint32_t)obj, p, (uint32_t)max);   /* just the start (a header) */
    return plat_store_load((uint32_t)obj, p, (uint32_t)max);
}

uint32_t pf_lock(void) { return plat_lock(); }
void pf_unlock(uint32_t f) { plat_unlock(f); }
void pf_backlight(int level) { plat_backlight((uint32_t)(level < 1 ? 1 : level > 4 ? 4 : level) * 4u); }

int pf_ble_on(void) { return plat_ble_state() != BLE_OFF; }
void pf_ble_enable(int on) { plat_ble_enable(on); }
int pf_ble_connected(void) { return plat_ble_connected(); }
int pf_bledev_state(void)
{
    switch (plat_ble_device()) {
    case BLE_DEV_SCANNING: return 1;
    case BLE_DEV_CONNECTING: case BLE_DEV_SEARCHING: return 2;
    case BLE_DEV_READY: return 3;
    default: return 0;
    }
}
void pf_bledev_scan(int on) { plat_ble_scan(on); }
int pf_bledev_found(int i, char name[24])
{
    int rssi;
    return plat_ble_found(i, name, &rssi) != 0;     /* (names are up to 21 bytes) */
}
void pf_bledev_connect(int i) { plat_ble_connect(i); }
void pf_bledev_disconnect(void) { plat_ble_disconnect(); }

int pf_usb_host_state(void) { return plat_usb_host_state(); }
void pf_usb_host(int on) { plat_usb_host(on); }
const char *pf_usb_host_name(void) { return plat_usb_host_name(); }
int pf_battery(void) { return plat_battery(); }

/* ------------------------------------------------------------------ MIDI in --- */
/* The tick reads what came in. A clock pulse (F8) goes to the core at once: it only moves the tick's own
 * counters. Everything else (start, stop, notes for thru) waits in a ring for the main loop, which owns the engines. */
#define RING 64u
static volatile uint32_t ring[RING], ring_port[RING];
static volatile uint32_t ring_w, ring_r;

static void midi_poll_tick(void)
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t cin = pkt & 0x0Fu, st = (pkt >> 8) & 0xFFu;
        if (cin == 0x0Fu && st == 0xF8u) { s4a_midi_in(0xF8, 0, 0, port); continue; }
        if (!(cin == 0x0Fu && st >= 0xF8u) && !(cin == 0x03u && st == 0xF2u) && !(cin >= 0x08u && cin <= 0x0Eu)) continue;
        if (ring_w - ring_r >= RING) continue;      /* full: dropped (the main loop is far behind) */
        ring[ring_w % RING] = pkt;
        ring_port[ring_w % RING] = (uint32_t)port;
        ring_w++;
    }
}
static void midi_drain(void)
{
    while (ring_r != ring_w) {
        uint32_t pkt = ring[ring_r % RING], port = ring_port[ring_r % RING];
        ring_r++;
        s4a_midi_in((uint8_t)(pkt >> 8), (uint8_t)((pkt >> 16) & 0x7Fu), (uint8_t)((pkt >> 24) & 0x7Fu), (int)port);
    }
}

/* ------------------------------------------------------------------ input --- */
static void read_input(void)
{
    uint32_t before = in.keys;
    touch_poll();
    in.btn = plat_buttons();
    in.keys = touch_keys();
    for (int k = 0; k < S4A_NKEYS; k++)
        if ((in.keys & ~before) & (1u << k)) {
            uint8_t v = touch_vel((uint32_t)k);
            in.vel[k] = v ? v : 100;
        }
    for (int e = 0; e < S4A_NENC; e++) in.enc[e] = (int16_t)plat_enc(e);
    uint32_t m = plat_master();
    in.master = (uint16_t)(m > 4095u ? 4095u : m);
}

/* ------------------------------------------------------------------ the contract --- */
void app_init(void) {}                              /* (the core starts in app_ui_init, once the platform is up) */

void app_ui_init(void)
{
    touch_on(1);
    lcd_fill(0, 0, 240, 240, 0);
    s4a_init();
    read_input();
    ready = 1;
}

void app_frame(void)
{
    read_input();
    midi_drain();
    s4a_loop(&in);
}

void app_input_only(void)
{
    read_input();
    midi_drain();
    s4a_input(&in);
}

void app_tick(void)
{
    if (!ready) return;
    midi_poll_tick();
    s4a_tick();
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    (void)master_q12;
    for (uint32_t i = 0; i < 2u * n; i++) lr[i] = 0;   /* no sound: seq4all plays your synths over MIDI */
}

void app_panic(void) { if (ready) s4a_panic(); }
void app_say(const char *a, const char *b) { if (ready) s4a_say(a, b); }
