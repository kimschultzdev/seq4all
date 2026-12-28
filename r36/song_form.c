/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * song_form.c: the SONG tab is the arrangement. A song is a row of blocks, each a section (INTRO, VERSE, CHORUS,
 * BRIDGE, BREAKDOWN, BUILD, DROP, OUTRO) with a length in bars. The form is the boss of every tab to its right:
 * when a block starts, the engines that the section wants are started and the others are stopped, and the block's
 * energy sets the velocity of all of them. Click a block to skip the song there. */
#include "r36.h"

typedef struct { const char *name; uint8_t tabs; uint8_t energy; } SDef;
static const SDef SDEF[NSECT] = {
    {"INTRO",     (uint8_t)(BIT(TAB_BUBBLES) | BIT(TAB_TUNES)), 55},
    {"VERSE",     (uint8_t)(BIT(TAB_STEPS) | BIT(TAB_BUBBLES) | BIT(TAB_MOODS) | BIT(TAB_TUNES)), 85},
    {"CHORUS",    (uint8_t)(BIT(TAB_STEPS) | BIT(TAB_MOODS) | BIT(TAB_TUNES) | BIT(TAB_DICE)), 110},
    {"BUILD",     (uint8_t)(BIT(TAB_STEPS) | BIT(TAB_BUBBLES) | BIT(TAB_MOODS) | BIT(TAB_TUNES)), 100},
    {"DROP",      (uint8_t)(BIT(TAB_STEPS) | BIT(TAB_BUBBLES) | BIT(TAB_MOODS) | BIT(TAB_TUNES) | BIT(TAB_DICE)), 150},
    {"BREAKDOWN", (uint8_t)(BIT(TAB_BUBBLES) | BIT(TAB_MOODS)), 50},
    {"BRIDGE",    (uint8_t)(BIT(TAB_BUBBLES) | BIT(TAB_TUNES) | BIT(TAB_DICE)), 75},
    {"OUTRO",     (uint8_t)(BIT(TAB_BUBBLES) | BIT(TAB_TUNES)), 60},
};

static int f_idx, f_sel;
static uint32_t f_start;               /* the pulse where this block starts */
static uint32_t f_end;                 /* the song is over at this pulse, 0 = not yet */
static int f_run;

static int right_first(void) { return TAB_STEPS; }
static int right_last(void) { return TAB_DICE; }
static int clamp_sel(int i)
{
    if (i < 0) i = 0;
    if (i >= CFG.n_song) i = CFG.n_song - 1;
    return i;
}
static uint8_t def_tabs(int type) { return SDEF[type % NSECT].tabs; }
static uint8_t def_energy(int type) { return SDEF[type % NSECT].energy; }
const char *form_section_name(int i) { return SDEF[i % NSECT].name; }
int form_active(void) { return CFG.tab_on[TAB_SONG] != 0; }
int form_current(void) { return f_idx; }
int form_selected(void) { return f_sel; }
int form_total_bars(void)
{
    int n = 0;
    for (int i = 0; i < CFG.n_song; i++) n += CFG.song[i].bars;
    return n;
}
int form_block_start(int i)
{
    int b = 1;
    for (int k = 0; k < i && k < CFG.n_song; k++) b += CFG.song[k].bars;
    return b;
}
static int bar_now(void)
{
    int b = form_block_start(f_idx);
    if (T.running && f_run && (int32_t)(clock_now() - f_start) > 0) b += (int)((clock_now() - f_start) / PBAR);
    if (b < 1) b = 1;
    if (b > form_total_bars()) b = form_total_bars();
    return b;
}

void form_init(void)
{
    if (CFG.n_song < 1) CFG.n_song = 1;
    if (CFG.n_song > NSONGBLK) CFG.n_song = NSONGBLK;
    for (int i = 0; i < CFG.n_song; i++) {
        SongBlock *b = &CFG.song[i];
        if (b->type >= NSECT) b->type = SECT_CHORUS;
        if (b->bars < 1) b->bars = 1;
        if (b->bars > 32) b->bars = 32;
        if (!b->tabs) b->tabs = def_tabs(b->type);
        if (b->energy < 25) b->energy = def_energy(b->type);
    }
    f_idx = f_sel = 0;
    f_start = f_end = 0;
    f_run = 0;
}

void form_apply(int idx)
{
    if (!form_active()) return;
    idx = clamp_sel(idx);
    {
        SongBlock *b = &CFG.song[idx];
        T.energy = (uint8_t)CLAMP(b->energy ? b->energy : def_energy(b->type), 25, 150);
        for (int t = right_first(); t <= right_last(); t++) {
            int mode = tab_mode(t);
            int want;
            if (mode < 0) continue;
            want = CFG.tab_on[t] && (b->tabs & BIT(t));
            if (want && t == TAB_BUBBLES && ENG[mode] && !ENG[mode]->running) particles_fill();
            if (!want && ENG[mode] && ENG[mode]->running) out_cancel(ENG[mode]->src, clock_gen());
            shell_engine_force(mode, want ? 1 : 0);
        }
    }
    ui_mark_dirty();
}

/* The engines write their notes about 40 ms ahead. The block has to change in that same time: changed by the pulse
 * that is sounding, the old block had already written the next block's first beat. */
void form_transport(int running, uint32_t p)
{
    f_end = 0;
    f_run = 0;
    if (!running || !form_active()) return;
    f_run = 1;
    f_start = p;
    form_apply(f_idx);
}
int form_pulse(uint32_t p)
{
    if (!form_active()) { f_run = 0; f_end = 0; return 0; }
    if (f_end) return 1;
    if (!f_run) { f_run = 1; f_start = p; form_apply(f_idx); }      /* SONG was switched on while playing */
    for (int guard = 0; guard < 64; guard++) {
        uint32_t len = (uint32_t)(CFG.song[f_idx].bars ? CFG.song[f_idx].bars : 1) * PBAR;
        if ((int32_t)(p - f_start) < (int32_t)len) break;
        f_start += len;
        if (f_idx + 1 >= CFG.n_song) {
            if (!CFG.song_loop) {
                for (int t = right_first(); t <= right_last(); t++)
                    if (tab_mode(t) >= 0) out_cancel(ENG[tab_mode(t)]->src, p);
                f_end = p;
                return 1;
            }
            f_idx = 0;
        } else f_idx++;
        f_sel = f_idx;
        form_apply(f_idx);
        toast("SECTION", SDEF[CFG.song[f_idx].type % NSECT].name);
    }
    return 0;
}
void form_service(void)
{
    if (!f_end || !T.running || (int32_t)(clock_now() - f_end) < 0) return;
    clock_stop();
    f_idx = f_sel = 0;
    toast("SONG END", "");
    ui_mark_dirty();
}

void form_jump(int i)
{
    f_idx = clamp_sel(i);
    f_sel = f_idx;
    if (T.running) {
        f_run = 1;
        f_end = 0;
        f_start = clock_gen();
        form_apply(f_idx);
    } else clock_start();
    toast("SKIP TO", SDEF[CFG.song[f_idx].type % NSECT].name);
    ui_mark_dirty();
}

const char *form_subtitle(void)
{
    static char b[96];
    int t = CFG.song[f_idx].type % NSECT;
    snprintf(b, sizeof b, "%s · block %d/%d · bar %d/%d", SDEF[t].name, f_idx + 1, CFG.n_song, bar_now(), form_total_bars());
    return b;
}
const char *form_status_text(void)
{
    static char b[80];
    if (!form_active()) { snprintf(b, sizeof b, "SONG OFF"); return b; }
    snprintf(b, sizeof b, "SONG · %s · BAR %d/%d", SDEF[CFG.song[f_idx].type % NSECT].name, bar_now(), form_total_bars());
    return b;
}

/* -------------------------------------------------------------------------------------------------- the page --- */
static void block_row(Rect r, int i, int cur, int sel, Col ac)
{
    SongBlock *b = &CFG.song[i];
    int pad = L.panel_pad;
    int textc = cur ? C_BLACK : C_TEXT;
    char n[8], bt[32], br[32];
    snprintf(n, sizeof n, "%d", i + 1);
    snprintf(bt, sizeof bt, "%s", SDEF[b->type % NSECT].name);
    if (b->bars == 1) snprintf(br, sizeof br, "BAR %d", form_block_start(i));
    else snprintf(br, sizeof br, "BAR %d–%d", form_block_start(i), form_block_start(i) + b->bars - 1);
    if (cur) d_rrect(r, L.rad, ac, 220);
    else d_rrect(r, L.rad, C_PANEL, 255);
    if (!cur) d_rrect_line(r, L.rad, C_LINE, 220);
    if (cur) d_tri(r.x + pad, r.y + r.h / 2 - 5, r.x + pad, r.y + r.h / 2 + 5, r.x + pad + 8, r.y + r.h / 2, C_BLACK, 255);
    d_text(r.x + pad + (cur ? 16 : 2), r.y + (r.h - L.fs_big) / 2 - 1, L.fs_big, n, cur ? C_BLACK : C_DIM, 255, 1);
    d_text(r.x + pad + 16 + d_textw(L.fs_big, n, 1) + 8, r.y + (r.h - L.fs_big) / 2 - 1, d_text_fit(L.fs_big, bt, r.w * 32 / 100, 1),
           bt, textc, 255, 1);
    d_text(r.x + r.w * 48 / 100, r.y + (r.h - L.fs_small) / 2 - 1, L.fs_small, br, cur ? C_BLACK : C_DIM, 255, 0);
    {
        char bb[16];
        snprintf(bb, sizeof bb, "%d %s", b->bars, b->bars == 1 ? "BAR" : "BARS");
        d_text(r.x + r.w * 66 / 100, r.y + (r.h - L.fs_small) / 2 - 1, L.fs_small, bb, cur ? C_BLACK : C_DIM, 255, 0);
    }
    /* the five tabs to the right: lit when this block starts that engine */
    {
        int x = r.x + r.w - pad, ch = L.fs_tiny + 9;
        for (int t = right_last(); t >= right_first(); t--) {
            int on = (b->tabs & BIT(t)) && CFG.tab_on[t];
            const char *nm = tab_short(t);
            int w = d_textw(L.fs_tiny, nm, 1) + 10;
            x -= w;
            d_rrect(R(x, r.y + (r.h - ch) / 2, w, ch), ch / 2, on ? (cur ? C_BLACK : ac) : C_PANEL3, on ? 255 : 180);
            d_text_c(x + w / 2, r.y + (r.h - ch) / 2 + 2, L.fs_tiny, nm, on ? (cur ? ac : C_BLACK) : C_FAINT, 255, on);
            x -= 4;
        }
    }
    ui_hot(r, HOT_SONG, i, 0);
    if (sel) d_rrect_line(r, L.rad, C_WHITE, 255);
}

void form_click(int i, int act)
{
    i = clamp_sel(i);
    f_sel = i;
    if (act) form_jump(i);
    ui_mark_dirty();
}

void form_draw(Rect c)
{
    Col ac = tab_accent(TAB_SONG);
    SongBlock *b = &CFG.song[f_sel];
    int pad = L.panel_pad;
    int head_h = CLAMP(c.h * 38 / 100, 92, 170);
    Rect h = R(c.x, c.y, c.w, head_h);
    char s[96];
    d_rrect(h, L.rad, C_PANEL, 255);
    d_rrect_line(h, L.rad, C_LINE, 255);
    d_text(h.x + pad, h.y + pad - 2, L.fs_tiny, "NOW", C_FAINT, 255, 0);
    d_text(h.x + pad, h.y + pad + L.fs_tiny + 1, d_text_fit(L.fs_title, SDEF[CFG.song[f_idx].type % NSECT].name, h.w * 40 / 100, 1),
           SDEF[CFG.song[f_idx].type % NSECT].name, C_TEXT, 255, 1);
    snprintf(s, sizeof s, "BAR %d / %d", bar_now(), form_total_bars());
    d_text(h.x + pad, h.y + pad + L.fs_tiny + L.fs_title + 7, L.fs_small, s, C_DIM, 255, 0);
    /* the selected block, which the knobs edit */
    d_text_r(h.x + h.w - pad, h.y + pad - 2, L.fs_tiny, "SELECTED BLOCK", C_FAINT, 255, 0);
    snprintf(s, sizeof s, "%d · %s · %d %s", f_sel + 1, SDEF[b->type % NSECT].name, b->bars, b->bars == 1 ? "BAR" : "BARS");
    d_text_r(h.x + h.w - pad, h.y + pad + L.fs_tiny, L.fs_small, s, C_TEXT, 255, 1);
    snprintf(s, sizeof s, "%d %s · LOOP %s · ENERGY %d", form_total_bars(), form_total_bars() == 1 ? "BAR" : "BARS", CFG.song_loop ? "ON" : "OFF", b->energy);
    d_text_r(h.x + h.w - pad, h.y + pad + L.fs_tiny + L.fs_small + 5, L.fs_tiny, s, C_DIM, 255, 0);
    /* what the block starts */
    {
        int x = h.x + pad, y = h.y + h.h - pad - (L.fs_tiny + 9);
        d_text(x, y + 1, L.fs_tiny, "DRIVES", C_FAINT, 255, 0);
        x += d_textw(L.fs_tiny, "DRIVES", 0) + 8;
        for (int t = right_first(); t <= right_last(); t++) {
            int on = (b->tabs & BIT(t)) && CFG.tab_on[t];
            const char *nm = tab_short(t);
            int w = d_textw(L.fs_tiny, nm, 1) + 12;
            d_rrect(R(x, y, w, L.fs_tiny + 9), (L.fs_tiny + 9) / 2, on ? ac : C_PANEL3, on ? 255 : 180);
            d_text_c(x + w / 2, y + 2, L.fs_tiny, nm, on ? C_BLACK : C_FAINT, 255, on);
            x += w + 5;
        }
    }
    /* the form */
    {
        int y0 = c.y + head_h + L.gap, list_h = c.y + c.h - y0;
        int nshow = CFG.n_song < 6 ? CFG.n_song : 6;
        int rh;
        int scroll;
        for (;;) {
            rh = (list_h - (nshow - 1) * L.gap) / nshow;
            if (rh > 54) rh = 54;
            if (nshow <= 1 || rh >= L.fs_big + 6) break;
            nshow--;
        }
        if (rh < 20) rh = 20;
        scroll = f_sel - nshow / 2;
        if (scroll < 0) scroll = 0;
        if (scroll > CFG.n_song - nshow) scroll = CFG.n_song - nshow;
        for (int k = 0; k < nshow; k++) {
            int i = scroll + k;
            if (i >= CFG.n_song) break;
            block_row(R(c.x, y0 + k * (rh + L.gap), c.w, rh), i, i == f_idx, i == f_sel, ac);
        }
    }
}

void form_knobs(KnobBar *kb)
{
    SongBlock *b = &CFG.song[f_sel];
    kb->color = 0;
    ui_knob_int(kb, 0, "BARS", b->bars, 1, 32);
    ui_knob_val(kb, 1, "TYPE", SDEF[b->type % NSECT].name, b->type * 100 / (NSECT - 1));
    ui_knob_int(kb, 2, "ENERGY", b->energy, 25, 150);
    ui_knob_val(kb, 3, "LOOP", CFG.song_loop ? "ON" : "OFF", CFG.song_loop ? 100 : 0);
}

/* ------------------------------------------------------------------------------------------------- input --- */
static float st_prev[4];
static uint32_t st_t[4];
static int st_arm[4] = {1, 1, 1, 1};
static int fturn(int i, float v)
{
    float a = fabsf(v);
    if (a < 0.34f) { st_arm[i] = 1; st_prev[i] = 0; return 0; }
    if (v * st_prev[i] < 0) st_arm[i] = 1;
    st_prev[i] = v;
    {
        uint32_t gap = a > 0.85f ? 52 : a > 0.62f ? 82 : 120;
        if (st_arm[i] || shell_now() - st_t[i] >= gap) {
            st_arm[i] = 0;
            st_t[i] = shell_now();
            return v > 0 ? 1 : -1;
        }
    }
    return 0;
}
static void set_type(int i, int dir)
{
    SongBlock *b = &CFG.song[i];
    b->type = (uint8_t)((b->type + dir + NSECT) % NSECT);
    b->tabs = def_tabs(b->type);
    b->energy = def_energy(b->type);
    cfg_save();
    if (T.running && i == f_idx) form_apply(f_idx);
    toast("TYPE", SDEF[b->type].name);
    ui_mark_dirty();
}
static void set_bars(int i, int dir)
{
    SongBlock *b = &CFG.song[i];
    int v = b->bars + dir;
    b->bars = (uint8_t)CLAMP(v, 1, 32);
    cfg_save();
    ui_mark_dirty();
}
static void set_energy(int i, int dir)
{
    SongBlock *b = &CFG.song[i];
    int v = b->energy + dir;
    b->energy = (uint8_t)CLAMP(v, 25, 150);
    cfg_save();
    if (T.running && i == f_idx) form_apply(f_idx);
    ui_mark_dirty();
}
void form_press(int p)
{
    switch (p) {
    case PB_UP: f_sel = clamp_sel(f_sel - 1); break;
    case PB_DOWN: f_sel = clamp_sel(f_sel + 1); break;
    case PB_LEFT: set_bars(f_sel, -1); break;
    case PB_RIGHT: set_bars(f_sel, 1); break;
    case PB_A: form_jump(f_sel); break;
    case PB_X: set_type(f_sel, 1); break;
    case PB_Y:
        if (CFG.n_song < NSONGBLK) {
            memmove(&CFG.song[f_sel + 2], &CFG.song[f_sel + 1], (size_t)(CFG.n_song - f_sel - 1) * sizeof(SongBlock));
            CFG.song[f_sel + 1] = CFG.song[f_sel];
            CFG.n_song++;
            f_sel++;
            cfg_save();
            toast("BLOCK ADDED", SDEF[CFG.song[f_sel].type].name);
        }
        break;
    case PB_L3:
        if (CFG.n_song > 1) {
            memmove(&CFG.song[f_sel], &CFG.song[f_sel + 1], (size_t)(CFG.n_song - f_sel - 1) * sizeof(SongBlock));
            CFG.n_song--;
            if (f_sel >= CFG.n_song) f_sel = CFG.n_song - 1;
            if (f_idx >= CFG.n_song) f_idx = CFG.n_song - 1;
            cfg_save();
            toast("BLOCK DELETED", "");
        }
        break;
    case PB_L2:
        if (f_sel > 0) {
            SongBlock t = CFG.song[f_sel];
            CFG.song[f_sel] = CFG.song[f_sel - 1];
            CFG.song[f_sel - 1] = t;
            f_sel--;
            cfg_save();
        }
        break;
    case PB_R2:
        if (f_sel + 1 < CFG.n_song) {
            SongBlock t = CFG.song[f_sel];
            CFG.song[f_sel] = CFG.song[f_sel + 1];
            CFG.song[f_sel + 1] = t;
            f_sel++;
            cfg_save();
        }
        break;
    case PB_R3:
        CFG.song_loop = (uint8_t)!CFG.song_loop;
        cfg_save();
        toast("LOOP", CFG.song_loop ? "ON" : "OFF");
        break;
    default: break;
    }
    ui_mark_dirty();
}
void form_frame(float lx, float ly, float rx, float ry)
{
    int d;
    if ((d = fturn(0, lx))) set_bars(f_sel, d);
    if ((d = fturn(1, ly))) set_type(f_sel, d > 0 ? 1 : -1);
    if ((d = fturn(2, rx))) set_energy(f_sel, d * 5);
    if ((d = fturn(3, ry))) { f_sel = clamp_sel(f_sel + (d > 0 ? -1 : 1)); ui_mark_dirty(); }
}
