# seq4all: design

A MIDI-only firmware for the M-VAVE FM-1: no sound of its own. It drives external synths and drum machines over USB
and Bluetooth MIDI. Seven musical modes, two languages (NORMAL and MUSIC NERD), and a cute Frutiger Aero look.

Kim's priorities decide every trade-off: **works live without bugs > sounds good > light on the device > looks good.**

## 1. The hardware, as seq4all uses it

| Control | Count | Role |
| --- | --- | --- |
| Screen | 240×240 RGB565 | drawn in 24-row bands; only changed bands are sent |
| Buttons | 14 | FX SEL ENV LFO EDIT GLO (the **8 tricks**, with ARP SEQ) · HOME SAVE PLAY REC · OCT− OCT+ |
| Encoders | 7 | SELECT, ALGO, PRESET (navigation) · K1 K2 K3 K4 (the four knobs, always labelled on screen) |
| Keys | 27 (F3..G5) | 16 white + 11 black, with LEDs; velocity from the keys |
| MASTER pot | 1 | a performance CC (default CC 74, cutoff) to the part you choose, or OFF |
| MIDI | USB device, USB host, BLE (computer), BLE central (device), TRS in | |

## 2. Big picture

```
 keys / knobs / buttons ──► app shell (modes, tricks, overlays) ──► engines ──► scheduler ──► router ──► USB / BLE
                                                │                      ▲  (main loop,        (1 kHz tick:
                                                ▼                      │   40 ms ahead)       sends at 96 PPQN)
                                          screen bands ◄── UI ◄────────┘
```

- **Engines** (STEPS, BUBBLES, MOODS, TUNES, DICE, BREAKS) are independent and **keep playing when you change
  screens**. The hub shows which are running. SONG is a conductor page over MOODS + TUNES + bass, with
  breakdown/build/drop.
- **The scheduler** works in pulses (96 per quarter note). The main loop generates every pulse up to ~40 ms ahead
  and stamps each note; the 1 kHz tick sends what is due (note-offs first). A note-off carries the instance of its
  note-on, so a retriggered note is never cut by an old note-off. Stopping sends every owed note-off at once.
- **The router** maps a *part* to a channel, ports, transpose, a note range, velocity handling, and a program
  change. Drums go through a drum map.
- **No allocation, no locks on the audio path**: the device renders silence; the tick only reads the event pool.

## 3. Parts (MIDI destinations)

| Part | Default channel | Who plays on it |
| --- | --- | --- |
| LEAD | 1 | TUNES, STEPS T6, live keys |
| BASS | 2 | the SONG/MOODS bass line, STEPS T5 |
| CHORDS | 3 | MOODS / SONG, STEPS T7 |
| BUBBLES | 4 | BUBBLES |
| DICE | 5 | DICE |
| AUX A | 6 | STEPS T8 |
| AUX B | 7 | spare |
| DRUMS | 10 | BREAKS, STEPS T1–T4 |

Each part: channel 1–16 · ports (USB, BT computer, BT device, in any combination) · transpose ±48 · lowest and
highest note (notes outside fold by octaves) · velocity AS PLAYED / FIXED / SCALED · gate % · program change OFF or
0–127 · mute.

**Drum map:** GM, TR-8S, VOLCA BEATS, CHANNEL-PER-VOICE (each voice on its own channel, note 60: Elektron-style
machines), CUSTOM. The voices: KICK SNARE GHOST RIM CLAP CH OH RIDE CRASH TOM-LO TOM-MID TOM-HI PERC1 PERC2.

**Clock:** source INTERNAL / AUTO / USB / BT / TRS; clock out OFF / WHILE PLAYING / ALWAYS, on chosen ports;
Start/Stop out on or off. Thru: MIDI in → out on or off. PANIC is OCT− + OCT+ together, at any time.

## 4. Two languages

At every boot (unless switched off in Settings) seq4all asks: **NORMAL** (feelings, no jargon) or **MUSIC NERD**
(the names from the books). Only the words change: functions, layout and controls are identical. Settings also
choose US (`Cmaj7`) or Brazilian (`C7M`) chord symbols, and C D E or Dó Ré Mi.

| Thing | NORMAL | MUSIC NERD |
| --- | --- | --- |
| modes | STEPS · BUBBLES · MOODS · TUNES · SONG · DICE · DRUMMER | STEP SEQUENCER · PARTICLES · HARMONY · MELODY · HARMONY+MELODY · ALEATORIC · BREAKBEAT |
| scales | HAPPY, DREAMY, SUNNY, CHEERFUL, MAGIC, SOULFUL, GROOVY, BLUE, BITTERSWEET, SAD, PASSIONATE, DARK, SPICY, GOTHIC, ZEN, HAUNTED, FLOATY, SUSPENSE, EVERY NOTE | Ionian, Lydian, Mixolydian, major pentatonic, Lydian dominant, Dorian, minor pentatonic, blues, melodic minor, Aeolian, harmonic minor, Phrygian, Phrygian dominant, Hungarian minor, Hirajōshi, Locrian, whole tone, octatonic, chromatic |
| chord qualities | HAPPY, SAD, NERVOUS, WONDER, OPEN, WAITING, POWER, LOVELY, MELLOW, PULLING, LONGING, THRILLER, NOIR, VINTAGE... | maj, m, °, +, sus2, sus4, 5, maj7, m7, 7, ø7, °7, m(maj7), 6... |
| harmonic function | HOME, COZY, AWAY, WANDER, TENSION, PUSH, SLIDE, SHADOW, STEP | T, Tr, SD, SDr, D, V7/x, SubV7, AEM (borrowed), passing ° |
| sequencer words | CHANCE, ROLL, PUSH/PULL, LENGTH, STRENGTH, LOOP SIZE | probability, ratchet, micro-timing, gate, velocity, polymeter |
| tricks | STUTTER, ROTATE, DYNAMICS, WOBBLE, MUTATE, MIRROR, ROLLS, SPEED | beat repeat, rotation, cresc./dim., LFO, stochastic variation, retrograde/inversion, ratchet/tremolo, augmentation/diminution |

## 5. Global controls (the same everywhere)

| Control | Action |
| --- | --- |
| **PLAY** tap | start / stop (stop sends every owed note-off) |
| **PLAY** hold + K1 / K2 / K3 / K4 | tempo / swing / launch quantise (beat, 1, 2, 4 bars) / energy (scales every velocity) |
| **PLAY** hold + REC taps | tap tempo |
| **HOME** tap | the hub (the 8 mode bubbles; running engines glow) |
| **HOME** hold | the control map of this page; + a white key 1–8 or a trick button: jump to that mode |
| **SAVE** tap | projects: 8 slots (hold SAVE to save, REC to load) |
| **SAVE** hold + white key | queue project 1–8 at the next launch point |
| **OCT− + OCT+** | PANIC: every note off, every engine's notes released |
| **8 tricks** | per mode (below): **tap** = latch on/off, **hold** = on while held, **hold + K1..K4** = shape it, **hold + REC** = its defaults |
| **SELECT / ALGO / PRESET** | per mode: SELECT = *what* (track, type, style), ALGO = *flavour* (scale, view, kit), PRESET = *page / preset* |

HOME + jump buttons: SEQ→STEPS, FX→BUBBLES, EDIT→MOODS, ARP→TUNES, ENV→SONG, LFO→DICE, GLO→DRUMMER,
SEL→SETTINGS (or white keys 1–8 in hub order).

While a trick is held, and for a moment after a tap, a glass banner under the top bar names it (button, name,
HOLD / ON / OFF / GO). In MUSIC NERD words the modes have short names on the hub and headers (SEQUENCER,
PARTICLES, HARMONY, MELODY, HARM+MEL, ALEATORIC, BREAKBEAT, SETTINGS); tests/tests.c checks every label fits.

## 6. The modes

### 6.1 STEPS / STEP SEQUENCER

8 tracks × 64 steps. Each track has its own **length (1–64)**, **rate** (1/32, 1/16T, 1/16, 1/8T, 1/8, 1/4T,
1/4, 1/2, 1 bar), **direction** (forward, backward, ping-pong, pendulum, random, drunk), swing, part, type
(NOTE or DRUM), drum voice, scale lock and CC lane. That gives polymeter and polyrhythm.

Step: on, note (or drum voice), velocity, gate (to 16 steps: ties), chance (probability), roll (ratchet 1–8),
push/pull (nudge ±12 pulses), condition (1:2 2:2 1:3 .. 4:4, FILL, NOT FILL, FIRST, NOT FIRST), accent, slide,
chord (a quality stacked on the note), CC value.

| Control | Action |
| --- | --- |
| white keys | the 16 steps of the page (tap: on/off; hold + K1..K4: edit those steps) |
| black keys 1–8 | select track (hold B9 + a track key: mute) · B10: solo · B11 held: FILL |
| OCT− / OCT+ | page of steps (1–16, 17–32, 33–48, 49–64) |
| REC | arm: the 27 keys play notes into the track (live while playing, step entry while stopped; a held key + another = chord); OCT± = octave |
| SELECT / ALGO / PRESET | track / view (GRID 8×16, TRACK 4×16, ROLL piano roll) / knob page |
| K1..K4, no step held | page 1: LOOP SIZE, RATE, SWING, TRANSPOSE · page 2: DIRECTION, EUCLID HITS, EUCLID TURN, SCALE LOCK · page 3: PART, VOICE/CC#, VEL %, GATE % |
| K1..K4, steps held | page 1: NOTE, VELOCITY, LENGTH, CHANCE · page 2: ROLL, PUSH/PULL, CONDITION, CHORD · page 3: CC VALUE, ACCENT, SLIDE, OCTAVE |

**Tricks** (live, non-destructive; the grid shows the result; hold the trick + SAVE to bake it into the pattern):

| Button | NORMAL | NERD | K1 | K2 | K3 | K4 |
| --- | --- | --- | --- | --- | --- | --- |
| FX | STUTTER | BEAT REPEAT | size | rate (roll) | pitch drift | fade |
| SEL | ROTATE | ROTATION | turn this track | turn all | push/pull all | which tracks |
| ENV | DYNAMICS | CRESC./DIM. | shape | amount | humanize | gate (staccato↔legato) |
| LFO | WOBBLE | LFO | target (pitch/vel/gate/chance) | rate in steps | depth | wave |
| EDIT | MUTATE | STOCHASTIC VARIATION | chance a loop | range | add/remove notes | freeze |
| GLO | MIRROR | RETROGRADE / INVERSION | mode (back, upside down, both) | axis | direction | tracks |
| ARP | ROLLS | RATCHET / TREMOLO | rolls | chance | velocity ramp | pitch climb (trill) |
| SEQ | SPEED | AUGMENTATION / DIMINUTION | ½ ⅔ 1 3⁄2 2 | loop cut | swing | tracks |

### 6.2 BUBBLES / PARTICLES (the FX mode)

A real 2-D physics box. A particle that touches a wall, the floor, a peg or another particle plays a note. The
pitch comes from where it touches (the floor is a keyboard in the scale, low to high), the velocity from how hard,
and the length from the particle's type.

Types: **BUBBLE** (floats, soft, chord tones), **MARBLE** (heavy, bouncy, scale notes), **SPARK** (fast, short,
high, fades after a few bounces), **DRUM BALL** (floor = kick, walls = snare, ceiling = hats), **COMET** (orbits
the centre and plays when it crosses rings), **SEED** (splits in two on a hit; capped).
Worlds (ALGO): BOX, PLINKO (pegs: a Galton board), ORBIT, WIND TUNNEL, ZERO-G, RAIN.

| Control | Action |
| --- | --- |
| K1 K2 K3 K4 | COUNT · GRAVITY · BOUNCE · ENERGY |
| SELECT / ALGO / PRESET | type to spawn / world / note range (octaves) |
| white keys | drop a particle at that place (its pitch nearby) |
| black keys | B1–B6 choose type · B7 remove one · B8 clear |
| REC | capture the last 1/2/4 bars into a STEPS track |
| Tricks | FX EXPLODE · SEL NEXT TYPE · ENV SHAKE · LFO WIND · EDIT PEGS · GLO FLIP GRAVITY · ARP MAGNET · SEQ IN TIME (bounces snap to the beat) |

A limit on notes per beat (a token bucket: about 2 per beat, more with ENERGY) and a cooldown per particle keep it
from flooding a synth. On every beat (every 8th above ENERGY 75) the box gives resting particles a kick, so a
settled box never goes silent.

### 6.3 MOODS / HARMONY (chords)

36 famous progressions (below) in any key, voiced and played in a rhythm, with a bass line. Each chord shows its
symbol, its function (colour-coded: HOME green, AWAY blue, TENSION orange, PUSH pink, SLIDE purple, SHADOW indigo)
and a face.

| Control | Action |
| --- | --- |
| K1 K2 K3 K4 | PROGRESSION · COLOUR (triads → 7ths → 9ths → lush) · RHYTHM · REGISTER |
| SELECT / ALGO / PRESET | key / voicing (close, open, drop-2, spread, shell, quartal, power) / chord length (½, 1, 2 bars) |
| white 1–7 | play the chord on degree I..VII now (jumps the progression there) · white 8: I an octave up · white 9–16: progression chord 1–8 |
| black keys (held) | colour the next chord: B1 major↔minor · B2 7 · B3 maj7 · B4 sus2 · B5 sus4 · B6 add9 · B7 6 · B8 dim · B9 aug · B10 power · B11 next inversion |
| Tricks | FX **SURPRISE** (deceptive cadence) · SEL **SWAP** (tritone / relative substitution) · ENV **WAITING** (4–3 suspension) · LFO **SHADOW** (modal interchange) · EDIT **PUSH** (secondary dominant before the next chord) · GLO **LIFT** (modulate +1 or +2) · ARP **RIPPLE** (arpeggio) · SEQ **HOLD** (fermata) |

Rhythms: SUSTAIN, PULSE, OFFBEAT (house stabs), SKANK, 2-STEP, TRESILLO, BOSSA, STRUM, GOSPEL, TRANCE GATE,
DNB STABS, ARP UP/DOWN/UP-DOWN/RANDOM. Bass: OFF, ROOTS, OCTAVES, ROOT-FIFTH, WALKING, HOUSE, REESE.

**The progressions** (normal name / nerd name):
SING-ALONG (I–V–vi–IV) · ANTHEM (vi–IV–I–V) · OLDIES (I–vi–IV–V) · JAZZ HOME (ii–V–I) · ROCK & ROLL (I–IV–V–IV) ·
BLUES (12-bar) · FLAMENCO (Andalusian cadence) · CANON (Pachelbel) · ANIME (Royal Road IV–V–iii–vi) · VICTORY
(♭VI–♭VII–I) · EPIC (i–♭VI–♭III–♭VII) · RAVE (i–♭VII–♭VI–♭VII) · DARK DNB (i–♭VI–iv–v) · LIQUID (IV–iii–ii–I
sevenths) · FUNK (Dorian i7–IV7) · SUNNY ROCK (I–♭VII–IV, Mixolydian) · DREAMY (I–II, Lydian) · DARK TECHNO
(i–♭II, Phrygian) · CHURCH (I–IV–iv–I, plagal) · CIRCLE (vi–ii–V–I) · RHYTHM (I–vi–ii–V) · BOSSA (I–II7–ii–♭II7,
SubV7) · GIANT STEPS (Coltrane changes) · BITTERSWEET (I–III–IV–iv) · BACKDOOR (iv7–♭VII7–I) · DEEP HOUSE (i9–iv9)
· GARAGE (i7–iv7–♭VII7–♭III) · LAMENT (lament bass) · SUNRISE (Picardy third) · RAGTIME (secondary dominants) ·
NOIR (minor ii–V–i) · SAMBA (I–VI7–ii–V7) · HEROIC (chromatic mediants) · SYNTHWAVE (i–♭VI–♭VII–iv) · LOFI
(ii9–V13–Imaj9–vi9) · GOSPEL (I–I7–IV–♯iv°7).

### 6.4 TUNES / MELODY

A melody composer that follows the chords (MOODS running, or the scale's own I chord). It works in motifs: a
rhythm cell plus a contour, developed by repetition, sequence, inversion and retrograde over 2/4/8-bar phrases
(question and answer), with chord tones on the strong beats, gap-fill after leaps, and cadences home.

| Control | Action |
| --- | --- |
| K1 K2 K3 K4 | DENSITY · REGISTER · LEAPS · REPEAT (predictable ↔ surprising) |
| SELECT / ALGO / PRESET | style (SINGER, BLUES, JAZZ, ACID, TRANCE, CHORO, ANIME, LIQUID, MINIMAL) / scale / phrase length |
| keys | play live; a held key becomes the melody's centre (steer it) |
| REC | capture into a STEPS track |
| Tricks | FX **SIGH** (appoggiatura) · SEL **ECHO** (sequence) · ENV **GLIDE** (legato) · LFO **TRILL** (ornaments) · EDIT **NEW IDEA** (new motif) · GLO **FLIP** (inversion) · ARP **RUN** (flourish) · SEQ **HOLD** (fermata / loop the phrase) |

### 6.5 SONG / HARMONY + MELODY

One page for MOODS + TUNES + bass together, with the build-up routine from the research on peak experiences in
dance music (Solberg & Dibben 2019):

| Control | Action |
| --- | --- |
| white 1–4 | **CALM** (breakdown) · **GROOVE** · **BUILD** (over K4 bars: denser, higher, rolls, a filter CC rising) · **DROP** (all in on the one) |
| white 5–8 | chords / melody / bass / drums on-off |
| white 9–16 | progression chord 1–8 |
| black keys | chord colours, as in MOODS |
| K1 K2 K3 K4 | PROGRESSION · MELODY DENSITY · CHORD RHYTHM · BUILD LENGTH |
| SELECT / ALGO / PRESET | song style (LIQUID DNB, BOSSA, TRANCE, LOFI, ANIME, GOSPEL, SYNTHWAVE, DEEP HOUSE, JUNGLE) / key / mood |
| Tricks | SURPRISE · SWAP · SIGH · SHADOW · NEW IDEA · LIFT · RIPPLE · HOLD |

### 6.6 DICE / ALEATORIC

| Control | Action |
| --- | --- |
| SELECT | algorithm: **TURING** (shift register, Music Thinking Machines), **MARKOV**, **PINK 1/f** (Voss–McCartney), **DRUNK** (Brownian), **RAIN** (sparse polyphony), **CHORD DICE** (weighted root progressions; drives the harmony when MOODS is off) |
| K1 K2 K3 K4 | LOCK (chaos ↔ locked) · DENSITY · RANGE · LENGTH (2–32 steps) |
| ALGO / PRESET | scale / rate |
| white keys | recall seed 1–16 (REC + white key: store the current loop there) |
| Tricks | FX REROLL · SEL FREEZE · ENV HUMANIZE · LFO DRIFT · EDIT NUDGE ONE · GLO OCTAVE JUMP · ARP DICE ROLLS · SEQ → STEPS (capture) |

### 6.7 DRUMMER / BREAKBEAT

The classic breaks as MIDI drum parts, approximate transcriptions credited to their drummers: AMEN (Gregory C.
Coleman), THINK, FUNKY DRUMMER (Clyde Stubblefield), APACHE, IMPEACH; and templates: TWO-STEP, HALFTIME, JUMP UP,
LIQUID ROLLER, RAGGA JUNGLE, STEPPA, BREAKSTEP, UK GARAGE, BIG BEAT, NU SKOOL, BOOM BAP, FOOTWORK, TAMBORZÃO.

| Control | Action |
| --- | --- |
| K1 K2 K3 K4 | BREAK · CHOP (edit amount) · GHOSTS · FEEL (swing, a lazy snare, humanize) |
| SELECT / ALGO / PRESET | break / loop (1, 2, 4 bars) / drum map |
| white keys | slices 1–16: the loop cut in 16 (16ths of a 1-bar loop, 8ths of 2 bars, quarters of 4): play the break by hand; while playing, jump there |
| black keys | the voices: kick, snare, ghost, CH, OH, ride, crash, tom-lo, tom-hi, clap, perc |
| REC | capture into STEPS (kick T1, snares T2, hats T3, the rest T4) |
| Tricks | FX ROLL (accelerating snare roll) · SEL REVERSE · ENV GHOST FLURRY · LFO HALF-TIME · EDIT RE-CHOP · GLO DROP (kick out, then slam the one) · ARP STUTTER · SEQ FILL |

## 7. Settings

NAMING (normal/nerd, ask at boot, chord symbols US/BR, C D E or Dó Ré Mi) · LOOK (theme, animation FULL/CALM/OFF,
backlight, key LEDs) · CLOCK & MIDI (clock in/out, transport out, thru, launch quantise) · PARTS (per part: the
table in §3) · DRUM MAP · KEYS & MASTER (key velocity touch/fixed, the part the keys play, MASTER = CC#/part or
ENERGY or OFF) · CONNECT (Bluetooth on/off, connect to a BT-MIDI device, USB host on/off) · ABOUT (credits).

## 8. Look: Frutiger Aero, cute

- 240×240, drawn in code: sky gradients, glass panels (white, translucent, a shine on the top half, a soft
  shadow), glossy bubbles with a highlight and rim, sparkles, MSN-style faces for moods.
- Fonts: our own 5×7 pixel font with lower case and music signs (♭ ♯ ° ø Δ ♪), drawn 2× and 3× with
  scale2x/scale3x smoothing so big text comes out round.
- Top bar: mode bubble + name · the running engines · tempo · bar.beat · play state.
  Bottom bar: the four knobs, always labelled; while a trick is held it shows the trick's knobs in its colour.
- Themes: AERO SKY (default), AQUA, BLOSSOM, LIME FIZZ, SUNSET VISTA, NIGHT AURORA, BUBBLEGUM, NEON, HIGH CONTRAST.
- Animation CALM by default: only musical things move (playheads, particles, notes); FULL adds drifting bubbles on
  the hub; OFF is for battery.

## 9. Storage

fm1-base store objects (≤ 3840 bytes each, A/B sectors, CRC): settings; per project slot (8): the STEPS pattern
in two halves + the engines' state (key, scale, progression, all knobs, seeds, the drum map choice). Patterns are
versioned; a bad or old record falls back to defaults, never a crash.

## 10. Code layout

```
src/core/   s4a.h (shared), s4a_platform.h (the whole core/platform boundary), s4a_lib.h (the maths and string
            functions the FM-1 lacks), clock.c (transport, scheduler, router, capture), theory.c (scales, chords, functions,
            progressions, voicing), app.c (shell: boot, hub, tricks, bars, overlays, save), settings.c,
            seq.c, particles.c, chords.c (MOODS + SONG), melody.c, dice.c, breaks.c
src/ui/     gfx.c (band renderer: gradients, glass, bubbles, text, faces), font.c, theme.c
app/        the fm1-base app: app.h, app.c (the contract → core), fm1.toml; app/src links to src/
platform/sim/   the Mac/Linux simulator: scripted, writes PNG screenshots and a MIDI log; an SDL window with CoreMIDI out
tests/      unit tests (maths, theory, fit of every label, storage, the drummer); tools/shots.sh the screenshots
```
