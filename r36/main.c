/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 *
 * seq4all: the app around the seq4all engine (src/core) for handhelds, computers and the Switch. SDL2 for the window and
 * the pad, the system's MIDI for the synths. No audio of its own.
 *
 * Build: make host (this computer) / make aarch64 (handheld) / make port (PortMaster zip) / make dist (every package).
 * Run:   S4A_RES=WxH, S4A_DATA=dir, S4A_HANDHELD=1, S4A_SCRIPT="500:tap=A,1000:shot=a.png", S4A_SECONDS=n, S4A_TAP=ms,
 *        S4A_MIDI_IN=/dev/..., S4A_MIDI_OUT=/dev/... ("none" turns one off; on Linux a FIFO works too). */
#include "r36.h"
#include <signal.h>
#if defined(__APPLE__) || defined(__GLIBC__)
#include <execinfo.h>
static void on_crash(int sig)
{
    void *bt[64];
    int n = backtrace(bt, 64);
    fprintf(stderr, "\n[seq4all] CRASH signal %d\n", sig);
    backtrace_symbols_fd(bt, n, 2);
    _exit(128 + sig);
}
#define CATCH(s) signal(s, on_crash)
#else
#define CATCH(s) (void)0
#endif
#ifdef __ANDROID__
#include <android/log.h>
#endif
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#define MKDIR(p) mkdir(p, 0755)
#endif

char R36_DATA[1024] = "data", R36_DIR[1024] = ".";
int R36_W = 720, R36_H = 720, R36_QUIT;
static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_Texture *tex;

void r36_log(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
#ifdef __ANDROID__
    __android_log_vprint(ANDROID_LOG_INFO, "seq4all", fmt, ap);
#else
    fputs("[seq4all] ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
#endif
    va_end(ap);
}
uint32_t r36_ms(void) { return SDL_GetTicks(); }

static void mkdir_p(const char *p)
{
    char t[1024];
    snprintf(t, sizeof t, "%s", p);
    for (size_t i = 1; t[i]; i++)
        if ((t[i] == '/' || t[i] == '\\') && t[i - 1] != ':') { char c = t[i]; t[i] = 0; MKDIR(t); t[i] = c; }
    MKDIR(t);
}
/* where songs and settings live. S4A_DATA wins; a `data` folder beside the program makes it portable */
static void data_paths(void)
{
    const char *env = getenv("S4A_DATA");
    char *base = SDL_GetBasePath();
    char beside[1100];
    struct stat st;
    if (base) { snprintf(R36_DIR, sizeof R36_DIR, "%s", base); SDL_free(base); }
    snprintf(beside, sizeof beside, "%sdata", base ? R36_DIR : "./");
    if (env && *env) snprintf(R36_DATA, sizeof R36_DATA, "%s", env);
#if defined(__SWITCH__)
    else if (stat("sdmc:/", &st) == 0) snprintf(R36_DATA, sizeof R36_DATA, "sdmc:/switch/seq4all");
#elif defined(__APPLE__)
    else if (getenv("HOME")) snprintf(R36_DATA, sizeof R36_DATA, "%s/Library/Application Support/seq4all", getenv("HOME"));
#elif defined(_WIN32)
    else if (stat(beside, &st) != 0 && getenv("APPDATA")) snprintf(R36_DATA, sizeof R36_DATA, "%s\\seq4all", getenv("APPDATA"));
#else
    else if (stat(beside, &st) != 0 && !getenv("S4A_HANDHELD") && getenv("XDG_DATA_HOME")) snprintf(R36_DATA, sizeof R36_DATA, "%s/seq4all", getenv("XDG_DATA_HOME"));
    else if (stat(beside, &st) != 0 && !getenv("S4A_HANDHELD") && getenv("HOME")) snprintf(R36_DATA, sizeof R36_DATA, "%s/.local/share/seq4all", getenv("HOME"));
#endif
    else snprintf(R36_DATA, sizeof R36_DATA, "%s", beside);
    (void)st;
    mkdir_p(R36_DATA);
}

/* -------------------------------------------------------------------------------------------- screenshots --- */
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
static void shot_png(const char *path)
{
    int w = CV.w, h = CV.h;
    unsigned char *rgb = (unsigned char *)malloc((size_t)w * h * 3);
    if (!rgb) return;
    for (int i = 0; i < w * h; i++) {
        rgb[i * 3] = (unsigned char)(CV.px[i] >> 16);
        rgb[i * 3 + 1] = (unsigned char)(CV.px[i] >> 8);
        rgb[i * 3 + 2] = (unsigned char)CV.px[i];
    }
    stbi_write_png(path, w, h, 3, rgb, w * 3);
    free(rgb);
    r36_log("shot %s (%dx%d)", path, w, h);
}

/* ------------------------------------------------------------------------------------------------ window --- */
static int canvas_make(void)                            /* the picture follows the window's size */
{
    int w = 0, h = 0;
    if (SDL_GetRendererOutputSize(ren, &w, &h) != 0 || w < 16 || h < 16) return tex != 0;
    if (tex && w == R36_W && h == R36_H) return 1;
    if (tex) SDL_DestroyTexture(tex);
    R36_W = w;
    R36_H = h;
    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
    if (!tex) { r36_log("texture: %s", SDL_GetError()); return 0; }
    draw_init(w, h);
    ui_mark_dirty();
    return 1;
}
static int window_make(int w, int h, int fullscreen)
{
    win = SDL_CreateWindow("seq4all", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h,
                           (fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : SDL_WINDOW_RESIZABLE) | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!win) { r36_log("window: %s", SDL_GetError()); return 0; }
    SDL_SetWindowMinimumSize(win, 320, 240);
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) { r36_log("renderer: %s", SDL_GetError()); return 0; }
    if (!canvas_make()) return 0;
    SDL_ShowCursor(fullscreen ? SDL_DISABLE : SDL_ENABLE);
    r36_log("video: %s, %dx%d, pad %s", SDL_GetCurrentVideoDriver(), R36_W, R36_H, pad_name());
    return 1;
}

/* ------------------------------------------------------------------------------------------------- script --- */
#define NCMD 4096
typedef struct { uint32_t t; char cmd[12]; char arg[200]; } Cmd;
static Cmd *cmds;
static int ncmd, ci;
static void cmd_add(uint32_t t, const char *c, const char *a)
{
    if (ncmd >= NCMD) { r36_log("script: too long"); return; }
    cmds[ncmd].t = t;
    snprintf(cmds[ncmd].cmd, sizeof cmds[ncmd].cmd, "%s", c);
    snprintf(cmds[ncmd++].arg, sizeof cmds[0].arg, "%s", a);
}
static int bname(const char *s)
{
    static const char *const N[NPB] = {"A", "B", "X", "Y", "UP", "DOWN", "LEFT", "RIGHT", "L1", "R1", "L2", "R2", "L3", "R3", "START", "SELECT"};
    for (int i = 0; i < NPB; i++) if (!strcmp(s, N[i])) return i;
    return -1;
}
static void script_parse(const char *s)                 /* "ms:command=argument,..." ; tap = down, S4A_TAP ms, up */
{
    uint32_t hold = getenv("S4A_TAP") ? (uint32_t)atoi(getenv("S4A_TAP")) : 70u;
    cmds = (Cmd *)calloc(NCMD, sizeof *cmds);
    while (cmds && *s) {
        char tok[256], *colon, *eq;
        size_t n = strcspn(s, ",");
        snprintf(tok, sizeof tok, "%.*s", (int)(n < 255 ? n : 255), s);
        s += n + (s[n] == ',');
        if (!(colon = strchr(tok, ':'))) continue;
        *colon++ = 0;
        eq = strchr(colon, '=');
        if (eq) *eq++ = 0;
        uint32_t t = (uint32_t)atoi(tok);
        if (!strcmp(colon, "tap")) { cmd_add(t, "down", eq ? eq : ""); cmd_add(t + hold, "up", eq ? eq : ""); }
        else cmd_add(t, colon, eq ? eq : "");
    }
}
static void buttons(void)                               /* locked */
{
    pad_frame();
    for (int p = 0; p < NPB; p++) {
        if (PAD.pressed & BITP(p)) ui_press(p);
        if (PAD.released & BITP(p)) ui_release(p);
    }
    PAD.pressed = PAD.released = 0;
}
static void script_run(uint32_t now)
{
    while (ci < ncmd && cmds[ci].t <= now) {
        Cmd *c = &cmds[ci++];
        int b = bname(c->arg), x = 0, y = 0, d = 0, i;
        float v;
        if (!strcmp(c->cmd, "shot")) {                  /* unlocked: a picture must not hold the clock */
            ui_draw_all();
            shot_png(c->arg);
            continue;
        }
        if (!strcmp(c->cmd, "draw")) { ui_draw_all(); continue; }
        shell_lock();
        if (!strcmp(c->cmd, "down") && b >= 0) { pad_test_down(b); buttons(); }
        else if (!strcmp(c->cmd, "up") && b >= 0) { pad_test_up(b); buttons(); }
        else if (!strcmp(c->cmd, "stick")) { if (sscanf(c->arg, "%d:%f", &i, &v) == 2) pad_test_stick(i, v); }
        else if (!strcmp(c->cmd, "tab")) tabs_enter(atoi(c->arg));
        else if (!strcmp(c->cmd, "midi")) midi_test_bytes(c->arg);
        else if (!strcmp(c->cmd, "touch") || !strcmp(c->cmd, "hold") || !strcmp(c->cmd, "mclick") || !strcmp(c->cmd, "drag")) {
            int dx = 0, dy = 0, id = 1;                 /* touch=KNOB:2:0  hold=PERF:3:0@2 (finger 2)  drag=KNOB:2:0/0/-60 */
            char *at = strchr(c->arg, '@'), *sl = strchr(c->arg, '/');
            if (at) { id = atoi(at + 1); *at = 0; }
            if (sl) { sscanf(sl, "/%d/%d", &dx, &dy); *sl = 0; }
            if (!ui_test_find(c->arg, &x, &y)) r36_log("script: cannot do %s=%s", c->cmd, c->arg);
            else if (c->cmd[0] == 'm') { ui_mouse_down(x, y); ui_mouse_move(x + dx, y + dy); ui_mouse_up(); }
            else {
                ui_finger(0, id, x, y);
                for (i = 1; i <= 10 && c->cmd[0] == 'd'; i++) ui_finger(1, id, x + dx * i / 10, y + dy * i / 10);
                if (c->cmd[0] != 'h') ui_finger(2, id, x + dx, y + dy);
                ui_draw_all();                          /* the next command finds what is there now */
            }
        } else if (!strcmp(c->cmd, "lift")) ui_finger(2, atoi(c->arg) ? atoi(c->arg) : 1, 0, 0);
        else if (!strcmp(c->cmd, "finger")) { PAD.ptr = atoi(c->arg); ui_draw_all(); }
        else if (!strcmp(c->cmd, "hots")) { ui_draw_all(); ui_test_list(); }
        else if (!strcmp(c->cmd, "ink")) { ui_draw_all(); ui_test_ink(); }
        else if (!strcmp(c->cmd, "fdown") && sscanf(c->arg, "%d:%d:%d", &i, &x, &y) == 3) ui_finger(0, i, x, y);
        else if (!strcmp(c->cmd, "fmove") && sscanf(c->arg, "%d:%d:%d", &i, &x, &y) == 3) ui_finger(1, i, x, y);
        else if (!strcmp(c->cmd, "away")) ui_pointer_cancel();
        else if (!strcmp(c->cmd, "press") && sscanf(c->arg, "%d:%d", &x, &y) == 2) ui_mouse_down(x, y);
        else if (!strcmp(c->cmd, "move") && sscanf(c->arg, "%d:%d", &x, &y) == 2) ui_mouse_move(x, y);
        else if (!strcmp(c->cmd, "release")) ui_mouse_up();
        else if (!strcmp(c->cmd, "click") && sscanf(c->arg, "%d:%d", &x, &y) == 2) { ui_mouse_down(x, y); ui_mouse_up(); }
        else if (!strcmp(c->cmd, "wheel") && sscanf(c->arg, "%d:%d:%d", &x, &y, &d) == 3) ui_wheel(x, y, d);
        else if (!strcmp(c->cmd, "state")) ui_state();
        else if (!strcmp(c->cmd, "quit")) R36_QUIT = 1;
        else r36_log("script: cannot do %s=%s", c->cmd, c->arg);
        shell_unlock();
    }
}

/* -------------------------------------------------------------------------------------------------- events --- */
static void to_canvas(int *x, int *y)
{
    int w = 0, h = 0;
    SDL_GetWindowSize(win, &w, &h);
    if (w > 0 && h > 0) { *x = *x * CV.w / w; *y = *y * CV.h / h; }
}
static void all_quiet_and_saved(void)
{
    tabs_panic();                                       /* held and latched pads, a held chord ... */
    ui_pointer_cancel();
    clock_stop();                                       /* ... and what the engines owe: no note is left hanging */
    shell_autosave();
    shell_save_settings();
    cfg_flush(1);
}
static void event(const SDL_Event *e, int handheld)
{
    int x, y;
    switch (e->type) {
    case SDL_QUIT: R36_QUIT = 1; break;
    case SDL_APP_WILLENTERBACKGROUND: all_quiet_and_saved(); break;       /* Android freezes an app that is away, or ends it unasked */
    case SDL_APP_DIDENTERFOREGROUND: ui_mark_dirty(); break;
    case SDL_WINDOWEVENT:
        if (e->window.event == SDL_WINDOWEVENT_SIZE_CHANGED) canvas_make();
        if (e->window.event == SDL_WINDOWEVENT_FOCUS_LOST) ui_pointer_cancel();
        ui_mark_dirty();
        break;
    case SDL_RENDER_TARGETS_RESET: case SDL_RENDER_DEVICE_RESET: ui_mark_dirty(); break;
    case SDL_KEYDOWN:
        if (e->key.repeat) break;
        if (e->key.keysym.sym == SDLK_ESCAPE && !handheld) R36_QUIT = 1;
        if (e->key.keysym.sym == SDLK_F11 && !handheld)
            SDL_SetWindowFullscreen(win, SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
        break;
    case SDL_FINGERDOWN: case SDL_FINGERMOTION: case SDL_FINGERUP: {
        SDL_TouchDeviceType k = SDL_GetTouchDeviceType(e->tfinger.touchId);
        if (k == SDL_TOUCH_DEVICE_INDIRECT_ABSOLUTE || k == SDL_TOUCH_DEVICE_INDIRECT_RELATIVE) break;       /* a laptop's trackpad: that is the mouse */
        ui_finger(e->type == SDL_FINGERDOWN ? 0 : e->type == SDL_FINGERMOTION ? 1 : 2, e->tfinger.fingerId, (int)(e->tfinger.x * CV.w), (int)(e->tfinger.y * CV.h));
        break;
    }
    case SDL_MOUSEBUTTONDOWN:
        if (e->button.button != SDL_BUTTON_LEFT) break;
        x = e->button.x; y = e->button.y;
        to_canvas(&x, &y);
        ui_mouse_down(x, y);
        break;
    case SDL_MOUSEMOTION:
        if (handheld && !PAD.ptr) break;                /* a handheld without a mouse may still speak of one */
        x = e->motion.x; y = e->motion.y; to_canvas(&x, &y); ui_mouse_move(x, y); break;
    case SDL_MOUSEBUTTONUP: if (e->button.button == SDL_BUTTON_LEFT) ui_mouse_up(); break;
    case SDL_MOUSEWHEEL: SDL_GetMouseState(&x, &y); to_canvas(&x, &y); ui_wheel(x, y, e->wheel.y); break;
    default: break;
    }
    pad_event(e);
}

static const char *env_copy(const char *name)           /* Windows moves the environment while Direct3D starts */
{
    const char *v = getenv(name);
    char *c = v ? (char *)malloc(strlen(v) + 1) : 0;
    return c ? strcpy(c, v) : 0;
}
int main(int argc, char **argv)
{
    const char *res = env_copy("S4A_RES"), *full = env_copy("S4A_FULLSCREEN"), *secs = env_copy("S4A_SECONDS"), *script = env_copy("S4A_SCRIPT");
    int handheld = getenv("S4A_HANDHELD") != 0, fullscreen = full && atoi(full), w = 720, h = 720;
    int slow = getenv("S4A_SLOW") ? atoi(getenv("S4A_SLOW")) : 0;       /* tests: a picture that takes this many ms */
    SDL_DisplayMode dm;
    (void)argc; (void)argv;
#ifdef __SWITCH__
    handheld = 1;
#endif
    CATCH(SIGSEGV); CATCH(SIGABRT);
    /* Android may end main() and call it again in the same process (a new system font, a new theme): nothing is zero then */
    R36_QUIT = 0;
    win = 0; ren = 0; tex = 0;
    cmds = 0; ncmd = ci = 0;
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");      /* fingers are fingers, and the mouse is a mouse */
    SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
    SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "0");
#ifdef __ANDROID__
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");       /* Back is B (input.c) */
    SDL_SetHint(SDL_HINT_ACCELEROMETER_AS_JOYSTICK, "0");      /* tilting the phone must not move the sticks */
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    data_paths();
    if (!(res && sscanf(res, "%dx%d", &w, &h) == 2)) {
        int ok = SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w > 0;
        if (handheld) { fullscreen = 1; if (ok) { w = dm.w; h = dm.h; } }
        else { w = 960; h = 768; if (ok && dm.h < 900) { h = dm.h * 8 / 10; w = h * 5 / 4; } }
    }
    font_load();
    cfg_load();
    theme_apply(CFG.theme);
    midi_init();
    shell_init();
    pad_init();
    if (!window_make(w, h, fullscreen)) {
#ifndef __ANDROID__                                     /* there it is the app being closed while it starts, and the box would wait for ever */
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "seq4all", SDL_GetError(), 0);
#endif
        midi_shutdown();
        pad_shutdown();
        SDL_Quit();
        return 1;
    }
    if (CFG.midi_out_sel != 255) midi_out_open(CFG.midi_out_sel == 254 ? -2 : CFG.midi_out_sel);
    if (CFG.midi_in_sel != 255) midi_in_open(CFG.midi_in_sel == 254 ? -2 : CFG.midi_in_sel);
    tabs_init();
    if (script) script_parse(script);
    ui_init();
#ifdef __ANDROID__
    if (!strcmp(pad_name(), "keyboard")) PAD.ptr = 2;   /* no gamepad: made for fingers from the first picture on */
#endif
    r36_log("seq4all %s, data %s", R36_VERSION, R36_DATA);
    uint32_t t0 = r36_ms(), end = secs ? (uint32_t)atoi(secs) * 1000u : 0;
    shell_start();
    while (!R36_QUIT) {
        SDL_Event e;
        uint32_t now;
        shell_lock();
        while (SDL_PollEvent(&e)) event(&e, handheld);
        shell_unlock();
        now = r36_ms();
        if (script) script_run(now - t0);
        shell_lock();
        buttons();
        ui_step();
        shell_unlock();
        midi_watch();
        shell_flush();
        if (tex && ui_frame()) {
            if (slow) SDL_Delay((Uint32)slow);
            SDL_UpdateTexture(tex, NULL, CV.px, CV.w * 4);
            SDL_RenderClear(ren);
            SDL_RenderCopy(ren, tex, NULL, NULL);
            SDL_RenderPresent(ren);
        } else SDL_Delay(4);
        if (end && now - t0 > end) R36_QUIT = 1;
    }
    r36_log("quitting");
    shell_stop();
    all_quiet_and_saved();
    midi_shutdown();
    pad_shutdown();
    draw_free();
    if (tex) SDL_DestroyTexture(tex);
    if (ren) SDL_DestroyRenderer(ren);
    if (win) SDL_DestroyWindow(win);
    SDL_Quit();
    free(cmds);
    return 0;
}
