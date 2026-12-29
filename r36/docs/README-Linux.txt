seq4all @VERSION@ -- Linux x86_64
by Kim Schultz  -  @kimschultz.jpg  -  kimschultz.com.br

A MIDI sequencer. It makes no sound of its own: it plays your synths over raw
ALSA MIDI (/dev/snd/midiC*D*).

RUN
  ./seq4all.sh
  ./install-desktop-entry.sh adds it to your applications menu.

NEEDS
  SDL2 (libsdl2-2.0-0 / SDL2 / sdl2 package) and glibc 2.27 or newer
  (Ubuntu 18.04, Debian 10, Fedora 28 ...).

INTO A DAW ON THE SAME COMPUTER
  sudo modprobe snd-virmidi   makes virtual ports; choose one in seq4all
  (SETTINGS > MIDI OUT) and connect the DAW to it.

CONTROLS
  Keyboard: arrows = D-pad, Z X S A = A B X Y, Q W = L1 R1, 1 2 = L2 R2,
  3 4 = L3 R3, Enter = START, left Shift = SELECT, F11 full screen, Esc quit.
  IJKL and TFGH are the two sticks.
  A gamepad works by position: right = A, bottom = B, top = X, left = Y.
  Mouse and touch reach everything: click it, drag a dial up and down, use
  the arrows beside a value. EDIT and PROJECT are at the foot of the window.
  Hold SELECT (this tab) or START (the project) to see what every button does.
  Full list: BUTTONS.txt

FILES
  ~/.local/share/seq4all/
