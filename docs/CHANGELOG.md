# Changelog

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
