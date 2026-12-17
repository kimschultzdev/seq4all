# seq4all -- a MIDI sequencer firmware for the M-VAVE FM-1 (GPL-3.0-or-later, Kim Schultz)
# make sim     the simulator (virtual time, PNG screenshots, a MIDI log)
# make test    unit tests + a smoke run
# make shots   screenshots of every page into shots/
# make fuzz    8 long random sessions under address + undefined-behaviour checks: no crash, no stuck note
# make fm1check   the core needs nothing the FM-1 lacks (no libm; of libc only memcpy, memset, memcmp)
# The firmware itself is built by fm1-base: see docs/BUILDING.md.
VERSION = 0.11
CC ?= cc
CFLAGS ?= -O2 -g
CFLAGS += -std=c11 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Isrc/core -Isrc/ui
CORE = $(wildcard src/core/*.c) $(wildcard src/ui/*.c)

all: sim

build/seq4all-sim: $(CORE) platform/sim/sim.c $(wildcard src/core/*.h src/ui/*.h) Makefile
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $(CORE) platform/sim/sim.c -lz -lm

sim: build/seq4all-sim

# the simulator with address + undefined-behaviour checks, for the fuzz run (make fuzz)
build/seq4all-asan: $(CORE) platform/sim/sim.c $(wildcard src/core/*.h src/ui/*.h) Makefile
	@mkdir -p build
	$(CC) -std=c11 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer \
	  -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Isrc/core -Isrc/ui -o $@ $(CORE) platform/sim/sim.c -lz -lm

fuzz: build/seq4all-asan
	for s in 1 2 3 4 5 6 7 8; do rm -rf build/fuzzdata; S4A_FUZZ=$$s S4A_MS=600000 S4A_DATA=build/fuzzdata ./build/seq4all-asan || exit 1; done

# the core compiled alone, as fm1-base compiles it (-fno-builtin): all it may need from outside is the pf_* functions
# (app/app.c) and the three libc functions the FM-1 has
fm1check:
	@rm -rf build/fm1check && mkdir -p build/fm1check
	@for f in $(CORE); do $(CC) -std=c99 -O2 -fno-builtin -ffp-contract=off -fno-stack-protector -D_FORTIFY_SOURCE=0 -w \
	  -Isrc/core -Isrc/ui -c $$f -o build/fm1check/$$(basename $$f .c).o || exit 1; done
	@nm -g build/fm1check/*.o | awk '$$1=="U"{print $$2}' | sed 's/^_//' | sort -u > build/fm1check/needs.txt
	@nm -g build/fm1check/*.o | awk 'NF==3 && $$2!="U"{print $$3}' | sed 's/^_//' | sort -u > build/fm1check/has.txt
	@comm -23 build/fm1check/needs.txt build/fm1check/has.txt | grep -vE '^(pf_[a-z_]+|memcpy|memset|memcmp)$$' \
	  > build/fm1check/missing.txt || true
	@if [ -s build/fm1check/missing.txt ]; then echo "fm1check: the FM-1 has none of these:"; cat build/fm1check/missing.txt; exit 1; fi
	@echo "fm1check: ok (the core needs only pf_*, memcpy, memset, memcmp)"

build/tests: $(CORE) tests/tests.c platform/sim/stub_pf.c
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $(CORE) tests/tests.c platform/sim/stub_pf.c -lm

test: build/tests build/seq4all-sim
	./build/tests
	S4A_SCRIPT="1500:tap=PLAY,4000:tap=PLAY" S4A_MS=4500 S4A_DATA=build/testdata ./build/seq4all-sim

shots: build/seq4all-sim
	@mkdir -p shots
	sh tools/shots.sh

clean:
	rm -rf build dist shots

.PHONY: all sim test shots clean fuzz fm1check
