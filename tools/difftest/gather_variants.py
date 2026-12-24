"""fc4-nx (2026-12-23): own_variants.py for tools/fc4_shadowskip_pass.py (the shadow maps' samples in a branch, textureLod 0) and
tools/fc4_shadowsum_pass.py (read by textureGatherOffset).

A 2D texture is a grid of texels here (512 x 256, every size query says so), read as the hardware does with point samples: the
coordinate in 1/256 texel, then the texel it lies in; a gather takes the texels around coordinate - 0.5. The maps that the later text
gathers hold depths of several ranges, so that a pixel's depth lies among its samples.

    python tools/difftest/gather_variants.py <before dir> <after dir> variants.txt <HASH,...|@file> [trials] [--limit N] [--shift]

--shift: the later program's samples (one gather of each) read one texel to the side: nearly every variant must differ."""
import math
import os
import re
import runpy
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
shift = '--shift' in sys.argv
if shift:
    sys.argv.remove('--shift')
argv = sys.argv[:1] + [os.path.abspath(a) for a in sys.argv[1:4]] + ['@' + os.path.abspath(a[1:]) if a[0] == '@' else a for a in sys.argv[4:]]
before, after = os.path.abspath(argv[1]), os.path.abspath(argv[2])
sys.argv = ['x']
import difftest_game as g  # noqa: E402

W, H = 512, 256
TURN = [0]
SIZES = 5  # the decompile's number of g_UboTexSize (its binding + 2)
MAPS = set()
READ, RUNS = [False], [0, 0]  # the later program's runs, and those that took no sample of a map
_conv, _tex, _run, _prepare = g.d.conv, g.TEX, g.run, g.prepare


def conv(e):
    def gather(m):
        MAPS.add(m.group(1))
        return f'GATHER("{m.group(1)}", ({m.group(2)},), {m.group(3)}, {m.group(4)}, "{m.group(5) or "xyzw"}")'
    for m in re.finditer(r'\btexture\((\w+), vec3\(.*?, \(0\.0\)\)\)', e):  # (textureLod 0 of a 2D map, as fetchconv_variants.py writes it)
        MAPS.add(m.group(1))
    e = re.sub(r'\btextureGatherOffset\((\w+), vec2\(((?:[^()]|\([^()]*\))*)\), ivec2\((-?\d+), (-?\d+)\), 0\)(?:\.([xyzw]+))?', gather, e)
    return _conv(e)


def texel(name, x, y):
    h = zlib.crc32(name.encode() + struct.pack('<ii', x, y))
    out = []
    for k in range(4):
        h = zlib.crc32(struct.pack('<I', h) + bytes([k]))
        out.append(g.f32((h & 0xFFFF) / 65535.0))
    if name in MAPS:
        out[0] = g.f32((out[0] * 2 - 1) * (0.5, 2.0, 8.0, 40.0)[int(out[1] * 3.99)] + (0.5 if out[1] < 0.25 else 0.0))
    return out


def cell(v, size, less):
    p = g.f32(g.f32(float(v)) * size) - less
    return math.floor(math.floor(p * 256 + 0.5) / 256) if math.isfinite(p) and abs(p) < 1e8 else 0


def tex(name, coords, swz):
    if shift and len(coords) == 3 and name in MAPS:
        coords = (coords[0] + 1.0 / W,) + tuple(coords[1:])
    if len(coords) == 3 and coords[2] == 0.0 and name in MAPS:
        coords = coords[:2]
        READ[0] = True
    if len(coords) != 2 or '@' in name:
        return _tex(name, coords, swz)
    t = texel(name, cell(coords[0], W, 0), cell(coords[1], H, 0))
    out = tuple(t['xyzw'.index(c) if c in 'xyzw' else 'rgba'.index(c)] for c in swz)
    return out[0] if len(out) == 1 else out


def gather(name, coords, ox, oy, swz):
    if shift and (ox, oy) in ((0, 0), (1, -1)):
        ox += 1
    x, y = cell(coords[0], W, 0.5) + ox, cell(coords[1], H, 0.5) + oy
    out = tuple(texel(name, x + dx, y + dy)[0] for dx, dy in (((0, 1), (1, 1), (1, 0), (0, 0))['xyzw'.index(c)] for c in swz))
    return out[0] if len(out) == 1 else out


def run(py, inputs, cb, extra=None, all_outputs=False):
    for r in range(64):  # the block of texture sizes (constant 908 = 1 reads them there)
        cb[(SIZES, r, 'x')], cb[(SIZES, r, 'y')] = g.d.intBitsToFloat(W), g.d.intBitsToFloat(H)
    READ[0] = False
    out = _run(py, inputs, cb, extra=dict(extra or {}, GATHER=gather), all_outputs=all_outputs)
    TURN[0] ^= 1
    if not TURN[0] and out != 'discard':  # (own_variants.py runs the earlier program, then the later one)
        RUNS[0] += 1
        RUNS[1] += not READ[0]
    return out


def prepare(path, defs):
    if os.path.abspath(path).startswith(before + os.sep):
        MAPS.clear()
        _prepare(os.path.join(after, os.path.basename(path)), defs)  # (the maps' names, before the first program runs)
    return _prepare(path, defs)


g.d.conv, g.TEX, g.run, g.prepare = conv, tex, run, prepare
g.TSIZE = lambda name, swz: (lambda o: o[0] if len(o) == 1 else o)(tuple((W, H, 1, 1)['xyzw'.index(c)] for c in swz))
sys.argv = argv
runpy.run_path(os.path.join(HERE, 'own_variants.py'), run_name='__main__')
print('%d runs of the later programs, %d without a map sample' % tuple(RUNS))
