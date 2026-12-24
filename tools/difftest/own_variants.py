"""fc4-nx (2026-12-23): the pixel-shader variants a run drew, between two GLSL trees, where only the later one folds the
fetch conversion constants (950-973): both with the variant's own constants, the constant-buffer words the earlier text reads
pinned to them (fetchconv_variants.py's fields; tree_variants.py leaves those words random and reports false mismatches).

    python tools/difftest/own_variants.py <before dir> <after dir> variants.txt <HASH,...|@file> [trials] [--limit N] [--break]

Only trials with a colour count (KeyedCB's words, half of them near zero, leave a lighting shader black or discarded, and a
wrong program passed): the words come from three ranges in turn, until [trials] such trials, or 12 times as many, have run.

--break: the after program's constants get a wrong gamma and sign bit: nearly every variant must differ."""
import os
import random
import re
import sys

args = sys.argv[1:]
broken = '--break' in args
if broken:
    args.remove('--break')
table = None
if '--literals' in args:  # <shader_cache_switch.cpp>: the pixel constants the shader defines itself, as the renderer writes them
    i = args.index('--literals')
    table = os.path.abspath(args[i + 1])
    del args[i:i + 2]
limit = 1000
if '--limit' in args:
    i = args.index('--limit')
    limit = int(args[i + 1])
    del args[i:i + 2]
before, after, vfile = (os.path.abspath(a) for a in args[:3])  # (difftest_ps works in a folder of its own)
hs = args[3]
trials = int(args[4]) if len(args) > 4 else 40
hashes = set(open(hs[1:]).read().split()) if hs.startswith('@') else set(hs.upper().split(','))
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'fetchconv_variants.py'), encoding='utf-8').read()
sys.argv = ['x', '.', '0']
exec(src[src.index('import difftest_game'):src.index('def fnv')])  # its CB, FIELD and textureLod handling
EXTRA = {'sin': lambda x: g.f32(g.math.sin(x)) if g.math.isfinite(x) else float('nan'),
         'cos': lambda x: g.f32(g.math.cos(x)) if g.math.isfinite(x) else float('nan')}


LITERALS = {}
if table:
    sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    import fold_literals
    LITERALS = fold_literals.literals(table)


def pin(defs, name=''):
    FIELD.clear()
    for r, words in LITERALS.get(name[3:], {}).items():
        for c, w in zip('xyzw', words):
            FIELD[(3, r, c)] = (0xFFFFFFFF, w)
    FIELD[(4, 83, 'w')] = (0xFFFFFFFF, 0x7F7FFFFF)  # SharedConstants::flt_max, always
    for k, v in defs:
        r = k - 950
        if 950 <= k <= 957:
            FIELD[(4, 24 + r // 4, 'xyzw'[r % 4])] = (0x000FE000, ((v & 15) << 16) | (((v >> 4) & 7) << 13))
            FIELD[(4, r // 4, 'xyzw'[r % 4])] = (0x03F00000, ((v >> 7) & 63) << 20)
        elif 958 <= k <= 973:
            FIELD[(4, 8 + (k - 958) // 4 if k <= 965 else 16 + (k - 966) // 4, 'xyzw'[(k - 958) % 4])] = (
                0x03F00000, (v & 63) << 20)
    plain = dict(defs).get(926, 0)  # draw.cpp SasrtPlainFetchMask: what bit r and bit 31 say of the draw's words

    def also(key, mask, value):
        m, val = FIELD.get(key, (0, 0))
        FIELD[key] = (m | mask, (val & ~mask) | value)

    for r in range(31):
        if plain >> r & 1:
            also((4, 24 + r // 4, 'xyzw'[r % 4]), 0x000FE000, 0)
        for row in (0, 8, 16):
            also((4, row + r // 4, 'xyzw'[r % 4]), (0x03F00000 if plain >> r & 1 else 0) | (0x1C000000 if plain >> 31 else 0), 0)
    if plain >> 31:
        also((4, 83, 'z'), 0xFFFFFFFF, 0x3F800000)  # SharedConstants::resolution_scale = 1.0


class Words(CB):
    """The words from a range that lights something: mode 0 KeyedCB's own, 1 mostly 0.05..1.5, 2 all 0.3..1."""
    mode = 0

    def __missing__(self, key):
        if self.mode == 0:
            return super().__missing__(key)
        rng = random.Random(g.zlib.crc32(repr((self.seed, key)).encode()))
        v = (d.intBitsToFloat(rng.randrange(16)) if self.mode == 1 and rng.random() < 0.12 else
             g.f32(rng.uniform(0.05, 1.5) if self.mode == 1 else rng.uniform(0.3, 1.0)))
        if key in FIELD:
            m, val = FIELD[key]
            v = d.intBitsToFloat((d.bits(v) & ~m & 0xFFFFFFFF) | val)
        self[key] = v
        return v


def words(seed, mode):
    w = Words(seed)
    w.mode = mode
    return w


def coloured(f):
    return sum(1 for v in f if v == v and 1e-6 < abs(v) < 1e6 and v != 1.0) >= 2


def floats(x):  # the outputs come as the floats' bits
    return [d.intBitsToFloat(v) for _, v in x] if x != 'discard' and isinstance(x, tuple) else []


seen, work = {}, []
for ln in open(vfile):
    name, _, spec = ln.strip().partition(' ')
    if name[:3] == 'ps_' and name[3:] in hashes:
        defs = tuple(sorted((int(k), int(v)) for k, v in (kv.split('=') for kv in spec.split(',') if kv)))
        if broken and not any(950 <= k <= 973 for k, _ in defs):
            continue  # nothing in it to get wrong
        if defs not in seen.setdefault(name, set()) and len(seen[name]) < limit:
            seen[name].add(defs)
            work.append((name, defs))
exact = near = bad = skipped = 0
lives = []
for name, defs in work:
    pin(defs, name)
    wrong = [(k, v ^ (0x11 if k <= 957 else 0x01) if 950 <= k <= 973 else v) for k, v in defs] if broken else list(defs)
    try:
        _, pa = g.prepare(os.path.join(before, name + '.glsl'), list(defs))
        _, pb = g.prepare(os.path.join(after, name + '.glsl'), wrong)
        random.seed(11)
        differ, worst, first, live = 0, 0.0, None, 0
        for trial in range(trials * 12):
            if live >= trials:
                break
            inputs = {(k, c): g.f32(random.uniform(0.0, 1.0)) for k in range(32) for c in 'xyzw'}
            seed = random.randrange(1 << 30)
            ra = g.run(pa, inputs, words(seed, trial % 3), extra=EXTRA, all_outputs=True)
            rb = g.run(pb, inputs, words(seed, trial % 3), extra=EXTRA, all_outputs=True)
            live += coloured(floats(ra))
            if ra == rb:
                continue
            differ += 1
            fa, fb = floats(ra), floats(rb)
            e = max((abs(a - b) / max(1.0, abs(a), abs(b)) if a == a and b == b and a - b == a - b else
                     (0.0 if str(a) == str(b) else 1e9) for a, b in zip(fa, fb)), default=1e9) if len(fa) == len(fb) else 1e9
            if e > worst:
                worst, first = e, (str(ra)[:110], str(rb)[:110])
    except Exception as e:
        skipped += 1
        print(' skipped', name, type(e).__name__, str(e)[:90])
        continue
    lives.append(live)
    conv = ' '.join(f'{k}={v:X}' for k, v in defs if 950 <= k <= 973)
    exact += not differ
    near += bool(differ) and worst < 1e-5
    bad += bool(differ) and worst >= 1e-5
    if differ:
        print(f' {"rounding" if worst < 1e-5 else "DIFFERENT"} {name} {differ} differ, {live} coloured, worst {worst:.2g} [{conv}] {first if worst >= 1e-5 else ""}')
print(f'{exact} exact, {near} rounding only, {bad} DIFFERENT, {skipped} skipped; coloured trials a variant: {min(lives, default=0)} or more')
