<p align="center"><img src="app/icon/icon.png" width="128" alt=""></p>

# fc4-nx

A native Nintendo Switch port of the Xbox 360 version of **Far Cry 4** (title `555308CA`). Not an emulator: the
PowerPC code of `game.xex` is translated to C++ with [ReXGlue](https://github.com/rexglue/rexglue-sdk) and compiled for
the Switch; the game's Direct3D calls are drawn by [reNut](https://github.com/masterspike52/reNut)'s Direct3D-level
renderer on [plume](https://github.com/renderbag/plume)'s deko3d back end. **No game data is included**: you need your
own copy of the game.

## Status

**In-game on the console, work in progress.** Runs on an Atmosphère Switch as a homebrew NRO and on PC (Windows,
D3D12).

- The 3D image renders at 540p handheld / 648p docked, upscaled with an FSR 1-style filter, with the HUD at 720p.
- Gameplay runs at roughly 15-20 fps; a stable 30 is the goal.
- Known problems: dark water surfaces, frame rate below 30.

[docs/fc4-notes.md](docs/fc4-notes.md) has what has been found and decided (newest sections at the end); its
"Feasibility" section explains the frame rate.

## How to install (Switch)

1. Open **[the installer](https://steammaker212.github.io/fc4-nx-installer/)** on a computer.
2. Choose your own disc image (a plain `.iso`, about 7.3 GB) or a folder you extracted the disc into, and press
   **Create fc4-nx.zip**. It runs in your browser: the game never leaves your computer. It takes several minutes (it
   makes the 6,523 shaders of the Switch renderer from your disc).
3. Extract `fc4-nx.zip` into `sdmc:/switch/` on an exFAT SD card (the game has files over 2 GB).
4. Start `fc4-nx.nro` in title takeover (hold **R** while launching an installed game) or from a forwarder with full
   memory. The album applet does not give the game enough memory.

The first time you play, new places can stutter for a moment while their shaders are compiled; they are kept on the SD
card (`deko3d_shaders.bin`) for the next sessions.

**Updating:** **Create fc4-nx-update.zip** gives only the NRO and the shaders; extract it over the folder. Your settings
(`katamari.toml`) and game files are kept.

The release holds only `fc4-nx.nro.locked`: the NRO encrypted with a key made from the game's `game.xex`. The installer
unlocks it with your disc; it is of no use without the game.

On the SD card:

```
sdmc:/switch/fc4-nx/
  fc4-nx.nro            the port
  LICENSES.txt          licenses of the software in the NRO
  deko3d_glsl.bin       the game's shaders, made from your disc
  game_root/            the game files, as the console's installer lays them out
  katamari.toml         your settings (written at the first start)
  deko3d_shaders.bin    compiled shaders (written while you play)
```

## Building

[docs/building.md](docs/building.md): the game, code generation, the PC build, the shaders, the Switch build and a
release.

## Contributing

Issues and pull requests are welcome. Never commit anything from the game or made from it (the disc, `game.xex`,
extracted files, generated code, shader packages, pipeline caches, NROs, icons made from game art) or any console keys
or firmware: `.gitignore` covers the known ones.

## Icon

`app/icon/icon.png` and `app/icon/app.ico` are a plain placeholder. `tools/switch/make_fc4_icon.py` makes an NRO icon
from your own disc's `SPLASH_720.PNG` into `tools/switch/icon/fc4_icon.jpg`, which is git-ignored and never shared.

## License

GPL-3.0 (`LICENSE`) for the port's code, like the ports it builds on; the SDK keeps BSD-3-Clause
([THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).

Credits: ReXGlue (Tom Clay, on Xenia's work), reNut's renderer (masterspike52; reused with its author's permission for
these ports), [katamari-nx](https://github.com/ChanseyIsTheBest/katamari-nx) (this port started from its files),
renut-nx, sa2-nx (ChanseyIsTheBest), nfsmw-nx (StevensND), NetherSX2_nx, plume, deko3d and uam (fincs), devkitPro and
libnx. Far Cry is a trademark of Ubisoft; no affiliation with Ubisoft, Microsoft or Nintendo.
