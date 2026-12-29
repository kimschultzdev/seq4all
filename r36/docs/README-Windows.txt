seq4all @VERSION@ -- Windows 10 or 11, 64-bit
by Kim Schultz  -  @kimschultz.jpg  -  kimschultz.com.br

A MIDI sequencer. It makes no sound of its own: it plays your synths and your
DAW over MIDI.

RUN
  Double-click seq4all.exe. Nothing to install. SmartScreen may stop it the
  first time because the app is not signed: "More info" > "Run anyway".

INTO A DAW ON THE SAME PC
  Windows has no virtual MIDI cable of its own; loopMIDI (free) makes one.
  Choose it in seq4all (SETTINGS > MIDI OUT) and in the DAW. Without any synth
  the app plays Windows' own GS synth, which works but is late.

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
  %APPDATA%\seq4all  (or a folder called "data" beside seq4all.exe)
