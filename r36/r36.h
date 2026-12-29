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

#define R36_VERSION "0.20"
#define R36_NAME "SEQ4ALL"

typedef uint32_t Col;
#define COL(r, g, b) ((Col)(0xFF000000u | ((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b)))


/* ------------------------------------------------------------------------------------------- canvas/text --- */
typedef struct { int x, y, w, h; } Rect;
static inline Rect R(int x, int y, int w, int h) { Rect r = {x, y, w, h}; return r; }
typedef struct { uint32_t *px; int w, h; } Canvas;
extern Canvas CV;

void draw_init(int w, int h);
void draw_free(void);
void draw_begin(void);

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

void font_load(void);

void ui_mark_dirty(void);
Col tab_accent(int tab);
/* what a page drew where, for the mouse and the touch screen (pointer.c) */
enum { HOT_NONE, HOT_TAB, HOT_PLAY, HOT_HEAD, HOT_SWITCH, HOT_KNOB, HOT_PERF, HOT_SONG, HOT_DRIVE, HOT_ENG, HOT_BOX, HOT_STEP, HOT_PLACE, HOT_CHORD,
       HOT_SETTAB, HOT_SETROW, HOT_SETSW, HOT_BTN, HOT_LAYER, HOT_PANEL, HOT_TEMPO, HOT_MIDI, HOT_MOD, HOT_STICK, HOT_TRACK, HOT_SLICE, HOT_SETVAL, HOT_SETDO, HOT_BPM };
void ui_clear_hot(void);
void ui_hot(Rect r, int code, int a, int b);
void ui_pointer_down(int64_t id, int x, int y);
void ui_pointer_move(int64_t id, int x, int y);
void ui_pointer_up(int64_t id);
void ui_pointer_cancel(void);
void ui_page_changed(void);
void ui_pointer_step(uint32_t t);
void ui_finger(int what, int64_t id, int x, int y);      /* 0 down, 1 move, 2 up */
int ui_touch(void);                    /* a finger was used last: larger things, and buttons that say what they do */
int ui_pointing(void);                 /* there is a mouse or a finger: arrows beside the values */
float ui_stick(int i);                 /* the sticks drawn on the screen, -1..1 */
int ui_test_find(const char *s, int *x, int *y);
void ui_test_list(void);
void ui_test_ink(void);
void ui_mouse_down(int x, int y);
void ui_mouse_move(int x, int y);
void ui_mouse_up(void);
void ui_wheel(int x, int y, int d);
void ui_state(void);
int d_text(int x, int y, int px, const char *s, Col c, int a, int bold);
int d_textw(int px, const char *s, int bold);
void d_text_c(int cx, int y, int px, const char *s, Col c, int a, int bold);
void d_text_r(int rx, int y, int px, const char *s, Col c, int a, int bold);
int d_text_fit(int px, const char *s, int w, int bold);   /* the largest size <= px that fits */
int d_text_clip(int x, int y, int px, const char *s, int maxw, Col c, int a, int bold);

/* --------------------------------------------------------------------------------------------------- pad --- */
enum { PB_A, PB_B, PB_X, PB_Y, PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT, PB_L1, PB_R1, PB_L2, PB_R2, PB_L3, PB_R3,
       PB_START, PB_SELECT, NPB };
#define BITP(p) (1u << (p))
typedef struct {
    uint32_t down, pressed, released;
    float lx, ly, rx, ry;              /* -1..1, up is + */
    int connected;
    int raw;                           /* the firmware's own button map (ROCKNIX) */
    int kb;                            /* the keyboard was used last: hints name its keys */
    int ptr;                           /* 1 the mouse, 2 a finger was used after the last button */
} Pad;
extern Pad PAD;
void pad_init(void);
void pad_event(const SDL_Event *e);
void pad_frame(void);                  /* the sticks, after the dead zone */
void pad_shutdown(void);
const char *pad_name(void);

/* the tabs, in shoulder order: PERFORM first, SETTINGS last */
enum { TAB_PERFORM, TAB_SONG, TAB_STEPS, TAB_BUBBLES, TAB_MOODS, TAB_TUNES, TAB_DICE, TAB_BREAKS, TAB_SETTINGS, NTABS };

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
int theme_contrast(void);
Col theme_ink(Col c);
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
void shell_feed(int mode, const Input *in, uint32_t pressed, uint32_t released, uint32_t kdown, uint32_t kup);
int shell_trick_on(int mode, int t);
void shell_trick(int mode, int t);
void shell_trick_param(int mode, int t, int k, int delta);
void shell_panic_all(void);
void shell_transport_toggle(void);
void shell_engine_force(int mode, int on);
int shell_running(int mode);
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

/* --------------------------------------------------------------------------------------------------- midi --- */
enum { MIDI_NOTE = 1, MIDI_CC = 2 };
void midi_init(void);                  /* midi_map.c, on top of one of the port files */
void midi_byte(uint8_t b);
void midi_sent(uint8_t st, uint8_t d1, uint8_t d2);   /* everything that goes out is told here */
extern int midi_no_echo;
int midi_pack(uint8_t m[3], uint8_t st, uint8_t d1, uint8_t d2);
void midi_sys_init(void);
void midi_sys_shutdown(void);
void midi_shutdown(void);
void midi_poll(void);                  /* read what came in (timing thread) */
void midi_watch(void);                 /* look for devices that came or went (main thread) */
void midi_out(uint32_t ports, uint8_t st, uint8_t d1, uint8_t d2);
int midi_out_open(int idx);            /* -1 auto */
int midi_in_open(int idx);
int midi_out_count(void);
int midi_in_count(void);
const char *midi_out_name(int i);
const char *midi_in_name(int i);
int midi_out_current(void);
int midi_in_current(void);
uint32_t midi_out_sent(void);
const char *midi_last_text(void);

/* --------------------------------------------------------------------------------------------- layers and actions --- */
enum { LY_PLAIN, LY_EDIT, LY_PROJECT };
enum { ACT_NONE, ACT_OK, ACT_BACK, ACT_ALT, ACT_MENU, ACT_UP, ACT_DOWN, ACT_LEFT, ACT_RIGHT, ACT_TAB_PREV, ACT_TAB_NEXT, ACT_MINUS, ACT_PLUS, ACT_PLAY,
       ACT_ONOFF, ACT_CH_DOWN, ACT_CH_UP, ACT_OCT_DOWN, ACT_OCT_UP, ACT_TO_STEPS, ACT_KNOB_PAGE, ACT_SOLO, ACT_ERASE, ACT_MOVE_UP, ACT_MOVE_DOWN, ACT_LATCH,
       ACT_SETTINGS, ACT_PROJECTS, ACT_TEMPO_UP, ACT_TEMPO_DOWN, ACT_BLOCK_PREV, ACT_BLOCK_NEXT, ACT_TO_START, ACT_LOOP, ACT_TAP, ACT_PANIC };
int ui_layer(void);
int ui_sticky(void);                   /* a layer that was opened with the mouse or a finger stays open */
void ui_sticky_set(int layer);
uint32_t ui_layer_ms(void);            /* how long the layer key has been held */
int ui_down(int p);
int ui_ok_held(void);
void ui_cancel_ok(void);
int axis_turn(int i, float v, uint32_t dt);
int ui_action_for(int layer, int b);
const char *ui_action_name(int a);
void ui_do(int a);
void ui_button(int p, int down);       /* a button of the pad, pressed on the screen */
void ui_press(int p);
void ui_release(int p);
void ui_step(void);                    /* sticks, repeats and timers (locked) */

/* ui.c */
void ui_init(void);
int ui_frame(void);                    /* draws when due; 1 = present it */
void ui_draw_all(void);
void ui_quit_request(void);
const char *ui_button_name(int p);
void ui_hint(const char *btn, const char *what);

/* tabs.c */
const char *tab_name(int t);
const char *tab_short(int t);
int tab_mode(int t);                   /* the engine a tab plays, -1 none */
int tab_for_mode(int mode);
int tab_part(int t);                   /* the MIDI part a tab plays on, -1 none or several */
int tab_on(int t);
int tab_live(int t);                   /* it plays right now */
const char *tab_state(int t);
int tab_channel(int t);
int tab_octave(int t);
void tab_toggle(int t);
void tab_channel_set(int t, int dir);
void tab_channel_step(int dir);
void tab_octave_step(int dir);
void tabs_init(void);
void tabs_sync(void);                  /* start and stop the engines to match the switches and the song */
void tabs_enter(int tab);
void tabs_tab(int delta);
int tabs_current(void);
void tabs_panic(void);
int tabs_raw(int p, int down);
int tabs_ok_waits(void);
void tabs_action(int a);
void tabs_frame(uint32_t dt, const float ax[4]);
void tabs_knob(int k, int d);
void tabs_tap(int k);                  /* a dial that was tapped, not turned */
void tabs_hot(int code, int a, int b, int mx, int my);
void tabs_wheel(int code, int a, int b, int d);
void tabs_draw(Rect body);
void tabs_hints(void);
void tabs_learn_into(int idx);
void tabs_midi_action(int act, int on, int val);
void tabs_midi_learned(int type, int ch, int num);
int wrapi_pub(int v, int n);
const char *key_name_short(void);
const char *scale_name_short(void);

/* perform.c */
void perform_draw(Rect body);
void perform_hints(void);
void perform_frame(uint32_t dt, const float ax[4]);
void perform_knob(int k, int d);
void perform_pad(int i, int down);
void perform_mod(int act, int down, int held);
int perform_button(int p, int down);
void perform_midi(int act, int on, int val);
void perform_latch(void);
void perform_sync(void);
void perform_release_all(void);
int perform_live(void);
void perform_state(void);

/* engine_tab.c */
void eng_enter(int t);
void eng_leave(void);
void eng_action(int a);
void eng_release_ok(void);
int eng_ok_now(void);
void eng_frame(uint32_t dt, const float ax[4]);
void eng_knob(int k, int d);
void eng_tap(int k);
void eng_step_drag(int trk, int step, int axis, int d);
void eng_draw(Rect body, int t);
void eng_hints(void);
void eng_hot(int code, int a, int b, int mx, int my);
void eng_wheel(int code, int a, int d);
void eng_state(void);

/* song_form.c: the blocks, their timeline, and what they make the engines do */
extern int form_host;
void form_init(void);
void form_transport(int running, uint32_t p);
int form_pulse(uint32_t p);            /* before the engines make pulse p; 1 = the song is over, make nothing */
void form_service(void);
int form_active(void);
int form_wants(int t);                 /* the current block plays this tab */
int form_total_bars(void);
int form_block_start(int i);
const char *form_section_name(int i);
const char *form_status_text(void);
void form_jump(int i);
void form_step(int d);
void form_rewind(void);
void form_loop_toggle(void);
void form_action(int a);
void form_knob(int k, int d);
void form_frame(uint32_t dt, const float ax[4]);
void form_draw(Rect body);
void form_hints(void);
void form_hot(int code, int a, int b);
void form_wheel(int d);
void form_scroll(int n);
void form_state(void);

/* settings_tab.c */
void settings_enter(void);
void settings_from(int tab);           /* where B goes back to */
void settings_projects(void);
void settings_midi(void);
void settings_scroll(int n);
void settings_draw(Rect body);
void settings_hints(void);
void settings_action(int a);
void settings_frame(uint32_t dt, const float ax[4]);
void settings_hot(int code, int a, int b);
void settings_wheel(int d);
void settings_state(void);

void pad_test_down(int p);
void pad_test_up(int p);
void pad_test_stick(int i, float v);
void midi_learn_start(void);
void midi_learn_stop(void);
int midi_learn_armed(void);
void midi_test_bytes(const char *hex);

/* main.c */
extern char R36_DATA[1024];            /* where config and the engine's store live */
extern char R36_DIR[1024];             /* the program's folder: fonts and the licenses */
extern int R36_W, R36_H;
extern int R36_QUIT;
uint32_t r36_ms(void);
void r36_log(const char *fmt, ...);
