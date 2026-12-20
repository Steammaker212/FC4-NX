#!/usr/bin/env python3
"""Port 796 (renut_resolve_clears_held): a resolve's clear after it is held while the next resolves read rects apart from it.

  - RectsApart (backend/queued.cpp), compiled: Katamari's four 320-pixel strips are apart from one another, a strip and the whole
    target are not, rects that touch at an edge are apart, rects that share a row or a column of pixels are not;
  - a model of the queue on a strip frame: with the rule, every strip's read comes before any clear, and no read of a rect comes
    after a clear of that rect that the game issued later (the order the game's reads see is the game's own);
  - the code keeps its guards: the third before-push hook runs before the other two and not on the render thread, a held clear is
    pushed with this thread's flag set (no re-entry), and a resolve without a rect or with one not apart flushes first.

    python tools/tests/resolve_clears_held_test.py
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
bad = 0


def check(what, ok):
    global bad
    print('  %s  %s' % ('ok  ' if ok else 'FAIL', what))
    if not ok:
        bad += 1


queued = open(os.path.join(ROOT, 'app', 'src', 'renut_engine', 'gpu', 'backend', 'queued.cpp'), encoding='utf-8').read()
rt = open(os.path.join(ROOT, 'app', 'src', 'renut_engine', 'gpu', 'backend', 'render_thread.cpp'), encoding='utf-8').read()

# the guards in the code
before = rt[rt.index('inline void BeforePush() {'):]
before = before[:before.index('\n}\n')]
check('BeforePush runs the held clears\' hook first, never on the render thread',
      before.index('g_before_push3') < before.index('g_before_push2') and '!t_render_thread' in before[:before.index('g_before_push2')])
flush = queued[queued.index('void FlushHeldClears() {'):]
flush = flush[:flush.index('\n}\n')]
check('FlushHeldClears returns at once unless armed or while this thread pushes, and pushes with the flag set',
      't_held_clears_push)' in flush.split('\n')[1] and 't_held_clears_push = true;' in flush and 't_held_clears_push = false;' in flush)
qr = queued[queued.index('void QueueResolve('):]
qr = qr[:qr.index('\n}\n')]
check('QueueResolve: no rect, an empty one or one not apart flushes the held clears first',
      re.search(r'source_rect && source_rect->x2 > source_rect->x1 &&\s+source_rect->y2 > source_rect->y1', qr) is not None and 'g_ab_off_plain != 620' in qr and
      'if (!passes)\n    FlushHeldClears();' in qr)
check('a resolve that cannot be joined or held never passes a held one; a full hold flushes first',
      '(joins || h.copies)' in qr and 'FlushHeldClears();\n      PushResolve(args);' in qr)
check('a joined capture goes back to the pool as the game thread\'s (Give(.., true) is the render thread\'s own list)',
      'g_capture_pool.Give(args);' in qr and 'Give(args, true)' not in qr)
check('the held resolves go before the held clears, in their order',
      flush.index('PushResolve(h.copy[i])') < flush.index('PushResolve(h.args[i])'))  # (port 979: the pushes; port 797's join
      # loop reads h.args[i] before them, banjo-nx's sync)
check('a held clear keeps the targets, rect, values and stack headers of its resolve, and copies nothing',
      all(k in qr for k in ('ReadResolveTargets(device, held->resolve_targets)', 'held->rect = *source_rect', 'held->dest_texture_va = 0',
                            'held->depth = clear_depth', 'held->stencil = clear_stencil', 'held->stack_headers = args->stack_headers',
                            'args->flags = flags & ~0x300u')))

cxx = next((c for c in ('C:/devkitPro/msys2/clang64/bin/clang++.exe', shutil.which('clang++'), shutil.which('g++')) if c and os.path.isfile(c)), None)
apart = queued[queued.index('bool RectsApart('):]
apart = apart[:apart.index('\n}\n') + 3]
if cxx:
    code = r'''#include <cstdio>
#include <cstdint>
typedef int32_t i32;
struct ClearRect { i32 x1, y1, x2, y2; };
%s
int main() {
  ClearRect strip[4] = {{0, 0, 320, 720}, {320, 0, 640, 720}, {640, 0, 960, 720}, {960, 0, 1280, 720}}, whole{0, 0, 1280, 720};
  int bad = 0;
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j)
      bad += RectsApart(strip[i], strip[j]) != (i != j);
  for (int i = 0; i < 4; ++i) bad += RectsApart(strip[i], whole) || RectsApart(whole, strip[i]);
  ClearRect a{0, 0, 10, 10}, touch{10, 0, 20, 10}, share{9, 9, 20, 20}, below{0, 10, 10, 20};
  bad += !RectsApart(a, touch) + !RectsApart(a, below) + RectsApart(a, share) + RectsApart(share, a);
  std::printf("%%d", bad);
}
''' % apart
    with tempfile.TemporaryDirectory() as d:
        src, exe = os.path.join(d, 'r.cpp'), os.path.join(d, 'r.exe')
        open(src, 'w').write(code)
        env = dict(os.environ, PATH=os.path.dirname(cxx) + os.pathsep + os.environ['PATH'])
        p = subprocess.run([cxx, '-std=c++20', '-O1', '-o', exe, src], capture_output=True, text=True, env=env)
        check('RectsApart compiles', p.returncode == 0 or print(p.stderr[:1500]))
        if not p.returncode:
            got = subprocess.run([exe], capture_output=True, text=True, env=env).stdout
            check('strips apart from one another, not from the whole target; touching apart, sharing not: ' + got, got == '0')
    join = queued[queued.index('bool JoinResolve('):]
    join = join[:join.index('\n}\n') + 3]
    code2 = r'''#include <cstdio>
#include <cstdint>
#include <cstring>
typedef int32_t i32; typedef uint32_t u32;
struct ClearRect { i32 x1, y1, x2, y2; };
struct Fmt { u32 w[6]; };
struct DrawCapture {
  u32 dest_texture_va = 0, flags = 0, dest_level = 0, dest_slice = 0;
  bool has_rect = true, has_dest_format = false;
  Fmt dest_format{};
  u32 resolve_targets[8] = {1, 2, 3, 4, 5, 6, 7, 8};
  i32 dest_x = 0, dest_y = 0;
  ClearRect rect{};
};
%s
DrawCapture strip(i32 x) { DrawCapture c; c.dest_texture_va = 0x1000; c.rect = {x, 0, x + 320, 720}; c.dest_x = x; return c; }
int main() {
  int bad = 0;
  DrawCapture held = strip(0);
  for (i32 x = 320; x < 1280; x += 320) { DrawCapture n = strip(x); bad += !JoinResolve(held, n); }
  bad += held.rect.x1 != 0 || held.rect.x2 != 1280 || held.rect.y2 != 720;
  DrawCapture a = strip(0), gap = strip(640); bad += JoinResolve(a, gap);           // not next to it
  DrawCapture b = strip(0), shifted = strip(320); shifted.dest_x = 0; bad += JoinResolve(b, shifted);  // another offset
  DrawCapture c = strip(0), other = strip(320); other.dest_texture_va = 0x2000; bad += JoinResolve(c, other);
  DrawCapture d = strip(0), flags = strip(320); flags.flags = 4; bad += JoinResolve(d, flags);
  DrawCapture e = strip(0), src = strip(320); src.resolve_targets[0] = 9; bad += JoinResolve(e, src);
  DrawCapture f = strip(0), level = strip(320); level.dest_level = 1; bad += JoinResolve(f, level);
  DrawCapture g; g.dest_texture_va = 0x1000; g.rect = {0, 0, 1280, 360};
  DrawCapture down; down.dest_texture_va = 0x1000; down.rect = {0, 360, 1280, 720}; down.dest_y = 360;
  bad += !JoinResolve(g, down) || g.rect.y2 != 720;
  DrawCapture z = strip(0); z.dest_texture_va = 0; DrawCapture z2 = strip(320); z2.dest_texture_va = 0; bad += JoinResolve(z, z2);  // no destination
  std::printf("%%d", bad);
}
''' % join
    with tempfile.TemporaryDirectory() as d:
        src, exe = os.path.join(d, 'j.cpp'), os.path.join(d, 'j.exe')
        open(src, 'w').write(code2)
        env = dict(os.environ, PATH=os.path.dirname(cxx) + os.pathsep + os.environ['PATH'])
        p = subprocess.run([cxx, '-std=c++20', '-O1', '-o', exe, src], capture_output=True, text=True, env=env)
        check('JoinResolve compiles', p.returncode == 0 or print(p.stderr[:1500]))
        if not p.returncode:
            got = subprocess.run([exe], capture_output=True, text=True, env=env).stdout
            check('four strips join into the whole width; a gap, another offset, texture, flags, source, level or no destination '
                  'does not; strips down join too: ' + got, got == '0')
else:
    print('        (no host compiler: RectsApart and JoinResolve not run)')


# the queue's rule on Katamari's strip frame (the game's order: per strip, the depth read, then the colour read with its clear)
def apart(a, b):
    return a[2] <= b[0] or b[2] <= a[0] or a[3] <= b[1] or b[3] <= a[1]


def run(ops, rule):
    """ops: ('read', rect) or ('readclear', rect) or ('other', None). The renderer's order: list of ('read'|'clear', rect)."""
    out, held = [], []
    for kind, rect in ops:
        passes = rule and rect is not None and all(apart(rect, h) for h in held)
        if not passes:
            out += [('clear', h) for h in held]
            held = []
        if kind == 'other':
            out.append(('other', None))
            continue
        out.append(('read', rect))
        if kind == 'readclear':
            if passes:
                held.append(rect)
            else:
                out.append(('clear', rect))
    out += [('clear', h) for h in held]
    return out


strips = [(x, 0, x + 320, 720) for x in (0, 320, 640, 960)]
frame = []
for _ in range(2):
    for s in strips:
        frame += [('read', s), ('readclear', s)]
    frame += [('other', None)]  # the next pass's first draw, or the whole 1x resolve
old, new = run(frame, False), run(frame, True)


def reads_after_clear(order):
    """how many reads follow a clear of their own rect within one pass (each such needs the depth decompressed again)"""
    n, cleared = 0, []
    for kind, r in order:
        if kind == 'other':
            cleared = []
        elif kind == 'clear':
            cleared.append(r)
        elif kind == 'read' and cleared:
            n += 1
    return n


def same_values(order_a, order_b, ops):
    """every read sees, for its rect, the same set of earlier clears of that rect in both orders"""
    def seen(order):
        out, cleared = [], []
        for kind, r in order:
            if kind == 'clear':
                cleared.append(r)
            elif kind == 'read':
                out.append(tuple(c for c in cleared if not apart(c, r)))
        return out
    return seen(order_a) == seen(order_b)


check('the model: before, 6 reads come after a clear in each pass (a decompress each); with the rule none (%d against %d)'
      % (reads_after_clear(old), reads_after_clear(new)), reads_after_clear(old) == 12 and reads_after_clear(new) == 0)
check('the model: every read sees the clears of its own rect the game issued before it, in both orders', same_values(old, new, frame))
check('the model: the clears are all still made, each once, in the game\'s order',
      [r for k, r in old if k == 'clear'] == [r for k, r in new if k == 'clear'])
print('ALL OK' if not bad else 'FAILED: %d' % bad)
sys.exit(1 if bad else 0)
