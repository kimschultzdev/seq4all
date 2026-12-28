/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * input: the R36's gamepad, read by physical position from the firmware's own button map (the launcher exports it),
 * or as an SDL game controller on other firmwares. A keyboard drives it on the desktop, and a test script drives
 * both for screenshots. The sticks are polled: their turns become the four knobs on the menu pages and the
 * pads' key, octave, extensions and velocity on PERFORM. */
#include "r36.h"

Pad PAD;
static uint32_t prev_down;
static int raw_mode;
static SDL_Joystick *joy;
static SDL_GameController *gcs[8], *gc;  /* all of them are listened to: a phone counts some keyboards and remotes as one */
static int n_gc;                         /* gc: the first, 0 = there is none */
static char name_buf[64] = "none";

/* the raw button each physical button is, from the firmware's map */
static int raw_btn[NPB];
static int axis_idx[4] = {0, 1, 2, 3};
static float axis_inv[4] = {1, 1, 1, 1};
static int hat_dpad = 1;
static uint32_t test_down;
static float test_axis[4];
static int test_axis_set[4];

static int envi(const char *k, int def)
{
    const char *v = getenv(k);
    return v && *v ? atoi(v) : def;
}
static float envf(const char *k, float def)
{
    const char *v = getenv(k);
    return v && *v ? (float)atof(v) : def;
}
static int has_env(const char *k) { const char *v = getenv(k); return v && *v; }

/* daw4all's keys */
static int keyboard_bit(SDL_Keycode k)
{
    switch (k) {
    case SDLK_UP: return PB_UP;
    case SDLK_DOWN: return PB_DOWN;
    case SDLK_LEFT: return PB_LEFT;
    case SDLK_RIGHT: return PB_RIGHT;
    case SDLK_z: return PB_A;
    case SDLK_x: return PB_B;
    case SDLK_s: return PB_X;
    case SDLK_a: return PB_Y;
    case SDLK_q: return PB_L1;
    case SDLK_w: return PB_R1;
    case SDLK_1: return PB_L2;
    case SDLK_2: return PB_R2;
    case SDLK_3: return PB_L3;
    case SDLK_4: return PB_R3;
    case SDLK_RETURN: case SDLK_SPACE: return PB_START;
    case SDLK_LSHIFT: case SDLK_RSHIFT: return PB_SELECT;
    default: return -1;
    }
}
/* by position, as in daw4all: right = A, bottom = B, top = X, left = Y (the handheld's labels) */
static int gc_bit(int b)
{
    static const int8_t T_[SDL_CONTROLLER_BUTTON_MAX] = {
        [SDL_CONTROLLER_BUTTON_A] = PB_B + 1, [SDL_CONTROLLER_BUTTON_B] = PB_A + 1, [SDL_CONTROLLER_BUTTON_X] = PB_Y + 1,
        [SDL_CONTROLLER_BUTTON_Y] = PB_X + 1, [SDL_CONTROLLER_BUTTON_BACK] = PB_SELECT + 1, [SDL_CONTROLLER_BUTTON_START] = PB_START + 1,
        [SDL_CONTROLLER_BUTTON_LEFTSTICK] = PB_L3 + 1, [SDL_CONTROLLER_BUTTON_RIGHTSTICK] = PB_R3 + 1,
        [SDL_CONTROLLER_BUTTON_LEFTSHOULDER] = PB_L1 + 1, [SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] = PB_R1 + 1,
        [SDL_CONTROLLER_BUTTON_DPAD_UP] = PB_UP + 1, [SDL_CONTROLLER_BUTTON_DPAD_DOWN] = PB_DOWN + 1,
        [SDL_CONTROLLER_BUTTON_DPAD_LEFT] = PB_LEFT + 1, [SDL_CONTROLLER_BUTTON_DPAD_RIGHT] = PB_RIGHT + 1};
    return b >= 0 && b < SDL_CONTROLLER_BUTTON_MAX ? T_[b] - 1 : -1;
}
static uint32_t key_down, tapped;       /* tapped: pressed since the last frame, even if it is already up again */
static int gc_button(SDL_GameControllerButton b)
{
    for (int i = 0; i < n_gc; i++) if (SDL_GameControllerGetButton(gcs[i], b)) return 1;
    return 0;
}
static int gc_axis(SDL_GameControllerAxis a)            /* of the pad that pushes it furthest */
{
    int v = 0;
    for (int i = 0; i < n_gc; i++) { int k = SDL_GameControllerGetAxis(gcs[i], a); if (abs(k) > abs(v)) v = k; }
    return v;
}
static void gc_name(SDL_GameController *c)
{
    const char *n = c ? SDL_GameControllerName(c) : "keyboard";
    snprintf(name_buf, sizeof name_buf, "%s", n ? n : "gamepad");
}
static int gc_add(int index)
{
    SDL_GameController *c = n_gc < 8 && SDL_IsGameController(index) ? SDL_GameControllerOpen(index) : 0;
    if (!c) return 0;
    for (int i = 0; i < n_gc; i++) if (gcs[i] == c) { SDL_GameControllerClose(c); return 0; }      /* SDL tells of the first ones twice */
    gcs[n_gc++] = c;
    gc = gcs[0];
    gc_name(c);
    return 1;
}
static int gc_remove(SDL_JoystickID id)
{
    for (int i = 0; i < n_gc; i++)
        if (SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(gcs[i])) == id) {
            SDL_GameControllerClose(gcs[i]);
            gcs[i] = gcs[--n_gc];
            gc = n_gc ? gcs[0] : 0;
            gc_name(gc);
            return 1;
        }
    return 0;
}
static int raw_button(int b)
{
    if (!joy || b < 0) return 0;
    if (b < SDL_JoystickNumButtons(joy)) return SDL_JoystickGetButton(joy, b) ? 1 : 0;
    return 0;
}
void pad_init(void)
{
    static const struct { const char *env, *env2; int pb, def; } M[] = {
        {"S4A_BTN_EAST", "DEVICE_BTN_EAST", PB_A, 1}, {"S4A_BTN_SOUTH", "DEVICE_BTN_SOUTH", PB_B, 0},
        {"S4A_BTN_NORTH", "DEVICE_BTN_NORTH", PB_X, 2}, {"S4A_BTN_WEST", "DEVICE_BTN_WEST", PB_Y, 3},
        {"S4A_BTN_L1", "DEVICE_BTN_TL", PB_L1, 4}, {"S4A_BTN_R1", "DEVICE_BTN_TR", PB_R1, 5},
        {"S4A_BTN_L2", "DEVICE_BTN_TL2", PB_L2, 6}, {"S4A_BTN_R2", "DEVICE_BTN_TR2", PB_R2, 7},
        {"S4A_BTN_SELECT", "DEVICE_BTN_SELECT", PB_SELECT, 8}, {"S4A_BTN_START", "DEVICE_BTN_START", PB_START, 9},
        {"S4A_BTN_L3", "DEVICE_BTN_THUMBL", PB_L3, 11}, {"S4A_BTN_R3", "DEVICE_BTN_THUMBR", PB_R3, 12},
        {"S4A_BTN_UP", "DEVICE_BTN_DPAD_UP", PB_UP, 13}, {"S4A_BTN_DOWN", "DEVICE_BTN_DPAD_DOWN", PB_DOWN, 14},
        {"S4A_BTN_LEFT", "DEVICE_BTN_DPAD_LEFT", PB_LEFT, 15}, {"S4A_BTN_RIGHT", "DEVICE_BTN_DPAD_RIGHT", PB_RIGHT, 16}};
    const char *mode = getenv("S4A_PAD");
    int any = 0;
    for (unsigned i = 0; i < sizeof M / sizeof M[0]; i++) {
        raw_btn[M[i].pb] = has_env(M[i].env) ? envi(M[i].env, M[i].def)
                           : has_env(M[i].env2) ? envi(M[i].env2, M[i].def) : M[i].def;
        if (has_env(M[i].env) || has_env(M[i].env2)) any = 1;
    }
    raw_mode = mode && !strcasecmp(mode, "gc") ? 0 : (mode && !strcasecmp(mode, "native")) ? 1 : any;
    axis_idx[0] = envi("S4A_AXIS_LX", 0);
    axis_idx[1] = envi("S4A_AXIS_LY", 1);
    axis_idx[2] = envi("S4A_AXIS_RX", 2);
    axis_idx[3] = envi("S4A_AXIS_RY", 3);
    axis_inv[0] = envf("S4A_INVERT_LX", 0) != 0 ? -1.f : 1.f;
    axis_inv[1] = envf("S4A_INVERT_LY", 1) != 0 ? -1.f : 1.f;   /* a stick's Y is down-positive; up is + */
    axis_inv[2] = envf("S4A_INVERT_RX", 0) != 0 ? -1.f : 1.f;
    axis_inv[3] = envf("S4A_INVERT_RY", 1) != 0 ? -1.f : 1.f;
    hat_dpad = envi("S4A_HAT", 1);
    if (!raw_mode)
        for (int i = 0; i < SDL_NumJoysticks(); i++) gc_add(i);
    if (raw_mode && SDL_NumJoysticks() > 0) joy = SDL_JoystickOpen(0);
    if (!joy && !gc && SDL_NumJoysticks() > 0) joy = SDL_JoystickOpen(0);
    if (gc) gc_name(gc);
    else if (joy) snprintf(name_buf, sizeof name_buf, "%s", SDL_JoystickName(joy));
    else snprintf(name_buf, sizeof name_buf, "keyboard");
    r36_log("pad: %s (%s, %d buttons, %d axes)", name_buf, raw_mode ? "firmware map" : gc ? "game controller" : "raw",
            joy ? SDL_JoystickNumButtons(joy) : 0, joy ? SDL_JoystickNumAxes(joy) : 0);
    memset(&PAD, 0, sizeof PAD);
    prev_down = key_down = tapped = test_down = 0;
    PAD.kb = !joy && !gc && !getenv("S4A_HANDHELD");
}
const char *pad_name(void) { return name_buf; }
void pad_shutdown(void)
{
    while (n_gc) SDL_GameControllerClose(gcs[--n_gc]);
    if (joy) SDL_JoystickClose(joy);
    gc = NULL;
    joy = NULL;
}
void pad_event(const SDL_Event *e)
{
    int p;
    switch (e->type) {
    case SDL_KEYDOWN:
    case SDL_KEYUP:
        if (e->key.keysym.sym == SDLK_AC_BACK) {        /* Android's Back, a gesture or a key: B, as one short press */
            if (e->type == SDL_KEYDOWN && !e->key.repeat) tapped |= BITP(PB_B);
            break;
        }
        p = keyboard_bit(e->key.keysym.sym);
        if (p < 0) break;
        if (e->type == SDL_KEYDOWN) { key_down |= BITP(p); if (!e->key.repeat) tapped |= BITP(p); PAD.kb = 1; if (PAD.ptr == 2) PAD.ptr = 0; }
        else key_down &= ~BITP(p);
        break;
    case SDL_WINDOWEVENT: if (e->window.event == SDL_WINDOWEVENT_FOCUS_LOST) key_down = 0; break;
    case SDL_CONTROLLERBUTTONDOWN:
        p = gc && !raw_mode ? gc_bit(e->cbutton.button) : -1;
        if (p >= 0) {
            tapped |= BITP(p);
            PAD.kb = PAD.ptr = 0;
            if (n_gc > 1) gc_name(SDL_GameControllerFromInstanceID(e->cbutton.which));
        }
        break;
    case SDL_JOYBUTTONDOWN:
        if (!joy) break;
        PAD.kb = PAD.ptr = 0;
        for (p = 0; p < NPB; p++) if (raw_btn[p] == e->jbutton.button) tapped |= BITP(p);
        break;
    default: break;
    }
    if (e->type == SDL_CONTROLLERDEVICEADDED && !raw_mode) {
        if (gc_add(e->cdevice.which)) { PAD.kb = 0; r36_log("pad: %s (game controller, hot-plugged)", name_buf); }
    } else if (e->type == SDL_CONTROLLERDEVICEREMOVED && !raw_mode) {
        if (gc_remove(e->cdevice.which)) r36_log("pad: controller removed, now %s", name_buf);
    }
}

static float axis(int i)
{
    float v = 0;
    const Uint8 *k;
    if (test_axis_set[i]) return test_axis[i];
    if (joy && axis_idx[i] < SDL_JoystickNumAxes(joy)) v = (float)SDL_JoystickGetAxis(joy, axis_idx[i]) / 32767.0f * axis_inv[i];
    else if (gc) {
        SDL_GameControllerAxis a = i == 0 ? SDL_CONTROLLER_AXIS_LEFTX : i == 1 ? SDL_CONTROLLER_AXIS_LEFTY
                                  : i == 2 ? SDL_CONTROLLER_AXIS_RIGHTX : SDL_CONTROLLER_AXIS_RIGHTY;
        v = (float)gc_axis(a) / 32767.0f * axis_inv[i];
    }
    k = SDL_GetKeyboardState(NULL);
    if (i == 0) v += (k[SDL_SCANCODE_L] - k[SDL_SCANCODE_J]) * 0.75f;
    if (i == 1) v += (k[SDL_SCANCODE_I] - k[SDL_SCANCODE_K]) * 0.75f;
    if (i == 2) v += (k[SDL_SCANCODE_H] - k[SDL_SCANCODE_F]) * 0.75f;
    if (i == 3) v += (k[SDL_SCANCODE_T] - k[SDL_SCANCODE_G]) * 0.75f;
    return v < -1 ? -1 : v > 1 ? 1 : v;
}
void pad_frame(void)
{
    uint32_t now = 0;
    if (joy) {
        for (int p = 0; p < NPB; p++)
            if (raw_button(raw_btn[p])) now |= BITP(p);
        if (hat_dpad) {
            int h = SDL_JoystickGetHat(joy, 0);
            if (h & SDL_HAT_UP) now |= BITP(PB_UP);
            if (h & SDL_HAT_DOWN) now |= BITP(PB_DOWN);
            if (h & SDL_HAT_LEFT) now |= BITP(PB_LEFT);
            if (h & SDL_HAT_RIGHT) now |= BITP(PB_RIGHT);
        }
        if (envi("S4A_TRIGGERS", 1)) {           /* L2 / R2 as axes, where the firmware reports them that way */
            int al = envi("S4A_AXIS_L2", 4), ar = envi("S4A_AXIS_R2", 5);
            int na = SDL_JoystickNumAxes(joy);
            if (al >= 0 && al < na && SDL_JoystickGetAxis(joy, al) > 8000) now |= BITP(PB_L2);
            if (ar >= 0 && ar < na && SDL_JoystickGetAxis(joy, ar) > 8000) now |= BITP(PB_R2);
        }
    }
    if (gc) {
        for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; b++)
            if (gc_bit(b) >= 0 && gc_button((SDL_GameControllerButton)b)) now |= BITP(gc_bit(b));
        if (gc_axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 8000) now |= BITP(PB_L2);
        if (gc_axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 8000) now |= BITP(PB_R2);
    }
    now |= key_down | tapped;
    tapped = 0;
    now |= test_down;
    PAD.down = now;
    PAD.pressed = now & ~prev_down;
    PAD.released = prev_down & ~now;
    prev_down = now;
    float dz_raw[4] = {axis(0), axis(1), axis(2), axis(3)}, dz = 0.16f;
    const char *d = getenv("S4A_DEADZONE");
    if (d && *d) dz = (float)atof(d);
    for (int i = 0; i < 4; i++) {
        float v = dz_raw[i];
        if (fabsf(v) < dz) v = 0;
        else v = (v - (v > 0 ? dz : -dz)) / (1.0f - dz);
        if (v < -1) v = -1;
        if (v > 1) v = 1;
        if (i == 0) PAD.lx = v;
        if (i == 1) PAD.ly = v;
        if (i == 2) PAD.rx = v;
        if (i == 3) PAD.ry = v;
    }
}
void pad_test_down(int p) { if (p >= 0 && p < NPB) { test_down |= BITP(p); PAD.kb = PAD.ptr = 0; } }
void pad_test_up(int p) { if (p >= 0 && p < NPB) test_down &= ~BITP(p); }
void pad_test_stick(int i, float v)
{
    if (i < 0 || i > 3) return;
    test_axis[i] = v;
    test_axis_set[i] = 1;
}
