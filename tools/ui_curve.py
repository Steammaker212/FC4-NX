"""fc4-nx (2026-12-23): the UI's two pixel shaders (ECF970E21382D418, 5B04883C452606DF: the loading screen's mist, the HUD)
without work that cancels out: their literals encode the colour to sRGB and decode it again before the square root (x stays
x but for rounding), and the Xenos gamma decode as the largest of its four lines (the same bits: ui_curve.py --check).

    python tools/ui_curve.py <in dir> <out dir> | --check"""
import os
import re
import sys

PWL = '''float dk_pwl(float x)
{
    // the Xenos' piecewise linear gamma: convex, so the piece is the largest line
    float y = clamp(x, 0.0, 1.0) * 261120.0;
    float a = max(max(y * 0.0009765625, y * 0.001953125 - 64.0), max(y * 0.00390625 - 256.0, y * 0.0078125 - 1024.0));
    return (a + trunc(a * (a >= 512.0 ? 0.0078125 : 0.00390625))) * 0.000977517105638980865478515625;
}
'''


def change(text):
    # the decode: each channel's block (clamp, three compares, slope, line) and its use
    pat = re.compile(r'            float (_\d+) = clamp\((_\d+), 0\.0, 1\.0\);\n(?:            bool _\d+ = \1 >= [\d.]+;\n){3}'
                     r'            float (_\d+) = dk_sel[^\n]*\n            float (_\d+) = \(\(\1 \* 261120\.0\) \* \3\)[^\n]*\n')
    found = pat.findall(text)
    assert len(found) == 4, len(found)
    text = pat.sub('', text)
    for _, x, s, a in found:
        use = '((%s + trunc(%s * %s)) * 0.000977517105638980865478515625)' % (a, a, s)
        assert text.count(use) == 1, use
        text = text.replace(use, 'dk_pwl(%s)' % x)
    # the encode and decode: from the exponent limit to the line that selects the decode's piece
    a = re.search(r'    float (_\d+) = uintBitsToFloat\(g_UboShared\.v\[83u\]\.w\);\n', text)
    b = re.search(r'    vec3 (_\d+) = mix\(\((_\d+) \* g_UboPixel\.v\[255u\]\.www\)\.xyz[^\n]*\n    vec4 _\d+ = vec4\(0\.0, 0\.0, 0\.0, (_\d+)\.w\);\n', text)
    pair = text[a.start():b.start()]
    x = re.search(r'mix\(\((_\d+) \* g_UboPixel\.v\[254u\]\.yyy\)', pair)[1]
    source = re.search(r'    vec3 %s = ([^\n]*);\n' % x, pair)[1]
    alpha = re.search(r'vec4 (_\d+) = mix\((_\d+), \2 \+ g_UboPixel\.v\[65u\]', text)[1]
    keep = b[0].replace(re.search(r' = (mix[^\n]*);\n', b[0])[1], source).replace(b[3] + '.w', alpha + '.w')
    text = text[:a.start()] + '    // (encoded to sRGB and decoded again here: the same colour)\n' + keep + text[b.end():]
    at = text.index('void main()')
    return text[:at] + PWL + text[at:]


def check():
    import numpy as np
    f = np.float32
    ok = 0
    for lo in range(0, 0x3F800001, 1 << 24):  # every float in 0..1
        x = np.arange(lo, min(lo + (1 << 24), 0x3F800001), dtype=np.uint32).view(f)
        p1, p2, p3 = x >= f(0.3764705955982208), x >= f(0.7529411911964417), x >= f(0.25098040699958801)
        s = np.where(p1, np.where(p2, f(0.0078125), f(0.00390625)), np.where(p3, f(0.001953125), f(0.0009765625)))
        o = np.where(p1, np.where(p2, f(-1024), f(-256)), np.where(p3, f(-64), f(0)))
        a = x * f(261120) * s + o
        old = (a + np.trunc(a * s)) * f(0.0009775171056389809)
        y = x * f(261120)
        b = np.maximum(np.maximum(y * f(0.0009765625), y * f(0.001953125) - f(64)),
                       np.maximum(y * f(0.00390625) - f(256), y * f(0.0078125) - f(1024)))
        new = (b + np.trunc(b * np.where(b >= f(512), f(0.0078125), f(0.00390625)))) * f(0.0009775171056389809)
        d = np.flatnonzero(old.view(np.uint32) != new.view(np.uint32))
        for i in d[:4]:
            print('differs at %.9g: %.9g, now %.9g' % (x[i], old[i], new[i]))
        ok += len(x) - len(d)
    print(ok, 'of', 0x3F800001, 'the same bits')


if __name__ == '__main__':
    if sys.argv[1] == '--check':
        check()
    else:
        os.makedirs(sys.argv[2], exist_ok=True)
        for h in ('ECF970E21382D418', '5B04883C452606DF'):
            text = change(open('%s/ps_%s.glsl' % (sys.argv[1], h), encoding='utf-8').read())
            open('%s/ps_%s.glsl' % (sys.argv[2], h), 'w', encoding='utf-8', newline='\n').write(text)
