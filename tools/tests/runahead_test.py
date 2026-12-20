#!/usr/bin/env python3
"""The redesign table's T14 (2026-12-17): the run-ahead helper's pieces (rex/runahead.h, sdk/src/core/runahead.cpp, the `run` rules of
tools/prefetch_ahead.py).

1. prefetch_ahead.load_rules takes `<address> run <step> <count> <skip> <mode> <offset> ...` and refuses a malformed one.
2. Its pch block has the run table (REX_PF_RUNS, rex_pf_run_) and the post macro behind RENUT_RUNAHEAD; its statement is in front of the load.
3. rex::runahead::Expand (host compile): a stride rule asks for the right lines, an array rule reads the entries and asks behind them,
   and skips what no guest object can be (a pointer outside 0xA0000000-0xFFCFFFFF, unaligned).
4. With the Switch's compiler (when present): the post is the trail write's four instructions (ldr, str post-index, and, str).
"""
import os, re, shutil, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import prefetch_ahead as pa  # noqa: E402

GXX = os.environ.get('DEVKITA64_GXX') or 'C:/devkitPro/devkitA64/bin/aarch64-none-elf-g++.exe'
fails = []


def check(ok, what):
    if not ok:
        fails.append(what)
        print('FAIL:', what)


def rules_of(text):
    with tempfile.NamedTemporaryFile('w', suffix='.txt', delete=False) as f:
        f.write(text)
        name = f.name
    try:
        return pa.load_rules(name)
    finally:
        os.unlink(name)


def refused(text):
    try:
        rules_of(text)
    except SystemExit:
        return True
    return False


def main():
    r = rules_of('82268718 run 4 8 2 1 0 64\n822472A8 run 16 4 1 0 0\n')
    check(r.get(0x82268718) == [('run', [4, 8, 2, 1, 0, 64])], 'an array run parsed: %r' % r.get(0x82268718))
    check(r.get(0x822472A8) == [('run', [16, 4, 1, 0, 0])], 'a stride run parsed')
    check(refused('82268718 run 4 0 2 1 0\n'), 'count 0 refused')
    check(refused('82268718 run 4 8 2 2 0\n'), 'mode 2 refused')
    check(refused('82268718 run 4 8 2 1\n'), 'no offset refused')
    check(refused('82268718 run 4 8 2 1 0\n82268718 run 8 8 2 1 0\n'), 'two runs at one address refused')
    blk = pa.block(r)
    check('#define REX_PF_RUNS' in blk and 'REX_PF_RUN_AT(0x82268718u, 4, 8, 2, 1, 0, 64)' in blk, 'the run table in the pch')
    check('consteval u32 rex_pf_run_(u32 at)' in blk, 'the rule numbers in the pch')
    check('#if defined(RENUT_RUNAHEAD) && defined(__SWITCH__) && defined(__aarch64__)' in blk, 'the post behind RENUT_RUNAHEAD')
    check(blk.count('#define REX_PF_RUN(ea, site, ...) ((void)0)') == 2, 'nothing without RENUT_RUNAHEAD or the prefetch rules')
    st = pa.statement('run', [4, 8, 2, 1, 0, 64], 'r3', '(u32)(r11.u32 + 8)', 0x82268718)
    check(st == '\tREX_PF_RUN((u32)(r11.u32 + 8), 0x82268718u, 4, 8, 2, 1, 0, 64);', 'the statement: %r' % st)
    check('run' in pa.IN_FRONT, 'in front of the load')

    host = os.environ.get('CXX') or shutil.which('clang++') or shutil.which('g++') or 'C:/devkitPro/msys2/clang64/bin/clang++.exe'
    with tempfile.TemporaryDirectory() as tmp:
        if host and (os.path.exists(host) or shutil.which(host)):
            src = os.path.join(tmp, 'e.cpp')
            open(src, 'w').write(r'''
#include <rex/runahead.h>
#include <cstdio>
#include <map>
#include <vector>
using rex::runahead::Rule;
int main() {
  int bad = 0;
  Rule s; s.step = 16; s.count = 4; s.skip = 1; s.mode = 0; s.offsets = 2; s.off[0] = 0; s.off[1] = 72;
  std::vector<uint32_t> got;
  rex::runahead::Expand(s, 0x40001000u, [](uint32_t) { return 0u; }, [&](uint32_t a) { got.push_back(a); });
  // (0x40001040 is in 0x40001078's line, the ask just before it: one ask)
  const std::vector<uint32_t> want = {0x40001010u, 0x40001058u, 0x40001020u, 0x40001068u, 0x40001030u, 0x40001078u, 0x40001088u};
  if (got != want) { std::printf("stride: %zu asks\n", got.size()); ++bad; }
  std::map<uint32_t, uint32_t> mem = {{0x50000008u, 0xA1000000u}, {0x5000000Cu, 0x12345678u}, {0x50000010u, 0xA2000002u}, {0x50000014u, 0xA3000040u}};
  Rule a; a.step = 4; a.count = 4; a.skip = 2; a.mode = 1; a.offsets = 1; a.off[0] = 16;
  got.clear();
  rex::runahead::Expand(a, 0x50000000u, [&](uint32_t ea) { auto i = mem.find(ea); return i == mem.end() ? 0u : i->second; },
                        [&](uint32_t x) { got.push_back(x); });
  const std::vector<uint32_t> want2 = {0xA1000010u, 0xA3000050u};  // 0x12345678 (no view) and 0xA2000002 (unaligned) left out
  if (got != want2) { std::printf("array: %zu asks\n", got.size()); for (auto x : got) std::printf("  %08X\n", x); ++bad; }
  std::printf("expand: %d bad\n", bad);
  return bad != 0;
}
''')
            exe = os.path.join(tmp, 'e.exe')
            r = subprocess.run([host, '-std=c++20', '-O1', '-static', '-I', os.path.join(ROOT, 'sdk', 'include'), src, '-o', exe], capture_output=True, text=True)  # (static: no runtime DLL to find)
            check(r.returncode == 0, 'host compile of Expand: ' + r.stderr[-300:])
            if r.returncode == 0:
                r = subprocess.run([exe], capture_output=True, text=True)
                print(r.stdout.strip())
                check(r.returncode == 0, 'Expand')
        else:
            print('runahead_test: no host C++ compiler (set CXX): Expand left out')
        if os.path.exists(GXX):
            mac = blk[blk.index('[[gnu::always_inline]] static inline void rex_pf_run_post_'):]
            mac = mac[:mac.index('#else')]
            src = os.path.join(tmp, 'p.cpp')
            open(src, 'w').write('#include <cstdint>\ntypedef uint32_t u32;\nstruct PPCContext { char pad[2960]; uint64_t* run_box; };\n'
                                 'consteval u32 rex_pf_run_(u32) { return 5; }\n' + mac +
                                 'void post(PPCContext& ctx, u32 ea) { REX_PF_RUN(ea + 8, 0x82268718u, 4, 8, 2, 1, 0, 64); }\n')
            asm = os.path.join(tmp, 'p.s')
            r = subprocess.run([GXX, '-O3', '-std=gnu++23', '-mcpu=cortex-a57', '-S', src, '-o', asm], capture_output=True, text=True)
            check(r.returncode == 0, 'Switch compile of the post: ' + r.stderr[-300:])
            if r.returncode == 0:
                body = open(asm).read()
                body = body[body.index('_Z4postR10PPCContextj:'):]
                body = body[:body.index('ret')]
                ins = [l.split()[0] for l in body.split('\n') if re.match(r'\s+[a-z]', l)]
                print('post:', ' '.join(ins))
                check(ins.count('ldr') == 1 and ins.count('str') == 2 and ins.count('and') == 1 and len(ins) <= 7,
                      'the post is the trail write\'s four instructions and the word made: %s' % ins)
        else:
            print('runahead_test: no devkitA64 g++: the post\'s instructions left out')
    print('runahead_test:', 'FAILED' if fails else 'OK')
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
