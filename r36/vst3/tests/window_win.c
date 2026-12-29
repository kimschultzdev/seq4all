/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * window_win: a small host for the plug-in's window on Windows (or Wine). It clicks and types in it, resizes it, closes and
 * reopens it. usage: window_win <the plug-in's library> <folder for the pictures, as .ppm> */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vst3_c_api.h"
static int checks, bad, up_seen;
#define CHECK(ok, ...) do { checks++; if (!(ok)) { bad++; printf("FAILED  "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_KEYDOWN) up_seen++; return DefWindowProcW(h, m, w, l); }
static void turn(int ms)
{
    MSG m;
    for (DWORD t = GetTickCount(); GetTickCount() - t < (DWORD)ms; Sleep(5))
        while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
}
typedef struct { int w, h; uint32_t *b; } Pic;
static Pic shot(HWND w, const char *dir, const char *name)
{
    RECT r;
    Pic p;
    GetClientRect(w, &r);
    p.w = r.right; p.h = r.bottom;
    p.b = calloc((size_t)(p.w * p.h), 4);
    HDC s = GetDC(w), c = CreateCompatibleDC(s);
    HBITMAP bm = CreateCompatibleBitmap(s, p.w, p.h);
    HGDIOBJ old = SelectObject(c, bm);
    BITMAPINFO bi;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = p.w; bi.bmiHeader.biHeight = -p.h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    BitBlt(c, 0, 0, p.w, p.h, s, 0, 0, SRCCOPY);
    SelectObject(c, old);
    GetDIBits(c, bm, 0, (UINT)p.h, p.b, &bi, DIB_RGB_COLORS);
    DeleteObject(bm); DeleteDC(c); ReleaseDC(w, s);
    for (int i = 0; i < p.w * p.h; i++) p.b[i] &= 0xFFFFFF;
    if (name) {
        char f[600];
        snprintf(f, sizeof f, "%s/%s.ppm", dir, name);
        FILE *o = fopen(f, "wb");
        if (o) { fprintf(o, "P6 %d %d 255\n", p.w, p.h); for (int i = 0; i < p.w * p.h; i++) { fputc(p.b[i] >> 16, o); fputc(p.b[i] >> 8 & 255, o); fputc(p.b[i] & 255, o); } fclose(o); }
    }
    return p;
}
static int same(Pic a, Pic b) { return a.w == b.w && a.h == b.h && !memcmp(a.b, b.b, (size_t)(a.w * a.h * 4)); }
static int colours(Pic p) { int n = 0; for (int i = 1; i < p.w * p.h; i++) n += p.b[i] != p.b[i - 1]; return n; }
static void click(HWND w, int x, int y) { PostMessageW(w, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y)); turn(80); PostMessageW(w, WM_LBUTTONUP, 0, MAKELPARAM(x, y)); turn(80); }
static void key(HWND w, WPARAM k) { PostMessageW(w, WM_KEYDOWN, k, 1); turn(80); PostMessageW(w, WM_KEYUP, k, 1 | (LPARAM)3 << 30); turn(80); }
int main(int c, char **a)
{
    HMODULE lib = c > 2 ? LoadLibraryA(a[1]) : 0;
    if (!lib) { printf("FAILED  LoadLibrary %lu\n", GetLastError()); return 1; }
    const Steinberg_IPluginFactory3Vtbl **f = ((const Steinberg_IPluginFactory3Vtbl **(SMTG_STDMETHODCALLTYPE *)(void))(void *)GetProcAddress(lib, "GetPluginFactory"))();
    struct Steinberg_PClassInfo ci;
    Steinberg_Vst_IEditController *e;
    struct Steinberg_IPlugView *v;
    struct Steinberg_ViewRect r;
    WNDCLASSW k;
    memset(&k, 0, sizeof k);
    k.lpfnWndProc = proc; k.hInstance = GetModuleHandleW(0); k.lpszClassName = L"testdaw";
    RegisterClassW(&k);
    (*f)->getClassInfo((void *)f, 0, &ci);
    (*f)->createInstance((void *)f, ci.cid, Steinberg_Vst_IEditController_iid, (void **)&e);
    CHECK(e && e->lpVtbl->initialize(e, 0) == 0, "it starts");
    v = e->lpVtbl->createView(e, "editor");
    v->lpVtbl->getSize(v, &r);
    HWND top = CreateWindowExW(0, L"testdaw", L"daw", WS_POPUP | WS_CLIPCHILDREN, 0, 0, r.right, r.bottom, 0, 0, k.hInstance, 0);
    ShowWindow(top, SW_SHOW);
    turn(300);
    CHECK(v->lpVtbl->attached(v, top, "NSView") != 0, "it refuses a window it does not know");
    CHECK(v->lpVtbl->attached(v, top, "HWND") == 0, "it opens in the DAW's window");
    turn(500);
    HWND w = GetWindow(top, GW_CHILD);
    CHECK(w != 0, "there is a window in it");
    if (!w) return 1;
    Pic p0 = shot(w, a[2], "win-1-open");
    CHECK(p0.w == r.right && p0.h == r.bottom && colours(p0) > 2000, "it shows a page (%dx%d, %d changes of colour)", p0.w, p0.h, colours(p0));
    click(w, p0.w / 9 * 9 / 2, 52);                                   /* the tile of HARMONY */
    turn(300);
    Pic p1 = shot(w, a[2], "win-2-harmony");
    CHECK(!same(p0, p1), "a click on a tile opens its tab");
    key(w, 'W');                                                      /* W = R1 */
    turn(300);
    Pic p2 = shot(w, a[2], "win-3-melody");
    CHECK(!same(p1, p2), "the keyboard works");
    up_seen = 0;
    key(w, VK_SPACE);
    CHECK(up_seen == 1, "space goes to the DAW (%d)", up_seen);
    for (int i = 0; i < 12; i++) { r = (struct Steinberg_ViewRect){0, 0, 480 + i * 47, 400 + i * 29}; SetWindowPos(top, 0, 0, 0, r.right, r.bottom, SWP_NOZORDER); v->lpVtbl->onSize(v, &r); turn(40); }
    turn(300);
    Pic p3 = shot(w, a[2], "win-4-wide");
    CHECK(p3.w == r.right && p3.h == r.bottom && colours(p3) > 2000, "it follows the DAW's size (%dx%d)", p3.w, p3.h);
    for (int i = 0; i < 10; i++) {
        CHECK(v->lpVtbl->removed(v) == 0 && !GetWindow(top, GW_CHILD), "it closes");
        v->lpVtbl->release(v);
        v = e->lpVtbl->createView(e, "editor");
        CHECK(v->lpVtbl->attached(v, top, "HWND") == 0, "and opens again");
        turn(40);
    }
    v->lpVtbl->release(v);                                            /* a careless DAW: released without removing it */
    turn(80);
    CHECK(!GetWindow(top, GW_CHILD), "released while open, it still cleans up");
    e->lpVtbl->terminate(e);
    e->lpVtbl->release(e);
    printf("the plug-in's window on Windows: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
