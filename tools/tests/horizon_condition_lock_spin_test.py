#!/usr/bin/env python3
"""Port 931 (mua2-nx d16a208d): thread_condition_lock_spin in threading_posix_horizon_waits.cpp (port 674's bounded spin on a condition's taken mutex).

Checks: the key (default 64, range 0..1024) as in threading_posix.cpp; one helper, LockConditionMutex (try_lock first, a bounded loop of
tries with a yield hint, then the blocking lock, so tries = 0 is the old plain lock); every lock of a condition's own mutex_ in the
event, semaphore and mutant paths goes through it with std::defer_lock; the wait paths take it only for a timed wait (a poll still
only try_locks). A model of the helper checks the three outcomes.

    python tools/tests/horizon_condition_lock_spin_test.py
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


def lock_model(free_after, tries):
    """Tries before the kernel lock: 0 = taken at the first try_lock, else the number of yields spent, -1 = the blocking lock."""
    if free_after == 0:
        return 0
    for i in range(1, tries + 1):
        if free_after <= i:
            return i
    return -1


check(lock_model(0, 64) == 0, 'a free mutex: no spin')
check(lock_model(5, 64) == 5, 'freed after 5 tries: taken in the spin')
check(lock_model(100, 64) == -1, 'held longer than the bound: the blocking lock')
check(lock_model(1, 0) == -1, 'tries 0: the blocking lock at once, as before')

h = read('sdk/src/core/threading_posix_horizon_waits.cpp')
p = read('sdk/src/core/threading_posix.cpp')
for name, t in (('horizon', h), ('posix', p)):
    m = re.search(r'REXCVAR_DEFINE_INT32\(thread_condition_lock_spin, (\d+),.*?\.range\((\d+), (\d+)\)', t, re.S)
    check(m and m.groups() == ('64', '0', '1024'), f'{name}: key default 64, range 0..1024')
fn = h[h.find('inline void LockConditionMutex'):]
fn = fn[:fn.find('\n}\n') + 3]
check('if (lock.try_lock()) [[likely]]' in fn and fn.rstrip().endswith('lock.lock();\n}'.rstrip()), 'try first, the blocking lock last')
check('for (int32_t i = 0; i < tries; ++i)' in fn and 'tries_latch' in fn, 'a bounded loop, the key latched once')
check(h.count('LockConditionMutex(lock);') == 9, '9 sites: %d' % h.count('LockConditionMutex(lock);'))
check(h.count('std::unique_lock<std::mutex>(mutex_, std::defer_lock);\n        LockConditionMutex(lock);') +
      h.count('std::unique_lock<std::mutex>(mutex_, std::defer_lock);\n      LockConditionMutex(lock);') +
      h.count('std::unique_lock<std::mutex>(mutex_, std::defer_lock);\n    LockConditionMutex(lock);') == 6,
      'the six direct locks use defer_lock then the helper')
check(len(re.findall(r'if \(timeout.count\(\) > 0\) \{\n\s+LockConditionMutex\(lock\);', h)) == 3, 'the three timed waits')
check('while (!lock.try_lock())' in h, 'a poll (timeout 0) still only try_locks')
if FAILS:
    sys.exit(1)
print('horizon_condition_lock_spin_test: OK')
