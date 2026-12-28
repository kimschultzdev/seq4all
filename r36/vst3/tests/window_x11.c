/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * window_x11: a small host for the plug-in's window on Linux. It gives it a run loop, clicks and types in it, resizes it,
 * closes and reopens it. Run it under Xvfb. usage: window_x11 <the plug-in's library> <folder for the pictures, as .ppm> */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "vst3_c_api.h"
static int checks, bad;
#define CHECK(ok, ...) do { checks++; if (!(ok)) { bad++; printf("FAILED  "); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define CALL SMTG_STDMETHODCALLTYPE

static struct Steinberg_Linux_ITimerHandler *timers[8];
static Steinberg_uint32 CALL one(void *t) { (void)t; return 1; }
static Steinberg_tresult CALL frame_query(void *t, const Steinberg_TUID iid, void **o);
static Steinberg_tresult CALL loop_query(void *t, const Steinberg_TUID i, void **o) { (void)t; (void)i; *o = 0; return Steinberg_kNoInterface; }
static Steinberg_tresult CALL fd_add(void *t, struct Steinberg_Linux_IEventHandler *h, Steinberg_Linux_FileDescriptor f) { (void)t; (void)h; (void)f; return 0; }
static Steinberg_tresult CALL fd_del(void *t, struct Steinberg_Linux_IEventHandler *h) { (void)t; (void)h; return 0; }
static Steinberg_tresult CALL tm_add(void *t, struct Steinberg_Linux_ITimerHandler *h, Steinberg_Linux_TimerInterval ms)
{
    (void)t; (void)ms;
    for (int i = 0; i < 8; i++) if (!timers[i]) { timers[i] = h; h->lpVtbl->addRef(h); return 0; }
    return 1;
}
static Steinberg_tresult CALL tm_del(void *t, struct Steinberg_Linux_ITimerHandler *h)
{
    (void)t;
    for (int i = 0; i < 8; i++) if (timers[i] == h) { timers[i] = 0; h->lpVtbl->release(h); return 0; }
    return 1;
}
static const Steinberg_Linux_IRunLoopVtbl LOOPV = {loop_query, one, one, fd_add, fd_del, tm_add, tm_del};
static struct { const Steinberg_Linux_IRunLoopVtbl *v; } loop = {&LOOPV};
static Steinberg_tresult CALL frame_query(void *t, const Steinberg_TUID iid, void **o)
{
    (void)t;
    *o = memcmp(iid, Steinberg_Linux_IRunLoop_iid, 16) ? 0 : (void *)&loop;
    return *o ? 0 : Steinberg_kNoInterface;
}
static Steinberg_tresult CALL frame_resize(void *t, struct Steinberg_IPlugView *v, struct Steinberg_ViewRect *r) { (void)t; return v->lpVtbl->onSize(v, r); }
static const Steinberg_IPlugFrameVtbl FRAMEV = {frame_query, one, one, frame_resize};
static struct { const Steinberg_IPlugFrameVtbl *v; } frame = {&FRAMEV};

static Display *d;
static void turn(int ms)
{
    XFlush(d);
    for (int k = 0; k < ms / 30 + 1; k++) {
        usleep(30000);
        for (int i = 0; i < 8; i++) if (timers[i]) timers[i]->lpVtbl->onTimer(timers[i]);
    }
    XSync(d, False);
}
static Window child(Window p) { Window r, u, *k = 0, c = 0; unsigned n = 0; XSync(d, False); XQueryTree(d, p, &r, &u, &k, &n); if (n) c = k[0]; if (k) XFree(k); return c; }
typedef struct { int w, h; unsigned char *b; } Pic;
static Pic shot(Window w, const char *dir, const char *name)
{
    XWindowAttributes a;
    Pic p = {0, 0, 0};
    XGetWindowAttributes(d, w, &a);
    XImage *i = XGetImage(d, w, 0, 0, (unsigned)a.width, (unsigned)a.height, AllPlanes, ZPixmap);
    if (!i) return p;
    p.w = a.width; p.h = a.height; p.b = malloc((size_t)(p.w * p.h * 3));
    for (int y = 0; y < p.h; y++) for (int x = 0; x < p.w; x++) {
        unsigned long c = XGetPixel(i, x, y);
        unsigned char *q = p.b + (y * p.w + x) * 3;
        q[0] = (unsigned char)(c >> 16); q[1] = (unsigned char)(c >> 8); q[2] = (unsigned char)c;
    }
    XDestroyImage(i);
    if (name) {
        char f[600];
        snprintf(f, sizeof f, "%s/%s.ppm", dir, name);
        FILE *o = fopen(f, "wb");
        if (o) { fprintf(o, "P6 %d %d 255\n", p.w, p.h); fwrite(p.b, 3, (size_t)(p.w * p.h), o); fclose(o); }
    }
    return p;
}
static int same(Pic a, Pic b) { return a.b && b.b && a.w == b.w && a.h == b.h && !memcmp(a.b, b.b, (size_t)(a.w * a.h * 3)); }
static int colours(Pic p) { int n = 0; unsigned last = 1u << 31; for (int i = 0; p.b && i < p.w * p.h; i++) { unsigned c = p.b[i * 3] << 16 | p.b[i * 3 + 1] << 8 | p.b[i * 3 + 2]; if (c != last) n++; last = c; } return n; }
static void click(Window w, int x, int y)
{
    XEvent e;
    memset(&e, 0, sizeof e);
    e.xbutton.window = w; e.xbutton.x = x; e.xbutton.y = y; e.xbutton.button = 1; e.xbutton.same_screen = True; e.xbutton.root = DefaultRootWindow(d);
    e.type = ButtonPress; XSendEvent(d, w, False, ButtonPressMask, &e); turn(60);
    e.type = ButtonRelease; XSendEvent(d, w, False, ButtonReleaseMask, &e); turn(60);
}
static void key(Window w, KeySym k)
{
    XEvent e;
    memset(&e, 0, sizeof e);
    e.xkey.window = w; e.xkey.root = DefaultRootWindow(d); e.xkey.same_screen = True; e.xkey.keycode = XKeysymToKeycode(d, k); e.xkey.time = 1000;
    e.type = KeyPress; XSendEvent(d, w, False, KeyPressMask, &e); turn(60);
    e.xkey.time = 1200;
    e.type = KeyRelease; XSendEvent(d, w, False, KeyReleaseMask, &e); turn(60);
}
int main(int c, char **a)
{
    void *lib = c > 2 ? dlopen(a[1], RTLD_NOW) : 0;
    if (!lib) { printf("FAILED  %s\n", dlerror()); return 1; }
    if (!(d = XOpenDisplay(0))) { printf("FAILED  no display\n"); return 1; }
    const Steinberg_IPluginFactory3Vtbl **f = ((const Steinberg_IPluginFactory3Vtbl **(*)(void))dlsym(lib, "GetPluginFactory"))();
    struct Steinberg_PClassInfo ci;
    Steinberg_Vst_IEditController *e;
    struct Steinberg_IPlugView *v;
    struct Steinberg_ViewRect r;
    (*f)->getClassInfo((void *)f, 0, &ci);
    (*f)->createInstance((void *)f, ci.cid, Steinberg_Vst_IEditController_iid, (void **)&e);
    CHECK(e && e->lpVtbl->initialize(e, 0) == 0, "it starts");
    v = e->lpVtbl->createView(e, "editor");
    v->lpVtbl->getSize(v, &r);
    Window top = XCreateSimpleWindow(d, DefaultRootWindow(d), 0, 0, (unsigned)r.right, (unsigned)r.bottom, 0, 0, 0);
    XMapWindow(d, top);
    XSync(d, False);
    CHECK(v->lpVtbl->isPlatformTypeSupported(v, "HWND") != 0 && v->lpVtbl->isPlatformTypeSupported(v, "X11EmbedWindowID") == 0, "it names the window it wants");
    CHECK(v->lpVtbl->attached(v, (void *)top, "X11EmbedWindowID") != 0 && !child(top), "without a run loop it refuses, and leaves nothing behind");
    v->lpVtbl->setFrame(v, (struct Steinberg_IPlugFrame *)&frame);
    CHECK(v->lpVtbl->attached(v, (void *)top, "X11EmbedWindowID") == 0, "it opens in the DAW's window");
    turn(300);
    Window w = child(top);
    CHECK(w != 0, "there is a window in it");
    Pic p0 = shot(w, a[2], "x11-1-open");
    CHECK(p0.w == r.right && p0.h == r.bottom && colours(p0) > 2000, "it shows a page (%dx%d, %d changes of colour)", p0.w, p0.h, colours(p0));
    click(w, p0.w / 9 * 9 / 2, 52);                                   /* the tile of HARMONY */
    turn(200);
    Pic p1 = shot(w, a[2], "x11-2-harmony");
    CHECK(!same(p0, p1), "a click on a tile opens its tab");
    key(w, XK_w);                                                     /* W = R1 */
    turn(200);
    Pic p2 = shot(w, a[2], "x11-3-melody");
    CHECK(!same(p1, p2), "the keyboard works");
    for (int i = 0; i < 12; i++) { r = (struct Steinberg_ViewRect){0, 0, 480 + i * 97, 400 + i * 41}; v->lpVtbl->onSize(v, &r); turn(30); }
    XResizeWindow(d, top, (unsigned)r.right, (unsigned)r.bottom);
    turn(200);
    Pic p3 = shot(w, a[2], "x11-4-wide");
    CHECK(p3.w == r.right && p3.h == r.bottom && colours(p3) > 2000, "it follows the DAW's size (%dx%d)", p3.w, p3.h);
    for (int i = 0; i < 10; i++) {
        CHECK(v->lpVtbl->removed(v) == 0 && !child(top) && !timers[0], "it closes, with its window and its timer");
        v->lpVtbl->release(v);
        v = e->lpVtbl->createView(e, "editor");
        v->lpVtbl->setFrame(v, (struct Steinberg_IPlugFrame *)&frame);
        CHECK(v->lpVtbl->attached(v, (void *)top, "X11EmbedWindowID") == 0, "and opens again");
        turn(30);
    }
    v->lpVtbl->release(v);                                            /* a careless DAW: released without removing it */
    turn(60);
    CHECK(!child(top) && !timers[0], "released while open, it still cleans up");
    e->lpVtbl->terminate(e);
    e->lpVtbl->release(e);
    printf("the plug-in's window on X11: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
