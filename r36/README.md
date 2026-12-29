# seq4all, the app

**The seq4all engine on handhelds, computers and inside a DAW.** The FM-1 firmware's engines in `../src/core` (steps,
particles, harmony, melody, aleatoric, breakbeats) with daw4all's look and button layers. It sends MIDI and makes no sound
of its own. 720x720 is the reference screen; every other size gets its layout from the same grid.

![STEPS](docs/img/steps.png)

## Downloads

From the [latest release](https://github.com/kimschultzdev/seq4all/releases/latest). Each name starts with `seq4all-<version>-`.

| Package | For | MIDI |
| --- | --- | --- |
| `PortMaster.zip` | R36 Ultra and other aarch64 handhelds | USB, raw ALSA |
| `macOS-AppleSilicon.zip`, `macOS-Intel.zip` | macOS 11 or newer | CoreMIDI |
| `Windows-x64.zip` | Windows 10 and 11 | WinMM |
| `Linux-x86_64.tar.gz` | glibc 2.27 or newer, SDL2 | raw ALSA |
| `Android.apk` | Android 8.0 or newer, by touch or with a gamepad | Android's MIDI service: USB, and other apps |
| `Switch.nro` | Nintendo Switch homebrew | none, so no sound |
| `VST3-macOS.zip`, `VST3-Windows-x64.zip`, `VST3-Linux-x86_64.zip` | a DAW | the DAW's tracks |

## Tabs

| | Tab | What it does |
| --- | --- | --- |
| 1 | **PERFORM** | the buttons are eight pads: the scale, its chords, its bass notes |
| 2 | **SONG** | blocks of intro, verse, chorus ... with their length, their energy and the engines that play in them |
| 3 | **STEPS** | 8 tracks of up to 64 steps, each with its own length and speed |
| 4 | **PARTICLES** | a box of balls; every bounce is a note |
| 5 | **HARMONY** | chord progressions |
| 6 | **MELODY** | melodies in the key and over the chords |
| 7 | **ALEATORIC** | chance |
| 8 | **BREAKBEAT** | the Amen and other breaks, cut into slices |
| 9 | **SETTINGS** | tabs, MIDI, buttons, parts, projects, themes |

Each tile says ON, PLAYING or OFF from every page. L1 / R1 change tab, START plays and stops. **Hold SELECT** for the
tab (on / off, channel, octave ...) or **hold START** for the project (tempo, song blocks, settings, panic ...), and a
panel lists what every button does there. The mouse and fingers reach all of it: EDIT and PROJECT at the foot of the
screen are those two layers. Everything else: [docs/BUTTONS.txt](docs/BUTTONS.txt).

| SONG | PARTICLES | SETTINGS |
| --- | --- | --- |
| ![song](docs/img/song.png) | ![particles](docs/img/particles.png) | ![settings](docs/img/settings.png) |

![themes](docs/img/themes.png)

## Android

![BREAKBEAT by touch](docs/img/touch.png)

Everything works by touch; a gamepad works as on the handheld. A USB
synth is found when it is plugged in (the phone needs USB OTG). To play a synth app on the same phone, choose **OTHER
APPS** in SETTINGS > MIDI OUT and `seq4all` as the MIDI input in that app, then come back to seq4all: it plays only while
it is on the screen. Files are in `Android/data/br.com.kimschultz.seq4all/files`.

## Build

```
make host       # this computer:  build/seq4all.host (needs SDL2: sdl2-config)
make aarch64    # handheld:       build/seq4all.aarch64 (zig cc, SDL2 from cross/)
make port       # PortMaster zip
make macos      # both Mac zips (on a Mac)
make windows    # Windows zip
make linux      # Linux tar.gz
make switch     # .nro (needs Docker and devkitPro's image)
make vst3       # the three VST3 zips
make android    # the APK (decks4all's Android tools, or ANDROID_TOOLS=folder; ANDROID_KEYSTORE=key)
make dist       # all of them, into dist/
```

`pip3 install ziglang` gives the cross compiler. The engine files are compiled with `-DS4A_VIEW`, which only adds
read-only snapshots for this UI (`../src/core/s4a_view.h`); the FM-1 build does not define it and is unchanged.

## Test

```
make test       # presses every button on every page, and reads the state and the MIDI back
make test-vst3  # the Mac plug-in in a small DAW, and its window
platform/android/tests/build.sh && platform/android/tests/test_android.py <adb serial> <folder>    # the APK on a device
make shots      # every page as a picture, into shots/
```

`S4A_SCRIPT` drives the app: a comma-separated `ms:command` with `down=`, `up=`, `tap=BUTTON`, `stick=i:value`, `tab=N`,
`click=x:y`, `press=`, `move=`, `release=`, `wheel=x:y:d`, `midi=90 3C 7F`, `state`, `draw`, `shot=file.png` and `quit`.
`S4A_RES` is `WxH`, `S4A_DATA` the folder for settings and projects, `S4A_SECONDS` a time limit, `S4A_MIDI_IN` /
`S4A_MIDI_OUT` `none` or, on Linux, a path (a FIFO works). Add `SDL_VIDEODRIVER=dummy` for no window.

## How it fits together

| File | Does |
| --- | --- |
| `main.c` | the window, the loop, the test script |
| `shell.c` | what the engine asks of its host, the timing thread, projects, autosave |
| `layers.c` | what every button does, per layer. The panel and the hints read the same table |
| `pointer.c` | mouse and touch |
| `ui.c`, `kit.c`, `theme.c`, `draw.c` | what is around the pages; the grid and primitives; the themes; pixels and text |
| `tabs.c` | on and off, channels, octaves, and which page gets an action |
| `perform.c`, `song_form.c`, `engine_tab.c`, `settings_tab.c` | the pages |
| `engine_view.c`, `stage.inc` | an engine's knobs, tricks, settings and picture, from daw4all |
| `midi_map.c` | MIDI in: parser, learned map, THRU, and dropping what comes back from a shared bus |
| `midi.c`, `midi_mac.c`, `midi_win.c`, `midi_android.c`, `midi_none.c` | the ports of each system |
| `vst3/` | the plug-in: `engine.c` stands where `main.c` does, `plugin.c` is the VST3 side, `view_*` the windows |
| `platform/` | packaging, icons, licences |

## Known limits

- USB MIDI only, no Bluetooth. On Android a Bluetooth synth works once another app has opened it.
- The APK is signed with a debug key, and was tested on Android 17 in a virtual machine, not on a phone.
- Nothing is notarised or signed with a paid certificate: macOS and Windows ask once before they run it.
- The Switch build has never been confirmed on a console.
- The VST3 has no parameters to automate, and only notes come in, no controllers.
- SONG decides which engines play and how hard. It does not change their patterns, scale or progression.

## Credits

Engine, app and original firmware: **Kim Schultz** · [@kimschultz.jpg](https://instagram.com/kimschultz.jpg) ·
kimschultz.com.br. On fm1-base (MPL-2.0) by Charles Vestal. Barlow Semi Condensed, SIL OFL. stb, public domain. SDL2,
zlib. Steinberg's VST3 C API, BSD. GPL-3.0-or-later.
