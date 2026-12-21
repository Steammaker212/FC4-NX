"""Hot functions from a console rex_profile.log (switch_profile_stacks = true).

usage: python tools/fc4_profile_hot.py rex_profile.log syms.txt [first_interval] [top] [thread-header-regex]
syms.txt: aarch64-none-elf-nm -n --defined-only -C app/out/switch/renut (image offsets = ELF addresses, base 0).
Weights each thread's "pc image+0x..." share by its CPU %, over the intervals from first_interval on.
"""
import bisect, re, sys
from collections import defaultdict

log, symf = sys.argv[1], sys.argv[2]
first = int(sys.argv[3]) if len(sys.argv) > 3 else 0
top = int(sys.argv[4]) if len(sys.argv) > 4 else 40
only = re.compile(sys.argv[5]) if len(sys.argv) > 5 else None  # regex on the thread's header line

addrs, names = [], []
for line in open(symf, encoding='utf-8', errors='replace'):
    p = line.rstrip('\n').split(' ', 2)
    if len(p) == 3:
        addrs.append(int(p[0], 16)); names.append(p[2])

def sym(a):
    i = bisect.bisect_right(addrs, a) - 1
    return names[i] if i >= 0 else '?'

interval, thread, samples = -1, None, 0
by_func = defaultdict(float); by_thread = defaultdict(float); total = 0.0
th_re = re.compile(r'^-- thread \d+ "([^"]*)": CPU ([\d.]+)%')
pc_re = re.compile(r'^\s+([\d.]+)%\s+pc image\+0x([0-9a-f]+)')
for line in open(log, encoding='utf-8', errors='replace'):
    if line.startswith('===='):
        interval += 1; thread = None; continue
    if line.startswith('== during the hitches'):
        thread = None; continue  # the hitch lists repeat the interval's samples
    if interval < first: continue
    m = th_re.match(line)
    if m:
        thread, samples = m.group(1), float(m.group(2))
        if only and not only.search(line): thread = None
        continue
    m = pc_re.match(line)
    if m and thread:
        w = samples * float(m.group(1)) / 100
        f = sym(int(m.group(2), 16))
        by_func[(f)] += w; by_thread[thread] += w; total += w

print(f'{total:.0f} weighted samples from interval {first} on')
for f, w in sorted(by_func.items(), key=lambda x: -x[1])[:top]:
    print(f'{100*w/total:6.2f}%  {f[:150]}')
print('-- by thread')
for t, w in sorted(by_thread.items(), key=lambda x: -x[1])[:12]:
    print(f'{100*w/total:6.2f}%  {t}')
