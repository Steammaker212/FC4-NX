#!/bin/sh
# Clock ladder on the console: for each CPU/GPU/MEM triple, a sys-clk profile for the Far Cry 4 forwarder only
# (the user's other titles untouched; the original config.ini restored at the end), then one bench run.
# usage: tools/fc4_clock_ladder.sh <katamari.toml> <cpu/gpu/mem> [<cpu/gpu/mem> ...]
# LADDER_TAG=x_ prefixes the run folders (out/switch_runs/bench/x_clk_...).
cd "$(dirname "$0")/.."
SW="C:/Python315/python.exe -I ../_tools/nx-autodev-0.9.0/src/nx-autodev-0.9.0/tools/swkit.py --console fc4"
TID=05E14C7C68D6E000
ORIG=out/sd-backup/sys-clk.config.ini
TOML=$1; shift
[ -f "$ORIG" ] || $SW get config/sys-clk/config.ini "$ORIG" >/dev/null
for c in "$@"; do
  cpu=${c%%/*}; rest=${c#*/}; gpu=${rest%%/*}; mem=${rest#*/}
  cfg=out/switch_runs/bench/${LADDER_TAG}sysclk_$cpu-$gpu-$mem.ini
  { cat "$ORIG"; printf '\n; fc4-nx clock ladder (temporary)\n[%s]\n' $TID
    for m in handheld handheld_charging; do printf '%s_cpu=%s\n%s_gpu=%s\n%s_mem=%s\n' $m $cpu $m $gpu $m $mem; done; } > "$cfg"
  $SW put "$cfg" config/sys-clk/config.ini >/dev/null
  sh tools/fc4_console_bench.sh "$TOML" "${LADDER_TAG}clk_$cpu-$gpu-$mem" | tail -1 | sed "s#^#$c: #"
  grep "clocks:" "out/switch_runs/bench/${LADDER_TAG}clk_$cpu-$gpu-$mem/rex_profile.log" | tail -1 | grep -o "CPU [0-9.]* MHz, GPU [0-9.]* MHz, memory [0-9.]* MHz"
done
$SW put "$ORIG" config/sys-clk/config.ini >/dev/null && echo "sys-clk config restored"
