# Building fc4-nx

You need your own copy of Far Cry 4 (Xbox 360, USA disc `555308CA`): the code generator and the shader tools read it.
Nothing made from it is committed (`.gitignore`): `app/assets`, `app/generated`, `out/`, `app/out/`, NROs, shader
packages, icons made from game art.

## Tools

Windows; LLVM clang and the Visual Studio 18 Build Tools (CMake and Ninja) for the code generator and the PC build;
devkitA64, libnx and deko3d from [devkitPro](https://devkitpro.org) for the Switch; Python 3 with `xxhash` and `Pillow`.
`tools/fc4_env.bat` names the paths of this PC's toolchain: edit it for yours.

## 1. The game

```bat
py -3 tools\fc4_iso.py extract "<Far Cry 4 .iso>" <game folder>
py -3 tools\fc4_install_layout.py <game folder>
```

The second does what the disc's installer does on the console: the files of `installation1/` in the game's root
(hard links, no extra space), where `game.xex` reads them. Make `app/assets` point at the game folder.

## 2. Code generation and the PC build

**Code generation again.** The PC build regenerates by itself when the generator (`sdk/out/win-amd64/rexglue.exe`)
relinks. A change to a post-codegen tool, to a header the generated code includes, or a port that says "take it with a
code generation" needs it by hand: `powershell -ExecutionPolicy Bypass -File tools/codegen.ps1`, then
`python tools/post_codegen.py` in full (never one of its steps alone on a finished tree: tools/localize_native.py
refuses copies there), then the builds. Its log names what each step did; `reg_liveness` and `localize_native` print
what the machine copies leave out.

**A new game's calling convention.** Port 121's register liveness (tools/reg_liveness.py) relies on the 360 convention
(v1 is the first vector argument and result; v0 and v32-v63 are scratch; a function reached through a pointer returns
to a caller that reads only results). Check it on each game before trusting it: `python tools/cc_entry_census.py` must
end with "none", and every read `python tools/cc_exit_census.py` lists must be value-independent. If a game breaks it,
generate with `SASRT_REG_LIVENESS_EXIT_ABI=0` (and `SASRT_REG_LIVENESS_HOOKS_ABI=0` for a vector hit).


```bat
tools\fc4_build_rexglue.bat   :: the code generator (ReXGlue)
tools\fc4_codegen.bat         :: code generation on app\renut_manifest.toml (game.xex -> app\generated)
tools\fc4_build_glslang.bat   :: host glslangValidator for the EDRAM transfer shaders
tools\fc4_deko3d_tools.bat    :: SPIRV-Cross and uam for the deko3d host shaders
set RENUT=ON
set BUILD_DIR=app\out\pc_renut
tools\fc4_build_pc.bat        :: the Windows build with Renut's renderer (D3D12)
```

Run it with `tools\fc4_run_pc.ps1`. The PC build draws with the same renderer as the Switch build (D3D12 in place of
deko3d) and is where most rendering work is checked first; `banjo_renut_diag_pc_internal_scale` and
`banjo_renut_diag_frame_sleep_ms` make it behave like the console (docs/fc4-notes.md).

## 3. The shaders (deko3d_glsl.bin)

The NRO holds no game shader: it reads `deko3d_glsl.bin` beside itself. The simplest way to make it is the installer's
own code, which reads the disc image directly ([fc4-nx-installer](https://github.com/Steammaker212/fc4-nx-installer),
Node 22):

```sh
node test/deko3d_node.mjs "<Far Cry 4 .iso>" --out deko3d_glsl.bin
```

The native chain (docs/fc4-shaders.md) is what the renderer work uses: `tools/fc4_dunia_fat.py extract` on
`installation1/shadersobj.fat`, `tools/fc4_shaders/fc4_shader_containers.py`, `tools/fc4_shaders/build_host_tools.bat`,
`tools/fc4_shaders/fc4_shader_census.py` (Renut's XenosRecomp, DXC to SPIR-V, SPIRV-Cross, `tools/deko3d_glsl.py`),
then `tools/deko3d_shader_package.py --glsl out/deko3d_shaders/glsl_exp --out out/deko3d_pkg`.

## 4. The Switch build

```bat
tools\fc4_build_switch.bat    :: app\out\switch\renut.nro
```

On the SD card, `sdmc:/switch/fc4-nx/`:

| File | What it is |
| --- | --- |
| `fc4-nx.nro` | the NRO (renamed from `renut.nro`) |
| `deko3d_glsl.bin` | the game's shaders (step 3) |
| `game_root/` | the game folder of step 1 (the installer's zip leaves out the disc's `$SystemUpdate` and the `installation1/` copy) |
| `katamari.toml` | the player's settings, written at the first start from `app/katamari_switch.toml` |
| `deko3d_shaders.bin` | uam's compiled shaders, made and kept by the game as it plays |

Start it in title takeover (hold R while launching an installed game) or from a forwarder with full memory; the album
applet does not give it enough memory. The fixed settings are `app/katamari_switch_defaults.toml`, compiled in; a key
added to `katamari.toml` overrides a fixed one.

The NRO/NSP icon: `py -3 tools\switch\make_fc4_icon.py` makes `tools/switch/icon/fc4_icon.jpg` from your own disc's
`SPLASH_720.PNG` (git-ignored, picked up by `app/CMakeLists.txt`); without it, libnx's default icon is used.

## 5. A release and the installer

[fc4-nx-installer](https://github.com/Steammaker212/fc4-nx-installer) builds the players' zip from their own disc. A
release publishes only `fc4-nx.nro.locked`: the NRO encrypted with a key made from `game.xex`, so it is of no use
without the game (never attach the plain NRO). Its README, "Publishing a build", has the steps: `test/release_node.mjs`
writes the build's manifest entry, the locked program and the `deko3d_glsl.bin` to test the NRO with.

The installer's `wasm/renut_hlsl` must be rebuilt after a change to the translator (`app/thirdparty/reblue-XenosRecomp`,
`tools/renut_hlsl_frontend.cpp`), with its `wasm/src/deko3d/build_wasm_deko3d.sh`, and `shader_common.h` copied to its
`renut_shader_common.h`.
