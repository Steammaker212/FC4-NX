#!/usr/bin/env python3
"""Port 798's test (tools/prefetch_ahead.py, RENUT_PREFETCH_AB): the rule block compiled on its own with the Switch's compiler.

1. Without RENUT_PREFETCH_AB a rule makes the same machine code as the macros before port 798 (the statement alone).
2. With it, a rule in no group has no test (no reference to rex_pf_ab_off_); a grouped one has.
3. Run on the PC (the host compiler, plain prefetch): a grouped rule is left out exactly while its group is off.
4. load_groups refuses a rule in two groups and a group out of 1-10.

  python tools/tests/prefetch_ab_test.py
"""
import os, re, subprocess, sys, tempfile, shutil
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import prefetch_ahead as pa

GXX = 'C:/devkitPro/devkitA64/bin/aarch64-none-elf-g++.exe'
OBJDUMP = 'C:/devkitPro/devkitA64/bin/aarch64-none-elf-objdump.exe'
PRELUDE = '''#include <stdint.h>
#include <stddef.h>
typedef uint32_t u32;
struct PPCContext { uint64_t trail; };
#define REX_RAW_ADDR(x) (base + (u32)(x))
'''
USE = '''
extern "C" void one(const uint8_t* base, u32 p) { REX_PF_LINES(p, 0x82000010u, 64, 128); }
extern "C" void two(const uint8_t* base, u32 p) { REX_PF_LINES(p, 0x82000020u, 64, 128); }
'''
OLD = '#define REX_PF_LINES(p, site, ...) rex_pf_lines_(base, (p), __VA_ARGS__)'
fails = 0


def check(ok, what):
    global fails
    print(('ok    ' if ok else 'FAIL  ') + what)
    fails += not ok


def block():
    d = tempfile.mkdtemp()
    rules, groups = os.path.join(d, 'prefetch_ahead.txt'), os.path.join(d, 'prefetch_ab.txt')
    open(rules, 'w').write('82000010 lines 64 128\n82000020 lines 64 128\n')
    open(groups, 'w').write('3 82000010\n')
    text = pa.block(pa.load_rules(rules), pa.load_groups(groups))
    # the same failures load_groups must refuse
    for bad in ('3 82000010\n4 82000010\n', '11 82000010\n', '0 82000010\n'):
        open(groups, 'w').write(bad)
        try:
            pa.load_groups(groups)
            check(False, 'load_groups refuses %r' % bad)
        except SystemExit:
            check(True, 'load_groups refuses %r' % bad.strip())
    shutil.rmtree(d)
    return text


def compile_obj(src, defs, cxx=GXX, extra=()):
    d = tempfile.mkdtemp()
    c, o = os.path.join(d, 't.cpp'), os.path.join(d, 't.o')
    open(c, 'w').write(src)
    r = subprocess.run([cxx, '-std=gnu++20', '-O2', '-c', c, '-o', o] + ['-D' + x for x in defs] + list(extra),
                       capture_output=True, text=True)
    if r.returncode:
        print(r.stderr[-2000:])
        return None, d
    return o, d


def disasm(o, fn):
    out = subprocess.run([OBJDUMP, '-dr', o], capture_output=True, text=True).stdout
    m = re.search(r'<%s>:\n(.*?)(?:\n\n|\Z)' % fn, out, re.S)
    return [re.sub(r'^\s*[0-9a-f]+:\s+[0-9a-f]{8}\s+', '', l) for l in m.group(1).splitlines()] if m else []


def main():
    text = block()
    check('REX_PF_IF_(site, rex_pf_lines_(base, (p), __VA_ARGS__))' in text, 'the rules go through REX_PF_IF_')
    check('case 0x82000010u: return 3;' in text and '0x82000020u' not in text.split('rex_pf_ab_group_')[-1],
          'the group table has the grouped rule alone')
    old_text = text.replace('#define REX_PF_LINES(p, site, ...) REX_PF_IF_(site, rex_pf_lines_(base, (p), __VA_ARGS__))', OLD)
    plain = ['RENUT_PREFETCH_AHEAD', '__SWITCH__']
    new_o, d1 = compile_obj(PRELUDE + text + USE, plain)
    old_o, d2 = compile_obj(PRELUDE + old_text + USE, plain)
    check(bool(new_o and old_o), 'both forms compile for the Switch')
    if new_o and old_o:
        same = all(disasm(new_o, f) == disasm(old_o, f) and disasm(new_o, f) for f in ('one', 'two'))
        check(same, 'without RENUT_PREFETCH_AB: the same machine code as before port 798')
    ab_o, d3 = compile_obj(PRELUDE + text + USE, plain + ['RENUT_PREFETCH_AB'])  # the global elsewhere, as in the app
    check(bool(ab_o), 'RENUT_PREFETCH_AB compiles for the Switch')
    if ab_o and old_o:
        one, two = disasm(ab_o, 'one'), disasm(ab_o, 'two')
        check(any('rex_pf_ab_off_' in l for l in one), 'the grouped rule reads rex_pf_ab_off_')
        check(not any('rex_pf_ab_off_' in l for l in two) and two == disasm(old_o, 'two'),
              'the rule in no group: no test, the same code as before')
        check(sum('prfm' in l for l in one) == 2, 'the grouped rule still makes its two prefetches')
        check(any(re.search(r'cmp\s+w\d+, #0x3\b', l) for l in one), 'the grouped rule compares the global with its group (3)')
    # 3: on the PC, the statement is left out exactly while its group is off (a count of the calls instead of the prefetch)
    host = shutil.which('g++') or shutil.which('clang++')
    if host:
        src = PRELUDE.replace('#define REX_RAW_ADDR', '#define REX_PF_ONE_(h) (++g_n)\n#define REX_RAW_ADDR') + \
            'static int g_n;\n' + text + USE + '''extern "C" { int rex_pf_ab_off_ = 0; }
#include <stdio.h>
int main() {
  static uint8_t mem[4096]; int bad = 0;
  for (int off = 0; off <= 4; ++off) {
    rex_pf_ab_off_ = off; g_n = 0; one(mem, 0); const int a = g_n; g_n = 0; two(mem, 0); const int b = g_n;
    bad |= a != (off == 3 ? 0 : 2) || b != 2;
  }
  printf("%s\\n", bad ? "WRONG" : "RIGHT"); return bad;
}
'''
        d = tempfile.mkdtemp()
        c, x = os.path.join(d, 't.cpp'), os.path.join(d, 't.exe')
        open(c, 'w').write(src)
        r = subprocess.run([host, '-std=gnu++20', '-O2', '-DRENUT_PREFETCH_AHEAD', '-DRENUT_PREFETCH_AB', c, '-o', x],
                           capture_output=True, text=True)
        if r.returncode:
            print(r.stderr[-1500:])
        run = subprocess.run([x], capture_output=True, text=True) if not r.returncode else None
        check(bool(run) and run.stdout.strip() == 'RIGHT', 'on the PC: left out while group 3 is off, and only then')
        shutil.rmtree(d, ignore_errors=True)
    else:
        print('(no host compiler: step 3 skipped)')
    for d in (d1, d2, d3):
        shutil.rmtree(d, ignore_errors=True)
    print('ALL OK' if not fails else '%d FAILED' % fails)
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
