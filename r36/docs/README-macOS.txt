seq4all @VERSION@ -- macOS 11 or newer
by Kim Schultz  -  @kimschultz.jpg  -  kimschultz.com.br

A MIDI sequencer. It makes no sound of its own: it plays your synths and your
DAW over CoreMIDI.

RUN
  Drag seq4all.app to Applications. The app is not notarised, so the first
  time macOS refuses it: open it once, then System Settings > Privacy &
  Security > "Open Anyway".

INTO A DAW ON THE SAME MAC
  Open Audio MIDI Setup > Window > Show MIDI Studio, double-click IAC Driver
  and tick "Device is online". Choose the IAC bus in seq4all (SETTINGS > MIDI
  OUT) and as the input of a track in the DAW.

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
  ~/Library/Application Support/seq4all/
