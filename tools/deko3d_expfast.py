"""fc4-nx (2026-11-16, hw35): the per-fetch conversion block's exponent-only path, as a pass over a GLSL folder.

Renut's translator wraps every non-plain texture fetch in a block (shader_common.h, port 25's signs / gamma / exponent):

    uint S = g_UboShared.v[24u].x >> 16u;   uint S4 = S & 15u;      // signs, bits 16-19 of the sampler word
    uint G = g_UboShared.v[24u].x >> 13u;   uint G3 = G & 7u;       // gamma / biased, bits 13-15
    int E = int(g_UboShared.v[0u].x << 6u) >> 26;                   // exponent adjust, bits 20-25 of the texture word
    bool C; if ((S4 | G3) == 0u) { C = E != 0; } else { C = true; }
    vec4 R; if (C) { ...the PWL gamma decode and the signed conversion of every channel...;
                     R = vec4(dk_sel(bit test of S/G, decoded, dk_sel(bit test, signed, raw)), ...) * exp2(float(E)); }
            else { R = T; }

A texture with an exponent adjust and no sign or gamma flag (Far Cry 4's D51046C5, its full-screen 1280x720 pass, has
12 of 18 slots so) enters the block and computes every channel's decode, which the selects then drop. dk_sel is
GLSL's mix with a bool, a selection: with S4 | G3 == 0 every bit test below is false and each channel is its raw value.
This pass puts that case first:

    if (C) { if ((S4 | G3) == 0u) { R = vec4(<each channel's raw value>) * exp2(float(E)); } else { ...as before... } }

The same value in every case (the selects' false arms, the same multiply). Only blocks of exactly this shape: the bit
tests must be of bits that are 0 then (any bit of S4 or G3, S's bits 0-3, G's bits 0-6), and the raw values plain channel reads of T (or names from outside
the block); anything else is left as it was. Usage: py tools/deko3d_expfast.py <in folder> <out folder>
"""
import os
import re
import sys

HEAD = re.compile(
    r'^(?P<ind>[ \t]*)uint (?P<S>_\d+) = (?P<sw>g_UboShared\.v\[\d+u\]\.[xyzw]) >> 16u;\n'
    r'(?P=ind)uint (?P<S4>_\d+) = (?P=S) & 15u;\n'
    r'(?P=ind)uint (?P<G>_\d+) = (?P=sw) >> 13u;\n'
    r'(?P=ind)uint (?P<G3>_\d+) = (?P=G) & 7u;\n'
    r'(?P=ind)int (?P<E>_\d+) = int\(g_UboShared\.v\[\d+u\]\.[xyzw] << 6u\) >> 26;\n'
    r'(?:(?P=ind)bool (?P<Z>_\d+) = \((?P=S4) \| (?P=G3)\) == 0u;\n)?'
    r'(?P=ind)bool (?P<C>_\d+);\n'
    r'(?P=ind)if \((?:(?P=Z)|\((?P=S4) \| (?P=G3)\) == 0u)\)\n'
    r'(?P=ind)\{\n'
    r'(?P=ind)    (?P=C) = (?P=E) != 0;\n'
    r'(?P=ind)\}\n'
    r'(?P=ind)else\n'
    r'(?P=ind)\{\n'
    r'(?P=ind)    (?P=C) = true;\n'
    r'(?P=ind)\}\n'
    r'(?P=ind)vec4 (?P<R>_\d+);\n'
    r'(?P=ind)SPIRV_CROSS_BRANCH\n'
    r'(?P=ind)if \((?P=C)\)\n'
    r'(?P=ind)\{\n', re.M)


def args_of(text, open_at):
    """The top-level comma-separated arguments of the call whose '(' is at open_at, and the index after its ')'."""
    depth, start, out = 0, open_at + 1, []
    i = open_at
    while i < len(text):
        c = text[i]
        if c == '(':
            depth += 1
        elif c == ')':
            depth -= 1
            if depth == 0:
                out.append(text[start:i].strip())
                return out, i + 1
        elif c == ',' and depth == 1:
            out.append(text[start:i].strip())
            start = i + 1
        i += 1
    return None, None


def strip_parens(e):
    e = e.strip()
    while e.startswith('(') and e.endswith(')'):
        a, end = args_of(e, 0)
        if a is None or end != len(e) or len(a) != 1:
            break
        e = a[0].strip()
    return e


class Abort(Exception):
    pass


def resolve(expr, flag_test):
    """expr with every dk_sel(c, a, b) whose c is a flag bit test replaced by b (recursively); Abort on a dk_sel whose
    condition mentions the flags in another form."""
    out, i = [], 0
    while True:
        j = expr.find('dk_sel(', i)
        if j < 0:
            out.append(expr[i:])
            return ''.join(out)
        if j > 0 and (expr[j - 1].isalnum() or expr[j - 1] == '_'):
            out.append(expr[i:j + 7])
            i = j + 7
            continue
        a, end = args_of(expr, j + 6)
        if a is None or len(a) != 3:
            raise Abort('dk_sel arguments')
        t = flag_test(a[0])
        if t is True:
            out.append(expr[i:j] + '(' + resolve(a[2], flag_test) + ')')
        elif t is None:
            out.append(expr[i:j] + 'dk_sel(' + resolve(a[0], flag_test) + ', ' + resolve(a[1], flag_test) + ', ' +
                       resolve(a[2], flag_test) + ')')
        else:
            raise Abort('condition ' + a[0][:60])
        i = end


def block_end(text, open_brace):
    depth = 0
    for i in range(open_brace, len(text)):
        if text[i] == '{':
            depth += 1
        elif text[i] == '}':
            depth -= 1
            if depth == 0:
                return i
    return -1


def transform(text):
    done = 0
    pos = 0
    while True:
        m = HEAD.search(text, pos)
        if not m:
            return text, done
        ind = m.group('ind')
        S, S4, G, G3, E, R = (m.group(k) for k in ('S', 'S4', 'G', 'G3', 'E', 'R'))
        body_open = m.end() - 2  # the '{' of if (C)
        body_close = block_end(text, body_open)
        if body_close < 0:
            return text, done
        body_end = text.rfind('\n', 0, body_close) + 1  # the start of the closing brace's line
        body = text[body_open + 2:body_end]
        pos = m.end()
        lines = body.rstrip('\n').split('\n')
        inner = ind + '    '
        # the result: 'R = X * exp2(float(E));' or 'vec4 V = X * exp2(float(E));' then 'R = V;'
        last = lines[-1].strip()
        fm = re.fullmatch(re.escape(R) + r' = (.*);', last)
        if not fm:
            continue
        rhs = fm.group(1)
        if re.fullmatch(r'_\d+', rhs) and len(lines) >= 2:
            vm = re.fullmatch(r'vec4 ' + re.escape(rhs) + r' = (.*);', lines[-2].strip())
            if not vm:
                continue
            rhs = vm.group(1)
        tail = ' * exp2(float(' + E + '))'
        if not rhs.endswith(tail):
            continue
        vec = rhs[:-len(tail)]
        if not vec.startswith('vec4('):
            continue
        # bits a test may read that are 0 whenever S4 | G3 == 0: every bit of S4 and G3 (masked: bits past the mask
        # are 0 anyway), S's bits 0-3 (S4's), G's bits 0-2 (G3's) and 3-6 (the word's bits 16-19: S4's again)
        bits = {S: 4, S4: 32, G: 7, G3: 32}
        names = '|'.join(map(re.escape, bits))

        def flag_test(cond):
            c = strip_parens(cond)
            if not re.search(r'\b(' + names + r')\b', c):
                return None
            mm = re.fullmatch(r'\(?(' + names + r') & 1u\)? != 0u', c) or \
                re.fullmatch(r'\(?\(\(?(' + names + r') >> (\d)u\)? & 1u\)? != 0u', c)
            if not mm:
                return False
            n = int(mm.group(2)) if mm.lastindex and mm.lastindex >= 2 else 0
            return n < bits[mm.group(1)]
        try:
            fast = resolve(vec, flag_test)
        except Abort:
            continue
        if re.search(r'\b(' + names + r')\b', fast):
            continue
        # names defined in the block: plain channel reads may be inlined, anything else stops the pass here
        defs = {}
        for ln in lines:
            dm = re.fullmatch(r'\s*(?:precise )?(?:float|vec[234]|uint|int|bool) (_\d+) = (.*);', ln)
            if dm:
                defs[dm.group(1)] = dm.group(2)
        ok = True

        def inline(mm):
            nonlocal ok
            n = mm.group(0)
            if n not in defs:
                return n
            d = defs[n]
            if re.fullmatch(r'_\d+\.[xyzw]', d) and d.split('.')[0] not in defs:
                return d
            ok = False
            return n
        fast = re.sub(r'\b_\d+\b', inline, fast)
        if not ok:
            continue
        fast = strip_parens(fast)
        # vec4(T.x, T.y, T.z, T.w): T itself
        a, end = args_of(fast, 4)
        if a and end == len(fast) and len(a) == 4:
            a = [strip_parens(x) for x in a]
            tm = [re.fullmatch(r'(_\d+)\.([xyzw])', x) for x in a]
            if all(tm) and len({t.group(1) for t in tm}) == 1 and ''.join(t.group(2) for t in tm) == 'xyzw':
                fast = tm[0].group(1)
            else:
                fast = 'vec4(' + ', '.join(a) + ')'
        new_body = (f'{inner}if (({S4} | {G3}) == 0u)\n{inner}{{\n{inner}    {R} = {fast}{tail};\n{inner}}}\n'
                    f'{inner}else\n{inner}{{\n' +
                    '\n'.join(('    ' + ln) if ln.strip() else ln for ln in lines) + f'\n{inner}}}\n')
        text = text[:body_open + 2] + new_body + text[body_end:]
        pos = body_open + 2 + len(new_body)
        done += 1


def main():
    src, dst = sys.argv[1], sys.argv[2]
    os.makedirs(dst, exist_ok=True)
    shaders = blocks = changed = 0
    for name in sorted(os.listdir(src)):
        if not name.endswith('.glsl'):
            continue
        text = open(os.path.join(src, name), encoding='utf-8', newline='').read()
        out, n = transform(text) if name.startswith('ps_') else (text, 0)
        shaders += 1
        blocks += n
        changed += n > 0
        open(os.path.join(dst, name), 'w', encoding='utf-8', newline='').write(out)
    print(f'deko3d_expfast: {shaders} shaders, {changed} changed, {blocks} conversion blocks given the exponent-only '
          f'path -> {dst}')


if __name__ == '__main__':
    main()
