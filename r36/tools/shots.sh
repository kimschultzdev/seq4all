#!/bin/sh
# seq4all R36: screenshots into shots/ without a device. Each tab gets a fresh data dir; the SONG master is
# turned off for the plain engine pages so they can play by themselves.
set -e
BIN=build/seq4all.host
RES=${RES:-720x720}
mkdir -p shots
run() { # name script
    d="build/shots/$1"
    rm -rf "$d"
    mkdir -p "$d"
    SDL_VIDEODRIVER=dummy S4A_RES="$RES" S4A_DATA="$d" S4A_MIDI_IN=none S4A_MIDI_OUT=none \
        S4A_SECONDS=4 S4A_SCRIPT="$2" "$BIN" >/dev/null 2>&1
}
master_off="200:tab=1,300:down=SELECT,400:down=A,500:up=A,600:up=SELECT"
run perform "300:down=L2,400:down=B,1000:shot=shots/perform.png,1300:up=B,1400:up=L2"
run song "300:tab=1,400:tap=DOWN,500:tap=DOWN,700:tap=A,2800:shot=shots/song.png"
run steps "$master_off,700:tab=2,900:down=START,1000:up=START,3000:shot=shots/steps.png"
run particles "$master_off,700:tab=3,900:down=START,1000:up=START,1600:down=A,1700:up=A,3000:shot=shots/particles.png"
run moods "$master_off,700:tab=4,900:down=START,1000:up=START,3000:shot=shots/harmony.png"
run tunes "$master_off,700:tab=5,900:down=START,1000:up=START,3000:shot=shots/melody.png"
run dice "$master_off,700:tab=6,900:down=START,1000:up=START,3000:shot=shots/dice.png"
run settings "200:tab=7,900:shot=shots/settings.png"
run tabs "200:tab=7,400:tap=DOWN,500:tap=DOWN,600:tap=DOWN,800:tap=A,1200:shot=shots/tabs.png"
echo "shots/ written at $RES"
