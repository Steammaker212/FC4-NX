# Shader contributor guide: making FC4-NX's shaders faster

This guide is for people who want to help speed up the GPU side of Far Cry 4 on the Switch. You take a game shader, prove
that a faster version of it gives the same pixels, test it on your own console, and send back the **recipe** (a tool
change or a list of shader hashes). You never send the shaders themselves: they are made from the game disc, so every
player and contributor builds them from their own copy.

What one contributor's work looked like (hw46, 2026-11-18): folding each texture fetch's format conversion into the
73 hottest pixel shaders made them 2-7x shorter; on the console the main lighting shader went from 7.5 to 5.6 ns per
pixel and the post-process one from 2.0 to 1.3.

## The rules

1. **Same pixels.** A change must give the same output as the shader it replaces, bit for bit, or differ only by float
   rounding (a few units in the last place, from the GPU compiler fusing a multiply-add). The differential test below
   decides it, not how it looks.
2. **Compiled on the console only.** Ship GLSL text, never compiled DKSH from the PC. hw30-hw35 shipped DKSH built by the
   PC's uam; they gave wrong colours and GPU faults that the same shaders compiled on the console did not. The console
   compiles override shaders itself and keeps them in `deko3d_shaders.bin` beside the NRO.
3. **No game data in git or in a pull request:** no `.glsl` / `.dksh` / `.bin` made from the game, no captures of the
   game's files. Send tool changes (Python), shader hashes, test output and your console's log lines.
4. **Measure on the console.** ns per pixel from `tools/gpu_profile_shaders.py`, before and after, same area.

## What you need

- Your own Far Cry 4 disc image (Xbox 360) and a Switch that runs FC4-NX (the SD layout in `docs/building.md`).
- This repository, Python 3 (`py -3` on Windows), devkitPro (for uam), and the shader chain of `docs/fc4-shaders.md`
  (XenosRecomp -> DXC -> SPIRV-Cross).
- For the differential test: .NET 10 SDK and a build of the Ryujinx fork's shader translator
  (`_tools/ryujinx-fork/build/Ryujinx.Graphics.Shader.dll`, `Ryujinx.Common.dll`, `Spv.Generator.dll`).

## 1. Build the shader trees from your disc

1. Extract and translate every shader container: `docs/fc4-shaders.md` (`tools/fc4_dunia_fat.py`,
   `tools/switch_shaders.ps1`), then `python tools/deko3d_shaders.py --spirv out/deko3d_shaders/spirv --out
   out/deko3d_shaders` -> `out/deko3d_shaders/glsl` (one `ps_<HASH>.glsl` / `vs_<HASH>.glsl` per shader).
2. The package's optimiser: `python tools/deko3d_glsl_opt.py --in out/deko3d_shaders/glsl --out
   out/deko3d_shaders/glsl_opt` (its default passes; `--check` compiles each result with uam). `glsl_opt` is what
   `deko3d_glsl.bin` holds (`tools/deko3d_shader_package.py`).
3. The two exact passes on top (what the console's overrides use today):
   - `python tools/deko3d_expfast.py out/deko3d_shaders/glsl_opt out/deko3d_shaders/glsl_opt35` (a fetch whose texture
     has no sign or gamma flag takes a short path),
   - `python tools/deko3d_glsl_opt.py --in out/deko3d_shaders/glsl_opt35 --out out/deko3d_shaders/glsl_opt46
     --passes fetchconv` (each fetch's sign, gamma and exponent words become constants of the draw, 950-957, so the
     console's compile folds the conversion to what that draw's texture needs).
   - `python tools/deko3d_glsl_opt.py --in out/deko3d_shaders/glsl_opt46 --out out/deko3d_shaders/glsl_opt49
     --passes fetchhoist` (hw49: each texture fetch moved up past the conversion blocks it does not depend on, so the
     variant that reads the words at run time, drawn while a draw's own variant compiles, issues its fetches together).
     A shader whose variants need more registers with it (a step of 8) keeps its glsl_opt46 text.
   Build `tools/deko3d_build_tools.sh` first if `out/deko3d_tools` has no uam. That uam is a stock build (no
   `UAM_BANJO_FLAGS`): for counts like the console's, build `app/thirdparty/uam` itself (MSYS2 mingw64 gcc, Ninja) in a
   scratch folder and point `DIFFTEST_UAM` at it.

## 2. Find the shaders worth your time

1. In the SD's `switch/fc4-nx/katamari.toml` (a test-run block, remove it for normal play):

   ```toml
   renut_gpu_profile = 30.0
   banjo_renut_diag_gpu_shaders = true
   renut_gpu_profile_counters = true
   ```

2. Play the area you care about for a few minutes, then copy `switch/fc4-nx/fc4.log` off the SD.
3. `python tools/gpu_profile_shaders.py fc4.log [HH:MM:SS HH:MM:SS] --top 40` prints the heaviest pixel shaders (ms a
   frame, ns per pixel) and the EDRAM copies. The ones with high ms are where a change pays; high ns per pixel means a
   heavy shader.
4. How heavy the compiled code is, per shader and weighted by that run:
   `python tools/deko3d_shader_stats.py --list <SD>/switch/fc4-nx/pipeline_list.bin --gpu-log fc4.log --glsl <new tree>
   --base-glsl <old tree> --top 40` (instructions, registers, instruction classes; compiled by the PC's uam, which is
   fine for counting).

## 3. Make the change

Most shader work is a pass in `tools/deko3d_glsl_opt.py` (a function from GLSL text to GLSL text, added to the pass
table) or a script like `tools/deko3d_expfast.py`. Write the pass so it matches the translator's patterns exactly and
leaves anything else alone. Good targets, from the profiles so far:

- work every pixel does that depends only on the draw (a constant of the draw, 900-990: see `pipeline.cpp`'s spec
  constants), so the console's compile can fold it;
- registers: a shader above 32 GPRs runs fewer warps at once (the lighting shaders sit at 57-68);
- the piecewise-linear gamma decode (`* 261120.0` in the GLSL) where a fetch really has gamma.

## 4. Prove it gives the same pixels

1. Build shtool once, against your Ryujinx fork build (edit the three HintPaths in a copy of
   `tools/difftest/shtool/shtool.csproj`), then
   `dotnet build shtool.csproj -c Release -o <dir>` and set `DIFFTEST_SHTOOL=<dir>/shtool.exe`, `DIFFTEST_FLAGS=1471`,
   and `PYTHONPATH=<repo>/tools`.
2. One shader, before against after: `python tools/difftest/difftest_game.py <before.glsl> <after.glsl> 120`.
3. With the real constants of your run (needed for anything that uses 950-957):

   ```
   python tools/deko3d_variant_cache.py --list pipeline_list.bin --glsl <tree> --dry-run --export-variants variants.txt
   python tools/difftest/variants_to_log.py variants.txt <tree> variants.log
   python tools/difftest/fetchconv_variants.py <tree> 40 variants.log --limit 200
   python tools/difftest/fetchconv_variants.py <tree> 20 variants.log --limit 12 --break
   ```

   The first run must report every variant `ok`, or mismatches of float rounding only (check the values). The `--break`
   run deliberately breaks the constants and must report MISMATCH for every variant: it proves the test can see a
   difference. `tools/difftest/README.md` explains the harness and its pitfalls.
4. A pass between two trees (no new constants), every listed variant before against after, with each variant's generic
   form (the conversion words random, so every conversion path runs):

   ```
   python tools/difftest/tree_variants.py <before tree> <after tree> variants.txt <HASH,...|@file> 40 --generic
   python tools/difftest/tree_variants.py <before tree> <after tree> variants.txt <HASH,...|@file> 10 --generic --break
   ```

## 5. Test it on the console

1. Copy your new `ps_<HASH>.glsl` files to `switch/fc4-nx/shader_override/` on the SD.
2. List them in the SD's `katamari.toml`, keeping the ones already there (the NRO's default list is in
   `app/src/renut_engine/gpu/banjo_renut_deko3d.cpp`, `banjo_renut_shader_overrides`):

   ```toml
   banjo_renut_shader_overrides = "D13F2239CB91A7DF,00C341C5F2D43E8E,...,<your hashes>"
   ```

3. The first run compiles each new variant on the console (a hitch now and then, a few minutes in a new area). Play the
   same area a second time: that run is the measurement. Check the log for
   `the override GLSL shader_override/ps_<HASH>.glsl` (it was used) and compare ns per pixel with step 2.
4. Look at your clips for anything different, and keep the log of any crash (`atmosphere/crash_reports`, `fc4.log`).

## 6. Send it in

A pull request (or an issue) with:

- the pass or script, and the commands that make the tree from `glsl_opt`;
- the shader hashes to add to `banjo_renut_shader_overrides`;
- the differential test's summary lines (`N ok, M mismatch, K skipped`, and the `--break` run's);
- your console's before / after `gpu_profile_shaders.py` lines for those shaders (area, time window).

The maintainer rebuilds the tree from their own disc, checks it the same way, adds the hashes to the NRO's default
list and the files to the next tester package (`tools/make_beta_package.py`: the game NRO folder with the override
shaders, and the shader compiler NRO that compiles them on each tester's console).

## Combining everyone's findings

- **Which shaders the game needs:** every run appends the pipelines it built to `switch/fc4-nx/pipeline_list.bin`
  (shader hashes and render states, no game data). Testers send theirs; `python tools/merge_pipeline_lists.py
  merged.bin list1.bin list2.bin ...` makes one list of every distinct pipeline, which the next package ships. The
  shader compiler NRO compiles all of it on each console, so areas one tester visited do not hitch for the others.
- **Which variants the draws ask for (hw50):** every run appends to `switch/fc4-nx/variant_list.txt` one line per
  shader variant it made (`<shader name>\t<stage>\t<id>=<value>,...`: the constants a draw gave the shader, such as
  the texture formats fetchconv folds). Testers send theirs; the package ships the union of the lines
  (`tools/make_beta_package.py --variants a.txt --variants b.txt`). The shader compiler NRO builds each listed variant
  the cache lacks once a level has loaded its shader, so a new override package does not leave the first play
  session on the slower generic variants (hw48d: 200 compiles in the play NRO, 10-20 fps).
- **Which shaders cost the most where:** testers' `fc4.log` with the per-shader profile on (step 2) go through
  `tools/gpu_profile_shaders.py`; the heaviest shaders across everyone's areas are the next ones to work on.
- **The faster shaders themselves:** recipes and hashes (step 6); the maintainer folds them into the package.
