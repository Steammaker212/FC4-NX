"""Port 917 (evil_within-nx dbd9f88a): tools/post_codegen.py's keep_unchanged_times takes the manifest's included tomls
(overrides.toml, perf_overrides.toml) as inputs (RENUT_KEEP_TIMES_INCLUDES=0: the old list).

    python tools/tests/peers_tew_917_keep_times_test.py
"""
import importlib.util
import json
import os
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('post_codegen', os.path.join(HERE, '..', 'post_codegen.py'))
pc = importlib.util.module_from_spec(spec)
argv = sys.argv
sys.argv = ['post_codegen.py']
spec.loader.exec_module(pc)
sys.argv = argv
failures = 0


def check(ok, what):
    global failures
    print(('ok  ' if ok else 'FAIL'), what)
    failures += not ok


with tempfile.TemporaryDirectory() as root:
    app = os.path.join(root, 'app')
    gen = os.path.join(app, 'generated')
    os.makedirs(gen)
    pc.APP = app
    names = [os.path.basename(p) for p in pc.generator_inputs(gen)]
    check('overrides.toml' in names and 'perf_overrides.toml' in names, 'both included tomls are inputs')
    os.environ['RENUT_KEEP_TIMES_INCLUDES'] = '0'
    names = [os.path.basename(p) for p in pc.generator_inputs(gen)]
    check('overrides.toml' not in names and 'renut_config.toml' in names, 'switch off: the old list')
    del os.environ['RENUT_KEEP_TIMES_INCLUDES']
    # behaviour: a generated file with unchanged text is kept at its old time, but not older than the newest input
    f = os.path.join(gen, 'a.cpp')
    open(f, 'w').write('x')
    old = time.time_ns() - 100 * 10**9
    os.utime(f, ns=(old, old))
    import hashlib
    digest = hashlib.blake2b(b'x', digest_size=16).hexdigest()
    json.dump({'a.cpp': [digest, old]}, open(os.path.join(gen, 'codegen.times.json'), 'w'))
    ov = os.path.join(app, 'overrides.toml')
    open(ov, 'w').write('')
    newer = time.time_ns() - 10 * 10**9
    os.utime(ov, ns=(newer, newer))
    pc.keep_unchanged_times(gen)
    check(os.stat(f).st_mtime_ns >= newer - 10**6, 'a kept file is not older than the edited overrides.toml')
sys.exit(1 if failures else 0)
