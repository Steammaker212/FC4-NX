#!/usr/bin/env python3
"""Port 935 (mua2-nx d16a208d): the relaunch to the homebrew loader pauses every host thread and undoes the code blocks' swap first.

Source checks (nothing here runs on a console): the two keys (both on); in XamLoaderLaunchTitle the order is: guest threads paused, the log
flushed, host threads paused (key), swap undone (key), _exit; RexCodeBlocksRestore allocates nothing and writes no global but g_swapped
(the other threads are paused, one perhaps inside malloc), refuses a stack in the data segment, does nothing when no swap was made, and
undoes only on success; the stub's page is set aside at the swap; the pause skips the caller and zero handles and takes no lock.

    python tools/tests/relaunch_loader_test.py
"""
import os, re, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
FAILS = []


def read(rel):
    return open(os.path.join(ROOT, rel), 'rb').read().decode('utf-8').replace('\r\n', '\n')


def check(cond, what):
    if not cond:
        FAILS.append(what)
        print('FAIL:', what)


x = read('sdk/src/kernel/xam/xam_info.cpp')
for key in ('xam_relaunch_pause_host_threads', 'xam_relaunch_restore_code_blocks'):
    check(re.search(r'REXCVAR_DEFINE_BOOL\(%s, true, "Kernel"' % key, x), key + ': defined, on')
i = x.find('paused {} threads, loading the NRO again')
tail = x[i:i + 900]
order = [tail.find(s) for s in ('rex::FlushLogging();', 'if (REXCVAR_GET(xam_relaunch_pause_host_threads)) RexSwitchPauseOtherThreads();',
                                'if (REXCVAR_GET(xam_relaunch_restore_code_blocks)) RexCodeBlocksRestore();', '_exit(0);')]
check(all(o >= 0 for o in order) and order == sorted(order), 'order: flush, host threads, swap back, _exit: %r' % order)
check('REXKRNL_INFO' not in tail[order[1]:order[3]], 'nothing logged after the host threads are paused')

c = read('sdk/src/ui/switch_code_blocks.cpp')
j = c.find('extern "C" unsigned int RexCodeBlocksRestore(void) {')
fn = c[j:c.find('\n}\n', j) + 3]
check(j > 0, 'RexCodeBlocksRestore exists')
check('if (!g_swapped) return 0;' in fn, 'no swap made: nothing to undo')
check('if (sp >= d.va && sp < d.va + d.size) return 1;' in fn, 'a stack in the data segment: refused')
check('if (!g_back_page) return 2;' in fn, 'no page set aside: refused')
code = re.sub(r'//[^\n]*', '', fn)
for bad in ('malloc', 'memalign', 'new ', 'snprintf', 'REXLOG', 'std::string', 'free('):
    check(bad not in code, 'Restore allocates or logs nothing (%s)' % bad)
check('if (rc == 0) g_swapped = false;' in fn, 'the flag clears only when the swap back worked')
check(fn.find('memcpy(reinterpret_cast<void*>(d.old_src)') < fn.find('(stub_va)(&back)'), 'the data copied back right before the swap back')
check('g_back_page = memalign(kPage, kPage);' in c and c.find('g_swapped = true;') < c.find('g_back_page = memalign'), 'the stub page is set aside at the swap')

p = read('sdk/src/ui/switch_perf.cpp')
j = p.find('unsigned int RexSwitchPauseOtherThreads(void) {')
fn = p[j:p.find('\n}\n', j) + 3]
check(j > 0 and 'h != self' in fn and 'h && ' in fn, 'the pause skips the caller and empty handles')
check('lock' not in fn and 'malloc' not in fn and 'new ' not in fn, 'the pause takes no lock and allocates nothing')
check('pause(g_thread.handle);' in fn and 'for (auto& s : g_slots)' in fn, 'the profiler thread and every slot')

if FAILS:
    sys.exit(1)
print('relaunch_loader_test: OK')
