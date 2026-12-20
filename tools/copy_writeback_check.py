#!/usr/bin/env python3
"""Port 815 (mua-nx 53c8f885, 2026-12-14): every localized copy's returns against what its callers read.

A copy (app/generated/hot/n_*.h, tools/localize_native.py) holds the context registers it uses in C++ locals
(`PPCRegister l_r3 = ctx.r3;`) and stores them back on its way out (`ctx.r3 = l_r3;`), only those changed on the path
taken (changed-only write-backs) and only those a caller may read (several liveness rules). If one of those rules is wrong
the caller reads a stale register: MUA Gold's startup crash (2026-12-13, idea 119 skipped a member's calls of itself,
sub_8245BAF8 lost r3 at every return).

This check trusts none of them. For every function body of every copy (the roots, the members in the context form, the
by-reference members' own locals) it follows the statements, the jumps and the labels, and keeps the set of locals that
differ from their context register (dirty): an assignment makes a local dirty, a store to ctx or a reload from ctx makes it
clean, a by-reference member call makes every local it is handed dirty. At each return (not the guard's abort paths) a
dirty register a caller may rely on is reported when tools/reg_liveness.py (out/reg_liveness.json) finds it live after a
call of that function somewhere in the program. What a caller may rely on after a call: the results (r3, f1, v2) and the
registers a callee keeps (r13-r31, f14-f31, v14-v31, cr2-cr4); the 360 compiler's code never reads a volatile register a
call left without writing it first (--all: every register, which mostly gives false reports through the pointer calls
that follow, which the analysis must assume take r3-r10 as arguments).

  python tools/copy_writeback_check.py [--gen app/generated] [--show N] [--all] [--cr] [--root DIR]
Reads DIR/out/reg_liveness.json and DIR/out/localize_index.json (DIR: this tree by default). Exit status 1 when anything is
reported. Test: tools/tests/copy_writeback_check_test.py.
"""
import argparse
import glob
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEF = re.compile(r'^(?:BANJO_HOT_ROOT_SPEC |\[\[gnu::[^\]]*\]\] )?static (?:inline )?void (f_sub_[0-9A-F]{8})\((.*)\) \{\s*$')
LOCAL = re.compile(r'^\t(?:PPCRegister|PPCVRegister|PPCCRRegister|PPCXERRegister|double|uint64_t) l_(\w+) = ctx\.(\w+);')
LABEL = re.compile(r'^(loc_[0-9A-F]{8}):\s*$')
GUARD_RET = re.compile(r'if \(s\.(?:Stopped|Open)\(\)\) return;|\{ s\.Open\(\); return; \}')
# the events of one line, in order
EVENT = re.compile(
    r'(?P<store>ctx\.(?P<sr>\w+) = l_(?P<sl>\w+);)'
    r'|(?P<assign>\bl_(?P<ar>\w+)(?:\.\w+)?(?:\[[^\]]*\])? (?:[-+*/|&^]|<<|>>)?= (?P<rhs>[^;]*);)'
    r'|(?P<refcall>\bf_sub_(?P<callee>[0-9A-F]{8})\(ctx, base, s, (?P<args>[^)]*)\))'
    r'|(?P<ctxcall>\b(?:[fo]_sub_(?P<cf>[0-9A-F]{8})\(ctx, base, s\)|(?:__imp__)?sub_(?P<ci>[0-9A-F]{8})\(ctx, base\)'
    r'|REX_CALL_INDIRECT_FUNC_AT(?:_NC)?\())'
    r'|(?P<goto>goto (?P<gl>loc_[0-9A-F]{8});)'
    r'|(?P<ret>\breturn;)')


def reg_bit(reg):
    k = re.match(r'^([rfv])(\d+)$', reg)
    if k:
        n = int(k.group(2))
        return n if k.group(1) == 'r' else 32 + n if k.group(1) == 'f' else 64 + n
    c = re.match(r'^cr([0-7])$', reg)
    if c:
        return 192 + int(c.group(1))
    return {'ctr': 200, 'xer': 201}.get(reg)


def kept_or_result(r):
    k = re.match(r'^([rfv])(\d+)$', r)
    if k:
        n = int(k.group(2))
        return (k.group(1) == 'r' and (n == 3 or n >= 13)) or (k.group(1) == 'f' and (n == 1 or n >= 14)) or \
            (k.group(1) == 'v' and (n == 2 or 14 <= n <= 31 or n >= 64))
    return r in ('cr2', 'cr3', 'cr4')


def split_if(line):
    """(condition, the statement it guards, what follows it on the line) for `if (...) X rest`, else None."""
    t = line.strip()
    if not t.startswith('if ('):
        return None
    depth = 0
    for i, c in enumerate(t):
        if c == '(':
            depth += 1
        elif c == ')':
            depth -= 1
            if depth == 0:
                cond, after = t[:i + 1], t[i + 1:].strip()
                break
    else:
        return None
    if after.startswith('{'):
        depth = 0
        for i, c in enumerate(after):
            if c == '{':
                depth += 1
            elif c == '}':
                depth -= 1
                if depth == 0:
                    return cond, after[:i + 1], after[i + 1:].strip()
        return cond, after, ''
    k = after.find(';')
    return cond, after[:k + 1], after[k + 1:].strip()


WRITES = {}


def writes(f, idx, seen=None):
    """The registers function `f` (an address) or anything it calls directly may write (localize_index.json)."""
    if f in WRITES:
        return WRITES[f]
    seen = seen if seen is not None else set()
    if f in seen:
        return set()
    seen.add(f)
    e = idx.get('sub_' + f)
    if e is None:
        return None
    out = set(e.get('written', []))
    for c in e.get('callees', []):
        m = re.search(r'sub_([0-9A-F]{8})$', c)
        if not m:
            continue
        w = writes(m.group(1), idx, seen)
        if w is None:
            return None
        out |= w
    WRITES[f] = out
    return out


READS = {}


def reads(f, idx, seen=None):
    """The context registers function `f` or anything it calls directly may use (localize_index.json 'regs')."""
    if f in READS:
        return READS[f]
    seen = seen if seen is not None else set()
    if f in seen:
        return set()
    seen.add(f)
    e = idx.get('sub_' + f)
    if e is None:
        return None
    out = set(e.get('regs', []))
    for c in e.get('callees', []):
        m = re.search(r'sub_([0-9A-F]{8})$', c)
        if not m:
            continue
        w = reads(m.group(1), idx, seen)
        if w is None:
            return None
        out |= w
    READS[f] = out
    return out


SKIP_DIRECT = {}  # (caller, callee) -> registers every site lets go
SKIP_INDIRECT = {}
SKIP_ANY = {}  # (caller, callee) -> registers some site lets go
UE_OF = {}  # callee -> registers it reads on entry (a lower bound, from the sites)
SKIP_INDIRECT_ANY = {}
CUR = [None]
ARGS = {'r1'} | {f'r{n}' for n in range(3, 11)} | {f'f{n}' for n in range(1, 14)}
CALL_REPORTS = []


def run(body, held, idx):
    """Yield (line index, dirty set) at every real return, by a fixpoint over labels."""
    labels = {}
    for k, l in enumerate(body):
        m = LABEL.match(l)
        if m:
            labels[m.group(1)] = k
    at_label = {name: None for name in labels}  # incoming dirty sets (None: not reached yet)
    results = {}

    def events(text, dirty, edges, rets, k):
        """Apply the events of `text` to `dirty` (a set, changed in place); goto edges and returns recorded.
        Returns False when the text ends in an unconditional exit."""
        text = GUARD_RET.sub('', text)
        exited = False
        for m in EVENT.finditer(text):
            if m.group('store'):
                if m.group('sr') == m.group('sl'):
                    dirty.discard(m.group('sr'))
            elif m.group('assign'):
                r = m.group('ar')
                if r in held:
                    if m.group('rhs').strip() == 'ctx.' + r:
                        dirty.discard(r)
                    else:
                        dirty.add(r)
            elif m.group('refcall'):
                w = writes(m.group('callee'), idx)
                for a in m.group('args').split(','):
                    a = a.strip()
                    if a.startswith('l_') and a[2:] in held and a[2:] != 'r1' and (w is None or a[2:] in w):
                        dirty.add(a[2:])
            elif m.group('ctxcall'):
                f_ = m.group('cf') or m.group('ci')
                # must be handed: every register no site of this call (this caller, this callee; an indirect call: any
                # of the caller's indirect sites) lets go in tools/reg_liveness.py's skip mask (UE of the callee, or
                # live after the call)
                if f_:
                    # what the callee reads on entry (the same at every site): a register some site needs without it
                    # being live after that site (tools/reg_liveness.py: hand-over = UE | live after)
                    u = UE_OF.get(f_)
                    want = {r for r in dirty if reg_bit(r) is not None and (u is None or u >> reg_bit(r) & 1)}
                    sure = want if u is not None else set()
                else:
                    sk = SKIP_INDIRECT.get(CUR[0])
                    sk_any = SKIP_INDIRECT_ANY.get(CUR[0])
                    want = {r for r in dirty if reg_bit(r) is not None and not (sk is not None and sk >> reg_bit(r) & 1)}
                    sure = {r for r in want if not (sk_any is not None and sk_any >> reg_bit(r) & 1)}
                for r in sorted(dirty & want & held):
                    CALL_REPORTS.append((k, r, ('SURE ' if r in sure else 'some site: ') + (f_ or 'indirect')))
                rest = text[m.end():]
                for rm in re.finditer(r'\bl_(\w+) = ctx\.(\w+);', rest):
                    if rm.group(1) == rm.group(2):
                        w_ = writes(f_, idx) if f_ else None
                        if rm.group(1) in dirty and rm.group(1) not in want and (w_ is None or rm.group(1) not in w_) and \
                                (f_ or rm.group(1) == 'r1' or (kept_or_result(rm.group(1)) and rm.group(1) not in ('r3', 'f1', 'v2'))):
                            CALL_REPORTS.append((k, rm.group(1), 'reloaded unstored after ' + (f_ or 'indirect')))
                        dirty.discard(rm.group(1))
            elif m.group('goto'):
                edges.append((m.group('gl'), set(dirty)))
                exited = True
            elif m.group('ret'):
                rets.append((k, set(dirty)))
                exited = True
        return not exited

    changed = True
    rounds = 0
    while changed and rounds < 50:
        changed = False
        rounds += 1
        dirty = set()  # entry: every local equals its context register
        live = True
        for k, l in enumerate(body):
            m = LABEL.match(l)
            if m:
                inc = at_label[m.group(1)]
                if live:
                    inc = (inc or set()) | dirty
                dirty = set(inc) if inc is not None else set()
                live = inc is not None
                continue
            if not live:
                continue
            edges, rets = [], []
            l = GUARD_RET.sub('', l)
            if not l.strip():
                continue
            parts = split_if(l)
            if parts is not None:
                taken = set(dirty)
                events(parts[1], taken, edges, rets, k)  # the guarded statement, only on its branch
                fall = events(parts[2], dirty, edges, rets, k) if parts[2] else True  # the rest: the other branch
            elif l.strip().startswith(('switch', 'case', 'default')):
                fall = events(l, set(dirty), edges, rets, k) or not l.strip().startswith('default')
                fall = True
            else:
                fall = events(l, dirty, edges, rets, k)
            for name, ds in edges:
                if name in at_label:
                    old = at_label[name]
                    new = ds if old is None else (old | ds)
                    if old is None or new != old:
                        at_label[name] = new
                        changed = True
            for kk, ds in rets:
                prev = results.get(kk, set())
                results[kk] = prev | ds
            if not fall:
                live = False
    return results


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--root', default=ROOT, help='the tree whose out/ holds reg_liveness.json and localize_index.json')
    ap.add_argument('--gen', default=None, help='the generated folder (default: ROOT/app/generated)')
    ap.add_argument('--show', type=int, default=0, help='print the return lines of the first N reports')
    ap.add_argument('--cr', action='store_true', help='CR fields, CTR and XER too (left out by default: the ABI rule)')
    ap.add_argument('--all', action='store_true', help='every register, the volatile ones too (mostly false reports)')
    a = ap.parse_args()
    a.gen = a.gen or os.path.join(a.root, 'app', 'generated')
    for need in ('reg_liveness.json', 'localize_index.json'):
        if not os.path.exists(os.path.join(a.root, 'out', need)):
            sys.exit('copy_writeback_check: %s not found: run tools/reg_liveness.py and tools/localize_native.py first' % os.path.join(a.root, 'out', need))
    lv = json.load(open(os.path.join(a.root, 'out', 'reg_liveness.json')))
    live_out = {int(k, 16): int(v, 16) for k, v in lv['live_out'].items()}
    idx = json.load(open(os.path.join(a.root, 'out', 'localize_index.json')))['funcs']
    after_of = {}  # (caller, callee) -> union of what is live after its sites
    for caller, rows in lv['sites'].items():
        for row in rows:
            key = (caller, row[1])
            sk = int(row[2], 16)
            SKIP_DIRECT[key] = sk if key not in SKIP_DIRECT else (SKIP_DIRECT[key] & sk)
            SKIP_ANY[key] = SKIP_ANY.get(key, 0) | sk
            if len(row) > 3:
                UE_OF[row[1]] = UE_OF.get(row[1], 0) | (~sk & ~int(row[3], 16) & ((1 << 202) - 1))
            after_of[key] = after_of.get(key, 0) | (int(row[3], 16) if len(row) > 3 else (1 << 202) - 1)
    for caller, rows in lv.get('indirect', {}).items():
        for row in rows:
            sk = int(row[1], 16)
            SKIP_INDIRECT[caller] = sk if caller not in SKIP_INDIRECT else (SKIP_INDIRECT[caller] & sk)
            SKIP_INDIRECT_ANY[caller] = SKIP_INDIRECT_ANY.get(caller, 0) | sk
    reports = []
    call_reports = []
    funcs = 0
    for path in sorted(glob.glob(os.path.join(a.gen, 'hot', 'n_*.h'))):
        lines = open(path, encoding='utf-8', errors='replace').read().split('\n')
        root = os.path.basename(path)[2:10]
        in_copy = {mm.group(1)[6:] for mm in (DEF.match(l) for l in lines) if mm}
        i = 0
        while i < len(lines):
            m = DEF.match(lines[i])
            if not m:
                i += 1
                continue
            name = m.group(1)
            j = i + 1
            while j < len(lines) and lines[j] != '}':
                j += 1
            body = lines[i + 1:j]
            funcs += 1
            held = set()
            for l in body:
                lm = LOCAL.match(l)
                if lm and lm.group(1) == lm.group(2):
                    held.add(lm.group(1))
            mask = live_out.get(int(name[6:], 16))
            CUR[0] = name[6:]
            if name[6:] != root:  # a member: reached only from this copy's own calls of it
                callers = [c for c in in_copy if (c, name[6:]) in after_of]
                mask = None
                for c in callers:
                    mask = (mask or 0) | after_of[(c, name[6:])]
            CALL_REPORTS.clear()
            for k, dirty in sorted(run(body, held, idx).items()):
                for r in sorted(dirty):
                    b = reg_bit(r)
                    if b is None or (b >= 192 and not a.cr) or r == 'r1':
                        continue
                    if not a.all and not kept_or_result(r):
                        continue
                    if mask is None or mask >> b & 1:
                        reports.append((os.path.basename(path), name, r, i + 2 + k, body[k].strip()[:160]))
                pass
            for k, r, f_ in sorted(set(CALL_REPORTS)):
                call_reports.append((os.path.basename(path), name, r, i + 2 + k, f_, body[k].strip()[:200]))
            i = j + 1
    cb = {}
    for rep in call_reports:
        cb.setdefault((rep[0], rep[1]), []).append(rep)
    print(f'calls: {len(call_reports)} calls x registers changed and not handed to a callee that may read them, in '
          f'{len(cb)} functions')
    for (f, n), reps in sorted(cb.items())[:300]:
        print(f'  {f} {n}: ' + ', '.join(sorted({r[2] for r in reps})) + f' at {len(reps)} call(s), line {reps[0][3]} '
              f'(callee {reps[0][4]})')
    for rep in call_reports[:a.show]:
        print(f'    {rep[0]}:{rep[3]} {rep[2]} -> {rep[4]}: {rep[5]}')
    by = {}
    for rep in reports:
        by.setdefault((rep[0], rep[1]), []).append(rep)
    print(f'copy_writeback_check: {funcs} function bodies; {len(reports)} returns x registers changed and not stored '
          f'while a caller may read them, in {len(by)} functions')
    regs = {}
    for rep in reports:
        regs[rep[2]] = regs.get(rep[2], 0) + 1
    if regs:
        print('  by register: ' + ', '.join(f'{r} {n}' for r, n in sorted(regs.items(), key=lambda x: -x[1])))
    for (f, n), reps in sorted(by.items())[:300]:
        print(f'  {f} {n}: ' + ', '.join(sorted({r[2] for r in reps})) + f' at {len(reps)} return(s), line {reps[0][3]}')
    for rep in reports[:a.show]:
        print(f'    {rep[0]}:{rep[3]} {rep[2]}: {rep[4]}')
    return 1 if reports or call_reports else 0


if __name__ == '__main__':
    sys.exit(main())
