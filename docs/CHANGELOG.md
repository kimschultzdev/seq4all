# Changelog

## 0.20 (Dec 2026) - everything by touch and mouse

- **Everything works by touch and with the mouse**, on every system and in the VST3: the tempo, the MIDI device, every
  row of SETTINGS, the song, channels, octaves, latch, panic. A phone needs no gamepad any more.
  - **EDIT** and **PROJECT** at the foot of the screen open what holding SELECT and START shows, and its lines are
    buttons.
  - Values have arrows beside them; held, they go on. The port's name on top opens MIDI OUT, a tap on the BPM taps it.
  - A step is tapped on and off, dragged up or down for its note, sideways for its velocity.
  - Several fingers play several pads. CHORD and BASS stay with a tap, or last as long as they are held.
  - After a touch the buttons grow and say what they do; after a button of the pad the page is as it was.
- **The pictures of the engines stand in the middle** in every shape of screen. BREAKBEAT and HARMONY hung at the left on
  wide screens. The names of the drums are under the ring, the chord's name is inside the circle.
- **Fixed: "empty the box"** in PARTICLES: all of them were back at once.
- **Fixed:** PERFORM could read nonsense for the function of a chord that was played by hand in HARMONY, and crash; on
  480x320 the words in the setting boxes lay on each other.

## 0.12 (Dec 2026, first published as part of 0.20) - daw4all's look, on every system

- **It looks and handles like daw4all now.** The engine pages are daw4all's GEN screens: the engine on top, KNOBS, the
  PICTURE and eight TRICKS always in view. PERFORM, SONG and SETTINGS follow the same look, with daw4all's themes added
  to the five of 0.11 (thirteen in all).
- **New tabs you can read.** Nine coloured tiles say **ON**, **PLAYING** or a red **OFF** from every page. SETTINGS > TABS
  lists the same switches. Words on a colour keep their contrast in all thirteen themes; GIRLY and CLASSIC LIGHT got
  slightly deeper colours for it.
- **daw4all's button layers.** Hold SELECT for the tab, hold START for the project; a panel lists what every button does
  there. The keyboard uses daw4all's keys, and the hints name them.
- **BREAKBEAT is a tab again**, with its own channel. MOODS, TUNES and DICE are called HARMONY, MELODY and ALEATORIC, as
  in daw4all.
- **SONG:** each block says which engines it plays, and any of them can be switched per block.
- **Windows, Linux x86_64, macOS on Intel and Nintendo Switch** join the handheld and Apple Silicon. A Switch has no MIDI
  for homebrew: the app runs there without sound. The Mac app is self-contained and needs no Homebrew.
- **A VST3 instrument** for macOS, Windows and Linux: seq4all inside a DAW, on its play button, tempo and position. It
  plays the synths on other tracks, SONG lies on the DAW's timeline, and everything is saved in the DAW's project.
- **Android**, 8.0 or newer, with a gamepad: it plays USB synths, and synth apps on the same phone. Leaving the app stops
  the song and saves.
- **Fixed: the clock.** It ran between two pictures, so MIDI clock and notes came up to 20 ms early or late. It has its
  own thread now, and a slow picture no longer moves it.
- **Fixed: SONG blocks** changed late: notes of the last block ran into the next one.
- **Fixed: the octave of PARTICLES** hardly changed anything. An octave set in 0.11 goes back to 0, so nothing jumps.
- **Fixed: A and B, X and Y were swapped** on the R36 when the firmware gives no button map of its own. They follow the
  labels now, as in daw4all.
- **Fixed:** a tab that was only looked at could start its engine; quitting with a pad held or latched left the note on;
  a synth plugged into a Mac while another was open was not found; a note-on with velocity 0 now lets a mapped pad go;
  unplugging a second gamepad also dropped the first;
  the MIDI port had no name on the handhelds and on Linux;
  on an IAC or loopMIDI bus the app followed its own clock and stood still; THRU sent nothing out; the tempo shown for
  an external clock was wrong; settings and projects are written to a second file first, so a crash or an empty battery cannot leave half a file.
- **Buttons that moved:** panic is START + R3 (it was a tap on SELECT), STEPS mutes with X and solos with SELECT + X, SONG
  changes bars with L2 / R2. The whole list: `r36/docs/BUTTONS.txt`, part 8.
- `make -C r36 test` presses every button on every page and reads the MIDI back.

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
