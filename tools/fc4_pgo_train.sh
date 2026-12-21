#!/bin/sh
# One scripted PGO training session on the console (nx-autodev) with the instrumented NRO already on the SD
# (-DBANJO_PGO=generate): boot, title, menu, Continue (Offline), loading, then several minutes of play (walk,
# sprint, pan, look up and down), HOME (the focus loss dumps pgo/banjo_pgo_<N>.stream), close.
# usage: tools/fc4_pgo_train.sh <label> [play rounds]
# Afterwards: pull the new streams and run tools/pgo_merge.py (see banjo_pgo.cpp).
cd "$(dirname "$0")/.."
LABEL=$1; ROUNDS=${2:-6}
OUT=out/switch_runs/pgo/$LABEL
SW="C:/Python315/python.exe -I ../_tools/nx-autodev-0.9.0/src/nx-autodev-0.9.0/tools/swkit.py --console fc4"
mkdir -p "$OUT"
p() { $SW press "$@" >/dev/null; }
st() { $SW stick "$@" >/dev/null; }
sh tools/fc4_console_launch.sh "$OUT" >/dev/null
p DDOWN; sleep 0.6; p B                         # Continue (Offline)
sleep 120; $SW shot "$OUT/g0.jpg" >/dev/null    # the instrumented build loads slower
for r in $(seq 1 "$ROUNDS"); do
  st RIGHT 32000 0 --ms $((700 * r))            # turn a different way each round
  st LEFT 0 32000 --ms 8000                      # walk forward
  p LSTICK; st LEFT 0 32000 --ms 6000            # sprint (L3)
  st RIGHT 24000 0 --ms 5000                     # pan right
  st RIGHT 0 15000 --ms 1500; st RIGHT 0 -15000 --ms 1500   # look up, down
  st LEFT -20000 20000 --ms 5000                 # strafe left forward
  st RIGHT -24000 0 --ms 5000                    # pan left
  $SW shot "$OUT/r$r.jpg" >/dev/null
done
p HOME; sleep 45                                 # focus loss: the stream dump (large, through a .tmp)
p X; sleep 1.5; p A; sleep 5                     # close (exit dumps again)
echo "trained $LABEL"
