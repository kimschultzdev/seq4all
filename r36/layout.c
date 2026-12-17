/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * layout: every measurement in the port comes from here. 720x720 is the reference, but nothing is written for
 * that size: the unit is the screen's smaller side, the chrome takes a share of it, and the rest is split by
 * shape. A square screen puts the knob rail under the page; a wide one puts it on the right; a tall one stacks
 * it at the bottom with room to spare. Change the panel and the app follows. */
#include "r36.h"

Layout L;

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void layout_compute(int w, int h)
{
    int s = w < h ? w : h;
    float u = (float)s / 720.0f;
    L.w = w;
    L.h = h;
    L.s = s;
    L.pad = clampi((int)(26 * u + 0.5f), 8, 120);
    L.gap = clampi((int)(12 * u + 0.5f), 4, 60);
    L.rad = clampi((int)(14 * u + 0.5f), 5, 40);
    L.panel_pad = clampi((int)(16 * u + 0.5f), 5, 70);
    L.wide = w >= h * 118 / 100;
    L.tall = h >= w * 118 / 100;

    int header = clampi((int)(76 * u + 0.5f), 34, 200);
    int tabs = clampi((int)(48 * u + 0.5f), 22, 140);
    int footer = clampi((int)(40 * u + 0.5f), 18, 110);
    int knob_h = clampi((int)((L.tall ? 150 : 132) * u + 0.5f), 56, 400);
    int knob_w = clampi((int)(272 * u + 0.5f), 120, 600);

    L.header = R(L.pad, L.pad, w - 2 * L.pad, header);
    L.tabs = R(L.pad, L.header.y + L.header.h + L.gap, w - 2 * L.pad, tabs);
    L.footer = R(L.pad, h - L.pad - footer, w - 2 * L.pad, footer);
    int top = L.tabs.y + L.tabs.h + L.gap;
    int bottom = L.footer.y - L.gap;
    if (L.wide) {
        int kw = knob_w < (w - 2 * L.pad) / 2 ? knob_w : (w - 2 * L.pad) / 2;
        L.knobs = R(w - L.pad - kw, top, kw, bottom - top);
        L.content = R(L.pad, top, L.knobs.x - L.gap - L.pad, bottom - top);
    } else {
        int kh = knob_h;
        if (kh > (bottom - top) / 2) kh = (bottom - top) / 2;
        L.knobs = R(L.pad, bottom - kh, w - 2 * L.pad, kh);
        L.content = R(L.pad, top, w - 2 * L.pad, L.knobs.y - L.gap - top);
    }
    if (L.content.h < 10) L.content.h = 10;
    if (L.content.w < 10) L.content.w = 10;

    L.fs_huge = clampi((int)(52 * u + 0.5f), 18, 150);
    L.fs_title = clampi((int)(34 * u + 0.5f), 14, 100);
    L.fs_big = clampi((int)(26 * u + 0.5f), 11, 76);
    L.fs_body = clampi((int)(18 * u + 0.5f), 9, 54);
    L.fs_small = clampi((int)(14 * u + 0.5f), 8, 44);
    L.fs_tiny = clampi((int)(11 * u + 0.5f), 7, 34);
}
