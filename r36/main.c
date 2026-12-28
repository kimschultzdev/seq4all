/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 *
 * seq4all R36: the Linux handheld around the seq4all engine (src/core), recompiled for the R36 Ultra's 720x720
 * screen. SDL2 for the window and the pad, Linux's raw MIDI for the synths. No audio of its own.
 *
 * Build: make host (desktop) / make aarch64 (zig cc) / make port (PortMaster zip).
 * Run:   S4A_RES=WxH, S4A_DATA=dir, S4A_HANDHELD=1, S4A_SCRIPT="500:tap=A,1000:shot=a.png", S4A_SECONDS=n,
 *        S4A_MIDI_IN=/dev/..., S4A_MIDI_OUT=/dev/... (a FIFO works too: "none" turns one off).
 */
#include "r36.h"
#include <signal.h>
#include <execinfo.h>
static void on_crash(int sig)
{
    void *bt[64];
    int n = backtrace(bt, 64);
    fprintf(stderr, "\n[r36] CRASH signal %d\n", sig);
    backtrace_symbols_fd(bt, n, 2);
    _exit(128 + sig);
}


char R36_DATA[1024] = "data";
char R36_DIR[1024] = ".";
int R36_W = 720, R36_H = 720;
int R36_QUIT;
static SDL_Window *win;
static SDL_Renderer *ren;
static SDL_Texture *tex;
static uint32_t t0;

void r36_log(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fputs("[r36] ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}
uint32_t r36_ms(void) { return SDL_GetTicks(); }

static void mkdir_p(const char *p)
{
    char t[1024];
    size_t i;
    snprintf(t, sizeof t, "%s", p);
    for (i = 1; t[i]; i++)
        if (t[i] == '/') { t[i] = 0; mkdir(t, 0755); t[i] = '/'; }
    mkdir(t, 0755);
}
static void data_paths(const char *argv0)
{
    char self[1024], *slash;
    const char *env = getenv("S4A_DATA");
    if (!realpath(argv0, self)) snprintf(self, sizeof self, "%s", argv0);
    slash = strrchr(self, '/');
    if (slash) { *slash = 0; snprintf(R36_DIR, sizeof R36_DIR, "%s", self); }
    else snprintf(R36_DIR, sizeof R36_DIR, ".");
    if (env && *env) snprintf(R36_DATA, sizeof R36_DATA, "%s", env);
#ifdef __APPLE__
    else {
        const char *home = getenv("HOME");
        if (home) snprintf(R36_DATA, sizeof R36_DATA, "%s/Library/Application Support/seq4all", home);
        else snprintf(R36_DATA, sizeof R36_DATA, "%s/data", R36_DIR);
    }
#else
    else snprintf(R36_DATA, sizeof R36_DATA, "%s/data", R36_DIR);
#endif
    mkdir_p(R36_DATA);
}

/* -------------------------------------------------------------------------------------------- screenshots --- */
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
static void shot_png(const char *path)
{
    int w = CV.w, h = CV.h;
    unsigned char *rgba = (unsigned char *)malloc((size_t)w * h * 4);
    if (!rgba) return;
    for (int i = 0; i < w * h; i++) {
        uint32_t p = CV.px[i];
        rgba[i * 4 + 0] = (unsigned char)(p >> 16 & 255);
        rgba[i * 4 + 1] = (unsigned char)(p >> 8 & 255);
        rgba[i * 4 + 2] = (unsigned char)(p & 255);
        rgba[i * 4 + 3] = 255;
    }
    stbi_write_png(path, w, h, 4, rgba, w * 4);
    free(rgba);
    r36_log("shot %s (%dx%d)", path, w, h);
}

/* ------------------------------------------------------------------------------------------------ window --- */
static void window_make(int w, int h, int fullscreen)
{
    if (tex) { SDL_DestroyTexture(tex); tex = 0; }
    if (ren) { SDL_DestroyRenderer(ren); ren = 0; }
    if (win) { SDL_DestroyWindow(win); win = 0; }
    R36_W = w;
    R36_H = h;
    win = SDL_CreateWindow("seq4all", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h,
                           SDL_WINDOW_SHOWN | (fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : SDL_WINDOW_RESIZABLE) |
                           SDL_WINDOW_ALLOW_HIGHDPI);
    if (!win) {
        r36_log("window: %s", SDL_GetError());
        return;
    }
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!fullscreen) SDL_ShowCursor(SDL_ENABLE);
    if (!ren) {
        r36_log("renderer: %s", SDL_GetError());
        return;
    }
    SDL_GetRendererOutputSize(ren, &R36_W, &R36_H);
    if (R36_W <= 0 || R36_H <= 0) { R36_W = w; R36_H = h; }
    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, R36_W, R36_H);
    if (!tex) r36_log("texture: %s", SDL_GetError());
    draw_init(R36_W, R36_H);
    layout_compute(R36_W, R36_H);
    if (fullscreen) SDL_ShowCursor(SDL_DISABLE); else SDL_ShowCursor(SDL_ENABLE);
    r36_log("cursor: %s", SDL_ShowCursor(SDL_QUERY) == SDL_ENABLE ? "shown" : "hidden");
    r36_log("video: %s, %dx%d, pad %s", SDL_GetCurrentVideoDriver(), R36_W, R36_H, pad_name());
}

/* ------------------------------------------------------------------------------------------------- script --- */
typedef struct { uint32_t t; char cmd[12]; char arg[256]; } Cmd;
static Cmd cmds[256];
static int ncmd, ci;
static int bname(const char *s)
{
    static const char *const N[NPB] = {"A", "B", "X", "Y", "UP", "DOWN", "LEFT", "RIGHT", "L1", "R1", "L2", "R2", "L3", "R3",
                                       "START", "SELECT"};
    for (int i = 0; i < NPB; i++)
        if (!strcasecmp(s, N[i])) return i;
    return -1;
}
static void script_parse(const char *s)
{
    char *dup = strdup(s), *sv = 0;
    for (char *tok = strtok_r(dup, ",", &sv); tok; tok = strtok_r(0, ",", &sv)) {
        char *colon = strchr(tok, ':'), *eq;
        char c[12] = "";
        const char *a = "";
        if (!colon) continue;
        uint32_t t = (uint32_t)atoi(tok);
        eq = strchr(colon + 1, '=');
        if (eq) {
            snprintf(c, sizeof c, "%.*s", (int)(eq - colon - 1), colon + 1);
            a = eq + 1;
        } else snprintf(c, sizeof c, "%s", colon + 1);
        if (!strcmp(c, "tap")) {
            if (ncmd < 256) {
                snprintf(cmds[ncmd].cmd, sizeof cmds[ncmd].cmd, "down");
                cmds[ncmd].t = t;
                snprintf(cmds[ncmd].arg, sizeof cmds[ncmd].arg, "%s", a);
                ncmd++;
            }
            if (ncmd < 256) {
                snprintf(cmds[ncmd].cmd, sizeof cmds[ncmd].cmd, "up");
                cmds[ncmd].t = t + 70;
                snprintf(cmds[ncmd].arg, sizeof cmds[ncmd].arg, "%s", a);
                ncmd++;
            }
        } else if (ncmd < 256) {
            snprintf(cmds[ncmd].cmd, sizeof cmds[ncmd].cmd, "%s", c);
            cmds[ncmd].t = t;
            snprintf(cmds[ncmd].arg, sizeof cmds[ncmd].arg, "%s", a);
            ncmd++;
        }
    }
    free(dup);
}
static void script_run(uint32_t now)
{
    while (ci < ncmd && cmds[ci].t <= now) {
        Cmd *c = &cmds[ci++];
        int b = bname(c->arg);
        if (!strcmp(c->cmd, "shot")) {       /* unlocked: a picture must not hold the clock */
            ui_draw_all();
            shot_png(c->arg);
            continue;
        }
        shell_lock();
        if (!strcmp(c->cmd, "down") && b >= 0) pad_test_down(b);
        else if (!strcmp(c->cmd, "up") && b >= 0) pad_test_up(b);
        else if (!strcmp(c->cmd, "stick")) {
            int i = atoi(c->arg);
            const char *colon = strchr(c->arg, ':');
            pad_test_stick(i, colon ? (float)atof(colon + 1) : 0.0f);
        } else if (!strcmp(c->cmd, "tab")) {
            int t = atoi(c->arg);
            if (!t && c->arg[0] >= 'A' && c->arg[0] <= 'Z')
                for (t = 0; t < NTABS; t++)
                    if (!strcasecmp(c->arg, tab_name(t))) break;
            tabs_enter(t, 1);
        } else if (!strcmp(c->cmd, "midi")) midi_test_bytes(c->arg);
        else if (!strcmp(c->cmd, "click")) {
            int x, y;
            if (sscanf(c->arg, "%d:%d", &x, &y) == 2) ui_click(x, y);
        }
        else if (!strcmp(c->cmd, "quit")) R36_QUIT = 1;
        shell_unlock();
    }
}

int main(int argc, char **argv)
{
    const char *res = getenv("S4A_RES"), *full = getenv("S4A_FULLSCREEN"), *secs = getenv("S4A_SECONDS");
    const char *script = getenv("S4A_SCRIPT");
    int handheld = getenv("S4A_HANDHELD") != 0;
    int fullscreen = 0, w = 720, h = 720;
    (void)argc;
    signal(SIGSEGV, on_crash);
    signal(SIGBUS, on_crash);
    signal(SIGABRT, on_crash);
    data_paths(argv[0]);
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    if (res && sscanf(res, "%dx%d", &w, &h) == 2) {
        fullscreen = full && atoi(full) != 0;
    } else if (handheld) {
        SDL_DisplayMode dm;
        if (SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w > 0) { w = dm.w; h = dm.h; }
        fullscreen = 1;
    } else {
        w = h = 720;
    }
    cfg_load();
    theme_apply(CFG.theme);
    midi_init();
    shell_init();
    window_make(w, h, fullscreen);
    font_load(R36_DIR);
    pad_init();
    if (CFG.midi_out_sel != 255) midi_out_open(CFG.midi_out_sel == 254 ? -2 : CFG.midi_out_sel);
    if (CFG.midi_in_sel != 255) midi_in_open(CFG.midi_in_sel == 254 ? -2 : CFG.midi_in_sel);
    tabs_init();
    if (script) script_parse(script);
    ui_init();
    r36_log("seq4all R36 %s, data %s, engine %s", R36_VERSION, R36_DATA, S4A_VERSION);
    t0 = r36_ms();
    {
        uint32_t lastp = t0;
        int slow = getenv("S4A_SLOW") ? atoi(getenv("S4A_SLOW")) : 0;   /* tests: a picture that takes this many ms */
        shell_start();
        uint32_t end = secs ? (uint32_t)atoi(secs) * 1000u : 0;
        while (!R36_QUIT) {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_QUIT) R36_QUIT = 1;
                else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_RESIZED) {
                    char b[32];
                    snprintf(b, sizeof b, "%dx%d", e.window.data1, e.window.data2);
                    setenv("S4A_RES", b, 1);
                    window_make(e.window.data1, e.window.data2, fullscreen);
                } else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_ENTER && !fullscreen) {
                    SDL_ShowCursor(SDL_ENABLE);
                } else if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE) R36_QUIT = 1;
                else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
                    int ww = 0, wh = 0;
                    SDL_GetWindowSize(win, &ww, &wh);
                    shell_lock();
                    ui_click(ww > 0 ? e.button.x * CV.w / ww : e.button.x,
                             wh > 0 ? e.button.y * CV.h / wh : e.button.y);
                    shell_unlock();
                }
                pad_event(&e);
            }
            uint32_t now = r36_ms();
            if (script) script_run(now);
            shell_lock();
            pad_frame();
            if (PAD.pressed || PAD.released) {
                for (int p = 0; p < NPB; p++) {
                    if (PAD.pressed & BITP(p)) ui_press(p);
                    if (PAD.released & BITP(p)) ui_release(p);
                }
                PAD.pressed = PAD.released = 0;
            }
            midi_watch();
            ui_step();
            shell_unlock();
            shell_flush();
            if (ui_frame()) {
                if (slow) SDL_Delay((Uint32)slow);
                SDL_UpdateTexture(tex, NULL, CV.px, CV.w * 4);
                SDL_RenderClear(ren);
                SDL_RenderCopy(ren, tex, NULL, NULL);
                SDL_RenderPresent(ren);
                lastp = now;
            } else {
                uint32_t idle = now - lastp;
                if (idle < 8u) SDL_Delay(1);
                else SDL_Delay(4);
            }
            if (end && now - t0 > end) R36_QUIT = 1;
        }
    }
    r36_log("quitting");
    shell_stop();
    clock_stop();                            /* no note is left hanging on the synths */
    shell_autosave();
    shell_save_settings();
    cfg_flush(1);
    midi_shutdown();
    pad_shutdown();
    draw_free();
    if (tex) SDL_DestroyTexture(tex);
    if (ren) SDL_DestroyRenderer(ren);
    if (win) SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
