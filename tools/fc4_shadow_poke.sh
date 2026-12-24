#!/bin/sh
# Reads, and with arguments writes, the running game's shadow settings (its render config + 1776) through the gdbstub.
# usage: tools/fc4_shadow_poke.sh <session.env: PID, BRK (sub_828EB408)> [<field offset> <big-endian word as 0x...>]...
. "$1"; shift; G=$(mktemp)
{ printf 'set pagination off\nset confirm off\ntarget extended-remote '"${SWITCH_IP:?the address of the Switch}"':22225\nattach %s\nhbreak *%s\ncontinue\n' $PID $BRK
  echo 'set $b = $x1'; echo 'set $o = (unsigned long)*(unsigned int*)($x27)'; echo 'set $q = *(unsigned int*)($b + $o + 0x10)'
  echo 'set $s = (unsigned long)((($q & 0xff) << 24) | (($q & 0xff00) << 8) | (($q >> 8) & 0xff00) | (($q >> 24) & 0xff)) + 1776'
  while [ $# -ge 2 ]; do echo "set {unsigned int}(\$b + \$s + $1) = $(echo "$2" | sed -E 's/0x(..)(..)(..)(..)/0x\4\3\2\1/')"; shift 2; done
  printf 'printf "SHADOW %%08x\\n", (unsigned int)$s\nx/38xw ($b + $s)\ndelete\ndetach\nquit\n'; } > "$G"
timeout 40 /c/devkitPro/devkitA64/bin/aarch64-none-elf-gdb.exe -nx -batch -x "$G" 2>&1 | grep -E "^SHADOW|^0x[0-9a-f]+[^:]*:"; rm -f "$G"
