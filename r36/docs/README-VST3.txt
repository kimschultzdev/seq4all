seq4all @VERSION@ -- VST3 instrument
by Kim Schultz  -  @kimschultz.jpg  -  kimschultz.com.br

A MIDI sequencer inside your DAW. It makes no sound of its own: it follows the
DAW's play button, tempo and position, and sends its notes to other tracks.

INSTALL: copy seq4all.vst3 (all of it) into
  macOS     ~/Library/Audio/Plug-Ins/VST3/
  Windows   C:\Program Files\Common Files\VST3\
  Linux     ~/.vst3/
and let the DAW scan its plug-ins again.
  macOS: the plug-in is not notarised. If the DAW does not list it, run this
  once in Terminal, and scan again:
    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/seq4all.vst3

USE
  Put it on an instrument track. On each track with a synth, choose the seq4all
  track as the MIDI input. The channels, unless you change them:
    1 PERFORM and MELODY   2 bass   3 HARMONY   4 PARTICLES   5 ALEATORIC
    10 drums (STEPS and BREAKBEAT)

  - Press play in the DAW. START here only starts seq4all by itself while the
    DAW stands still.
  - SONG lies on the DAW's timeline: bar 9 there is bar 9 of the song. Switch
    SONG off to let every tab play all the time.
  - The tempo is the DAW's.
  - Notes on the plug-in's own track play PERFORM's pads (36 to 43), as long as
    PERFORM is open. Only notes come in, no knobs.
  - Everything is saved in the DAW's project, the eight PROJECTS slots too.
  - Several seq4alls in one project do not disturb each other.

KEYS, after a click in the window
  arrows = D-pad, Z X S A = A B X Y, Q W = L1 R1, 1 2 = L2 R2, 3 4 = L3 R3,
  Enter = START, Shift = SELECT. Space stays with the DAW.
  Hold SELECT or START to see what every button does. Full list: BUTTONS.txt
