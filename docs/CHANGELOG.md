# Changelog

## 0.11 (Dec 2026) - themes, per-tab octave, macOS

- **Five themes**: CLASSIC, CLASSIC LIGHT, OLDSCHOOL (warm wood/cream synth panel), MECHA (purple and neon green)
  and GIRLY. SETTINGS > THEME applies and saves; the whole UI repaints at once.
- **SELECT+UP/DOWN changes the octave of the current tab only** (-3…+3, each tab remembers it). The footer
  shows `OCT +1`. The PERFORM stick octave stays the base octave; drums are not transposed.
- **Native Apple Silicon macOS app** (`make macapp`): SDL2/SDL3 bundled, ad-hoc signed, CoreMIDI in/out, mouse
  clicks on tabs, menu rows, PERFORM pads, STEPS cells, SONG blocks, PARTICLES and MOODS; keyboard mapping and
  hot-plugged game controllers.
- **macOS cursor fix:** the windowed Mac app now keeps the mouse pointer visible; it is only hidden in the R36 fullscreen build.
- **Mouse support** on the desktop build: tab rail, settings rows, song blocks, PERFORM pads, STEPS cells,
  PARTICLES box and MOODS cards. Click selects a menu row, double-click activates it; pads/cells act at once.
- **PARTICLES** now puts all four knobs on the controls (left stick wind/gravity, right stick count/energy,
  L2/R2 bounce, L3 range, R3 world). **TUNES** also takes L2/R2 for the style.
- macOS data lives in `~/Library/Application Support/seq4all/`. `BUTTONS.txt` and `MACOS.txt` ship with the
  builds. The button-map reset no longer wipes the song, tabs, themes or MIDI map.

## 0.10 (Dec 2026) - the song form

- **DRUMMER is gone as a tab**; its engine stays in the core for the FM-1 (and for the song's drums later).
- Tab order is now **PERFORM, SONG, STEPS, PARTICLES, MOODS, TUNES, DICE, SETTINGS**.
- **SONG is the arrangement and the boss of the tabs to its right.** A song is a list of blocks; each block is a
  section (INTRO, VERSE, CHORUS, BUILD, DROP, BREAKDOWN, BRIDGE, OUTRO) and a length in bars (1–32), with bar
  ranges shown. At every block the form starts the engines that section wants, stops the others and sets their
  energy. The tab rail shows a dot on every running engine and the header shows the live section and bar on every
  page.
- **Click a block to skip the song there** (A); X changes its section, left/right its bars, L2/R2 move it, Y adds,
  L3 deletes, R3 loops the form, the sticks edit bars/type/energy. The form loops by default and stops at the end
  when loop is off.
- **TABS: on/off and MIDI channel.** SELECT+A turns the current tab on/off (its engine stops, the tab stays in the
  rail and shows TAB OFF); SELECT+LEFT/RIGHT changes the tab's MIDI channel; SELECT alone still panics. A new
  SETTINGS > TABS page lists all eight tabs for the same two changes, and the footer shows the current channel.
- PARTICLES puts all four knobs on the controls (left stick wind/gravity, right stick count/energy, L2/R2 bounce, L3 range, R3 world); TUNES also takes L2/R2 for the style. A plain-text BUTTONS.txt tutorial ships in the port.
- **Rounded corners fixed** (the fill and the outline now use the same anti-aliased rounded rectangle, so cards,
  pads, pills and the form rows are properly round).
- The ports `port.conf` gains the song form and tab states; old files migrate (tabs re-ordered, old DRUMMER index
  maps to PERFORM).

## 0.9 (Dec 2026) - R36 Ultra / PortMaster

The seq4all engine recompiled for the R36 Ultra's 720x720 screen, with a new UI and no adapter layer.

- Nine tabs on L1/R1: PERFORM first, SETTINGS last. PERFORM plays the engine's scale and harmony on the face
  buttons and D-pad with both sticks (key, octave, chord colour, velocity); only PERFORM takes the buttons.
  Elsewhere the D-pad is a menu, A selects, B goes back, Y is the engine's eight tricks, and the sticks turn the
  engine's knobs. On PARTICLES the left stick is wind and gravity.
- SETTINGS: MIDI out (raw USB port, clock, transport, thru, per-part channels), MIDI in with learn (note or CC to
  an action), the PERFORM button map, key/scale/octave/colour/velocity, tempo/swing/energy, projects, quit.
- A layout engine with no 720x720 constants: square, wide, 4:3 and portrait screens get their own arrangement.
- The engine's FM-1 UI is not used; the port draws its own dark interface (Barlow Semi Condensed, one accent a page).
- Autosaves every pattern and engine on quit; `make -C r36 test` / `check` run without a device.

## 0.1 (not released yet, Dec 2026)

First version, tested in the simulator only (not yet on an FM-1).

- Seven modes: STEPS, BUBBLES, MOODS, TUNES, SONG, DICE, DRUMMER, each with 8 tricks on FX SEL ENV LFO EDIT GLO
  ARP SEQ (tap = latch, hold = momentary, hold + knob = shape).
- NORMAL or MUSIC NERD words, asked at the first start, changeable in Settings.
- Flexible MIDI out per part (channel, ports, velocity, range, transpose, program, mute); clock in/out, thru,
  launch quantise, drum maps; USB, Bluetooth MIDI and Bluetooth / USB-host synths.
- 9 Frutiger Aero themes, 8 project slots, captures from every mode into STEPS.
- Tests: 808 unit checks; fuzzing found and fixed every stuck-note case (live keys, chords, page changes,
  tricks held across pages) and an out-of-range read in DRUMMER's stutter.
