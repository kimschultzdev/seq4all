/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * sim: runs the seq4all core on a computer in virtual time, driven by a script, and writes PNG screenshots
 * and a MIDI log. Nothing here runs on the FM-1.
 *
 *   S4A_SCRIPT="300:tap=PLAY,900:turn=K1:3,1200:shot=a.png" S4A_MS=2000 S4A_MIDI=midi.txt ./build/seq4all-sim
 *
 * Commands: tap|press|release=BUTTON, key|keyup|tapkey=N (0..26), turn=ENCODER:d, master=0..4095,
 * shot=file.png, nerd=0|1, theme=n, holdkey=N:ms. Buttons: FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC
 * OCTDN OCTUP. Encoders: SELECT ALGO PRESET K1 K2 K3 K4. */
#include <string.h>
#include "s4a.h"
#include "theme.h"
#include <stdio.h>
#include <stdlib.h>
#include <zlib.h>

static uint32_t vms;
static uint16_t fb[240 * 240];
static FILE *midi_log;
static const char *data_dir = "build/simdata";
static long midi_count;
static uint32_t leds_b, leds_k;

static int16_t on_count[16][128];      /* notes sounding at the receiver, to find stuck notes */
uint32_t pf_ms(void) { return vms; }
void pf_midi(uint32_t ports, uint8_t st, uint8_t d1, uint8_t d2)
{
    if (st == 0xF8) return;
    midi_count++;
    if ((st & 0xF0) == 0x90 && d2) on_count[st & 15][d1 & 127]++;
    else if ((st & 0xF0) == 0x80 || ((st & 0xF0) == 0x90 && !d2)) { if (on_count[st & 15][d1 & 127] > 0) on_count[st & 15][d1 & 127]--; }
    else if ((st & 0xF0) == 0xB0 && d1 == 123) memset(on_count[st & 15], 0, sizeof on_count[0]);
    if (midi_log) fprintf(midi_log, "%7u %6u p%u %02X %3u %3u\n", vms, clock_now(), ports, st, d1, d2);
}
void pf_blit(int y, int h, const uint16_t *px) { memcpy(fb + y * 240, px, (size_t)h * 240 * 2); }
void pf_leds(uint32_t b, uint32_t k) { leds_b = b; leds_k = k; }
int pf_store_save(int obj, const void *p, int n)
{
    char path[512];
    snprintf(path, sizeof path, "%s/obj%02d.bin", data_dir, obj);
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    fwrite(p, 1, (size_t)n, f);
    fclose(f);
    return 0;
}
int pf_store_load(int obj, void *p, int max)
{
    char path[512];
    snprintf(path, sizeof path, "%s/obj%02d.bin", data_dir, obj);
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    int n = (int)fread(p, 1, (size_t)max, f);
    fclose(f);
    return n;
}
uint32_t pf_lock(void) { return 0; }
void pf_unlock(uint32_t f) { (void)f; }
void pf_backlight(int l) { (void)l; }
int pf_ble_on(void) { return 1; }
void pf_ble_enable(int on) { (void)on; }
int pf_ble_connected(void) { return 0; }
int pf_bledev_state(void) { return 0; }
void pf_bledev_scan(int on) { (void)on; }
int pf_bledev_found(int i, char name[24]) { if (i == 0) { strcpy(name, "WIDI Bud Pro"); return 1; } return 0; }
void pf_bledev_connect(int i) { (void)i; }
void pf_bledev_disconnect(void) {}
int pf_usb_host_state(void) { return 0; }
void pf_usb_host(int on) { (void)on; }
const char *pf_usb_host_name(void) { return ""; }
int pf_battery(void) { return 4; }

/* ---- PNG (zlib), drawn at 2x so it is easy to look at ---- */
static void be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static void chunk(FILE *f, const char *type, const uint8_t *d, uint32_t n)
{
    uint8_t h[8];
    be32(h, n);
    memcpy(h + 4, type, 4);
    fwrite(h, 1, 8, f);
    if (n) fwrite(d, 1, n, f);
    uint32_t c = (uint32_t)crc32_z(0, (const Bytef *)type, 4);
    if (n) c = (uint32_t)crc32_z(c, d, n);
    be32(h, c);
    fwrite(h, 1, 4, f);
}
static void shot(const char *path)
{
    const int Z = 2, W = 240 * Z;
    size_t raw_n = (size_t)(W * 3 + 1) * W;
    uint8_t *raw = malloc(raw_n), *out;
    for (int y = 0; y < W; y++) {
        uint8_t *r = raw + (size_t)y * (W * 3 + 1);
        r[0] = 0;
        for (int x = 0; x < W; x++) {
            uint16_t c = fb[(y / Z) * 240 + x / Z];
            r[1 + x * 3] = (uint8_t)(((c >> 11) & 31) * 255 / 31);
            r[2 + x * 3] = (uint8_t)(((c >> 5) & 63) * 255 / 63);
            r[3 + x * 3] = (uint8_t)((c & 31) * 255 / 31);
        }
    }
    uLongf on = compressBound((uLong)raw_n);
    out = malloc(on);
    compress2(out, &on, raw, (uLong)raw_n, 6);
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "cannot write %s\n", path); free(raw); free(out); return; }
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    uint8_t ihdr[13];
    be32(ihdr, (uint32_t)W); be32(ihdr + 4, (uint32_t)W);
    ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = ihdr[11] = ihdr[12] = 0;
    chunk(f, "IHDR", ihdr, 13);
    chunk(f, "IDAT", out, (uint32_t)on);
    chunk(f, "IEND", 0, 0);
    fclose(f);
    free(raw);
    free(out);
    printf("shot %s at %u ms\n", path, vms);
}

/* ---- the script ---- */
static const char *const BTN_N[NBTN] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC", "OCTDN", "OCTUP"};
static const char *const ENC_N[NENC] = {"SELECT", "ALGO", "PRESET", "K1", "K2", "K3", "K4"};
typedef struct { uint32_t t; char cmd[16]; char arg[200]; } Cmd;
static Cmd cmds[512];
static int ncmd;
static int cmp_cmd(const void *a, const void *b) { const Cmd *x = a, *y = b; return x->t < y->t ? -1 : x->t > y->t; }
static void add(uint32_t t, const char *c, const char *a)
{
    if (ncmd >= 512) return;
    cmds[ncmd].t = t;
    snprintf(cmds[ncmd].cmd, 16, "%s", c);
    snprintf(cmds[ncmd].arg, 200, "%s", a);
    ncmd++;
}
static void parse(const char *s)
{
    char *dup = strdup(s), *save = 0;
    for (char *tok = strtok_r(dup, ",", &save); tok; tok = strtok_r(0, ",", &save)) {
        char *colon = strchr(tok, ':'), *eq;
        if (!colon) continue;
        uint32_t t = (uint32_t)atoi(tok);
        eq = strchr(colon + 1, '=');
        char c[16] = {0};
        const char *a = "";
        if (eq) { snprintf(c, sizeof c, "%.*s", (int)(eq - colon - 1), colon + 1); a = eq + 1; }
        else snprintf(c, sizeof c, "%s", colon + 1);
        if (!strcmp(c, "tap")) { add(t, "press", a); add(t + 60, "release", a); }
        else if (!strcmp(c, "tapkey")) { add(t, "key", a); add(t + 60, "keyup", a); }
        else if (!strcmp(c, "holdkey")) { int k = atoi(a); const char *m = strchr(a, ':'); char kb[8]; snprintf(kb, 8, "%d", k);
            add(t, "key", kb); add(t + (uint32_t)(m ? atoi(m + 1) : 500), "keyup", kb); }
        else add(t, c, a);
    }
    free(dup);
    qsort(cmds, (size_t)ncmd, sizeof(Cmd), cmp_cmd);
}
static int find(const char *const *names, int n, const char *s)
{
    for (int i = 0; i < n; i++)
        if (!strncmp(names[i], s, strlen(names[i])) && (s[strlen(names[i])] == 0 || s[strlen(names[i])] == ':')) return i;
    return -1;
}

static uint32_t fuzz_rnd(uint32_t *s) { *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5; return *s; }

int main(void)
{
    const char *script = getenv("S4A_SCRIPT"), *ms = getenv("S4A_MS"), *mp = getenv("S4A_MIDI"), *dd = getenv("S4A_DATA");
    if (dd) data_dir = dd;
    char mk[600];
    snprintf(mk, sizeof mk, "mkdir -p '%s'", data_dir);
    if (system(mk) != 0) return 1;
    if (mp) midi_log = fopen(mp, "w");
    if (script) parse(script);
    uint32_t end = ms ? (uint32_t)atoi(ms) : 3000;
    Input in;
    memset(&in, 0, sizeof in);
    in.master = 2048;
    s4a_init();
    int ci = 0;
    /* S4A_FUZZ=seed: random buttons, keys, knobs and MIDI in for the whole run (the stress test) */
    const char *fz = getenv("S4A_FUZZ");
    uint32_t fs = fz ? (uint32_t)atoi(fz) * 2654435761u + 1 : 0, btn_until[NBTN] = {0}, key_until[NKEYS] = {0};
    long fuzz_events = 0;
    #define FR() fuzz_rnd(&fs)
    for (vms = 0; vms <= end; vms++) {
        if (fz && vms > 1500) {
            for (int b = 0; b < NBTN; b++) if ((in.btn & BIT(b)) && vms >= btn_until[b]) in.btn &= ~BIT(b);
            for (int k = 0; k < NKEYS; k++) if ((in.keys & BIT(k)) && vms >= key_until[k]) in.keys &= ~BIT(k);
            if (FR() % 30 == 0) {
                uint32_t r = FR() % 100;
                fuzz_events++;
                if (r < 30) {
                    int b = (int)(FR() % NBTN);
                    if (!(in.btn & BIT(b))) { in.btn |= BIT(b); btn_until[b] = vms + 20 + FR() % (FR() % 4 ? 300 : 1500); }
                } else if (r < 55) {
                    int k = (int)(FR() % NKEYS);
                    if (!(in.keys & BIT(k))) { in.keys |= BIT(k); in.vel[k] = (uint8_t)(1 + FR() % 127); key_until[k] = vms + 30 + FR() % 900; }
                } else if (r < 92) {
                    in.enc[FR() % NENC] += (int16_t)((int)(FR() % 7) - 3);
                } else if (r < 96) {
                    in.master = (uint16_t)(FR() % 4096);
                } else {
                    static const uint8_t RT[4] = {0xF8, 0xFA, 0xFC, 0xFB};
                    if (FR() % 2) s4a_midi_in(RT[FR() % 4], 0, 0, (int)(FR() % 3));
                    else s4a_midi_in((uint8_t)(0xB0 | (FR() % 16)), (uint8_t)(FR() % 120), (uint8_t)(FR() % 128), (int)(FR() % 3));   /* (notes in would be thru'd, unpaired) */
                }
            }
        }
        while (ci < ncmd && cmds[ci].t <= vms) {
            Cmd *c = &cmds[ci++];
            int b = find(BTN_N, NBTN, c->arg), e = find(ENC_N, NENC, c->arg);
            if (!strcmp(c->cmd, "press") && b >= 0) in.btn |= BIT(b);
            else if (!strcmp(c->cmd, "release") && b >= 0) in.btn &= ~BIT(b);
            else if (!strcmp(c->cmd, "key")) { int k = atoi(c->arg); in.keys |= BIT(k); in.vel[k] = 100; }
            else if (!strcmp(c->cmd, "keyup")) in.keys &= ~BIT(atoi(c->arg));
            else if (!strcmp(c->cmd, "turn") && e >= 0) in.enc[e] = (int16_t)(in.enc[e] + atoi(strchr(c->arg, ':') + 1));
            else if (!strcmp(c->cmd, "master")) in.master = (uint16_t)atoi(c->arg);
            else if (!strcmp(c->cmd, "nerd")) S.nerd = (uint8_t)atoi(c->arg);
            else if (!strcmp(c->cmd, "theme")) { S.theme = (uint8_t)atoi(c->arg); theme_set(S.theme); }
            else if (!strcmp(c->cmd, "shot")) {
                Input z = in;                        /* force a full redraw now */
                memset(z.enc, 0, sizeof z.enc);
                s4a_loop(&z);
                shot(c->arg);
            } else if (!strcmp(c->cmd, "dump")) {        /* the STEPS pattern blob, for tests and debugging */
                static uint8_t blob[16384];
                int n = E_STEPS.save ? E_STEPS.save(blob, sizeof blob) : 0;
                FILE *f = fopen(c->arg, "wb");
                if (f) { fwrite(blob, 1, (size_t)n, f); fclose(f); }
            } else fprintf(stderr, "? %s=%s\n", c->cmd, c->arg);
        }
        s4a_tick();
        s4a_loop(&in);
        memset(in.enc, 0, sizeof in.enc);
    }
    if (fz) {                                        /* stop, let it settle, then nothing may still sound */
        memset(&in, 0, sizeof in);                   /* let go of everything (a PLAY release may start it), then stop */
        in.master = 2048;
        for (uint32_t k = 0; k < 200; k++, vms++) { s4a_tick(); s4a_loop(&in); }
        if (T.running) clock_stop();
        for (uint32_t k = 0; k < 400; k++, vms++) { s4a_tick(); s4a_loop(&in); }
        int stuck = 0;
        for (int c = 0; c < 16; c++)
            for (int n = 0; n < 128; n++)
                if (on_count[c][n]) { if (stuck < 10) printf("stuck: ch %d note %d (%d)\n", c + 1, n, on_count[c][n]); stuck++; }
        printf("fuzz events: %ld, stuck notes after stop: %d\n", fuzz_events, stuck);
    }
    printf("midi messages: %ld\n", midi_count);
    if (midi_log) fclose(midi_log);
    return 0;
}
