"""fc4-nx (2026-12-23): a pixel shader's literal constants (the registers its microcode defines; the renderer writes them
into the constant buffer at every draw, whatever the game set: render/draw.cpp PushFloatConstants) as GLSL constants, so uam
folds the arithmetic on them. Same values by construction.

    python tools/fold_literals.py <shader_cache_switch.cpp> <in dir> <out dir> <HASH,...|@file>"""
import os
import re
import sys


def literals(path):
    """{hash: {register: its four words}} of the generated shader table (shader_cache_switch.cpp)"""
    rows, words, part = {}, [], None
    for line in open(path, encoding='utf-8'):
        if line.startswith(('ShaderCacheEntry g_', 'ShaderLiteral g_')):
            part = line[6]
        elif line.startswith('}'):
            part = None
        elif part == 'C':
            n = [int(x, 0) for x in re.findall(r'0x[0-9A-Fa-f]+|\d+', line)]
            rows['%016X' % n[0]] = n[-3:-1]
        elif part == 'L':
            words.append([int(x, 0) for x in re.findall(r'0x[0-9A-Fa-f]+|\d+', line)])
    return {h: {w[0]: w[1:5] for w in words[at:at + n]} for h, (at, n) in rows.items()}


def fold(text, lits):
    used = [r for r in sorted(lits) if re.search(r'g_UboPixel\.v\[%du\]' % r, text)]
    if not used:
        return text, 0
    defs = ''.join('const vec4 dk_lit%d = vec4(%s);\n' % (r, ', '.join('uintBitsToFloat(0x%08Xu)' % w for w in lits[r]))
                   for r in used)
    for r in used:
        text = text.replace('g_UboPixel.v[%du]' % r, 'dk_lit%d' % r)
    at = text.index('void main()')
    return text[:at] + defs + text[at:], len(used)


if __name__ == '__main__':
    pkg, src, dst, hs = sys.argv[1:5]
    L = literals(pkg)
    os.makedirs(dst, exist_ok=True)
    for h in (open(hs[1:]).read().split() if hs.startswith('@') else hs.split(',')):
        text, n = fold(open('%s/ps_%s.glsl' % (src, h), encoding='utf-8').read(), L[h])
        open('%s/ps_%s.glsl' % (dst, h), 'w', encoding='utf-8', newline='\n').write(text)
        print(h, n, 'registers folded')
