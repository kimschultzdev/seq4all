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

## The firmware: fm1-base

The FM-1 side is `app/` (fm1-base's layout: `app/app.h`, `app/app.c`, `app/fm1.toml`). The core in `src/` is
compiled as fm1-base's separate units (`o2` in fm1.toml) through the `app/src` link, and talks to the platform only
through `src/core/s4a_platform.h`.

1. Put fm1-base beside the app as a submodule, as its template expects:
   `git submodule add https://github.com/charlesvestal/fm1-base base` (then `git submodule update --init --recursive`).
2. Build: `base/tools/build.py app` gives `app/build/seq4all.fwsc` (needs the JieLi toolchain; fm1-base's README
   has the container and `tools/get_toolchain.sh`). `base/tools/build.py app --host` builds fm1-base's own host
   simulator of the firmware.
3. Install: `python3 base/tools/fm1_install.py app/build/seq4all.fwsc`, or fm1-base's web installer.

Releases can be built and signed on GitHub instead (fm1-base's `template/.github/workflows/release.yml`, the shared
FM-1 builder), which needs no toolchain on the Mac.

The store: settings, the panel's calibration, Bluetooth bonds and 8 projects of 3 objects each, in flash at
0xAC000..0xDFFFF and 0xFC000 (`app/app.h`, `APP_STORE_MAP`).
