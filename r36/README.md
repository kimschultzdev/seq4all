# seq4all on the R36 Ultra

**The seq4all engine, recompiled for handhelds.** The FM-1 firmware in `../src/core` (steps, particles, harmony,
melody, aleatoric, breakbeats) is built as a native aarch64 Linux program with a new controller-first interface:
720×720 is the reference, and every size comes from a layout engine, so square, wide, 4:3 and portrait screens get
a layout of their own. There is no emulator or adapter layer: the engine talks to this port through the same
`pf_*` functions it uses on the FM-1, and the port drives the engines directly. The same source also builds a
native **Apple Silicon macOS app** with CoreMIDI, mouse clicks, the keyboard and paired game controllers.

![PERFORM](docs/img/perform.png)

## Tabs

**L1 / R1** change tab, **START** plays/stops, **SELECT** is panic, **B** goes back. **SETTINGS** is the last tab.

| | Tab | What it does |
| --- | --- | --- |
| 1 | **PERFORM** | the gamepad instrument: face buttons and D-pad play the engine's harmony, both sticks shape it |
| 2 | **SONG** | the arrangement: blocks of intro / verse / chorus / … with bar counts, driving every tab to its right |
| 3 | STEPS | the 8-track polymetric sequencer |
| 4 | PARTICLES | the physics box; the left stick is wind and gravity |
| 5 | MOODS | 36 chord progressions |
| 6 | TUNES | the melody composer |
| 7 | DICE | aleatoric loops |
| 8 | **SETTINGS** | MIDI out/in, buttons, tabs, performance, parts, projects, quit |

**SONG is the boss.** Its form is a row of blocks: a section type and a length in bars (Block 1 INTRO 2 bars,
Block 2 CHORUS 4 bars, …). When a block starts, it starts the engines the section wants and stops the others, and
its energy sets the velocity of all of them. **A** on a block skips the song there. The tab rail shows a dot on
every engine the form has running, and the header shows the live section and bar. Turn SONG off (SELECT+A) to use
the right-hand tabs by hand. There is no DRUMMER tab; the breakbeat engine still lives in the core for the FM-1.

**TABS on/off and MIDI channel:** SELECT+A turns the current tab on/off; SELECT+LEFT/RIGHT changes its MIDI
channel; SETTINGS > TABS lists all eight. **SELECT+UP/DOWN changes the octave of the current tab only** (-3…+3,
each tab remembers its own; the footer shows `OCT +1`).

**Themes:** SETTINGS > THEME has CLASSIC, CLASSIC LIGHT, OLDSCHOOL (warm synth panel), MECHA (purple/green) and
GIRLY. The whole UI repaints immediately; the choice is saved.

Only PERFORM takes the face buttons and D-pad for notes. On the other tabs the D-pad is a menu, A selects, B goes
back, and the two sticks turn the engine's four knobs — except SONG, where they build the form, and PARTICLES,
where the left stick is wind and gravity and the right stick count and bounce. Full controls:
[port/seq4all/CONTROLS.md](port/seq4all/CONTROLS.md) and the plain-text [port/seq4all/BUTTONS.txt](port/seq4all/BUTTONS.txt).

| SONG | PARTICLES | SETTINGS |
| --- | --- | --- |
| ![song](docs/img/song.png) | ![particles](docs/img/particles.png) | ![settings](docs/img/settings.png) |

## Themes

**SETTINGS > THEME** repaints the whole UI: **CLASSIC** (the dark console), **CLASSIC LIGHT** (warm paper), **OLDSCHOOL**
(wood, cream and orange old-synth panel), **MECHA** (purple and neon green) and **GIRLY** (pink, lavender and cream).
A applies and saves; left/right previews.

![themes](docs/img/themes.png)

## macOS

`make macapp` builds a native Apple Silicon app (`dist/seq4all.app`) with SDL2/SDL3 bundled and CoreMIDI. It supports
mouse clicks on the tabs, menus, pads, steps, song blocks, particles and chords, the keyboard map, and paired
game controllers (hot-plugged). The app is ad-hoc signed; right-click > Open the first time. Data lives in
`~/Library/Application Support/seq4all/`. Full notes: [docs/MACOS.txt](docs/MACOS.txt).

## Build

From this folder, with the repository's `base/` submodule present (for the fonts):

```
make host       # desktop build: build/seq4all.host
make macapp     # macOS .app:     dist/seq4all.app + dist/seq4all-macos-arm64.zip
make aarch64    # handheld:      build/seq4all.aarch64   (zig cc; SDL2 from ../decks4all/cross)
make port       # PortMaster zip: dist/seq4all-r36-<version>.zip
make check      # a headless smoke run
make shots      # screenshots at 720x720 and other sizes
make sd SDCARD=/path/to/roms/ports   # copy the port onto a card / SSD
```

Host needs SDL2 (`sdl2-config`). The handheld build needs `pip3 install ziglang` and an aarch64 SDL2 in `CROSS`
(default `../decks4all/cross`). The engine files are compiled with `-DS4A_VIEW`, which only adds read-only
snapshots for this UI (see `../src/core/s4a_view.h`); the FM-1 build does not define it and is unchanged.

## Test mode

Without a window or a controller:

```
SDL_VIDEODRIVER=dummy S4A_RES=720x720 S4A_DATA=/tmp/s4a S4A_MIDI_IN=none S4A_MIDI_OUT=none S4A_SECONDS=4 \
S4A_SCRIPT="500:tap=A,1000:tab=2,2000:shot=/tmp/a.png" ./build/seq4all.host
```

`S4A_SCRIPT` is a comma-separated `ms:command`: `down=BUTTON`, `up=BUTTON`, `tap=BUTTON`, `stick=i:value`,
`tab=N`, `click=x:y` (a mouse click in canvas coordinates), `midi=90 3C 7F`, `shot=file.png`, `quit`. `S4A_RES` is any `WxH`. `S4A_MIDI_IN` / `S4A_MIDI_OUT` take a
path (a FIFO works) or `none`. `S4A_DATA` is where `port.conf`, the engine store and the autosave live.

## How it fits together

| File | Does |
| --- | --- |
| `main.c` | SDL2 window, the 1 kHz tick, the loop, test mode, screenshots, autosave on quit |
| `shell.c` | the engine's shell: mode scheduler, tricks, q, live keys, projects, store, `pf_*` |
| `draw.c` | the port's ARGB canvas, primitives and the Barlow text |
| `layout.c` | every measurement: proportions of the screen's smaller side, square/wide/tall |
| `input.c` | the pad (firmware raw map or SDL), the sticks, the keyboard |
| `midi.c` / `midi_mac.c` | Linux raw MIDI, and CoreMIDI on macOS; device scan, learn |
| `config.c` | `port.conf`: the PERFORM map, MIDI map, device selection, tab on/off and the song form |
| `ui.c` | the chrome: header, tab rail, knob cards, hints, toast, mouse hotspots |
| `theme.c` | the five palettes |
| `tabs.c` | the playing pages, tab on/off and channel, and their gamepad grammar |
| `song_form.c` | the song form: blocks, bar timeline, skip, and what a section makes the engines do |
| `settings_tab.c` | MIDI out/in, buttons, performance, parts, projects, about |

## Known limits

- Bluetooth MIDI is not in the port: USB MIDI only (device or host).
- The FM-1's own 240×240 screen and its encoder/key hardware do not exist here; the port's UI replaces them.
- The port needs SDL2 on the firmware. ROCKNIX and the ArkOS builds in use here have it.
- Made and tested on the R36 Ultra. The cross build is glibc 2.29 / Cortex-A35; other aarch64 handhelds with
  PortMaster should work if they have SDL2.
- The song form decides which engines play and how hard; it does not change each engine's pattern, scale or
  progression. Set those on the tab itself, then arrange them with the form.
- The macOS app is Apple Silicon only, renders no audio (it is a MIDI sequencer) and uses CoreMIDI for I/O.
  It is ad-hoc signed: right-click > Open the first time if Gatekeeper asks. Full notes: MACOS.txt.
- On macOS, mouse clicks select a menu row first and activate it on the second click; PERFORM pads, STEPS cells,
  PARTICLES and the tab rail act on the first click.

## Credits

Engine and original firmware: **Kim Schultz** · [@kimschultz.jpg](https://instagram.com/kimschultz.jpg) ·
kimschultz.com.br. On fm1-base (MPL-2.0) by Charles Vestal. Barlow Semi Condensed, SIL OFL. stb, public domain.
SDL2, zlib. GPL-3.0-or-later.
