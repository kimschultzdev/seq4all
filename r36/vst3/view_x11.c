/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * view_x11: the plug-in's window on Linux, a child of the DAW's X11 window. The DAW's run loop gives the timer. */
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "vst3_c_api.h"
#include "plugin.h"

const char *const WIN_TYPE = "X11EmbedWindowID";
typedef struct {
    const Steinberg_Linux_ITimerHandlerVtbl *timer;
    int32_t refs;
    struct Steinberg_Linux_IRunLoop *loop;
    Display *d;
    Window win;
    GC gc;
    Plug *p;
    uint32_t *px;
    int w, h;
} Win;

static int key_of(KeySym k)
{
    switch (k) {
    case XK_Up: return SK_UP;
    case XK_Down: return SK_DOWN;
    case XK_Left: return SK_LEFT;
    case XK_Right: return SK_RIGHT;
    case XK_Return: case XK_KP_Enter: return SK_ENTER;
    case XK_Shift_L: case XK_Shift_R: return SK_SHIFT;
    default: return k < 128 ? (int)k : 0;
    }
}
static void show(Win *v)
{
    XWindowAttributes a;
    if (!v->px || !XGetWindowAttributes(v->d, v->win, &a)) return;
    XImage *i = XCreateImage(v->d, a.visual, (unsigned)a.depth, ZPixmap, 0, (char *)v->px, (unsigned)v->w, (unsigned)v->h, 32, v->w * 4);
    if (!i) return;
    XPutImage(v->d, v->win, v->gc, i, 0, 0, 0, 0, (unsigned)v->w, (unsigned)v->h);
    i->data = 0;                                        /* the pixels are ours */
    XDestroyImage(i);
    XFlush(v->d);
}
static void picture(Win *v, int force)
{
    const uint32_t *px = plug_frame(v->p, v->w, v->h, force || !v->px);
    size_t n = (size_t)v->w * (size_t)v->h * 4;
    uint32_t *c = px ? realloc(v->px, n) : 0;
    if (!c) return;
    memcpy(c, px, n);
    v->px = c;
    show(v);
}
static void SMTG_STDMETHODCALLTYPE on_timer(void *t)
{
    Win *v = (Win *)t;
    while (XPending(v->d)) {
        XEvent e, n;
        XNextEvent(v->d, &e);
        switch (e.type) {
        case Expose: show(v); break;
        case ButtonPress:
            if (e.xbutton.button == 4 || e.xbutton.button == 5) plug_mouse(v->p, SM_WHEEL, e.xbutton.x, e.xbutton.y, e.xbutton.button == 4 ? 1 : -1);
            if (e.xbutton.button != 1) break;
            XSetInputFocus(v->d, v->win, RevertToParent, CurrentTime);
            plug_mouse(v->p, SM_DOWN, e.xbutton.x, e.xbutton.y, 0);
            break;
        case MotionNotify: plug_mouse(v->p, SM_MOVE, e.xmotion.x, e.xmotion.y, 0); break;
        case ButtonRelease: if (e.xbutton.button == 1) plug_mouse(v->p, SM_UP, e.xbutton.x, e.xbutton.y, 0); break;
        case KeyRelease:                                /* a held key repeats as release + press at one time: skip both */
            if (XPending(v->d)) {
                XPeekEvent(v->d, &n);
                if (n.type == KeyPress && n.xkey.keycode == e.xkey.keycode && n.xkey.time == e.xkey.time) { XNextEvent(v->d, &n); break; }
            }
            plug_key(v->p, key_of(XLookupKeysym(&e.xkey, 0)), 0);
            break;
        case KeyPress: if (!(e.xkey.state & ControlMask)) plug_key(v->p, key_of(XLookupKeysym(&e.xkey, 0)), 1); break;
        case FocusOut: plug_blur(v->p); break;
        default: break;
        }
    }
    picture(v, 0);
}
static Steinberg_tresult SMTG_STDMETHODCALLTYPE t_query(void *t, const Steinberg_TUID iid, void **o)
{
    int ok = !memcmp(iid, Steinberg_FUnknown_iid, 16) || !memcmp(iid, Steinberg_Linux_ITimerHandler_iid, 16);
    *o = ok ? t : 0;
    if (ok) __atomic_add_fetch(&((Win *)t)->refs, 1, __ATOMIC_ACQ_REL);
    return ok ? Steinberg_kResultOk : Steinberg_kNoInterface;
}
static Steinberg_uint32 SMTG_STDMETHODCALLTYPE t_add(void *t) { return (Steinberg_uint32)__atomic_add_fetch(&((Win *)t)->refs, 1, __ATOMIC_ACQ_REL); }
static Steinberg_uint32 SMTG_STDMETHODCALLTYPE t_release(void *t)
{
    int32_t n = __atomic_sub_fetch(&((Win *)t)->refs, 1, __ATOMIC_ACQ_REL);
    if (!n) free(t);
    return (Steinberg_uint32)n;
}
static const Steinberg_Linux_ITimerHandlerVtbl TIMER = {t_query, t_add, t_release, on_timer};

void *win_open(Plug *p, void *parent, int w, int h, void *frame)
{
    struct Steinberg_IPlugFrame *f = frame;
    Win *v;
    if (!f || !(v = calloc(1, sizeof *v))) return 0;
    v->timer = &TIMER;
    v->refs = 1;
    v->p = p;
    v->w = w;
    v->h = h;
    if (f->lpVtbl->queryInterface(f, Steinberg_Linux_IRunLoop_iid, (void **)&v->loop) != Steinberg_kResultOk) v->loop = 0;
    v->d = v->loop ? XOpenDisplay(0) : 0;
    if (!v->d) { if (v->loop) v->loop->lpVtbl->release(v->loop); free(v); return 0; }
    v->win = XCreateSimpleWindow(v->d, (Window)(uintptr_t)parent, 0, 0, (unsigned)w, (unsigned)h, 0, 0, 0);
    XSelectInput(v->d, v->win, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask | KeyPressMask | KeyReleaseMask | FocusChangeMask);
    v->gc = XCreateGC(v->d, v->win, 0, 0);
    XMapWindow(v->d, v->win);
    picture(v, 1);
    v->loop->lpVtbl->registerTimer(v->loop, (struct Steinberg_Linux_ITimerHandler *)v, WIN_MS);
    return v;
}
void win_size(void *win, int w, int h)
{
    Win *v = win;
    v->w = w > 16 ? w : 16;
    v->h = h > 16 ? h : 16;
    XResizeWindow(v->d, v->win, (unsigned)v->w, (unsigned)v->h);
    picture(v, 1);
}
void win_close(void *win)
{
    Win *v = win;
    v->loop->lpVtbl->unregisterTimer(v->loop, (struct Steinberg_Linux_ITimerHandler *)v);
    v->loop->lpVtbl->release(v->loop);
    plug_blur(v->p);
    XFreeGC(v->d, v->gc);
    XDestroyWindow(v->d, v->win);
    XCloseDisplay(v->d);
    free(v->px);
    v->px = 0;
    t_release(v);
}
