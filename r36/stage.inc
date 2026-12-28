/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * stage.inc: the engines' pictures, as daw4all's GEN tab draws them (its src/ui/gen.c). Included by engine_tab.c. */
static Col gen_col(int m) {
    switch (m) {
    case GM_STEPS: return INFO;
    case GM_PARTICLES: return TRACKC[3];
    case GM_HARMONY: return PURPLE;
    case GM_MELODY: return PINK;
    case GM_ALEATORIC: return WARN;
    case GM_BREAKBEAT: return RECC;
    default: return GREEN;
    }
}
/* two words side by side, centred as one, each in its own colour; smaller type if they are too wide */
static void text_pair(Rect r, Col ca, const char *a, Col cb, const char *b) {
    int size = S_MD;
    float gap = g_lay.u * 0.4f, wa = text_w(F_BOLD, size, a), wb = text_w(F_BOLD, size, b);
    if (wa + gap + wb > r.w - 6) {
        size = S_SM; gap = g_lay.u * 0.25f;
        wa = text_w(F_BOLD, size, a); wb = text_w(F_BOLD, size, b);
    }
    float x = r.x + (r.w - wa - gap - wb) / 2, y = vcen(size, r.y, r.h);
    if (x < r.x + 3) x = r.x + 3;
    text(F_BOLD, size, x, y, ca, a);
    text_fit(F_BOLD, size, x + wa + gap, y, r.x + r.w - 2 - (x + wa + gap), cb, b);
}
static void stage_title(Rect a, Col c, const char *l, const char *r) {
    int u = g_lay.u, y = a.y + u / 3;
    float lw = text_w(F_BOLD, S_MD, l), room = a.w - u;
    if (lw > room) lw = room;
    text_fit(F_BOLD, S_MD, a.x + u / 2, y, room, c, l);
    room -= lw + u;
    if (room < 2 * u) return;
    float w = text_w(F_SEMI, S_SM, r);
    if (w <= room) text_r(F_SEMI, S_SM, a.x + a.w - u / 2, y + 2, DIM, r);
    else text_fit(F_SEMI, S_SM, a.x + a.w - u / 2 - room, y + 2, room, DIM, r);
}
/* the settings that have no knob: boxes at the foot of the picture. Returns what is left above. */
static Rect stage_settings(const GenView *v, Rect a, Col c, int inside) {
    if (!v->nset) return a;
    int u = g_lay.u, h = u * 5 / 2, y = a.y + a.h - h - u / 3, cw = (a.w - u) / v->nset;
    for (int i = 0; i < v->nset; i++) {
        int x = a.x + u / 2 + i * cw, foc = inside && ES.box == i;
        rbox(x + 2, y, cw - 4, h, 5, foc ? PANEL2 : mixc(BG, LINE, 0.6f));
        if (foc) frame(x + 2, y, cw - 4, h, 2, ACCENT);
        int in = ui_pointing() ? u : u / 2;             /* room for the arrows of the mouse and the fingers */
        int size = text_w(F_BOLD, S_MD, v->set_value[i]) <= cw - 2 * in ? S_MD : S_SM, up = u < 20 ? u / 5 : 4, low = u < 20 ? u * 3 / 10 : 6;
        if (text_h(S_SM) + text_h(size) + up + low > h) { up = 0; low = 1; size = S_SM; }        /* a very small screen: both words, not one on the other */
        text_fit(F_SEMI, S_SM, x + in, y + up, cw - 2 * in, DIM, v->set_label[i]);
        text_fit(F_BOLD, size, x + in, y + h - text_h(size) - low, cw - 2 * in, foc ? TEXT : c, v->set_value[i]);
    }
    a.h -= h + u / 3;
    return a;
}

/* Where things stand in a picture. The drawing and the places that can be pressed (marks) both ask here. What does not
 * divide evenly is shared between the two sides, so that the picture stays in the middle. */
typedef struct { int x, gx, top, lw, rh, cw; } StepGrid;
static StepGrid step_grid(Rect a) {
    int u = g_lay.u, lw = u * 7 / 2, gw = a.w - lw - u / 2, gh = a.h - u * 5 / 2;
    StepGrid g = { a.x + gw % 16 / 2, 0, a.y + u * 2 + gh % 8 / 2, lw, gh / 8, gw / 16 };
    g.gx = g.x + lw;
    return g;
}
/* place i of n in rows of `cols`: a last row that is not full stands in the middle */
static int row_x(Rect a, int i, int n, int cols, int cw) {
    int in_row = i / cols == (n - 1) / cols ? n - (n - 1) / cols * cols : cols;
    return a.x + (a.w - in_row * cw) / 2 + i % cols * cw;
}
static Rect chord_card(Rect a, int i, int np) {
    int u = g_lay.u, cols = np > 5 ? (np + 1) / 2 : np ? np : 1, rows = np > 5 ? 2 : 1;
    int card = rows == 2 ? u * 9 / 5 : u * 9 / 4, cw = (a.w - u) / cols;
    return (Rect){ row_x(a, i, np, cols, cw) + 2, a.y + a.h - card * rows - u / 2 + i / cols * card, cw - 4, card - 3 };
}

/* STEP SEQUENCER: eight tracks of steps. Outside, each row follows its own playhead; inside, all
 * rows show the 16 steps around the cursor. */
static void stage_steps(const GenView *g, Rect a, Col c, int inside) {
    const S4ASeqView *v = &g->e.seq;
    const StepGrid sg = step_grid(a);
    int u = g_lay.u, lw = sg.lw, gx = sg.gx, top = sg.top, rh = sg.rh, cw = sg.cw;
    char s[32];
    int from = inside ? ES.step / 16 * 16 : 0;
    if (inside) snprintf(s, sizeof s, "STEPS %d-%d", from + 1, from + 16);
    else snprintf(s, sizeof s, "%d TRACKS", S4AV_TRACKS);
    stage_title(a, c, s, g->info);
    for (int i = 0; i < S4AV_TRACKS; i++) {
        int y = top + i * rh, bh = rh - 8, sel = i == (inside ? ES.trk : v->sel), mute = v->tr[i].mute;
        int len = v->tr[i].len ? v->tr[i].len : 16, pos = v->play_live[i] ? v->play_pos[i] : -1;
        int first = inside ? from : pos >= 16 ? pos / 16 * 16 : 0;
        if (sel) rbox(a.x + 3, y, a.w - 6, rh - 2, 4, alpha(c, 45));
        text_fit(F_BOLD, S_SM, sg.x + u / 2, vcen(S_SM, y, rh - 2), lw - u / 2 - 2, mute ? FAINT : sel ? TEXT : DIM, g->name[i]);
        if (mute) fill(sg.x + u / 2, y + rh / 2 - 1, lw - u, 1, FAINT);
        Col on = v->tr[i].type ? c : TRACKC[(i + 1) % 8];
        if (mute) on = mixc(BG, on, 0.35f);
        for (int k = 0; k < 16; k++) {
            int st = first + k, x = gx + k * cw, now = pos == st;
            if (st >= len || st >= S4AV_STEPS) { fill(x + cw / 2 - 1, y + rh / 2 - 2, 2, 2, LINE); continue; }
            rbox(x + 1, y + 3, cw - 3, bh, 3, now ? alpha(TEXT, 90) : k / 4 % 2 ? LINE : mixc(BG, LINE, 0.65f));
            if (v->st[i][st].on) {
                int h = bh * (30 + v->st[i][st].vel * 70 / 127) / 100;
                rbox(x + 1, y + 3 + bh - h, cw - 3, h, 3, now && !mute ? TEXT : on);
            }
            if (inside && sel && st == ES.step) frame(x - 1, y + 1, cw + 1, bh + 4, 2, ACCENT);
        }
    }
}

/* PARTICLES: the physics box itself; its floor is the scale, one key per note */
static void stage_particles(const GenView *g, Rect a, Col c) {
    static const int RADIUS[] = { 9, 6, 3, 7, 5, 5 };
    const S4APartView *v = &g->e.part;
    int u = g_lay.u, top = a.y + u * 2, kh = u;
    stage_title(a, c, g->title, g->info);
    Rect b = { a.x + u / 2, top, a.w - u, a.y + a.h - top - kh - u / 2 };
    for (int i = 0; i < 12; i++) fill(b.x, b.y + b.h * i / 12, b.w, b.h * (i + 1) / 12 - b.h * i / 12, mixc(BG, c, 0.03f + 0.012f * i));
    float sx = b.w / (g->box[2] - g->box[0]), sy = b.h / (g->box[3] - g->box[1]), sr = sx < sy ? sx : sy;
    if (sr > 2.6f) sr = 2.6f;
    if (v->world == 1 || shell_trick_on(M_BUBBLES, 4))
        for (int i = 0; i < v->pegs_n; i++) disc(b.x + (v->pegs[i][0] - g->box[0]) * sx, b.y + (v->pegs[i][1] - g->box[1]) * sy, 4, mixc(c, TEXT, 0.4f));
    int nk = g->scale_n * (v->octaves ? v->octaves : 1);
    for (int k = 0; k < nk; k++) {
        int x = b.x + b.w * k / nk, w = b.w * (k + 1) / nk - b.w * k / nk - 2, hit = 0;
        for (int i = 0; i < v->n; i++) {
            float px = b.x + (v->pt[i].x - g->box[0]) * sx, py = b.y + (v->pt[i].y - g->box[1]) * sy;
            if (v->pt[i].alive && v->pt[i].flash && py > b.y + b.h * 0.8f && px >= x && px < x + w + 2) hit = 1;
        }
        rbox(x, b.y + b.h + 3, w, kh, 3, hit ? TEXT : k % g->scale_n == 0 ? c : mixc(BG, c, 0.35f));
    }
    for (int i = 0; i < v->n; i++) {
        const S4APtView *p = &v->pt[i];
        if (!p->alive) continue;
        float x = b.x + (p->x - g->box[0]) * sx, y = b.y + (p->y - g->box[1]) * sy, r = RADIUS[p->type % 6] * sr;
        Col pc = TRACKC[i % 8];
        for (int k = 5; k > 0; k--) {              /* where it came from */
            float tx = x - p->vx * sx * 0.022f * k, ty = y - p->vy * sy * 0.022f * k;
            if (tx > b.x && tx < b.x + b.w && ty > b.y && ty < b.y + b.h) disc(tx, ty, r * (1 - k * 0.13f), alpha(pc, 75 - k * 11));
        }
        if (p->flash) { ring(x, y, r + 12, 3, alpha(TEXT, 170)); disc(x, y, r + 6, alpha(TEXT, 80)); }
        disc(x, y, r, pc);
        disc(x - r * 0.3f, y - r * 0.35f, r * 0.28f, alpha(TEXT, 190));
    }
}

/* HARMONY: the sounding chord as a shape on the circle of fifths, and the progression under it */
static void stage_harmony(const GenView *g, Rect a, Col c) {
    const S4AMoodsView *v = &g->e.moods;
    int u = g_lay.u, np = v->nprog > 16 ? 16 : v->nprog, cards_y = chord_card(a, 0, np).y;
    stage_title(a, c, g->title, g->info);
    Rect w = { a.x, a.y + u * 2, a.w, cards_y - a.y - u * 5 / 2 };
    float r = (w.h < w.w ? w.h : w.w) * 0.5f - u;
    float cx = w.x + w.w / 2.f, cy = w.y + w.h / 2.f, px[12], py[12];
    int n = 0, on[12] = { 0 };
    for (int i = 0; i < v->ntones && v->has_chord; i++) on[v->tones[i] % 12] = 1;
    ring(cx, cy, r, 2, LINE2);
    for (int f = 0; f < 12; f++)
        if (on[f * 7 % 12]) { px[n] = cx + sinf(f * 6.2831853f / 12) * r; py[n++] = cy - cosf(f * 6.2831853f / 12) * r; }
    for (int i = 1; i + 1 < n; i++) tri(px[0], py[0], px[i], py[i], px[i + 1], py[i + 1], alpha(c, 70));
    for (int i = 0; i < n; i++) thick(px[i], py[i], px[(i + 1) % n], py[(i + 1) % n], 3, c);
    for (int f = 0; f < 12; f++) {
        int pc = f * 7 % 12;
        float x = cx + sinf(f * 6.2831853f / 12) * r, y = cy - cosf(f * 6.2831853f / 12) * r, d = u * (on[pc] ? 0.85f : 0.62f);
        if (v->has_chord && pc == v->root) disc(x, y, d + 4, TEXT);
        disc(x, y, d, on[pc] ? c : PANEL2);
        text_c(F_BOLD, S_SM, x, y - text_h(S_SM) / 2.f - 1, on[pc] ? BG : DIM, g->name[16 + pc]);
    }
    const char *sym = v->has_chord ? v->symbol : "--";
    int in = (int)((r - u) * 1.7f), size = text_w(F_BOLD, S_XL, sym) <= in ? S_XL : S_MD;
    float tw = text_w(F_BOLD, size, sym), rw = text_w(F_BOLD, S_MD, v->roman), pw = (tw > rw ? tw : rw) + u * 0.8f, py0 = cy - text_h(size) * 0.8f - u * 0.2f;
    if (n) rbox((int)(cx - pw / 2), (int)py0, (int)pw, (int)(cy + u * 0.8f + text_h(S_MD) - py0), u / 4, alpha(PANEL, 215));       /* the shape's edges run right through here */
    text_c(F_BOLD, size, cx, cy - text_h(size) * 0.8f, TEXT, sym);
    text_c(F_BOLD, S_MD, cx, cy + u * 0.6f, c, v->roman);
    for (int i = 0; i < np; i++) {
        int now = i == v->ci;
        Rect k = chord_card(a, i, np);
        rbox(k.x, k.y, k.w, k.h, 5, now ? c : LINE);
        text_pair(k, now ? BG : c, g->degree[i], TEXT, g->name[i]);
    }
}

/* MELODY: the phrase as one line, time to the right and scale degree up; ringed notes are cadences */
static void stage_melody(const GenView *g, Rect a, Col c) {
    const S4ATunesView *v = &g->e.tunes;
    int u = g_lay.u, x0 = a.x + u, w = a.w - u * 2, y0 = a.y + u * 5 / 2, h = a.y + a.h - y0 - u * 3 / 2, bar = 4 * 96, lo = 99, hi = -99;
    stage_title(a, c, g->title, g->info);
    if (!v->len || !v->n) { text_c(F_SEMI, S_SM, a.x + a.w / 2.f, a.y + a.h / 2.f, DIM, "START writes a phrase"); return; }
    for (int i = 0; i < v->n; i++) { if (v->phr[i].deg < lo) lo = v->phr[i].deg; if (v->phr[i].deg > hi) hi = v->phr[i].deg; }
    if (hi - lo < 4) { hi += 2; lo -= 2; }
    float kx = (float)w / v->len, ky = (float)h / (hi - lo);
    int now = T.running ? v->play % v->len : -1;
    for (int d = lo; d <= hi; d++) hline(x0, (int)(y0 + (hi - d) * ky), w, d == 0 ? LINE2 : mixc(BG, LINE, 0.7f));
    for (int b = 0; b * bar <= v->len; b++) {
        vline((int)(x0 + b * bar * kx), y0 - u / 2, h + u, LINE2);
        if (b * bar == v->len) break;
        char s[8];
        snprintf(s, sizeof s, "%d", b + 1);
        text(F_SEMI, S_SM, x0 + b * bar * kx + 4, a.y + a.h - text_h(S_SM) - 6, DIM, s);
    }
    for (int i = 1; i < v->n; i++) {
        const S4ANoteView *p = &v->phr[i - 1], *q = &v->phr[i];
        float ax = x0 + p->at * kx, ay = y0 + (hi - p->deg) * ky, bx = x0 + q->at * kx, by = y0 + (hi - q->deg) * ky, ox = ax, oy = ay;
        for (int k = 1; k <= 8; k++) {
            float t = k / 8.f, nx = ax + (bx - ax) * t, ny = ay + (by - ay) * t * t * (3 - 2 * t);
            thick(ox, oy, nx, ny, 3, q->at <= now ? c : mixc(BG, c, 0.4f));
            ox = nx; oy = ny;
        }
    }
    if (now >= 0) fill((int)(x0 + now * kx) - 1, y0 - u / 2, 2, h + u, TEXT);
    for (int i = 0; i < v->n; i++) {
        const S4ANoteView *p = &v->phr[i];
        float x = x0 + p->at * kx, y = y0 + (hi - p->deg) * ky, r = 4 + p->vel * 5 / 127.f;
        int on = now >= p->at && now < p->at + p->len;
        if (on) disc(x, y, r + 8, alpha(TEXT, 110));
        disc(x, y, r, on ? TEXT : p->at <= now ? c : mixc(BG, c, 0.55f));
        if (p->flags & 6) ring(x, y, r + 5, 2, WARN);
    }
}

/* ALEATORIC: one die per step: dots = velocity, its note under it, an empty face = a rest */
static void die_dots(float x, float y, float d, int dots) {
    float q = d * 0.26f, r = d * 0.085f, mx = x + d / 2, my = y + d / 2;
    if (dots & 1) disc(mx, my, r, BG);
    if (dots > 1) { disc(mx - q, my - q, r, BG); disc(mx + q, my + q, r, BG); }
    if (dots > 3) { disc(mx + q, my - q, r, BG); disc(mx - q, my + q, r, BG); }
    if (dots == 6) { disc(mx - q, my, r, BG); disc(mx + q, my, r, BG); }
}
static void stage_aleatoric(const GenView *g, Rect a, Col c) {
    const S4ADiceView *v = &g->e.dice;
    int u = g_lay.u, n = v->n > 32 ? 32 : v->n, th = text_h(S_SM), top = a.y + u * 2, bh = u * 3 / 2, gh = a.y + a.h - top - bh - u / 2;
    int cols = 4, best = 0, playing = T.running;
    for (int k = 4; k <= 16; k += 2) {             /* the grid with the largest dice */
        int rows = (n + k - 1) / k, cw = (a.w - u) / k - 8, ch = gh / (rows ? rows : 1) - th - 8, d = cw < ch ? cw : ch;
        if (d > best) { best = d; cols = k; }
    }
    int rows = (n + cols - 1) / cols, cw = (a.w - u) / cols, ch = gh / (rows ? rows : 1), d = best < u * 4 ? best : u * 4;
    stage_title(a, c, g->title, g->info);
    for (int i = 0; i < n; i++) {
        int cx = row_x(a, i, n, cols, cw) + cw / 2, x = cx - d / 2, y = top + i / cols * ch + (ch - d - th - 2) / 2, now = playing && i == v->pos;
        if (now) rbox(x - 4, y - 4, d + 8, d + 8, 8, TEXT);
        if (!v->on[i]) { rbox(x, y, d, d, 6, now ? PANEL2 : mixc(BG, LINE, 0.6f)); continue; }
        rbox(x, y, d, d, 6, now ? c : mixc(BG, c, 0.30f + 0.5f * v->vel[i] / 127.f));
        die_dots(x, y, d, 1 + v->vel[i] * 5 / 127);
        text_c(F_BOLD, S_SM, cx, y + d + 3, now ? TEXT : DIM, g->name[i]);
    }
    int by = a.y + a.h - bh, bx = a.x + u / 2 + (int)text_w(F_BOLD, S_SM, "RANDOM") + u / 2;
    int bw = a.x + a.w - u - (int)text_w(F_BOLD, S_SM, "LOCKED") - bx;
    text(F_BOLD, S_SM, a.x + u / 2, by, DIM, "RANDOM");
    text_r(F_BOLD, S_SM, a.x + a.w - u / 2, by, DIM, "LOCKED");
    fill(bx, by + th / 2, bw, 4, LINE);
    fill(bx, by + th / 2, bw * v->lock / 100, 4, c);
    disc(bx + bw * v->lock / 100.f, by + th / 2.f + 2, 7, c);
}

/* BREAKBEAT: one turn is one bar of 16 steps, each ring one drum of the break, kick outside */
static void stage_breakbeat(const GenView *g, Rect a, Col c) {
    static const char *DRUM[] = { "KICK", "SNARE", "GHOST", "HATS", "RIDE", "PERC" };
    const S4ABreaksView *v = &g->e.brk;
    const Col dc[6] = { c, TRACKC[2], alpha(TRACKC[2], 130), TRACKC[7], TRACKC[1], TRACKC[3] };
    int u = g_lay.u, use[6], nu = 0, cur = T.running ? v->cur16 : -1, bar = cur >= 0 ? cur / 16 : 0;
    stage_title(a, c, g->title, g->info);
    for (int l = 0; l < 6; l++) {
        int any = 0;
        for (int i = 0; i < v->n16 && i < 64; i++) any |= v->hits[l][i];
        if (any) use[nu++] = l;
    }
    if (!nu) return;
    float iw[6], widest = 0;                       /* the names stand under the ring, in as few rows as they need */
    for (int j = 0; j < nu; j++) { iw[j] = u * 3 / 2 + text_w(F_BOLD, S_SM, DRUM[use[j]]); if (iw[j] > widest) widest = iw[j]; }
    int per = CLAMP((int)(a.w / (widest + u)), 1, nu), lrows = (nu + per - 1) / per, lh = u * 3 / 2, area = a.h - u * 5 / 2 - lrows * lh;
    per = (nu + lrows - 1) / lrows;
    float r0 = (a.w - u < area ? a.w - u : area) * 0.5f, cx = a.x + a.w / 2.f;
    float cy = a.y + u * 2 + area / 2.f, hub = r0 * 0.27f, band = (r0 - hub - 6) / nu, da = 6.2831853f / 16;
    ring_x = cx; ring_y = cy; ring_r = r0;
    disc(cx, cy, r0, mixc(BG, LINE, 0.45f));
    if (cur >= 0) arc(cx, cy, r0, r0 - hub, cur % 16 * da - da / 2, cur % 16 * da + da / 2, alpha(TEXT, 60));
    for (int q = 0; q < 4; q++) {
        float an = q * 1.5707963f - da / 2;
        thick(cx + sinf(an) * hub, cy - cosf(an) * hub, cx + sinf(an) * r0, cy - cosf(an) * r0, 2, LINE2);
    }
    for (int j = 0; j < nu; j++)
        for (int i = 0; i < 16; i++) {
            if (!v->hits[use[j]][(bar * 16 + i) % 64]) continue;
            arc(cx, cy, r0 - 4 - j * band, band - 5, i * da - da * 0.41f, i * da + da * 0.41f, cur >= 0 && i == cur % 16 ? TEXT : dc[use[j]]);
        }
    disc(cx, cy, hub, c);
    char s[16];
    snprintf(s, sizeof s, "BAR %d/%d", bar + 1, v->n16 / 16);
    text_mid(S_SM, (Rect){ (int)(cx - hub), (int)(cy - u / 2), (int)(hub * 2), u }, BG, s);
    float x = 0;
    for (int j = 0; j < nu; j++) {
        if (j % per == 0) {                        /* every row in the middle, by the width of its own words */
            float row = -u;
            for (int k = j; k < nu && k < j + per; k++) row += iw[k] + u;
            x = cx - row / 2;
        }
        int y = a.y + a.h - lrows * lh - u / 4 + j / per * lh, hit = cur >= 0 && v->hits[use[j]][cur % 64];
        rbox((int)x, y, u, u, 4, hit ? TEXT : dc[use[j]]);
        text(F_BOLD, S_SM, x + u * 3 / 2, vcen(S_SM, y, u), hit ? TEXT : DIM, DRUM[use[j]]);
        x += iw[j] + u;
    }
}

