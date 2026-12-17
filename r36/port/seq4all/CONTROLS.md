# seq4all on the R36 Ultra — controls

Eight tabs. **L1 / R1** change tab, **START** is play/stop, **SELECT** is panic (all notes off).
A full plain-text tutorial for every button and every tab is in [BUTTONS.txt](BUTTONS.txt).
**B** goes back (the previous tab). You quit from **SETTINGS > QUIT**.

| Tab | What it is |
| --- | --- |
| PERFORM | the gamepad instrument: pads, chords and both sticks, out over MIDI |
| SONG | the arrangement: blocks of intro / verse / chorus / … with bar counts, driving the tabs to its right |
| STEPS | the 8-track polymetric step sequencer |
| PARTICLES | the physics box; the left stick is wind and gravity |
| MOODS | 36 chord progressions, voiced by the engine |
| TUNES | the melody composer |
| DICE | Turing, Markov, pink noise, drunk walk, rain, chord dice |
| SETTINGS | MIDI out/in, buttons, tabs, performance, parts, projects, quit |

The **DRUMMER** tab is gone: the form has no breakbeat page. The breakbeat engine still exists in the core (the
FM-1 firmware uses it), it is simply not a tab on the R36.

## PERFORM (the only tab that takes the buttons)

The face buttons and the D-pad are eight pads. They play the seq4all harmony engine: the current key and scale,
the chord colour on the right stick, the engine's chord voicing and voice leading.

| Control | Does |
| --- | --- |
| A / B / X / Y | pads I–IV |
| D-pad UP / LEFT / RIGHT / DOWN | pads V–VIII |
| left stick left/right | KEY (A … G#) |
| left stick up/down | OCTAVE |
| right stick left/right | chord COLOUR: TRIAD → 7TH → 9TH → LUSH |
| right stick up/down | VELOCITY |
| L2 (hold) | the pads play chords (the engine voices them with voice leading) |
| R2 (hold) | the pads play bass roots |
| both sticks while L2/R2 is held | MIDI CC 1 / 74 / 71 / 11 (mod, cutoff, resonance, expression) |
| L3 | latch: pads stay until pressed again |
| R3 | panic |
| START | play / stop |
| SELECT | panic |

## SONG — the arrangement (second tab)

A song is a row of **blocks**. Each block is a **section type** and a **length in bars**. The first four blocks
are INTRO 2, VERSE 4, CHORUS 4 and OUTRO 2. The header shows the section playing now and its bar; every block row
shows its bar range and which of the five tabs to its right it starts.

| Control | Does |
| --- | --- |
| D-pad UP / DOWN | select a block |
| A | **skip to the selected block** (starts the transport if it is stopped) |
| X | the block's section type (INTRO, VERSE, CHORUS, BUILD, DROP, BREAKDOWN, BRIDGE, OUTRO) |
| D-pad LEFT / RIGHT | the block's length in bars (1–32) |
| L2 / R2 | move the block earlier / later in the form |
| Y | add a block after the selected one |
| L3 | delete the selected block (at least one stays) |
| R3 | loop the form on / off |
| sticks | bars, type, energy, and scroll the form |
| START | play / stop |

**The form is the boss of every tab to its right.** When a block starts (and when the transport starts), it:

- starts the engines that section wants and stops the others;
- sets the velocity energy of the engines' notes (the live PERFORM pads keep their own velocity).

| Section | It starts | Energy |
| --- | --- | --- |
| INTRO | PARTICLES, TUNES | 55 |
| VERSE | STEPS, PARTICLES, MOODS, TUNES | 85 |
| CHORUS | STEPS, MOODS, TUNES, DICE | 110 |
| BUILD | STEPS, PARTICLES, MOODS, TUNES | 100 |
| DROP | all five | 150 |
| BREAKDOWN | PARTICLES, MOODS | 50 |
| BRIDGE | PARTICLES, TUNES, DICE | 75 |
| OUTRO | PARTICLES, TUNES | 60 |

The tab rail shows a dot on every tab whose engine the form has running, and the header line shows the live song
position on every tab. To use a tab by hand instead of the arrangement, turn **SONG** off: **SELECT+A** on the
SONG tab, or SETTINGS > TABS. Turning SONG off stops the engines it had started and leaves the right tabs free.

## The other tabs (a video-game menu)

| Control | Does |
| --- | --- |
| D-pad | scroll the page / move the selection |
| A | select / do it / play |
| B | back (the previous tab) |
| left stick | K1 / K3 (turn them) |
| right stick | K2 / K4 |
| Y | the eight tricks of this engine: A on/off, left/right picks one of the four shapes, the sticks turn it |
| START | play / stop |
| SELECT | panic |

**STEPS:** D-pad up/down picks the track, left/right the step; **A** toggles the step (hold it and turn the sticks
to edit that step); **L2/R2** the page (1–16 … 49–64); **L3** mute, **R3** solo; **X** the knob page.
**PARTICLES:** **A** drops a particle at the cursor, **X** clears, up/down the type, left/right the drop position;
**L2/R2** bounce, **L3** range (octaves), **R3** world; the left stick is wind and gravity, the right stick count
and energy.
**MOODS:** D-pad picks a chord, **A** plays it; the sticks are progression, colour, rhythm and register.
**TUNES:** **A** a new idea; **L2/R2** (or left/right) the style; up/down the phrase; **X** the engine on/off; the
sticks density, register, leaps and repeat.
**DICE:** **A** start/stop, left/right the algorithm, **L3** freeze, **X** reroll.

## TABS: on/off and MIDI channel (fast)

- **SELECT+A** turns the current tab on or off. An off tab stays in the rail, stops its engine (or mutes PERFORM)
  and shows a **TAB OFF** card; it turns back on the same way. SETTINGS is always on.
- **SELECT+LEFT / RIGHT** changes the current tab's MIDI channel. The footer shows it (CH 1…16, or MASTER for
  SONG, MULTI for STEPS). **SELECT+UP / DOWN** changes the octave of the current tab only (-3…+3); the footer
  shows `OCT +1`. Hold SELECT and the footer explains the shortcuts; SELECT alone still panics.
- **SETTINGS > TABS: ON/OFF & CH** lists all eight tabs: **A** turns one on/off, **LEFT/RIGHT** changes its
  channel, **SELECT+A** works on the tab you are on.
- The channel is the tab's **main part**: PERFORM and TUNES = LEAD, MOODS = CHORDS, PARTICLES = BUBBLES,
  DICE = DICE. SONG is the master (no channel of its own) and STEPS has one channel per track; both use
  **PARTS & CHANNELS** for the rest.

## SETTINGS (the last tab)

D-pad moves, left/right changes, **A** does it, **B** back.

- **MIDI OUT** — the device (auto / a raw MIDI port / none), clock out, transport out, MIDI thru, clock in,
  launch quantise, and the four CCs the sticks send while CHORD/BASS is held (0 turns one off).
  **PARTS & CHANNELS** sets each part's channel and mute.
- **MIDI IN & LEARN** — the device, on/off, channel filter, **LEARN A NEW ONE** (play a note or turn a CC), and
  the list of learnt notes and CCs (left/right an action, **A** relearn, **X** delete).
- **BUTTONS** — what the twelve PERFORM buttons do (pads, chord/bass hold, latch, panic, play, octave, tabs).
  L1/R1/START/SELECT are fixed.
- **TABS: ON/OFF & CH** — see above.
- **THEME** — CLASSIC, CLASSIC LIGHT, OLDSCHOOL, MECHA and GIRLY palettes; A applies and saves.
- **PERFORMANCE** — key, scale, octave, chord colour, velocity, latch, tempo, swing, energy, launch quantise,
  normal / music nerd words, panic.
- **PROJECTS** — eight slots: **A** saves, **X** loads. The app also autosaves everything on quit.
- **ABOUT** and **QUIT**.

**Octave shortcut:** SELECT+UP/DOWN shifts the current tab by octaves; each tab remembers its own (not a
SETTINGS page).

## MIDI

- **Out:** all musical parts go to the USB MIDI out: the R36 as a USB MIDI device to a computer/DAW, or a synth
  or interface on the OTG port. The default channels are in the engine (LEAD 1, BASS 2, CHORDS 3, BUBBLES 4,
  DICE 5, AUX A 6, AUX B 7, DRUMS 10); SETTINGS changes them.
- **In:** a USB MIDI keyboard plays the PERFORM pads through the learnt map (the defaults are notes 36–43 =
  pads 1–8), and clock/start/stop drive the transport. Unmapped messages go through if MIDI THRU is on.
- **Clock:** internal, or follow USB / TRS; clock out off, while playing or always.

## Files

`ports/seq4all/data/port.conf` (button map, MIDI map, tab on/off, song form), `ports/seq4all/data/obj*.bin`
(engine settings) and `ports/seq4all/data/autosave.bin` (patterns on quit). Delete `port.conf` for the defaults.
`log.txt` is the last run.

## Credits

seq4all engine and UI: **Kim Schultz** · [@kimschultz.jpg](https://instagram.com/kimschultz.jpg) · kimschultz.com.br.
Built on fm1-base (MPL-2.0) by Charles Vestal. Barlow Semi Condensed, SIL OFL. SDL2, zlib. GPL-3.0-or-later.
