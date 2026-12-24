"""fc4-nx (2026-12-23): test texts that hold a pixel shader's forms side by side, for one run on the console.

Constant 978 picks the form: 0 the text as it is, 1 fc4_shadowsum_pass.py's, 2 fc4_shadowskip_pass.py's. The port sets it for the
hashes of fc4_diag_forms_of (A/B 246: form 1, 248: form 2). With --cache each variant the console's list has of them is compiled
here, in all three forms, as records for deko3d_shaders.bin: a variant the console must compile itself is drawn in its generic form
meanwhile, and measured so (2026-12-23: four runs were worth nothing for that).

    python tools/fc4_forms.py <glsl dir> <out dir> <HASH,...> [--cache variant_list.txt records.bin]
"""
import concurrent.futures
import os
import struct
import sys

import deko3d_variant_cache as vc
import fc4_shadowskip_pass as skip
import fc4_shadowsum_pass as summed

DECL = """#ifndef SPIRV_CROSS_CONSTANT_ID_978
#define SPIRV_CROSS_CONSTANT_ID_978 0u
#endif
const uint g_fc4Form = SPIRV_CROSS_CONSTANT_ID_978;
"""


def forms(text):
    summed.GATE, skip.GATE = 'g_fc4Form == 1u && ', 'g_fc4Form == 2u'
    b, m, _ = skip.pass_shadowskip(text)
    a, n, _ = summed.pass_shadowsum(b)
    at = a.index('const bool g_sasrtOneX')
    return a[:at] + DECL + a[at:], n, m


def main():
    src, dst, hashes = sys.argv[1], sys.argv[2], sys.argv[3].split(',')
    os.makedirs(dst, exist_ok=True)
    texts = {}
    for h in hashes:
        texts[h], n, m = forms(open('%s/ps_%s.glsl' % (src, h), encoding='utf-8').read())
        open('%s/ps_%s.glsl' % (dst, h), 'w', encoding='utf-8', newline='\n').write(texts[h])
        print(h, 'summed in', n, 'grids, skipped in', m)
    if '--cache' not in sys.argv:
        return
    vlist, out = sys.argv[sys.argv.index('--cache') + 1:][:2]
    items = {}
    for line in open(vlist):
        name, _, spec = (line.rstrip('\n') + '\t\t').split('\t')[:3]
        if name[3:19] in texts and name.startswith('ps_'):
            t = texts[name[3:19]]
            spec = {int(k): int(v) for k, v in (e.split('=') for e in spec.split(',') if e)}
            for form in (0, 1, 2):
                v = vc.variant_text(t, vc.variant_defines(vc.spec_defaults(t), {**spec, 978: form})).encode()
                items[vc.fnv1a64(v)] = (vc.fnv1a64(v), 'frag', v)
    with concurrent.futures.ThreadPoolExecutor(6) as pool:
        done = list(pool.map(vc.compile_one, items.values()))
    bad = [e for _, d, e in done if d is None]
    with open(out, 'wb') as f:
        for key, d, _ in done:
            if d:
                f.write(struct.pack('<QI', key, len(d)) + d)
    print('%d variants compiled, %d failed %s' % (len(done) - len(bad), len(bad), bad[:2]))


if __name__ == '__main__':
    main()
