<p align="center">
  <img src="docs/art/banner.jpg" alt="Far Cry 4 NX" width="100%">
</p>

<h1 align="center">Far Cry 4 NX</h1>

<p align="center"><b>Far Cry 4 (Xbox 360) running natively on the Nintendo Switch. Work in progress.</b></p>

| | |
|:---:|:---:|
| ![The first village](docs/art/shot-village.jpg) | ![On the road](docs/art/shot-road.jpg) |

<p align="center"><sub>Captured on a Switch in handheld mode, development build.</sub></p>

A static recompilation port of the Xbox 360 version of **Far Cry 4** (title `555308CA`) to the Switch, drawing with
deko3d. Not an emulator: the PowerPC code of `game.xex` is translated to C++ with [ReXGlue](https://github.com/rexglue/rexglue-sdk)
and compiled for the Switch; the game's Direct3D calls are drawn by [reNut](https://github.com/masterspike52/reNut)'s
Direct3D-level renderer on [plume](https://github.com/renderbag/plume)'s deko3d back end.

**Status: in-game on the console, work in progress.** Runs on an Atmosphère Switch (title takeover) and on PC. The 3D
image renders at 540p handheld / 648p docked with the HUD at 720p; gameplay runs at roughly 15-20 fps. Known problems:
dark water surfaces, occasional black frames, frame rate below 30. See [docs/fc4-notes.md](docs/fc4-notes.md) for what
has been found and decided (newest sections at the end), and its "Feasibility" section before expecting a frame rate.

Started from [katamari-nx](https://github.com/ChanseyIsTheBest/katamari-nx) (files, not history), with the method of
[renut-nx](https://github.com/ChanseyIsTheBest/renut-nx)'s `docs/` and [sa2-nx](https://github.com/ChanseyIsTheBest/sa2-nx).

## Made by
<table>
<tr>
<td align="center" width="170">
<a href="https://discord.com/users/607507348323434496"><img src="https://avatar-cyan.vercel.app/api/pfp/607507348323434496/smallimage" width="128" alt="Steam_DuB on Discord"></a>
</td>
<td>
<b>Steam_DuB</b> (<a href="https://github.com/Steammaker212">Steammaker212</a>), creator and maintainer of Far Cry 4 NX.<br>
Started the port, runs and tests it on real hardware, and decides where it goes.<br><br>
<a href="https://discord.com/users/607507348323434496"><img src="https://img.shields.io/badge/dynamic/json?url=https%3A%2F%2Favatar-cyan.vercel.app%2Fapi%2F607507348323434496&query=%24.display_name&label=Discord&logo=discord&logoColor=white&color=5865F2&style=for-the-badge" alt="Discord: Steam_DuB"></a>
</td>
</tr>
</table>

## You need

Your own Far Cry 4 disc image. Nothing from the game is in this repository; `app/assets` points at your extracted copy
and everything made from it (`app/generated`, `out/`, shaders) stays on your computer.

## Build
```bat
tools\fc4_build_rexglue.bat   :: the code generator (VS 18 Build Tools + LLVM; paths in tools\fc4_env.bat)
tools\fc4_codegen.bat         :: code generation on app\renut_manifest.toml (game.xex)
tools\fc4_build_glslang.bat   :: host glslangValidator for the EDRAM transfer shaders
tools\fc4_deko3d_tools.bat    :: SPIRV-Cross and uam for the deko3d host shaders
tools\fc4_build_pc.bat        :: the Windows build (RENUT=ON for the deko3d-equivalent renderer on D3D12)
tools\fc4_build_switch.bat    :: the Switch NRO (devkitPro devkitA64 + libnx): app\out\switch\renut.nro
```
`tools/fc4_iso.py` lists or extracts the disc and reads XEX headers; `tools/fc4_image_scan.py` reads the loaded image.
The game's shaders are translated from your disc into `deko3d_glsl.bin` / `deko3d_shaders.bin`, which go beside the NRO
in `sdmc:/switch/fc4-nx/` (docs/fc4-notes.md, "First Switch NRO" and "Console runs").

## Contributing
Issues and pull requests are welcome. Never commit anything from the game or made from it (the disc, `game.xex`,
extracted files, generated code, shader packages, pipeline caches, icons made from game art) or any console keys or
firmware: `.gitignore` covers the known ones. Licence: GPL-3.0 for the port's code (`LICENSE`), BSD-3-Clause for `sdk/`.

## Credits and licence

ReXGlue (Tom Clay, on Xenia's work), reNut's renderer (masterspike52; reused with its author's permission for these
ports), katamari-nx, renut-nx, sa2-nx (ChanseyIsTheBest), nfsmw-nx (StevensND), NetherSX2_nx, plume, deko3d and uam
(fincs), devkitPro and libnx. GPL-3.0 like the ports it builds on; the SDK keeps BSD-3-Clause
([THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)). Far Cry is a trademark of Ubisoft; no affiliation with Ubisoft,
Microsoft or Nintendo.

The banner (`docs/art/`) is made from Ubisoft's Far Cry 4 artwork and logo. That artwork and the game shown in the
screenshots belong to Ubisoft and are not covered by this repository's licence.
