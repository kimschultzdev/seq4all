#!/bin/sh
# seq4all: screenshots of every page, both word modes and every theme, from the simulator (make shots).
#   sh tools/shots.sh [out_dir]      (default: shots/)
# Keys in scripts are key numbers 0..26 (F3..G5); white keys 0 2 4 6 7 9 11 12 open the hub's modes.
set -e
OUT=${1:-shots}
SIM=./build/seq4all-sim
mkdir -p "$OUT"
run() {   # run <ms> <script>
	rm -rf build/shotdata
	S4A_DATA=build/shotdata S4A_MS=$1 S4A_SCRIPT="$2" $SIM >/dev/null
}

# boot, the word-mode chooser, the hub
run 2600 "300:shot=$OUT/00_splash.png,1300:shot=$OUT/01_choose.png,1400:turn=K1:1,1500:shot=$OUT/02_choose_nerd.png,1600:turn=K1:-1,1700:tap=PLAY,2500:shot=$OUT/03_hub.png"

# every mode, running, in both word modes
for nerd in 0 1; do
	W=normal; [ $nerd = 1 ] && W=nerd
	run 26000 "1200:tap=PLAY,1300:nerd=$nerd,1500:tapkey=0,1800:tap=PLAY,4000:shot=$OUT/10_steps_$W.png,\
4100:tap=HOME,4300:tapkey=2,6800:shot=$OUT/11_bubbles_$W.png,\
6900:tap=HOME,7100:tapkey=4,9600:shot=$OUT/12_moods_$W.png,\
9700:tap=HOME,9900:tapkey=6,12400:shot=$OUT/13_tunes_$W.png,\
12500:tap=HOME,12700:tapkey=7,15900:shot=$OUT/14_song_$W.png,\
16000:tap=HOME,16200:tapkey=9,19000:shot=$OUT/15_dice_$W.png,\
19100:tap=HOME,19300:tapkey=11,22000:shot=$OUT/16_drummer_$W.png,\
22100:tap=HOME,22300:tapkey=12,22700:shot=$OUT/17_settings_$W.png,\
22800:tap=HOME,23000:shot=$OUT/18_hub_running_$W.png"
done

# STEPS views, a held trick, the help card, a held step
run 9000 "1200:tap=PLAY,1500:tapkey=0,1800:tap=PLAY,3000:press=FX,3400:shot=$OUT/20_steps_trick_held.png,3500:release=FX,\
4000:turn=ALGO:1,4500:shot=$OUT/21_steps_track_view.png,4600:turn=ALGO:1,5000:shot=$OUT/22_steps_roll_view.png,5100:turn=ALGO:1,\
5500:press=HOME,6200:shot=$OUT/23_help.png,6300:release=HOME,6800:key=4,7200:shot=$OUT/24_steps_held_step.png,7300:keyup=4"

# a trick in each generator
run 16000 "1200:tap=PLAY,1500:tapkey=4,1800:tap=PLAY,4500:press=GLO,5000:shot=$OUT/30_moods_trick.png,5100:release=GLO,\
5200:tap=HOME,5400:tapkey=2,7500:press=FX,7600:release=FX,7700:shot=$OUT/31_bubbles_explode.png,\
7800:tap=HOME,8000:tapkey=11,10500:press=ARP,11000:shot=$OUT/32_drummer_stutter.png,11100:release=ARP,\
11200:tap=HOME,11400:tapkey=9,14000:press=SEL,14400:shot=$OUT/33_dice_trick.png,14500:release=SEL"

# settings pages
run 6000 "1200:tap=PLAY,1500:tapkey=12,1900:shot=$OUT/40_set_words.png,2000:turn=PRESET:1,2300:shot=$OUT/41_set_look.png,\
2400:turn=PRESET:1,2700:shot=$OUT/42_set_parts.png,2800:turn=PRESET:1,3100:shot=$OUT/43_set_drums.png,\
3200:turn=PRESET:1,3500:shot=$OUT/44_set_clock.png,3600:turn=PRESET:1,3900:shot=$OUT/45_set_keys.png,\
4000:turn=PRESET:1,4300:shot=$OUT/46_set_connect.png,4400:turn=PRESET:1,4700:shot=$OUT/47_set_about.png,\
4800:tap=SAVE,5200:shot=$OUT/48_projects.png"

# every theme on STEPS and MOODS
t=0
while [ $t -lt 9 ]; do
	run 6500 "1200:tap=PLAY,1300:theme=$t,1500:tapkey=0,1800:tap=PLAY,3500:shot=$OUT/5${t}_theme_steps.png,3600:tap=HOME,3800:tapkey=4,6200:shot=$OUT/5${t}_theme_moods.png"
	t=$((t + 1))
done
echo "screenshots in $OUT/"
