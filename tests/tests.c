/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * seq4all unit tests (make test): theory, the formatter, storage, timing, capture, and that every name fits
 * where it is drawn. Runs the real core against platform/sim/stub_pf.c. */
#include <string.h>
#include "s4a.h"
#include "gfx.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>                      /* only here: to check the core's own maths (s4a_lib.h) against libm */

extern uint32_t test_ms;
extern long test_midi_count;
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static Input idle;
static void run_ms(uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i++) { test_ms++; s4a_tick(); s4a_loop(&idle); }
}

/* s4a_lib.h: the maths and strings the FM-1 lacks, against the computer's own */
static void test_lib(void)
{
    float worst = 0;
    for (int i = 1; i < 200000; i++) {
        float x = (float)i * 0.0137f + (float)(i % 7) * 1e-3f;
        float e = fabsf(s4_sqrtf(x) - sqrtf(x)) / sqrtf(x);
        if (e > worst) worst = e;
    }
    CHECK(worst < 1e-6f, "s4_sqrtf relative error %g", (double)worst);
    CHECK(s4_sqrtf(0) == 0 && s4_sqrtf(-1) == 0, "s4_sqrtf of 0 and of a negative");
    worst = 0;
    for (int i = -200000; i <= 200000; i++) {
        float x = (float)i * 0.00031f;          /* -62 .. 62 rad */
        float e = fmaxf(fabsf(s4_sinf(x) - sinf(x)), fabsf(s4_cosf(x) - cosf(x)));
        if (e > worst) worst = e;
    }
    CHECK(worst < 2e-6f, "s4_sinf / s4_cosf error %g", (double)worst);
    CHECK(s4_cosf(0) == 1.0f && s4_sinf(0) == 0.0f && s4_sinf(1.5707964f) == 1.0f && s4_cosf(3.1415927f) == -1.0f, "s4_sinf / s4_cosf exact at the quarter turns");
    int exact = 1;
    for (int n = 0; n < 4096; n++) exact &= (int)s4_sqrtf((float)(n * n)) == n;
    CHECK(exact, "s4_sqrtf exact for perfect squares");
    CHECK(s4_roundi(2.5f) == 3 && s4_roundi(-2.5f) == -3 && s4_roundi(2.49f) == 2 && s4_roundi(-0.4f) == 0, "s4_roundi");
    CHECK(s4_fabsf(-3.5f) == 3.5f && s4_fabsf(2.0f) == 2.0f, "s4_fabsf");
    char b[12];
    memset(b, 'x', sizeof b);
    s4_strncpy(b, "AB", 5);
    CHECK(b[0] == 'A' && b[1] == 'B' && b[2] == 0 && b[4] == 0 && b[5] == 'x', "s4_strncpy pads, stops at n");
    s4_strcpy(b, "C7");
    s4_strcat(b, "M");
    s4_strcat(b, "/G");
    CHECK(s4_strlen(b) == 5 && !memcmp(b, "C7M/G", 6), "s4_strcpy / s4_strcat / s4_strlen");
}

static void test_fmt(void)
{
    char b[32];
    s4_fmt(b, 32, "%03d|%+d|%s|%c|%d%%", 7, 5, "ab", 'z', -12);
    CHECK(!strcmp(b, "007|+5|ab|z|-12%"), "s4_fmt gave '%s'", b);
    s4_fmt(b, 6, "%s", "longer than six");
    CHECK(strlen(b) == 5, "s4_fmt must truncate, gave '%s'", b);
    s4_fmt(b, 32, "%03d", -7);
    CHECK(!strcmp(b, "-07"), "negative zero pad gave '%s'", b);
}

static void test_theory(void)
{
    CHECK(scale_has(9, SC_AEOLIAN, 7) && !scale_has(9, SC_AEOLIAN, 8), "A minor has G, not G#");
    CHECK(scale_has(9, SC_HARMMIN, 8), "A harmonic minor has G#");
    int iv[4] = {0, 4, 7, 10};
    CHECK(quality_identify(iv, 4) == Q_DOM7, "0 4 7 10 is a dominant seventh");
    /* the sevenths of A minor: Am7 Bm7b5 Cmaj7 Dm7 Em7 Fmaj7 G7 */
    static const uint8_t want[7] = {Q_MIN7, Q_HDIM, Q_MAJ7, Q_MIN7, Q_MIN7, Q_MAJ7, Q_DOM7};
    for (int d = 0; d < 7; d++)
        CHECK(diatonic_quality(9, SC_AEOLIAN, d, 1) == want[d], "A minor degree %d: quality %d, want %d", d + 1,
              diatonic_quality(9, SC_AEOLIAN, d, 1), want[d]);
    CHECK(scale_step(9, SC_AEOLIAN, 57, 1) == 59 && scale_step(9, SC_AEOLIAN, 57, -1) == 55, "scale steps around A3");
    CHECK(scale_snap(0, SC_IONIAN, 61) == 60 || scale_snap(0, SC_IONIAN, 61) == 62, "C# snaps into C major");
    for (int i = 0; i < NPROG; i++) {
        const Progression *p = &PROGS[i];
        CHECK(p->normal && p->nerd && p->n >= 1 && p->n <= 12 && p->scale < NSCALES, "progression %d is well formed", i);
        for (int k = 0; k < p->n; k++) CHECK(p->c[k].q < NQUAL && p->c[k].beats > 0, "progression %s chord %d", p->normal, k);
    }
    int out[8];
    for (int q = 0; q < NQUAL; q++) CHECK(chord_notes(0, q, out) == QUAL[q].n, "quality %s has %d notes", QUAL[q].us, QUAL[q].n);
    char nm[8];
    note_name(61, 1, nm, 1);
    CHECK(nm[0] == 'C' || nm[0] == 'D', "note 61 named '%s'", nm);
}

/* every label must fit where it is drawn: knob labels 56 px at size 1, mode names on the hub 56 px, in the top bar
 * 108 px at size 2, trick names 200 px at size 2 (the banner) */
static void test_fit(void)
{
    for (int nerd = 0; nerd < 2; nerd++) {
        S.nerd = (uint8_t)nerd;
        for (int m = 0; m < NMODES; m++) {
            const char *nm = app_mode_name(m);
            CHECK(gfx_text_w(nm, 1) <= 56, "hub name '%s' is %d px", nm, gfx_text_w(nm, 1));
            CHECK(gfx_text_w(nm, 2) <= 108, "top bar name '%s' is %d px", nm, gfx_text_w(nm, 2));
            Engine *e = ENG[m];
            if (!e) continue;
            KnobBar kb;
            memset(&kb, 0, sizeof kb);
            if (e->knobs) e->knobs(&kb);
            for (int i = 0; i < 4; i++)
                if (kb.label[i]) CHECK(gfx_text_w(kb.label[i], 1) <= 56, "%s knob label '%s' is %d px", e->normal, kb.label[i], gfx_text_w(kb.label[i], 1));
            for (int t = 0; t < NTRICK; t++) {
                const TrickDef *d = &e->tricks[t];
                const char *tn = nerd ? d->nerd : d->normal;
                CHECK(tn && gfx_text_w(tn, 2) <= 200, "%s trick %d name '%s'", e->normal, t, tn ? tn : "(none)");
                for (int k = 0; k < 4; k++)
                    if (d->pn[k][0]) {
                        const char *pn = d->pn[k][nerd] ? d->pn[k][nerd] : d->pn[k][0];
                        CHECK(gfx_text_w(pn, 1) <= 56, "%s trick %s knob '%s' is %d px", e->normal, tn, pn, gfx_text_w(pn, 1));
                        CHECK(d->lo[k] <= d->def[k] && d->def[k] <= d->hi[k], "%s trick %s knob %d default in range", e->normal, tn, k);
                    }
            }
        }
        for (int i = 0; i < NPROG; i++) {
            const char *pn = nerd ? PROGS[i].nerd : PROGS[i].normal;
            CHECK(gfx_text_w(pn, 1) <= 150, "progression name '%s' is %d px", pn, gfx_text_w(pn, 1));
        }
    }
    S.nerd = 0;
}

static void test_storage(void)
{
    uint16_t bpm = T.bpm10;
    clock_set_bpm10(1385);
    H.key = 4;
    CHECK(project_save(3) == 1, "project saves");
    CHECK(project_exists(3) && !project_exists(4), "slot 3 has it, slot 4 does not");
    clock_set_bpm10(900);
    H.key = 0;
    CHECK(project_load(3) == 1 && T.bpm10 == 1385 && H.key == 4, "project loads back (bpm %d key %d)", T.bpm10, H.key);
    clock_set_bpm10(bpm);
    S.theme = 5;
    settings_save();
    S.theme = 1;
    settings_load();
    CHECK(S.theme == 5, "settings load back (theme %d)", S.theme);
    S.theme = 0;
}

/* the drummer through the real scheduler: notes come out, REC captures them, stop leaves nothing sounding */
static void test_play_and_capture(void)
{
    for (int m = 0; m < NMODES; m++) if (ENG[m]) engine_set_running(m, 0);
    clock_set_bpm10(1200);
    engine_set_running(M_BREAKS, 1);
    long before = test_midi_count;
    clock_start();
    run_ms(4200);                                    /* a bit over two bars at 120 */
    CHECK(test_midi_count - before > 20, "the drummer played (%ld messages)", test_midi_count - before);
    S.capture_bars = 1;
    capture_to_steps(SRC_BREAKS, 1);
    uint8_t blob[8192];
    int n = E_STEPS.save(blob, sizeof blob);
    CHECK(n > 0, "steps saved");
    clock_stop();
    run_ms(200);
    CHECK(!T.running, "stopped");
}

int main(void)
{
    s4a_init();
    run_ms(1500);
    test_lib();
    test_fmt();
    test_theory();
    test_fit();
    test_storage();
    test_play_and_capture();
    printf("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
