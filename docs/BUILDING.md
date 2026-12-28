# Building seq4all

## On a computer (Mac or Linux): the simulator and the tests

Needs a C compiler and zlib.

```
make test        # 800+ unit checks, then a short simulator run
make sim         # build/seq4all-sim: virtual time, PNG screenshots, a MIDI log
make shots       # every page, both word modes, every theme, into shots/
make fuzz        # 8 random 10-minute sessions under address + undefined-behaviour checks (no crash, no stuck note)
make fm1check    # the core needs nothing the FM-1 lacks (no libm; of libc only memcpy, memset, memcmp)
```

The simulator is driven by environment variables: `S4A_SCRIPT="1500:tap=PLAY,4000:shot=a.png"`, `S4A_MS`
(how long), `S4A_DATA` (its saved data), `S4A_FUZZ=seed` (random input), `dump=path` in a script (the STEPS data).
See `platform/sim/sim.c` and `tools/shots.sh` for the script commands.

## The app: handheld, macOS, Windows, Linux, Switch, VST3

The app in `r36/` compiles `src/core` with a front-end of its own. From `r36/`:

```
make host       # desktop build
make aarch64    # R36 binary (zig cc, glibc 2.29, Cortex-A35; SDL2 from ../decks4all/cross)
make port       # PortMaster zip in dist/
make dist       # every package (macOS, Windows, Linux, Switch, VST3 too)
make test       # every button on every page
```

See [../r36/README.md](../r36/README.md).

## The firmware: fm1-base

The FM-1 side is `app/` (fm1-base's layout: `app/app.h`, `app/app.c`, `app/fm1.toml`). The core in `src/` is
compiled as fm1-base's separate units (`o2` in fm1.toml) through the `app/src` link, and talks to the platform only
through `src/core/s4a_platform.h`.

fm1-base is the `base/` submodule (`git submodule update --init --recursive` after a clone). On a Mac, once:

```
brew install colima docker fribidi                      # JieLi's tools are Linux x86-64: a small Linux VM runs them
colima start --vm-type vz --vz-rosetta --cpu 2 --memory 2 --disk 12
cd base && sh tools/setup_toolchain.sh --only jieli,ac79-sdk,python    # pinned, hash-checked, into base/.toolchain
uv pip install --python .venv/bin/python mido python-rtmidi            # for the installer
```

Then, from `base/` (colima running):

```
DYLD_FALLBACK_LIBRARY_PATH=/opt/homebrew/lib .venv/bin/python tools/build.py ../app          # ../app/build/seq4all.fwsc
DYLD_FALLBACK_LIBRARY_PATH=/opt/homebrew/lib .venv/bin/python tools/build.py ../app --host   # fm1-base's host simulator
.venv/bin/python tools/fm1_install.py ../app/build/seq4all.fwsc                              # install over USB-MIDI
.venv/bin/python tools/fm1_remote.py screen log crashes                                       # the FM-1's log
```

(`DYLD_FALLBACK_LIBRARY_PATH` lets Pillow find Homebrew's FriBiDi for the fonts.) `colima stop` afterwards frees
the VM's memory; `colima delete` its ~2 GB of disk.

Releases can be built and signed on GitHub instead (fm1-base's `template/.github/workflows/release.yml`, the shared
FM-1 builder), which needs no toolchain on the Mac.

The store: settings, the panel's calibration, Bluetooth bonds and 8 projects of 3 objects each, in flash at
0xAC000..0xDFFFF and 0xFC000 (`app/app.h`, `APP_STORE_MAP`).
