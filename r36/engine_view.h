/* daw4all -- Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * SPDX-License-Identifier: GPL-3.0-or-later -- see LICENSE */
/* gen_view.h -- one read-only snapshot of a GEN engine, for the picture the GEN tab draws.
 * seq4all's own views (s4a_view.h) plus the names and settings they do not carry. Plain C data. */
#pragma once
#ifndef S4A_VIEW
#define S4A_VIEW
#endif
#include "s4a_view.h"

#define GEN_SETS 3
enum { GM_STEPS, GM_PARTICLES, GM_HARMONY, GM_MELODY, GM_SONG, GM_ALEATORIC, GM_BREAKBEAT };   /* seq4all's mode order */

typedef struct {
    int mode;
    union {                                  /* the member that belongs to `mode` */
        S4ASeqView seq;
        S4APartView part;
        S4AMoodsView moods;
        S4ATunesView tunes;
        S4ADiceView dice;
        S4ABreaksView brk;
    } e;
    char title[28], info[44];                /* the picture's two captions */
    char nickname[16];                       /* HARMONY: the progression's everyday name, "" elsewhere */
    char degree[16][12];                     /* HARMONY: the chords' functions in the key, as roman numerals */
    int  nset;                               /* settings that have no knob */
    char set_label[GEN_SETS][16], set_value[GEN_SETS][20];
    char name[32][16];                       /* STEPS: tracks, HARMONY: chords, ALEATORIC: the steps' notes */
    float box[4];                            /* PARTICLES: x0 y0 x1 y1 of the physics box */
    int  scale_n;                            /* PARTICLES: scale notes per octave */
} GenView;

void engine_plain(char *s);                           /* seq4all's private flat / sharp codes to plain letters */
/* engine_view.c. Everything takes the engines' lock by itself. */
void engine_view(int mode, GenView *v);
void engine_knobs(int mode, char label[4][16], char value[4][16], int pct[4]);
void engine_turn(int mode, int knob, int delta);      /* 0..3 K1..K4, 4 SELECT, 5 ALGO, 6 PRESET */
void engine_set_turn(int mode, int setting, int dir);
const char *engine_trick_name(int mode, int t);
void engine_seq_focus(int track, int step);           /* -1, -1: no step held */
void engine_seq_toggle(int track, int step);
void engine_seq_mute(int track);
int engine_seq_note(int track, int step, int *part);  /* the MIDI note the step plays, -1 none */
