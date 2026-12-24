"""fc4-nx (2026-12-23): the shadow maps' hand-written filter, summed as its samples arrive.

Far Cry 4's lighting shaders read 9 or 25 single samples of a shadow map around a coordinate, compare each with the pixel's depth and
add the results with bilinear weights. The Xbox compiler spread that sum over a hundred lines between other work: on the Switch every
sample stays in a register until the end. This pass finds the sum, PROVES it (each component of each statement is followed as a
polynomial in the comparisons and the two weights; only one equal to the template counts) and computes it in one place: four
samples a fetch (textureGatherOffset), added up row by row. The old statements are then dead code, which the compiler drops.

Only in the variants whose constants say that the map's samples need no conversion (950-957); others keep the old code. The samples
are the same texels (a gather at UV + 0.5 / SIZE takes floor(UV * SIZE) and the next one). Only right for point-sampled maps (Far
Cry 4's are: fc4_diag_filters_of) drawn at the game's own size (constant 926 bit 31, g_sasrtOneX: a texel's step is one).
"""
import re

TAP = re.compile(r'^\s*vec4 (_\d+) = texture\((dk_tex_b\w+), (_\d+)(?:\.(\w\w))?(?: \+ \((vec2\([-0-9., ]+\)) / (.+)\))?\);$')
TOK = re.compile(r'\s*(?:(\d+\.\d*(?:[eE][-+]?\d+)?|\d+u?)|([A-Za-z_]\w*)|(==|!=|<=|>=|&&|\|\||<<|>>|[-+*/().,\[\]?:<>&|!%^~]))')
SW = {c: i for s in ('xyzw', 'rgba') for i, c in enumerate(s)}


class Unknown(Exception):
    pass


class Eval:
    """Values are lists of components; a component is a polynomial {sorted symbols: factor}. What it does not know is a new symbol."""

    def __init__(self, taps):
        self.v, self.n, self.taps, self.steps, self.memo, self.vectors = {}, 0, taps, {}, {}, set()

    def atom(self, name=None):
        self.n += 1
        return {(name or 'a%d' % self.n,): 1.0}

    def pure(self, n, *key):
        """An unknown function's components: the same for the same arguments (every GLSL function and constant here is pure)."""
        def text(k):
            if isinstance(k, dict):
                return tuple(sorted(k.items()))
            return tuple(text(x) for x in k) if isinstance(k, (list, tuple)) else k
        key = text(key)
        if key not in self.memo:
            self.memo[key] = [self.atom() for _ in range(n)]
        return list(self.memo[key])

    def parse(self, text):
        self.t, i = [], 0
        while i < len(text):
            m = TOK.match(text, i)
            if not m:
                if text[i:].strip():
                    raise Unknown(text[i:i + 9])
                break
            self.t.append((m[1] and ('n', m[1])) or (m[2] and ('i', m[2])) or ('o', m[3]))
            i = m.end()
        self.p = 0
        r = self.expr()
        if self.p != len(self.t):
            raise Unknown(str(self.t[self.p]))
        return r

    def peek(self):
        return self.t[self.p][1] if self.p < len(self.t) else None

    def take(self, want=None):
        k = self.t[self.p]
        self.p += 1
        if want and k[1] != want:
            raise Unknown(k[1])
        return k

    @staticmethod
    def pair(a, b):
        if len(a) == 1:
            a = a * len(b)
        if len(b) == 1:
            b = b * len(a)
        if len(a) != len(b):
            raise Unknown('size')
        return zip(a, b)

    @staticmethod
    def add(a, b, f=1.0):
        r = dict(a)
        for k, c in b.items():
            r[k] = r.get(k, 0.0) + f * c
        return {k: c for k, c in r.items() if c}

    def mul(self, a, b):
        if len(a) * len(b) > 900:
            return self.atom()
        r = {}
        for k, c in a.items():
            for j, d in b.items():
                m = tuple(sorted(k + j))
                r[m] = r.get(m, 0.0) + c * d
        return {k: c for k, c in r.items() if c}

    def expr(self):
        a = self.sum()
        while self.peek() in ('==', '!=', '<', '>', '<=', '>=', '&&', '||', '&', '|', '^', '<<', '>>', '%', '?'):
            op = self.take()[1]
            if op == '?':
                b = self.expr()
                self.take(':')
                a = [self.pure(1, '?', a, x, y)[0] for x, y in self.pair(b, self.expr())]
                continue
            b = self.sum()
            if op in ('>=', '<=') and len(a) == len(b) == 1:
                a = [self.step(a[0], b[0]) if op == '>=' else self.step(b[0], a[0])]
            else:
                a = [self.pure(1, op, x, y)[0] for x, y in self.pair(a, b)]
        return a

    def sum(self):
        a = self.term()
        while self.peek() in ('+', '-'):
            f = 1.0 if self.take()[1] == '+' else -1.0
            a = [self.add(x, y, f) for x, y in self.pair(a, self.term())]
        return a

    def term(self):
        a = self.unary()
        while self.peek() in ('*', '/'):
            op = self.take()[1]
            b = self.unary()
            a = [self.mul(x, y) if op == '*' else self.pure(1, '/', x, y)[0] for x, y in self.pair(a, b)]
        return a

    def unary(self):
        if self.peek() == '-':
            self.take()
            return [{k: -c for k, c in x.items()} for x in self.unary()]
        a = self.first()
        while self.peek() == '.':
            self.take()
            s = self.take()[1]
            if any(c not in SW or SW[c] >= len(a) for c in s):
                raise Unknown(s)
            a = [a[SW[c]] for c in s]
        return a

    def args(self):
        self.take('(')
        r = []
        while self.peek() != ')':
            r.append(self.expr())
            if self.peek() == ',':
                self.take()
        self.take(')')
        return r

    def first(self):
        kind, k = self.take()
        if kind == 'n':
            c = float(k.rstrip('u'))
            return [{(): c} if c else {}]
        if k == '(':
            a = self.expr()
            self.take(')')
            return a
        if kind != 'i':
            raise Unknown(k)
        if self.peek() == '(':
            a = self.args()
            m = re.match(r'(b?vec)([234])$', k)
            if m or k == 'float':
                n = int(m[2]) if m else 1
                f = [c for x in a for c in x]
                if len(f) == 1:
                    f = f * n
                if len(f) < n:
                    raise Unknown(k)
                return f[:n]
            if k == 'dot':
                r = {}
                for x, y in self.pair(*a):
                    r = self.add(r, self.mul(x, y))
                return [r]
            if k in ('greaterThanEqual', 'lessThanEqual'):
                x, y = a if k[0] == 'g' else (a[1], a[0])
                return [self.step(p, q) for p, q in self.pair(x, y)]
            if k in ('clamp', 'abs', 'exp2', 'log2', 'min', 'max', 'inversesqrt', 'fract', 'floor', 'mix', 'sqrt', 'trunc', 'lessThan',
                     'greaterThan', 'equal', 'notEqual', 'normalize', 'sin', 'cos', 'isnan', 'not', 'uintBitsToFloat', 'floatBitsToUint',
                     'floatBitsToInt', 'intBitsToFloat', 'roundEven', 'ceil', 'sign', 'pow', 'mod', 'int', 'uint', 'bool'):
                n = max(len(x) for x in a)
                return [self.pure(1, k, [x[c if len(x) > 1 else 0] for x in a])[0] for c in range(n)] if all(len(x) in (1, n) for x in a) and k != 'normalize' else self.pure(n, k, a)
            if k in ('texture', 'textureLod', 'textureGrad'):
                return self.pure(4, k, a)
            if k in ('textureSize', 'dk_txq_check'):
                return self.pure(2, k, a)
            if k == 'dk_sel':
                return self.pure(len(a[1]), k, a)
            if k in ('length', 'distance', 'any', 'all'):
                return self.pure(1, k, a)
            m = re.match(r'[ui]vec([234])$', k)
            if m:
                return self.pure(int(m[1]), k, a)
            raise Unknown(k)
        if k.startswith('dk_tex_b') or k.startswith('g_sasrt') or k in ('true', 'false', 'g_banjoTxq'):
            return self.pure(1, k)
        if k in ('g_UboPixel', 'g_UboShared', 'g_UboTexSize') and self.peek() == '.':
            for want in ('.', 'v', '['):
                self.take(want)
            at = self.expr()
            self.take(']')
            return self.pure(4, k, at)
        if k not in self.v:
            if re.match(r'_\d+$', k) and k not in self.vectors:
                return self.pure(1, k)  # a whole number or a bool: set once
            raise Unknown(k)
        return self.v[k]

    def whole(self, poly):
        """The one symbol of a value: its own, or one that stands for the expression."""
        k = next(iter(poly)) if len(poly) == 1 else ()
        return poly if len(k) == 1 and poly[k] == 1.0 else self.pure(1, 'value', poly)[0]

    def step(self, tap, ref):
        t = next(iter(tap)) if len(tap) == 1 else ()
        ref = self.whole(ref)
        r = next(iter(ref))
        if len(t) == 1 and t[0] in self.taps and len(r) == 1 and ref[r] == 1.0 and tap[t] == 1.0:
            s = 's%s>%s' % (t[0], r[0])
            self.steps[s] = (t[0], r[0])
            return {(s,): 1.0}
        return self.pure(1, '>=', tap, ref)[0]


def _offset(v):
    p = [float(x) for x in v[5:-1].split(',')]
    return (int(p[0]), int(p[-1])) if all(x == int(x) for x in p) else None


def _match(poly, steps, taps):
    """(factor, its symbols, ref, fx, fy, radius, rest) when the polynomial is factor * the template's sum over every tap + rest."""
    used = {k for m in poly for k in m if k in steps}
    if {steps[k][0] for k in used} != set(taps) or len({steps[k][1] for k in used}) != 1 or len(used) != len(taps):
        return None
    rest = {m: c for m, c in poly.items() if not any(k in steps for k in m)}
    poly = {m: c for m, c in poly.items() if m not in rest}
    if any(sum(k in steps for k in m) != 1 for m in poly) or len(rest) > 40:
        return None
    of = {taps[steps[k][0]]: {} for k in used}
    for m, c in poly.items():
        s = next(k for k in m if k in steps)
        of[taps[steps[s][0]]][tuple(k for k in m if k != s)] = c
    r = max(abs(o[0]) for o in of)
    if set(of) != {(x, y) for x in range(-r, r + 1) for y in range(-r, r + 1)}:
        return None
    mid = of[0, 0]
    if len(mid) != 1:
        return None
    by = next(iter(mid))  # what the whole sum is multiplied with
    for o, p in of.items():
        q = {}
        for m, c in p.items():
            m = list(m)
            for k in by:
                if k not in m:
                    return None
                m.remove(k)
            q[tuple(m)] = c
        of[o] = q
    a, right, down = mid[by], of[r, 0], of[0, r]
    if len(right) != 1 or len(down) != 1:
        return None
    (fx, cx), (fy, cy) = next(iter(right.items())), next(iter(down.items()))
    if len(fx) != 1 or len(fy) != 1 or cx != a or cy != a or fx == fy:
        return None
    wx = lambda i, f: {(): 1.0, f: -1.0} if i == -r else {f: 1.0} if i == r else {(): 1.0}
    for (x, y), got in of.items():
        want = {}
        for k, c in wx(x, fx).items():
            for j, d in wx(y, fy).items():
                m = tuple(sorted(k + j))
                want[m] = want.get(m, 0.0) + a * c * d
        if want != got:
            return None
    return a, by, steps[next(iter(used))][1], fx[0], fy[0], r, rest


def _block(ind, tag, tex, r, batch):
    """The sum's statements: rows of gathers, each row added before the next (batch: rows fetched together)."""
    w = lambda i, f: '(1.0 - dk_f%s%s)' % (f, tag) if i == -r else 'dk_f%s%s' % (f, tag) if i == r else ''
    def weight(x, y):
        if x > r or y > r:
            return '0.0'
        return ' * '.join(p for p in (w(x, 'x'), w(y, 'y')) if p) or '1.0'
    out, rows = [], list(range(-r, r + 1, 2))
    for b in range(0, len(rows), batch):
        got = []
        for y in rows[b:b + batch]:
            for x in range(-r, r + 1, 2):
                g = 'dk_g%s_%d_%d' % (tag, x + r, y + r)
                out.append('%svec4 %s = textureGatherOffset(%s, dk_c%s, ivec2(%d, %d), 0);' % (ind, g, tex, tag, x, y))
                got.append((g, x, y))
        for g, x, y in got:
            c = [(n, weight(*o)) for n, o in (('x', (x, y + 1)), ('y', (x + 1, y + 1)), ('z', (x + 1, y)), ('w', (x, y))) if weight(*o) != '0.0']
            s = ''.join(n for n, _ in c)
            t = 'vec%d' % len(c) if len(c) > 1 else 'float'
            cmp = '%s(greaterThanEqual(%s.%s, %s(dk_r%s)))' % (t, g, s, t, tag) if len(c) > 1 else 'float(%s.%s >= dk_r%s)' % (g, s, tag)
            if all(k == '1.0' for _, k in c):
                e = 'dot(%s, %s(1.0))' % (cmp, t) if len(c) > 1 else cmp
            else:
                e = 'dot(%s, %s(%s))' % (cmp, t, ', '.join(k for _, k in c)) if len(c) > 1 else '%s * (%s)' % (cmp, c[0][1])
            out.append('%sdk_sum%s += %s;' % (ind, tag, e))
    return out


GATE = ''  # a test text's condition for this form (tools/fc4_forms.py)


def pass_shadowsum(text, batch=1):
    lines = text.split('\n')
    main = next((i for i, l in enumerate(lines) if 'void main' in l), 0)
    grids = {}
    for i in range(main, len(lines)):
        m = TAP.match(lines[i])
        if m:
            grids.setdefault((m[2], m[3], m[4] or 'xy'), []).append((i, m))
    ins, done, why = {}, 0, []
    for (tex, uv, sw), all_taps in grids.items():
        taps, size, bad = {}, set(), False
        for i, m in all_taps:
            o = _offset(m[5]) if m[5] else (0, 0)
            bad = bad or o is None or o in taps.values()
            taps[m[1]] = o
            if m[6]:
                size.add(m[6])
        if len(taps) not in (9, 25):
            continue
        if bad or len(size) != 1:
            why.append('taps')
            continue
        r = _one(lines, all_taps, taps, tex, uv, sw, size.pop(), batch, '%d' % done, ins)
        if r:
            why.append(r)
        else:
            done += 1
    if not done or 'const bool g_sasrtOneX' not in text:
        return text, 0, why
    out = []
    for i, l in enumerate(lines):
        out.append(l)
        out += ins.get(i, [])
    return '\n'.join(out), done, why


STMT = re.compile(r'^(\s*)(?:(?:float|[b]?vec[234]) )?(_\d+)(?:\.([xyzw]+))?(?: = (.*))?;$')


def _one(lines, all_taps, taps, tex, uv, sw, size, batch, tag, ins):
    first = all_taps[0][0]
    ev = Eval(taps)
    for t in taps:
        ev.v[t] = [{(t,): 1.0}] + [ev.atom() for _ in range(3)]
    names = {}  # symbol -> (line it is set in, 'variable.component')
    depth, cond, loops = 0, None, []
    start = next(k for k, l in enumerate(lines) if 'void main' in l)
    for l in lines[:start]:  # the globals
        m = re.match(r'(?:layout\(.*?\) )?(?:(?:smooth|flat|noperspective|in|centroid) )*(float|vec[234]) (\w+)( = .*)?;$', l)
        if m:
            ev.v[m[2]] = [ev.atom() for _ in range(1 if m[1] == 'float' else int(m[1][3]))]
    ev.vectors = {m[1] for l in lines for m in [re.match(r'\s*[bui]vec[234] (_\d+)', l)] if m}
    i = start + 2
    taplines = {j for j, _ in all_taps}
    while i < len(lines):
        l = lines[i]
        if i in taplines:
            i += 1
            continue
        if l.strip() == '{' or l.lstrip().startswith(('if (', 'for (', 'while (', 'do')) and depth == 0:
            # A block: a tap's conversion ("if (C) { ... OUT = ...; } else { OUT = TAP; }") or anything else, whose results are unknown.
            j, d = i, 0
            while True:
                d += lines[j].count('{') - lines[j].count('}')
                j += 1
                if d == 0 and lines[j - 1].strip() == '}' and lines[j].strip() != 'else':
                    break
                if j >= len(lines) - 1:
                    return 'no sum'
            block = lines[i:j]
            if 'g_fc4Form' in block[0]:  # another form's statements (tools/fc4_forms.py)
                i = j
                continue
            if i < first < j:
                # The samples are in this block (the lights' loop): on into it, with what it sets unknown (an earlier turn may have).
                for b in block:
                    for q in set(re.findall(r'(_\d+)(?:\.\w+)? = ', b)):
                        if q in ev.v:
                            _forget(ev, names, q, i)
                loops.append((i, j))
                i += 1 if l.strip() == '{' else next(k for k in range(i, j) if lines[k].strip() == '{') + 1 - i
                continue
            tail = re.match(r'\s*(_\d+) = (_\d+);$', block[-2]) if len(block) > 3 else None
            head = re.match(r'\s*if \((_\d+)\)$', block[0])
            if tail and head and tail[2] in taps and block[-4].strip() == 'else':
                ev.v[tail[1]] = ev.v[tail[2]]
                c = _identity(lines, i, head[1])
                if not c or cond not in (None, c):
                    return 'conversion'
                cond = c
            else:
                for b in block:
                    m = STMT.match(b)
                    if m and m[2] in ev.v:
                        _forget(ev, names, m[2], j - 1)
            i = j
            continue
        m = STMT.match(l)
        if m:
            t = re.match(r'\s*(float|vec[234]) ', l)
            n = 1 if t and t[1] == 'float' else int(t[1][3]) if t else None
            try:
                val = ev.parse(m[4]) if m[4] else None
            except (Unknown, IndexError):
                val = None
            if n is None and m[2] not in ev.v:
                i += 1
                continue
            old = ev.v.get(m[2])
            if n is not None:
                old = [ev.atom() for _ in range(n)]
            at = [SW[c] for c in m[3]] if m[3] else list(range(len(old)))
            if val is not None and len(val) == 1:
                val = val * len(at)
            if val is None or len(val) != len(at):
                val = [ev.atom() for _ in at]
            new = list(old)
            for c, v in zip(at, val):
                new[c] = v
                if v and set(v) != {()} and not any(k in ev.steps or k in taps for q in v for k in q):
                    k = next(iter(ev.whole(v)))[0]
                    if k not in names:
                        names[k] = (i, m[2] + ('.' + 'xyzw'[c] if len(new) > 1 else ''))
                    if len({x for q in v for x in q}) > 2 or any(abs(n) != 1.0 for n in v.values()):
                        new[c] = ev.whole(v)
            ev.v[m[2]] = new
            for c in at:
                f = _match(new[c], ev.steps, taps)
                if not f:
                    continue
                scale, by, ref, fx, fy, r, rest = f
                if cond is None:
                    return 'no conversion found'
                # The factor and the added value: as a variable holds them whole, or symbol by symbol.
                w = next(iter(ev.whole({by: 1.0})))[0] if by else None
                by = (w,) if w in names else by
                w = next(iter(ev.whole(rest)))[0] if rest and set(rest) != {()} else None
                rest = {(w,): 1.0} if w in names else rest
                need = sorted({ref, fx, fy} | set(by) | {k for q in rest for k in q})
                if any(k not in names for k in need) or len(rest) > 3:
                    return 'names'
                if any(sum(bool(re.match(r'\s*(?:\w+ )?%s(?:\.\w+)? = ' % q, x)) for x in lines) != 1 for q in set(re.findall(r'_\d+', size))):
                    return 'size'
                ind = m[1]
                ins.setdefault(first - 1, []).append('%svec2 dk_c%s = %s.%s;' % (ind, tag, uv, sw))
                # Every value the sum reads, kept where it is set (its variable may be set again before the sum).
                at_sum = {}
                for k in need:
                    kept = {ref: 'dk_r%s' % tag, fx: 'dk_fx%s' % tag, fy: 'dk_fy%s' % tag}.get(k, 'dk_%s_%s' % (k, tag))
                    at_sum[k] = kept
                    var = names[k][1].split('.')[0]
                    if names[k][0] >= i or (names[k][0] < first - 1 and any(
                            re.search(r'%s(?:\.\w+)? = ' % var, x) for x in lines[names[k][0] + 1:first])):
                        return 'order'
                    ins.setdefault(max(names[k][0], first - 1), []).append('%sfloat %s = %s;' % (ind, kept, names[k][1]))
                value = ' * '.join(['dk_sum%s' % tag] + [at_sum[k] for k in by] + ([repr(scale)] if scale != 1.0 else []))
                for q, n2 in rest.items():
                    value += ' + ' + ' * '.join([at_sum[k] for k in q] + ([repr(n2)] if n2 != 1.0 or not q else []))
                x = m[2] + ('.' + 'xyzw'[c] if len(new) > 1 else '')
                ins.setdefault(i, []).extend(['%sif (%s)' % (ind, GATE + cond), ind + '{', '%s    dk_c%s += vec2(0.5) / %s;' % (ind, tag, size), '%s    float dk_sum%s = 0.0;' % (ind, tag)] +
                                            _block(ind + '    ', tag, tex, r, batch) + ['%s    %s = %s;' % (ind, x, value), ind + '}'])
                return None
        i += 1
    return 'no sum'


def _forget(ev, names, var, line):
    ev.v[var] = [ev.atom() for _ in ev.v[var]]
    for c, a in enumerate(ev.v[var]):
        names[next(iter(a))[0]] = (line, var + ('.' + 'xyzw'[c] if len(ev.v[var]) > 1 else ''))


def _identity(lines, at, name):
    """The condition under which a tap's conversion is none: from "if (A) { NAME = E != 0; } else { NAME = true; }" just before."""
    for j in range(at - 1, max(at - 24, 0), -1):
        m = re.match(r'\s*%s = (_\d+) != 0;$' % name, lines[j])
        if m:
            h = re.match(r'\s*if \((_\d+)\)$', lines[j - 2])
            if not h or not re.match(r'\s*%s = true;$' % name, lines[j + 4]):
                return None
            for k in range(j, 0, -1):
                q = re.match(r'\s*int %s = (g_sasrtConvKnown\d+) \?' % m[1], lines[k])
                if q:
                    return 'g_sasrtOneX && %s && %s && %s == 0' % (q[1], h[1], m[1])
            return None
    return None


if __name__ == '__main__':
    import collections
    import glob
    import os
    import sys
    a = [x for x in sys.argv[1:] if not x.startswith('--')]
    batch = next((int(x.split('=')[1]) for x in sys.argv if x.startswith('--batch=')), 1)
    src, dst = a[0], a[1]
    os.makedirs(dst, exist_ok=True)
    n, w = collections.Counter(), collections.defaultdict(list)
    for f in ([os.path.join(src, 'ps_%s.glsl' % h) for h in a[2:]] or sorted(glob.glob(os.path.join(src, 'ps_*.glsl')))):
        out, k, why = pass_shadowsum(open(f, encoding='utf-8').read(), batch)
        n[k, len(why)] += 1
        for y in why:
            w[y].append(os.path.basename(f)[3:11])
        if k:
            open(os.path.join(dst, os.path.basename(f)), 'w', encoding='utf-8', newline='\n').write(out)
    print('(sums rewritten, grids left): shaders', dict(sorted(n.items())))
    for y, x in w.items():
        print('left, %s: %d %s' % (y, len(x), x[:6]))
