#!/usr/bin/env python3
"""Port 815: tools/copy_writeback_check.py on a fixture tree.
  - a copy whose function returns with a changed local of r3 not stored, while a caller reads r3 (live_out), is reported
    (exit status 1);
  - the same function with `ctx.r3 = l_r3;` before the return is clean (0);
  - a register no caller reads (not in live_out) is not reported;
  - a missing out/ file stops with a message, not a traceback.
  python tools/tests/copy_writeback_check_test.py
"""
import json
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TOOL = os.path.join(ROOT, 'tools', 'copy_writeback_check.py')
failures = 0


def check(cond, what):
    global failures
    if not cond:
        failures += 1
        print('FAIL:', what)


def make(d, body, live_mask):
    os.makedirs(os.path.join(d, 'app', 'generated', 'hot'), exist_ok=True)
    os.makedirs(os.path.join(d, 'out'), exist_ok=True)
    text = ('static void f_sub_82000000(PPCContext& ctx, uint8_t* base) {\n\tPPCRegister l_r3 = ctx.r3;\n\tPPCRegister l_r4 = ctx.r4;\n'
            + body + '\n}\n')
    open(os.path.join(d, 'app', 'generated', 'hot', 'n_82000000.h'), 'w').write(text)
    json.dump({'live_out': {'82000000': hex(live_mask)}, 'sites': {}, 'indirect': {}}, open(os.path.join(d, 'out', 'reg_liveness.json'), 'w'))
    json.dump({'funcs': {}}, open(os.path.join(d, 'out', 'localize_index.json'), 'w'))


def run(d):
    return subprocess.run([sys.executable, '-I', TOOL, '--root', d], capture_output=True, text=True)


with tempfile.TemporaryDirectory() as d:
    make(d, '\tl_r3 = 5;\n\treturn;', 1 << 3)
    r = run(d)
    check(r.returncode == 1 and '1 returns' in r.stdout and 'r3' in r.stdout, 'unstored r3 is reported: %r %r' % (r.stdout[-300:], r.stderr[-300:]))
    make(d, '\tl_r3 = 5;\n\tctx.r3 = l_r3;\n\treturn;', 1 << 3)
    r = run(d)
    check(r.returncode == 0, 'stored r3 is clean: %r' % r.stdout[-300:])
    make(d, '\tl_r3 = 5;\n\treturn;', 1 << 4)
    r = run(d)
    check(r.returncode == 0, 'r3 no caller reads is not reported: %r' % r.stdout[-300:])
with tempfile.TemporaryDirectory() as d:
    r = run(d)
    check(r.returncode != 0 and 'not found' in (r.stdout + r.stderr) and 'Traceback' not in r.stderr, 'a missing out/ file stops with a message')

print('copy_writeback_check_test: %s' % ('ok' if not failures else '%d FAILED' % failures))
sys.exit(1 if failures else 0)
