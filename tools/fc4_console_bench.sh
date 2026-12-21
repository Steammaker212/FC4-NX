#!/bin/sh
# One scripted console benchmark (nx-autodev): upload a katamari.toml, start the game into the campaign
# (Continue (Offline)), stand 20 s, pan the camera 24 s, close the game, pull the logs, print the fps.
# usage: tools/fc4_console_bench.sh <katamari.toml> <label>
# The toml needs input_switch_handheld_last = true (the virtual pad is player 1, the one with the profile).
set -e
cd "$(dirname "$0")/.."
TOML=$1; LABEL=$2
OUT=out/switch_runs/bench/$LABEL
SW="C:/Python315/python.exe -I ../_tools/nx-autodev-0.9.0/src/nx-autodev-0.9.0/tools/swkit.py --console fc4"
mkdir -p "$OUT"
p() { $SW press "$@" >/dev/null; }
close_game() { p HOME; sleep 2; p X; sleep 1.5; p A; sleep 3; }
close_game
$SW put "$TOML" switch/fc4-nx/katamari.toml >/dev/null
cp "$TOML" "$OUT/katamari.toml"
sh tools/fc4_console_launch.sh "$OUT" >/dev/null
p DDOWN; sleep 0.6; p B                       # Continue (Offline)
sleep 50; $SW shot "$OUT/g0.jpg" >/dev/null   # in the world
sleep 20; $SW shot "$OUT/g1.jpg" >/dev/null
for i in 1 2 3 4 5 6; do $SW stick RIGHT 20000 0 --ms 4000 >/dev/null; done
$SW shot "$OUT/g2.jpg" >/dev/null
close_game
for f in fc4.log logs/rex/rex_profile.log logs/rex/rex_stderr.log; do
  $SW get "switch/fc4-nx/$f" "$OUT/$(basename $f)" >/dev/null || true
done
echo "== $LABEL"
grep "^====" "$OUT/rex_profile.log" | sed -E 's/.*\| game ([0-9.]+) fps.*/\1/' | tr '\n' ' '; echo
grep -o "[0-9.]* game frames ([0-9.]* fps), render thread busy [0-9.]* ms a frame ([0-9]* frames), GPU [0-9.]* ms" "$OUT/fc4.log" | tail -8
