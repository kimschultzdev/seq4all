/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * ui: the shell around the pages. A quiet header (page, tempo, transport, battery), the nine tabs in a rail, the
 * page itself, four knob cards for the two sticks, and one line of gamepad hints. Nothing shouts; the accent of
 * the page is the only colour, and the screen is redrawn only when something moved. */
#include "r36.h"

#define NHOT 320
typedef struct { Rect r; int code, a, b; } Hot;
static Hot hots[NHOT];
static int nhot;
void ui_clear_hot(void) { nhot = 0; }
void ui_hot(Rect r, int code, int a, int b) { if (nhot < NHOT) hots[nhot++] = (Hot){r, code, a, b}; }
void ui_click(int x, int y)
{
    static int lc = -1, la = -1;
    static uint32_t lt;
    if (tabs_overlay()) return;
    for (int i = nhot - 1; i >= 0; i--) {
        Hot *h = &hots[i];
        if (x < h->r.x || y < h->r.y || x >= h->r.x + h->r.w || y >= h->r.y + h->r.h) continue;
        uint32_t now = r36_ms();
        int act = (h->code == HOT_PERF || h->code == HOT_STEP || h->code == HOT_PART) ? 1 :
                  (lc == h->code && la == h->a && now - lt < 450);
        lc = h->code; la = h->a; lt = now;
        tabs_hot(h->code, h->a, h->b, x, y, act);
        return;
    }
}

static uint32_t last_draw, last_frame;
static int dirty = 1, quit;
static int sel_held, sel_used;
static uint32_t shift_mask;
static int batt = -2;
static uint32_t batt_ms;
static int overlay_help;

Col tab_accent(int tab)
{
    return tab >= 0 && tab < NTABS ? PAL.accent[tab] : COL(200, 200, 200);
}
Col col565(uint16_t c)
{
    return COL(((c >> 11) & 31) * 255 / 31, ((c >> 5) & 63) * 255 / 63, (c & 31) * 255 / 31);
}
void ui_mark_dirty(void) { dirty = 1; }
int ui_quitting(void) { return quit; }
void ui_quit_request(void) { quit = 1; }

/* ------------------------------------------------------------------------------------------------- widgets --- */
void w_card(Rect r, int hot, Col accent)
{
    d_rrect(r, L.rad, C_PANEL, 255);
    d_rrect_line(r, L.rad, hot ? accent : C_LINE, hot ? 220 : 255);
    if (hot) {
        d_rrect(R(r.x, r.y, r.w, r.h / 2), L.rad, accent, 12);
        d_fill(R(r.x + L.rad, r.y + r.h - 2, r.w - 2 * L.rad, 2), accent, 0);
    }
}
void w_chip(Rect r, const char *s, Col c, int on)
{
    d_rrect(r, r.h / 2, on ? c : C_PANEL2, on ? 255 : 255);
    if (!on) d_rrect_line(r, r.h / 2, C_LINE, 255);
    int fs = L.fs_small;
    d_text_c(r.x + r.w / 2, r.y + (r.h - fs) / 2 - 1, fs, s, on ? C_BLACK : C_DIM, 255, 1);
}
void w_meter(Rect r, int pct, Col c)
{
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    d_rrect(r, r.h / 2, C_PANEL3, 255);
    int w = r.w * pct / 100;
    if (w > 0) d_rrect(R(r.x, r.y, w > r.h ? w : r.h, r.h), r.h / 2, c, 255);
}
void w_glyph(int x, int y, int d, int pb, Col c)
{
    static const char *const T[4] = {"A", "B", "X", "Y"};
    d_rrect(R(x, y, d, d), d / 3, C_PANEL2, 255);
    d_rrect_line(R(x, y, d, d), d / 3, c, 200);
    if (pb <= PB_Y) d_text_c(x + d / 2, y + (d - (d * 55 / 100)) / 2 - 1, d * 55 / 100, T[pb], c, 255, 1);
    else {
        int cx = x + d / 2, cy = y + d / 2, s = d / 5;
        if (pb == PB_UP) d_tri(cx, cy - s, cx - s, cy + s, cx + s, cy + s, c, 255);
        else if (pb == PB_DOWN) d_tri(cx, cy + s, cx - s, cy - s, cx + s, cy - s, c, 255);
        else if (pb == PB_LEFT) d_tri(cx - s, cy, cx + s, cy - s, cx + s, cy + s, c, 255);
        else if (pb == PB_RIGHT) d_tri(cx + s, cy, cx - s, cy - s, cx - s, cy + s, c, 255);
        else d_text_c(cx, y + (d - d / 2) / 2, d / 2, pb == PB_START ? "S" : "N", c, 255, 1);
    }
}
static void w_icon_play(int x, int y, int s, Col c)
{
    d_tri(x, y, x, y + s, x + s, y + s / 2, c, 255);
}
static void w_battery(int rx, int y, int s)
{
    int level = batt == -2 ? pf_battery() : batt;
    int w = s * 2, h = s;
    d_rrect_line(R(rx - w, y, w, h), 2, C_LINE2, 255);
    d_fill(R(rx - 2, y + h / 3, 2, h / 3), C_LINE2, 255);
    int bars = level == 4 ? 4 : level < 0 ? 0 : level <= 0 ? 1 : level == 1 ? 1 : level == 2 ? 2 : level == 3 ? 3 : 4;
    Col c = level == 4 ? C_OK : level >= 2 ? C_TEXT : level == 1 ? C_WARN : C_RED;
    if (level == 4) {
        d_tri(rx - w + 3, y + h - 2, rx - w + w / 2 + 1, y + 1, rx - w + w / 2 + 1, y + h - 2, C_OK, 200);
    } else
        for (int i = 0; i < bars; i++) d_fill(R(rx - w + 2 + i * (w - 4) / 4, y + 2, (w - 6) / 4, h - 4), c, 255);
}
const char *tabs_hint(void)
{
    static char b[256];
    const char *generic = L.w < 420 ? "A OK  B BACK  L1/R1 TABS" : "D-PAD MOVE  ·  A SELECT  ·  B BACK  ·  Y TRICKS  ·  STICKS KNOBS  ·  L1/R1 TABS";
    const char *s;
    switch (tabs_current()) {
    case TAB_PERFORM:
        s = L.w < 420 ? "ABXY+D-PAD PADS  L2 CHORD  R2 BASS" :
            "A B X Y + D-PAD: PADS  ·  L2 CHORD  ·  R2 BASS  ·  L3 LATCH  ·  R3 PANIC  ·  STICKS: KEY/OCT/COLOUR/VEL  ·  START: PLAY";
        break;
    case TAB_BUBBLES:
        s = "A SPAWN · X CLEAR · L STICK WIND/GRAVITY · R STICK COUNT/ENERGY · L2/R2 BOUNCE · L3 RANGE · R3 WORLD · Y TRICKS";
        break;
    case TAB_STEPS:
        s = "D-PAD TRACK/STEP  ·  A TOGGLE  ·  L2/R2 PAGE  ·  L3 MUTE  ·  R3 SOLO  ·  Y TRICKS  ·  STICKS KNOBS";
        break;
    case TAB_MOODS:
        s = "D-PAD CHORD  ·  A PLAY IT  ·  STICKS PROGRESSION/COLOUR/RHYTHM/REGISTER  ·  Y TRICKS";
        break;
    case TAB_TUNES:
        s = "A NEW IDEA  ·  L2/R2 STYLE  ·  STICKS DENSITY/REGISTER/LEAPS/REPEAT  ·  Y TRICKS";
        break;
    case TAB_SONG:
        s = "UP/DOWN BLOCK  ·  A SKIP TO IT  ·  X TYPE  ·  LEFT/RIGHT BARS  ·  L2/R2 MOVE  ·  Y ADD  ·  L3 DELETE  ·  R3 LOOP";
        break;
    case TAB_DICE:
        s = "A START/STOP  ·  D-PAD ALGORITHM  ·  L3 FREEZE  ·  X REROLL  ·  STICKS KNOBS  ·  Y TRICKS";
        break;
    case TAB_SETTINGS:
        s = "D-PAD MOVE  ·  LEFT/RIGHT CHANGE  ·  A DO IT  ·  B BACK  ·  L1/R1 TABS";
        break;
    default: s = generic; break;
    }
    if (overlay_help) s = "UP/DOWN TRICK  ·  A ON/OFF  ·  LEFT/RIGHT SHAPE  ·  STICKS TURN IT  ·  B CLOSE";
    snprintf(b, sizeof b, "%s", s);
    return b;
}

/* -------------------------------------------------------------------------------------------------- header --- */
static void draw_header(void)
{
    Rect h = L.header;
    Col ac = tabs_accent();
    d_text(h.x, h.y, L.fs_tiny, R36_NAME "  ·  R36 ULTRA", C_DIM, 255, 1);
    {
        int lw = d_textw(L.fs_tiny, R36_NAME "  ·  R36 ULTRA", 1);
        const char *st = form_status_text();
        d_text_clip(h.x + lw + 14, h.y, L.fs_tiny, st, h.w - lw - 22, form_active() ? C_DIM : C_FAINT, 255, 0);
    }
    const char *title = tabs_title();
    int tw = h.w * 62 / 100;
    int ts = d_text_fit(L.fs_title, title, tw, 1);
    d_text_clip(h.x, h.y + L.fs_tiny + 3, ts, title, tw, C_TEXT, 255, 1);
    {
        char sub[160];
        int ct = tabs_current();
        if (ct != TAB_SETTINGS && !tab_on(ct)) snprintf(sub, sizeof sub, "%s · OFF", tabs_subtitle());
        else snprintf(sub, sizeof sub, "%s", tabs_subtitle());
        d_text_clip(h.x, h.y + h.h - L.fs_small - 2, L.fs_small, sub, h.w * 70 / 100, C_DIM, 255, 0);
    }

    /* tempo, transport, battery: right aligned */
    int rx = h.x + h.w;
    int by = h.y + 6;
    char bpm[16], bb[24];
    s4_fmt(bpm, sizeof bpm, "%d", T.bpm10 / 10);
    int bs = L.fs_big;
    int bw = d_textw(bs, bpm, 1);
    d_text(rx - bw, h.y - 2, bs, bpm, C_TEXT, 255, 1);
    d_text(rx - bw - d_textw(L.fs_tiny, " BPM", 0) - 1, h.y + (bs * 60 / 100), L.fs_tiny, " BPM", C_FAINT, 255, 0);
    uint32_t p = clock_now() % PBAR;
    s4_fmt(bb, sizeof bb, "BAR %d  BEAT %d", (int)(clock_now() / PBAR) + 1, (int)(p / PPQN) + 1);
    d_text_r(rx, h.y + bs + 2, L.fs_tiny, bb, C_DIM, 255, 0);
    int pillw = d_textw(L.fs_tiny, T.running ? "PLAYING" : "STOPPED", 1) + L.pad;
    int pillh = L.fs_tiny + 10;
    Rect pill = R(rx - pillw, h.y + h.h - pillh - 2, pillw, pillh);
    d_rrect(pill, pill.h / 2, T.running ? ac : C_PANEL2, 255);
    if (!T.running) d_rrect_line(pill, pill.h / 2, C_LINE, 255);
    w_icon_play(pill.x + 6, pill.y + pill.h / 2 - 5, 10, T.running ? C_BLACK : C_DIM);
    d_text(pill.x + 18, pill.y + (pill.h - L.fs_tiny) / 2 - 1, L.fs_tiny, T.running ? "PLAYING" : "STOPPED",
           T.running ? C_BLACK : C_DIM, 255, 1);
    const char *mo = midi_out_current() >= 0 ? midi_out_name(midi_out_current()) : "NO MIDI OUT";
    d_text_r(pill.x - 10, pill.y + (pill.h - L.fs_tiny) / 2 - 1, L.fs_tiny, mo,
             midi_out_current() >= 0 ? C_DIM : C_FAINT, 255, 0);
    (void)by;
}

/* the nine tabs, a rail under the header */
static void draw_tabs(void)
{
    Rect t = L.tabs;
    Col ac = tabs_accent();
    int cur = tabs_current();
    int n = NTABS;
    int slot = t.w / n;
    int compact = slot < 56;
    for (int i = 0; i < n; i++) {
        Rect r = R(t.x + i * slot, t.y, slot, t.h);
        int on = i == cur;
        int en = CFG.tab_on[i] || i == TAB_SETTINGS;
        const char *nm = compact ? tab_short(i) : tab_name(i);
        int fs = compact ? L.fs_tiny : L.fs_small;
        Col cl = on ? (en ? ac : C_FAINT) : C_DIM;
        while (d_textw(fs, nm, on) > r.w - 6 && fs > 7) fs--;
        ui_hot(r, HOT_TAB, i, 0);
        d_text_c(r.x + r.w / 2, r.y + (r.h - fs) / 2 - 2, fs, nm, cl, on ? (en ? 255 : 150) : (en ? 210 : 120), on && en);
        {
            int mode = tab_mode(i);
            int live = (mode >= 0 && ENG[mode] && ENG[mode]->running) || (i == TAB_SONG && form_active() && T.running);
            if (live) d_circle(r.x + 6, r.y + 6, 2, en ? tab_accent(i) : C_FAINT, 230);
        }
        if (on) d_rrect(R(r.x + r.w / 4, r.y + r.h - 4, r.w / 2, 3), 2, en ? ac : C_FAINT, en ? 255 : 120);
    }
    d_hline(t.x, t.x + t.w - 1, t.y + t.h - 1, C_LINE, 180);
}

/* --------------------------------------------------------------------------------------------------- knobs --- */
static void draw_knob_card(Rect r, const KnobBar *kb, int i, Col ac)
{
    const char *label = kb->label[i] && kb->label[i][0] ? kb->label[i] : "—";
    const char *value = kb->value[i][0] ? kb->value[i] : "—";
    d_rrect(r, L.rad, C_PANEL, 255);
    d_rrect_line(r, L.rad, C_LINE, 255);
    int pad = L.panel_pad;
    int x = r.x + pad, w = r.w - 2 * pad;
    char kn[4];
    snprintf(kn, sizeof kn, "K%d", i + 1);
    d_text(x, r.y + pad - 2, L.fs_tiny, kn, C_FAINT, 255, 0);
    d_text(x + d_textw(L.fs_tiny, kn, 0) + 6, r.y + pad - 2, L.fs_tiny, label, C_DIM, 255, 0);
    int vs = d_text_fit(L.fs_big, value, w, 1);
    d_text_clip(x, r.y + pad + L.fs_tiny + 2, vs, value, w, C_TEXT, 255, 1);
    w_meter(R(x, r.y + r.h - pad - 4, w, 4), kb->pct[i], ac);
}
static void draw_knobs(void)
{
    KnobBar kb;
    Col ac;
    memset(&kb, 0, sizeof kb);
    tabs_knobs(&kb);
    ac = kb.color ? col565(kb.color) : tabs_accent();
    if (L.wide) {
        int n = 4, gap = L.gap, h = (L.knobs.h - gap * (n - 1)) / n;
        for (int i = 0; i < n; i++) draw_knob_card(R(L.knobs.x, L.knobs.y + i * (h + gap), L.knobs.w, h), &kb, i, ac);
    } else {
        int n = 4, gap = L.gap, w = (L.knobs.w - gap * (n - 1)) / n;
        for (int i = 0; i < n; i++) draw_knob_card(R(L.knobs.x + i * (w + gap), L.knobs.y, w, L.knobs.h), &kb, i, ac);
    }
}

/* -------------------------------------------------------------------------------------------------- footer --- */
static void draw_footer(void)
{
    Rect f = L.footer;
    d_hline(f.x, f.x + f.w - 1, f.y, C_LINE, 160);
    int y = f.y + (f.h - L.fs_tiny) / 2;
    const char *hint = sel_held ? "SELECT: A TAB ON/OFF  ·  LEFT/RIGHT CHANNEL  ·  UP/DOWN OCTAVE  ·  alone PANIC" : tabs_hint();
    d_text_clip(f.x, y, L.fs_tiny, hint, f.w * 72 / 100, sel_held ? C_TEXT : C_DIM, 255, 0);
    int right = f.x + f.w;
    char b[32];
    int lvl = batt == -2 ? pf_battery() : batt;
    if (lvl == 4) snprintf(b, sizeof b, "USB");
    else if (lvl >= 0) snprintf(b, sizeof b, "%d%%", lvl == 3 ? 90 : lvl == 2 ? 65 : lvl == 1 ? 30 : 10);
    else b[0] = 0;
    if (b[0]) {
        int bw = d_textw(L.fs_tiny, b, 0);
        d_text_r(right, y, L.fs_tiny, b, C_FAINT, 255, 0);
        right -= bw + L.gap;
    }
    {
        int ct = tabs_current(), part = tab_part(ct);
        char cb[16];
        Col cc = C_DIM;
        cb[0] = 0;
        if (ct != TAB_SETTINGS) {
            if (!tab_on(ct)) { snprintf(cb, sizeof cb, "OFF"); cc = C_WARN; }
            else if (ct == TAB_SONG) { snprintf(cb, sizeof cb, "MASTER"); cc = C_DIM; }
            else if (part >= 0) snprintf(cb, sizeof cb, "CH %d", S.part[part].ch + 1);
            else { snprintf(cb, sizeof cb, "MULTI"); cc = C_FAINT; }
            {
                int o = tab_octave(ct);
                if (o && ct != TAB_SETTINGS) {
                    char ob[16];
                    snprintf(ob, sizeof ob, " · OCT %+d", o);
                    size_t l = strlen(cb);
                    snprintf(cb + l, sizeof cb - l, "%s", ob);
                }
            }
        }
        if (cb[0]) {
            int cw = d_textw(L.fs_tiny, cb, 1);
            d_text_r(right, y, L.fs_tiny, cb, cc, 255, 1);
            right -= cw + L.gap;
        }
    }
    if (midi_out_current() >= 0 && midi_out_current() < midi_out_count()) {
        int a = (int)((r36_ms() - midi_activity()) < 120);
        d_circle(right - 4, y + L.fs_tiny / 2, 3, a ? C_OK : C_FAINT, 255);
    }
}

/* --------------------------------------------------------------------------------------------------- toast --- */
static void draw_toast(void)
{
    uint32_t until = shell_toast_until();
    if (!until || r36_ms() > until) return;
    const char *a = shell_toast_a(), *b = shell_toast_b();
    if (!a || !a[0]) return;
    int pad = L.panel_pad / 2 + 4;
    int fs1 = L.fs_small, fs2 = L.fs_tiny;
    int w = d_textw(fs1, a, 1) + 2 * pad + 8;
    int w2 = (b && b[0]) ? d_textw(fs2, b, 0) + 2 * pad + 8 : 0;
    if (w2 > w) w = w2;
    if (w > L.content.w * 66 / 100) w = L.content.w * 66 / 100;
    int h = fs1 + (b && b[0] ? fs2 + 6 : 0) + 2 * pad;
    Rect r = R(L.content.x + (L.content.w - w) / 2, L.content.y + L.content.h - h - L.gap / 2, w, h);
    d_rrect(r, L.rad, C_PANEL2, 245);
    d_rrect_line(r, L.rad, tabs_accent(), 220);
    d_text_c(r.x + r.w / 2, r.y + pad - 2, d_text_fit(fs1, a, r.w - 2 * pad, 1), a, C_TEXT, 255, 1);
    if (b && b[0]) d_text_c(r.x + r.w / 2, r.y + pad + fs1 + 4, d_text_fit(fs2, b, r.w - 2 * pad, 0), b, C_DIM, 255, 0);
}

/* -------------------------------------------------------------------------------------------------- the UI --- */
void ui_init(void)
{
    dirty = 1;
    overlay_help = 0;
    batt_ms = 0;
}
void ui_step(void)
{
    uint32_t now = r36_ms();
    uint32_t dt = last_frame ? now - last_frame : 16;
    if (dt > 100) dt = 100;
    last_frame = now;
    tabs_frame(dt, PAD.lx, PAD.ly, PAD.rx, PAD.ry);
}
int ui_frame(void)
{
    uint32_t now = r36_ms();
    if (now - batt_ms > 5000 || !batt_ms) { batt = pf_battery(); batt_ms = now; }
    if (overlay_help != tabs_overlay()) { overlay_help = tabs_overlay(); dirty = 1; }
    if (dirty) {
        layout_compute(CV.w, CV.h);
        ui_clear_hot();
        draw_begin();
        tabs_draw(L.content);
        draw_header();
        draw_tabs();
        draw_knobs();
        draw_footer();
        draw_toast();
        if (tabs_overlay()) tabs_overlay_draw();
        dirty = 0;
        last_draw = now;
        return 1;
    }
    int anim = T.running || shell_toast_until() > now ||
               (tabs_current() == TAB_BUBBLES && shell_running(M_BUBBLES)) || tabs_overlay();
    uint32_t gap = anim ? 50u : 1000u;
    if (now - last_draw >= gap) {
        layout_compute(CV.w, CV.h);
        ui_clear_hot();
        draw_begin();
        tabs_draw(L.content);
        draw_header();
        draw_tabs();
        draw_knobs();
        draw_footer();
        draw_toast();
        if (tabs_overlay()) tabs_overlay_draw();
        last_draw = now;
        return 1;
    }
    return 0;
}
void ui_draw_all(void)
{
    layout_compute(CV.w, CV.h);
    ui_clear_hot();
    draw_begin();
    tabs_draw(L.content);
    draw_header();
    draw_tabs();
    draw_knobs();
    draw_footer();
    draw_toast();
    if (tabs_overlay()) tabs_overlay_draw();
}

void ui_press(int p)
{
    dirty = 1;
    if (tabs_overlay()) { tabs_overlay_key(p, 1); return; }
    if (p == PB_SELECT) { sel_held = 1; sel_used = 0; shift_mask = 0; return; }
    if (sel_held) {
        if (p == PB_A) { sel_used = 1; shift_mask |= BITP(p); tab_toggle(tabs_current()); return; }
        if (p == PB_LEFT || p == PB_RIGHT) {
            sel_used = 1;
            shift_mask |= BITP(p);
            tab_channel_step(p == PB_RIGHT ? 1 : -1);
            return;
        }
        if (p == PB_UP || p == PB_DOWN) {
            sel_used = 1;
            shift_mask |= BITP(p);
            tab_octave_step(p == PB_UP ? 1 : -1);
            return;
        }
        sel_used = 1;                        /* SELECT is a shift key: let go of it without a panic */
    }
    if (p == PB_L1) { tabs_tab(-1); return; }
    if (p == PB_R1) { tabs_tab(1); return; }
    if (p == PB_START) { shell_transport_toggle(); return; }
    tabs_press(p);
}
void ui_release(int p)
{
    dirty = 1;
    if (p == PB_SELECT) {
        if (sel_held && !sel_used) { tabs_panic(); shell_panic_all(); }
        sel_held = sel_used = 0;
        shift_mask = 0;
        return;
    }
    if (shift_mask & BITP(p)) { shift_mask &= ~BITP(p); return; }
    if (tabs_overlay()) { tabs_overlay_key(p, 0); return; }
    if (p == PB_L1 || p == PB_R1 || p == PB_START) return;
    tabs_release(p);
}
