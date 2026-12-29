/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * The little of SDL that the app's own code names, for the plug-in: there the DAW has the window and the clock, so SDL
 * itself is not in it. engine.c has the three functions. */
#ifndef S4A_SDL_SHIM_H
#define S4A_SDL_SHIM_H
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
typedef struct SDL_mutex SDL_mutex;
typedef union SDL_Event SDL_Event;
SDL_mutex *SDL_CreateMutex(void);
int SDL_LockMutex(SDL_mutex *m);
int SDL_UnlockMutex(SDL_mutex *m);
#endif
