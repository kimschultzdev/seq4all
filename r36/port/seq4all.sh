#!/bin/bash
# PORTMASTER: seq4all.zip, seq4all.sh
# seq4all -- the MIDI sequencer for the M-VAVE FM-1, recompiled for the R36 Ultra: the same engine (steps,
# particles, harmony, melody, aleatoric, breakbeats) with a new controller-first 720x720 UI. No sound of its own:
# it plays your synths and drum machines over USB MIDI.
XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}
if [ -d "/opt/system/Tools/PortMaster/" ]; then controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then controlfolder="$XDG_DATA_HOME/PortMaster"
else controlfolder="/roms/ports/PortMaster"; fi
source "$controlfolder/control.txt"
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="/$directory/ports/seq4all"
BINARY="seq4all.${DEVICE_ARCH:-aarch64}"
cd "$GAMEDIR" || exit 1
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1
echo "== seq4all launcher == $(date)  uptime $(cut -d. -f1 /proc/uptime)s"
echo "CFW=${CFW_NAME} ${CFW_VERSION} device=${DEVICE_NAME} cpu=${DEVICE_CPU} panel=${DISPLAY_WIDTH}x${DISPLAY_HEIGHT}"

# The R36's labels are Nintendo-style: A = east, B = south, X = north, Y = west. The app reads the pad by
# physical position from the firmware's own button map; without the map it opens the pad as an SDL controller.
for p in SOUTH EAST NORTH WEST SELECT START DPAD_UP:UP DPAD_DOWN:DOWN DPAD_LEFT:LEFT DPAD_RIGHT:RIGHT TL:L1 TR:R1 TL2:L2 TR2:R2 THUMBL:L3 THUMBR:R3; do
  src="${p%%:*}"; dst="${p#*:}"
  v="$(eval echo "\${DEVICE_BTN_${src}:-}")"
  [ -n "$v" ] && export "S4A_BTN_${dst}=$v"
done
[ -n "${DEVICE_BTN_SOUTH:-}" ] && export S4A_PAD=native

export S4A_HANDHELD=1
export S4A_DATA="$GAMEDIR/data"
mkdir -p "$S4A_DATA"
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
# optional: a pad.conf beside the program can invert an axis, set the dead zone or a raw button number
[ -f "$GAMEDIR/pad.conf" ] && { set -a; . "$GAMEDIR/pad.conf"; set +a; }

$ESUDO chmod +x "$GAMEDIR/$BINARY"
pm_platform_helper "$GAMEDIR/$BINARY"

./"$BINARY"
echo "[launcher] exit $?"
pm_finish
