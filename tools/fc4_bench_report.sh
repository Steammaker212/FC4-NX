#!/bin/sh
# One bench run in short: clocks, crash, scene, and per 10 s the fps / render thread ms / GPU ms / draws a frame.
# usage: tools/fc4_bench_report.sh <run folder> [last n intervals, default 8]
D=$1; N=${2:-8}
echo "== $(basename "$D"): $(grep 'clocks:' "$D/rex_profile.log" | tail -1 | grep -oE 'CPU [0-9.]+ MHz, GPU [0-9.]+ MHz, memory [0-9.]+'), $(ls "$D" | grep -c '^0[0-9]*_05e14') crash, $(awk -f "$(dirname "$0")/fc4_bench_scene.awk" "$D/fc4.log")"
grep -oE "[0-9]+ game frames \([0-9.]+ fps\), render thread busy [0-9.]+ ms a frame \([0-9]+ frames\), GPU [0-9.]+ ms a frame \([0-9]+ frames\); [0-9]+ draws" "$D/fc4.log" |
  sed -E 's/^([0-9]+) game frames \(([0-9.]+) fps\), render thread busy ([0-9.]+) .*GPU ([0-9.]+) ms.*; ([0-9]+) draws/\1 \2 \3 \4 \5/' | tail -"$N" |
  awk '{printf "  %s fps  render %s  GPU %s  %d draws\n",$2,$3,$4,$5/$1; f+=$2; r+=$3; g+=$4; n++} END {if (n) printf "  avg %.1f fps  render %.1f  GPU %.1f\n",f/n,r/n,g/n}'
# The folder names the clocks asked (..._clk_<cpu>-<gpu>-<mem>): an override in sys-clk's overlay wins over the profile.
ASKED=$(echo "$1" | grep -oE "clk_[0-9]+-[0-9]+-[0-9]+" | tr -dc "0-9-")
[ -n "$ASKED" ] && grep -oE "clocks: CPU [0-9.]+ MHz, GPU [0-9.]+ MHz, memory [0-9.]+" "$1/rex_profile.log" | tail -1 |
  awk -v a="$ASKED" '{split(a,w,"-"); g[1]=$3; g[2]=$6; g[3]=$9; for(i=1;i<=3;i++) if (g[i]<w[i]*0.97 || g[i]>w[i]*1.03) bad=1;
    if (bad) print "  NOT THE CLOCKS ASKED (" a "): ran at " g[1] "/" g[2] "/" g[3]}'
