/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * theme: the palettes. The first eight are daw4all's, value by value (its src/ui/base.c), so the family looks the same
 * on the same theme; the other five are the ones seq4all had, on the same fields. */
#include "kit.h"

Palette PAL;

typedef struct {
    uint32_t bg, panel, panel2, line, line2, text, dim, faint, accent, play;
    uint32_t warn, rec, mute, solo, info, purple, pink, green;
    uint32_t edit_bg, edit_fg, proj_bg, proj_fg;
    uint32_t track[16], cat[8];
} ThemeDef;
#define NTHEMES 8
static const ThemeDef THEME_DEFS[NTHEMES] = {
    {   /* DAW DARK -- the original daw4all palette */
        0x0E1216, 0x171D23, 0x1E262E, 0x2A333D, 0x38434F, 0xE8EDF2, 0x8A97A4, 0x5B6773,
        0xFF8A1F, 0x4CD964, 0xFFD23F, 0xFF5A5A, 0xFFC933, 0x4EA8FF, 0x4EA8FF, 0x9B7BFF, 0xFF5FA2, 0x5BD46A,
        0x1B2330, 0x8FC3FF, 0x2A1E14, 0xFFB45C,
        { 0xFF8A1F, 0xFFC933, 0x5BD46A, 0x2EC4B6, 0x4EA8FF, 0x9B7BFF, 0xFF5FA2, 0xFF5A5A,
          0xF2B134, 0x8BD450, 0x38C7B0, 0x6AA9FF, 0xB18CFF, 0xFF7AB8, 0xFF9A6A, 0xC7D34B },
        { 0x4EA8FF, 0xFF8A1F, 0x5BD46A, 0x9B7BFF, 0xFF5FA2, 0xFF5A5A, 0x2EC4B6, 0xFFC933 }
    },
    {   /* MIDNIGHT BLUE */
        0x080D18, 0x101828, 0x172338, 0x243550, 0x33496A, 0xE6F0FF, 0x8FA3BF, 0x5A6D8A,
        0x3FA9F5, 0x55E6A5, 0xFFD166, 0xFF5E7A, 0xFFC85A, 0x5FC8FF, 0x5FC8FF, 0x9D8CFF, 0xFF6FB5, 0x4FE0B0,
        0x14213A, 0x9CCFFF, 0x221A10, 0xFFB45C,
        { 0x5FC8FF, 0x3FA9F5, 0x4FE0B0, 0x9D8CFF, 0xFF6FB5, 0xFF5E7A, 0x55E6A5, 0xFFD166,
          0x73B6FF, 0x45D6C2, 0x8C9CFF, 0xFF8FB0, 0xB7A6FF, 0x5FD0E8, 0xFFA36B, 0xD6E06A },
        { 0x5FC8FF, 0x3FA9F5, 0x4FE0B0, 0x9D8CFF, 0xFF6FB5, 0xFF5E7A, 0x55E6A5, 0xFFD166 }
    },
    {   /* FOREST */
        0x0B120E, 0x131F18, 0x1A2B21, 0x294033, 0x3B5848, 0xEAF5EC, 0x93AD9E, 0x5F7969,
        0xC2E85A, 0x62E58A, 0xF2C94C, 0xFF6B6B, 0xE8C547, 0x6FD3FF, 0x6FD3FF, 0xB08CFF, 0xFF7FB0, 0x62E58A,
        0x1A3327, 0xB9F0C0, 0x2B2412, 0xF5CF5A,
        { 0x6FD3FF, 0xC2E85A, 0x62E58A, 0xB08CFF, 0xFF7FB0, 0xFF6B6B, 0x4FD6B8, 0xF2C94C,
          0x9AD45A, 0x8BD450, 0x58C6A8, 0xA6D96A, 0xD0C45A, 0xE8A65A, 0x72C48F, 0xC7D34B },
        { 0x6FD3FF, 0xC2E85A, 0x62E58A, 0xB08CFF, 0xFF7FB0, 0xFF6B6B, 0x4FD6B8, 0xF2C94C }
    },
    {   /* MONO */
        0x0A0A0C, 0x151519, 0x1E1E24, 0x303038, 0x46464F, 0xF2F2F5, 0xA0A0A8, 0x6A6A73,
        0xFFFFFF, 0xD0D0D0, 0xE0E0E0, 0xD0D0D0, 0xB8B8B8, 0xE8E8E8, 0xC0C0C0, 0xA0A0A0, 0xC8C8C8, 0xB8B8B8,
        0x2A2A32, 0xE8E8F0, 0x24242A, 0xD8D8E0,
        { 0xFFFFFF, 0xD8D8D8, 0xB8B8B8, 0x9A9A9A, 0xE0E0E0, 0xC8C8C8, 0xA8A8A8, 0x8C8C8C,
          0xF0F0F0, 0xC0C0C0, 0xA0A0A0, 0x808080, 0xD0D0D0, 0xB0B0B0, 0x909090, 0x707070 },
        { 0xFFFFFF, 0xE0E0E0, 0xC0C0C0, 0xA0A0A0, 0xE8E8E8, 0xC8C8C8, 0xA8A8A8, 0x888888 }
    },
    {   /* SUNSET */
        0x160F12, 0x24171C, 0x322028, 0x4A2E39, 0x644051, 0xFFF0E6, 0xC9A99A, 0x8A6B62,
        0xFF7A45, 0xFFC15A, 0xFFD166, 0xFF4F6D, 0xFFC15A, 0x6FC3FF, 0x6FC3FF, 0xC08CFF, 0xFF6FA8, 0x7FE0A0,
        0x3A1F2A, 0xFFC0A0, 0x2E1E12, 0xFFCF7A,
        { 0xFF7A45, 0xFFC15A, 0x7FE0A0, 0x6FC3FF, 0xC08CFF, 0xFF6FA8, 0xFF4F6D, 0xFF9A6A,
          0xFFD08A, 0xE8A65A, 0xFF8FA8, 0xB18CFF, 0xFFB07A, 0xFF6F9A, 0xD0A0FF, 0xFFC15A },
        { 0xFF7A45, 0xFFC15A, 0x7FE0A0, 0xC08CFF, 0xFF6FA8, 0xFF4F6D, 0x6FC3FF, 0xFFD166 }
    },
    /* 1.25: light themes. Text and lines are dark; the colours are deeper than the dark themes'
     * so channel colours, meters and the accent keep their contrast on a pale background. */
    {   /* DAW LIGHT -- warm paper, daw4all's orange */
        0xEFECE6, 0xFBFAF7, 0xE4E0D8, 0xD3CDC2, 0xB9B1A4, 0x1C2126, 0x535C66, 0x858C94,
        0xD95F00, 0x1E9447, 0xB07F00, 0xD12E2E, 0xB88A00, 0x1D6FC4, 0x1D6FC4, 0x6545CC, 0xC9306F, 0x22924A,
        0xD6E4F5, 0x1A5596, 0xF3DFC8, 0x9A4B08,
        { 0xD95F00, 0xB88A00, 0x22924A, 0x0F8C7E, 0x1D6FC4, 0x6545CC, 0xC9306F, 0xD12E2E,
          0xB07614, 0x4F8F1C, 0x0E8573, 0x3572C9, 0x7E57C8, 0xC24A82, 0xCC5C2E, 0x7F8A15 },
        { 0x1D6FC4, 0xD95F00, 0x22924A, 0x6545CC, 0xC9306F, 0xD12E2E, 0x0F8C7E, 0xB88A00 }
    },
    {   /* PAPER -- cool white, blue accent */
        0xF2F4F7, 0xFFFFFF, 0xE6EAEF, 0xD6DCE3, 0xBCC5CF, 0x121820, 0x4F5A66, 0x87919C,
        0x2563D9, 0x15924F, 0xB58300, 0xD42F45, 0xB88A00, 0x2563D9, 0x0B7FA8, 0x6A44D4, 0xC72E78, 0x15924F,
        0xDCE6F8, 0x1D4FB0, 0xF4E4D2, 0x99500F,
        { 0x2563D9, 0x0B7FA8, 0x15924F, 0x6A44D4, 0xC72E78, 0xD42F45, 0xD9650B, 0xB58300,
          0x3B78E0, 0x0E8C80, 0x5B8F1A, 0x8152D6, 0xD04B86, 0xC45A3A, 0x2F86B8, 0x8A8A14 },
        { 0x2563D9, 0xD9650B, 0x15924F, 0x6A44D4, 0xC72E78, 0xD42F45, 0x0B7FA8, 0xB58300 }
    },
    {   /* DAYLIGHT -- the most contrast, for playing outdoors */
        0xFFFFFF, 0xF1F1F1, 0xE2E2E2, 0xBDBDBD, 0x8E8E8E, 0x000000, 0x2E2E2E, 0x5E5E5E,
        0xC94A00, 0x087A33, 0x8F6500, 0xB80F1F, 0x946C00, 0x0050B3, 0x0050B3, 0x4B23B8, 0xA8135A, 0x087A33,
        0xCFE0FF, 0x003C8F, 0xFFE0C2, 0x7A3400,
        { 0xC94A00, 0x8F6500, 0x087A33, 0x006B60, 0x0050B3, 0x4B23B8, 0xA8135A, 0xB80F1F,
          0x8F5A00, 0x3A6B0A, 0x006B5A, 0x1A55A8, 0x5E3AA8, 0x9E2A62, 0xA8401A, 0x5F6800 },
        { 0x0050B3, 0xC94A00, 0x087A33, 0x4B23B8, 0xA8135A, 0xB80F1F, 0x006B60, 0x8F6500 }
    }
};
static const char *const DAW_NAME[NTHEMES] = {"DAW DARK", "MIDNIGHT", "FOREST", "MONO", "SUNSET", "DAW LIGHT", "PAPER", "DAYLIGHT"};

typedef struct { Col bg, panel, panel2, line, line2, text, dim, faint, ok, warn, red, accent[8]; } OldPal;
typedef struct { const char *name; OldPal p; } OldDef;
static const OldDef OLD[] = {
    {"CLASSIC", {
        .bg = COL(9, 11, 14), .panel = COL(18, 21, 26),
        .panel2 = COL(24, 28, 34), .line = COL(40, 46, 55), .line2 = COL(55, 63, 74),
        .text = COL(235, 239, 244), .dim = COL(141, 151, 164), .faint = COL(84, 93, 106),
        .ok = COL(126, 231, 135),
        .warn = COL(255, 196, 92), .red = COL(255, 106, 106),
        .accent = {COL(213, 255, 90), COL(255, 200, 92), COL(110, 168, 255), COL(77, 225, 208),
                   COL(190, 140, 255), COL(255, 143, 107), COL(255, 110, 169), COL(154, 166, 181)}}},
    {"CLASSIC LIGHT", {
        .bg = COL(236, 232, 224), .panel = COL(255, 253, 248),
        .panel2 = COL(244, 239, 230), .line = COL(206, 196, 182), .line2 = COL(181, 168, 151),
        .text = COL(38, 35, 31), .dim = COL(75, 68, 60), .faint = COL(110, 100, 88),
        .ok = COL(70, 150, 80),
        .warn = COL(190, 130, 20), .red = COL(200, 65, 65),
        .accent = {COL(92, 140, 20), COL(200, 140, 20), COL(50, 110, 200), COL(20, 150, 140),
                   COL(130, 90, 200), COL(220, 100, 60), COL(210, 70, 130), COL(120, 120, 120)}}},
    {"OLDSCHOOL", {
        .bg = COL(26, 22, 18), .panel = COL(45, 37, 29),
        .panel2 = COL(56, 46, 35), .line = COL(95, 76, 55), .line2 = COL(125, 100, 72),
        .text = COL(245, 235, 214), .dim = COL(195, 175, 145), .faint = COL(140, 120, 98),
        .ok = COL(150, 200, 90),
        .warn = COL(255, 170, 60), .red = COL(225, 70, 55),
        .accent = {COL(255, 130, 55), COL(240, 200, 90), COL(90, 160, 210), COL(70, 205, 190),
                   COL(230, 85, 65), COL(240, 215, 160), COL(220, 110, 150), COL(160, 145, 120)}}},
    {"MECHA", {
        .bg = COL(8, 4, 14), .panel = COL(22, 12, 34),
        .panel2 = COL(31, 17, 47), .line = COL(70, 38, 95), .line2 = COL(100, 55, 130),
        .text = COL(232, 255, 236), .dim = COL(170, 200, 175), .faint = COL(105, 135, 110),
        .ok = COL(90, 255, 130),
        .warn = COL(210, 255, 80), .red = COL(255, 70, 95),
        .accent = {COL(90, 255, 130), COL(200, 255, 80), COL(180, 120, 255), COL(70, 255, 220),
                   COL(255, 80, 210), COL(160, 90, 255), COL(60, 255, 180), COL(120, 150, 130)}}},
    {"GIRLY", {
        .bg = COL(253, 241, 245), .panel = COL(255, 255, 255),
        .panel2 = COL(255, 232, 240), .line = COL(245, 190, 208), .line2 = COL(232, 160, 185),
        .text = COL(74, 32, 50), .dim = COL(110, 62, 82), .faint = COL(150, 95, 118),
        .ok = COL(60, 170, 110),
        .warn = COL(220, 150, 50), .red = COL(220, 70, 105),
        .accent = {COL(255, 120, 170), COL(255, 80, 135), COL(180, 140, 255), COL(110, 220, 190),
                   COL(220, 150, 255), COL(255, 170, 130), COL(255, 140, 155), COL(180, 120, 145)}}},
};
#define NOLD ((int)(sizeof OLD / sizeof OLD[0]))

/* how far apart two colours are to the eye: 1 the same, 21 black on white (WCAG) */
static float light(Col c)
{
    float v[3];
    for (int i = 0; i < 3; i++) { v[i] = (float)(c >> (16 - 8 * i) & 255) / 255.0f; v[i] = v[i] <= 0.04f ? v[i] / 12.92f : powf((v[i] + 0.055f) / 1.055f, 2.4f); }
    return 0.2126f * v[0] + 0.7152f * v[1] + 0.0722f * v[2];
}
static float contrast(Col a, Col b) { float x = light(a), y = light(b); return x > y ? (x + 0.05f) / (y + 0.05f) : (y + 0.05f) / (x + 0.05f); }
/* a colour that carries words: darker on a light theme, lighter on a dark one, until it can be read on every surface */
static Col legible(const OldPal *o, Col c)
{
    Col k = c;
    for (float f = 0.05f; f < 1.0f && (contrast(k, o->bg) < 3.3f || contrast(k, o->panel) < 3.3f || contrast(k, o->panel2) < 3.3f); f += 0.05f) k = mixc(c, light(o->bg) > 0.4f ? 0xFF000000u : o->text, f);
    return k;
}
static Theme theme_make(int i)
{
    Theme t;
    if (i < NTHEMES) {
        const ThemeDef *d = &THEME_DEFS[i];
#define C(f) t.f = 0xFF000000u | d->f
        C(bg); C(panel); C(panel2); C(line); C(line2); C(text); C(dim); C(faint); C(accent); C(play); C(warn); C(rec); C(mute);
        C(solo); C(info); C(purple); C(pink); C(green); C(edit_bg); C(edit_fg); C(proj_bg); C(proj_fg);
        for (int k = 0; k < 16; k++) C(track[k]);
#undef C
        return t;
    }
    OldPal pal = OLD[i - NTHEMES].p;
    const OldPal *o = &pal;
    for (int k = 0; k < 8; k++) pal.accent[k] = legible(o, pal.accent[k]);
    pal.ok = legible(o, pal.ok); pal.warn = legible(o, pal.warn); pal.red = legible(o, pal.red);
    const Col tr[8] = {o->accent[0], o->accent[1], o->ok, o->accent[3], o->accent[2], o->accent[4], o->accent[6], o->accent[5]};
    t.bg = o->bg; t.panel = o->panel; t.panel2 = o->panel2; t.line = o->line; t.line2 = o->line2;
    t.text = o->text; t.dim = o->dim; t.faint = o->faint; t.accent = o->accent[0]; t.play = o->ok;
    t.warn = o->warn; t.rec = o->red; t.mute = o->warn; t.solo = t.info = o->accent[2];
    t.purple = o->accent[4]; t.pink = o->accent[6]; t.green = o->ok;
    t.edit_bg = mixc(o->bg, o->accent[2], 0.15f); t.edit_fg = o->accent[2];
    t.proj_bg = mixc(o->bg, o->accent[1], 0.15f); t.proj_fg = o->accent[1];
    for (int k = 0; k < 16; k++) t.track[k] = k < 8 ? tr[k] : mixc(tr[k - 8], o->text, 0.25f);
    return t;
}
/* one colour a tab: an engine has the colour daw4all's GEN tab gives it */
static Col tab_col(const Theme *t, int tab)
{
    switch (tab) {
    case TAB_PERFORM: return t->green;
    case TAB_SONG: return t->track[1];
    case TAB_STEPS: return t->info;
    case TAB_BUBBLES: return t->track[3];
    case TAB_MOODS: return t->purple;
    case TAB_TUNES: return t->pink;
    case TAB_DICE: return t->warn;
    case TAB_BREAKS: return t->rec;
    default: return t->dim;
    }
}
int theme_count(void) { return NTHEMES + NOLD; }
const char *theme_name(int i)
{
    if (i < 0 || i >= theme_count()) i = 0;
    return i < NTHEMES ? DAW_NAME[i] : OLD[i - NTHEMES].name;
}
void theme_apply(int i)
{
    if (i < 0 || i >= theme_count()) i = 0;
    g_theme = theme_make(i);
    PAL.bg = BG; PAL.bg2 = mixc(BG, PANEL, 0.5f); PAL.panel = PANEL; PAL.panel2 = PANEL2; PAL.panel3 = LINE;
    PAL.line = LINE; PAL.line2 = LINE2; PAL.text = TEXT; PAL.dim = DIM; PAL.faint = FAINT;
    PAL.black = BG; PAL.white = TEXT; PAL.ok = PLAYC; PAL.warn = WARN; PAL.red = RECC;
    for (int t = 0; t < NTABS; t++) PAL.accent[t] = tab_col(&g_theme, t);
}
Col theme_accent(int theme, int tab)
{
    Theme t = theme_make(theme < 0 || theme >= theme_count() ? 0 : theme);
    return tab_col(&t, tab);
}
Col theme_ink(Col c) { return contrast(c, g_theme.bg) >= 3.0f ? g_theme.bg : g_theme.text; }      /* for words on a colour */
int theme_contrast(void)                                /* of the least readable tile, x100 */
{
    float low = 99;
    for (int t = 0; t < TAB_SETTINGS; t++) { Col k = tab_col(&g_theme, t); float c = contrast(k, theme_ink(k)); if (c < low) low = c; }
    if (contrast(g_theme.rec, g_theme.panel) < low) low = contrast(g_theme.rec, g_theme.panel);       /* OFF */
    return (int)(low * 100);
}
