/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * plugin.h: between the VST3 side (plugin.c) and the window of each system (view_mac.m, view_win.c, view_x11.c) */
#ifndef S4A_PLUGIN_H
#define S4A_PLUGIN_H
#include "engine.h"

typedef struct Plug Plug;
const uint32_t *plug_frame(Plug *p, int w, int h, int force);
int plug_key(Plug *p, int sym, int down);
void plug_mouse(Plug *p, int what, int x, int y, int d);
void plug_blur(Plug *p);

/* the window: a child of the DAW's. frame is the host's IPlugFrame (Linux finds its timer there) */
extern const char *const WIN_TYPE;                             /* the platform type VST3 knows it by */
void *win_open(Plug *p, void *parent, int w, int h, void *frame);
void win_size(void *win, int w, int h);
void win_close(void *win);
#define WIN_MS 30                                              /* between two pictures */
#endif
