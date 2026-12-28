/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (C) 2026 Kim Schultz
 * config: the port's own settings (not the engine's): which button does what on PERFORM, what MIDI note or CC does
 * what, and where MIDI comes in and goes out. One text file beside the engine's store; deleting it gives the
 * defaults back. */
#include "r36.h"

#define CFG_MAGIC 0x53345236u
PortCfg CFG;

static const char *const PA_NAME[NPA] = {
    "NOTHING", "PAD 1", "PAD 2", "PAD 3", "PAD 4", "PAD 5", "PAD 6", "PAD 7", "PAD 8",
    "CHORD (HOLD)", "BASS (HOLD)", "LATCH", "PANIC", "PLAY / STOP", "OCTAVE -", "OCTAVE +", "NEXT TAB", "PREV TAB"};
const char *pa_name(int a) { return a >= 0 && a < NPA ? PA_NAME[a] : "?"; }

void cfg_defaults(void)
{
    memset(&CFG, 0, sizeof CFG);
    CFG.magic = CFG_MAGIC;
    CFG.version = 3;
    CFG.tab = TAB_PERFORM;
    CFG.key = 9;                 /* A, as the engine starts */
    CFG.scale = SC_AEOLIAN;
    CFG.octave = 4;
    CFG.theme = 0;
    for (int i = 0; i < NTABS; i++) CFG.tab_oct[i] = 0;
    CFG.colour = 1;
    CFG.velocity = 100;
    CFG.latch = 0;
    for (int p = 0; p < NPB; p++) CFG.perf_map[p] = PA_NONE;
    CFG.perf_map[PB_A] = PA_PAD1;
    CFG.perf_map[PB_B] = PA_PAD2;
    CFG.perf_map[PB_X] = PA_PAD3;
    CFG.perf_map[PB_Y] = PA_PAD4;
    CFG.perf_map[PB_UP] = PA_PAD5;
    CFG.perf_map[PB_LEFT] = PA_PAD6;
    CFG.perf_map[PB_RIGHT] = PA_PAD7;
    CFG.perf_map[PB_DOWN] = PA_PAD8;
    CFG.perf_map[PB_L2] = PA_CHORD;
    CFG.perf_map[PB_R2] = PA_BASS;
    CFG.perf_map[PB_L3] = PA_LATCH;
    CFG.perf_map[PB_R3] = PA_PANIC;
    CFG.perf_map[PB_START] = PA_PLAY;
    CFG.perf_map[PB_SELECT] = PA_LATCH;
    CFG.n_midi = 8;
    for (int i = 0; i < 8; i++) {
        CFG.midi[i].type = 0;
        CFG.midi[i].ch = 255;
        CFG.midi[i].num = (uint8_t)(36 + i);
        CFG.midi[i].act = (uint8_t)(PA_PAD1 + i);
    }
    CFG.midi_in_on = 1;
    CFG.midi_in_ch = 255;
    CFG.midi_out_sel = 255;
    CFG.midi_in_sel = 255;
    for (int i = 0; i < NTABS; i++) CFG.tab_on[i] = 1;
    CFG.cc_stick[0] = 1;         /* left X: mod wheel */
    CFG.cc_stick[1] = 74;        /* left Y: cutoff */
    CFG.cc_stick[2] = 71;        /* right X: resonance */
    CFG.cc_stick[3] = 11;        /* right Y: expression */
    CFG.arp_on = 0;
    CFG.arp_rate = 2;
    CFG.ui_scale = 0;
    CFG.n_song = 4;
    CFG.song_loop = 1;
    CFG.song[0] = (SongBlock){SECT_INTRO, 2, 0, 0};
    CFG.song[1] = (SongBlock){SECT_VERSE, 4, 0, 0};
    CFG.song[2] = (SongBlock){SECT_CHORUS, 4, 0, 0};
    CFG.song[3] = (SongBlock){SECT_OUTRO, 2, 0, 0};
}
int cfg_action(int p) { return p >= 0 && p < NPB ? CFG.perf_map[p] : PA_NONE; }
void cfg_reset_perf_map(void)
{
    for (int p = 0; p < NPB; p++) CFG.perf_map[p] = PA_NONE;
    CFG.perf_map[PB_A] = PA_PAD1; CFG.perf_map[PB_B] = PA_PAD2;
    CFG.perf_map[PB_X] = PA_PAD3; CFG.perf_map[PB_Y] = PA_PAD4;
    CFG.perf_map[PB_UP] = PA_PAD5; CFG.perf_map[PB_LEFT] = PA_PAD6;
    CFG.perf_map[PB_RIGHT] = PA_PAD7; CFG.perf_map[PB_DOWN] = PA_PAD8;
    CFG.perf_map[PB_L2] = PA_CHORD; CFG.perf_map[PB_R2] = PA_BASS;
    CFG.perf_map[PB_L3] = PA_LATCH; CFG.perf_map[PB_R3] = PA_PANIC;
    CFG.perf_map[PB_START] = PA_PLAY; CFG.perf_map[PB_SELECT] = PA_LATCH;
    cfg_save();
}
void cfg_set_action(int p, int a)
{
    if (p < 0 || p >= NPB) return;
    CFG.perf_map[p] = (uint8_t)(a < 0 || a >= NPA ? PA_NONE : a);
    cfg_save();
}
static const char *const PB_NAME[NPB] = {"A", "B", "X", "Y", "UP", "DOWN", "LEFT", "RIGHT", "L1", "R1", "L2", "R2",
                                         "L3", "R3", "START", "SELECT"};
static void cfg_migrate(void);
static int pb_by_name(const char *s)
{
    for (int i = 0; i < NPB; i++)
        if (!strcasecmp(s, PB_NAME[i])) return i;
    return -1;
}
void cfg_load(void)
{
    char path[1200], line[256];
    FILE *f;
    cfg_defaults();
    CFG.version = 0;                 /* so an old file can migrate */
    snprintf(path, sizeof path, "%s/port.conf", R36_DATA);
    f = fopen(path, "r");
    if (!f) { cfg_migrate(); return; }
    while (fgets(line, sizeof line, f)) {
        char k[40] = "", v[200] = "";
        if (line[0] == '#' || sscanf(line, "%39[^=]=%199[^\n]", k, v) != 2) continue;
        if (!strcasecmp(k, "version")) CFG.version = (uint32_t)atoi(v);
        else if (!strcasecmp(k, "tab")) CFG.tab = (uint8_t)CLAMP(atoi(v), 0, 15);
        else if (!strcasecmp(k, "key")) CFG.key = (uint8_t)(atoi(v) % 12 + 12) % 12;
        else if (!strcasecmp(k, "scale")) CFG.scale = (uint8_t)(atoi(v) % NSCALES + NSCALES) % NSCALES;
        else if (!strcasecmp(k, "octave")) CFG.octave = (uint8_t)CLAMP(atoi(v), 1, 7);
        else if (!strcasecmp(k, "colour")) CFG.colour = (uint8_t)CLAMP(atoi(v), 0, 3);
        else if (!strcasecmp(k, "velocity")) CFG.velocity = (uint8_t)CLAMP(atoi(v), 1, 127);
        else if (!strcasecmp(k, "latch")) CFG.latch = (uint8_t)!strcasecmp(v, "1") || !strcasecmp(v, "ON");
        else if (!strcasecmp(k, "midi_in")) CFG.midi_in_on = (uint8_t)!strcasecmp(v, "1");
        else if (!strcasecmp(k, "theme")) CFG.theme = (uint8_t)CLAMP(atoi(v), 0, theme_count() - 1);
        else if (!strncasecmp(k, "tab_oct.", 8)) {
            int i = atoi(k + 8);
            if (i >= 0 && i < NTABS) CFG.tab_oct[i] = (int8_t)CLAMP(atoi(v), -3, 3);
        }
        else if (!strncasecmp(k, "tab_on.", 7)) {
            int i = atoi(k + 7);
            if (i >= 0 && i < NTABS) CFG.tab_on[i] = (uint8_t)!strcasecmp(v, "1");
        }
        else if (!strcasecmp(k, "midi_out_sel")) CFG.midi_out_sel = (uint8_t)CLAMP(atoi(v), 0, 255);
        else if (!strcasecmp(k, "midi_in_sel")) CFG.midi_in_sel = (uint8_t)CLAMP(atoi(v), 0, 255);
        else if (!strcasecmp(k, "midi_in_ch")) CFG.midi_in_ch = (uint8_t)(atoi(v) == 0 ? 255 : CLAMP(atoi(v), 1, 16) - 1);
        else if (!strcasecmp(k, "arp")) CFG.arp_on = (uint8_t)atoi(v);
        else if (!strcasecmp(k, "arp_rate")) CFG.arp_rate = (uint8_t)CLAMP(atoi(v), 0, 5);
        else if (!strncasecmp(k, "map.", 4)) {
            int p = pb_by_name(k + 4);
            if (p >= 0) {
                int found = -1;
                for (int a = 0; a < NPA; a++)
                    if (!strcasecmp(v, pa_name(a))) found = a;
                CFG.perf_map[p] = (uint8_t)(found >= 0 ? found : PA_NONE);
            }
        } else if (!strncasecmp(k, "cc.", 3)) {
            int i = atoi(k + 3);
            if (i >= 0 && i < 4) CFG.cc_stick[i] = (uint8_t)CLAMP(atoi(v), 0, 127);
        } else if (!strcasecmp(k, "midi_map")) {
            int n = 0;
            CFG.n_midi = 0;
            for (char *tok = strtok(v, " ;"); tok && n < NMREC; tok = strtok(NULL, " ;")) {
                int ch, num, act;
                char ty[8] = "";
                if (sscanf(tok, "%7[^:]:%d:%d:%d", ty, &ch, &num, &act) == 4 && act >= 0 && act < NPA) {
                    CFG.midi[n].type = (uint8_t)(!strcasecmp(ty, "cc") ? 1 : 0);
                    CFG.midi[n].ch = (uint8_t)(ch <= 0 || ch > 16 ? 255 : ch - 1);
                    CFG.midi[n].num = (uint8_t)CLAMP(num, 0, 127);
                    CFG.midi[n].act = (uint8_t)act;
                    n++;
                }
            }
            CFG.n_midi = (uint8_t)n;
        } else if (!strcasecmp(k, "nsong")) {
            CFG.n_song = (uint8_t)CLAMP(atoi(v), 1, NSONGBLK);
        } else if (!strcasecmp(k, "song_loop")) {
            CFG.song_loop = (uint8_t)!strcasecmp(v, "1");
        } else if (!strncasecmp(k, "song.", 5)) {
            int i = atoi(k + 5);
            if (i >= 0 && i < NSONGBLK) {
                int ty = 0, bars = 2, tabs = 0, en = 0;
                if (sscanf(v, "%d,%d,%d,%d", &ty, &bars, &tabs, &en) >= 2) {
                    CFG.song[i].type = (uint8_t)CLAMP(ty, 0, NSECT - 1);
                    CFG.song[i].bars = (uint8_t)CLAMP(bars, 1, 32);
                    CFG.song[i].tabs = (uint8_t)tabs;
                    CFG.song[i].energy = (uint8_t)CLAMP(en, 0, 150);
                }
            }
        }
    }
    fclose(f);
    cfg_migrate();
    if (CFG.key >= 12) CFG.key = 9;
}
static void cfg_migrate(void)
{
    if (CFG.version < 2) {
        /* v1 had PERFORM STEPS BUBBLES MOODS TUNES SONG DICE DRUMMER SETTINGS; v2 drops DRUMMER and puts SONG second */
        static const uint8_t MAP[9] = {0, 2, 3, 4, 5, 1, 6, 0, 7};
        CFG.tab = CFG.tab < 9 ? MAP[CFG.tab] : TAB_PERFORM;
        for (int i = 0; i < NTABS; i++) CFG.tab_on[i] = 1;
        CFG.version = 2;
    }
    if (CFG.version < 3) {
        /* v3 puts BREAKBEAT before SETTINGS, and daw4all's eight themes before the old five (CLASSIC becomes DAW DARK) */
        if (CFG.tab == 7) CFG.tab = TAB_SETTINGS;
        CFG.tab_on[TAB_BREAKS] = CFG.tab_on[TAB_SETTINGS] = 1;
        CFG.tab_oct[TAB_BREAKS] = 0;
        if (CFG.theme > 0 && CFG.theme < 5) CFG.theme = (uint8_t)(CFG.theme + 8);
        CFG.tab_oct[TAB_BUBBLES] = 0;      /* it was hardly heard before 0.12: +3 is now three octaves up */
        CFG.version = 3;
    }
    if (CFG.tab >= NTABS) CFG.tab = TAB_PERFORM;
    if (CFG.n_song < 1 || CFG.n_song > NSONGBLK) CFG.n_song = 1;
    for (int i = 0; i < CFG.n_song; i++) {
        if (CFG.song[i].type >= NSECT) CFG.song[i].type = SECT_CHORUS;
        if (CFG.song[i].bars < 1) CFG.song[i].bars = 1;
        if (CFG.song[i].bars > 32) CFG.song[i].bars = 32;
        if (CFG.song[i].energy < 25) CFG.song[i].energy = 0;   /* form_init fills the type's default */
    }
}
static uint32_t save_at;
void cfg_save(void) { save_at = r36_ms() | 1u; }
static void cfg_write(void);
void cfg_flush(int now)
{
    if (!now && (!save_at || (int32_t)(r36_ms() - save_at) < 250)) return;
    save_at = 0;
    cfg_write();
}
static void cfg_write(void)
{
    char path[1200], tmp[1210];
    FILE *f;
    snprintf(path, sizeof path, "%s/port.conf", R36_DATA);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    f = fopen(tmp, "w");
    if (!f) { r36_log("cannot write %s", path); return; }
    fprintf(f, "# seq4all R36: written by SETTINGS > BUTTONS / MIDI (delete for the defaults)\nversion=3\n");
    fprintf(f, "tab=%d\nkey=%d\nscale=%d\noctave=%d\ncolour=%d\nvelocity=%d\nlatch=%d\ntheme=%d\n", CFG.tab, CFG.key, CFG.scale,
            CFG.octave, CFG.colour, CFG.velocity, CFG.latch, CFG.theme);
    for (int i = 0; i < NTABS; i++)
        if (CFG.tab_oct[i]) fprintf(f, "tab_oct.%d=%d\n", i, CFG.tab_oct[i]);
    fprintf(f, "midi_in=%d\nmidi_in_ch=%d\nmidi_out_sel=%d\nmidi_in_sel=%d\narp=%d\narp_rate=%d\n", CFG.midi_in_on, CFG.midi_in_ch == 255 ? 0 : CFG.midi_in_ch + 1, CFG.midi_out_sel, CFG.midi_in_sel,
            CFG.arp_on, CFG.arp_rate);
    for (int i = 0; i < 4; i++) fprintf(f, "cc.%d=%d\n", i, CFG.cc_stick[i]);
    for (int p = 0; p < NPB; p++) fprintf(f, "map.%s=%s\n", PB_NAME[p], pa_name(CFG.perf_map[p]));
    for (int i = 0; i < NTABS; i++) fprintf(f, "tab_on.%d=%d\n", i, CFG.tab_on[i]);
    fprintf(f, "nsong=%d\nsong_loop=%d\n", CFG.n_song, CFG.song_loop);
    for (int i = 0; i < CFG.n_song; i++)
        fprintf(f, "song.%d=%d,%d,%d,%d\n", i, CFG.song[i].type, CFG.song[i].bars, CFG.song[i].tabs, CFG.song[i].energy);
    fprintf(f, "midi_map=");
    for (int i = 0; i < CFG.n_midi; i++)
        fprintf(f, "%s%s:%d:%d:%d", i ? ";" : "", CFG.midi[i].type ? "cc" : "note",
                CFG.midi[i].ch == 255 ? 0 : CFG.midi[i].ch + 1, CFG.midi[i].num, CFG.midi[i].act);
    fprintf(f, "\n");
    if (fclose(f) == 0) file_replace(tmp, path);
    else r36_log("cannot write %s", path);
}
