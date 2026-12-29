/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * view_win: the plug-in's window on Windows, a child of the DAW's. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <stdlib.h>
#include <string.h>
#include "plugin.h"

const char *const WIN_TYPE = "HWND";
typedef struct { HWND h; Plug *p; uint32_t *px; int w, ht, wheel; } Win;
static LONG classes;
static WCHAR cname[48];

static int key_of(WPARAM k)
{
    switch (k) {
    case VK_UP: return SK_UP;
    case VK_DOWN: return SK_DOWN;
    case VK_LEFT: return SK_LEFT;
    case VK_RIGHT: return SK_RIGHT;
    case VK_RETURN: return SK_ENTER;
    case VK_SHIFT: return SK_SHIFT;
    default: return k >= 'A' && k <= 'Z' ? (int)k + 32 : k >= '0' && k <= '9' ? (int)k : 0;
    }
}
static void picture(Win *v, int force)
{
    RECT r;
    GetClientRect(v->h, &r);
    int w = r.right, h = r.bottom;
    const uint32_t *px = plug_frame(v->p, w, h, force || !v->px || w != v->w || h != v->ht);
    if (!px) return;
    uint32_t *c = realloc(v->px, (size_t)w * (size_t)h * 4);
    if (!c) return;
    memcpy(c, px, (size_t)w * (size_t)h * 4);
    v->px = c;
    v->w = w;
    v->ht = h;
    InvalidateRect(v->h, 0, FALSE);
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    Win *v = (Win *)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (!v) return DefWindowProcW(h, m, w, l);
    int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l);
    switch (m) {
    case WM_TIMER: picture(v, 0); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SIZE: picture(v, 1); return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        BITMAPINFO bi;
        memset(&bi, 0, sizeof bi);
        bi.bmiHeader.biSize = sizeof bi.bmiHeader;
        bi.bmiHeader.biWidth = v->w;
        bi.bmiHeader.biHeight = -v->ht;                 /* top row first */
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        if (v->px) SetDIBitsToDevice(dc, 0, 0, (DWORD)v->w, (DWORD)v->ht, 0, 0, 0, (UINT)v->ht, v->px, &bi, DIB_RGB_COLORS);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: SetFocus(h); SetCapture(h); plug_mouse(v->p, SM_DOWN, x, y, 0); return 0;
    case WM_MOUSEMOVE: if (w & MK_LBUTTON) plug_mouse(v->p, SM_MOVE, x, y, 0); return 0;
    case WM_LBUTTONUP: plug_mouse(v->p, SM_UP, x, y, 0); ReleaseCapture(); return 0;
    case WM_MOUSEWHEEL: {
        POINT p = {x, y};
        ScreenToClient(h, &p);
        v->wheel += GET_WHEEL_DELTA_WPARAM(w);
        int d = v->wheel / WHEEL_DELTA;
        v->wheel -= d * WHEEL_DELTA;
        if (d) plug_mouse(v->p, SM_WHEEL, p.x, p.y, d);
        return 0;
    }
    /* with ctrl it is the DAW's shortcut; space and every key the app has no use for go to the DAW too */
    case WM_KEYDOWN:
        if (l & (1 << 30)) return 0;
        if (GetKeyState(VK_CONTROL) >= 0 && plug_key(v->p, key_of(w), 1)) return 0;
        break;
    case WM_KEYUP: if (plug_key(v->p, key_of(w), 0)) return 0; break;
    case WM_KILLFOCUS: plug_blur(v->p); return 0;
    case WM_GETDLGCODE: return DLGC_WANTARROWS | DLGC_WANTCHARS;
    default: break;
    }
    if (m == WM_KEYDOWN || m == WM_KEYUP) { HWND up = GetParent(h); if (up) PostMessageW(up, m, w, l); return 0; }
    return DefWindowProcW(h, m, w, l);
}
static HINSTANCE self(void)
{
    HMODULE m = 0;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)(void *)proc, &m);
    return m;
}
void *win_open(Plug *p, void *parent, int w, int h, void *frame)
{
    Win *v = calloc(1, sizeof *v);
    (void)frame;
    if (!v) return 0;
    if (InterlockedIncrement(&classes) == 1) {          /* a class of its own, gone with the last window: two versions may be open */
        WNDCLASSW c;
        memset(&c, 0, sizeof c);
        wsprintfW(cname, L"seq4all_%p", (void *)self());
        c.style = CS_DBLCLKS;
        c.lpfnWndProc = proc;
        c.hInstance = self();
        c.hCursor = LoadCursorW(0, (LPCWSTR)IDC_ARROW);
        c.lpszClassName = cname;
        RegisterClassW(&c);
    }
    v->p = p;
    v->h = CreateWindowExW(0, cname, L"seq4all", WS_CHILD | WS_CLIPSIBLINGS, 0, 0, w, h, (HWND)parent, 0, self(), 0);
    if (!v->h) { win_close(v); return 0; }
    SetWindowLongPtrW(v->h, GWLP_USERDATA, (LONG_PTR)v);
    picture(v, 1);
    ShowWindow(v->h, SW_SHOWNA);
    SetTimer(v->h, 1, WIN_MS, 0);
    return v;
}
void win_size(void *win, int w, int h) { SetWindowPos(((Win *)win)->h, 0, 0, 0, w, h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE); }
void win_close(void *win)
{
    Win *v = win;
    if (v->h) {
        KillTimer(v->h, 1);
        plug_blur(v->p);
        SetWindowLongPtrW(v->h, GWLP_USERDATA, 0);
        DestroyWindow(v->h);
    }
    free(v->px);
    free(v);
    if (InterlockedDecrement(&classes) == 0) UnregisterClassW(cname, self());
}
