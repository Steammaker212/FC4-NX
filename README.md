<p align="center">
  <img src="docs/art/banner.jpg" alt="Far Cry 4 NX" width="100%">
</p>

<h1 align="center">Far Cry 4 NX</h1>

<p align="center">
  <b>Far Cry 4 running natively on the Nintendo Switch.</b><br>
  <a href="#how-to-install-switch">Install</a> ·
  <a href="#status">Status</a> ·
  <a href="#settings">Settings</a> ·
  <a href="#building">Building</a> ·
  <a href="#contributing">Contributing</a>
</p>

|  |  |
| :---: | :---: |
| ![The first village](docs/art/shot-village.jpg) | ![The Golden Path in the village](docs/art/shot-golden-path.jpg) |
| ![The mountains of Kyrat](docs/art/shot-mountains.jpg) | ![On the road](docs/art/shot-road.jpg) |

Captured on a Switch in handheld mode.</sub></p>

A native Nintendo Switch port of the Xbox 360 version of **Far Cry 4** (title `555308CA`). Not an emulator: the
PowerPC code of `game.xex` is translated to C++ with [ReXGlue](https://github.com/rexglue/rexglue-sdk) and compiled for
the Switch; the game's Direct3D calls are drawn by [reNut](https://github.com/masterspike52/reNut)'s Direct3D-level
renderer on [plume](https://github.com/renderbag/plume)'s deko3d back end. **No game data is included**: you need your
own copy of the game.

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

## Status

**In-game on the console, work in progress.** Runs on an Atmosphère Switch as a homebrew NRO and on PC (Windows,
D3D12).

- The 3D image renders at 720p, handheld and docked, or lower if you choose so in the game's menu.
- At the Switch's stock clocks gameplay runs at about 16 to 22 fps, menus and videos at 30, started from a
  [forwarder with 4 CPU cores](#the-best-way-to-start-it-a-forwarder-with-4-cores). A stable 30 is the goal.
- Known problems: dark water surfaces, frame rate below 30.
- Online play does not work yet: see [Planned: co-op](#planned-co-op).

[docs/fc4-notes.md](docs/fc4-notes.md) has what has been found and decided (newest sections at the end); its
"Feasibility" section explains the frame rate.

## How to install (Switch)

**Installer: https://steammaker212.github.io/fc4-nx-installer/** (v0.1.0, an early test version: please report problems in
the [issues](https://github.com/Steammaker212/FC4-NX/issues)). It needs your own disc; you can also
[build the port yourself](docs/building.md).

1. Open the installer in Chrome or Edge on a computer.
2. Choose your own disc image (a plain `.iso`, about 7.3 GB) or a folder you extracted the disc into, tick the voice
   languages you want and press **Create fc4-nx.zip**. It runs in your browser: the game never leaves your computer. It
   takes 10 to 30 minutes (it makes the 6,523 shaders of the Switch renderer from your disc). About 5.5 GB with English
   voices only.
3. Extract `fc4-nx.zip` into `sdmc:/switch/` on an exFAT SD card (the game has files over 2 GB).
4. Start it, best from a forwarder (below). From the Homebrew Menu it works too, in title takeover (hold **R** while
   launching an installed game), but with 3 CPU cores it is slower. The album applet does not give the game enough
   memory.

### The best way to start it: a forwarder with 4 cores

A tile of its own on the HOME menu, and a fourth CPU core for the game: 15 to 18 fps instead of 12 to 16 when we measured
it. Once, in [Sphaira](https://github.com/NaGaa95/sphaira/releases):

1. Go to `switch/fc4-nx/fc4-nx.nro`, open its menu and choose **Install Forwarder**.
2. Set **CPU Cores** to **4** and the address space to **39-bit**. Leave the rest as it is.
3. Choose **Create Forwarder**. Far Cry 4 NX is now on the HOME menu.

The first time you play, new places can stutter for a moment while their shaders are compiled; they are kept on the SD
card (`deko3d_shaders.bin`) for the next sessions.

**Updating:** **Create fc4-nx-update.zip** gives only the NRO and the shaders; extract it over the folder. Your settings
(`katamari.toml`) and game files are kept.

A release holds only `fc4-nx.nro.locked`: the NRO encrypted with a key made from the game's `game.xex`. The installer
unlocks it with your disc; it is of no use without the game.

On the SD card:

```
sdmc:/switch/fc4-nx/
  fc4-nx.nro            the port
  LICENSES.txt          licenses of the software in the NRO
  deko3d_glsl.bin       the game's shaders, made from your disc
  game_root/            the game files, as the console's installer lays them out
  katamari.toml         your settings (written at the first start)
  deko3d_shaders.bin    compiled shaders (the installer prepares many, the rest are added while you play)
```

## Settings
The pause menu and the title's Game Profile page have a tile of their own, **FAR CRY 4 NX**, made to look like part of the
game. Everything is saved in `katamari.toml`.

|  |  |
| :---: | :---: |
| ![The tile in the pause menu](docs/art/shot-menu-tile.jpg) | ![The port's page](docs/art/shot-menu.jpg) |

| Setting | Choices |
| --- | --- |
| 3D Resolution | 540p, 576p, 612p, 648p, 684p, 720p; handheld and docked apart. Menus and text stay sharp |
| Upscaling | Bilinear, bicubic, FSR, FSR sharp |
| Field of View | Default, +10 %, +20 %, +30 % |
| Anti-aliasing (SMAA) | Off, on |
| Small Object Shadows | Off for a slightly higher frame rate |
| Clock Boost | Off, medium, high (needs sys-clk) |
| Frame Rate Limit, FPS Counter | 30 fps for an even pace; the counter in the corner |
| Swap A and B, Swap X and Y | For Nintendo's button order |
| Gyro Aim | Off, while aiming, always; a sensitivity for each |
| Stick Dead Zone | 5 to 20 %, for a stick that drifts |

### Extras

- **Teleport**, in the pause menu's FAR CRY 4 NX page: 34 outposts, villages and safehouses, and 17 bell towers. Use it
  while you roam freely; during a mission it can break the mission. It opens the map's borders (**Map Borders** sets them
  back), as the story otherwise sends you out of areas it has not reached.
- **Uplay rewards** (from v0.1.1, which is not out yet; not checked in the game so far): players bought these with Uplay Units, which they earned by playing. The port has no
  connection to Ubisoft's servers, so it unlocks them itself:
  - the **A.J.M. 9** pistol, at the trading posts once you have reached Banapur
  - the **painted elephants**: about half of Kyrat's elephants wear festive colours
  - **Fast Learner**, a skill for the multiplayer (which does not work yet)

  Paid content (Season Pass, DLC) stays locked.

![The teleport on the port's page](docs/art/shot-menu-teleport.jpg)

### Debug settings

For anyone who wants to help find a bug or a slow scene. They are hidden: in the game, **press both sticks in (L3 + R3)
five times in a row, quickly**. A message confirms it, and the FAR CRY 4 NX page then has these rows at its end:

| Row | What it does |
| --- | --- |
| Debug: These Settings | Off hides the debug settings again. |
| Debug: Log | *Detailed* writes much more to `fc4.log`. The GPU profile needs it. |
| Debug: Frame Capture | On: pressing both sticks in writes every draw of the next two frames to the log, with its lights and values. For wrong lights, black or white blocks and missing objects. |
| Debug: GPU Profile | Every 10 seconds the log says what the graphics chip's time went into. |
| Debug: Profile by Effect | The GPU profile names each shader. After a restart. |
| Debug: Black Frame Recorder | Saves single black frames as `black_001.txt` and `.ppm`. After a restart. |

They cost frame rate, so switch them off to play. The files are in `sdmc:/switch/fc4-nx/`: `fc4.log`, the older
`fc4.1.log` and so on, and `logs/rex/rex_crash.log` after a crash. For a bug report, please add the log, a screenshot or a
clip, and where in the game it happened. Attach nothing else that is made from the game (see
[Contributing](#contributing)).

## Planned: co-op

The campaign's co-op for two, without Ubisoft's or any other public server. Nothing of it can be played yet.

1. **Continue (Online)** asks: **Host** or **Join**.
2. The host gets a code, the friend types it in. One of the two consoles is the server.
3. First on the same network, then over the internet with the same kind of code (the host's router has to let the friend in).

So far the game signs in without Ubisoft and opens a session on its own; it is not stable, and no second player has joined.
Details are at the end of the [notes](docs/fc4-notes.md).

## Building

[docs/building.md](docs/building.md): the game, code generation, the PC build, the shaders, the Switch build and a
release.

## Contributing

Issues and pull requests are welcome. The [debug settings](#debug-settings) give the logs a report needs. Never commit anything from the game or made from it (the disc, `game.xex`,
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

The banner (`docs/art/`) is made from Ubisoft's Far Cry 4 artwork and logo. That artwork and the game shown in the
screenshots belong to Ubisoft and are not covered by this repository's licence.
