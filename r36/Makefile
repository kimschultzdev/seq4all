# seq4all R36: the seq4all engine (src/core) recompiled for Linux handhelds with a new controller-first UI.
#   make host       desktop build     build/seq4all.host
#   make aarch64    handheld binary   build/seq4all.aarch64   (zig cc, glibc 2.29, Cortex-A35, SDL2 from CROSS)
#   make port       PortMaster zip    dist/seq4all-<v>-PortMaster.zip
#   make macos | windows | linux | switch | vst3 | android     the other downloads, into dist/ (platform/package.sh)
#   make dist       all of them
#   make test       every button, page, file and the clock, against a build that logs its MIDI
#   make shots      the UI at 720x720 and other shapes, into shots/
#   make sd         copy the port onto a card/SSD (SDCARD=...)

VERSION := $(shell sed -n 's/^.define R36_VERSION "\(.*\)"/\1/p' r36.h)
ROOT    := ..
CORE    := $(filter-out $(ROOT)/src/core/app.c,$(wildcard $(ROOT)/src/core/*.c)) $(wildcard $(ROOT)/src/ui/*.c)
UNAME := $(shell uname -s)
LOCAL_BASE := main.c draw.c shell.c config.c input.c layers.c pointer.c ui.c tabs.c perform.c engine_tab.c engine_view.c song_form.c settings_tab.c theme.c kit.c midi_map.c
ifeq ($(UNAME),Darwin)
  MIDI_HOST := midi_mac.c
  HOST_FRAMEWORKS := -framework CoreMIDI -framework CoreFoundation
else
  MIDI_HOST := midi.c
  HOST_FRAMEWORKS :=
endif
LOCAL   := $(LOCAL_BASE) $(MIDI_HOST)
LOCAL_LINUX := $(LOCAL_BASE) midi.c
HDR     := build/gen/fonts_data.h $(wildcard *.h *.inc) $(wildcard $(ROOT)/src/core/*.h $(ROOT)/src/ui/*.h)
CROSS   ?= cross
SDCARD  ?= /Volumes/STORAGE/games-internal/roms/ports
PY      ?= python3
ZIG     ?= $(shell command -v zig 2>/dev/null || ($(PY) -c "import ziglang" 2>/dev/null && echo "$(PY) -m ziglang"))
WARN    := -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -Wno-unused-variable -Wno-sign-compare \
           -Wno-missing-field-initializers -Wno-unused-but-set-variable
INC     := -I. -Ibuild/gen -I$(ROOT)/src/core -I$(ROOT)/src/ui -Ithird_party
FLAGS   := -std=gnu11 -O2 -g -DS4A_VIEW $(WARN) $(INC)

build/gen/fonts_data.h: tools/fonts.py $(wildcard assets/fonts/*.ttf)
	@mkdir -p build/gen
	$(PY) tools/fonts.py $@

.PHONY: all host test test-vst3 aarch64 port sd shots clean check macos windows linux switch vst3 android dist print-src print-cflags

all: host

build/seq4all.host: $(LOCAL) $(CORE) $(HDR) Makefile
	@mkdir -p build
	$(CC) $(FLAGS) -rdynamic $(shell sdl2-config --cflags) -o $@ $(LOCAL) $(CORE) $(shell sdl2-config --libs) $(HOST_FRAMEWORKS) -lm -lpthread

host: build/seq4all.host

# the same app with a MIDI port that writes a log, for the tests
build/seq4all.test: $(LOCAL_BASE) tests/midi_log.c $(CORE) $(HDR) Makefile
	@mkdir -p build
	$(CC) $(FLAGS) $(TESTFLAGS) $(shell sdl2-config --cflags) -o $@ $(LOCAL_BASE) tests/midi_log.c $(CORE) $(shell sdl2-config --libs) -lm -lpthread

test: build/seq4all.test
	$(PY) tests/run.py build/seq4all.test

# the packaged Mac plug-in in a small DAW, on both chips, and its window (Linux and Windows: vst3/tests/window_*.c)
VST3BIN := build/pkg/vst3/macos/seq4all.vst3/Contents/MacOS/seq4all
test-vst3:
	@test -f $(VST3BIN) || platform/package.sh vst3
	@mkdir -p build/vst3 build/look
	for a in arm64 x86_64; do $(CC) -arch $$a -std=gnu11 -O1 -w -Ithird_party -o build/vst3/daw-$$a vst3/tests/daw.c -lm -lpthread && build/vst3/daw-$$a $(VST3BIN) || exit 1; done
	$(CC) -std=gnu11 -O1 -w -Ithird_party -framework Cocoa -o build/vst3/window_mac vst3/tests/window_mac.m && build/vst3/window_mac $(VST3BIN) build/look

build/seq4all.aarch64: $(LOCAL_LINUX) $(CORE) $(HDR) Makefile
	@mkdir -p build
	@test -n "$(ZIG)" || (echo "needs zig: pip3 install ziglang"; exit 1)
	@test -f "$(CROSS)/lib/libSDL2.so" || ln -sf libSDL2-2.0.so.0 "$(CROSS)/lib/libSDL2.so"
	ZIG_GLOBAL_CACHE_DIR="$(CURDIR)/build/zig-cache" ZIG_LOCAL_CACHE_DIR="$(CURDIR)/build/zig-cache" $(ZIG) cc -target aarch64-linux-gnu.2.29 -mcpu=cortex_a35 -std=gnu11 -O2 -DS4A_VIEW $(WARN) $(INC) \
	  -I$(CROSS)/include -I$(CROSS)/include/SDL2 -D_REENTRANT -o $@ $(LOCAL_LINUX) $(CORE) \
	  -L$(CROSS)/lib -lSDL2 -lm -lpthread -s

aarch64: build/seq4all.aarch64

# the downloads. macos needs this to be a Mac; switch needs Docker
macos windows linux switch vst3 android:
	platform/package.sh $@

dist: port macos windows linux switch vst3 android

print-src:
	@echo $(LOCAL_BASE) $(CORE)
print-cflags:
	@echo -std=gnu11 -DS4A_VIEW $(WARN) $(INC)

port: build/seq4all.aarch64
	rm -rf build/port && mkdir -p build/port/seq4all/licenses dist
	cp port/seq4all.sh build/port/
	cp build/seq4all.aarch64 build/port/seq4all/seq4all.aarch64
	cp port/seq4all/port.json port/seq4all/CONTROLS.md port/seq4all/CREDITS.txt port/seq4all/cover.png port/seq4all/pad.conf.example docs/BUTTONS.txt build/port/seq4all/
	cp assets/fonts/Barlow-OFL.txt $(CROSS)/LICENSE-SDL2.txt build/port/seq4all/licenses/
	cp $(ROOT)/LICENSE build/port/seq4all/licenses/seq4all-GPL-3.0.txt
	chmod 755 build/port/seq4all.sh build/port/seq4all/seq4all.aarch64
	cd build/port && rm -f ../../dist/seq4all-$(VERSION)-PortMaster.zip && zip -qrX ../../dist/seq4all-$(VERSION)-PortMaster.zip seq4all.sh seq4all
	@ls -l dist/seq4all-$(VERSION)-PortMaster.zip

sd: port
	cp -X build/port/seq4all.sh "$(SDCARD)/"
	mkdir -p "$(SDCARD)/seq4all"
	cp -RX build/port/seq4all/ "$(SDCARD)/seq4all/"
	find "$(SDCARD)/seq4all" -name "._*" -delete
	sync

check: build/seq4all.host
	SDL_VIDEODRIVER=dummy S4A_DATA=build/testdata S4A_MIDI_IN=none S4A_MIDI_OUT=none S4A_SECONDS=4 \
	  S4A_SCRIPT="400:tap=A,900:tab=2,1400:tap=START,2200:shot=build/check.png" ./build/seq4all.host

shots: build/seq4all.host
	@mkdir -p shots
	$(PY) tools/shots.py build/seq4all.host shots

clean:
	rm -rf build dist shots
