#!/bin/sh
# Scripted console run (nx-autodev): close what runs, open hbmenu from HOME, start the starred "Far Cry 4" (3rd
# entry), wait for the title, press start. Needs input_switch_handheld_last = true in the SD katamari.toml (the
# virtual pad is then player 1, the one with the profile). Xbox A is the Switch B (input_xbox_layout).
# usage: tools/fc4_console_launch.sh [shot-dir]
cd "$(dirname "$0")/.."
SW="C:/Python315/python.exe -I ../_tools/nx-autodev-0.9.0/src/nx-autodev-0.9.0/tools/swkit.py --console fc4"
OUT=${1:-out/switch_runs/auto}
mkdir -p "$OUT"
p() { $SW press "$@" >/dev/null; }
p HOME; sleep 2
p X; sleep 1.5; p A; sleep 3          # close the running software (no-op on HOME without one)
p HOME; sleep 1                       # cursor back to the first tile
$SW shot "$OUT/l_home.jpg" >/dev/null
p A; sleep 7                          # hbmenu (first tile once nothing else is running)
p DRIGHT; sleep 0.4; p DRIGHT; sleep 0.4
$SW shot "$OUT/l_hbmenu.jpg" >/dev/null
p A; sleep 65                         # Far Cry 4: logos, then the title
$SW shot "$OUT/l_title.jpg" >/dev/null
p B; sleep 8                          # "Press A to start"
$SW shot "$OUT/l_after_start.jpg" >/dev/null
echo launched
