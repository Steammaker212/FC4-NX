#!/usr/bin/env python3
"""fc4-nx (2026-11-18, hw48): the tester package: two NRO folders for the SD card, no installer.

    python tools/make_beta_package.py [--nro app/out/switch-pgo-use/renut.nro] [--sd D:/switch/fc4-nx]
        [--overrides out/shader_override_hw46] [--list <pipeline_list.bin> ...] [--out out/beta] [--zip]

Makes <out>/fc4-nx-beta-<date>/switch/ with
  fc4-nx/fc4-nx.nro               the game
  fc4-nx/deko3d_glsl.bin          the shader package (from --sd)
  fc4-nx/shader_override/         the optimised shaders (banjo_renut_shader_overrides; from --overrides)
  fc4-nx/pipeline_list.bin        every pipeline the merged lists name (tools/merge_pipeline_lists.py)
  fc4-nx/variant_list.txt         every shader variant the merged lists name (hw50: the variants draws asked for, which
                                  the compiler NRO builds; lines of shader names and numbers, merged as a set)
  fc4-nx/deko3d_shaders.bin       the maintainer console's compiled shader cache (--sd; compiled on a Switch by the
                                  game's own uam, so it runs from the first start without compiling; --no-cache: left out)
  fc4-nx-shaders/fc4-nx-shaders.nro  the same NRO named "Far Cry 4 shader compiler" in hbmenu, with
  fc4-nx-shaders/shader_compiler.txt (its first line: the game folder): a playable game focused on compiling (every
                                  listed pipeline's shaders and each new one, at full speed) into the game folder's
                                  deko3d_shaders.bin, which the game NRO then reads
and the licences and README-BETA.txt. The tester adds game_root (their own disc's files). No settings file: the game
writes its defaults at the first start. The package holds game-derived files (the NRO's recompiled code, the shader
package, the override shaders): it is for the testers, not for the public repository or its releases.
"""
import argparse
import datetime
import os
import shutil
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ap = argparse.ArgumentParser()
ap.add_argument('--nro', default=os.path.join(ROOT, 'app', 'out', 'switch-pgo-use', 'renut.nro'))
ap.add_argument('--sd', default='D:/switch/fc4-nx', help='the game folder on the maintainer\'s SD card')
ap.add_argument('--overrides', default=os.path.join(ROOT, 'out', 'shader_override_hw49'))
ap.add_argument('--list', action='append', default=[], help='pipeline lists to merge (default: the SD\'s)')
ap.add_argument('--variants', action='append', default=[], help='variant lists to merge (default: the SD\'s)')
ap.add_argument('--out', default=os.path.join(ROOT, 'out', 'beta'))
ap.add_argument('--zip', action='store_true')
ap.add_argument('--no-cache', action='store_true', help='leave the compiled shader cache out (testers compile all)')
a = ap.parse_args()


def rename_nacp(nro, name):
    """The NRO's NACP application name (every language entry that has one), for hbmenu."""
    b = bytearray(nro)
    if b[0x10:0x14] != b'NRO0':
        sys.exit('not an NRO')
    aset = struct.unpack_from('<I', b, 0x18)[0]
    if b[aset:aset + 4] != b'ASET':
        sys.exit('the NRO has no asset section')
    nacp_off, nacp_size = struct.unpack_from('<QQ', b, aset + 8 + 16)
    base = aset + nacp_off
    assert nacp_size >= 0x3000
    raw = name.encode('utf-8')[:0x1FF]
    for lang in range(16):
        at = base + lang * 0x300
        if b[at]:
            b[at:at + 0x200] = raw + bytes(0x200 - len(raw))
    return bytes(b)


stamp = datetime.date.today().strftime('%Y%m%d')
pkg = os.path.join(a.out, f'fc4-nx-beta-{stamp}')
game = os.path.join(pkg, 'switch', 'fc4-nx')
comp = os.path.join(pkg, 'switch', 'fc4-nx-shaders')
if os.path.isdir(pkg):
    shutil.rmtree(pkg)
os.makedirs(os.path.join(game, 'shader_override'))
os.makedirs(comp)

nro = open(a.nro, 'rb').read()
open(os.path.join(game, 'fc4-nx.nro'), 'wb').write(nro)
open(os.path.join(comp, 'fc4-nx-shaders.nro'), 'wb').write(rename_nacp(nro, 'Far Cry 4 shader compiler'))
open(os.path.join(comp, 'shader_compiler.txt'), 'w', newline='\n').write(
    '/switch/fc4-nx\n'
    'This NRO is the game in the folder named on the first line, compiling its shaders at full speed.\n')
shutil.copy2(os.path.join(a.sd, 'deko3d_glsl.bin'), game)
if not a.no_cache:  # never a PC-built cache (hw30-hw35's GPU faults): this one is the console's own
    shutil.copy2(os.path.join(a.sd, 'deko3d_shaders.bin'), game)
n = 0
for f in sorted(os.listdir(a.overrides)):
    if f.endswith('.glsl'):
        shutil.copy2(os.path.join(a.overrides, f), os.path.join(game, 'shader_override'))
        n += 1
lists = a.list or [os.path.join(a.sd, 'pipeline_list.bin')]
subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'merge_pipeline_lists.py'),
                os.path.join(game, 'pipeline_list.bin'), *lists], check=True)
lines = set()
for v in a.variants or [os.path.join(a.sd, 'variant_list.txt')]:
    if os.path.exists(v):
        lines.update(l for l in open(v, encoding='utf-8', newline='').read().splitlines() if l.count('\t') == 2)
open(os.path.join(game, 'variant_list.txt'), 'w', encoding='utf-8', newline='\n').write(
    ''.join(l + '\n' for l in sorted(lines)))
for f in ('LICENSE', 'THIRD_PARTY_NOTICES.md'):
    shutil.copy2(os.path.join(ROOT, f), os.path.join(pkg, f))
shutil.copy2(os.path.join(ROOT, 'docs', 'beta-readme.txt'), os.path.join(pkg, 'README-BETA.txt'))
print(f'{pkg}: game NRO, compiler NRO, {n} override shaders, {len(lines)} listed variants')
if a.zip:
    print(shutil.make_archive(pkg, 'zip', pkg))
