"""fc4-nx (2026-12-23): a shadow map's 9 or 25 samples are not taken where they cannot change the pixel.

Far Cry 4's lights compute T, the filtered shadow, for every pixel and then use it as min((T / 16 - b) * w + b, b) (b: the stored
visibility, w: the fade with distance, a clamp) or times a light's strength. With b or w (or the strength) zero, T has no effect.
fc4_shadowsum_pass.py's evaluation proves which sum is T; here every later use of T is followed too, and only when each one is known
to ignore T for a zero the samples go into "if (none of them is zero)". The samples stay as they are (single fetches: gathering four
at a time was measured slower), as textureLod 0 (the maps have one level; a branch has no derivatives).
"""
import re

import fc4_shadowsum_pass as sp


def _has(x):
    if isinstance(x, dict):
        return any('T' in m for m in x)
    return isinstance(x, (list, tuple)) and any(_has(y) for y in x)


def _polys(x):
    if isinstance(x, dict):
        yield x
    elif isinstance(x, (list, tuple)):
        for y in x:
            yield from _polys(y)


class Eval(sp.Eval):
    """'T' is the filtered shadow. uses: for each place T is used up in, the symbols that make it matter (all must be non-zero)."""

    def __init__(self, taps):
        super().__init__(taps)
        self.uses, self.lost, self.positive = [], None, set()

    def pure(self, n, *key):
        a = key[1] if len(key) > 1 else None
        if key[0] == 'mix' and n == 1 and _has(a):
            x, y, t = a
            return [self.add(self.add(x, self.mul(x, t), -1.0), self.mul(y, t))]
        if key[0] != 'value' and _has(key[1:]):
            for p in _polys(key[1:]):
                if _has(p):
                    self.use(key[0], a, p)
        r = super().pure(n, *key)
        if key[0] == 'clamp' and n == 1 and isinstance(a[1], dict) and (not a[1] or (set(a[1]) == {()} and a[1][()] >= 0)):
            self.positive.add(next(iter(r[0]))[0])
        return r

    def mul(self, a, b):
        if len(a) * len(b) > 900 and (_has(a) or _has(b)):
            self.lost = 'size'
        return super().mul(a, b)

    def use(self, k, a, p):
        t, rest = {}, {}
        for m, c in p.items():
            if 'T' in m:
                m = list(m)
                m.remove('T')
                t[tuple(m)] = c
            else:
                rest[m] = c
        if any('T' in m for m in t):
            self.lost = 'T * T'
            return
        if k == 'min' and isinstance(a, list) and len(a) == 2 and len(t) == 1:
            q = a[1] if a[0] is p else a[0]
            (w, c), = t.items()
            if not _has(q) and q and c > 0 and all(x in self.positive for x in w) and set(q) != {()}:
                d, wq = self.add(rest, q, -1.0), self.mul({w: 1.0}, q)
                m0 = next(iter(wq))
                f = -d.get(m0, 0.0) / wq[m0]
                if f > 0 and self.add(d, wq, f) == {}:
                    self.uses.append(set(w) | {next(iter(self.whole(q)))[0]})
                    return
        common = None
        for m in t:
            common = set(m) if common is None else common & set(m)
        if common:
            self.uses.append(common)
        else:
            self.lost = 'use in ' + k


GATE = ''  # a test text's condition for this form (tools/fc4_forms.py): the first form's samples stay beside it


def _names_in(text):
    return set(re.findall(r'\b_\d+\b', text))


def _reads(ev, text):
    """Each component with the shadow in it that the text names (an assignment to it does not count) is used up there."""
    for m in re.finditer(r'\b(_\d+)(?:\.([xyzw]+))?\b(?! = )', text):
        x = ev.v.get(m[1])
        for c in (m[2] or 'xyzw'[:len(x)]) if x else '':
            if sp.SW[c] < len(x) and _has(x[sp.SW[c]]):
                ev.use('text', None, x[sp.SW[c]])


def pass_shadowskip(text):
    lines = text.split('\n')
    main = next((i for i, l in enumerate(lines) if 'void main' in l), 0)
    grids = {}
    for i in range(main, len(lines)):
        m = sp.TAP.match(lines[i])
        if m:
            grids.setdefault((m[2], m[3], m[4] or 'xy'), []).append((i, m))
    edits, why, done = {}, [], 0
    for (tex, uv, sw), all_taps in grids.items():
        taps = {m[1]: sp._offset(m[5]) if m[5] else (0, 0) for _, m in all_taps}
        if len(taps) not in (9, 25):
            continue
        r = 'taps' if None in taps.values() or len(set(taps.values())) != len(taps) else _one(lines, main, all_taps, taps, done, edits)
        if r:
            why.append(r)
        else:
            done += 1
    if not done:
        return text, 0, why
    out = []
    for i, l in enumerate(lines):
        new, after = edits.get(i, (None, []))
        out += [l] if new is None else new
        out += after
    return '\n'.join(out), done, why


def _one(lines, main, all_taps, taps, tag, edits):
    first, ev, names = all_taps[0][0], Eval(taps), {}
    for t in taps:
        ev.v[t] = [{(t,): 1.0}] + [ev.atom() for _ in range(3)]
    for l in lines[:main]:
        m = re.match(r'(?:layout\(.*?\) )?(?:(?:smooth|flat|noperspective|in|centroid) )*(float|vec[234]) (\w+)( = .*)?;$', l)
        if m:
            ev.v[m[2]] = [ev.atom() for _ in range(1 if m[1] == 'float' else int(m[1][3]))]
    ev.vectors = {m[1] for l in lines for m in [re.match(r'\s*[bui]vec[234] (_\d+)', l)] if m}
    taplines, found, factor = {j for j, _ in all_taps}, None, None
    end = whole = max(j for j, l in enumerate(lines) if l == '}')  # main's own brace
    i = main + 2
    while i < end:
        l = lines[i]
        if i in taplines or not l.strip():
            i += 1
            continue
        if l.strip() == '{' or l.lstrip().startswith(('if (', 'for (', 'while (', 'do')):
            j, d = i, 0
            while True:
                d += lines[j].count('{') - lines[j].count('}')
                j += 1
                if j >= len(lines) or d == 0 and lines[j - 1].strip() == '}' and lines[j].strip() != 'else':
                    break
            block = lines[i:j]
            if 'g_fc4Form' in block[0]:  # another form's statements (tools/fc4_forms.py)
                i = j
                continue
            if i < first < j:
                for b in block:
                    for q in set(re.findall(r'\b(_\d+)(?:\.\w+)? = ', b)):
                        if q in ev.v and q not in taps:
                            sp._forget(ev, names, q, i)
                end = j - 1  # what leaves this block with the shadow in it is not followed
                i += 1 if l.strip() == '{' else next(k for k in range(i, j) if lines[k].strip() == '{') + 1 - i
                continue
            if found:
                _reads(ev, '\n'.join(block))
            tail = re.match(r'\s*(_\d+) = (_\d+);$', block[-2]) if len(block) > 3 else None
            if tail and re.match(r'\s*if \(_\d+\)$', block[0]) and tail[2] in taps and block[-4].strip() == 'else':
                ev.v[tail[1]] = ev.v[tail[2]]  # (a sample's conversion: the samples are only looked at as wholes here)
            else:
                for b in block:
                    m = sp.STMT.match(b)
                    if m and m[2] in ev.v:
                        sp._forget(ev, names, m[2], j - 1)
            i = j
            continue
        m = sp.STMT.match(l)
        t = re.match(r'\s*(float|vec[234]) ', l)
        n = (1 if t[1] == 'float' else int(t[1][3])) if t else None
        if not m or (n is None and m[2] not in ev.v):
            if found:
                _reads(ev, l)  # an output, a bool
            i += 1
            continue
        try:
            val = ev.parse(m[4]) if m[4] else None
        except (sp.Unknown, IndexError, ValueError):
            val = None
            if found:
                _reads(ev, m[4])
        old = [ev.atom() for _ in range(n)] if n is not None else ev.v[m[2]]
        at = [sp.SW[c] for c in m[3]] if m[3] else list(range(len(old)))
        if val is not None and len(val) == 1:
            val = val * len(at)
        if val is None or len(val) != len(at):
            if val is not None and _has(val):
                ev.lost = 'size of a statement'
                break
            val = [ev.atom() for _ in at]
        new = list(old)
        for c, v in zip(at, val):
            new[c] = v
            if v and set(v) != {()} and not _has(v) and not any(k in ev.steps or k in taps for q in v for k in q):
                k = next(iter(ev.whole(v)))[0]
                if k not in names:
                    names[k] = (i, m[2] + ('.' + 'xyzw'[c] if len(new) > 1 else ''))
                if len({x for q in v for x in q}) > 2 or any(abs(z) != 1.0 for z in v.values()):
                    new[c] = ev.whole(v)
            f = sp._match(v, ev.steps, taps) if not found else None
            if f:
                scale, by, _, _, _, _, rest = f
                found = i
                factor = set(by)
                new[c] = ev.add({tuple(sorted(by + ('T',))): scale}, rest)
        ev.v[m[2]] = new
        i += 1
        if ev.lost:
            break
    if not found:
        return 'no sum'
    if end != whole:  # (the loop's next turn, or what follows it, may read these)
        _reads(ev, ' '.join(v for v, x in ev.v.items() if _has(x)))
    uses = [] if ev.lost else [u | factor for u in ev.uses]
    if not uses:
        if not factor:
            return ev.lost or 'not used'
        uses = [factor]  # the sum is only ever this factor times T
    # Where the samples are first looked at; what must be known by then.
    inner = {t: 0 for t in taps}
    look = next(j for j in range(first, len(lines)) if j not in taplines and _names_in(lines[j]) & set(inner))
    need_line, reads = first - 1, set()
    for _, m in all_taps:
        reads |= _names_in(m[0].split(' = ', 1)[1])
    for q in reads:
        sets = [j for j in range(main, len(lines)) if re.match(r'\s*(?:\w+ )?%s(?:\.\w+)?(?: = |;)' % q, lines[j])]
        before = [j for j in sets if j < look]
        if not before or any(first <= j for j in sets[1:]) and q in {m[3] for _, m in all_taps}:
            return 'coordinate'
        need_line = max(need_line, max(before))
    kept, ands = {}, []
    for u in uses:
        ok = []
        for k in sorted(u):
            if k not in names or names[k][0] >= look:
                continue
            at_line, var = names[k]
            base = var.split('.')[0]
            if at_line < first - 1 and any(re.search(r'\b%s(?:\.\w+)? = ' % base, x) for x in lines[at_line + 1:first]):
                continue
            kept[k] = (max(at_line, first - 1), var)
            ok.append(k)
        if not ok:
            return 'known too late'
        if ok not in ands:
            ands.append(ok)
    at_line = max([need_line] + [kept[k][0] for a in ands for k in a] + ([j for j, _ in all_taps] if GATE else []))
    if at_line >= look:
        return 'order'
    ind = re.match(r'\s*', lines[first])[0]
    label = lambda k: 'dk_n%d_%s' % (tag, k)
    def after(j, new):
        edits.setdefault(j, (None, []))[1].extend(new)
    for k in sorted({k for a in ands for k in a}):
        after(kept[k][0], ['%sfloat %s = %s;' % (ind, label(k), kept[k][1])])
    cond = ' || '.join('(%s)' % ' && '.join('%s != 0.0' % label(k) for k in a) for a in ands)
    body = ['%s%s%s = vec4(0.0);' % (ind, '' if GATE else 'vec4 ', t) for t in taps] + ['%sif (%s)' % (ind, cond), ind + '{']
    for j, m in all_taps:
        call = lines[j].split(' = ', 1)[1]
        body.append('%s    %s = textureLod(%s, 0.0);' % (ind, m[1], call[len('texture('):-2]))
        if not GATE:
            edits[j] = ([], edits.get(j, (None, []))[1])
    body += [ind + '}']
    after(at_line, ['%sif (%s)' % (ind, GATE), ind + '{'] + body + [ind + '}'] if GATE else body)
    return None


if __name__ == '__main__':
    import collections
    import os
    import sys
    from concurrent.futures import ProcessPoolExecutor

    src, dst = sys.argv[1:3]
    os.makedirs(dst, exist_ok=True)
    w = collections.defaultdict(list)
    n = collections.Counter()
    for h in sys.argv[3:]:
        out, k, why = pass_shadowskip(open('%s/ps_%s.glsl' % (src, h), encoding='utf-8').read())
        n[k, len(why)] += 1
        for y in why:
            w[y].append(h[:8])
        if k:
            open('%s/ps_%s.glsl' % (dst, h), 'w', encoding='utf-8', newline='\n').write(out)
    print('(skips, grids left): effects', dict(sorted(n.items())))
    for y, x in sorted(w.items(), key=lambda q: -len(q[1])):
        print('left, %s: %d %s' % (y, len(x), x[:6]))
