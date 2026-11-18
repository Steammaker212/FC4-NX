"""fc4-nx (2026-11-18, hw49): a GLSL pass checked on the pipeline list's real variants. Each listed pixel-shader variant of
the given shaders, from the tree before the pass and the tree after it, with the same constants: both compiled by uam,
decompiled by shtool, run on random inputs and constant-buffer words (difftest_game.py), outputs compared bit for bit.

    python tools/deko3d_variant_cache.py --list pipeline_list.bin --glsl <after> --dry-run --export-variants variants.txt
    python tools/difftest/tree_variants.py <before dir> <after dir> variants.txt <HASH,HASH,...|@file> [trials]
        [--limit N] [--generic] [--break]

--generic: each variant's generic form too (plume_deko3d.cpp genericDrops left out: 900-906, 909, 920-923, 929,
950-973, 1000-1255), the one drawn while the shader's own variant compiles: its fetch conversion words are read from the
constant buffer, random here, so every conversion path runs. --break: the after program's moved texture fetches read at
coordinates 1.5 times theirs; the run must report MISMATCH for (nearly) every variant, which proves the test sees those
fetches. Shaders whose two texts are the same are skipped. textureLod's level goes into the texel's key as
fetchconv_variants.py does. Game data: the GLSL trees and the list stay in the build tree."""
import os
import random
import re
import sys
import tempfile

args = sys.argv[1:]
opts = {}
for flag in ('--generic', '--break'):
    opts[flag] = flag in args
    if opts[flag]:
        args.remove(flag)
limit = 1000
if '--limit' in args:
    i = args.index('--limit')
    limit = int(args[i + 1])
    del args[i:i + 2]
before_dir, after_dir, vfile, hs = (os.path.abspath(x) if k < 3 else x for k, x in enumerate(args[:4]))
trials = int(args[4]) if len(args) > 4 else 40
hashes = set(open(hs[1:]).read().split()) if hs.startswith('@') else set(hs.upper().split(','))
sys.argv = ['x']
import difftest_game as g  # noqa: E402

d = g.d
# sin / cos (MUFU): Python's, the same in both programs
EXTRA = {'sin': lambda x: g.f32(g.math.sin(x)) if g.math.isfinite(x) else float('nan'),
         'cos': lambda x: g.f32(g.math.cos(x)) if g.math.isfinite(x) else float('nan')}


def _lod(code):
    """textureLod(NAME, vecN(...), lod) as texture(NAME, vecN+1(..., lod))."""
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


def generic_drops(i):
    return (1000 <= i <= 1255 or i in (900, 901, 903, 904, 905, 906, 909, 929) or 920 <= i <= 923 or
            950 <= i <= 973)


FETCH = re.compile(r'((?:[biu]?vec[234]|float|int|uint)\s+(_\d+)\s*=\s*texture\w*\(\s*dk_tex_b\d+\s*,)')


def broken_copy(before, after, tmp):
    """The after text with each fetch that moved reading at 1.5 times its coordinates."""
    b_names = [m.group(2) for m in FETCH.finditer(before)]
    a_names = [m.group(2) for m in FETCH.finditer(after)]
    moved = {n for k, n in enumerate(a_names) if k >= len(b_names) or b_names[k] != n} or set(a_names[:1])
    out = after
    for n in moved:
        m = re.search(r'(?:[biu]?vec[234]|float|int|uint)\s+' + n + r'\s*=\s*(texture\w*)\(\s*(dk_tex_b\d+)\s*,', out)
        if not m:
            continue
        depth, j = 0, out.index('(', m.start(1))
        while True:
            depth += out[j] == '('
            depth -= out[j] == ')'
            if out[j] == ',' and depth == 1:
                comma = j
                break
            j += 1
        # the coordinate argument: from after the binding's comma to the next top-level comma or the call's ')'
        depth, k = 0, comma + 1
        while True:
            c = out[k]
            depth += c in '(['
            if c in ')]':
                if depth == 0:
                    break
                depth -= 1
            if c == ',' and depth == 0:
                break
            k += 1
        out = out[:comma + 1] + ' (' + out[comma + 1:k] + ') * 1.5' + out[k:]
    p = os.path.join(tmp, 'broken.glsl')
    open(p, 'w', encoding='utf-8', newline='\n').write(out)
    return p


work = []
seen = set()
for ln in open(vfile):
    name, _, spec = ln.strip().partition(' ')
    if not name.startswith('ps_') or name[3:] not in hashes:
        continue
    defs = tuple(sorted((int(k), int(v)) for k, v in (kv.split('=') for kv in spec.split(',') if kv)))
    forms = [('own', defs)] + ([('generic', tuple(kv for kv in defs if not generic_drops(kv[0])))] if opts['--generic']
                               else [])
    for kind, df in forms:
        if (name, df) not in seen:
            seen.add((name, df))
            work.append((name, kind, df))
print(len(work), 'variants', '(with generic forms)' if opts['--generic'] else '', '--break' if opts['--break'] else '')
ok = bad = skipped = same = 0
tmp = tempfile.mkdtemp(prefix='treevar_')
for name, kind, defs in work[:limit]:
    pa, pb = os.path.join(before_dir, name + '.glsl'), os.path.join(after_dir, name + '.glsl')
    ta, tb = open(pa, encoding='utf-8').read(), open(pb, encoding='utf-8').read()
    if ta == tb:
        same += 1
        continue
    if opts['--break']:
        pb = broken_copy(ta, tb, tmp)
    try:
        _, xa = g.prepare(pa, list(defs))
        _, xb = g.prepare(pb, list(defs))
        g.run(xa, {(k, c): 0.5 for k in range(32) for c in 'xyzw'}, g.KeyedCB(1), extra=EXTRA, all_outputs=True)
        g.run(xb, {(k, c): 0.5 for k in range(32) for c in 'xyzw'}, g.KeyedCB(1), extra=EXTRA, all_outputs=True)
    except Exception as e:  # a loop in the decompile, a compile error, a construct the transpiler lacks
        print(f' skipped {name[:19]} {kind} {type(e).__name__} {str(e)[:90]}')
        skipped += 1
        continue
    random.seed(11)
    mism = disc = 0
    first = None
    for trial in range(trials):
        inputs = {(k, c): g.f32(random.uniform(0.0, 1.0)) for k in range(32) for c in 'xyzw'}
        seed = random.randrange(1 << 30)
        ra = g.run(xa, inputs, g.KeyedCB(seed), extra=EXTRA, all_outputs=True)
        rb = g.run(xb, inputs, g.KeyedCB(seed), extra=EXTRA, all_outputs=True)
        disc += ra == 'discard'
        if ra != rb:
            mism += 1
            first = first or (trial, str(ra)[:140], str(rb)[:140])
    conv = ' '.join(f'{k}={v:X}' for k, v in defs if 950 <= k <= 973)
    if mism:
        bad += 1
        print(f' MISMATCH {name[:19]} {kind} {mism}/{trials} ({disc} discarded) [{conv}]\n   {first}')
    else:
        ok += 1
        print(f' ok {name[:19]} {kind} ({disc} discarded) [{conv}]')
print(f'{ok} ok, {bad} mismatch, {skipped} skipped, {same} the same text')
