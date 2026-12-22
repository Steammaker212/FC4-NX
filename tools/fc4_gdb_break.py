"""Call chains at a game function, through Atmosphere's gdbstub (as tools/fc4_gdb_sample.py).

usage: python tools/fc4_gdb_break.py <console ip> <pid> <image base hex> <symbol> <hits> <out.txt> [frames]
Stops at the recompiled function <symbol> (its guest registers are in the PPCContext at x27, big-endian guest memory at
x1), writes "r3 r4 r5 r6 | caller <- caller ..." for each hit, then removes the breakpoint and lets the game go on.
FC4_ELF: the ELF of the NRO on the SD. FC4_PEEK=<reg>:<words>: the guest words at that register too.
"""
import os, re, subprocess, sys

ip, pid, base, sym, hits, out = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4], int(sys.argv[5]), sys.argv[6]
frames = int(sys.argv[7]) if len(sys.argv) > 7 else 9
elf = os.environ['FC4_ELF']
peek_reg, peek_n = (os.environ.get('FC4_PEEK', '') + ':0').split(':')[:2]
gdb = subprocess.Popen(['C:/devkitPro/devkitA64/bin/aarch64-none-elf-gdb.exe', '-nx', '--interpreter=mi2'],
                       stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1)
seq = 0

def cmd(c, until=None):
    global seq
    seq += 1
    gdb.stdin.write(f'{seq}{c}\n')
    lines, done = [], False
    while True:
        l = gdb.stdout.readline()
        if not l:
            raise SystemExit('gdb exited')
        lines.append(l)
        if l.startswith(f'{seq}^'):
            done = True
            if l.startswith(f'{seq}^error'):
                raise SystemExit(l.strip())
        if done and (until is None or any(re.search(until, x) for x in lines)):
            return lines

def value(expr):
    m = re.search(r'value="([^"]*)"', ''.join(cmd(f'-data-evaluate-expression "{expr}"')))
    return m.group(1) if m else '?'

cmd('-gdb-set mi-async on')
cmd(f'-target-select extended-remote {ip}:22225')
cmd(f'-target-attach {pid}', until=r'^\*stopped')
cmd(f'-interpreter-exec console "symbol-file -o {base} {elf}"')
cmd(f'-break-insert -h *{sym}')  # the first instruction: x1 as passed
off = {r: 8 * i for i, r in enumerate(['r3', 'r0', 'r1', 'r2', 'r4', 'r5', 'r6', 'r7'])}  # PPCContext's order
with open(out, 'w') as f:
    for i in range(hits):
        cmd('-exec-continue', until=r'^\*stopped')
        regs = [value(f'*(unsigned int*)($x27+{off[r]})') for r in ('r3', 'r4', 'r5', 'r6')]
        words = ''
        if peek_reg:
            g = int(value(f'*(unsigned int*)($x27+{off[peek_reg]})'))
            words = ' [' + ' '.join('%08X' % (int(value(f'__builtin_bswap32(*(unsigned int*)($x1+{g + 4 * k}u))')
                                                  ) & 0xFFFFFFFF) for k in range(int(peek_n))) + ']' if g else ' [0]'
        names = []
        for l in cmd(f'-stack-list-frames 0 {frames}'):
            names += re.findall(r'func="([^"]*)"', l)
        f.write(' '.join('%08X' % (int(r) & 0xFFFFFFFF) if r.lstrip('-').isdigit() else r for r in regs) + words + ' | ' +
                ' <- '.join(n.replace('__imp__', '').replace('.constprop.0', '') for n in names) + '\n')
        f.flush()
cmd('-break-delete')
cmd('-target-detach')
gdb.stdin.write('-gdb-exit\n')
