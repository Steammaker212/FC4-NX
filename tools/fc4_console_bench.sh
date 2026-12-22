#!/bin/sh
# One scripted console benchmark (nx-autodev): upload a katamari.toml, start the game into the campaign
# (Continue (Offline)), stand 20 s, pan the camera 24 s, close the game, pull the logs, print the fps.
# usage: tools/fc4_console_bench.sh <katamari.toml> <label>
# FC4_SETTLE=s: the wait after Continue (default 50; a save that opens with a cutscene needs more).
# The toml needs input_switch_handheld_last = true (the virtual pad is player 1, the one with the profile).
set -e
cd "$(dirname "$0")/.."
TOML=$1; LABEL=$2
OUT=out/switch_runs/bench/$LABEL
SW="C:/Python315/python.exe -I ../_tools/nx-autodev-0.9.0/src/nx-autodev-0.9.0/tools/swkit.py --console fc4"
mkdir -p "$OUT"
p() { $SW press "$@" >/dev/null; }
newest_crash() { $SW crashes --newest 1 | grep -o '"name": "[^"]*"'; }
# After a crash the error dialog is up (the title still reported): A is its OK. HOME, X, A there would start the
# game again from the HOME tile, and the new session would overwrite the crashed one's logs.
close_game() {
  if [ "$(newest_crash)" != "$CRASH0" ]; then p A; sleep 3; CRASHED=1
  elif $SW info | grep -q '"title_id"'; then p HOME; sleep 2; p X; sleep 1.5; p A; sleep 3; fi
}
# A title already running is the player's (a run closes its own at the end): leave the console alone.
if [ -z "$FC4_FORCE" ] && $SW info | grep -q '"title_id": "0'; then echo "a title is running: not touching the console (FC4_FORCE=1 closes it)"; exit 4; fi
CRASH0=$(newest_crash)
close_game
CRASH0=$(newest_crash)
$SW put "$TOML" switch/fc4-nx/katamari.toml >/dev/null
cp "$TOML" "$OUT/katamari.toml"
sh tools/fc4_console_launch.sh "$OUT" >/dev/null
p DDOWN; sleep 0.6; p B                       # Continue (Offline)
sleep ${FC4_SETTLE:-50}; $SW shot "$OUT/g0.jpg" >/dev/null   # in the world
sleep 20; $SW shot "$OUT/g1.jpg" >/dev/null
for i in 1 2 3 4 5 6; do $SW stick RIGHT 20000 0 --ms 4000 >/dev/null; done
$SW shot "$OUT/g2.jpg" >/dev/null
CRASHED=0; close_game
[ $CRASHED = 1 ] && { echo "CRASHED"; $SW crashes --newest 1 --fetch "$OUT" >/dev/null; }
for f in fc4.log deko3d.log logs/rex/rex_profile.log logs/rex/rex_stderr.log; do
  $SW get "switch/fc4-nx/$f" "$OUT/$(basename $f)" >/dev/null || true
done
echo "== $LABEL"
grep "^====" "$OUT/rex_profile.log" | sed -E 's/.*\| game ([0-9.]+) fps.*/\1/' | tr '\n' ' '; echo
grep -o "[0-9.]* game frames ([0-9.]* fps), render thread busy [0-9.]* ms a frame ([0-9]* frames), GPU [0-9.]* ms" "$OUT/fc4.log" | tail -8
awk -f tools/fc4_bench_scene.awk "$OUT/fc4.log"
