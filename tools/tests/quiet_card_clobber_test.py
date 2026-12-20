#!/usr/bin/env python3
"""Port 860 (watchdogs-nx 30c3e787): every inline `b RexQuietCardMark_%w0` (the quiet store cards, REX_QUIET_CARDS) lists x16
as clobbered next to x17.  RexQuietCardMark lives in sdk/src/core/quiet_calls_switch.cpp, far from the generated code in
a big NRO: a branch farther than +-128 MB goes through a linker veneer that builds its target in x16 (IP0), so the code
the compiler keeps a value in x16 across the asm would read the veneer's address.  The test reads every file that carries
the asm and fails for a block without "x16" in its clobbers (a copy of the macro in tools/store_cards.py counts: it is
written into the generated PCH).      Run: python tools/tests/quiet_card_clobber_test.py  (prints "0 failures")"""
import os
import re
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
FILES = ['app/src/cpu/banjo_hot_card_runs.h', 'app/src/cpu/banjo_hot_common.h', 'tools/store_cards.py']
fails = 0
total = 0
for rel in FILES:
    text = open(os.path.join(ROOT, rel), encoding='utf-8').read()
    for line in text.split('\n'):
        if 'RexQuietCardMark_%w0' not in line:
            continue
        total += 1
        clobbers = line.rsplit(' : ', 1)[-1]
        if '"x16"' not in clobbers or '"x17"' not in clobbers:
            fails += 1
            print('FAIL', rel, ':', line.strip()[:160])
if total < 3:
    fails += 1
    print('FAIL: fewer than 3 quiet-card asm blocks found (%d): a file moved?' % total)
print('%d asm blocks checked, %d failures' % (total, fails))
sys.exit(1 if fails else 0)
