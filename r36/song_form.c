/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * song_form.c: the SONG tab is the arrangement. A song is a row of blocks, each a section (INTRO, VERSE, CHORUS,
 * BRIDGE, BREAKDOWN, BUILD, DROP, OUTRO) with a length in bars. The form is the boss of every tab to its right:
 * when a block starts, the engines it asks for are started and the others are stopped, and its energy sets the velocity
 * of all of them. */
#include "kit.h"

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

static int f_idx, f_sel, f_top, f_free;    /* f_free: the list was dragged, and does not follow the chosen block */
static uint32_t f_start;               /* the pulse where this block starts */
static uint32_t f_end;                 /* the song is over at this pulse, 0 = not yet */
static int f_run;
int form_host;                         /* the plug-in: the song lies on the DAW's timeline */

static int right_first(void) { return TAB_STEPS; }
static int right_last(void) { return TAB_BREAKS; }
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

/* which block is at pulse p when bar 1 of the DAW is bar 1 of the song; returns where that block starts */
static uint32_t locate(uint32_t p)
{
    uint32_t total = (uint32_t)form_total_bars() * PBAR, in = CFG.song_loop ? p % total : p, at = 0;
    for (f_idx = 0; f_idx < CFG.n_song - 1 && in >= at + CFG.song[f_idx].bars * (uint32_t)PBAR; f_idx++) at += CFG.song[f_idx].bars * (uint32_t)PBAR;
    f_sel = f_idx;
    return p - (in - at);
}
/* The engines write their notes about 40 ms ahead. The block has to change in that same time: changed by the pulse
 * that is sounding, the old block had already written the next block's first beat. */
void form_transport(int running, uint32_t p)
{
    f_end = 0;
    f_run = 0;
    if (!running) { tabs_sync(); return; }       /* stopped: every tab that is on is ready for the next START */
    if (!form_active()) return;
    f_run = 1;
    f_start = form_host ? locate(p) : p;
    form_apply(f_idx);
}
int form_pulse(uint32_t p)
{
    if (!form_active()) { f_run = 0; f_end = 0; return 0; }
    if (f_end) return 1;
    if (!f_run) { f_run = 1; f_start = form_host ? locate(p) : p; form_apply(f_idx); }      /* SONG was switched on while playing */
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

const char *form_status_text(void)
{
    static char b[80];
    if (!form_active()) { snprintf(b, sizeof b, "SONG OFF"); return b; }
    snprintf(b, sizeof b, "SONG · %s · BAR %d/%d", SDEF[CFG.song[f_idx].type % NSECT].name, bar_now(), form_total_bars());
    return b;
}

/* ------------------------------------------------------------------------------------------------ editing --- */
static int f_col;                      /* 0 the section, 1.. the engines this block plays */
#define NENG (TAB_BREAKS - TAB_STEPS + 1)

int form_wants(int t) { return CFG.n_song > 0 && t >= right_first() && t <= right_last() && (CFG.song[f_idx].tabs & BIT(t)); }
static void changed(int i)
{
    cfg_save();
    if (T.running && i == f_idx) form_apply(f_idx);
    ui_mark_dirty();
}
static void set_type(int i, int dir)
{
    SongBlock *b = &CFG.song[i];
    b->type = (uint8_t)((b->type + dir + NSECT) % NSECT);
    b->tabs = def_tabs(b->type);
    b->energy = def_energy(b->type);
    changed(i);
}
static void set_bars(int i, int d) { CFG.song[i].bars = (uint8_t)CLAMP(CFG.song[i].bars + d, 1, 32); cfg_save(); ui_mark_dirty(); }
static void set_energy(int i, int d) { CFG.song[i].energy = (uint8_t)CLAMP(CFG.song[i].energy + d, 25, 150); changed(i); }
static void set_engine(int i, int t)
{
    CFG.song[i].tabs = (uint8_t)((CFG.song[i].tabs ^ BIT(t)) | BIT(TAB_PERFORM));     /* that bit: chosen by hand, even if nothing is left */
    changed(i);
    if (!CFG.tab_on[t]) toast(tab_name(t), "is off: its own tab turns it on");
}
static void add_block(void)
{
    if (CFG.n_song >= NSONGBLK) { toast("16 BLOCKS", "is the most a song can have"); return; }
    memmove(&CFG.song[f_sel + 2], &CFG.song[f_sel + 1], (size_t)(CFG.n_song - f_sel - 1) * sizeof(SongBlock));
    CFG.song[f_sel + 1] = CFG.song[f_sel];
    CFG.n_song++;
    if (f_idx > f_sel) f_idx++;                         /* the block that plays keeps playing */
    f_sel++;
    cfg_save();
    toast("BLOCK ADDED", form_section_name(CFG.song[f_sel].type));
}
static void delete_block(void)
{
    if (CFG.n_song <= 1) { toast("THE LAST BLOCK STAYS", ""); return; }
    memmove(&CFG.song[f_sel], &CFG.song[f_sel + 1], (size_t)(CFG.n_song - f_sel - 1) * sizeof(SongBlock));
    CFG.n_song--;
    if (f_idx > f_sel) f_idx--;
    else if (f_idx == f_sel) {                          /* it was playing: the one that took its place starts now */
        f_idx = clamp_sel(f_idx);
        if (T.running && form_active()) { f_start = clock_gen(); form_apply(f_idx); }
    }
    f_sel = clamp_sel(f_sel);
    cfg_save();
    toast("BLOCK DELETED", "");
}
static void move_block(int d)
{
    int to = f_sel + d;
    if (to < 0 || to >= CFG.n_song) return;
    SongBlock t = CFG.song[f_sel];
    CFG.song[f_sel] = CFG.song[to];
    CFG.song[to] = t;
    if (f_idx == f_sel) f_idx = to;
    else if (f_idx == to) f_idx = f_sel;
    f_sel = to;
    cfg_save();
}
void form_loop_toggle(void)
{
    CFG.song_loop = !CFG.song_loop;
    cfg_save();
    toast("LOOP", CFG.song_loop ? "ON" : "OFF");
    ui_mark_dirty();
}
void form_step(int d) { form_jump(CFG.song_loop ? wrapi_pub(f_idx + d, CFG.n_song) : f_idx + d); }
void form_rewind(void)
{
    int run = T.running;
    if (run) clock_stop();
    f_idx = f_sel = 0;
    T.pulse = 0;
    if (run) clock_start();
    ui_mark_dirty();
}
void form_action(int a)
{
    switch (a) {
    case ACT_UP: f_sel = clamp_sel(f_sel - 1); break;
    case ACT_DOWN: f_sel = clamp_sel(f_sel + 1); break;
    case ACT_LEFT: f_col = CLAMP(f_col - 1, 0, NENG); break;
    case ACT_RIGHT: f_col = CLAMP(f_col + 1, 0, NENG); break;
    case ACT_OK: if (f_col) set_engine(f_sel, right_first() + f_col - 1); else form_jump(f_sel); break;
    case ACT_BACK: f_col = 0; break;
    case ACT_ALT: set_type(f_sel, 1); break;
    case ACT_MENU: add_block(); break;
    case ACT_MINUS: set_bars(f_sel, -1); break;
    case ACT_PLUS: set_bars(f_sel, 1); break;
    case ACT_ERASE: delete_block(); break;
    case ACT_MOVE_UP: move_block(-1); break;
    case ACT_MOVE_DOWN: move_block(1); break;
    default: break;
    }
    ui_mark_dirty();
}
void form_knob(int k, int d)
{
    if (!form_active()) return;
    if (k == 0) set_bars(f_sel, d);
    if (k == 1) set_type(f_sel, d > 0 ? 1 : -1);
    if (k == 2) set_energy(f_sel, d * 5);
    if (k == 3 && (d > 0) != (CFG.song_loop != 0)) form_loop_toggle();
}
void form_frame(uint32_t dt, const float ax[4])
{
    static int slow;
    if (!form_active() || ui_layer() != LY_PLAIN) return;
    for (int i = 0; i < 4; i++) {
        int d = axis_turn(i, ax[i], dt);
        if (i == 1 && d) { slow += d; d = slow / 3; slow -= d * 3; }       /* eight sections: one every third detent */
        if (d) form_knob(i, d);
    }
}
void form_hot(int code, int a, int b)
{
    if (code == HOT_SONG) { if (f_sel == a && f_col == 0) form_jump(a); f_sel = clamp_sel(a); f_col = 0; }
    if (code == HOT_DRIVE) { f_sel = clamp_sel(a); f_col = b - right_first() + 1; set_engine(f_sel, b); }
    ui_mark_dirty();
}
void form_scroll(int n) { f_top += n; f_free = 1; ui_mark_dirty(); }
void form_wheel(int d) { f_sel = clamp_sel(f_sel - d); ui_mark_dirty(); }
void form_hints(void)
{
    if (f_col) { ui_hint("A", "engine on / off"); ui_hint("B", "back"); }
    else ui_hint("A", "play from here");
    if (ui_touch()) ui_hint("Y", "add");                 /* the section has a dial too */
    ui_hint("X", "section");
    if (!ui_touch()) ui_hint("Y", "add");
    ui_hint("L2 R2", "bars");
}
void form_state(void)
{
    printf("|sel=%d|col=%d|cur=%d|n=%d|loop=%d|bar=%d|blocks=", f_sel, f_col, f_idx, CFG.n_song, CFG.song_loop, bar_now());
    for (int i = 0; i < CFG.n_song; i++) printf("%d:%d:%d:%d;", CFG.song[i].type, CFG.song[i].bars, CFG.song[i].tabs, CFG.song[i].energy);
}

/* ------------------------------------------------------------------------------------------------ the page --- */
static Col sect_col(int type) { static const uint8_t C[NSECT] = {4, 2, 1, 6, 0, 3, 7, 5}; return TRACKC[C[type % NSECT]]; }
/* the whole song as one bar: each block as wide as it is long, and where it is now */
static void strip(Rect r)
{
    int total = form_total_bars(), at = 0;
    for (int i = 0; i < CFG.n_song; i++) {
        SongBlock *b = &CFG.song[i];
        int x = r.x + r.w * at / total, x1 = r.x + r.w * (at + b->bars) / total;
        Col c = sect_col(b->type);
        rbox(x, r.y, x1 - x - 2, r.h, 4, i == f_idx ? c : mixc(BG, c, 0.45f));
        text_fit(F_BOLD, S_SM, x + 5, vcen(S_SM, r.y, r.h), x1 - x - 10, i == f_idx ? BG : TEXT, form_section_name(b->type));
        if (i == f_sel) frame(x - 1, r.y - 2, x1 - x, r.h + 4, 2, ACCENT);
        ui_hot(R(x, r.y, x1 - x, r.h), HOT_SONG, i, 0);
        at += b->bars;
    }
    if (T.running && f_run) {
        float bars = (float)(form_block_start(f_idx) - 1) + (float)(int32_t)(clock_now() - f_start) / PBAR;
        fill(r.x + (int)(r.w * CLAMP(bars, 0.f, (float)total) / total), r.y - 3, 3, r.h + 6, TEXT);
    }
}
static void block_row(Rect r, int i)
{
    SongBlock *b = &CFG.song[i];
    int u = g_lay.u, cur = i == f_idx && T.running, sel = i == f_sel, x, cw = u * 9 / 4, from = form_block_start(i);
    Col c = sect_col(b->type);
    char s[32];
    rbox(r.x, r.y, r.w, r.h, 5, sel ? PANEL2 : PANEL);
    fill(r.x, r.y + 3, 5, r.h - 6, c);
    ui_hot(r, HOT_SONG, i, 1);
    if (cur) tri(r.x + u * 0.55f, r.y + r.h / 2.f - u * 0.35f, r.x + u * 0.55f, r.y + r.h / 2.f + u * 0.35f, r.x + u * 1.15f, r.y + r.h / 2.f, PLAYC);
    else { snprintf(s, sizeof s, "%d", i + 1); text(F_SEMI, S_SM, r.x + u * 0.55f, vcen(S_SM, r.y, r.h), DIM, s); }
    x = r.x + r.w - NENG * cw - u / 4;
    text_fit(F_BOLD, S_MD, r.x + u * 3 / 2, vcen(S_MD, r.y, r.h), u * 5, cur ? PLAYC : sel ? TEXT : c, form_section_name(b->type));
    snprintf(s, sizeof s, b->bars == 1 ? "%d bar" : "%d bars", b->bars);
    text(F_BOLD, S_SM, r.x + u * 13 / 2, r.y + r.h / 2.f - text_h(S_SM) - 1, TEXT, s);
    snprintf(s, sizeof s, b->bars == 1 ? "bar %d" : "bar %d-%d", from, from + b->bars - 1);
    text(F_SEMI, S_SM, r.x + u * 13 / 2, r.y + r.h / 2.f + 1, DIM, s);
    for (int t = right_first(); t <= right_last(); t++, x += cw) {
        int on = (b->tabs & BIT(t)) != 0, k = t - right_first() + 1;
        Col ec = tab_accent(t);
        Rect e = R(x + 1, r.y + 4, cw - 3, r.h - 8);
        rbox(e.x, e.y, e.w, e.h, 4, !on ? mixc(BG, LINE, 0.6f) : tab_on(t) ? ec : mixc(BG, ec, 0.3f));
        text_c(F_BOLD, S_SM, e.x + e.w / 2.f, vcen(S_SM, e.y, e.h), on && tab_on(t) ? BG : FAINT, tab_short(t));
        if (sel && f_col == k) frame(e.x - 2, e.y - 2, e.w + 4, e.h + 4, 2, ACCENT);
        ui_hot(e, HOT_DRIVE, i, t);
    }
    if (sel && !f_col) frame(r.x, r.y, r.w, r.h, 2, ACCENT);
}
void form_draw(Rect b)
{
    static const char *const LAB[4] = {"BARS", "SECTION", "ENERGY", "LOOP"};
    static int seen;
    SongBlock *s = &CFG.song[clamp_sel(f_sel)];
    int u = g_lay.u, p = g_lay.pad, w = g_lay.W - 2 * p, cw = u * 6, y, h, kh;
    char v[32];
    snprintf(v, sizeof v, "BAR %d OF %d", bar_now(), form_total_bars());
    y = page_head(TAB_SONG, b.y + p, 0, "SONG", v);
    h = b.y + b.h - p - y;
    kh = (h - 3 * p) / 4;
    const int pct[4] = {(s->bars - 1) * 100 / 31, s->type * 100 / (NSECT - 1), (s->energy - 25) * 100 / 125, CFG.song_loop ? 100 : 0};
    for (int k = 0; k < 4; k++) {
        Rect a = R(p, y + k * (kh + p), cw, kh);
        if (k == 0) snprintf(v, sizeof v, "%d", s->bars);
        else if (k == 1) snprintf(v, sizeof v, "%s", form_section_name(s->type));
        else if (k == 2) snprintf(v, sizeof v, "%d%%", s->energy);
        else snprintf(v, sizeof v, "%s", CFG.song_loop ? "ON" : "OFF");
        knob_card(a, k, LAB[k], v, "", pct[k], tab_accent(TAB_SONG), 0);
        ui_hot(a, HOT_KNOB, k, 0);
    }
    int x = p + cw + p, rw = w - cw - p, sh = u * 2, ly = y + sh + 2 * p, lh = y + h - ly, rh = u * 11 / 4, show = lh / (rh + p);
    if (show < 1) show = 1;
    strip(R(x + 2, y + 3, rw - 2, sh - 3));
    if (show > CFG.n_song) show = CFG.n_song;
    if (f_sel != seen) f_free = 0;
    seen = f_sel;
    if (!f_free && f_sel < f_top) f_top = f_sel;
    if (!f_free && f_sel >= f_top + show) f_top = f_sel - show + 1;
    int top = f_top = CLAMP(f_top, 0, CFG.n_song - show);
    for (int i = 0; i < show; i++) block_row(R(x, ly + i * (rh + p), rw, rh), top + i);
    if (top + show < CFG.n_song || top > 0) {
        snprintf(v, sizeof v, "%d-%d of %d blocks", top + 1, top + show, CFG.n_song);
        if (lh - show * (rh + p) >= text_h(S_SM)) text_r(F_SEMI, S_SM, x + rw, y + h - text_h(S_SM), DIM, v);
    }
    if (!form_active()) page_off(TAB_SONG, y, h);
}
