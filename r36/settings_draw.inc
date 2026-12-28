/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * The settings' picture. Included at the end of settings_tab.c. */
void settings_hints(void)
{
    ui_hint("L2 R2", "category");
    if (cat == SG_TABS) { ui_hint("A", "on / off"); if (tab_part(row) >= 0) ui_hint("<>", "MIDI channel"); }
    else if (cat == SG_PARTS) { ui_hint("A", "on / off"); ui_hint("<>", "MIDI channel"); }
    else if (cat == SG_PROJECTS) { ui_hint("A", shell_project_exists(row) ? "load" : "save here"); if (shell_project_exists(row)) ui_hint("X", "save over"); }
    else if (cat == SG_IN && row >= 4) { ui_hint("<>", "what it does"); ui_hint("A", "learn again"); ui_hint("X", "remove"); }
    else {
        char l[48], v[80];
        int on, k = row_get(row, l, v, &on);
        if (k == K_VALUE) ui_hint("<>", "change");
        if (k == K_SWITCH) ui_hint("A", "on / off");
        if (k == K_DO) ui_hint("A", "do it");
    }
    ui_hint("B", "back");
}
void settings_state(void)
{
    char l[48], v[80];
    int on = cat == SG_TABS ? tab_on(row) : 0;
    if (cat != SG_TABS) row_get(row, l, v, &on);
    else { snprintf(l, sizeof l, "%s", tab_name(row)); snprintf(v, sizeof v, "CH %d", tab_channel(row)); }
    printf("|cat=%s|row=%d|label=%s|value=%s|switch=%d|theme=%d|contrast=%d", CAT[cat], row, l, v, on, CFG.theme, theme_contrast());
}
/* the approved switch list: name, state, channel, and a switch that says ON or OFF */
static void tab_row(int t, int y, int h)
{
    int u = g_lay.u, p = g_lay.pad, w = g_lay.W - 2 * p, on = tab_on(t), sel = t == row, sh = u * 3 / 2, sw = u * 4;
    Col c = tab_accent(t);
    char ch[24];
    if (t == TAB_SONG) snprintf(ch, sizeof ch, "DRIVES THE REST");
    else if (tab_part(t) < 0) snprintf(ch, sizeof ch, "8 TRACKS");
    else snprintf(ch, sizeof ch, "CH %d", tab_channel(t));
    rbox(p, y, w, h, 5, sel ? PANEL2 : PANEL);
    fill(p, y + 4, 5, h - 8, on ? c : LINE2);
    if (sel) frame(p, y, w, h, 2, ACCENT);
    ui_hot(R(p, y, w, h), HOT_SETROW, t, K_SWITCH);
    text(F_BOLD, S_LG, p + u, vcen(S_LG, y, h), on ? TEXT : FAINT, tab_name(t));
    text_fit(F_BOLD, S_SM, p + w * 0.30f, vcen(S_SM, y, h), w * 0.24f, tab_live(t) ? PLAYC : on ? DIM : FAINT, tab_state(t));
    text_fit(F_BOLD, S_MD, p + w * (ui_pointing() ? 0.52f : 0.56f), vcen(S_MD, y, h), w * 0.28f, on ? TEXT : FAINT, ch);
    if (ui_pointing() && tab_part(t) >= 0) arrows(p + w - sw - u, y, h, HOT_SETVAL, t);
    draw_switch(p + w - sw - u / 2, y + (h - sh) / 2, sw, sh, on, c);
    ui_hot(R(p + w - sw - u, y, sw + u, h), HOT_SETSW, t, 0);
}
static void list_row(int i, int y, int h)
{
    int u = g_lay.u, p = g_lay.pad, w = g_lay.W - 2 * p, sel = i == row, on, sw = u * 4, sh = u * 3 / 2, right = p + w - u / 2;
    char l[48], v[80];
    int k = row_get(i, l, v, &on);
    rbox(p, y, w, h, 5, sel ? PANEL2 : PANEL);
    if (sel) fill(p, y + 4, 4, h - 8, ACCENT);
    ui_hot(R(p, y, w, h), HOT_SETROW, i, k);
    if (k == K_SWITCH) {
        draw_switch(right - sw, y + (h - sh) / 2, sw, sh, on, ACCENT);
        ui_hot(R(right - sw - u / 2, y, sw + u, h), HOT_SETSW, i, 0);
        right -= sw + u;
    }
    if (ui_pointing()) {
        const char *do_[2];
        row_does(i, do_);
        for (int q = 1; q >= 0; q--) {
            if (!do_[q]) continue;
            int bw = (int)text_w(F_BOLD, S_SM, do_[q]) + u * 3 / 2, m = ui_touch() ? 3 : h / 5;
            Rect r = R(right - bw, y + m, bw, h - 2 * m);
            key_box(r, 0, 0);
            text_mid(S_SM, r, TEXT, do_[q]);
            ui_hot(R(r.x - 3, y, bw + 6, h), HOT_SETDO, i, q);
            right -= bw + u / 3;
        }
        if (k == K_VALUE || cat == SG_PARTS) right = arrows(right, y, h, HOT_SETVAL, i);
    }
    if (cat == SG_THEME)                                 /* each theme in its own colours */
        for (int t = TAB_SETTINGS - 1; t >= 0; t--) { right -= u * 5 / 4; rbox(right, y + h / 4, u, h / 2, 3, theme_accent(i, t)); }
    if (cat == SG_THEME) right -= u / 2;
    float lw = text_w(F_BOLD, S_MD, l), room = right - (p + u) - lw - u, vw = text_w(F_BOLD, S_MD, v);
    text_fit(F_BOLD, S_MD, p + u, vcen(S_MD, y, h), right - p - u, sel ? TEXT : mixc(TEXT, DIM, 0.3f), l);
    if (v[0] && room > u) {
        Col c = k == K_NONE ? DIM : sel ? ACCENT : DIM;
        if (vw <= room) text_r(F_BOLD, S_MD, right, vcen(S_MD, y, h), c, v);
        else text_fit(F_BOLD, S_SM, right - room, vcen(S_SM, y, h), room, c, v);
    }
}
void settings_draw(Rect b)
{
    int u = g_lay.u, p = g_lay.pad, W = g_lay.W, y = b.y + p, th = ui_touch() ? u * 5 / 2 : u * 2, tw = (W - 2 * p) / NSG, n = nrows(), h, rh, show;
    row = CLAMP(row, 0, n - 1);
    for (int i = 0; i < NSG; i++) {
        int x = p + i * tw, on = i == cat;
        rbox(x, y, tw - 2, th, 5, on ? PANEL2 : PANEL);
        if (on) fill(x, y + th - 3, tw - 2, 3, ACCENT);
        text_mid(S_SM, R(x, y, tw - 2, th), on ? TEXT : FAINT, CAT[i]);
        ui_hot(R(x, y, tw, th), HOT_SETTAB, i, 0);
    }
    y += th + p;
    h = b.y + b.h - p - y;
    if (cat == SG_TABS) {
        rh = (h - (n - 1) * p) / n;
        for (int i = 0; i < n; i++) tab_row(i, y + i * (rh + p), rh);
        return;
    }
    rh = ui_touch() ? u * 14 / 5 : u * 21 / 10;
    show = (h + p / 2) / (rh + p / 2);
    if (show > n) show = n;
    if (!free_ && row < top) top = row;
    if (!free_ && row >= top + show) top = row - show + 1;
    top = CLAMP(top, 0, n - show);
    for (int i = 0; i < show; i++) list_row(top + i, y + i * (rh + p / 2), rh);
    if (show < n) {                                      /* where in the list this is */
        int bh = show * (rh + p / 2);
        fill(W - p + 1, y, 3, bh, LINE);
        fill(W - p + 1, y + bh * top / n, 3, bh * show / n, ACCENT);
    }
}
