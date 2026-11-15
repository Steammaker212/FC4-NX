"""hw30 fetchconv check: each real variant (deko3d.log's run-time variants) with its 950-973 constants against the same
shader without them, the constant-buffer words pinned to the constants' fields. Both compiled by uam, run on random
inputs (tools/difftest). Usage: py convtest.py <glsl dir> <trials> <log>... [--limit N] [--break]"""
import glob
import os
import random
import re
import sys

args = sys.argv[1:]
limit = 40
if '--limit' in args:
    i = args.index('--limit')
    limit = int(args[i + 1])
    del args[i:i + 2]
broken = '--break' in args
if broken:
    args.remove('--break')
gdir, trials, logs = args[0], int(args[1]), args[2:]
sys.argv = ['x']
import difftest_game as g  # noqa: E402

d = g.d
FIELD = {}


def _lod(code):
    """textureLod(NAME, vecN(...), lod) as texture(NAME, vecN+1(..., lod)): the level part of the texel's key."""
    out, at = [], 0
    while True:
        i = code.find('textureLod(', at)
        if i < 0:
            return ''.join(out) + code[at:]
        j, depth, parts, start = i + 11, 1, [], i + 11
        while depth:
            c = code[j]
            depth += c == '('
            depth -= c == ')'
            if (c == ',' and depth == 1) or not depth:
                parts.append(code[start:j].strip())
                start = j + 1
            j += 1
        name, coords, lod = parts
        n = int(coords[3])
        out.append(code[at:i] + f'texture({name}, vec{n + 1}({coords[5:-1]}, ({lod})))')
        at = j


_decompile = d.decompile
d.decompile = lambda text, flags: _lod(_decompile(text, flags))


class CB(g.KeyedCB):
    def __missing__(self, key):
        v = super().__missing__(key)
        if key in FIELD:
            m, val = FIELD[key]
            v = d.intBitsToFloat((d.bits(v) & ~m & 0xFFFFFFFF) | val)
            self[key] = v
        return v


def fnv(b):
    h = 0xcbf29ce484222325
    for c in b:
        h = ((h ^ c) * 0x100000001b3) & 0xFFFFFFFFFFFFFFFF
    return h


by_hash = {}
for p in glob.glob(os.path.join(gdir, 'ps_*.glsl')):
    b = open(p, 'rb').read()
    by_hash[(len(b), '%016x' % fnv(b))] = p
    by_hash[len(b)] = by_hash.get(len(b), []) + [p]

seen = set()
variants = []
for log in logs:
    for line in open(log, encoding='utf-8', errors='replace'):
        m = re.search(r'run-time variant \(stage 4, \d+ bytes, base (\d+) bytes ([0-9a-f]{16})\): (.*)', line)
        if not m:
            continue
        defs = tuple((int(k), int(v.rstrip('u'))) for k, v in (x.split() for x in m.group(3).strip().strip(';').split(';') if x.strip()))
        if not any(950 <= k <= 973 for k, _ in defs):
            continue
        key = (m.group(2), defs)
        if key in seen:
            continue
        seen.add(key)
        path = by_hash.get((int(m.group(1)), m.group(2)))
        variants.append((path, int(m.group(1)), m.group(2), defs))
print(len(variants), 'variants with 950-973;', sum(1 for v in variants if v[0]), 'matched to a file by hash')
if variants and not any(v[0] for v in variants):
    v = variants[0]
    print(' no hash match; files of size', v[1], ':', by_hash.get(v[1]))

bad = ok = skipped = 0
for path, size, h, defs in variants[:limit]:
    if not path:
        skipped += 1
        continue
    FIELD.clear()
    for k, v in defs:
        if 950 <= k <= 957:
            r = k - 950
            if broken:
                v ^= 0x11  # a wrong gamma and sign bit: the test must catch it
            FIELD[(4, 24 + r // 4, 'xyzw'[r % 4])] = (0x000FE000, ((v & 15) << 16) | (((v >> 4) & 7) << 13))
            FIELD[(4, r // 4, 'xyzw'[r % 4])] = (0x03F00000, ((v >> 7) & 63) << 20)
        elif 958 <= k <= 965:
            r = k - 958
            FIELD[(4, 8 + r // 4, 'xyzw'[r % 4])] = (0x03F00000, (v & 63) << 20)
        elif 966 <= k <= 973:
            r = k - 966
            FIELD[(4, 16 + r // 4, 'xyzw'[r % 4])] = (0x03F00000, (v & 63) << 20)
    base = [(k, v) for k, v in defs if not 950 <= k <= 973]
    try:
        ca, pa = g.prepare(path, base)
        cb, pb = g.prepare(path, list(defs))
    except Exception as e:  # a loop in the decompile, a compile error
        print(' skipped', os.path.basename(path), type(e).__name__, str(e)[:100])
        skipped += 1
        continue
    random.seed(11)
    mism = disc = 0
    first = None
    try:
        g.run(pa, {(k, c): 0.5 for k in range(32) for c in 'xyzw'}, CB(1), all_outputs=True)
        g.run(pb, {(k, c): 0.5 for k in range(32) for c in 'xyzw'}, CB(1), all_outputs=True)
    except Exception as e:
        print(' skipped', os.path.basename(path)[:19], type(e).__name__, str(e)[:80])
        skipped += 1
        continue
    for trial in range(trials):
        inputs = {(k, c): g.f32(random.uniform(0.0, 1.0)) for k in range(32) for c in 'xyzw'}
        seed = random.randrange(1 << 30)
        ra = g.run(pa, inputs, CB(seed), all_outputs=True)
        rb = g.run(pb, inputs, CB(seed), all_outputs=True)
        disc += ra == 'discard'
        if ra != rb:
            mism += 1
            first = first or (trial, str(ra)[:150], str(rb)[:150])
    name = os.path.basename(path)[:19]
    conv = ' '.join(f'{k}={v:X}' for k, v in defs if 950 <= k <= 973)
    if mism:
        bad += 1
        print(f' MISMATCH {name} {mism}/{trials} ({disc} discarded) [{conv}]\n   {first}')
    else:
        ok += 1
        print(f' ok {name} ({disc} discarded) [{conv}]')
print(f'{ok} ok, {bad} mismatch, {skipped} skipped')
