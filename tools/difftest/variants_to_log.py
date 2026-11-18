#!/usr/bin/env python3
"""fc4-nx (2026-11-18): exported pipeline-list variants as the 'run-time variant' log lines fetchconv_variants.py reads.

    python tools/deko3d_variant_cache.py --list pipeline_list.bin --glsl <dir> --dry-run --export-variants variants.txt
    python tools/difftest/variants_to_log.py variants.txt <dir> variants.log
    python tools/difftest/fetchconv_variants.py <dir> 40 variants.log --limit 200

Each pixel-shader variant with any of constants 950-957 becomes one line naming its GLSL file by size and FNV-1a 64
(as plume's log does), so the differential test runs the shaders' real constants without a console run.
"""
import os
import sys

variants, gdir, out = sys.argv[1], sys.argv[2], sys.argv[3]


def fnv(b):
    h = 0xcbf29ce484222325
    for c in b:
        h = ((h ^ c) * 0x100000001b3) & 0xFFFFFFFFFFFFFFFF
    return h


lines = []
for ln in open(variants):
    name, _, spec = ln.strip().partition(' ')
    defs = [kv.split('=') for kv in spec.split(',') if kv]
    if not name.startswith('ps_') or not any(950 <= int(k) <= 957 for k, _ in defs):
        continue
    path = os.path.join(gdir, name + '.glsl')
    if not os.path.isfile(path):
        continue
    b = open(path, 'rb').read()
    consts = ';'.join(f'{k} {v}u' for k, v in defs) + ';'
    lines.append(f'uam: run-time variant (stage 4, 0 bytes, base {len(b)} bytes {fnv(b):016x}): {consts}\n')
open(out, 'w').writelines(lines)
print(len(lines), 'variants written')
