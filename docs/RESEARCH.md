# seq4all: the research behind it

This file records what seq4all is built on: the harmony books, the research on music and emotion, the rhythm
references, and the FM-1 firmware scene. Each section ends with **→ in seq4all**: what that knowledge became on the
device. Sources checked online in December 2026 are linked; the rest are standard references from the literature,
named so they can be looked up.

---

## 1. Functional harmony

### The books

| Book | What it gives seq4all |
| --- | --- |
| **Carlos Almada, *Harmonia Funcional*** (Editora da Unicamp, 2009; 2nd ed. 2012). In three parts: a review of theory for harmony, a course in the functional harmony of popular music, and a critique of the system's incoherences, with summary tables in an appendix. Almada teaches at UFRJ; see also his *A harmonia de Jobim* (2022) and *Funcionalidade harmônica em música popular* (2025). | The function labels (T, SD, D), the relatives and anti-relatives, the treatment of secondary and substitute dominants, the II cadencial, and borrowed chords (*empréstimo modal*). |
| **Almir Chediak, *Harmonia e Improvisação*** I and II (Lumiar, 1986). For a generation of Brazilian musicians it has been *the* harmony book; Chediak said the two volumes outsold any songbook. | The Brazilian chord symbols (*cifragem*: `C7M`, `Dm7(9)`, `G7(♭9)`, `Bm7(♭5)`), offered as a setting next to US symbols. The analysis symbols for II–V and SubV7. |
| **Ian Guest**, *Harmonia: método prático* (Lumiar), and *Arranjo: método prático* (with Chediak). Guest's analytic chord notation is cited with Chediak's in Brazilian harmony research. | Practical voicings (close, open, drop-2) and voicing as an arranger thinks of it: register, spacing, smooth inner voices. |
| **Kostka & Payne, *Tonal Harmony*** | The standard US college text: Roman-numeral analysis, cadences (authentic, plagal, half, deceptive), secondary functions, modal mixture. |
| **Aldwell & Schachter, *Harmony and Voice Leading*** | Voice leading as the source of harmony's motion: common tones held, other voices moving by step. |
| **Walter Piston, *Harmony*** | Tables of usual root progressions (what tends to follow what), used to weight the random chord choices. |
| **Mark Levine, *The Jazz Theory Book*** | ii–V–I in major and minor, tritone substitution, backdoor ii–V, Coltrane changes, shell and rootless voicings. |
| **Vincent Persichetti, *Twentieth-Century Harmony*** | Quartal chords, chromatic mediants, planing: the "colour" options past triads and sevenths. |
| **Hugo Riemann** (function theory, 1890s), and Schoenberg's *Structural Functions of Harmony* | Where the T / S / D idea comes from: every chord stands in for one of three functions, which the Brazilian school (Almada, Chediak) adopted for popular music. |

### The concepts used

- **Three functions.** Tonic (T: rest, home), subdominant (SD: departure, away), dominant (D: tension that wants
  home). In a major key: I, iii and vi are tonic (iii and vi are the relatives: Tr / Ta); ii and IV are
  subdominant (ii is SDr); V and vii° are dominant.
- **Cadences.** Authentic V→I (the full stop), plagal IV→I (the "amen"), half cadence (ending on V: a question),
  deceptive V→vi (the surprise: the ear expects home and gets the relative).
- **Secondary dominants** (V7/x): any diatonic chord can be preceded by its own dominant (A7 → Dm in C). Brazilian
  analysis also marks the **II cadencial** (the ii of that secondary dominant: Em7(♭5) A7 Dm).
- **SubV7** (tritone substitution): a dominant replaced by the dominant a tritone away (D♭7 for G7 → C). The two
  share their tritone (F–B / C♭).
- **Empréstimo modal / modal interchange:** chords borrowed from the parallel key (in C major: Fm, A♭, B♭, E♭,
  Dm7(♭5); in A minor: E major, D major). This is how pop gets bittersweet.
- **Diminished chords:** passing (C C♯° Dm), with a dominant function (vii°7 = V7(♭9) without the root),
  or auxiliary (C C° C).
- **Chord symbols:** US (`Cmaj7`, `Cm7`, `Cø7`, `C°7`) and Brazilian (`C7M`, `Cm7`, `Cm7(♭5)`, `C°`). Extensions in
  parentheses in the Brazilian style: `G7(9)`, `G7(♭13)`.
- **Voice leading:** keep the common tones, move the others to the nearest chord tone, keep the voices in a register
  window, and prefer contrary motion against the bass.

→ **in seq4all:** the chord engine knows each chord's function relative to the key. MUSIC NERD mode shows it (`T`,
`SD`, `D`, `V7/ii`, `SubV7`, `IIm7(♭5) cad.`, `AEM`). NORMAL mode says the same thing in plain words: HOME, AWAY,
TENSION, PUSH, SLIDE, SHADOW. The tricks are the textbook moves, played live: a **deceptive cadence**, a **tritone
substitution**, **modal interchange**, a **secondary dominant** inserted before the next chord, a **4–3
suspension**, a **modulation** up a step, and a **fermata**. Voicings: close, open, drop-2, spread, shell, quartal,
power, with nearest-motion voice leading between chords. A setting picks US or Brazilian chord symbols, and letters
(C D E) or solfège (Dó Ré Mi).

---

## 2. Scales, modes and how they feel

- **Brightness of the modes.** Ordered by the line of fifths: Lydian (brightest), Ionian, Mixolydian, Dorian,
  Aeolian, Phrygian, Locrian (darkest). Each step down lowers one scale degree.
- **Temperley & Tan (2013), "Emotional connotations of diatonic modes."** Listeners heard happiness fall as scale
  degrees were lowered: Ionian happiest, Lydian the exception (rated less happy than Ionian, so "dreamy" rather than
  "happy"), and Aeolian and Phrygian the saddest. Later work explains much of it by familiarity, and some by the
  mode's position on the line of fifths ([Eerola & Schutz review, Frontiers](https://www.frontiersin.org/journals/psychology/articles/10.3389/fpsyg.2013.00464/full);
  [2018 follow-up](https://research.uca.ac.uk/7016/1/2018%20-%20The%20Effects%20of%20Mode%2C%20Pitch%2C%20and%20Dynamics%20on%20Valence%20in%20Piano%20Scales%20and%20Chord%20Progressions.pdf)).
- **Major and minor across history:** Horn & Huron, ["On the Changing Use of the Major and Minor Modes 1750–1900"](https://mtosmt.org/issues/mto.15.21.1/mto.15.21.1.horn_huron.php).
- **The caveat:** these are tendencies in Western listeners, not laws. A Phrygian riff is "dark" in techno and
  "festive" in flamenco. The emotion names are a doorway for people who don't read music, not a theory.

→ **in seq4all:** NORMAL mode names every scale by its mood (HAPPY, DREAMY, SUNNY, SOULFUL, SAD, DARK, HAUNTED,
PASSIONATE, BITTERSWEET, SPICY, CHEERFUL, GROOVY, BLUE, ZEN, FLOATY, SUSPENSE...), each with a little MSN-style face.
MUSIC NERD mode uses the real names (Ionian, Lydian, Dorian, harmonic minor, Phrygian dominant, Hirajōshi, whole
tone, octatonic...). The scale list is ordered from bright to dark, so turning the knob is turning the mood.

---

## 3. Melody: motifs, licks and the ornaments that move people

- **Leonard Meyer, *Emotion and Meaning in Music* (1956):** emotion comes from expectations that are delayed or
  denied. Melodic *gap-fill*: a leap tends to be followed by steps in the opposite direction.
- **Eugene Narmour, the implication-realization model:** small intervals imply continuation in the same direction,
  large ones imply reversal.
- **David Huron, *Sweet Anticipation* (2006):** the ITPRA theory (imagination, tension, prediction, reaction,
  appraisal). Predictable music is pleasant, and well-placed surprise is exciting
  ([Five Books](https://fivebooks.com/book/sweet-anticipation-music-and-psychology-expectation-by-david-huron)).
- **John Sloboda, "Music Structure and Emotional Response: Some Empirical Findings"** (*Psychology of Music*
  19(2), 1991). Listeners marked the passages that reliably moved them. **Tears** came most reliably with
  **melodic sequences and appoggiaturas**; **shivers** with **new or unexpected harmonies**
  ([record](https://scilit.com/publications/28754222606c17abaae30191e67bc59d); popular account: [NPR, "The Ballad
  of the Tearful"](https://www.npr.org/2012/02/13/146818461/the-ballad-of-the-tearful-why-some-songs-make-you-cry)).
- **Motif development** (from any composition text): repetition, sequence (the same shape a step higher or lower),
  inversion (upside down), retrograde (backwards), augmentation and diminution (slower and faster), fragmentation.
- **Phrase structure:** antecedent and consequent (question and answer), with the answer ending on the tonic.
- **Ornaments:** appoggiatura (a leaning note on the beat, resolving by step), acciaccatura (a grace note before
  it), trill, mordent, turn. **Fermata:** a held note, time suspended.
- **Licks:** blues (minor pentatonic with the ♭5), bebop enclosures (chromatic approach from above and below), choro
  runs (fast diatonic runs with chromatic passing notes), the 303 acid line (slides, accents, octave jumps), trance
  arpeggio leads, anime-pop melodies over the Royal Road progression.

→ **in seq4all:** the melody engine composes in motifs: a rhythm cell plus a contour, developed by repetition,
sequence, inversion and retrograde, with chord tones on strong beats, passing and neighbour notes between them, and
gap-fill after leaps. Phrases end on chord tones and return home. Tricks: **SIGH** (appoggiatura on the strong
beats, in Sloboda's sense), **ECHO** (melodic sequence), **GLIDE** (legato, portamento), **TRILL** (ornaments),
**NEW IDEA**, **FLIP** (inversion), **RUN** (a scale flourish), and **HOLD** (fermata). The REPEAT knob is
Huron's dial between predictable and surprising.

---

## 4. Rhythm: meter, polyrhythm, clave, breakbeats

- **Polymeter and polyrhythm:** loops of different lengths drift against each other (polymeter: 16 against 12
  steps); different divisions of the same span sound together (polyrhythm: 3 against 2, 4 against 3).
- **Godfried Toussaint, "The Euclidean Algorithm Generates Traditional Musical Rhythms"** (BRIDGES 2005). E(k,n)
  spreads k onsets as evenly as possible over n steps: E(3,8) is the Cuban **tresillo**, E(5,8) the **cinquillo**,
  E(5,16) the **bossa-nova** rhythm, E(5,12) a Venda clapping pattern
  ([paper](https://cgm.cs.mcgill.ca/~godfried/publications/banff.pdf); [overview](https://en.wikipedia.org/wiki/Euclidean_rhythm)).
- **Mark Butler, *Unlocking the Groove* (2006)**, and "Turning the Beat Around" (*Music Theory Online* 7.6):
  rhythm and meter in electronic dance music, from the bar to the DJ set, including metrical dissonance (patterns
  that seem to start somewhere other than the downbeat) ([MTO article](https://mtosmt.org/issues/mto.01.7.6/mto.01.7.6.butler.php)).
- **The Amen break:** seven seconds from "Amen, Brother" by The Winstons (1969), played by **Gregory C. Coleman**.
  Four bars: the beat played twice, a third bar with a delayed snare, and a fourth with a crash. It reached hip hop
  through *Ultimate Breaks and Beats* (1986) and became the bedrock of jungle and drum and bass. Coleman never
  received royalties and died in 2006 ([Wikipedia](https://en.wikipedia.org/wiki/Amen_break);
  [Strikestone](https://strikestone.substack.com/p/seven-seconds-from-virginia-gregory)).
- **The other breaks** of the jungle canon: "Think (About It)" (Lyn Collins, 1972), "Apache" (Incredible Bongo
  Band, 1973), "Funky Drummer" (James Brown, Clyde Stubblefield, 1970), "Hot Pants" (Bobby Byrd), "Impeach the
  President" (The Honey Drippers, 1973), "It's a New Day" (Skull Snaps, 1973), "When the Levee Breaks" (Led
  Zeppelin, John Bonham, 1971).
- **DnB grooves:** the **two-step** (kick on 1, second kick pushed to the "and" of 3, snares on 2 and 4) at
  170–176 BPM, felt at half time around 86–88. Jungle chops the break into slices and rearranges them, keeping
  the kick on 1 and the snares on 2 and 4 under a scatter of ghost notes. Slices used as ghosts, fills and ride
  sit over a steady two-step, nudged a little off the grid to breathe
  ([MusicRadar: six jungle/DnB grooves](https://www.musicradar.com/how-to/how-to-program-6-different-jungle-and-drum-n-bass-grooves);
  [Native Instruments: drum & bass](https://blog.native-instruments.com/drum-and-bass)).

→ **in seq4all:** every sequencer track has its own length (1–64) and rate (including triplets), which gives
polymeter and polyrhythm. EUCLID fills a track with E(k,n), the nerd names the rhythm when it is a known one
(tresillo, cinquillo, bossa), and the normal name is SPREAD. BREAKS plays the breaks above as MIDI drum parts
(approximate transcriptions, credited to their drummers) and the DnB templates. It chops, rolls, reverses and
fills them live, and the 16 white keys play the 16 slices by hand.

---

## 5. Why music makes us feel: from sorrow to the rush of a rave

- **Patrik Juslin, BRECVEMA** (*Musical Emotions Explained*, OUP 2019; Juslin & Västfjäll, *Behavioral and Brain
  Sciences* 2008). Eight mechanisms by which music induces emotion: **B**rain-stem reflex (sudden loud events),
  **R**hythmic entrainment (the body locking to the beat), **E**valuative conditioning, **C**ontagion (we mirror
  the music's "expression"), **V**isual imagery, **E**pisodic memory, **M**usical expectancy, **A**esthetic
  judgement ([2022 study](https://duo.uio.no/bitstream/handle/10852/96023/Juslin%2Bet%2Bal%2B2022.pdf?sequence=1);
  [BBS article](https://www.cambridge.org/core/journals/behavioral-and-brain-sciences/article/abs/emotional-responses-to-music-the-need-to-consider-underlying-mechanisms/DEEDFFC61393C84BB417AE8B132EB34E)).
- **Juslin & Sloboda (eds.), *Handbook of Music and Emotion*** (OUP 2010), described in review as comprehensive and
  up to date ([OUP: *Music and Emotion: Theory and Research*](https://academic.oup.com/book/53643)).
- **Philosophy:** Peter Kivy (*The Corded Shell*: music *expresses* emotion by resembling its contours), Stephen
  Davies (appearance emotionalism), Jerrold Levinson, Jenefer Robinson (*Deeper than Reason*); see the Spitzer &
  Matravers chapter in the [*Oxford Handbook of Western Music and Philosophy*](https://academic.oup.com/edited-volume/34478/chapter/292547968).
  Sorrow in music: sad music is enjoyed because the sadness is felt *at a distance*, without real loss, and as
  being understood.
- **The rush of the drop:** Ragnhild Torvanger Solberg, "Waiting for the Bass to Drop" (SysMus 2014), and **Solberg
  & Dibben, "Peak experiences with electronic dance music" (2019)**: the *breakdown → build-up → drop* routine.
  The build-up reintroduces the music bit by bit with intensifying effects (risers, rolls, filter sweeps), and
  the drop brings back the bass and the bass drum. The drop gave the strongest skin-conductance response, and
  listeners reported intense affect even outside the club
  ([paper](https://eprints.whiterose.ac.uk/145911/1/Solberg%26Dibben2019.pdf);
  [club study](https://journals.gold.ac.uk/index.php/sysmus14/article/view/254)). EEG work finds different brain
  areas active in build-ups and drops, and tension rises through the build-up before an expected drop
  ([Kent study](https://kar.kent.ac.uk/106400/2/Building%20the%20anticipation_Javadi_AAM.pdf)).
- **Simon Reynolds, *Energy Flash*** (1998), the history of rave and its "hardcore continuum"; **Kodwo Eshun**,
  *More Brilliant than the Sun*. The euphoria of the rave as collective entrainment: a crowd moving as one to one
  pulse.

→ **in seq4all:** the SONG page has four energy buttons straight from Solberg's routine: **CALM** (breakdown:
pads, sparse melody, no kick), **GROOVE**, **BUILD** (density, register and rolls rise over 2, 4 or 8 bars, while
a CC sweeps the external synth's filter), and **DROP** (everything back on the downbeat). SURPRISE (deceptive
cadence) is Sloboda's "unexpected harmony → shivers". SIGH (appoggiatura) and ECHO (sequence) are his "tears".
DYNAMICS and ACCENT feed contagion and the brain-stem reflex. Steady, swung grids are for entrainment.

---

## 6. Randomness that still sounds like music

- **The Turing Machine** (Music Thinking Machines, Eurorack): a looping shift register whose bits flip with a set
  probability. At one end of the knob it is locked, at the other it is chaos, and in between it slowly evolves.
- **Markov chains** over scale degrees, from weighted transition tables (stepwise motion more likely than leaps).
- **1/f noise:** Voss & Clarke (*Nature*, 1975) found that pitch and loudness fluctuations in music follow 1/f
  ("pink") statistics. The Voss–McCartney algorithm makes melodies that are neither white-noise random nor
  Brownian-walk dull.
- **Brownian walk** ("drunk"): every step moves a little from the last.
- **Physics sequencers:** Bram Bos's **Rozeta Particles** (iOS): a cloud of notes bouncing between walls, with the
  contact as the note and density, speed, pitch spread and scale as controls
  ([App Store](https://apps.apple.com/app/id1292546479)). Also Physicles and MIDIx.

→ **in seq4all:** DICE has TURING, MARKOV, PINK 1/f, DRUNK, RAIN and CHORD DICE, all quantised to the mood/scale,
with LOCK (the Turing knob), DENSITY, RANGE and LENGTH. BUBBLES is a real 2-D physics box: gravity, bounce, wind,
magnet, pegs (a Galton board), particle types with their own sound roles, and an IN TIME switch that snaps bounces
to the beat. Anything a generator plays can be **captured** into a sequencer track with REC.

---

## 7. The FM-1 firmware scene (GitHub stars, Dec 7 2026)

| Firmware | ★ | What players like |
| --- | --- | --- |
| [Felucca](https://github.com/hugelton/Felucca) (Hügelton / Leo Kuroshita) | 822 | The base of the scene: multi-engine synth, open BSP |
| [X0X](https://github.com/charlesvestal/fm1-x0x) (Charles Vestal) | 276 | 909/808/2×303 groovebox, TB-3PO line generator, a **breakbeat player**, song mode, parts that drift with their own lengths |
| [Skiff](https://github.com/illuminus5/skiff) | 236 | 6 tracks, 64 steps, chords, notes that overlap, **ratchets, trig conditions, parameter locks**, scenes, a **performance layer**, chord follow, "a screen that shows what every control does", MIDI out of everything |
| [Clipper](https://github.com/isod89/clipper-fm1) | 96 | Synth with modulation matrix, arpeggiator, undo/compare, morph |
| [Hortator](https://github.com/DeadActive/hortator) | 77 | Drum machine: per-step accent/PROB/RATCH/NUDGE, fills, **MOTION** (knob recording), **Grids**, **PERFORM** on a held button (repeat, reverse, tape stop, freeze) |
| [fm1-dock](https://github.com/joakimeriksson/fm1-dock) | 76 | Several firmwares as modules in flash slots |
| [fm1-t1](https://github.com/tensor-programming/fm1-t1) | 3 | Torso T-1-style (Euclidean / algorithmic) sequencing |

The most-loved ideas are performance layers you hold, loops of their own lengths, conditions and ratchets, knob
recording, and screens that explain the controls.

→ **in seq4all:** the 8 TRICKS (FX, SEL, ENV, LFO, EDIT, GLO, ARP, SEQ) work the same way in every mode. Tap to
latch, hold for a moment's effect, and turn K1–K4 while holding to shape it; nothing is destroyed until you
commit. HOME held shows the map of the page. Every page's bottom bar shows what K1–K4 do.

**Platform:** seq4all runs on [fm1-base](https://github.com/charlesvestal/fm1-base) (MPL-2.0, Charles Vestal) on
[felucca-bsp](https://github.com/hugelton/felucca-bsp). It provides USB-MIDI, Bluetooth MIDI (peripheral and
central: the FM-1 can connect to a BLE-MIDI synth or a WIDI-type adapter itself), USB host (a USB-MIDI synth
plugged straight into the FM-1 through a powered hub), the store, and a 1 kHz tick. M-VAVE's own
[FM-1 Open](https://github.com/m-vave/fm1_open) SDK was studied too. It builds only on Windows with JieLi's
toolchain, while fm1-base builds on Linux (and so on GitHub Actions).

---

## 8. Frutiger Aero

The look of roughly 2004–2013 (Windows Vista/7, Frutiger type, MSN Messenger, Wii, early iPhone): sky and water,
glossy glass, bubbles, lens flares, green hills, aurora gradients, chrome, translucent panels with a white shine on
the top half. The decks4all work (Dec 2026, after the CARI archive and the Aesthetics Wiki) applies here too:
vector drawing only (no images, no rights questions), saturated sky, turquoise and grass, glass bubbles with a
highlight, glossy jelly shapes, MSN-style emoticons.

→ **in seq4all:** 8 themes (AERO SKY, AQUA, BLOSSOM, LIME FIZZ, SUNSET VISTA, NIGHT AURORA, BUBBLEGUM, NEON
for dark clubs) and one HIGH CONTRAST. Everything is drawn in code at 240×240: glass pills, bubbles with
highlights and rims, gradients, sparkles, and mood faces for the scales.
