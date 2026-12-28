/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 *
 * seq4all for the R36 Ultra: the seq4all engine (src/core) recompiled with a new, controller-first UI at 720x720.
 * This header is the port's shared surface: the canvas and font, the layout, the pad, the port's configuration,
 * and what the engine shell offers the UI. */
#pragma once
#include <SDL.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <strings.h>
#include "s4a.h"
#include "s4a_view.h"

#define R36_VERSION "0.12"
#define R36_NAME "SEQ4ALL"

typedef uint32_t Col;
#define COL(r, g, b) ((Col)(0xFF000000u | ((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b)))

Col tab_accent(int tab);

/* ------------------------------------------------------------------------------------------- canvas/text --- */
typedef struct { int x, y, w, h; } Rect;
static inline Rect R(int x, int y, int w, int h) { Rect r = {x, y, w, h}; return r; }
typedef struct { uint32_t *px; int w, h; } Canvas;
extern Canvas CV;

void draw_init(int w, int h);
void draw_free(void);
void draw_begin(void);
void draw_present(SDL_Renderer *ren, SDL_Texture *tex);

void d_fill(Rect r, Col c, int a);              /* alpha 0..255 */
void d_fill_solid(Rect r, Col c);
void d_rect(Rect r, Col c, int a);              /* 1px outline */
void d_hline(int x0, int x1, int y, Col c, int a);
void d_vline(int x, int y0, int y1, Col c, int a);
void d_rrect(Rect r, int rad, Col c, int a);
void d_rrect_line(Rect r, int rad, Col c, int a);
void d_line(int x0, int y0, int x1, int y1, Col c, int a);
void d_circle(int cx, int cy, int rad, Col c, int a);
void d_ring(int cx, int cy, int rad, int th, Col c, int a);
void d_tri(int x0, int y0, int x1, int y1, int x2, int y2, Col c, int a);
void d_shade(Rect r, Col top, Col bottom, int a);   /* a very quiet vertical tint */
void d_dither(Rect r, Col c, int a);

void font_load(const char *dir);

/* widgets the pages share */
void w_card(Rect r, int hot, Col accent);
void w_chip(Rect r, const char *s, Col c, int on);
void w_meter(Rect r, int pct, Col c);
void w_glyph(int x, int y, int d, int pb, Col c);
Col col565(uint16_t c);
void ui_mark_dirty(void);
enum { HOT_NONE, HOT_TAB, HOT_SET, HOT_SONG, HOT_PERF, HOT_STEP, HOT_PART, HOT_MOOD };
void ui_clear_hot(void);
void ui_hot(Rect r, int code, int a, int b);
void ui_click(int x, int y);
void tabs_hot(int code, int a, int b, int mx, int my, int act);
void settings_tab_hot(int page, int row, int act);
void form_click(int i, int act);
int d_text(int x, int y, int px, const char *s, Col c, int a, int bold);
int d_textw(int px, const char *s, int bold);
void d_text_c(int cx, int y, int px, const char *s, Col c, int a, int bold);
void d_text_r(int rx, int y, int px, const char *s, Col c, int a, int bold);
int d_text_fit(int px, const char *s, int w, int bold);   /* the largest size <= px that fits */
int d_text_clip(int x, int y, int px, const char *s, int maxw, Col c, int a, int bold);

/* ------------------------------------------------------------------------------------------------- layout --- */
typedef struct {
    int w, h, s;                       /* the screen and the unit (its smaller side) */
    int pad, gap;
    int wide, tall;                    /* w >= h * 1.18, h >= w * 1.18 */
    Rect header, tabs, content, knobs, footer;
    int panel_pad, rad;
    int fs_huge, fs_title, fs_big, fs_body, fs_small, fs_tiny;
} Layout;
extern Layout L;
void layout_compute(int w, int h);

/* --------------------------------------------------------------------------------------------------- pad --- */
enum { PB_A, PB_B, PB_X, PB_Y, PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT, PB_L1, PB_R1, PB_L2, PB_R2, PB_L3, PB_R3,
       PB_START, PB_SELECT, NPB };
#define BITP(p) (1u << (p))
typedef struct {
    uint32_t down, pressed, released;
    float lx, ly, rx, ry;              /* -1..1, up is + */
    int connected;
    int raw;                           /* the firmware's own button map (ROCKNIX) */
} Pad;
extern Pad PAD;
void pad_init(void);
void pad_event(const SDL_Event *e);
void pad_frame(void);                  /* the sticks, after the dead zone */
void pad_shutdown(void);
const char *pad_name(void);

/* the tabs, in shoulder order: PERFORM first, SETTINGS last */
enum { TAB_PERFORM, TAB_SONG, TAB_STEPS, TAB_BUBBLES, TAB_MOODS, TAB_TUNES, TAB_DICE, TAB_SETTINGS, NTABS };

/* ----------------------------------------------------------------------------------------------- palettes --- */
typedef struct {
    Col bg, bg2, panel, panel2, panel3;
    Col line, line2, text, dim, faint;
    Col black, white, ok, warn, red;
    Col accent[NTABS];
} Palette;
extern Palette PAL;
int theme_count(void);
const char *theme_name(int i);
void theme_apply(int i);
Col theme_accent(int theme, int tab);
#define C_BG    (PAL.bg)
#define C_BG2   (PAL.bg2)
#define C_PANEL (PAL.panel)
#define C_PANEL2 (PAL.panel2)
#define C_PANEL3 (PAL.panel3)
#define C_LINE  (PAL.line)
#define C_LINE2 (PAL.line2)
#define C_TEXT  (PAL.text)
#define C_DIM   (PAL.dim)
#define C_FAINT (PAL.faint)
#define C_BLACK (PAL.black)
#define C_WHITE (PAL.white)
#define C_OK    (PAL.ok)
#define C_WARN  (PAL.warn)
#define C_RED   (PAL.red)
enum { SECT_INTRO, SECT_VERSE, SECT_CHORUS, SECT_BUILD, SECT_DROP, SECT_BREAK, SECT_BRIDGE, SECT_OUTRO, NSECT };
#define NSONGBLK 16
typedef struct { uint8_t type, bars, tabs, energy; } SongBlock;

/* the port's own configuration: the performance map, the MIDI map, where MIDI goes */
enum { PA_NONE, PA_PAD1, PA_PAD2, PA_PAD3, PA_PAD4, PA_PAD5, PA_PAD6, PA_PAD7, PA_PAD8,
       PA_CHORD, PA_BASS, PA_LATCH, PA_PANIC, PA_PLAY, PA_OCTDN, PA_OCTUP, PA_TABNEXT, PA_TABPREV, NPA };
const char *pa_name(int a);
#define NMREC 64
typedef struct { uint8_t type, ch, num, act; } MMap;   /* type 0 note, 1 CC; ch 255 any */
typedef struct {
    uint32_t magic, version;
    uint8_t tab, key, scale, octave, colour, velocity, latch;
    uint8_t perf_map[NPB];
    uint8_t n_midi;
    MMap midi[NMREC];
    uint8_t midi_in_on, midi_in_ch;     /* 255 any */
    uint8_t midi_out_sel, midi_in_sel;  /* 255 auto, 254 none, else a node */
    uint8_t cc_stick[4];                /* CC numbers the sticks send, 0 = off */
    uint8_t arp_on, arp_rate;
    uint8_t ui_scale;                   /* 0 auto */
    uint8_t theme;                      /* palette index */
    int8_t tab_oct[NTABS];              /* -3..+3 octaves, per tab */
    uint8_t tab_on[NTABS];              /* a tab's engine is active (it stays in the rail either way) */
    uint8_t n_song, song_loop;
    SongBlock song[NSONGBLK];           /* the form: blocks of type + bars that drive the tabs on the right */
} PortCfg;
extern PortCfg CFG;
void cfg_defaults(void);
void cfg_load(void);
void cfg_save(void);                   /* asks for it; cfg_flush() writes, away from the timing lock */
void cfg_flush(int now);
int cfg_action(int p);                 /* the perform action of a physical button */
void cfg_set_action(int p, int a);
void cfg_reset_perf_map(void);

/* -------------------------------------------------------------------------------------------------- shell --- */
void shell_init(void);
void shell_start(void);                /* the timing thread: clock, engines, physics, MIDI in, every ms */
void shell_stop(void);
void shell_lock(void);                 /* the main thread, around anything that touches the engines */
void shell_unlock(void);
void shell_flush(void);                /* writes what changed; call it unlocked */
int file_replace(const char *tmp, const char *dst);
void shell_midi_in(uint8_t st, uint8_t d1, uint8_t d2, int port);
void shell_enter_mode(int mode);
void shell_feed(int mode, const Input *in, uint32_t pressed, uint32_t released, uint32_t kdown, uint32_t kup);
void shell_knobs(int mode, KnobBar *kb);
int shell_trick_on(int mode, int t);
void shell_trick(int mode, int t);
void shell_trick_param(int mode, int t, int k, int delta);
void shell_panic_all(void);
void shell_transport_toggle(void);
void shell_engine_toggle(int mode);
void shell_engine_force(int mode, int on);
int shell_running(int mode);
int shell_mode(void);
uint32_t shell_now(void);
void shell_toast(const char *a, const char *b);
const char *shell_toast_a(void);
const char *shell_toast_b(void);
uint32_t shell_toast_until(void);
void shell_save_settings(void);
void shell_autosave(void);
void shell_autoload(void);
int shell_project_save(int slot);
int shell_project_load(int slot);
int shell_project_exists(int slot);
int shell_capture(int src, int drums);   /* REC: the engine's last bars into STEPS */
uint32_t shell_midi_count(void);
void shell_midi_note(int part, int note, int vel, int on);
void shell_midi_cc(int part, int cc, int val);

/* --------------------------------------------------------------------------------------------------- midi --- */
enum { MIDI_NOTE = 1, MIDI_CC = 2 };
void midi_init(void);
void midi_shutdown(void);
void midi_poll(void);                  /* read what came in (timing thread) */
void midi_watch(void);                 /* look for devices that came or went (main thread) */
void midi_out(uint32_t ports, uint8_t st, uint8_t d1, uint8_t d2);
int midi_out_open(int idx);            /* -1 auto */
int midi_in_open(int idx);
void midi_rescan(void);
int midi_out_count(void);
int midi_in_count(void);
const char *midi_out_name(int i);
const char *midi_in_name(int i);
int midi_out_current(void);
int midi_in_current(void);
uint32_t midi_activity(void);
uint32_t midi_out_sent(void);
const char *midi_last_text(void);
void midi_send_note(int ch, int note, int vel, int on);
void midi_send_cc(int ch, int cc, int val);

/* ---------------------------------------------------------------------------------------------------- tabs --- */
const char *tab_name(int t);
const char *tab_short(int t);
int tab_mode(int t);                   /* the engine mode a tab drives, -1 none */
void tabs_init(void);
void tabs_enter(int tab, int reveal);
void tabs_tab(int delta);
int tabs_current(void);
void tabs_draw(Rect content);
void tabs_knobs(KnobBar *kb);
void tabs_press(int p);
void tabs_release(int p);
void tabs_midi_action(int act, int on, int val);
void tabs_midi_learned(int type, int ch, int num);
const char *tabs_title(void);
const char *tabs_subtitle(void);
Col tabs_accent(void);
void tabs_learn_into(int idx);
void tabs_perf_sync(void);
int tab_part(int t);
int tab_on(int t);
int tab_channel(int t);
void tab_channel_step(int dir);
void tab_set_channel(int t, int ch);
void tab_octave_step(int dir);
int tab_octave(int t);
int tab_for_mode(int mode);
void tab_toggle(int t);
void tabs_panic(void);
void tabs_midi_learn_into(int idx);
int wrapi_pub(int v, int n);
const char *key_name_short(void);
const char *scale_name_short(void);
void pad_test_down(int p);
void pad_test_up(int p);
void pad_test_stick(int i, float v);
void midi_learn_start(void);
void midi_learn_stop(void);
int midi_learn_armed(void);
int midi_writable_node(int i);
int midi_readable_node(int i);
void midi_test_bytes(const char *hex);
int turn_step4(int i, float v);
void tabs_frame(uint32_t ms, float lx, float ly, float rx, float ry);
int tabs_overlay(void);                /* 0 none, 1 the tricks */
void tabs_overlay_key(int p, int down);
void tabs_overlay_draw(void);

/* song_form.c: the form (blocks of bars), its timeline, and what it makes the right-hand tabs do */
void form_init(void);
void form_transport(int running, uint32_t p);
int form_pulse(uint32_t p);            /* before the engines make pulse p; 1 = the song is over, make nothing */
void form_service(void);
void form_draw(Rect content);
void form_press(int p);
void form_frame(float lx, float ly, float rx, float ry);
void form_knobs(KnobBar *kb);
int form_current(void);
int form_selected(void);
int form_total_bars(void);
int form_block_start(int i);
const char *form_section_name(int i);
const char *form_subtitle(void);
const char *form_status_text(void);
int form_active(void);
void form_jump(int i);

/* settings_tab.c */
void settings_tab_init(void);
void settings_tab_draw(Rect content);
void settings_tab_knobs(KnobBar *kb);
void settings_tab_press(int p);
void settings_tab_release(int p);
void settings_tab_frame(uint32_t dt, float lx, float ly, float rx, float ry);
const char *settings_tab_title(void);
const char *settings_tab_subtitle(void);

/* ui.c: the chrome around the page, the toasts, and the gamepad */
void ui_init(void);
void ui_step(void);                    /* sticks and timers (locked) */
int ui_frame(void);                    /* draws when due; 1 = present it */
const char *tabs_hint(void);
void ui_draw_all(void);
void ui_press(int p);
void ui_release(int p);
void ui_quit_request(void);
int ui_quitting(void);
int ui_wants_fullscreen_toggle(void);

/* main.c */
extern char R36_DATA[1024];            /* where config and the engine's store live */
extern char R36_DIR[1024];             /* the program's folder: fonts and the licenses */
extern int R36_W, R36_H;
extern int R36_QUIT;
uint32_t r36_ms(void);
void r36_log(const char *fmt, ...);
