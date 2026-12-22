#!/bin/sh
# Scripted console run (nx-autodev): close what runs, start the Far Cry 4 forwarder from HOME (the four-core one made
# with Sphaira, found by its icon: tools/fc4_home_tile.py), wait for the
# title, press start. Needs input_switch_handheld_last = true in the SD katamari.toml (the
# virtual pad is then player 1, the one with the profile). Xbox A is the Switch B (input_xbox_layout).
# usage: tools/fc4_console_launch.sh [shot-dir]
cd "$(dirname "$0")/.."
SW="C:/Python315/python.exe -I ../_tools/nx-autodev-0.9.0/src/nx-autodev-0.9.0/tools/swkit.py --console fc4"
OUT=${1:-out/switch_runs/auto}
mkdir -p "$OUT"
p() { $SW press "$@" >/dev/null; }
p HOME; sleep 2
# Close the running software, if any (without one the A would start the first tile), and wait until it is gone.
if $SW info | grep -q '"title_id": "0'; then
  p X; sleep 1.5; p A
  for i in $(seq 1 15); do sleep 1; $SW info | grep -q '"title_id": "0' || break; done
  sleep 2
fi
p HOME; sleep 1                       # cursor back to the first tile
$SW shot "$OUT/l_home.jpg" >/dev/null
# Only ever start Far Cry 4: its tile found by its icon, and the title checked once something runs.
RIGHT=$(C:/Python315/python.exe tools/fc4_home_tile.py "$OUT/l_home.jpg") || { echo "not launched" >&2; exit 1; }
for i in $(seq 1 "$RIGHT"); do p DRIGHT; sleep 0.4; done
p A; sleep 10
$SW info | grep -q '"title_id": "05E14C7C68D6E000"' || { p HOME; echo "Far Cry 4 did not start" >&2; exit 1; }
sleep 55                              # logos, then the title
$SW shot "$OUT/l_title.jpg" >/dev/null
p B; sleep 8                          # "Press A to start"
$SW shot "$OUT/l_after_start.jpg" >/dev/null
echo launched
