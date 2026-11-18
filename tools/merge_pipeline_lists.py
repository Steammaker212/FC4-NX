#!/usr/bin/env python3
"""fc4-nx (2026-11-18, hw48): merge testers' pipeline lists into one.

    python tools/merge_pipeline_lists.py <out pipeline_list.bin> <list> [<list> ...]

Each run of the game appends every pipeline it builds to switch/fc4-nx/pipeline_list.bin (render/pipeline.cpp: a
16-byte header, magic "RNPL", version, key size, stream count; then records of a u32 size and that many bytes: the
pipeline key and its vertex layout). The file holds shader hashes and render states only, no game data, so testers can
share it. The merged list holds every distinct record of every input once, in first-seen order; the inputs must share
the header (the same NRO version). Put the result in the package's fc4-nx folder: the game prebuilds what it lists,
and the shader compiler NRO (fc4-nx-shaders) compiles all of it into the console's own deko3d_shaders.bin.
"""
import hashlib
import sys

if len(sys.argv) < 3:
    sys.exit(__doc__)
out_path, inputs = sys.argv[1], sys.argv[2:]
header = None
seen, records, per_input = set(), [], []
for path in inputs:
    data = open(path, 'rb').read()
    if len(data) < 16 or data[:4] != b'RNPL':
        sys.exit(f'{path}: not a pipeline list')
    if header is None:
        header = data[:16]
    elif data[:16] != header:
        sys.exit(f'{path}: another list version or key size than {inputs[0]} (lists of one NRO version only)')
    at, new, total = 16, 0, 0
    while at + 4 <= len(data):
        size = int.from_bytes(data[at:at + 4], 'little')
        if at + 4 + size > len(data):
            break  # a record cut short (the game stopped mid-write): left out
        rec = data[at:at + 4 + size]
        at += 4 + size
        total += 1
        h = hashlib.blake2b(rec, digest_size=16).digest()
        if h not in seen:
            seen.add(h)
            records.append(rec)
            new += 1
    per_input.append((path, total, new))
with open(out_path, 'wb') as f:
    f.write(header)
    for rec in records:
        f.write(rec)
for path, total, new in per_input:
    print(f'{path}: {total} records, {new} new')
print(f'{out_path}: {len(records)} pipelines')
