#!/usr/bin/env python3
"""fc4-nx (2026-11-18): the console's per-shader GPU time, from a run's fc4.log.

    python tools/gpu_profile_shaders.py <fc4.log> [HH:MM:SS HH:MM:SS] [--top N] [--overrides LIST]

Needs a run with renut_gpu_profile = 30.0, banjo_renut_diag_gpu_shaders = true and renut_gpu_profile_counters = true
in the SD's katamari.toml (docs/shader-contributor-guide.md). Each "GPU profile" block lists the frame's GPU time by
shader (pixel shader hash) and by EDRAM copy kind; this sums the blocks whose time falls in the window (all of them by
default) and prints, heaviest first: ms a frame, draws a frame, M pixels shaded a frame, ns per pixel, and whether the
shader is in the --overrides list (banjo_renut_shader_overrides, comma-separated). ns per pixel is the figure to compare
before / after a shader change: it does not depend on how much of the screen the shader covered.
"""
import argparse
import collections
import re

ap = argparse.ArgumentParser()
ap.add_argument('log')
ap.add_argument('window', nargs='*', help='first and last time (HH:MM:SS) of the blocks to sum')
ap.add_argument('--top', type=int, default=40)
ap.add_argument('--overrides', default='')
a = ap.parse_args()
lo, hi = (a.window + ['00:00:00', '99:99:99'])[:2] if a.window else ('00:00:00', '99:99:99')
over = {h.strip().upper() for h in a.overrides.split(',') if h.strip()}

ms, draws, px = collections.Counter(), collections.Counter(), collections.Counter()
blocks, inside = 0, False
for ln in open(a.log, encoding='utf-8', errors='replace'):
    m = re.search(r'\[\d{4}-\d\d-\d\d (\d\d:\d\d:\d\d)\.\d+\].*GPU profile: ([\d.]+) ms', ln)
    if m:
        inside = lo <= m.group(1) <= hi
        blocks += inside
        continue
    if not inside:
        continue
    m = re.match(r'\s+([\d.]+) ms  (.*?)(?:  \(([\d.]+) draws a frame\))?(?:  \[([\d.]+) M pixels shaded.*)?$', ln)
    if m:
        k = m.group(2)
        ms[k] += float(m.group(1))
        draws[k] += float(m.group(3) or 0)
        px[k] += float(m.group(4) or 0)
if not blocks:
    raise SystemExit('no GPU profile blocks in that window (is renut_gpu_profile on?)')
print(f'{blocks} profiles; {sum(ms.values()) / blocks:.1f} ms a frame in all')
for k, v in ms.most_common(a.top):
    h = re.search(r'PS ([0-9A-F]{16})', k)
    tag = 'OVR' if h and h.group(1) in over else '   '
    f, d, p = v / blocks, draws[k] / blocks, px[k] / blocks
    print(f'{f:6.2f} ms  {d:6.1f} draws  {p:5.2f} Mpx  {(f / p if p else 0):6.1f} ns/px  {tag}  {k[:90]}')
