/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * theme.c: the palettes. The UI only ever asks for C_* (which read PAL), so switching a theme repaints everything:
 * the classic dark console, a light classic, a warm old-synth panel, a purple/green mecha and a soft pink one. */
#include "r36.h"

Palette PAL;

typedef struct { const char *name; Palette p; } TDef;

static const TDef THEMES[] = {
    {"CLASSIC", {
        .bg = COL(9, 11, 14), .bg2 = COL(13, 16, 20), .panel = COL(18, 21, 26),
        .panel2 = COL(24, 28, 34), .panel3 = COL(31, 36, 43), .line = COL(40, 46, 55), .line2 = COL(55, 63, 74),
        .text = COL(235, 239, 244), .dim = COL(141, 151, 164), .faint = COL(84, 93, 106),
        .black = COL(0, 0, 0), .white = COL(255, 255, 255), .ok = COL(126, 231, 135),
        .warn = COL(255, 196, 92), .red = COL(255, 106, 106),
        .accent = {COL(213, 255, 90), COL(255, 200, 92), COL(110, 168, 255), COL(77, 225, 208),
                   COL(190, 140, 255), COL(255, 143, 107), COL(255, 110, 169), COL(154, 166, 181)}}},
    {"CLASSIC LIGHT", {
        .bg = COL(236, 232, 224), .bg2 = COL(246, 243, 236), .panel = COL(255, 253, 248),
        .panel2 = COL(244, 239, 230), .panel3 = COL(234, 227, 215), .line = COL(206, 196, 182), .line2 = COL(181, 168, 151),
        .text = COL(38, 35, 31), .dim = COL(75, 68, 60), .faint = COL(110, 100, 88),
        .black = COL(25, 22, 19), .white = COL(38, 35, 31), .ok = COL(70, 150, 80),
        .warn = COL(190, 130, 20), .red = COL(200, 65, 65),
        .accent = {COL(92, 140, 20), COL(200, 140, 20), COL(50, 110, 200), COL(20, 150, 140),
                   COL(130, 90, 200), COL(220, 100, 60), COL(210, 70, 130), COL(120, 120, 120)}}},
    {"OLDSCHOOL", {
        .bg = COL(26, 22, 18), .bg2 = COL(34, 28, 22), .panel = COL(45, 37, 29),
        .panel2 = COL(56, 46, 35), .panel3 = COL(68, 55, 41), .line = COL(95, 76, 55), .line2 = COL(125, 100, 72),
        .text = COL(245, 235, 214), .dim = COL(195, 175, 145), .faint = COL(140, 120, 98),
        .black = COL(20, 14, 8), .white = COL(255, 248, 230), .ok = COL(150, 200, 90),
        .warn = COL(255, 170, 60), .red = COL(225, 70, 55),
        .accent = {COL(255, 130, 55), COL(240, 200, 90), COL(90, 160, 210), COL(70, 205, 190),
                   COL(230, 85, 65), COL(240, 215, 160), COL(220, 110, 150), COL(160, 145, 120)}}},
    {"MECHA", {
        .bg = COL(8, 4, 14), .bg2 = COL(14, 8, 22), .panel = COL(22, 12, 34),
        .panel2 = COL(31, 17, 47), .panel3 = COL(42, 23, 62), .line = COL(70, 38, 95), .line2 = COL(100, 55, 130),
        .text = COL(232, 255, 236), .dim = COL(170, 200, 175), .faint = COL(105, 135, 110),
        .black = COL(4, 2, 8), .white = COL(240, 255, 242), .ok = COL(90, 255, 130),
        .warn = COL(210, 255, 80), .red = COL(255, 70, 95),
        .accent = {COL(90, 255, 130), COL(200, 255, 80), COL(180, 120, 255), COL(70, 255, 220),
                   COL(255, 80, 210), COL(160, 90, 255), COL(60, 255, 180), COL(120, 150, 130)}}},
    {"GIRLY", {
        .bg = COL(253, 241, 245), .bg2 = COL(255, 249, 251), .panel = COL(255, 255, 255),
        .panel2 = COL(255, 232, 240), .panel3 = COL(255, 214, 228), .line = COL(245, 190, 208), .line2 = COL(232, 160, 185),
        .text = COL(74, 32, 50), .dim = COL(110, 62, 82), .faint = COL(150, 95, 118),
        .black = COL(58, 22, 38), .white = COL(74, 32, 50), .ok = COL(60, 170, 110),
        .warn = COL(220, 150, 50), .red = COL(220, 70, 105),
        .accent = {COL(255, 120, 170), COL(255, 80, 135), COL(180, 140, 255), COL(110, 220, 190),
                   COL(220, 150, 255), COL(255, 170, 130), COL(255, 140, 155), COL(180, 120, 145)}}},
};

int theme_count(void) { return (int)(sizeof THEMES / sizeof THEMES[0]); }
const char *theme_name(int i)
{
    if (i < 0 || i >= theme_count()) i = 0;
    return THEMES[i].name;
}
void theme_apply(int i)
{
    if (i < 0 || i >= theme_count()) i = 0;
    PAL = THEMES[i].p;
}
Col theme_accent(int theme, int tab)
{
    if (theme < 0 || theme >= theme_count()) theme = 0;
    if (tab < 0 || tab >= NTABS) tab = TAB_SETTINGS;
    return THEMES[theme].p.accent[tab];
}
