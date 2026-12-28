# seq4all R36: the seq4all engine (src/core) recompiled for Linux handhelds with a new controller-first UI.
#   make host       desktop build     build/seq4all.host
#   make aarch64    handheld binary   build/seq4all.aarch64   (zig cc, glibc 2.29, Cortex-A35, SDL2 from CROSS)
#   make port       PortMaster zip    dist/seq4all-r36-<v>.zip
#   make sd         copy it onto a card/SSD (SDCARD=...)
#   make shots      the UI at 720x720 and other shapes, into shots/

VERSION := 0.12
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

.PHONY: all host test aarch64 port sd shots clean check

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

build/seq4all.aarch64: $(LOCAL) $(CORE) $(HDR) Makefile
	@mkdir -p build
	@test -n "$(ZIG)" || (echo "needs zig: pip3 install ziglang"; exit 1)
	@test -f "$(CROSS)/lib/libSDL2.so" || ln -sf libSDL2-2.0.so.0 "$(CROSS)/lib/libSDL2.so"
	ZIG_GLOBAL_CACHE_DIR="$(CURDIR)/build/zig-cache" ZIG_LOCAL_CACHE_DIR="$(CURDIR)/build/zig-cache" $(ZIG) cc -target aarch64-linux-gnu.2.29 -mcpu=cortex_a35 -std=gnu11 -O2 -DS4A_VIEW $(WARN) $(INC) \
	  -I$(CROSS)/include -I$(CROSS)/include/SDL2 -D_REENTRANT -o $@ $(LOCAL_LINUX) $(CORE) \
	  -L$(CROSS)/lib -lSDL2 -lm -lpthread -s

aarch64: build/seq4all.aarch64

macapp: build/seq4all.host
	rm -rf dist/seq4all.app dist/seq4all-macos-arm64.zip
	mkdir -p dist/seq4all.app/Contents/MacOS dist/seq4all.app/Contents/Frameworks dist/seq4all.app/Contents/Resources/fonts
	cp build/seq4all.host dist/seq4all.app/Contents/MacOS/seq4all
	cp assets/fonts/*.ttf assets/fonts/Barlow-OFL.txt dist/seq4all.app/Contents/Resources/fonts/
	cp -p /opt/homebrew/opt/sdl2-compat/lib/libSDL2-2.0.0.dylib dist/seq4all.app/Contents/Frameworks/
	cp -L /opt/homebrew/opt/sdl3/lib/libSDL3.dylib dist/seq4all.app/Contents/Frameworks/
	OLD=$$(otool -L dist/seq4all.app/Contents/MacOS/seq4all | awk '/libSDL2-2.0.0.dylib/{print $$1; exit}'); \
	  install_name_tool -change "$$OLD" @executable_path/../Frameworks/libSDL2-2.0.0.dylib dist/seq4all.app/Contents/MacOS/seq4all; \
	  install_name_tool -add_rpath @executable_path/../Frameworks dist/seq4all.app/Contents/MacOS/seq4all 2>/dev/null || true
	cp port/seq4all/cover.png dist/seq4all.app/Contents/Resources/cover.png
	printf '%s\n' '<?xml version="1.0" encoding="UTF-8"?>' \
	  '<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">' \
	  '<plist version="1.0"><dict>' \
	  '<key>CFBundleExecutable</key><string>seq4all</string>' \
	  '<key>CFBundleIdentifier</key><string>br.com.kimschultz.seq4all</string>' \
	  '<key>CFBundleName</key><string>seq4all</string>' \
	  '<key>CFBundleDisplayName</key><string>seq4all</string>' \
	  '<key>CFBundlePackageType</key><string>APPL</string>' \
	  '<key>CFBundleShortVersionString</key><string>$(VERSION)</string>' \
	  '<key>CFBundleVersion</key><string>$(VERSION)</string>' \
	  '<key>LSMinimumSystemVersion</key><string>11.0</string>' \
	  '<key>NSHighResolutionCapable</key><true/>' \
	  '<key>NSPrincipalClass</key><string>NSApplication</string>' \
	  '</dict></plist>' > dist/seq4all.app/Contents/Info.plist
	xattr -cr dist/seq4all.app 2>/dev/null || true
	codesign --force --deep --sign - dist/seq4all.app
	rm -rf dist/seq4all-macos
	mkdir -p dist/seq4all-macos
	cp -R dist/seq4all.app dist/seq4all-macos/
	cp docs/MACOS.txt dist/seq4all-macos/README-MACOS.txt
	cp docs/BUTTONS.txt dist/seq4all-macos/BUTTONS.txt
	ditto -c -k --sequesterRsrc --keepParent dist/seq4all-macos dist/seq4all-macos-arm64.zip
	@echo "macOS app: dist/seq4all.app (zip dist/seq4all-macos-arm64.zip)"

port: build/seq4all.aarch64
	rm -rf build/port && mkdir -p build/port/seq4all/fonts dist
	cp port/seq4all.sh build/port/
	cp build/seq4all.aarch64 build/port/seq4all/seq4all.aarch64
	cp port/seq4all/port.json port/seq4all/CONTROLS.md port/seq4all/BUTTONS.txt port/seq4all/MACOS.txt port/seq4all/CREDITS.txt port/seq4all/cover.png port/seq4all/pad.conf.example build/port/seq4all/
	cp assets/fonts/*.ttf assets/fonts/Barlow-OFL.txt build/port/seq4all/fonts/
	cp $(ROOT)/LICENSE build/port/seq4all/LICENSE-seq4all-GPL3.txt
	chmod 755 build/port/seq4all.sh build/port/seq4all/seq4all.aarch64
	cd build/port && rm -f ../../dist/seq4all-r36-$(VERSION).zip ../../dist/seq4all.zip && zip -qr ../../dist/seq4all-r36-$(VERSION).zip seq4all.sh seq4all && cp ../../dist/seq4all-r36-$(VERSION).zip ../../dist/seq4all.zip
	@ls -l dist/seq4all-r36-$(VERSION).zip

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
