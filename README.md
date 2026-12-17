# seq4all

A MIDI sequencer firmware for the **M-VAVE FM-1**. It makes no sound: it plays your synths, drum machines and DAW
over MIDI (USB, Bluetooth, and USB host for a synth plugged into the FM-1). Cute, glossy, Frutiger Aero.

By **Kim Schultz** · [@kimschultz.jpg](https://instagram.com/kimschultz.jpg) · [kimschultz.com.br](https://kimschultz.com.br)
Licence: GPL-3.0-or-later. Bug reports: Instagram **@kimschultz.jpg**.

## On the R36 Ultra (and other PortMaster handhelds)

The same engine now runs as a native Linux program with a new 720x720 controller-first interface: eight tabs on
L1/R1, the gamepad as an instrument on PERFORM, a song form on SONG that decides which engines play in each
section, a menu everywhere else, and USB MIDI in and out with a learnt map. It is a recompile, not an emulator:
`r36/`. SELECT+A turns a tab on/off, SELECT+LEFT/RIGHT changes its channel, SELECT+UP/DOWN changes that tab's
octave, and SETTINGS > THEME has five palettes. The same tree builds a native Apple Silicon macOS app with
CoreMIDI, mouse clicks, keyboard and paired controllers. Build the R36 with `make -C r36 aarch64` / `make -C r36
port`, and the Mac app with `make -C r36 macapp`.

![seq4all on the R36](r36/docs/img/perform.png)

![five themes](r36/docs/img/themes.png)

![STEPS](docs/img/steps.png) ![MOODS in music nerd words](docs/img/moods-nerd.png) ![DRUMMER](docs/img/drummer.png)

## Two ways of naming things

At the first start seq4all asks: **NORMAL** or **MUSIC NERD**. Nothing else changes, only the words. Normal names
scales and chords by how they feel (DREAMY, SPICY, PULLING...); music nerd names them as the harmony books do
(LYDIAN, PHRYGIAN DOMINANT, DOMINANT 7TH, secondary dominants, tritone substitution...). Change it any time in
Settings > WORDS.

## Modes (HOME shows them as bubbles)

| Normal | Music nerd | What it is |
| --- | --- | --- |
| STEPS | SEQUENCER | 8 tracks x up to 64 steps, each with its own length, rate and direction: per-step chance, rolls, push/pull, conditions, chords, CC, Euclid fills, a track view and a piano roll |
| BUBBLES | PARTICLES | a physics box: particles bounce and every hit plays a note in your scale |
| MOODS | HARMONY | famous chord progressions to play live, with modifiers on the buttons (borrowed chords, secondary dominants, tritone subs...) |
| TUNES | MELODY | melodies made in the key and over the chords: motifs, answers, licks, appoggiaturas, fermatas |
| SONG | HARM+MEL | chords and a melody together |
| DICE | ALEATORIC | chance music: Turing machine, Markov, pink noise, drunk walk, rain, chord dice |
| DRUMMER | BREAKBEAT | the Amen and other classic breaks for drum and bass and breakbeat: chop, ghosts, feel, slices on the keys |

The 8 buttons FX SEL ENV LFO EDIT GLO ARP SEQ are **tricks** in every mode: tap to latch, hold for a moment,
hold + a knob to shape it. HOME held shows the controls of the page you are on. More in
[docs/DESIGN.md](docs/DESIGN.md); the research behind the harmony and the feelings in [docs/RESEARCH.md](docs/RESEARCH.md).

## MIDI out

Every part (8 tracks, chords, melody, drums...) has its own channel, ports (USB, Bluetooth, the Bluetooth synth),
velocity mode, note range, transposition, program change and mute. Clock in or out, start/stop, MIDI thru, launch
quantise, drum maps (GM, TR-8S, Volca Beats, a channel per voice, custom).

## Build and install

See [docs/BUILDING.md](docs/BUILDING.md). In short: `make test` runs the tests and the simulator on a computer;
the firmware itself is built with [fm1-base](https://github.com/charlesvestal/fm1-base).

## Credits

Built on fm1-base (MPL-2.0) by Charles Vestal and contributors. The harmony follows the functional harmony of
Carlos Almada, Ian Guest and Almir Chediak, among others (docs/RESEARCH.md). The break patterns are approximate
transcriptions, credited to their drummers in the app.

## The 4all family

| Project | What it is |
|--|--|
| [decks4all](https://github.com/kimschultzdev/decks4all) | DJ app |
| [daw4all](https://github.com/kimschultzdev/daw4all) | DAW, with the three engines below built in |
| [seq4all](https://github.com/kimschultzdev/seq4all) | MIDI sequencer engine and app (GEN in daw4all) |
| [wave4all](https://github.com/kimschultzdev/wave4all) | wavetable synth engine and app (WAVE in daw4all) |
| [sample4all](https://github.com/kimschultzdev/sample4all) | sampler engine (drum kits and instruments in daw4all) |

daw4all builds in a copy of this engine. A new version reaches daw4all users with the next
daw4all release (`make sync` in daw4all copies it).

Contributions: [CONTRIBUTING.md](CONTRIBUTING.md) · third-party code: [THIRD_PARTY.md](THIRD_PARTY.md)
