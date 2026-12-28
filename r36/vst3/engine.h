/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * engine.h: what the plug-in asks of the app. The app keeps its state in globals, so every instance of the plug-in loads
 * its own copy of the engine library (plugin.c) and talks to it through this table. */
#ifndef S4A_ENGINE_H
#define S4A_ENGINE_H
#include <stdint.h>

typedef struct { uint32_t at; uint8_t st, a, b; } S4AEv;       /* a MIDI message, at a sample of the block */
typedef struct {
    int frames, playing;
    double rate, bpm, beats;                                   /* beats: quarter notes since the start of the DAW's song */
} S4ABlock;
enum { SK_UP = 256, SK_DOWN, SK_LEFT, SK_RIGHT, SK_SHIFT, SK_ENTER };        /* other keys are their small letter */
enum { SM_DOWN, SM_MOVE, SM_UP, SM_WHEEL };
#define S4A_ENGINE_API 1
#define S4A_MAX_EV 4096
typedef struct {
    int api;
    void (*open)(const char *data_dir);                        /* once */
    void (*close)(void);
    void (*save)(void);                                        /* everything into data_dir */
    int (*process)(const S4ABlock *b, const S4AEv *in, int n_in, S4AEv *out);        /* audio thread; returns how many are in out */
    void (*silence)(void);                                     /* stop, and forget what is owed */
    const uint32_t *(*frame)(int w, int h, int force);         /* 0x00RRGGBB pixels, or 0 when nothing changed */
    int (*key)(int sym, int down);                             /* 1 = the app uses this key */
    void (*mouse)(int what, int x, int y, int d);
    void (*blur)(void);                                        /* the keyboard went away: let everything go */
} S4AEngine;
typedef const S4AEngine *(*S4AEngineFn)(void);                 /* exported as s4a_engine */
#endif
