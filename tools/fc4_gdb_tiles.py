# Prints the tiles of the menu page the running game shows next (the page copy sub_82D38CC0 gets), through the gdbstub.
# usage: python tools/fc4_gdb_tiles.py <console ip> <pid> <image base, hex> <elf> ; then open the menu within 40 s
import re
import subprocess
import sys

ip, pid, base, elf = sys.argv[1], sys.argv[2], int(sys.argv[3], 16), sys.argv[4]
BIN = 'C:/devkitPro/devkitA64/bin/aarch64-none-elf-'
symbols = subprocess.run([BIN + 'nm.exe', elf], capture_output=True, text=True).stdout
address = base + int(re.search(r'^([0-9a-f]+) [tTwW] sub_82D38CC0$', symbols, re.M)[1], 16)

# Guest memory is at x1, the guest's registers at x27 (r3 first), both big-endian words.
script = f'''set pagination off
set confirm off
target extended-remote {ip}:22225
attach {pid}
hbreak *{address:#x}
continue
set $g = (unsigned long)$x1
define be
  set $v = *(unsigned int*)($g + (unsigned long)($arg0))
  set $v = (($v & 0xff) << 24) | (($v & 0xff00) << 8) | (($v >> 8) & 0xff00) | (($v >> 24) & 0xff)
end
set $p = (unsigned long)*(unsigned int*)($x27)
be $p+4
printf "PAGE type %d", $v
be $p+16
set $rows = $v >> 14
printf " rows %d\\n", $rows
be $p+12
set $rp = $v
set $i = 0
while $i < $rows
  be $rp+$i*32+4
  printf "ROW %d type %d", $i, $v
  be $rp+$i*32+20
  printf " max %d", $v
  be $rp+$i*32+28
  set $n = $v >> 14
  printf " tiles %d\\n", $n
  be $rp+$i*32+24
  set $tp = $v
  set $j = 0
  while $j < $n
    be $tp+$j*20+4
    printf "   TILE type %d", $v
    be $tp+$j*20+8
    printf " index %d", $v
    be $tp+$j*20+12
    printf " text %d\\n", $v
    set $j = $j + 1
  end
  set $i = $i + 1
end
detach
quit
'''
path = sys.argv[5] if len(sys.argv) > 5 else 'out/switch_runs/tiles.gdb'
open(path, 'w', newline='\n').write(script)
try:
    out = subprocess.run([BIN + 'gdb.exe', '-nx', '-batch', '-x', path], capture_output=True, text=True, timeout=60)
    text = out.stdout + out.stderr
except subprocess.TimeoutExpired as e:
    text = 'no page shown within 60 s'
print('\n'.join(l for l in text.split('\n') if re.match(r'PAGE|ROW|   TILE|no page|.*[Ee]rror', l)))
