"""Sampling profiler through Atmosphere's gdbstub (aarch64-none-elf-gdb's MI, no GDB Python needed).

usage: python tools/fc4_gdb_sample.py <console ip> <pid> <image base hex> <tid> <samples> <out.txt>
The image base is rex_profile.log's "image 0x..." line; the tid a "-- thread <tid>" there; the pid from
`info os processes` ("Application"). Each sample: run 20-80 ms, interrupt, the thread's backtrace (names).
"""
import os, random, re, subprocess, sys, time

ip, pid, base, tid, n, out = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]), int(sys.argv[5]), sys.argv[6]
elf = os.environ.get('FC4_ELF', 'app/out/switch/renut')  # the ELF of the NRO on the SD
gdb = subprocess.Popen(['C:/devkitPro/devkitA64/bin/aarch64-none-elf-gdb.exe', '-nx', '--interpreter=mi2'],
                       stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1)
seq = 0

def cmd(c, until=None):
    """Send c; read records until its ^done/^error (and, with until, a line matching it)."""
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
                return lines
        if done and (until is None or any(re.search(until, x) for x in lines)):
            return lines

cmd('-gdb-set mi-async on')
cmd(f'-target-select extended-remote {ip}:22225')
cmd(f'-target-attach {pid}', until=r'^\*stopped')
cmd(f'-interpreter-exec console "symbol-file -o {base} {elf}"')
gid = None
for l in cmd('-thread-info'):
    for m in re.finditer(r'id="(\d+)",target-id="Thread \d+\.(\d+)"', l):
        if int(m.group(2)) == tid:
            gid = m.group(1)
if gid is None:
    raise SystemExit(f'thread {tid} not found')
f = open(out, 'w')
for i in range(n):
    cmd('-exec-continue', until=r'^\*running')
    time.sleep(random.uniform(0.02, 0.08))
    cmd('-exec-interrupt', until=r'^\*stopped')
    names = []
    for l in cmd(f'-stack-list-frames --thread {gid} 0 13'):
        names += re.findall(r'frame=\{level="\d+",addr="(0x[0-9a-f]+)"(?:,func="([^"]*)")?', l)
    f.write(' <- '.join(fn or a for a, fn in names) + '\n')
    f.flush()
cmd('-target-detach')
gdb.stdin.write('-gdb-exit\n')
