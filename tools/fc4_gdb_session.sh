#!/bin/sh
# Start the game into the campaign at the given clocks (a sys-clk profile for the forwarder only), then sample the
# busiest threads with tools/fc4_gdb_sample.py. The user's sys-clk config is restored at the end; the game keeps running.
# usage: tools/fc4_gdb_session.sh <katamari.toml> <cpu/gpu/mem> <label> [samples per thread] [threads]
set -e
cd "$(dirname "$0")/.."
TOML=$1; CLK=$2; LABEL=$3; N=${4:-250}; THREADS=${5:-6}
SW="C:/Python315/python.exe -I ../_tools/nx-autodev-0.9.0/src/nx-autodev-0.9.0/tools/swkit.py --console fc4"
GDB=C:/devkitPro/devkitA64/bin/aarch64-none-elf-gdb.exe
D=out/switch_runs/gdb/$LABEL; mkdir -p "$D"
cpu=${CLK%%/*}; rest=${CLK#*/}; gpu=${rest%%/*}; mem=${rest#*/}
ORIG=out/sd-backup/sys-clk.config.ini
{ cat "$ORIG"; printf '\n; fc4-nx gdb session (temporary)\n[05E14C7C68D6E000]\n'
  for m in handheld handheld_charging; do printf '%s_cpu=%s\n%s_gpu=%s\n%s_mem=%s\n' $m $cpu $m $gpu $m $mem; done; } > "$D/sysclk.ini"
trap '$SW put "$ORIG" config/sys-clk/config.ini >/dev/null' EXIT  # restored on a failure too
$SW put "$D/sysclk.ini" config/sys-clk/config.ini >/dev/null
$SW put "$TOML" switch/fc4-nx/katamari.toml >/dev/null
sh tools/fc4_console_launch.sh "$D" >/dev/null
$SW press DDOWN >/dev/null; sleep 0.6; $SW press B >/dev/null; sleep ${FC4_SETTLE:-80}
$SW get switch/fc4-nx/logs/rex/rex_profile.log "$D/rex_profile.log" >/dev/null
BASE=$(sed -n 2p "$D/rex_profile.log" | grep -o '0x[0-9a-f]*' | head -1)
PID=$($GDB -nx -batch -ex "target extended-remote "${SWITCH_IP:?the address of the Switch}":22225" -ex "info os processes" 2>&1 | awk '$2=="banjo-nx"{print $1}' | tail -1)
LAST=$(grep -c '^====' "$D/rex_profile.log")
awk -v L=$LAST '/^====/{n++} n==L' "$D/rex_profile.log" | grep '^-- thread' | sed -E 's/^-- thread ([0-9]+) "([^"]*)": CPU ([0-9.]+)%.*/\1 \3 \2/' \
  | sort -k2 -rn | head -$THREADS > "$D/threads.txt"
grep '^====' "$D/rex_profile.log" | tail -1 | grep -o 'game [0-9.]* fps'
while read tid cpu name; do
  C:/Python315/python.exe -I tools/fc4_gdb_sample.py "${SWITCH_IP:?the address of the Switch}" "$PID" "$BASE" "$tid" "$N" "$D/t$tid.txt"
  echo "$tid $cpu% $name: $(wc -l < "$D/t$tid.txt") samples"
done < "$D/threads.txt"
