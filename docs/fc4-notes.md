# Far Cry 4 (Xbox 360) -> Switch: port notes

Started 2026-11-09 from katamari-nx (base, files copied without history), with renut-nx's `docs/` as the method docs and
sa2-nx for reference. Game data is never committed or distributed (`app/assets` is a junction to `../../game`,
outside the repo).

## The disc

`Far Cry 4 (USA) (En,Fr,Es,Pt).iso`: XGD3, game partition at `0x2080000`, 7.29 GB of files.

| File | What it is |
|---|---|
| `default.xex` | The XUI **installer** (original PE name `installer.exe`, image 2.2 MiB, entry `0x82152690`). Copies `installation1/` to the HDD on a real console |
| `game.xex` | **The game** (original PE name `default.exe`, image 35.6 MiB at `0x82000000`, entry `0x83F3F630`). Codegen target |
| `UplayBrowser.xex` | Uplay overlay; not needed |
| `installation1/*.dat/.fat` | Install-to-HDD data: `worlds/fcc_main` (2.1 GB, Kyrat), `multicommon` (1.2 GB), `common`, `ige`, `shadersobj` (7.6 MB: the shader package) |
| `sound*.dat/.fat`, `worlds/*_<lang>.dat` | Audio and localized data, streamed from disc |

Dunia 2 (Ubisoft Montreal). Data in `.dat` archives indexed by `.fat` files.

## game.xex header

- Title ID `555308CA`, media ID `1482D1EF`, version 0.0.0.5, disc 1/1.
- XDK **2.0.21256** QFE 0 (D3D9, D3DX9, XAUDIO2, XMCORE, XHV2, XONLINE ...): the same XDK as Peggle 2, the newest in
  renut-nx's `docs/xdk-versions.md` table, so reNut's D3D layout work for 21256 applies.
- Two compilers linked: C1/C2 16.0.11886 (XDK libraries) and 16.10.16045 (the game). Linker 10.10.16045.
- Imports: xam.xex 282 records, xboxkrnl.exe 368 records (min kernel 2.0.16537).
- Encrypted (1) and compressed (2, normal LZX): rexglue decrypts and decompresses.

## Decisions

- Internal project name stays `renut` (as katamari-nx did), so the base's CMake and post-codegen passes work unchanged.
- Katamari's codegen addresses removed: `app/renut_config.toml` (setjmp/longjmp, keep lists), `app/config/renut_funcs.toml`,
  `app/overrides.toml`. First codegen runs WITHOUT `non_volatile_as_local`, `elide_lr_stores` and
  `non_argument_as_local`; each needs its audit on FC4's code first.
- **Frame-rate target (the user, 2026-11-09):** a stable 30 fps floor, higher whenever the frame allows it, lower only
  when it must, and **game speed constant at all times** whatever the frame rate. So: no fixed 60 target; the game's
  own pacing (its present interval / vsync wait) is not forced to 30 as a cap, and its simulation must run on real time,
  not on frames. To check on the first boots: how Dunia steps its simulation (variable delta from the timebase /
  `KeQueryPerformanceFrequency`, or a fixed step per frame or per vblank), and whether uncapping changes game speed.
  Renut's dynamic resolution (`banjo_renut_dynamic_steps`, by GPU time) is the tool for holding the floor on the GPU
  side.
- Testing: the user's Ryubing (canary 1.3.272, `%USERPROFILE%\Documents\Emulation\Emulator's\ryujinx-canary-1.3.272-win_x64\publish\Ryujinx.exe`,
  keys and firmware in `%APPDATA%\Ryujinx`). This port gets its own data folder (system, keys, firmware copied; not
  the user's sdcard), started with `-r <folder>`. Console: the user's Atmosphere Switch.
- Git: local commits as the work goes; the user pushes.
- Host toolchain on this PC: `tools/fc4_env.bat` (VS 18 Build Tools 14.51, LLVM 23.1.3 at `C:\Program Files\LLVM`,
  Python 3.15). devkitPro's msys2 `clang64` is not installed here.

## Feasibility (read before expecting 60 fps)

- Banjo-Kazooie: Nuts & Bolts (2008), the most optimised port of this family, reaches 20-21 fps in its heaviest scene on
  stock clocks (render thread ~8 us a draw at ~5,000 draws; GPU ~40 ms at 648 lines). Katamari: 60 fps in menus, 19-47 fps
  in big stages.
- Far Cry 4 (2014) is a late, heavily threaded open-world title that already ran at a target of 30 fps (with drops) on
  the Xbox 360's six hardware threads at 3.2 GHz. The Switch has three usable A57 cores at 1020 MHz (four via a
  forwarder), and recompiled PPC code carries byte-swap and context overhead.
- **60 fps is not a realistic target.** The game's simulation is also very likely tied to a 30 Hz step. A first
  realistic goal is booting to the menu and in-game on the PC build, then the Switch build drawing, then measuring.

## The loaded image (`out/renut_image.bin`, `tools/fc4_image_scan.py sections`)

| Section | Range | Size |
|---|---|---|
| `.rdata` | `0x82000600-0x822F3D2C` | 2.95 MiB |
| `.pdata` | `0x822F3E00-0x823F8E60` | 1.02 MiB: **133,644 function entries** |
| `.text` | `0x82400000-0x840B9110` | **28.72 MiB** of PPC code |
| `BINK`, `RADCODE` | `0x840B9200-0x840E458C` | Bink video (RAD): movies are `.bik` |
| `.data` | `0x840F6000-0x842F0FD8` | 1.98 MiB |

Scale against the base: Katamari's code range was 8 MiB with 37,763 functions; Far Cry 4 has ~3.6x the code and
~3.5x the functions. Expect generated C++ around 0.8-1 GB, long Switch compile times, and an NRO of a few hundred MB
(Katamari: 60 MB for 8 MiB of PPC with 1,500 machine copies).

- **setjmp `0x83FBE870`, longjmp `0x83FC0A80`** (by shape; `app/renut_config.toml` has the instructions).
- **Fibers: the game uses them.** XAPI's fiber functions are linked statically: ConvertThreadToFiber `0x83F45F20`,
  ConvertFiberToThread `0x83F45FB0`, CreateFiber `0x83F46000`, DeleteFiber `0x83F460E0`, SwitchToFiber `0x83F46140`
  (`b 0x83F4EAC0`, the body that swaps r1 / LR / non-volatiles through `*(*(r13+0x100)+0x164)`). Callers: a fiber
  scheduler at `0x83ACF2C0`-`0x83ADD49C` (ConvertThreadToFiber + CreateFiber at `0x83ADD434` / `0x83ADD450`, four
  SwitchToFiber sites). Recompiled code cannot swap the guest stack in place, so the five are hooked to the SDK's host
  fibers (`[rexcrt]` in `app/config/renut_crt.toml`; `sdk/src/kernel/crt/threading.cpp`, `core/fiber_*.cpp`). On the
  Switch that is `fiber_switch.cpp`: a fiber switch costs a host context switch; count them on the first runs.

## Shaders

`installation1/shadersobj.fat` is a Dunia `FAT2` index, version 9, **6,765 entries**; `shadersobj.dat` holds them
LZMA-compressed (`5D 00 00 80 00` headers). Katamari had 195 shaders and Banjo ~1,000s: the deko3d shader package and
on-console uam compile cache (`deko3d_shaders.bin`) will be much larger, and first-play stutter longer. The renderer
census must also check whether shaders are created at run time from this package (XGRegisterVertexShader / PixelShader
hooks capture them).

## Renderer starting point

XDK 2.0.21256 is next to SA2's 2.0.21076 and Sonic Transformed's 2.0.21119, which share one Direct3D device layout
(sa2-nx `docs/renut-renderer.md`, "SA2's Direct3D against N&B's": device 0x6080 bytes, bound objects +376, 0x3400 on
+400-412 against N&B). Start FC4's Renut hook map and device offsets from **sa2-nx's** (`d3d/d3d.h`, `d3d_native.h`, the
"sa2-nx" hook blocks), not from N&B's or Katamari's (2.0.5632).

First evidence (2026-11-09): **`Direct3D_CreateDevice` is `0x83F18AB0`** (SA2 `0x8254FC10`): `*r8 = 0`, then
`li r4,0x80; li r3,0x6080; bl 0x83F188E8` (the allocator), `0x8007000E` (E_OUTOFMEMORY) when it returns null. The
device is **0x6080 bytes, exactly SA2's** (N&B 0x5E00, Katamari 0x5700); `li rN,0x6080` appears nowhere else in `.text`.
The XDK's code sits at the end of `.text` (`0x83Fxxxxx`, with setjmp/longjmp and the fiber switch).

## Code generation

Each run takes 20-24 minutes on this PC (i9-12900K), single-threaded in the analysis phases (GapFill is most of it).

- **Run 1** (1,216 s): failed validation, 18 "target not in any function" at 13 addresses, every one a function start
  after a terminator reached only by thunk tail jumps (`app/config/renut_funcs.toml`, each with its instructions).
- **Run 2** (1,416 s, setjmp / longjmp set): **passed**. 947 files, 507 MB of C++ (Katamari: 269 files, ~220 MB). One
  warning: the unresolved `b 0x83F4EAC0` in SwitchToFiber, answered by the rexcrt fiber hooks (above).
- Post-codegen passes (`tools/post_codegen.py`): **179,905 functions**; store cards on ~480,000 guest stores; 16,930
  tiny leaves inlined across files. About 15 minutes.
- `tools/pointer_fixpoint.py` / `tools/gap_sweep.py` (functions only reachable through data pointers or computed
  addresses; Katamari needed 111 + 85) and `tools/switch_check.py` (jump tables): running (below). Each pass of the
  first two is a scratch codegen plus a real one, so about 45 minutes a pass here. Pass 1 of the pointer sweep: 94,342
  gaps, 600 candidates.

### Base tools that named default.xex (fixed 2026-11-09)

The base's tools assume the game is `default.xex`. For Far Cry 4 that is the installer, so:

- `tools/post_codegen.py` gave `ro_constants.py` / `ro_constants_cfg.py` the installer's XEX for the import records
  (loads of imported kernel variables must stay loads). The first PC build's generated tree was processed with the
  wrong records; it is regenerated from scratch by the next codegen. Now `app/assets/game.xex`.
- `tools/pointer_fixpoint.py`'s scratch manifest: now `game.xex`. Its first try ran the scratch codegen on the
  installer with `REXGLUE_DUMP_IMAGE` set in the shell, which overwrote `out/renut_image.bin` with the installer's
  2.2 MiB image: never export `REXGLUE_DUMP_IMAGE` around the sweeps (`tools/codegen.ps1` sets it for the real
  codegen). Re-dumped from a scratch codegen stopped after the "written to" line (`out/imgdump`).
- The SDK loads `game:\default.xex` unless the app says otherwise: `OnLoadXexImage` in `app/src/renut_app.h` now
  returns `game:\game.xex`.

## First PC boots (2026-11-09, SDK presenter + emulated Xenos, `tools/fc4_run_pc.ps1`)

- **boot1-3:** nothing after D3D12 init: the app's path wizard (an ImGui dialog) waited for input with the paths
  already on the command line. Without Renut the app now creates no dialogs (`renut_app.h`, OnCreateDialogs), as
  katamari-nx does under the emulated renderer. Link fix: `src/fc4_display_sync_off.cpp` (the frame limiter's display
  anchor lives in the Renut library).
- **boot4:** game.xex loads; 180,229 recompiled functions registered; imports resolve (xam 141, xboxkrnl 190); the
  game creates six job threads `Core_0..2 - Thread 0/1`, each `ConvertThreadToFiber` + `CreateFiber(0x83ADD348,
  128 KB)` on host fibers (works). It then opens `game:\common.dat`, `game:\shadersobj.dat` and
  `game:\generated\databases\generic\datapaths.ndb` and stops in `XamShowDirtyDiscErrorUI`: the installed archives
  are expected in the game's root.
- **The installed layout:** `tools/fc4_install_layout.py <game>` hard-links every file of `installation1/` to the same
  path under the game folder (what the disc's installer does on the console, without copying 3.6 GB).
- **boot5:** the archives open, no dirty-disc error; then `Call to invalid or unregistered function at guest address
  0x82470838` (a function after a `b`, no stored pointer: the gap-sweep case). Expected probes that fail harmlessly:
  `cmdline.ini`, `startup.dat`, `update:\patch.dat` (no title update), `sound_german/russian.dat`, `game:\Output\Xenon`
  (a debug output folder on a read-only device).
- **Function sweeps (2026-11-09):** `tools/pointer_fixpoint.py` 575 accepted (3 later removed: rexcrt-hooked fiber
  functions), `tools/gap_sweep.py` 628 accepted; 1,200 declared in `app/overrides.toml`. boot6 then stopped on
  `0x82468860`, which the pointer sweep had rejected ("tail branch into a function body": its `bne` lands on the next
  registered function); declared with `end = 0x82468870` in `app/config/renut_funcs.toml`.
- **boot7:** past XAM / XMP setup; XAudio's render driver registers and frames flow (SDL, 48 kHz); the controller is
  found; `NetDll_XHttpStartup` / `XHttpOpen` are stubs. Paths come out as `(null)engine\shaders\...` and
  `(null)engine\settings\overriderenderprofilerconfig.xml` (a root-path string is NULL: find who formats them) and
  `engine\shaders\obj\index.vso/.pso/.rs` resolve to no device. Then three guest access violations: thread F80000B4 in
  `sub_83AC94B8` (the fiber scheduler's range, 0x83ACxxxx), F800014C in `sub_83930888`, F8000094 in `sub_824FB800`
  (symbolised with LLVM's llvm-symbolizer on renut.exe + renut.pdb). Next: read the three in IDA (`out/fc4_image.elf.i64`,
  Hex-Rays works) and the path-root NULL.
- A stale precompiled header after a codegen + post-codegen run ("renut_pch.h has been modified since the precompiled
  header"): delete `app/out/pc/CMakeFiles/renut_recomp.dir/cmake_pch.hxx.pch` and build again.

## Reverse-engineering tools (2026-11-09)

- IDA Pro 9.3 with the Hex-Rays PowerPC decompiler, headless through idalib: `tools/fc4_image_elf.py` wraps the image
  as a PPC ELF (`out/fc4_image.elf`, analysed once into `out/fc4_image.elf.i64`: 158,734 functions, 263 s), and
  `tools/fc4_ida.py decompile|callers|xrefs|strings|disasm|func` answers questions in about 6 s each.
- REA 6.8.0 is registered for Claude Code (IDA provider), but its IDA adapter has no PowerPC lane and its Windows
  Ghidra lane takes PE files only: `open_binary` refuses this image. `tools/fc4_ida.py` is the way in.

## boot7's crashes, first reading

- `sub_83AC94B8`: a lock-free pop on a {head, tag} doubleword (`ldarx` / `stdcx.` 64-bit), 21 callers, all in the fiber
  job scheduler (0x83ACxxxx-0x83ADxxxx). The generated C++ is a faithful 64-bit CAS; the head word itself was bad
  (0x20611840, unmapped).
- `sub_824FB800`: a hash-map find (Park-Miller hash of `key ^ 0xDEADBEEF`, 157 callers); `sub_83930888`: a `std::map`
  walk. Both read garbage (0x2D2DB5B1, 0x5EF8576B: hash-like values used as pointers).
- Three threads (job threads Core_0/Core_1 - Thread 0 and an audio thread) failing at once on garbage points at one
  memory corruption. Checked and ruled out: the fiber context layout (fiber data at +0, 0xA50 bytes, KTHREAD+0x164 all
  match the game's XAPI); the SDK's SwitchToFiber saves and restores r1 and the non-volatiles. The XAPI fiber functions
  are now hooked to host fibers with 256 KB host stacks.
- A/B: `tools/fc4_set_gen_passes.bat OFF` builds with every optional post-codegen pass compiled out (boot8_safe).

### boot8-10: narrowing the corruption (2026-11-09)

- **Not the post-codegen passes:** boot8_safe (every optional pass compiled out, `tools/fc4_set_gen_passes.bat OFF`)
  crashes identically: same threads, same addresses (0x20611840, 0x2D2DB5B1). The PC build is still configured OFF.
- **Not the controller:** boot10 with `--input_backend=xinput` (no SDL controller events) crashes identically.
- **Not jump tables:** `tools/fc4_switch_verify.py` checks every generated switch against its table in the image,
  including the shapes `tools/switch_check.py` misses (FC4's compiler puts `rlwinm` between `lis` and `addi`, and
  uses `lbzx`/`lhzx` offset tables with a separate base): 404 of 404 correct (counts and targets).
- **Not the fiber save area:** the SDK saves r14-r31, f14-f31, v14-v31, v64-v127, cr2-cr4 and FPSCR, as XAPI does.
- **The bad values were never allocated:** `--log_level=trace --log_noisy=true` traces every NtAllocateVirtualMemory
  (1,450), NtFreeVirtualMemory (1,020), MmAllocatePhysicalMemoryEx (2,488); none covers 0x20611840 (virtual results
  0x00100000-0x40800000, physical 0xB3xxxxxx-0xFBxxxxxx). The values do not occur in the image either: they are
  computed or loaded garbage, deterministic from run to run.
- Crash report with guest backtraces: `app/out/pc/logs/crash.txt` (the SDK writes it). Thread Core_0 - Thread 0 on its
  thread fiber: sub_83F4F470 -> sub_83FC6CC0 -> sub_83FC6C40 -> sub_83ADCB28 (the job thread) -> sub_83ADC048 ->
  sub_83ADD850 -> sub_83ADCA50 -> sub_83ADB4E8 -> sub_83ADA078 -> sub_83AD9F28 -> sub_83AD5350 -> sub_83ACFCF0 (a node
  from a free list, else `NMalloc(8)`) -> sub_83AC94B8 (the pop).
- The game's allocator: vtable {sub_8242FF98 alloc, sub_82429258 free, sub_82425FA0 realloc} at 0x84197920, installed
  by sub_8242C900 into dword_84165890 ("NMalloc"); blocks of 256 bytes or less from a small-block allocator
  (sub_8242FDF8), larger from sub_824257E0.
- TLS: the XEX asks for 64 slots and 0x14 bytes of static TLS (0x842F1000); the SDK copies it per thread (Xenia's
  layout). Not yet ruled out.
- Next: find who stores the garbage head into the free list (watch the list head object: a mid-asm hook or a guest
  store watch on that address), and whether Xenia Canary boots this disc (a shared-kernel vs recompiler question).

## Base-tool audit for FC4's address range (2026-11-09)

- direct_calls.py / llamadas_directas.py / localize_native.py only treated `82xxxxxx` addresses as hooked; now
  `8[2-9]xxxxxx`. direct_calls --redo: 590 hooked addresses (was 572), 15 files changed; calls to sub_83AC94B8 now
  reach the watch hook.
- leaf_dead_stores.py ENTRY_POINT 0x826F46F0 (Banjo) -> 0x83F3F630. lr_preserve.py / r1_preserve.py: Banjo's
  no-return addresses removed (TODO: FC4's own abort/exit/bugcheck from IDA). inline_memcalls.py defaults no longer
  Banjo's memcpy/memset (TODO: FC4's CRT memcpy/memset; [rexcrt] can also take memcpy/memset/strings).
- All of these are guarded by BANJO_GEN_* switches (currently OFF) except direct_calls, so they cannot explain boot7-10.
- sub_83AC94B8 is a tagged (head+counter) ldarx/stdcx. pop: ABA-safe under CAS emulation. The garbage head most
  likely comes from a write into a node already back on the free list (use-after-free) -> run the write watch.
- app/config hot lists, renut_hooks.toml, choice JSONs: already empty. Katamari address hooks (me_ring_wait, FPS) sit
  behind KATAMARI_BANJO_ADDRESS_HOOKS=0.

## Boot crash narrowed: a texture copy overwrites live job objects (2026-11-09, boot11-15)

- The pop's *list pointer* is the bad value, not the list head: sub_83AD5350 passes list = *(*(r3) + 0x20) to
  sub_83ACFCF0 -> sub_83AC94B8. Bad case (boot14): r3 0x4001DE34 -> obj 0xF905C280, word at 0xF905C2A0 = 0x20611840.
  The obj's words are DXT1 blocks (08200000 0B0B0B0C 18400820 2BAB2B2B ...): texture data on top of job objects
  (the good ones sit at 0xF905BF00 / 0xF905C180 / 0xF905F980).
- Hardware write watch (boot15, --fc4_watch_addr=F905C2A0 --fc4_watch_value=20611840): the writer is guest thread
  0xF8000094 in sub_83FBF760 (CRT memcpy) <- sub_82476528 (128-byte chunk copy dest <- src, texture upload)
  <- sub_827B7CF8 (DDS / D3D texture load: 83F1DFE0, 83F1ED98, 83F1BA30) <- sub_827B9DA0 <- sub_827D57F0 <- job
  sub_83ADCA50. All simultaneous crashes follow from this one overwrite.
- So two physical-memory users overlap: the texture's memory and the job pool. Next: who allocated each (the
  texture's base address vs the job block containing 0xF905C280) - SDK physical allocator (XPhysicalAlloc /
  MmAllocatePhysicalMemoryEx, 4 KB 0xE0000000 heap vs 64 KB 0xA0000000 view) or the game's own heap.
- Watch-tool note: hooks must read guest memory through rex::memory::GuestPtr (0xE0000000+ has a 4 KB host offset
  on Windows); `base + addr` read the wrong bytes there.

## Xenia Canary reference run (user, 2026-11-09)

Xenia Canary (D3D12, RTV/DSV path) runs FC4 to gameplay (bus intro, De Pleur's mansion, Bell Tower mission, menus,
save/quit) without crashing. Issues seen there: characters' skin/clothes black (eyes, teeth, hair fine), black
pistol/animals, screen-space blocky/checkerboard tiles, black terrain patches, much dialogue silent, reload not
working. game-compatibility #969: `readback_resolve = true` fixes dark/black graphics. For this port: the game reads
resolved render targets back on the CPU (Renut's renderer must support resolve readback); dialogue is likely XMA
(check the APU path once in game). These are Xenia's bugs, not this port's; they are hints for the renderer phase.

## Boot crash FIXED: ranged physical allocations one page high (2026-11-09, boot16-18) -> title screen

- boot16 trace: at start the main thread allocates physical windows by exact range, e.g. MmAllocatePhysicalMemoryEx
  size 0x6000 min 0x1905B000 max 0x19060FFF. The kernel returned 0xF905B000 = physical 0x1905C000-0x19061FFF (the
  0xE0000000 heap is physical +0x1000): one page above the window, past max. Every ranged block did this.
- Cause: BaseHeap::AllocRange rounded the inclusive high bound UP to the alignment (0x19010FFF -> 0x19011000), so the
  top-down search could start one page higher. (Xenia's memory.cc has the same line.)
- boot17: the overwriting texture copy is exactly that window (sub_82476528 dst 0xF905B000 src 0x40645A68 size
  0x6000, lr 827B7F8C); the job pointer at 0x4001DE34 pointed into it (the game's physical arithmetic disagreed with
  where the block really was).
- Fix (sdk/src/system/xmemory.cpp, BaseHeap::AllocRange): high bound inclusive, not rounded; only pages ending at or
  below it count. boot18: no access violation in 150 s, textures loading, **title screen "PRESS A TO START"**
  (out/pc_runs/boot18/captura_009_0135s.png), XMA audio registers being written.

## Intro runs on PC (2026-11-09, intro1-5)

- Scripted input (`--input_script`) gets from the title through Campaign -> New Game -> START (OFFLINE) (needs DOWN:
  START (ONLINE) does nothing offline): `10..65 every 5 s :A, 70:DOWN, 73..98 :A`. The intro cutscene plays (mountain
  flyover, bus, Kyrat border, Pagan Min's helicopter) with faces lit correctly (out/pc_runs/intro5/sheet.png).
- `--readback_resolve=fast` (Xenia's fix for black characters, compat #969): D3D12 TDR (DEVICE_HUNG) ~36 s in;
  `--gpu_backend=vulkan`: NVIDIA's shader compiler (nvgpucomp64.dll) crashes creating a pipeline. Both are the PC-only
  emulated GPU (xenos plugin, Xenia-derived); the Switch uses Renut's D3D-level renderer instead, where the black
  characters need the same thing done natively: CPU readback of the resolve the game reads (character lighting).
- Audio: no APU/XMA errors in the log; XMA decoding runs (~1250 frames / 10 s). Missing dialogue not confirmed or
  ruled out in this build yet (needs a listen). The XAudio ducker getters are stubs that leave f1 unset, but the game
  never calls them (no STUB warnings), so they are not the cause.
- tools/fc4_ida.py: `funcs LO HI`, `noreturn`. CRT: memcpy = sub_83FBF760 (0x488 bytes, 2046 callers),
  strncpy = sub_83FBF6F8, memset = sub_83FC34D0 (987 callers; inline_memcalls.py defaults now point at both).
- Optimisation passes back ON (tools/fc4_set_gen_passes.bat ON) after the crash fix; the SDK change re-ran codegen +
  post_codegen with the fixed tools: 1072 memcpy / 347 memset constant-size calls inlined. opt1: the scripted intro
  runs 330 s with no access violation or GPU error (out/pc_runs/opt1/sheet.png).

## Switch build bring-up (2026-11-09)

- `tools/fc4_build_switch.bat` (tools/build_switch.bat with Python 3.15; NVK_SDK defaults to sdk/thirdparty/vulkan-headers:
  no Mesa/NVK SDK on this PC, the build is deko3d only). `tools/fc4_deko3d_tools.bat` stages the host-shader tools:
  SPIRV-Cross from out/fc4_shaders, uam = devkitPro's uam 1.1.0 (app/thirdparty/uam needs pthreads; its patches are
  for the console-side library).
- app/thirdparty/plume/CMakeLists.txt: the NVK library must exist only when PLUME_SWITCH_NVK_LINK is ON.
- Configure now stops at app/out/renut_switch/shader_cache_switch.cpp: build the PC tree with RENUT=ON first, then
  tools/renut_switch_shader_cache.py. So the order is: Renut retargeted to FC4 (sa2-nx's d3d layer: d3d.h,
  d3d_native.h, hooks; FC4 addresses from out/fc4_d3d/hook_map.txt) -> PC Renut build + boot -> shader cache -> NRO.

## Renut retarget, in progress (2026-11-09)

- tools/fc4_d3d/apply_sa2_d3d.py copies sa2-nx's d3d layer (d3d.h, d3d_native.h, d3d_native_state.cpp, hooks/*)
  and moves it to FC4: 204 hooks, 26 data/helper addresses (format table 0x82296708, full viewport 0x82296788,
  XPhysicalAlloc no-large-pages flag 0x842DC280, XMemFree sub_8241E898; state tables, caps, HiZ, qword,
  VdGlobalDevice from docs/fc4-d3d-map.md). DrawVerticesUP commented out (not linked); N&B's skip-export switches
  and SA2's Fusion flag absent (guarded). gpu.cmake: hooks/state.cpp not built (sa2-nx's design).
- Build: `set BUILD_DIR=...\app\out\pc_renut & set RENUT=ON & tools\fc4_build_pc.bat -- -k 0`.
  - DXC binaries copied into app/thirdparty/reblue-XenosRecomp/thirdparty/dxc-bin/{bin,lib} (gitignored).
  - Shader containers: app/cmake/banjo_renut_gpu.cmake -> out/fc4_shaders/containers (6,523; none in game.xex).
  - FOG0/PSIZE0: shader_common.h rows X(PointSize,0,23) X(Fog,0,24) + `PointSize = 4` alias in
    render/vertex_format.cpp. Shader cache now builds (6,523).
  - BANJO_RENUT_EARLY_ALPHA=OFF in app/out/pc_renut for now (the failing run may have been the FOG0 error; recheck).
- Remaining C++ errors (sa2-nx's d3d layer against katamari-nx's newer renderer):
  - d3d_native.h: keep katamari-nx's (touch tracking: kTouch*, TouchBit, TagChunks, TakeTouches, g_tags_apart,
    g_touch_compare, used by guest/command_buffers.cpp and banjo_renut_tuning.cpp) and put sa2-nx's private device
    offsets in it (FenceCompletion 11024 ... AutoBackBuffer 15236, see sa2-nx's file); kStateTagChunks' private
    render-state range (katamari 0x2DF4) must move to SA2's layout too. backend/queued.cpp static_assert
    kDeltaReadChunks.count == 39 follows from it.
  - hooks/shader.cpp: plume::RenderShader is held as unique_ptr in sa2-nx, raw pointer here (lines 213-244).
  - hooks/resource.cpp:1702 ReleaseGuestDeclarationLocked undeclared.
  - hooks/device.cpp includes renut_engine/gpu/sa2_renut_pacing.h (sa2-nx's pacing; copy or stub).
- Merge decision (after trying sa2-nx's guest/resources.h: it drops katamari-nx's GroupSummary, PrefetchShader*,
  draw_summary, HostShaderOf, stream_order/count that render/draw.cpp and guest/command_buffers.cpp use):
  shader.cpp and guest/resources.h stay katamari-nx's; add sa2-nx's observe-only parts (its D3DResource_Destroy-only
  resource model needs them): RegisterGuestDeclaration / FindGuestDeclarationLocked / ReleaseGuestDeclarationLocked,
  its CreateVertexDeclaration RAW observe hook (katamari-nx's replacing hook off), XGRegisterVertex/PixelShader hooked,
  and sa2-nx's FindGuestDeclarationLocked lookup in render/draw.cpp (sa2-nx draw.cpp ~4114). Also pending:
  sa2_renut_pacing.cpp uses banjo::display_sync::TakeHold (sa2-nx addition); device.cpp uses Video::SetGammaRamp and
  a 2-argument call (sa2-nx's video API).
- **Renut builds and boots on PC (2026-11-09, renut7/8):** the game runs through Renut (D3D12): ~78 frames in the
  first 13 s, resolves at 1280x704 / 960x544 (FC4's dynamic resolution), audio running, no crash in 280 s. Fixes on
  the way: the path wizard waited for a click with the paths given (renut_app.h: skipped when --game_data_root is
  set); Katamari's touch slots in d3d_native_state.cpp. Errors left: a few colour targets with garbage sizes
  (11623x31137: likely a medium-confidence surface hook) and some pipeline creations failing.
  PC window captures (tools/fc4_window_shot.ps1, PrintWindow) come out black: unclear whether that is the D3D12
  flip-model swapchain or the image itself. Hang dumper: FC4_HANG_DUMP_S=N writes fc4_hang_dump.txt (all threads).
  Run: tools/fc4_run_pc.ps1 -Build pc_renut -Visible -Extra "--banjo_renderer=renut".

## 2026-11-09: Renut PC stalls after ~80 frames (renut8 -> irq1)

The window is not black from the capture: the renderer's own capture (nfsmw_captura) reports "no game image" because
the game stops swapping at frame ~78. Causes found, in order (thread dumps: FC4_HANG_DUMP_S=N FC4_HANG_DUMP_N=k):

1. **Async resource lock ring** (D3D sub_83F18B88, called once from sub_82831850): 32-slot shift register at device
   +0x5F60; spins while bit 63 is set. Slots are freed by the game's unlock jobs (sub_838B8998 -> sub_838B8598 ->
   sub_83F18790). trace1: frees keep pace for ~18 locks, then stop. Hook in gpu/d3d/hooks/fc4_hooks.cpp waits, running
   ready callbacks, and after 2 s retires the oldest slot (the waits are GPU packets Renut ignores).
   Note: direct_calls.py must be re-run (--redo) after adding a hook on a game function, or callers keep calling
   __imp__sub_X directly and the hook never runs (the first fc4_hooks build).
2. **GPU callbacks run inline**: the allocator's GPU-done callback sub_827B34F0 pushes onto a lock-free queue
   (0x84239250) and spins while it is full; only the allocator (sub_827BA778) drains it. Renut ran callbacks on a game
   thread inside its next D3D call -> deadlock. Now guest/callbacks.cpp runs them on a "GPU Interrupt" XHostThread
   (renut_callback_thread, default on), as the console's interrupt does.
3. **Command buffers** (open): sub_827ADB78 / sub_827EF9C0 call D3DDevice_BeginCommandBuffer 83F29B28, which calls the
   buffer's allocation callback (+0xB0, context +0xA4) when it has no memory (+0x98); the callback is null -> FATAL
   "invalid function 0" at lr 0x83F29AB0 (frame ~87). FC4 has no Begin/End/Run hooks (sa2-nx never needed them);
   device.cpp's D3DDevice_*CommandBuffer_hook bodies use N&B device offsets: FC4's 0x34xx-0x3Bxx block is N&B + 0x194
   (CommandBuffer 0x3660, 0x3BE4 = N&B 0x3A50, 0x3BD8 = 0x3A44, 0x3BD4 = 0x3A40, 0x3664.. = 0x34D0..); the tiling path
   (flags & 3, used: flags = 1 from sub_827ADB78) touches other regions still to map. D3DCommandBuffer layout matches
   (+0x08 fence, +0x6C flags, +0x98 memory, +0xA8 allocator size).
   fc4_renut_async_locks = false (byte 0x84126AF8) takes the game's synchronous path, which hits the same crash sooner.

Also: the invalid-function trap now logs lr and r3 (sdk function_dispatcher.cpp).

## 2026-11-09: Renut renders FC4 on PC (async command buffers, front buffer)

- Item 3 above was not the sync path: FC4 uses **async command buffer calls**. Main thread: sub_827B4908 ->
  D3DDevice_InsertAsyncCommandBufferCall 83F2A4B0 (device, call, predication, flags) + InsertFence 83F2EF80 + a GPU
  callback sub_827B34F0(holder). Workers (job sub_838B8998 -> sub_838B8598 -> sub_827EF9C0): BeginCommandBuffer
  83F29B28 on one of the 8 type-2 devices, record, D3DAsyncCommandBufferCall_FixupAndSignal 83F2AB60 (call, buffers[],
  predications[], count, flags). CreateAsyncCommandBufferCall = 83F29518, the game's CreateCommandBuffer-like = 83F290F0
  (r4 alloc callback +0xAC = sub_827BAAB0, +0xB0/+0xB4 nullsub, r7 context +0xA4, r8 size +0xA8; 256 made at boot).
- Renut: FC4's originals of Begin/End are kept (they set/clear device +13920, which is Renut's recording test);
  fc4_hooks.cpp adds BeginRecording after Begin, and command_buffers.cpp QueueAsyncCommandBufferCall /
  SignalAsyncCommandBufferCall: the render thread waits at the insert's place (1 s timeout) for the call's fixup (either
  order) and replays its buffers with the title device's state at the insert.
- The holders come back through the GPU-done queue 0x84239250, which only the game's allocator drains (when D3D calls
  the buffer's memory callback, which Renut's ring rewinds never do): drained at each Begin (pop sub_82476A68,
  sub_827B8570 -> free list 0x8423A3C8). Without it the 256 ran out -> Begin with a null buffer -> FATAL 83F29AB0.
- **Front buffer**: FC4 resolves into one header (e.g. B4D58068, base 0x14DC0000) and swaps another (B59D0508/0540)
  whose fetch constant holds the virtual address (0xF4DBF000 = physical 0x14DC0000 in the E heap). Present looked up
  only by header -> no image (black window, "no hay imagen"). draw.cpp FrontBufferTextureLocked falls back to the resolve
  destination at that page (textures.cpp FindResolveTargetLocked maps the A/C/E views back).
- Result (fb2, rintro1-3): Far Cry 4 logo animation, title "PRESS A TO START", Dunia logo, autosave notice and the
  Campaign menu's 3D elephant scene render correctly at 30 fps, no crash in 300 s.
- Menu script for this build: title A presses 10..35 s, Campaign shows NEW GAME / UPLAY by ~42 s (UPLAY and START
  (ONLINE) give "requires Xbox Live"); then NEW GAME, DOWN, START (OFFLINE).

## First Switch NRO in stock Ryubing (2026-11-09)

- Build: `generated/renut_register.cpp` (one function, ~181k `SetFunction` calls) sat 1h40m in GCC at `-O3 -g`; it is
  now `-O1 -g0 -fno-var-tracking` (app/CMakeLists.txt) and compiles in seconds. The link wanted `-lzstd -lz` from
  devkitPro portlibs, which are not installed here: plume's and rexglue_switch_nvk's no-NVK branches linked them for
  the NVK driver only; Renut links its own `renut_zstd`. NRO 134 MB.
- `tools/fc4_run_ryujinx.ps1`: the game_root junction needs `$env:ComSpec` (Git Bash's `cmd` is msys2's script).
- Ryubing starts a command-line NRO with no folder in argv[0]: `GetExecutableFolder()` is empty, so no game_root and
  no katamari.toml ("--game_data_root was not provided", exit at 12 s; the SaltyNX profiler thread then faults in
  `fprintf(stderr)` on the closed stream at 35 s). `RenutApp::AppFolder()` falls back to `sdmc:/switch/fc4-nx`.
  Toml cvars load after the paths, so `game_data_root` in katamari.toml cannot fix it.
- Then: `AllocFixed: could not commit ... Failure 0xE401` (InvalidHandle). Without hbloader there is no process
  handle; guest_memory_switch.cpp uses `CUR_PROCESS_HANDLE` for `svcMapProcessCodeMemory`, which stock Ryubing
  (canary, reports 1.3.352) rejects. katamari-nx was tested on "the user's patched Ryubing" (another PC); only the
  stock build is on this one. On a console hbloader passes the real handle.
- Later the same night, stock Ryubing boots the game (run `emu14`: 300 s, ~30 game frames a second, 200k draws, heap
  905 MB free at the end) with these fixes:
  - `REX_SWITCH_FALLBACK_EXE` (app/CMakeLists.txt) named katamari-nx's NRO: now `/switch/fc4-nx/fc4-nx.nro`. The
    rooted form matters: `sdmc:/...` is relative to libstdc++, `std::filesystem::absolute` made it `/sdmc:/...` and
    `status` threw in `Runtime::SetupVfs`. `RenutApp::AppFolder()` is just `GetExecutableFolder()` again.
  - guest_memory_switch.cpp: without a loader, a real process handle from a session to itself (nx-hbloader's way,
    plus an empty reply: closing the session without one never wakes the sender in Ryubing). Taken in `RexGmInit`
    before `virtmemLock`: `threadCreate` takes that lock for the stack, so under it the NRO hung.
  - switch_code_blocks.cpp: the emulator-only swap self-test is opt-in (`REX_CODE_BLOCKS_SELF_TEST`): Eden accepted
    the pseudo-handle, ran it and died (access violation in eden.exe). Eden then dies elsewhere (0xC0000409, no log
    line); the user prefers Ryubing (closer to the console), so Eden is not pursued.
  - Any C++ throw kills the NRO in stock Ryubing: GCC 16's libgcc unwinder holds `mrs x1, gcspr_el0` (behind
    `chkfeat`, never run on an A57) and Ryubing's JIT fails to translate it. `src/switch_throw_trace.cpp`
    (`--wrap=__cxa_throw`, `--wrap=_Unwind_RaiseException`) writes each throw and its stack to rex_stderr.log.
  - surfaces.cpp: colour/depth targets over 8192 a side (FC4's garbage sizes, 11623x28197) are not created; deko3d
    had made one of 1.4 GB and Ryubing ran out of device memory at 61 s.
- Still black: `no GLSL package (deko3d_glsl.bin beside the NRO, or built in): no game shaders` (101 "Creating
  shader failed", uam 0 compiles), and the front buffer lookup misses. Next: the deko3d GLSL package for FC4's 6,523
  shaders (docs/fc4-shaders.md; tools/switch_shaders.ps1, tools/renut_release_shaders.py).
- **First picture on the Switch build (2026-11-10, stock Ryubing, run `emu17`):** Ubisoft logo, Dunia Engine, the Far
  Cry 4 title screen ("PRESS A TO START"), ~29 game frames a second for 300 s, no crash. The deko3d GLSL package:
  the census's 6,201 GLSL files (`out/fc4_shaders/census/glsl`, renamed to upper-case hashes, which
  `deko3d_glsl_opt.py` and the packager require) -> `tools/deko3d_glsl_opt.py` -> `tools/deko3d_shader_package.py
  --out out/deko3d_pkg` (76 MB of GLSL, 8.4 MB package); `tools/fc4_run_ryujinx.ps1` copies `deko3d_glsl.bin` beside
  the NRO. Missing: the 322 vertex shaders with Fog/PointSize inputs (docs/fc4-shaders.md: needs the location rows
  and vertex_format.cpp).
- Memory: docked at 1080 (render targets 1.5x) the heap ran out (`emu16`: 94 MB free, std::bad_alloc in the capture
  thread). `banjo_renut_render_height_docked = 720` held it at 239 MB free; menus still draw at the HUD's 1.5x
  (surfaces.cpp: display scale until a 3D composite is seen). GPU region peak 1.85 GB.
- **New Game on the Switch build (2026-11-10, stock Ryubing, run `emu20`, `input_script` in out/emu_test.toml):** title ->
  Campaign menu (the 3D elephant scene) -> New Game -> the KYRAT loading screen, 15-22 game fps. Then at ~190 s a
  deko3d fence never signals (2 s, 4 s) and Ryubing's host Vulkan device is lost: a GPU job that does not finish
  (next to find: which draw).
  - The user's run before: the heap ran out at New Game. Fixes: 720 internal and output in both modes (built-in
    defaults: render targets 561 -> 223 MB), `banjo_renut_textures_reserve_mb` 384 -> 768 (the title's textures had
    reached 926 MB), stream cache 128 -> 64 MB, and the capture thread skips a shot with under 96 MB of heap (its
    std::bad_alloc was the fatal throw; in Ryubing any throw is fatal).
  - Still: deko3d's image memory reaches 1.1 GB while Renut counts ~256 MB of targets and textures (image heap chunks
    kept until newlib's room < 256 MB, plume_deko3d.cpp heapRoomShort; the GPU region gives back only from its
    bottom). Garbage texture sizes too (4002x5094, 328 MB, refused for lack of memory).
  - Stutter: uam compiles take ~3 s each in Ryubing and the generic variants draw meanwhile (5-18 fps in the user's
    visible run). Next: the PC's pipeline_list.bin into a prebuilt DKSH cache (tools/deko3d_variant_cache.py).
  - Katamari leftovers to clean up: banjo_pool_lock hooks sub_82333388/sub_823333F0 by Katamari's addresses (only a
    mutex around the original), and 17 unused banjo_cpu_native_sub_* keys in katamari_switch_defaults.toml.
- **Ryubing's limits (2026-11-10, the user's run `mine2`):** the KYRAT load ran on, then Ryubing died with
  "OutOfMemoryException: Failed to allocate in new Cache Region!": its JIT cache grew in 256 MB regions to 2.25 GB and
  stopped. The NRO has 105 MB of AArch64 code (largest function 166 KB, so it is the total, not one function). With
  the unwinder's GCSPR_EL0 and the refused pseudo-handle, the third emulator-only limit; a console runs the code
  natively. `input_script` replaces player 1 (the user's controller did nothing): out/emu_user.toml has none.
- Prebuilt DKSH cache: `tools/deko3d_variant_cache.py --list app/out/pc_renut/pipeline_list.bin --generic --glsl
  out/deko3d_shaders/glsl --out out/deko3d_pkg_noopt/deko3d_shaders.bin` (6,162 variants, 28 MB, none failed; 562
  stages without GLSL); tools/fc4_run_ryujinx.ps1 copies out/deko3d_pkg/deko3d_shaders.bin beside the NRO. It must
  come from the same GLSL as the package (now the unoptimised one, testing whether deko3d_glsl_opt.py's passes cause
  the GPU hang).
- `banjo_deko3d_bind_trace` (plume: Deko3DSetBindTrace): the last 256 pipeline binds' shader names, logged when a
  fence does not signal in 2 s. Hang suspects: vs_26DE92239ADAE756 / vs_F33E59F6A6DE49DD divide by repeated
  subtraction (`for (uint x = r; x >= d; ) x -= d;`, d = max(v[65].y, 1) + 1: a loop for ever only if the
  tessellation factor is 0xFFFFFFFF).

## Console runs hw1/hw2 (2026-11-10, the user's Atmosphere Switch)
- **Runs on the console** (title takeover, NRO + deko3d_glsl.bin + deko3d_shaders.bin + game_root on the SD): title,
  menus, New Game, the KYRAT load, the bus intro and the Pagan Min scene drawn right at 15-17 fps. Ryubing's three
  limits do not apply. Album files of an emuMMC are in `sdmc:/emuMMC/SD00/Nintendo/Album`.
- **Broken: the hood scene (green/magenta tiles) and De Pleur's compound (blocks).** FC4 resolves through one header
  into memory that moves with its dynamic resolution (bases 0x133FC, 0x133E8, 0x133B6 ... for 1280x704, 1280x672,
  960x608 ...) and its temporal passes sample the previous frame's at its own base. ResolveTarget kept one host texture
  per header and retired it at each new base; BindTextureLocked then made the texture from guest memory the resolve
  never wrote ("[flash] ... dropped for a fetch of other data": 126 a run). Now (banjo_renut_resolve_any_size, on):
  resolve destinations by base page (a synthetic g_textures key, 0xF0000000 | page), ResolvedAlias accepts one held
  under that key for the same header, a fetch of the same memory/format/dimension at another size keeps the image, and
  a depth resolve sampled at another size (1280x720 over 1280x704) uses its words (copy box clamped). PC: [flash]
  139 -> 4 per run.
- **Speed (hw2 rex_profile.log, handheld):** clocks CPU 1020 / GPU 460.8 / EMC 1331 (apm 0x92220008); gameplay 13-15
  fps with the game thread at ~61 ms a frame, the render thread ~45 ms (~720 draws, 95 MB/s of vertex fetch copies,
  9 % of draws through the address window) and the GPU ~32 ms. `fc4_clock_cpu_mhz` / `fc4_clock_gpu_mhz` (default
  1785 / 768, src/fc4_switch_settings.cpp) hold the clocks through sys-clk's override (sdk switch_sysclk.cpp Force),
  released at a clean exit.
- **Audio static:** at 15 fps 107 audio requests without data in 10 s. FC4's `Dare::AudioRenderer` thread (~2 % of a
  core) waited at the guest priority (0x3B, 10 ms slices) behind ~10 busy threads: it now goes to 0x3A when it names
  itself (xthread.cpp set_name). The menus also mix about twice the usual blocks a second (two clients).
- Still to do: the texture fetch exponent adjust (650 binds; shader_common.h tfetch* and draw.cpp BindingWords, index
  bits 20-25 are free: 8192 slots), the 322 Fog/PointSize vertex shaders, the vertex-copy cost (address window).

## Exponent adjust, all 6,523 shaders, core spread (2026-11-10)
- **Texture fetch exponent adjust** (Xenos fetch dword 3 bits 13-18, signed: the fetched value times 2^adjust; ~780
  binds per 10 s in gameplay, 645 negative). draw.cpp BindingWords puts it in descriptor index bits 20-25
  (textures.h kExpAdjustShift); shader_common.h masks the index (RENUT_DESCRIPTOR_INDEX_MASK, 0xFFFFF) and
  XenosRecomp multiplies each tfetch by renutExpScale(index) = exp2(signed bits 20-25). Suspected cause of the black
  after the Pagan Min scene on PC (the luminance chain 320x176 -> 80x44 -> 64x64 read 2^n too bright or dark).
- **Census with the current tree** (`fc4_shader_census.py --out out/fc4_shaders/census_exp --dxc "" --dxc-spirv
  out/fc4_shaders/dxc/bin/x64 --spirv-cross ...`): all 6,523 translate to GLSL and uam (the 322 Fog/PointSize vertex
  shaders included). Package: out/deko3d_shaders/glsl_exp (upper-case names) -> out/deko3d_pkg/deko3d_glsl.bin
  (10.6 MB). Run `py -3`: Git Bash has no `python`.
- **Cores (hw2 profile):** the process has cores 0-2. sa2-nx's layout (sa2_renut_core_layout) kept the guest main
  thread alone on core 0 and every other guest thread on cores 1-2 preferring 2; FC4's main thread is idle in
  gameplay (0 %) while its six job threads (Core_0/1/2 - Thread, ~165 % of a core in all) and the render thread
  (core 1, 0x2C, ~23 %) shared two cores. Now: the layout off in the Switch defaults, and each guest thread prefers the
  Switch core of the Xbox core the game put it on (hardware threads 0-1, 2-3, 4-5 -> cores 0, 1, 2; mask 0x7;
  cvar xbox_core_spread, xthread.cpp PreferXboxCore).
- **Where hw2's frame went:** title/menus 12-18 fps with the render thread ~4 ms and the GPU ~8 ms (the game's threads
  are the limit); gameplay 12-15 fps with the render thread 44-52 ms a frame and the GPU 25-38 ms (at 1428 / 614 MHz
  in that interval). Render thread per 10 s: ~95k draws, 977 MB of upload ring cleaned (armDCacheClean ~17 ms/s),
  16.5k kicks, 3.8k pipelines made. `switch_profile_stacks = true` (1 kHz stack samples in rex_profile.log, image
  offsets for addr2line on the ELF) is the next step for the render thread's functions.
- **Audio in the recordings** (WinRT MediaTranscoder to WAV, no ffmpeg): the menu/title recordings have no
  discontinuities; the intro cutscenes and gameplay have 10-58 a second in clusters 16-48 samples apart, not on
  256-sample block edges (likely the scenes' own transients, not the mixer).

## The dinner scene after the bus (2026-11-10, PC runs pchood2-7)
- The bus ride and the Pagan Min scenes up to "Enjoy the Crab Rangoon" are a movie (34 draws a frame on PC; it plays
  right on the console). A presses do not skip it. The in-engine dinner scene starts ~430 s into the scripted run
  (~1,300 draws a frame); on PC its picture is black, on the console dark with green bloom.
- **Resolve exponent bias:** FC4's D3D_ResolveCore (sub_83F2C200, recompiled) puts `(Flags >> 26) & 0x3F` into
  RB_COPY_DEST_INFO bits 16-21 (copy_dest_exp_bias). FC4 resolves its HDR scene with EC000000 (2^-5) and the 64x64
  16_16 targets and a 640x352 4x view with 2C000000 (2^11), and samples them with fetch exponent adjusts of the other
  sign (PC: ~1,400 negative and ~600 positive adjusts per 10 s). Renut copies resolves as they are: now each resolve
  destination keeps its bias (HostTexture::resolve_exp_bias) and a bind adds it to the fetch's adjust (BindingWords).
- **EDRAM views of other formats:** the HDR scene (1280x704, 16_16_16_16_FLOAT) is also resolved through a
  16_16_16_16 surface over the same EDRAM, which had a Renut target of its own that nothing drew (0 writes):
  banjo_renut_view_float16 (surfaces.cpp) gives such a surface the float target once the view has been float.
  Not done yet: a 640x352 4x-MSAA view of the same 1280x704 memory (the Xbox 360's free 2x2 downsample; resolve 35,
  B3259834) still reads a target nothing drew.
- The frame's end: the scene composite goes to a 1280x720 RGBA8 view, is resolved (rect 1280x704) into two textures,
  depth/stencil cleared (clear flags 0x30), two quads drawn (the letterbox bars: no texture, opaque) and the view
  resolved into the front buffer.
- `banjo_renut_diag_show_texture` takes a list shown 10 s each, and "R<n>" = the previous frame's n-th resolve's
  destination (logged as "[diag] show texture"); resolve destinations held by base page are found by a walk.
- Launch PC runs from Bash: from PowerShell, `-Extra` reaches fc4_run_pc.ps1 cut at the first space.

## To do: New Game load time (the user's request, 2026-11-10)
- The KYRAT load after New Game takes ~2-2.5 min on the console (hw2 fc4.log: 131 s with no frame stats between
  02:25:22 and 02:27:33); the hw3 test (switch_profile_stacks on, threads spread by Xbox core) felt longer. To
  measure from hw3's rex_profile.log stacks: which threads run during the load and where (SD reads, the vfs/range
  cache, decompression, shader or texture creation), then cut it.

## Console runs hw3/hw4 (2026-11-10): faster, then out of memory at New Game
- Title and menus at 29-30 fps (12-18 in hw2): the cores spread and the sys-clk hold.
- hw3: three launches ended in std::bad_alloc in the capture thread (nfsmw_nativo_captura.cpp Bucle -> Chunk) at the
  title->menu spike (GPU images 1.0-1.1 GB). hw4 (captures off): the KYRAT load stalls (the loading screen keeps
  drawing at 29 fps, the bar stops): 491 "AllocFixed: could not commit" (guest backing 456 MB, process 3 MB unused,
  deko3d images 848 MB, Renut textures 913 of 915 MB). hw2 had images at 374-480 MB with a 754 MB spike.
- Cause: banjo_renut_resolve_any_size keyed resolve destinations by base page, and FC4's resolves move to a new page
  almost every frame; GPU-written images are never idle-evicted (banjo_renut_keep_gpu_written), so they piled up.
  Now a page-keyed destination that is not its header's latest goes after 8 unused frames
  (ReleaseStaleResolvePagesLocked). PC: 534 released in the first 10 s of boot, ~40 held after.
- hw5 (stale pages released): images steady at ~534 MB, but the KYRAT load still never finished: at New Game a
  junk-sized render target was made (a 562 MiB image heap chunk) and others refused (6234x3213, 4352x7292, 3983x2622:
  size words through bad descriptors; every run has ~15-30 of them), then 30 guest commit failures and the load
  stalled. Targets over 4 Mi samples (2048x2048 at 1x) are now refused like those over 8192 a side (surfaces.cpp).
- Still to do for load time: Renut's host texture copies reach ~1.2 GB during the load (all fresh, none cold to
  evict); a Switch option to drop large textures' top mip would cut that ~4x and the upload time with it.
- hw6 (junk targets refused, 32 of them): the load still stalled on 34 failed guest commits 13 s in (backing 504-536 MB;
  deko3d's GPU region 1,126 MB holding ~936 MB, Renut's own images ~480 MB of it; the loading screen draws at 25 fps,
  where hw2's loaded with no frames and images at ~400 MB). The guest's backing is memalign(2 MB, 2 MB) from newlib;
  ~170 MB was free but fragmented. Now (sdk guest_memory_switch.cpp): a granule that cannot be had falls back to the
  requested pages only (page-aligned), and a commit still short is retried for up to 3 s after
  RexGmSetMemoryPressureCallback (Renut: spare command buffers, RequestTextureRelief = host textures not drawn with for
  a second, plume Deko3DReleaseEmptyChunks).
- Icon: tools/switch/make_fc4_icon.py makes tools/switch/icon/fc4_icon.jpg (256x256) from the disc's SPLASH_720.PNG;
  git-ignored (game-derived), embedded by app/CMakeLists.txt (reconfigure after making it).
- hw7 (memory retry in): the KYRAT load finished in ~50 s (hw2: 131 s) and the intro movie played; it froze where the
  movie ends: "[threads] creating a thread with a 16384 KB stack failed ... heap has NO a 16448 KB block (free 135 MB in
  38,000 pieces)", four times, and the game waited for that thread for ever. 26 guest-thread stacks of 16 MB came from
  the heap (~420 MB). Now guest_thread_host_stack_kb (sdk xthread.cpp; the Switch defaults take 4096) and a creation
  that still fails tries halved stacks down to 1 MB (threading_posix.cpp). Measured on PC (fc4_stack_report_s, the
  deepest non-zero word of each zeroed stack): the deepest guest thread used 35 KB through boot, menus, load, the movie
  and the in-engine dinner scene, so 4 MB has >100x room.
- NSP forwarder: tools/switch/make_fc4_nsp.sh (nx-hbloader with its default NRO set to sdmc:/switch/fc4-nx/fc4-nx.nro,
  back to HOME when the game exits: tools/switch/forwarder; hacbrewpack 3.05 built from source, the rlaphoenix mirror
  of The-4n's, in ../nsp_tools; prod.keys filtered to 32/64-digit keys into out/nsp). Title ID 01FC4F00C4000000.

## In-engine rendering: black on PC, garbage on the console (2026-11-10, PC runs pcplay2-6)
- **Rectangle lists and point sprites:** every Renut vertex and pixel shader carries a FOG0 interpolator (XenosRecomp
  INTERPOLATORS, added for Katamari), but rectangle_list_gs / point_sprite_gs did not: D3D12 refused every pipeline
  with either (E_INVALIDARG, "Semantic 'POINTCOORD' is defined for mismatched hardware registers"; 32+ a run, all
  full-screen passes: the black picture), and on deko3d the geometry shaders read and wrote POINTCOORD/POINTSIZE one
  location off. Both now declare `float4 fog : FOG0` after BINORMAL0. `FC4_D3D12_DEBUG=1` turns the D3D12 debug layer
  on in a release build; a failed pipeline prints its HRESULT and the layer's messages to stderr (plume_d3d12.cpp).
- **Tiled G-buffer:** FC4 draws its G-buffer through D3D tiling (two tiles, 0-864 and 864-1280, in 880-pitch
  surfaces) and resolves the second tile at (864,0)-(1280,704). Renut's BeginTiling/EndTiling hooks (83F27938 /
  83F27ED8, raw hooks in d3d/hooks/draw.cpp) are never called in this game (no recompiled caller; the D3D runtime's own
  per-tile resolves still arrive), so the 880-wide targets clipped every draw past x 880: the right third of the
  picture was never drawn (console: garbage there). banjo_renut_resolve_extents (surfaces.cpp): a resolve whose rect
  starts inside its target and runs past the edge grows every target of that view shape (pitch, samples, scale) to it.
- **The 4x view:** the HDR scene's 640x352 4x-MSAA view (nothing draws it) is now the 2x2 box of the 1x float target
  over the same EDRAM (DownsampleSourceLocked + DownsampleResolveCopy, texture_mip_ps).
- **Resolves into fixed-point textures** (resolve trace: `dest fetch format`): the console writes unsigned data,
  value x 2^bias clamped to 0..1. FC4: the HDR scene -> k_2_10_10_10_AS_16_16_16_16 at 2^-5 (sampled at 2^+2/+3) and
  the 4x view -> k_16_16_16_16 at 2^+11, sampled at 2^-14 (a bright-pass mask, ~1 wherever the scene is lit). Renut
  copied the float values and applied the bias at the bind: the 4x copy came out ~2000x too bright and the picture
  white. banjo_renut_resolve_fixed_clamp (draw.cpp): such a resolve from a float/signed target, or with a bias, is
  drawn (resolve_copy_ps / texture_mip_ps, param1 = 2^bias, saturate) and its binds add no bias.
- Xenos 16_16 / 16_16_16_16 fixed render targets hold -32..32 (Xenia snorm16_render_target_full_range); Renut's SNORM
  targets hold -1..1. Xenia's resolve: EDRAM value (bits x 32/32767) x 2^bias, packed unorm-saturated into a fixed
  destination; FC4's 64x64 16_16 targets -> k_16_16 at 2^+11, sampled at 2^-16: matched by the clamp copy.
- Colour formats 10 (2_10_10_10_AS_10_10_10_10) and 12 (2_10_10_10_FLOAT_AS_16_16_16_16) fell to RGBA8 in
  ColorTargetFormat; now RGBA16 unorm / RGBA16 float.
- **PC (D3D12) gameplay still white, the Switch should not be:** FC4 draws its 3D passes with a reversed viewport depth
  range (VportZScale -1, VportZOffset 1: MinDepth 1 > MaxDepth 0; reverse-Z with clear 0 and GEQUAL; resolve trace
  `z scale -1 offset 1`). D3D12 never allowed MinDepth > MaxDepth (Xenia swaps them and negates NDC z in its vertex
  shaders, draw_util GetHostViewportInfo); here the G-buffer resolves come out as their clear colour (1,1,1,1) and the
  lit scene saturates. deko3d (plume_deko3d_commands.cpp setViewports) passes near 1 / far 0 to the GPU as they are.
  The D3D12 fix needs a z flip in the vertex shaders (XenosRecomp epilogue + a shared constant: a shader library and
  GLSL package rebuild). The palace/hood scene renders on PC.
- Diagnostics: the resolve trace now gives each resolve's destination fetch format, sign and exponent adjust, each clear's
  values, and the first three draws' depth/stencil/colour/clip/viewport state after every change of targets; a colour
  surface with an RB_COLOR_INFO exponent bias is logged (none of FC4's real targets has one).
- banjo_renut_tile_replays: in a target grown for tiling, draws with a later tile's window offset are not drawn (FC4's
  passes all run with window offset 0: it does not trigger in FC4).

## The white picture, found (2026-11-10, PC runs pcclear1 - pcc2d3)
- **Stencil reference on D3D12:** plume's D3D12 pipelines never set their stencil reference (OMSetStencilRef(0)): every
  stencil-tested G-buffer draw failed on PC. Fixed in plume_d3d12.cpp (`stencilRef = desc.stencilReference`).
- **Reversed depth on D3D12:** FC4's 3D passes use VportZScale -1 / ZOffset 1. D3D12 refuses MinDepth > MaxDepth, so the
  viewport is swapped and XenosRecomp's vertex epilogue flips z (`g_ScreenSpace & 2`: oPos.z = oPos.w - oPos.z).
- **Right third (tiled G-buffer):** the draws run once at full width into targets grown to 1280 (banjo_renut_resolve_
  extents), but the frame-start clear is the first tile's rect (0,0)-(864,704); on the console D3D replays it for every
  tile. The second tile kept the last frame's lighting stencil and every G-buffer draw failed there.
  banjo_renut_tiled_clears: such a clear of a grown target covers the whole target.
- **16_16 fixed targets hold -32..32:** Renut's SNORM targets clamped to -1..1. FC4's height map: 64x64 16_16 tiles of
  height / 32, resolved at 2^11 into k_16_16 textures **fetched as integers** (num_format 1, dword 3 bit 0) at 2^-16 and
  scaled by 1024 / 256 in the shaders. Fmt16_16 / Fmt16_16_16_16 targets are half float now (format.cpp), and
  banjo_renut_resolve_integer_fetch keeps value x 2^bias unclamped for such a destination (resolve_copy_ps param1 < 0).
  Xenia saturates these (its "black terrain patches / blocky tiles" in FC4).
- **The depth restore (the white):** before the lighting FC4 draws its depth texture's words through an 8_8_8_8 view
  into a colour target at EDRAM base 0x540 (ps_1999728a06a0c2bb: oC0 = tex.zyxw), then binds a D24FS8 target at 0x540
  for the light volumes (stencil EQUAL 1 / 2, NOT_EQUAL 0), the sky and the particles. Renut keeps one host target per
  view, so that depth target held stale data: the lighting drew nothing (black), the auto-exposure (c48.z, 24 -> 112)
  climbed to its maximum on a dark scene and the sky covered the screen. banjo_renut_color_to_depth
  (render/edram_transfer.cpp, color_to_depth_ps): a depth target bound after the 8_8_8_8 target over its EDRAM was written
  takes that target's words: depth in one pass (SV_Depth, 20e4 or unorm24), stencil in eight (one bit each through its
  write mask, no stencil export). Surfaces carry write_seq (NextSurfaceWriteSeq) to order the two.
- **Stencil in the depth words on PC:** the words' stencil byte (depth_resolve.hlsli) read 0 on D3D12 (no stencil view).
  plume_d3d12: an S8_UINT view of a depth-stencil texture is X32_TYPELESS_G8X24_UINT / X24_TYPELESS_G8_UINT, plane 1;
  the shader reads .y there and .x on Vulkan / deko3d. Gameplay stencil bytes now: 0x84, 0x08, 0x00, a few 0x01 / 0x02.
- **CPU readback:** FC4's CPU reads only its 80x44 16_16_FLOAT luminance grid (sub_838B6B48, vupkd3d128 FLOAT16_4).
  Its headers hold 0xE0000000-view addresses (0xF2BD9000 -> physical 0x12BDA000, one page up), and the guest reads it as
  soon as its fence passes, which Renut signals before the host GPU runs the work. banjo_renut_resolve_readback_texels
  (4096) / _formats ("31"): the last finished readback of each kind goes into each new destination at its resolve
  (a few frames old); old destinations are never written late (their pages are reused).
- Diagnostics added: banjo_renut_diag_skip_ps (draws by pixel shader hash not drawn), banjo_renut_diag_cpu_reads
  (Windows: page guards on the guest views of resolve destinations; first access logged with renut.exe+offset for
  llvm-symbolizer), banjo_renut_diag_show_texture "L<slot>" / "C<slot>" (a slot of the lighting / composite draw) and
  _after_s, banjo_renut_diag_readback_stats, banjo_renut_diag_color_to_depth (stencil byte histogram); the trace logs
  each draw's shader hashes (out/fc4_shaders/census_exp/hlsl/ps_<hash>.hlsl), the pixel shaders per target run, the
  composite / lighting pixel constants and window offset changes.
- **Still wrong (PC, 2026-11-10 22:15): near objects unlit.** After the lighting passes the HDR target is exactly 0 on
  everything closer than ~300 m (Pagan Min, the table, the pillars); distant scenery, sky and sun shafts are right, and
  the auto-exposure (c48.z 24 -> 112) climbs on the dark measure. Ruled out by runs: depth test (pctest1), depth +
  stencil tests of the 2-target lighting pass (pctest3), restored stencil (centre bytes 0x84 / 0x01 / 0x02, pcc2d4),
  shadow maps (all 768x768 depth-only draws skipped, pcnoshadow2), the height map (its passes skipped, pcnoheight; and
  banjo_renut_resolve_integer_fetch off, pctest2), the half-res light buffer (snapshot non-zero, pcsnap1). Lighting
  shaders: ps_731cb5fa99c50d91 / ps_a57633f52587b8f9 (dinner), ps_9269ca990424132c (gameplay), ps_3748ac14b5710605 and
  the 2-target NOT_EQUAL-0 pass; their near/far blend is saturate(dist / 32 - 9) (c76). Next: snapshot the lighting
  output per pass (banjo_renut_diag_snapshot takes textures only; a render-target variant is needed), or compare with
  the Switch build (hw10), whose depth words already carried the stencil.
- More diagnostics: banjo_renut_diag_snapshot ("<ps hash>:<slot>", shown by show_texture SNAP),
  banjo_renut_diag_skip_depth_only (width), banjo_renut_diag_tests_colors (target count for diag_gbuffer_tests).
- Switch hw10 NRO (D:\switch\fc4-nx\fc4-nx.nro; ELF out/switch_runs/renut_hw10.elf) has everything above.

## Console run hw10 (2026-11-10): the crash, and the dinner on the console
- **Crash (both runs, ~11 and ~8 minutes in):** std::terminate from std::bad_alloc in the profiler thread
  (sdk/src/ui/switch_perf.cpp, ProfilerMain -> Report's vectors), after `AllocFixed: could not commit 0x10000 bytes ...
  Failure 0xFFFF0001` (memalign of guest backing failed; backing 654 MB). Cause: plume's GPU region. In the boot's
  texture burst Renut made 1,422 MB of textures before the first cold check (every 32 frames; the loading frames are
  slow) released 268 of them; deko3d's image heap took 19 chunks of 64 MB and the region grew to 1,642 MB at the heap's
  top. It never gave any back (0 givebacks: live images pinned its bottom chunks, and release() needs 128 MB free at the
  bottom), so newlib kept 1,386 MB of the 3,028 MB heap for everything else: 2 MB never handed out, 99 MB free in
  81,745 pieces, and 807 MB free inside the region. hw8/hw9 had the same 1.6-1.7 GB region; hw10 ran out first.
  The same figure made the texture budget's "room" ~2 MB all game, so the memory policy evicted in urgent mode.
- Fixes: the image heap fills its highest chunks first (plume_deko3d.cpp chunkOrder; the bottom empties); with
  newlib's room short (heapRoomShort, < 256 MB) a released block gives back all the free space at the region's bottom
  (regionReleaseLocked), and the guest heap's pressure callback also trims it (Deko3DTrimGpuRegion); the cold texture
  check also runs by time (500 ms, 250 ms under pressure; render/textures.cpp); the profiler skips a report it cannot
  allocate (catch std::bad_alloc).
- **Dinner / palace on the console (clips):** frames alternate between the PC's picture (near objects unlit, bright
  windows), frames of full-screen noise in ~80 px vertical strips (EDRAM tile columns: scene edges visible, colours
  wild, as with garbage depth), quarter-size buffers in the top-left, and one frame of the normals G-buffer with only
  the forward-drawn chairs shaded (every lighting pass rejected). hw9 was mostly noise; gameplay outdoors (bus,
  checkpoint, Pagan's intro) renders right at ~30 fps; the dinner runs at 10 fps (GPU 96 %).
  - Found: BindTargets ran the colour-to-depth transfer before settling a depth hand-over (banjo_deko3d_depth_handover,
    deko3d only), so a resolve still sampling the depth image read the transferred depth. The hand-over's resolve is
    now drawn first whenever a transfer is due (edram_transfer.cpp ColorToDepthDueLocked), and the hand-over is off
    in FC4's Switch defaults (one depth copy a frame).
  - Ruled out on PC: the Switch's eviction pressure (run pcpress1: memory policy on, reserve over the budget: no noise
    frames). PC Vulkan (`--renut_gpu_backend=vulkan`) loses its device 3 s in (vkdin1): no PC repro of the SPIR-V path.
  - Lighting shader ps_731cb5fa99c50d91: oC0 = lerp(fog colour, surface, fog transmittance) x c48.z; the surface terms
    all scale with r15 = t5.rgb^2 x (1 - t7.z) (t5/t6/t7: the three 1280x704 G-buffer resolves, t0 the depth's float
    target, t2 the 2304x768 shadow atlas, t3 the 640x352 light buffer, t4 the height map). "Near objects unlit, far
    right" fits a zero surface term with only fog left.
  - G-buffer layout (traced, pctrace5; the resolve trace now names each destination's page): material shaders
    (ps_54aafaff197d9523, ps_86af00885343b934) write oC0 = sqrt(albedo), oC1 = normal x 0.5 + 0.5, oC2 = material
    params, oC3.x (no fourth target bound). Resolves RT0 -> E-view page F3D07 (physical 13D08), RT1 -> F4077 (14078),
    RT2 -> F43E7 (143E8); the lighting draw binds 13D08 / 14078 / 143E8 at slots 5 / 6 / 7, as its shader expects.
    The "L" show_texture role is the last lighting-type draw of the frame, whose slot order can differ: its slot 5/6
    views (normals-like / albedo-like) do not prove a swap. Near-objects-unlit is still open.
  - GPU clock: sys-clk accepted fc4_clock_gpu_mhz 768 but the console ran at 614.4 MHz handheld (sys-clk's own cap).
- Switch hw11 NRO (D:\switch\fc4-nx\fc4-nx.nro, hw10 kept as fc4-nx.hw10.nro.bak; ELF out/switch_runs/renut_hw11.elf):
  the crash fixes and the hand-over change above. hw10's 21 clips are in out/switch_runs/hw10/album (deleted from SD).

## Console run hw11 (2026-11-11): freeze at the first weapon, noise frames
- **Freeze:** the same guest heap exhaustion as hw10 (`AllocFixed: could not commit 0x10000 ... backing 674 MB`, from
  01:01:59; the game thread stalled on the commits at 01:03:36, no crash report). hw11's give-back never ran: the region
  still grew from 326 to 1,638 MB in 4.3 s inside one loading frame (00:42:50.8 - 55.1; no texture check can run in
  it), and after the eviction the emptied chunks (64 MiB given back nine times) were never at its bottom: 0 givebacks,
  742 MB free inside the region, newlib's room 2 MB.
  Fix: `banjo_deko3d_gpu_region_max_mb` (1024): the region grows no further; blocks past it take the heap path, and an
  image chunk made there is ordinary newlib memory once emptied (released when the room is short or on the guest
  heap's pressure callback). Gameplay held 755-900 MB of blocks in the region.
- **Noise frames (dinner, De Pleur's mansion):** UnuseTarget destroyed a render target the moment no surface header
  named its EDRAM view, and the next header naming it got a new, empty one. PC run pckeep1 counted 900 such targets in
  300 frames: 3 render targets destroyed and made again every frame. On PC a new texture comes up zeroed; deko3d's image
  heap hands out stale bytes (the noise, herringbone patterns of other textures, the quarter-size half-res pass left
  in the top-left of a target). `banjo_renut_keep_unused_targets` (on): the target keeps its image until idle 300
  frames (30 under memory pressure); the "[renut] targets" line counts kept / taken up again / reaped every 300 frames.
  PC picture unchanged (its near-objects-dark is the D3D12 reversed viewport depth range, above).
- hw11 clips: outdoor cutscenes right at 30 fps; dinner lit on the console (unlike PC) but overexposed, with noise
  frames; the mansion gameplay ~50 % noise frames; fps 7-30 (median 17.5).

## Console run hw12 (2026-11-11): no freeze; noise frames and overexposure in gameplay
- The freeze is gone (region cap). The run's log is in fc4.1.log + fc4.log on the SD (spdlog rotates at 5 MB, up to
  20 files: collect fc4*.log). Gameplay from the user's save: outdoor scenes blown out (white grass, blue-white rock),
  ~half the frames noise (purple / yellow or cyan herringbone that follows the scene's edges; particles, HUD and
  subtitles drawn right over it), a dark or red quarter-size image in the top-left of some frames; 11-21 fps.
- **PC does not reproduce it:** the user's save (renut/B13EBABEBABEBABE/555308CA on the SD, copied to
  out/pc_user/B13EBABEBABEBABE) loads on PC with the dinner input script (49:DOWN,52:A picks Continue (Offline) when a
  save exists; B closes the tutorial cards). Run pcplay7: the same jungle renders right, normal exposure, no noise;
  pcslow1 (banjo_renut_diag_frame_sleep_ms 70, 12.5 fps like the console): no noise either. So the cause is on the
  deko3d path (or the console's timing), not FC4's renderer emulation as such.
- Ruled out: Renut's dynamic resolution (off; x1 scale all run), target growth (the same one event as PC), the luminance
  grid's layout (texels as the GPU writes them, then the 8in32 swap), the readback's caches (map invalidates; L2 flushed
  after the copy), the ring cleaner (submits wait for its ticket), VS output pruning (masks, never renumbers).
- Found and fixed (banjo_renut_depth_words_supersede): a depth resolve's words stayed registered for its page (g_depth_words) until its texture was retired,
  so an 8_8_8_8 texture over memory FC4 had since reused for a colour resolve could sample old depth words (the noise
  looks like D24S8 words as colour). A colour resolve into the page now drops them ("[renut] colour resolve ... depth
  words dropped").
- hw13 is a diagnostic build: banjo_renut_diag_resolve_trace on, every 8 s (banjo_renut_diag_resolve_trace_every_s),
  with banjo_renut_diag_trace_probes: each traced frame's full-width colour resolves get a 96x64 centre patch read back
  and logged with mean and jitter ("[trace] probe ..."), so noisy traced frames name themselves and the resolve where the
  noise starts; banjo_renut_diag_readback_stats on (the luminance values behind the exposure; the traced lighting and
  composite draws log c48 too, comparable with PC's).
- Why the console and not PC: the console's GPU is slow enough that FC4's own dynamic resolution moves (960x608 and
  480x304 resolves in hw12; PC stays at 1280x704), and its resolve buffers then share pages between formats. A
  16_16_16_16 resolve (B3239834, the bright-pass mask) and an 8_8_8_8 one landed on one page; the page-keyed slot
  kept one, and the other was made from guest memory (hw12's [flash] lines): garbage values, white-out.
  banjo_renut_resolve_format_slots (on) keys page slots by format too, and a fetch whose page last took another
  format's resolve samples its own format's there. Not when the page's last is a depth resolve with its words
  registered: FC4 samples depth as 8_8_8_8, and PC run pcslot1 (the fallback without that guard) took an older colour
  resolve for depth.
- PC reproduces the white-out: from the user's save with sticks held, the player walks into the fire, burns, dies and
  respawns; around the fire and after the respawn the sky and ground go white with black stair-step blocks (runs
  pcslot1, pcab_noslot, pcab_none: with or without today's texture changes, so older). FC4's dynamic resolution moves
  there on PC too (the fire's particles), and the luminance grid's readback was kept by size (80x44 / 80x42 / 80x40):
  a new size had no readback, the CPU read what the memory held and the exposure ran away. The console changes size
  all the time: its white outdoor scenes. banjo_renut_resolve_readback_any_size (on): a size with no readback yet gets
  the newest one of the formats and width (80; FC4's 60-wide 16_16_FLOAT reads in the menus stay apart), resampled.
  The values written back are real in gameplay now (luminance means ~0.02; 1.0 / 0 in the menus).
- Not the white-out after all: PC run pcfinal2 (the readback fix) still has it. Its G-buffer probes say why: the
  three 1280x704 G-buffer resolves read 0.96 / 1.0 in every channel at the centre (normal frames ~0.38 / 0.62 / 0.07),
  which is FC4's G-buffer clear (colour 1 1 1 1): nothing drawn there, 75 draws into the G-buffer against ~124 in a
  good frame. Geometry (the ground) missing, with black stair-step blocks: the height map (64x64 16_16 tiles into an
  atlas) is the suspect. "Draw dropped" now logs its running count at powers of two past 16.
- Still open (pcfinal3, pcnokeep): no draw dropped in those frames, and banjo_renut_keep_unused_targets=false keeps
  the white-out. After the respawn the player lies looking up, so a G-buffer at its clear value there may simply be
  sky: then it is the sky (and the stair-step blocks its low-resolution parts) coming out white, i.e. the sky or
  exposure path, not missing ground. hw13's console traces settle which: probes of the G-buffer resolves at 1.0
  (nothing drawn) or at normal values with a high c48.z (exposure). (The red tint in those runs is the player burning: gameplay.)
- PC bisect runs need the menu input that survives the Xbox Live popup: `44:DOWN,45:A,52:DOWN,54:A` (a popup
  swallows DOWN; the menu's cursor starts on Continue (Online), one DOWN is Continue (Offline)).

## Console run hw13 (2026-11-11): two Switch-only causes found
- The user's run (log in fc4.log from 07:35, 7 clips in out/switch_runs/hw13/album; frames pulled with a small WinRT
  MediaComposition grabber, no ffmpeg): most gameplay frames corrupt. The G-buffer probes were normal (albedo ~0.3-0.5,
  normals ~0.5-0.78, as on PC), so the geometry pass is right; the damage is after it.
- **Cause 1, the white grass / cyan rock: renut_post_process_precision = "Game" in the Switch defaults** (PC: High).
  The trace's resolves differ from PC's in their host formats only: PC's 640x352 and 160x88 / 80x44 passes are
  R16G16B16A16 (FLOAT 10 / UNORM 11), the console's RGBA8 (20). FC4 binds the same 640x352 EDRAM as 2_10_10_10_FLOAT and
  as 8_8_8_8; with High the 8_8_8_8 view is 64-bit and banjo_renut_view_float16 joins it to the float target, with Game
  it is a separate RGBA8 host target holding other content. PC with --renut_post_process_precision=Game (run pcgame1)
  shows the console's picture: white grass, cyan-white rock, washed-out scenes. hw14: High on the Switch too.
- **Cause 2, the top-left quarter (and old content around it): Maxwell clips a draw to its smallest attachment**
  (usf4-nx's docs/deko3d-renderer-usf4.md, section 5). DropSmallerDepth left a smaller depth target out only when its
  render scale differed; at 1x (always, on the Switch) a quarter-size pass's depth target stayed bound for the
  full-screen passes and only their top-left 640x352 was drawn. Now by host size (draws, the fast path and clears);
  "[renut] depth target ... left out" logs the case, and colour targets of unequal sizes in one draw are logged.
- Generic shader variants: 1777 stages drew with their generic variant, 258 swapped in their own by the end of the
  run (the uam thread rests between background compiles). "Same pixels" by design; not shown wrong yet.

## Console run hw14 (2026-11-11): exposure right, noise frames remain
- The user's run (fc4.1.log + fc4.log from 08:11, 9 clips and 4 screenshots in out/switch_runs/hw14/album): the good
  frames now have the PC's exposure (post-process precision High). The purple / yellow herringbone frames remain:
  out/switch_runs measured with a colour-step metric (scratch tool), hw12 18 % of clip frames noisy, hw14 10 %.
  The user felt hw11 / hw12 played better (the phone scene, the tutorial cards loading); the trace's frames hitched
  every 8 / 20 s in hw13 / hw14.
- "[flash] ... made from guest memory": hw12 12, hw14 2 (banjo_renut_resolve_format_slots took B3239834's).
- Draws that test a smaller depth target (dynamic resolution: 1280x704 colour with a 640x336 or 1280x672 depth,
  640x352 with 640x336; VS 793395BDBC0250CA without a pixel shader, RB_DEPTHCONTROL 00700203 / 00704573): kept and
  cut on Maxwell. hw15: banjo_renut_grow_tested_depth grows such a depth target's view to the colour's size (once,
  from its next bind).
- **plume's deko3d discardTexture did nothing.** Images are sub-allocated from reused memory and render targets have
  hardware compression (colour always, depth with banjo_deko3d_depth_compression): a new target started with the
  previous image's bytes and compression state, which blends into it and reads of parts not yet drawn return.
  hw15: banjo_deko3d_discard_clears (Deko3DOptions::discardClears) clears a new render / depth target (bound alone,
  then the list's framebuffer again) wherever Renut discards one (new surfaces, resolve destinations, depth words).
- hw15 has the trace off (banjo_renut_diag_resolve_trace false).

## Console run hw15 (2026-11-11) and the hw16 self-test
- hw15 (fc4.log from 08:49, 9 clips in out/switch_runs/hw15/album): improved (the tutorial cards load faster with the
  trace off) but the noise frames remain, ~15 % of clip frames by the metric; their look is the same every time
  (purple / yellow stripes above, teal blocks along the ground), with particles and the HUD drawn clean over them.
  No GPU allocation failed; the texture reserve is under pressure all run (budget ~830-875 MB, 768 MB reserve).
- ReCoD4 (github.com/DevZer0D4Y/ReCoD4) is the PC CoD4 source (KisakCOD) on iOS, not an Xbox 360 recompilation:
  nothing for Xenos / EDRAM.
- hw16 measures it on the console: banjo_renut_diag_noise_probe reads back a 256x32 band of each frame's last
  full-screen 8_8_8_8 resolve (the front-buffer copy) and counts purple / yellow noise, by the in-run A/B state;
  banjo_renut_ab_targets "71,72,73,74,14,18,39" at 5 s halves. New A/B targets: 71 banjo_deko3d_barrier_lean (plume's
  missing image invalidation before writes and Renut's read-to-read transitions), 72 banjo_deko3d_barrier_merge, 73
  banjo_deko3d_draw_resolves, 74 banjo_deko3d_discard_clears. The A/B left a plume flag target (39, 68) off when its
  list moved on: AbApply now sets all of them as configured first. PC: 0.1 % (a few hits on fire), the console ~15 %.

## Console run hw16 (2026-11-11): the noise is the merged barriers; near objects black found
- "[noise]" at the run's end (fc4.log 09:0x-09:20): all on 415 / 2921 frames noisy (14 %); with 72
  (banjo_deko3d_barrier_merge) off 14 / 524 (3 %); 14 off 19 %, 18 off 14 %, 39 off 20 %, 71 off 12 %, 73 off 11 %,
  74 off 12 %. hw17: banjo_deko3d_barrier_merge false on the Switch. (Why merging breaks it is not pinned down: plume
  emits a held barrier at the next draw after that draw's buffer and texture binds and pushed constants, where unmerged
  barriers came before them; every work command flushes.)
- **Near objects black (the machete, foliage, the phone; PC too, its old "near objects unlit"):** FC4 restores its
  640x352 half-resolution depth through an 8_8_8_8 colour target at the depth's EDRAM (the words, then the depth target
  bound there). With renut_post_process_precision High an 8_8_8_8 target of half the screen is 64-bit, and
  ColorOverDepthLocked looked for RGBA8 only: no transfer, the light volumes tested a stale depth, the half-res light
  buffer (resolves of B2E7AF50 into 8_8_8_8) stayed 0. Now it takes the latest of the RGBA8 / R16G16B16A16 UNORM /
  FLOAT targets there (the shader's round(v * 255) gives the same bytes). PC run pcnear1: the phone scene and the near
  foliage lit; the light buffer probe 0 -> 0.56. hw11 / hw12 (precision Game) had it lit for this reason.
- New: banjo_renut_view_float16_8888 (false): an 8_8_8_8 view made 64-bit by High stays 16-bit unorm (clamped as the
  console's 8-bit) instead of joining a float target.
- Still open: near objects are now lit but too bright (white grass, cyan-white rock on PC, as the console's hw12). The
  exposure is not the cause: c48.x stays 3.341 in gameplay with near objects black (pcfinal1) and lit (pcnear3); the
  near lighting itself runs hot (suspects: the sun's shadow term from the 2304x768 atlas, the light buffer's scale).

## Console run hw17 (2026-11-11) and hw18: the overexposure is the 7e3 picture; the noise reproduced on PC
- hw17 "[noise]": windows at ~30 fps (GPU ~30 ms a frame) 0 % noisy, windows at 12-18 fps (GPU 66-86 ms, the fire
  scene) 25-58 %. No A/B target (14, 39, 71, 73, 74) removes it. A noisy frame: the whole scene behind a purple /
  yellow / teal herringbone, the fire and smoke right over it, now and then the scene black.
- **Overexposure (PC and console): the composite decodes 7e3 bits.** FC4 draws its HDR picture into a 7e3 target
  (D3DFMT 1A2201BF, 2_10_10_10_FLOAT_EDRAM) and resolves it through a second surface over the same EDRAM with the fixed
  format 1A2001B6 (2_10_10_10_AS_16_16_16_16), no exponent bias, into the texture the composite samples with exponent
  adjust +3 (t1 of ps_97f6587d89ad217a). The console's resolve reads the EDRAM's 7e3 bits as 10-bit unorm, so the
  texture holds each channel's 7e3 code; the composite takes floor(8 x t) as the exponent and frac as the mantissa and
  rebuilds the value with exp2 (then bloom, the particle buffer t3, a filmic curve, sqrt, a 3D LUT). Renut's float
  target copied the values, which the decode blew up exponentially: the white, washed-out picture, worst on bright near
  objects. New banjo_renut_resolve_7e3_bits (true): a target last written through a 7e3 view (HostSurface::
  written_format 63) resolved through a fixed 2_10_10_10 view into a 2_10_10_10 texture is copied as the 7e3 codes /
  1023 (resolve_copy_ps param0 7, Xenia's float-to-7e3 rounding). PC run pcbits1: normal exposure and colour (the phone
  scene, grass, rock, sky). The first resolve of the pair (the 7e3 view, bias -5, exp adjust +2) lands in the same page
  and is overwritten, as on the console.
- The light buffer (t3 of the lighting pass) is FC4's GI: ps_c1155dbb6bd3186c samples six 16_16 probe maps at the
  pixel's world XY (scale / bias in the shader), blends to a constant ambient with distance and writes sqrt; cleared to
  1 where the sky is (depth beyond c252.z). The lighting squares it, times c92.x, as the ambient of the diffuse and the
  reflection. Its view (L3) and the sun's 2304x768 three-cascade atlas (L2) look right.
- **Noise reproduced on PC:** run pcsmaa1 (banjo_renut_diag_frame_sleep_ms 50, so FC4 drops its resolution) has the
  console's frames in the fire scene: 143 of 2,828 frames noisy. (SMAA, Switch-only in the defaults, is not involved:
  "0 frames", FC4's composite is not in its list.) New: "[noise] frame N noisy" per frame, to match with the trace.
- **Noise cause: surface headers read a frame late.** pcnz1 (the same, trace every 2 s): noisy frames often every
  other frame (1721, 1723, ... 1737). Traced noisy frame 2287: the second HDR resolve's source was AD311B30, "view of
  AD314740 (info 00000000 format 1A2001B6)", a separate host target (host format 20) with other contents; in clean
  frames the same resolve's surfaces (AD3107E0, AD311B00, ... a new one each frame) join the 7e3 float target (view of
  B2F0AFE0, info 14000500), or never reach Renut. At a lowered resolution FC4 makes D3DSurface objects for its
  resolves every frame through its own D3D code (CreateSurface and Destroy are not hooked in FC4) and frees them; the
  console's GPU never reads a surface header (D3D writes RB_SURFACE_INFO / RB_COLOR_INFO at the bind), but Renut's
  render thread read them in guest memory when it replayed the draws and resolves, a frame or two behind the game: by
  then the memory was zeros (pitch 0: another target) or another surface's. Slow frames (the console's fire scene, a
  PC with banjo_renut_diag_frame_sleep_ms) put the render thread further behind and FC4 at the lower resolution.
  A first try copied the header at the SetRenderTarget / SetDepthStencilSurface hooks: no effect (pcsnap1: 33
  noisy frames), as d3d/hooks/state.cpp is not built for FC4 (its own D3D setters write the device); removed. pcsnap3
  logged the resolves of fixed 2_10_10_10 views: the bad ones had headers "info 00000000 colour info 00000000" or
  ASCII ("74656E73", "6974795F": the memory reused for strings), while the device's register copies at the resolve
  were right every time (surface info 14000500, colour info 00020000: pitch 1280, EDRAM base 0, the 7e3 target's).
  **Fix: banjo_renut_surface_registers (true).** D3D's SetRenderTarget / SetSurfaceInfo / SetDepthStencilSurface
  copy RB_SURFACE_INFO and RB_COLOR_INFO / RB_DEPTH_INFO into the device (m_DestinationPacket), which each draw's and
  resolve's device snapshot carries. GatherTargets and the resolves look up a slot's surface through
  GetHostSurfaceRegsLocked: a header that contradicts those registers (no pitch, another EDRAM base, RT0's pitch
  differing, a depth format in a colour slot) is placed by the registers instead (size kept within the pitch,
  format from the colour info when the header's does not match). pcregs1 (slowed as pcsmaa1): 0 of 2,831 frames
  noisy, the fire scene clean.
  At normal speed (pcfinal2: 0 of 4,799 noisy) the override also catches FC4 rewriting a surface object in place
  after the bind (header 8_8_8_8 at EDRAM 0x540, registers 2_10_10_10 at 0): the registers are what the console used.
- Also in hw18: GrowDepthForColorLocked ignores colour sizes beyond 1280x736 or 9/4 of the depth (the garbage-header
  sizes such as 1x2049 / 4257x704 had grown a depth target to 1280x1543); "[noise] frame N noisy" per frame.
- The minimap's background is black on PC only; the user reports the console's minimap fine.
- Switch hw18 NRO (D:\switch\fc4-nx\fc4-nx.nro, hw17 kept as fc4-nx.hw17.nro.bak; ELF out/switch_runs/renut_hw18.elf):
  banjo_renut_resolve_7e3_bits, banjo_renut_surface_registers, the growth limit; in-run A/B off
  (banjo_renut_ab_targets ""), the noise counter on. hw17's 13 clips are in out/switch_runs/hw17/album (deleted from SD).

## Console run hw18 (2026-11-11) and hw19: depth tiles, Zcull, 540p
- hw18 (out/switch_runs/hw18: 12 clips, 9 screenshots, logs, rex_profile.log): noise 2 of ~7,000 frames. Gameplay
  12-17 fps, GPU 60-80 ms a frame (light scenes 30 fps at 22-26 ms), render thread 20-55 ms at 600-1,100 draws a frame.
  The user's list: smoke through objects, shadows blocky at first when turning, lines in the sky at the wake-up,
  boxed leaves, a blocky wound decal, black blocks in the sky (melee and turning), the phone's screen slightly off.
- **Depth tile halves (PC and console):** the wake-up shot reproduces on PC (banjo_renut_diag_frame_sleep_ms 50,
  pcsky1 59 s): the sky behind the trees in vertical strips 40 guest pixels wide, staircases at the rock's edge. In
  the EDRAM a depth tile (80x16 samples) holds its 40-sample halves the other way round from a colour tile; FC4's
  depth restores (pass-through quads of words through an 8_8_8_8 view, then the depth bound at that base) write the
  words pre-swapped for the console's depth view, and Renut's colour-to-depth transfer copied them pixel for pixel:
  the restored depth (full and half resolution) was off by half a tile wherever the depth changes, which the sky,
  the light volumes and GI, the particles (GEQUAL on the half-res depth) and decals all test. New
  banjo_renut_color_to_depth_swap (true): the transfer reads each pixel's word from the other half of its tile
  (40 guest pixels in host pixels; single-sampled 32-bit views). pcsky2 / pcsky3: the sky clean; pcswap1 normal.
- Zcull off on the Switch (banjo_deko3d_zcull false): tile-sized wrong culling is a known deko3d hazard here (shader-
  written depth, reversed Z on the half-res depth, one depth image under several framebuffers). plume's
  Deko3DInvalidateZcull now drops it after Renut's colour-to-depth draw and after game draws whose pixel shader writes
  depth (only with Zcull on).
- Frame rate: the 3D image at 960x540 handheld / 1152x648 docked with the HUD at 720p (banjo_renut_render_height_*,
  the composite ps_97f6587d89ad217a as banjo_renut_smaa_after_ps, SMAA off); PC run pcscale1 (renut_resolution 480p,
  2/3 scale): FC4's passes right, no noise. msaa_level 2 (the half-res 4x target). The SD's katamari.toml: those two,
  switch_profile_stacks and banjo_deko3d_bind_trace off (the 1 kHz stack sampling cost CPU); its old copy in
  out/switch_runs/hw18/katamari.sd-before-hw19.toml. Noise probe and readback stats off. renut_gpu_profile 30: the
  next log has "GPU profile:" by pass.
- hw18's render thread (rex_profile.log, gameplay): memmove 15 %, ConvertVertices 9 %, FastDrawLocked 7 %,
  DropReplacedRanges 5 %, PmullHash 4 %, free 4 %, PushFloatConstants 3 %, the noise probe 2 %. PC GPU profile
  (pcprof1, 5.9 ms a frame): shadow cascades 15 % (305 depth draws into three 768x768 views), resolves 9 %, the
  G-buffer's terrain / foliage 8 %.
- Switch hw19 NRO (hw18 kept as fc4-nx.hw18.nro.bak; ELF out/switch_runs/renut_hw19.elf). hw18's album deleted from SD.

## Console run hw19 (2026-11-12) and hw20: the smoke is the stencil-only restore; 540p reverted
- hw19 (out/switch_runs/hw19/album: 12 clips, 4 screenshots, deleted from SD): the sky at the wake-up right (the depth
  tile swap stays); new black flashes, the scene drawn in a corner and a blown-out picture at times. The 540p / 648p
  3D image (banjo_renut_render_height_*, with ps_97f6587d89ad217a as the composite marker) is deko3d-only and never ran
  on PC; FC4 has three composites (97F6587D89AD217A, 4028C59B1F01C10D, C93EFBA9789F3658), so the scaled path switched
  on and off between frames. hw20: 720 / 720 and banjo_renut_smaa_after_ps "" again (defaults, the player's toml
  template and the SD's katamari.toml).
- **Smoke through objects (PC and console):** FC4's half-resolution depth B2F0AE00 (640x352, EDRAM 0x750) gets its
  depth from ps_0c610e898c7ca69a (SV_Depth, a downsample of the full depth), then its stencil marks from
  ps_73757ece81680f5e through an 8_8_8_8 view at the same base with only R enabled (RB_COLOR_MASK 1: the stencil byte
  of the D24S8 word). On the console that leaves the depth bytes as they were. Renut's colour-to-depth transfer took
  the colour target's whole words, its never-written G / B / A bytes over the downsampled depth: the half-resolution
  particles (GEQUAL on it: smoke, steam, fire) drew through everything. New banjo_renut_color_to_depth_mask (true):
  HostSurface::written_channels (the colour write masks since the last transfer, 0xF for clears) picks the passes: R
  alone, only the stencil bits; G / B / A, the depth. PC A/B pcmask0 / pcmask1 (fire scene, 110-125 s): the steam plume
  behind the trees drawn over them without, hidden with; the transfer log shows "channels 1" for the half-res depths
  and "channels F" for the full depth restores.
- The pasted Vulkan list (GTA IV on Xenia): stencil export would make the eight stencil-bit passes one, but
  Renut's deko3d path has no shader stencil export (hence the passes); depth clip is on as FC4 sets it (PA_CL_CLIP_CNTL
  0x00080000); border colours are the console's three; fragment shader interlock is for an ROV-style EDRAM, not
  Renut's host targets.
- Switch hw20 NRO (hw19 kept as fc4-nx.hw19.nro.bak; ELF out/switch_runs/renut_hw20.elf).

## Console run hw20 (2026-11-12) and hw21: white-outs, boxes
- hw20 (out/switch_runs/hw20: 10 clips, 4 screenshots, fc4.log; album deleted from SD): smoke fixed, no black flashes
  (scratch dark.py), phone and healing better. The picture blows out to white from 00:10:30 and stays so (blue-white
  rock, yellow leaves); hw18 / hw19 clips have short white stretches too. Boxed fire light on leaves and black blocks in
  the sky, both worse while turning; the user's hw19 image has the leaves too.
- **msaa_level 2 broke the half-resolution HDR copy.** FC4 makes it by resolving a 640x352 4x view nothing draws over
  the 1280x704 1x HDR target (DownsampleResolveCopy, the 2x2 box). DownsampleSourceLocked asked for a host target of 4
  samples; msaa_level 2 (hw19 / hw20) made it 2, the box path was skipped and the resolve read the empty 2x target.
  Now the view's own MSAA from its TargetKey (bits 26-27 = 2, 4x). PC pcmsaa2b: "resolve of a 4x view nothing drew"
  again with msaa_level 2. msaa_level back to 4 (template and the SD's katamari.toml; its old copy in
  out/switch_runs/hw20/katamari.sd-before-hw21.toml): FC4 never draws a 4x target, so 2 saved nothing.
- PC reproduces a white-out with banjo_renut_diag_frame_sleep_ms 50 (FC4's dynamic resolution), but not every run
  (pcslow1-3 white from the wake-up; pcslow4-6 and the A/Bs not). In a white traced frame the exposure constant c48.x
  (3.1-3.3, = E, 1/E, 8E, 1/8E) and the composite's bloom weight c65.x match the normal run; the composite is
  ps_4028c59b1f01c10d (no half-res particle buffer) instead of ps_97f6587d89ad217a, and decodes the 7e3 bits the same.
  The HDR picture is resolved twice into one page each frame (view 63 with bias 2^-5, then view 54 as bits: the
  [trace] "bits_7e3" line); both reach the same page-keyed destination in order. Ruled out by A/B (each off):
  clear_repeat, resolve_skip, resolve_extents (off leaves the lowered resolution's strip black), grow_tested_depth,
  color_to_depth_swap / _mask. The 80x44 16_16_FLOAT grid the CPU reads back is per-tile depth (reversed Z, near 1),
  not luminance.
- **Boxes:** plume never calls dkCmdBufResolveDepthValues, and depth targets have hardware compression
  (banjo_deko3d_depth_compression) while FC4 samples depth everywhere (lights, decals, sky, particles, fog). hw21 test:
  depth compression off (Zcull off in hw19 left the boxes). PC (no compression) has no leaf boxes in the fire scene.
- hw21 also traces a frame every 30 s (banjo_renut_diag_resolve_trace) for the white-outs' constants and resolves.
- Switch hw21 NRO (hw20 kept as fc4-nx.hw20.nro.bak; ELF out/switch_runs/renut_hw21.elf).

## Console run hw21 (2026-11-12) and hw22: the white picture found; the tile grid; respawn memory
- hw21 (out/switch_runs/hw21: 10 clips, 4 screenshots, fc4.log + fc4.1.log; album deleted from SD): white from the
  spawn on, black blocks in the sky, and after a respawn 1-2 fps and a black screen.
- **The white picture (console and PC):** the traces (hw21's every 30 s) have the exposure (c48.x 3.3) and bloom
  weight right, but from 01:25:05 the HDR target B2E6AFE0 was a 1280x1058 R16G16B16A16_UNORM host surface ("host 11"),
  not the 1280x704 float one: the scene drew into a target clamped at 1, the 7e3 bits path was off (bits_7e3 false,
  clamp 0) and the composite decoded clamped values as 7e3. PC: the white slowed runs (pcslow3) resolved their picture
  from "1280x1729 fmt 11", the clean ones from "1280x704 fmt 10". FC4 reuses the surface object for another surface at
  the same EDRAM base and pitch (its RB_COLOR_INFO format 8_8_8_8 while its D3DFORMAT still reads 7e3, and another
  size); the host format follows the header's colour-info format (SurfaceColorFormat). Fixes:
  banjo_renut_surface_registers_format (a colour header whose D3DFORMAT or implied host format differs from the
  registers' is stale: the registers place it, at the target's own size), and the surface memo checks ColorInfo too.
  pcgridp: every HDR resolve from 1280x704 host 10, bits on.
- **Black blocks in the sky / boxed lights when turning (console and PC):** the blocks are 16x16 tiles: FC4's 80x44
  16_16_FLOAT grid read back by the CPU. sub_838B6B48 (decompiled from the recompiled PPC) unpacks the two halves per
  tile, keeps their signs as flags, stores their absolute values and marks a tile uniform when both are 0 or both a
  constant: per-tile decisions. Renut gave it a grid three frames old, and under the dynamic resolution the last grid
  of the same height (often seconds old). PC with frame_sleep 50 and the sticks wandering from 70 s reproduces the
  blocks; widening each tile's range (tried, pcgrid8) made them far worse (161 flat black tiles against 12: the widening
  also zeroed the sign flags). banjo_renut_readback_previous_frame: the grid's resolve waits for the GPU to finish the
  frame before (0.01-0.12 ms on PC) and the CPU gets that frame's grid; and the newest grid of the width is used even
  when the size has an older one. pcgridr against pcgrid0 (same camera path): the blocks at 110 / 112 s and the black
  leaves at 128-134 s gone, one patch left at 116 s (the slowed PC runs at 6-8 fps: a frame is 150 ms of turning).
- **Respawn:** the GPU region at its 1,024 MB cap, the upload rings' 16 MB buffers failed 17,700 times (hw20: 1,636)
  and the render thread took 790 ms a frame. deko3d's memory-pressure callback now also requests the texture relief
  (textures nothing drew with for a second, rebuilt from guest memory when bound). The 1280x1058 junk targets (21 draws
  a frame) are gone with the format fix.
- Depth compression on again (hw21's test: not the blocks; colour to depth 10 ms instead of 6). Trace every 60 s.
- Switch hw22 NRO (hw21 kept as fc4-nx.hw21.nro.bak; ELF out/switch_runs/renut_hw22.elf).

## Console run hw22 (2026-11-12) and hw23: the grid's meaning, 540p working, frame rate
- hw22 (out/switch_runs/hw22: 16 clips, 9 screenshots, fc4.log; album deleted from SD): the picture right; some
  black blocks in the sky left; swimmable water dark at the surface (underwater fine). 10-12 fps: the previous-frame
  grid wait took 51-55 ms a frame on the console (0.01-0.12 ms on PC). GPU profile (84 ms a frame): 1280x704
  colour+depth 45 ms (365 draws: G-buffer and lighting), resolves 7.4, colour to depth 7.1, shadow maps 6.0, 1280x720
  colour 5.8. The game thread waits on it (73-84 ms Swap to Swap).
- **The tile grid's meaning (grid dumps, banjo_renut_diag_grid_dump, PC run pcdump):** per tile the first half is the
  nearest view depth (its sign a rare flag) and the second the farthest, larger farther (sky tiles brightest in both;
  the second up to 9.2). Loading screens: every tile 1 / 0. No tile is ever "uniform" in gameplay. hw22's first
  widening (pcgrid8) had the halves the other way round: it narrowed every range and dropped the flags, hence the black.
  banjo_renut_readback_grid_widen (3): the nearest the least of the tiles within 3 and the previous grid (own sign
  kept), the farthest the most. banjo_renut_readback_previous_frame no longer waits: the frame before's grid when its
  fence has passed (Video::PreviousFrameDoneLocked), else the newest finished. PC with the old 3-frame-late grid
  (slowed, same camera path): pcwiden0 11 flat black tile-percent against pcwiden3 2; the blocks at 112 / 116 s gone.
- **540p working:** banjo_renut_smaa_after_ps lists all three composites, so gameplay frames stay scaled. The colour-
  to-depth half-tile swap was rounded at fractional scales (40 guest pixels = 26.67 host at 2/3): streaks at every
  depth edge; now computed in guest pixels (exact at 3/4 and 9/10, where a tile is 60 / 72 host pixels; at the PC
  test's 2/3 a few isolated pixels remain). banjo_renut_diag_pc_internal_scale: the Switch's gameplay / menu scaling
  at 2/3 on PC (pcscale2-4: about 300 composites scaled per 10 s, none at 1x). hw23: 540 handheld / 648 docked
  (defaults, template, the SD's katamari.toml; its old copy in out/switch_runs/hw22/katamari.sd-before-hw23.toml).
- Stencil restore: every bit is tested (rd=FF EQUAL 1 / 2, NOTEQUAL 0; values 0x84, 0x40, 0x08, 0x02, 0x01), so the
  eight passes stay.
- Settings in the executable (deeper work for frame rate): Dunia registers LodScale, RealTreesLodScale,
  TerrainLodScale, ShadowQuality, VegetationQuality, WaterQuality, EnableDynamicResolution, MinimumDynamicResolution
  and more by name and ID (sub_827C3560: name, id 0x0B13 for ShadowQuality, sub_824AF850); their values come from the
  profile data. FC4's own dynamic resolution rarely goes below 1280x704 at 13 fps: its GPU-time measure likely sees
  Renut's early fences.
- Water dark at the surface: not yet found (hw22's traced frame at 02:25:51: the frame-unique shaders are decals and
  G-buffer materials).
- Switch hw23 NRO (hw22 kept as fc4-nx.hw22.nro.bak; ELF out/switch_runs/renut_hw23.elf). Trace off.

## Console run hw23 (2026-11-12) and hw24: the black frames, FSR
- The user: hw23 good apart from the water; new black flashes (frames with the opaque scene unlit, sky and particles
  drawn, the first-person weapon gone). Album (9 files) in out/switch_runs/hw23/album, deleted from the SD.
- **Black frames found:** FC4's stencil-marking draw (VS 793395BDBC0250CA, no pixel shader, RB_DEPTHCONTROL 00700203:
  stencil only, Z NEVER) into the half-resolution depth binds a colour surface whose header reads size 0 (1x1) with
  pitch 640 (info 0A000280, format 18280186). SurfaceRenderScale took it as a post-processing buffer (<= 320x180: 1x);
  the resolves grew it to 640x352 at 1x beside the 0.75x depth, so the stencil marks landed at the wrong scale and the
  lighting that tests them left the frame black. PC at 2/3 slowed (pcscale3): both black captures (91 s, 124 s) within
  80 ms after that draw's "smaller depth" warning. banjo_renut_scale_by_pitch (graphics_options.cpp, on): the size rule
  takes max(width, RB_SURFACE_INFO pitch). A/B (pcpitch_false / pcpitch_true): 8 mixed-scale draws against 0, no black
  gameplay captures with it. The warning now prints the colour header (size, info, format).
- hw23's 1x stretches at 03:22:02-03:22:17 ("composites drawn at the display's resolution") are a loading screen
  (KYRAT; the album clip 03:22:31 shows it), as they should be: no scale toggling in gameplay.
- **FSR:** banjo_renut_upscale_filter 2 (Switch default now): ui_upscale_easu_ps.hlsl (edge-adaptive 12-texel
  Lanczos-2 approximation, clamped to the 4 nearest texels) into a texture at the display's size, then
  ui_upscale_rcas_ps.hlsl (contrast-adaptive sharpening, banjo_renut_fsr_sharpness 0.25 stops) into the UI target.
  Renut's own code after AMD FidelityFX FSR 1.0's published algorithm (MIT); nothing downloaded. PC at 2/3 (pcfsr_2):
  clean edges, no ringing; the texture is made again only when the UI target's size changes (4 times a run). GPU cost
  on the console not measured yet ("UI upscale" profile label covers both passes).
- Not done: the dark water surface (the traced hw22 frame shows the forward pass but not which draw is the water; the
  console saves are at the start area, so PC cannot reach water yet); frame rate work (Dunia settings, FC4's dynamic
  resolution).
- Switch hw24 NRO (hw23 kept as fc4-nx.hw23.nro.bak; ELF out/switch_runs/renut_hw24.elf). Trace off.

## Console run hw24 (2026-11-12) and hw25: the GPU budget, a cheaper FSR
- The user: hw24 "looks a lot better"; next frame rate without losing quality, FSR / Switch optimisations, then the
  dark water. Album (10 clips, no water in them) in out/switch_runs/hw24/album, deleted from the SD; fc4.log there.
- The console is GPU-bound: 15-22 fps with the GPU 48-67 ms a frame; the user's overlay shows the GPU at 768 MHz and
  96-97 % busy (no clock headroom). A 56 ms frame (05:01:20): 960x528 scene 33.4 ms (480 draws), 768x768 shadow maps
  6.8, resolves 5.5, UI upscale 4.3 (hw23's bilinear 0.38), 1280x720 draws after the composite 4.0 (FC4's post passes
  ps_d51046c5fc985fd5 and ps_00c341c5f2d43e8e run at the display's size, after the upscale), colour to depth 3.2,
  480x264 2.1, 320x176 1.9, depth resolves 1.5.
- **FSR in one pass:** banjo_renut_upscale_filter 2 is now ui_upscale_easu_lite_ps.hlsl: four GatherGreen fetches give
  the 4x4 block's green; EASU's direction / length analysis and Lanczos-2 weights over its 12 inner texels give an
  edge-adaptive green, whose difference from one bilinear sample is added to all channels (gain 1 + 0.5 * 2^-0.25,
  clamped to the four nearest texels' range: the sharpening RCAS gave). 5 fetches, no intermediate texture, against
  17 fetches and a display-size write and read. hw24's two passes are filter 3. Offline (numpy ports, 2/3 box
  downscale of PC captures): one-pass within 0.1 dB of two-pass EASU (32.25 / 32.34, 34.86 / 34.94, 40.07 / 40.07;
  bilinear 31.63 / 34.36 / 40.01). PC (pclite1): clean edges, no artifacts. Console cost not measured yet.
- banjo_renut_diag_gpu_shaders on in the Switch defaults (1 frame in 8 timed per pixel shader) to split the 33 ms
  scene pass for the next optimisations.
- Looked at, not done: colour to depth's stencil bits cannot be skipped by the stencil state seen (FC4 also writes its
  half-resolution marks through an 8_8_8_8 view's R channel); upscaling after FC4's post passes (they would run at
  0.75x) waits for their measured cost; render targets are already hardware-compressed on deko3d.
- Water: the swimmable pool is near the start (hw22's clips 02:24-02:26: a rocky pool, its surface near black,
  underwater fine). PC scripted walk (pcwalk1): the intro holds the player until ~120 s, a tutorial popup ("Stealth
  fundamentals") stops it at ~140 s; the pool not reached yet. The user will test water changes by hand.
- Switch hw25 NRO (hw24 kept as fc4-nx.hw24.nro.bak; ELF out/switch_runs/renut_hw25.elf).

## Rebase onto renut_nx_ultimate_base (2026-11-12, hw26)
The user: "Fully rebase off this ultimate base, graft any unique features of your native renderer onto this base, do
codegen again, make machine copies again ... follow this guide (docs/hand-and-machine-optimising-guide.md) ... keep all
the default settings on the base on as they are tuned for accuracy and performance."
- **Merge.** Three-way merge of renut_nx_ultimate_base 36ebffda (ports 1-117) into fc4-nx, ancestor b89e2db0 (the
  katamari-nx import); the base's tree as a commit over that import (`base-on-import`). The base's code wherever both
  changed a file; FC4's game layer (renut_config.toml, the manifest, hooks, funcs, overrides, renut_app.h, the hot lists)
  and its renderer features grafted on: colour-to-depth (edram_transfer.cpp), register-placed surfaces, resolve by base
  page, the 7e3-bits and fixed-point clamp resolves (resolve_copy_ps param0 / param1), the 4x box downsample, the
  tile-grid readback, FSR (filters 2 and 3), banjo_renut_scale_by_pitch, xbox_core_spread, the GPU region cap, discard
  clears, the bind trace, the Zcull invalidate, FC4's A/B keys (now 230-233).
- **Where both cover one thing:**
  - texture exponent: the base's (port 25: bits 20-25 of the texture word, applied in shader_common.h's fetch helpers)
    plus FC4's resolve exponent bias (HostTexture::resolve_exp_bias) added to it; a bias the base's own grid / biased
    copies applied is reset so it is not applied twice. FC4's XenosRecomp multiply (renutExpScale) is gone: the merge
    had left its opening bracket (5,127 pixel shaders failed DXC), removed.
  - reversed depth range on D3D12: the base's sasrt_renut_reverse_depth_remap replaces FC4's banjo_renut_d3d12_depth_flip.
  - EDRAM depth from colour: the base's sasrt_renut_depth_restore stays on, but not where FC4's colour-to-depth
    transfer is due (it decodes the tile layout: half-tile swap, stencil bits, 20e4), and a transfer marks the colour
    write restored (restored_from_seq).
  - depth smaller than colour: the base's rr6_depth_covers_colour (its key on) defers to FC4's
    banjo_renut_grow_tested_depth while that is on. rr6 grew FC4's half-resolution depth (640x352) to 1280x704 whenever
    a full-size colour target was bound over it, tested or not, and the rebuilt target lost what it held: on PC the 3D
    image was white or black under the HUD with a strip at the top right (run ug3); with it off (ab_rr6) and with the
    deferral (ug4) the start of the game is right. Both growths keep FC4's bounds (DepthGrowWithinBounds: 1280x736 at
    most, 2.25x a side).
  - memory: the base's governor (Deko3DRegionGiveBack, Deko3DReleaseEmptyImageChunks) with FC4's region cap.
- **Switch defaults** (app/katamari_switch_defaults.toml): the base's tuned values on again where FC4 had turned them
  off: banjo_deko3d_zcull (hw18), banjo_deko3d_barrier_merge (hw17), banjo_deko3d_depth_handover (hw10; BindTargets
  draws the hand-over's resolve before a colour-to-depth transfer), banjo_renut_smaa, banjo_renut_diag_gpu_shaders off.
  If the hw16-hw18 symptoms come back (noise frames, tile blocks in the sky, boxed leaves), those are the switches.
  renut_post_process_precision Game (the base's toml; PC run ug5: no white grass or rock now, hw14's case is covered).
  FC4 keeps, each for a recorded reason: textures_reserve_mb 768 and stream_cache_mb 64 (New Game's heap),
  switch_guest_stack_mb 4 (replaces guest_thread_host_stack_kb), display_height_docked 720 (1080 ran out of heap),
  sa2_renut_core_layout false (xbox_core_spread), renut_gpu_profile 30.
- **720p internal again** (the user, 2026-11-12: "it was never my intention to lose quality i wanted everything at 720p
  running optimized and smooth at stable 30 fps"): banjo_renut_render_height_handheld / _docked 720 (the 1x path: no
  scaled composite, no upscale pass). FSR (filters 2 / 3) stays as an option.
- **Codegen again** with the base's SDK (rexglue 0.10.0, 1,552 s; 949 files), then tools/post_codegen.py (the base's
  passes; the PC build runs both itself on a new build folder, ~50 min). FFmpeg's config headers restored (the merge
  took the base's deletion); the PC build needs XenosRecomp's DXC binaries (thirdparty/dxc-bin bin/ and lib/, ignored
  by git, copied from the main checkout).
- **Machine copies** (the guide, section 2): tools/switch_hot_bulk.py over the console stack profiles of hw8-hw18
  (rex_profile.log with each run's renut_hwN.elf), --min-samples 1 --min-instructions 0 (every function the profiles
  saw running as generated code; the small-function cut is for hooked builds, the Switch ships them in place): 8,447
  functions; tiny leaves (240), REX_QUERY_TIMEBASE (82), app-mentioned (32), setjmp / longjmp and MMIO forms left out.
  Guard on PC (the PC build is the hooked form with guard forms): dense run ug1 (banjo_hot_guard_calls 4000, period 64,
  200 s, title and menu): 3,946 copies reached, 3.74 million calls compared, 4 differed once (other threads), 6 real
  differences, each in a volatile register after the return (r4-r6): 83F5B788, 828A0588, 827C4A00, 82741660,
  827B1D68, 827AF650, removed from the list (8,441 copies, 12 shards). The dense guard itself stalled the game at
  ~50 s (both forms of every call; audio went on); with the guard off (ug2-ug5) 30 fps to the end. The 4,495 copies no
  run reached are not verified by the guard (the guide's warning about cold code): the next guard run should reach
  gameplay (the start's tutorial, the first outpost).
- **Switch build**: copies in place, guard forms off (the base's defaults), LTO on (-DBANJO_SWITCH_LTO=ON). No PGO yet:
  the base's PGO cycle needs an instrumented console run (-DBANJO_PGO=generate, then tools/pgo_merge.py <streams>
  pgo-inplace, then tools/build_switch_release.bat). 8 parallel jobs ran cc1plus out of memory on the 700-copy
  shards (64 GB with the PC build alongside); 3 jobs worked.
- **Shaders again**: the base's XenosRecomp (with FC4's Fog / PointSize rows) over all 6,523 containers: every one
  translates, compiles to SPIR-V, GLSL and uam. The base's GLSL optimiser (tools/deko3d_glsl_opt.py, its default
  passes, --check: 0 failed) -> out/deko3d_pkg/deko3d_glsl.bin (9.2 MB, the one installed); the unoptimised package is
  out/deko3d_pkg_exp/deko3d_glsl.bin (fallback). DKSH cache: tools/deko3d_variant_cache.py over the PC runs' pipeline
  lists (this tree's and hw25's), --generic, the optimised GLSL: 9,908 variants, 39 MB, 0 failed.
- **hw26 on the SD** (2026-11-12): fc4-nx.nro 95 MB (hw25: 35 MB; the in-place copies), deko3d_glsl.bin (optimised),
  deko3d_shaders.bin (12,981 variants: the PC lists and the console's hw25 pipeline_list.bin); hw25's three as
  *.hw25.*.bak. The SD's katamari.toml (player options) had 540 / 648 and overrode the built-in heights: now 720 / 720
  (katamari.hw25.toml.bak). logs/rex/stacks_profile.flag made, so hw26 writes console stack samples (the guide's
  section 1, for the next copy list and the hand-native gate). ELF with symbols: out/switch_runs/renut_hw26.elf (main
  checkout). PC (same tree): 30 fps steady through the menus and the start of the game at 720p.
- **To watch on hw26:** the heap at New Game (60 MB more code); the hw16-hw18 symptoms with Zcull / barrier merge on
  (noise frames, sky blocks, boxed leaves); frame rate against hw25 (GPU profile every 30 s in the log).
- **Next (the guide's order):** PGO + LTO (an instrumented build, -DBANJO_PGO=generate, played on the console; then
  tools/pgo_merge.py and tools/build_switch_release.bat); copies from hw26's stack samples (switch_hot_bulk.py --merge);
  a guard run on PC that reaches gameplay; hand natives last, through the gate.
- **hw26 on the console: crashed at start** (four launches, ~2 s after the render thread, where the game reads
  engine\shaders\obj\index.*): two std::bad_alloc (std::terminate under FC4 guest code: sub_838F6B20 -> ... ->
  sub_833E2938), two memory faults at one instruction in sub_82859058 (ldr s29, [x20, x16] with x16 a host code
  address, image+0x7063d28, not a guest address). The heap had 2.6 GB free. Ryubing runs the same NRO past that point
  (title at 30 fps, emu26b) until its JIT cache limit at 118 s, so the code itself runs; Ryubing had no
  stacks_profile.flag. The flag (hw26's only console-side addition; the stack sampler pauses and resumes every guest
  thread each 1 ms, rex_profile.log said "Stack sampling: active") is removed for the retry (hw26b, the same code
  with the NRO icon: the worktree lacked tools/switch/icon/fc4_icon.jpg, ignored by git).
  - Also new in hw26: 156 MB of code (hw25: 103 MB), past the 128 MB reach of an AArch64 branch: 1,117 linker veneers
    (hw25: 0), which use x16 / x17. If hw26b still crashes, the next build keeps the copies under that size (top ~2,000
    by samples: 92.5 % of the generated code's samples, ~9 MB of copies, which LTO's inlining roughly doubles).
- **hw26b crashed the same way** (without the stack sampler: not the cause). **Found:** at the fault x16 held the
  address of __libnx_exception_entry. libnx's crt0 enters the SDK's exception handler with `b __libnx_exception_entry`
  while the interrupted code's x9-x29 are live (the kernel restores only x0-x8, lr, sp, pc). With 149 MB of code that
  target (image+0x9063d28) is out of a branch's 128 MB reach, so the linker routed it through a veneer
  (`b ____libnx_exception_entry_veneer` at crt0+0x8c), which loads the target into x16. Every exception, the trap
  of every emulated access's resume (RexResumeTrap) included, came back with x16 overwritten. Ryubing never showed it
  (it does not deliver those exceptions the same way). hw25 had 103 MB of code and no veneers.
- **Fix (hw26c):** exception_handler_switch.cpp puts the entry in .text.unlikely, the first section after crt0 in
  libnx's switch.ld (52 KB of cold code here; .crt0 itself put the SDK's object before libnx.a's switch_crt0.o, at
  offset 0 where an NRO starts), and returns to the kernel with `svc 0x28` instead of `bl svcReturnFromException`
  (a veneer there would clobber x16 too). sdk/cmake/rexglue_switch_entry_check.cmake runs after every Switch link and
  fails it if the entry needs a veneer or comes before _start (tested: fails on hw26's ELF and on the .crt0 try,
  passes hw25's). hw26c: the entry 46 KB after _start, a direct branch. Ryubing boots it past the old crash point
  (emu26c). On the SD: fc4-nx.nro (hw26c); the ELF is out/switch_runs/renut_hw26c.elf.

## Console run hw26c (2026-11-12) and hw27
- The user: hw26c starts; a few graphical issues at the start, "the rocks appear weird", and it crashed later. No
  captures. Logs in out/switch_runs/hw26c (fc4.log from 19:57; the session alone in s26c.log). The log stops at
  20:00:54 mid-gameplay with nothing after it, and rex_crash.log is hw26b's: no CPU exception reached the handler (a
  GPU fault or the system ending the process; the heap was nearly full).
- Frame rate: menus 25-28 fps, gameplay 10-13 fps (hw25 at 960x528: 15-17). GPU 80-95 ms a frame at 1280x704
  (renut_gpu_profile): main pass 38 ms (359 draws), the 1280x720 composites 9 ms (4 draws), resolves 8, colour to
  depth 7 (flat in every line: a fixed cost, the depth pass plus eight stencil-bit passes per transfer), the 4x half-res
  target 4 (msaa_level 4: the SD's katamari.toml, as in hw25), shadow map 4, depth resolves 2, SMAA 3. hw25's per-shader
  profile: ps_1CBF5202693861BA 16 ms of 30 in the main pass (117 draws; 26 KB of GLSL, 5 fetches).
- Memory: heap 2,969 MB (hw25 3,028: 60 MB more code), ~200 MB of it never handed out; the GPU region 1,024 MB with
  ~120 MB free in 41 ranges; 141 render targets 311 MB (hw25 184 MB at 0.75x). The deko3d retire path gave the image
  heap's empty chunks and the target-block cache back whenever sbrk's room was under 256 MB (heapRoomShort), which it
  always was, though those blocks live in the GPU region and giving them back never raised that room: "image heap: 19
  MiB of empty chunks given back" every frame and 7,434 target blocks made again in 4 minutes. Fix (hw27):
  heapRoomShort counts the region's free bytes and the kept target blocks, as the governor does.
- Dropped draws (a vertex shader the renderer does not know, words 00000006 00000001): ~500 in the session, as in
  hw23-hw25 (not new).
- The base moved on (ports 118-129, 93892326; applied as a patch over the scrubbed base, README.md left out): 118 MSAA
  off and SMAA on by default (the SD's msaa_level 4 is the player's), 119 dynamic resolution's step-up rule, 120 the
  XMA kick without the lock (off), 121 whole-program register liveness and stack-store forwarding for the machine
  copies (with a code generation), 122 pgo_merge's guard, 123 one FP flush mode (off), 124 leaf_dead_stores' address-
  taken targets, 125 no user clip for pipelines without clip distances, 127 the EDRAM tricks kept when msaa_level
  lowers samples, 128 SMAA on RGBA16F composites, 129 the deferred depth decompress kept the command list's targets
  (with SMAA on, a framebuffer bound again after it was taken as bound already: draws with no targets).
- fc4_clock_mem_mhz (new, 1600): the memory clock held through sys-clk with the CPU and GPU (hw26c ran at the handheld
  1331.2 MHz while the GPU was at 768): the resolves, the colour-to-depth passes and the composites are bandwidth-bound.
- Port 121 on Far Cry 4: tools/cc_entry_census.py "none" (70,898 pointer-reached functions; the entry rule holds);
  tools/cc_exit_census.py 468 of 61,088 indirect call sites read a register of EXIT_DEAD after the call (Katamari: 6,
  all debug traps), too many to prove value-independent one by one: the code generation of hw27 runs post_codegen.py
  with SASRT_REG_LIVENESS_EXIT_ABI=0 (everything live after an indirect call, as before port 121), the entry rule on.
- The rocks (the user: "too groovy and flat", the cliffs and stone walls too): on PC (ug5, rocknosigns, rocknoint at
  the bell-tower frame, 160 s) the user finds them right. sasrt_renut_texture_signs and _int_format off change nothing
  there; _exp_adjust off whites the picture (FC4's HDR needs the exponent adjust). On deko3d the signs ride in the
  sampler word (bits 13-19), the handle masks them out ((texture & 0xFFFFF) | (sampler & 0xFFF00000)) and the GLSL
  reads them from the shared constants: the same as PC. To check on hw27 with a capture.
- **hw27 on the SD** (2026-11-12): fc4-nx.nro (hw27: the base's ports 118-129, the code generation with port 121
  (exit rule off), 8,441 copies in place, the heap-room fix, fc4_clock_mem_mhz 1600; the crt0 entry check passes,
  46,560 bytes), deko3d_shaders.bin (13,222 variants: the SD's hw26c cache plus the 22 the console's hw26c
  pipeline_list.bin still lacked); deko3d_glsl.bin unchanged; hw26c's NRO as fc4-nx.hw26c.nro.bak. The SD's
  katamari.toml: fc4_clock_mem_mhz 1600 and, for this run, banjo_renut_diag_gpu_shaders and
  banjo_renut_diag_resolve_trace (every 60 s). The ELF is out/switch_runs/renut_hw27.elf.

## Console run hw27 (2026-11-12) and hw28
- The user: "looking better"; it crashed after the stealth-fundamentals tips were closed. Logs in out/switch_runs/hw27
  (the session in s27.log, from 22:17:30); no album captures; rex_crash.log is still hw26b's.
- **The crash: the CPU side out of memory beside a GPU region with room.** The heap: 1,906 MB taken by newlib, 42 MB
  never handed out; the GPU region at its 1,024 MB cap with 344-375 MB free in 37 ranges (largest 48 MB) after the
  loading peak (images 666 MB at 22:18:36, 118 render targets 266 MB; then 27 targets 73 MB). Blocks still held at the
  region's bottom kept it from giving any of that back (1 give-back, 2 MB); the governor read "41 MB free" from 22:19
  on and the log stops at 22:20:22. The guest's commits (650 MB) take their backing from newlib (memalign).
  Fix (hw28): RexGmSetBackingSource (sdk guest_memory_switch): a chunk newlib cannot back takes an aligned range of the
  region's free space (plume Deko3DRegionLend: the highest that fits, never growing the region; returned through
  Deko3DRegionTakeBack). The memory report's region line says how much is lent.
- The memory clock: sys-clk held 1600, and switch_apm.cpp's watchdog (banjo_gpu_boost's) lowered it to 1331.2 three
  times before giving up. hw28: RexSwitchApmAllowRam1600 when fc4_clock_mem_mhz is above 1331, and the watchdog
  leaves a raised memory clock alone then.
- Two "BaseHeap::Alloc failed to find contiguous range" / "PhysicalHeap::Alloc unable to alloc physical memory" during
  the KYRAT load (22:18:40), as in hw25: the guest's own heap; the game went on.
- GPU (720p, banjo_renut_diag_gpu_shaders): 53-72 ms a frame against 68-85 ms frames, the render thread 50 ms. Per
  draw the full-screen passes cost most: ps_56B2C93BB63C7D3C 5.7 ms (0.2 a frame), ps_D51046C5FC985FD5 3.8 ms (the
  1280x720 composite), ps_97F6587D89AD217A 2.3, ps_610E780973987514 1.15 (2.7 a frame, lighting), ps_6C05F76BAD1718C8
  0.9; ps_1CBF5202693861BA 5.9 ms over 84 draws; resolves 5.9, colour to depth 5.4, shadow map 2.2, depth resolves
  1.9, SMAA 2.4. uam: 35-44 registers (85 for 56B2C93B), no scratch: the cost is the translated code's length
  (ps_D51046C5: 11.5 KB of Maxwell code for 9 fetches), no single fault.
- The traced frame (22:19:36): ~55 colour and 5 depth resolves, 24 clears; the G-buffer (three 8_8_8_8 and the depth,
  1280x704) in two predicated tiles (0-864 and 864-1280; BeginTiling), drawn once (banjo_renut_tile_replays) and
  resolved per tile. The colour-to-depth transfers: the full-resolution one (depth and stencil) and the half-resolution
  stencil-only ones.
- banjo_renut_color_to_depth_stencil_bits (hw28, on): a stencil pass only for the bits the game's draws can set
  (REPLACE: reference under the write mask; increments, decrements, invert: the write mask) or test (read mask of a test
  that can fail), and its clears' values (NoteStencilState at each pipeline key, NoteStencilClear); the 10 s log line
  "colour to depth: N transfers so far; stencil passes ... drawn, ... not (bits ..)" at powers of two.
- PGO (the guide's first CPU step; SASRT +9.2 % fps): hw28's instrumented NRO (BANJO_PGO=generate, LTO off, copies in
  place: app/out/switch-pgo-gen; "Far Cry 4 (profiling)" on the homebrew menu) streams its counts to pgo/ beside the
  NRO; tools/pgo_merge.py into pgo-inplace/, then the optimised build (BANJO_PGO=use, LTO: app/out/switch-pgo-use).

## Console run hw28 (2026-11-13) and the crash's real cause
- The user: it "eventually" crashed again; black frames; fc4-nx-pgo.nro not on the homebrew menu. Logs in
  out/switch_runs/hw28 (fc4.log from 01:05, the Atmosphere report 02615090957_03db12780bd84000.log).
- **Both crashes (hw27 at 22:20:22, hw28 at 01:09:16) are the same: Atmosphere 2359-0001, a user break on the render
  thread: PresentLocked -> dkQueuePresentImage -> dk::detail::RaiseError(DkResult_Fail) -> diagAbortWithResult.**
  dkQueuePresentImage raises it when the queue is in its error state (Queue +16 == 2), which Queue::checkError sets
  when the GPU channel's error notifier fires: a GPU fault, not the CPU side out of memory (the hw27 reading above
  was wrong: its crash report was not read). hw28's lend never ran ("0 MB lent").
- Each came within a second of the governor giving empty image chunks back ("image heap: 19 MiB / 103 MiB of empty
  chunks given back"). The cause in plume's retirement: an object retired took the *next* submission's serial, but with
  banjo_deko3d_kick_submit the next submission is often the list ended at the previous kick, while the list that drew
  with the object (still open) goes out a kick later. The image was freed when the earlier list's fence signalled:
  its memory reused by another image (garbage, black frames) or, its chunk empty, unmapped by the governor; the late
  list then faulted the channel.
- Fix (hw29): plume_deko3d Deko3DDevice::openLists. begin() gives each list a sequence number; what is retired while a
  list is open waits unstamped and takes the serial of the submission after which no list begun before it is still
  open (executeCommandLists closes the lists it put in the queue before noteSubmission's fence); a list open for 512
  submissions is taken as abandoned (logged). The record worker that would delay begin() is Vulkan-only.
- Diagnostic: Deko3DDevice::logQueueError logs the channel's error notification and info (deko3d 0.5's NvGpuChannel at
  DkQueue +0x18) once, at the failed submission or present, before deko3d's abort.
- NRO author Steam_DuB (app/CMakeLists.txt; the user's request). On the SD both NROs sit in /switch/fc4-nx as
  fc4-nx-hw28.nro and fc4-nx-pgo.nro, with no fc4-nx.nro: hbmenu shows a folder holding <folder>.nro as that NRO only,
  so the folder is now browsable. The game finds game_root and its data beside the NRO, so a second folder would need
  the 11 GB copied.

## hw29a on the console (2026-11-13) and hw29b
- The user: no crash with hw29a (past the Stealth Fundamentals tip); black pixels around the gun and the arm while
  healing; wants a stable 30 fps without quality loss.
- hw28's frame (docked, GPU profile on): GPU 69-76 ms, render thread 51-60 ms, 13-14 fps. GPU by pass: resolves 7.3 ms
  (55 a frame, mostly small bloom chains; six are the G-buffer's two predicated tiles of three targets), colour to depth
  6.8 ms (two transfers a frame: 1280x704 into EDRAM 0x540, depth and eight stencil passes; 640x352 into 0x750, stencil
  only), the G-buffer's PS 1CBF5202 7.2 ms over 123 draws, depth resolves 2.3, the shadow map 3.2, SMAA 2.8, the
  1280x720 composite D51046C5 3.8. msaa_level 4 makes only one 640x352 target 4x: not the cost.
- banjo_renut_color_to_depth_stencil_bits saved nothing: the game's draws use all eight bits ("bits FF").
  hw29b banjo_renut_color_to_depth_target_bits: per depth target (HostSurface::stencil_needed_bits, NoteStencilUse at
  each pipeline key): the read masks of its tests that can fail and the write masks of its increments and decrements;
  from its third transfer only those bits are restored. A depth target that is resolved counts every bit. The log says
  per target which bits its draws look at.
- The deko3d guides the user sent (sa2-nx, nfsmw-nx): depth and colour compression, Zcull, resolves as draws, deferred
  and discarded clears, barriers only on a hazard: all already in the ultimate base (banjo_deko3d_*). The stack sampler
  (nfsmw-nx's perfil_pilas.flag) is the SDK's switch_profile_stacks / logs/rex/stacks_profile.flag.
- hw29a's run (handheld, GPU 768 MHz): gameplay 13.5-14 fps, render thread 63 ms a frame, GPU 58-60 ms (the GPU
  profile split off): the render thread is now the limit. The black pixels (album 02:26-02:27): the gun's barrel and
  hand drawn black in 16x16 tiles, a staircase along its outline (whole tiles inside the silhouette black, edge tiles
  right), and a black band over the lake: Zcull culling whole tiles. Far Cry 4 uses reversed Z (GEQUAL) and deko3d's
  Zcull is only invalidated after copies and shader-written depth (Deko3DInvalidateZcull). Test: banjo_deko3d_zcull =
  false in the SD's katamari.toml with hw29b (backup katamari.hw29a.toml.bak).
- A crash at 02:22 under "fc4-forward" (the home-menu forwarder, title 01FC4F00C4000000): __appInit's
  appletInitialize failed (LibnxError_InitFail_AM, 2345-0031) before the game ran; the next launch worked.
- The SD now has sys-ftpd-light 1.0.5-thorhax1 (420000000000000E; the user's config/sys-ftpd-10k kept: port 5000,
  anonymous) and sys-botbase 2.6-kill (430000000000000B, port 6000), from boot2 after a reboot. The Ryujinx fork
  (banjo-nx-2026-10-21) is in _tools/ryujinx-fork/build: Ryujinx.exe -r ryu-data/fc4 with the NRO in
  ryu-data/fc4/sdcard/switch/fc4-nx (game_root a junction to game/).
- hw29b's run (handheld, GPU 768 MHz): gameplay 15-20 fps (hw29a ~14), render thread 26-53 ms (PGO), GPU 43-63 ms: the
  GPU is the limit. Gameplay GPU (58 ms): 1280x704 draws 24.4, 1280x720 composites 7.0, resolves 6.2, colour to depth
  5.6, 640x352 3.6, shadow map 3.5. ~117 fragment and ~12 full barriers a frame for ~900 draws.
  banjo_renut_color_to_depth_target_bits: the 1280x704 target at EDRAM 0x560 needs bits 03 (2 of 8 passes), 0x580 none;
  the 640x352 ones (0x758, 0x760) all eight (their draws test FF). Zcull off did not remove the black 16x16 blocks:
  next test banjo_deko3d_depth_compression = false (the blocks are where a flat surface covers a whole tile).
- tools/deko3d_shader_stats.py over hw28's per-shader profile (hw29b's pipeline list): pixel shaders weighted 975
  instructions, of them int 286 and move 163 for 10 texture fetches. The fetchconv pass (sasrt_gpu_fetch_conversion_spec,
  constants 950-957) had not applied to ps_1CBF5202, ps_D51046C5, ps_00C341C5, ps_86AF0088 (the heaviest): SPIRV-Cross
  writes the sign and gamma reads split (`uint _a = v[24].x >> 16u;` then `_a & 15u`, `(_a & 1u)`) in 5,019 of the
  6,523 shaders, and the pass returned early without its one-line form. hw30: _FC_SIGNS2 / _FC_GAMMA2, taken where
  every use masks the field's bits (same values). out/deko3d_shaders/glsl_opt30 (all passes, --check: 0 failed):
  weighted 975 -> 887 instructions (-9.0 %); ps_1CBF5202 597 -> 538, ps_D51046C5 1025 -> 880, ps_56B2C93B 2444 -> 1999.
  Package out/deko3d_pkg30 (deko3d_glsl.bin and its DKSH cache from the console's and the PC's pipeline lists, merged
  with the SD's cache). The NRO is unchanged (hw29b).
- Machine copies: 8,447 in place (app/src/cpu/hot/localized_bulk.txt: every function with a sample in the console
  stack profiles hw8-hw18). A list from the PGO counts (the guide's 2.2) needs a new PGO cycle after it.
- hw30's run (hw29b NRO, glsl_opt30 shaders, depth compression off): higher frame rate but a dark, teal picture, the sky
  like a negative, white blocky rocks; the GPU channel failed again after the Stealth Fundamentals tip (Atmosphere
  2359-0001 at the present). logQueueError: notification 0xEA01 (the ioctl timed out), error info type 1: 00000A00
  00000000 00219000 00000001. Same memory governor steps and 1280x672 heights as hw29b. A/B next: the hw29b shaders
  back (the hw30 ones kept as *.hw30.bin.bak), depth compression still off, logs/rex/stacks_profile.flag for the CPU
  side.
- The A/B run (hw29b shaders, depth compression off, stack samples): colours normal, no crash: the hw30 shaders caused
  the dark teal picture and the GPU fault. The black blocks stayed: not depth compression either. Next: hw31's
  banjo_deko3d_color_compression (plume Deko3DOptions::colorCompression; off in the SD's toml for the test), and the
  hw30 shaders again with the in-run A/B banjo_renut_ab_targets "142,141" (10 s halves) to tell the exponent-3D/cube
  part from the conversion part.
- CPU (the A/B run's stack samples, out/switch_runs/hw30ab): game threads Core_0 / Core_1 ~25 % each and the main
  XThread 14 % of samples, flat (top functions 2-4 %, machine copies already). The render thread: memmove 16 %,
  armDCacheClean_L0 9.4 % (the upload ring; it cleans ~21 % of the ranges itself), ConvertVertices 6.2 %,
  FastDrawLocked 5.8 %, free 4.2 %. Leaf callers: FlushVertexFillsLocked 59 % (the fetch data copies: 1.5-1.9 GB per
  10 s), ConvertVertices 18 %, ReadLevel 10 %. Ranges copied mostly because the stream was "written lately" (~62k draws
  per 10 s).
- hw31's run (hw31 NRO, hw30 shaders, colour compression off, A/B "142,141"): the windows with 141 (950-957) on were
  teal, the 141-off half of the 05:57:04 clip normal: the fetch conversion constants, not the 3D/cube exponents. The GPU
  channel failed again at the present (error info type 1: 00000A00 00000000 00A22000 00000001; hw30: ...00219000...).
  The clips show no healing, and every one had the broken shaders: the colour-compression test is still open.
- The fetchconv pass checks out (the split form's uses all mask the field; ps_1CBF5202: `_245 & 1u` the PWL gamma,
  `_247 & 1u` the signed conversion, both the same bits of the constant), as do the packing (SasrtSpecWordsOf), the
  pipeline keys, the generic pipelines (sasrt_words zero: read at run time) and plume's variants. So the constants come
  from words the GPU does not read: SasrtSpecWordsOf reads sc, the shaders and plume's bound textures the held copy of
  the pushed block, and a push leaves the texture lines out where it takes them for held (kTextureLines).
- hw32: banjo_renut_spec_from_held (on): a pushed draw's constants 950-973 from the held copy (the words its shader and
  plume's texture binds read), so a specialised shader computes what the unspecialised one does; differences from sc
  logged ("[renut] spec words from the GPU's"). banjo_renut_held_texture_check (on): after each push, lines 0-7 of the
  held copy against sc, logged ("[renut] held texture words", with the held cases that applied);
  banjo_renut_held_texture_repush (off) would push them again. Test: the hw30 shaders, A/B "141" (both halves should
  look the same), colour compression still off.
- hw32's run (hw30 shaders, A/B "141", colour compression off): the held copy never differed from sc (524,288 draws
  checked, 0 differed; no "spec words from the GPU's" line): the constants are the words the push sends. The 141-on
  halves were still teal with zebra-striped rock and whole black frames, the off halves normal; the GPU channel failed
  again at the present (error info type 1: 00000700 00000000 00B1E000 00000001). A/B, same scenes: on 16.8-21.1 fps, GPU
  47-60 ms a frame; off (no 950-957 at all, hw29b's 1,995 old-form shaders included) 12.5-15.3 fps, GPU 65-80 ms.
- On the PC (tools/difftest, shtool built against _tools/ryujinx-fork/build with HintPaths changed, DIFFTEST_FLAGS=1471;
  tools/difftest/fetchconv_variants.py): each of the 16 run-time variants with 950-973 that hw31 and hw32 logged, with its
  constants, against the same shader without them and the constant buffer's fields pinned to the same values: 16 ok, 0
  mismatch (every output, 120 trials each; a wrong field in every slot is caught: 5 of 6). The console's own compiles
  (the SD cache's entries for the 20 logged variants) differ in bytes from the PC uam's of the same text (12 to 5,373
  bytes, statement counts within 8) and give the same outputs (20 ok). Two 16 MiB shader code blocks in every run, the
  ones that crashed or not. So the pass, uam and the cache are right, and what differs exists on the console only: the
  words a shader reads there at run time against the constants, or the GPU's execution of the folded code.
- Decision (2026-11-15): the hw30 shaders are set aside (-9 % weighted shader instructions; three runs of three with
  wrong colours and a GPU fault). The SD is back on the hw29b shaders (hw32 NRO, banjo_renut_held_texture_check off,
  colour compression still off for the black-block test). To take it up again: a debug pass that writes magenta where
  a known constant differs from the word read at run time, one run.
- hw32b's run (hw32 NRO, hw29b shaders, colour compression off): no crash, 14-17 fps. GPU 62-68 ms a frame (hw29b
  55-60: colour compression off costs ~7 ms; back on in the SD's toml), and the gun is still black with 16-pixel steps,
  so not colour compression either: the near-camera blur layer (the 80x44 chain) comes out black. GPU profile, 65 ms:
  1280x704 colour+depth draws 27.2, resolves 8.2 (51 a frame), 1280x720 full-screen 6.5, colour to depth 5.6, 640x352
  4.0, shadows 2.7, SMAA 2.7, depth resolves 2.0. The colour hand-over never runs (SMAA on and
  sasrt_gpu_handover_with_smaa off): 33 whole same-size resolves a frame are drawn. CPU: 3 cores at 250-290 % of 300:
  render thread 44-57 %, ring cleaner 24 %, game threads ~155 %, audio ~15 %. Fetch copies 320-460 MB a second (the
  flush runs ~104 times a frame), cleaned again (435-812 MB a second).
- Next (not built yet): banjo_renut_diag_fetch_copies (draw.cpp, uncommitted: the fetch copies by size and buffer, pages
  changed between flushes), sasrt_gpu_handover_with_smaa with A/B 135, then the copies themselves.
- hw33 (2026-11-16): sasrt_gpu_handover_with_smaa on by default (it was off as neutral in Ridge Racer 6; FC4 draws ~34
  whole same-size colour resolves a frame the hand-over leaves out; A/B 135 in the SD's toml measures it).
  banjo_renut_readback_grid_conservative (on; A/B 234): the black 16x16 tiles on near objects that move (the arm when
  healing, the gun, a thrown rock) fit the late tile grid: interior tiles of a moving near object get a narrow range from
  the frame before, the object's pixels fall outside it, and the tile is drawn unlit; edge tiles (near and far in one
  tile) stay right. After the widening, each tile's nearest is at most the grid's nearest halved, and a near tile's
  farthest (under a quarter of the grid's farthest) gets ~19 % more (FP16 bits + 0x100, capped at the grid's farthest).
  Uniform tiles (0/0, 1/1, 1/0) are left alone and never made. banjo_renut_held_texture_check off by default.
  banjo_renut_diag_fetch_copies (the census; pages hashed 2 flushes in 64). The fetch cache's own line: every copy it
  makes is dropped (96 of 96 in 10 s): FC4 rewrites its fetch buffers within the frame. Run with the census, the
  per-shader GPU profile (1 frame in 8) and banjo_renut_diag_grid_dump 20.
- hw29b's per-shader profile (66 gameplay blocks): PS 1CBF5202 (the lighting, five fetches with PWL gamma decode)
  4.5 ms a frame, PS D51046C5 at 1280x720 1.6 ms, PS 56B2C93B 1.2 ms; the rest spread thin.
- hw33's run (out/switch_runs/hw33: run.log, 16 clips, 152 grid dumps, pipeline_list.bin): 16-20 fps, GPU 47-62 ms,
  render thread 28-61 ms. A/B 135 (hand-over with SMAA): on 17.5 fps / GPU 55.4 ms, off 17.1 / 57.1: ~1.7 ms. Most
  hand-overs are drawn later anyway (6,251 left out, 5,624 drawn after all: FC4 draws into the target again).
  Gameplay GPU (54.7 ms): resolves 6.0, colour to depth 6.0 (2 transfers a frame at 640x352, 8 stencil passes each:
  mostly waiting, the passes are trivial), PS 1CBF5202 4.7 (83 draws), PS D51046C5 2.7 (one 1280x720 pass), depth
  resolves 2.2, shadow map 2.6, PS ECF970E2 2.0 (21 blended), PS 56B2C93B 1.8.
- The fetch census: per 10 s ~57,000 draws with fetch data, ~50,000 copies, 2,000-2,300 MB, 85 % in the 16-256 KB
  classes. The heavy buffers: 0x1283F000, 0x1285F000, 0x12880000 (three 128 KB buffers), each draw's fetch constant
  at its own offset there and running to the buffer's end (sizes 130,560-131,072). hw34: banjo_renut_fetch_tails
  (A/B 235): a range ending where a copy ends and starting at or after it reads that copy at its offset (same flush:
  the same flush-time bytes; earlier flush: while the range's own pages are unwritten, as KickHeld).
- The black tiles found (grid dumps): on the console the grid's first half is 0 in every tile, and the gun's and arms'
  tiles are 0 / 0 (190-780 tiles a grid, exactly the gun's silhouette in the hip-fire, healing and aiming frames).
  Their values are below FP16's smallest normal: the 360 keeps them, the Switch's GPU flushes them to 0, and
  sub_838B6B48 takes 0 / 0 for a uniform tile: unlit, black. hw33's conservative widening only reached the tiles near
  the edge (why it helped for a while). hw34: banjo_renut_readback_grid_denormals: a 0 / 0 tile gets 0x03FF (FP16's
  largest subnormal) as its farthest, before the widening.
- The grid is rarely the frame before's (2-6 % of grids; GPU-bound frames): usually 2-3 frames old.
- The console runs at CPU 1785 / GPU 768 / RAM 1600 MHz (the overlay); a higher GPU clock is the user's choice.
- hw34's run (out/switch_runs/hw34): black vertical bars and black boxes on screen, and a GPU fault at the present
  near a reload (error info type 1: 00000700 00000006 05242000 00000001). A/B 235 (fetch tails) in gameplay: render
  thread 33.4 ms a frame on against 41.6 off, 19.0 against 17.8 fps; fetch copies 155-185 MB per 10 s on against
  2.3-4.9 GB off. The bars: the tails gave slots like +0x24, and the GLSL pass aw4 loads a bone row as one uvec4 at the
  slot base >> 4 (it relies on every copy starting at a 16-byte multiple): FC4's per-tile lighting data read from the
  wrong rows. hw35: a copy serves only ranges starting a multiple of 16 bytes after it (tails keyed by the end and the
  start's 16-byte phase). GPU (52.1 ms): 1280x704 draws 18.3, 1280x720 draws 6.0, colour to depth 5.9, resolves 4.2,
  640x352 3.8, shadow map 3.3, depth resolves 2.0: the EDRAM emulation (resolves, colour to depth, depth resolves,
  uploads) 12.3 ms of it.
- hw35 shaders: tools/deko3d_expfast.py over out/deko3d_shaders/glsl_opt (the hw29b package's own folder: its
  package rebuilt byte for byte equal to the SD's) -> glsl_opt35: a conversion block's exponent-only case (no sign or
  gamma flag) as `T * exp2(float(E))` before the decode, the value the selects give then. 9,166 blocks in 3,576 pixel
  shaders (D51046C5: all of its fetches). PC differential tests (shtool built against _tools/ryujinx-fork/build,
  DIFFTEST_FLAGS=1471): 36 shaders (D51046C5, 97F6587D, 1CBF5202, 33 others), random flags and flags forced to 0,
  every output bit equal; a deliberately wrong fast path is caught (22 of 70). Package out/deko3d_pkg35 (DKSH cache
  from the hw33 / hw34 / PC pipeline lists and run-time logs, merged with the SD's cache, pruned).
- hw35's run (out/switch_runs/hw35): zebra rock cliff again and a GPU fault (error info 00000A00 00000000 00406000):
  the PC-built pkg35 package. The faults so far: hw30-32 (pkg30), hw35 (pkg35), hw34 (misaligned fetch tails); none
  with the hw29b package and correct fetch data. The user: leave the shaders. The SD is back on the hw29b package.
- The black rectangles (hw34, hw35): sasrt_gpu_handover_with_smaa (on since hw33) left resolves into FC4's CPU-read
  destinations in their target's image, and QueueResolveReadbackLocked runs only where a resolve is drawn: the 80xN
  tile grid (a new page each frame) was never read back in gameplay (3 grid dumps a run against hw33's 152; hw33's
  A/B had the hand-over off half the time), the CPU kept an old grid, regions of tiles lit as another view's. hw36:
  FcReadbackDestination (at most banjo_renut_resolve_readback_texels texels) keeps those resolves drawn.
- hw36 diagnostics for the EDRAM emulation (12.3 ms of the GPU frame): banjo_renut_diag_alias_writers (each
  colour-to-depth transfer logs the draws into its 8_8_8_8 view since the last one: count, VS / PS / channel mask of
  the first four kinds; the 640x352 transfers take channel R only: FC4 writes stencil through the view), and with
  banjo_renut_diag_gpu_shaders the resolves, depth resolves and colour-to-depth transfers timed by size.

## Console run hw36 (2026-11-16) and hw37: the depth restore copied, the water probe
- The user: rock, gun and healing good; minor stutters / black frames between frames (clips in
  out/switch_runs/hw36/album); then: remove the framebuffer emulation, and the dark swimmable water.
- hw36 gameplay profiles (fc4.log there, 10 profiles 07:38:42-07:43:14, timed frames 67.7 ms): colour to depth 6.91
  (1280x704 5.59, 640x352 1.32), resolves 6.29 (1280x704 colour 3.21, 1280x720 1.20), depth resolves 2.20 (768x768
  shadow 1.15, 1280x704 1.05), the restore draw (PS 1999728A, 1280x704) 1.28, PS 73757ECE 0.34. The full-resolution
  depth restore alone 6.9 ms a frame.
- The writers (banjo_renut_diag_alias_writers): the 1280x704 / 960x608 views (EDRAM 540 / 560 / 580) get one draw per
  transfer, VS A15B99F007CD2D98 + PS 1999728A06A0C2BB, mask F (the depth texture's words copied, an in-shader alpha
  test on v[34]); the 640x352 / 480x304 views get PS 73757ECE81680F5E, mask R: R = (texture 0's z > 0) ? texture 1's z
  (through the conversion block) : 0, alpha-tested: the half-resolution stencil marks, a value per pixel (no constant
  reference to draw them with).
- hw37: banjo_renut_color_to_depth_copy (A/B 236; banjo_renut_depth_restore_ps lists the copying shaders): a draw of
  such a shader writing all four channels of its one colour target, alpha test off, sampling one depth resolve's words,
  is noted on the target (NoteRestoreDraw); at the depth bind, if nothing wrote the view since, all four channels were
  written, the destination still holds that whole resolve (signature) and the resolve's source depth target is
  unchanged (generation, writes) and of the depth target's format, size, scale and samples, the depth target takes the
  source's image by a copy-engine copy (dkCmdBufCopyImage: raw, depth and all eight stencil bits) instead of the decode
  pass and up to eight stencil passes; the same target: nothing to do. The depth is the source's as drawn, not rounded
  through the 24-bit words (the words the game samples are unchanged). Each decision is logged (the first ones, then
  at powers of two), with why a restore was decoded after all.
- Dark water: the cave pool in hw36's screenshot 07:42:54 is near black with ripple glints in it (brightened): the
  specular comes through, the refraction / reflection terms read black. Rivers look right. hw37's
  banjo_renut_diag_water_probe logs once each pixel shader that draws into a scene-sized target while sampling a depth
  resolve (or a resolved scene-sized texture with depth bound), with its textures; banjo_renut_diag_skip_cycle leaves
  the mesh ones (more than 6 vertices) out one at a time for N seconds each, each change logged: a clip at the water
  says which shader the surface is and what it samples.
- The black frames (every frame of the 9 clips scanned at 128x72): three single frames in clip 07:42:55 (about
  07:42:36 and 07:42:52) with the whole scene black and the HUD drawn. The 10 s windows around them dropped 7 and 4
  draws for "no shader record": vertex shader 42EA3AC0 (words 00000006 00000001: a vertex shader object of one
  reference, as XGRegisterVertexShader leaves it) that no record answers (810 such drops in the run, 487 of them at
  the first load). hw37: banjo_renut_adopt_guest_shaders: FindShaderLocked registers such an object at its first
  draw from its own words (type word, container flags and sizes, physical part), the record RegisterGuestShader's
  queued work makes; logged as it happens.

## Console run hw37 (2026-11-16) and hw38: bound shader copies, the restore's image kept
- The user: could not find the guns dropped by the first two men knocked out; went in the swimmable water; asked to
  check the footage and go on with the framebuffer emulation. Run data in out/switch_runs/hw37 (13 clips, 6
  screenshots, fc4.log, 131 captured shaders; album deleted from the SD). No crash report.
- The unregistered shaders: hw37's adoption registered 256+ vertex shader objects at their first draw, every one "not
  in the shader cache", so their draws still dropped ("no host shader" 1-88 per 10 s). The 131 captured ones carry
  container flag 0x40 and differ from an extracted shader only in their vfetch instructions (fetch constant, format,
  swizzle, offset, stride): D3DVertexShader_Bind's patched form (Bind is not hooked for FC4; its draws take the layout
  from the device's declaration). With every vfetch zeroed and 0x40 cleared, each matches exactly one of the 1,261
  extracted vertex shaders (one ambiguous pair among those). hw38: UnboundShaderHash; RegisterGuestShader indexes
  each registered vertex shader by it, and a bound copy found at its first draw takes its original's hash (cache
  entry, pipelines). Likely what dynamic objects such as dropped weapons draw with.
- The restore copy (hw37): the 960x608 restores were the same target unchanged (527 transfers skipped); the 1280x704
  one never: its depth target takes more stencil after the resolve ("the source changed"), so the restore really
  brings back the resolve-time image. hw38: a destination a restore draw sampled (restore_wanted) keeps its source's
  image at each whole resolve (SnapshotRestoreDepthLocked: a copy-engine copy into restore_depth, a depth target of
  the source's format, size and samples, made before the resolve, which may hand the image over); the restore copies
  it back when its signature is the resolve's. Two full-size copies against the decode pass and up to eight stencil
  passes. The first depth-to-depth copy-engine use in the port (dkCmdBufCopyImage: raw, any format): A/B 236 turns it
  off.
- Footage (every frame scanned): the dark frames (12:57:53-12:58:03: lower scene and the gun black) came from the
  water probe's skip cycle, which left out PS 73757ECE (the stencil marks), PS 1999728A (the restore) and lit
  materials for 2 s each. The probe's 64-shader list was full at 12:58:27, before the pool (12:58:40-12:59:20), so the
  water was not in it. The pool surface: opaque olive, lit and shadowed (tree shadows on it), no reflection, no
  refraction; underwater looking up refracts correctly; the river right. hw38's probe: 1024 shaders logged; the cycle
  leaves out only the 12 seen first most recently, never the restore or stencil-mark shaders, nor multi-target draws.
- hw37 GPU (13 profiles in gameplay): 68.5 ms a frame, 13-17 fps (forest); per-shader labels were off, so "colour to
  depth" (9.96) also counts the draws after it.
- Two whole black frames in hw37 (HUD gone too; the frame after has its exposure lifted), about 12:53:00.5 and
  12:53:48.8 by the clip times, each within a second of an idle render-target release (sasrt_retire_idle_targets_frames:
  1 target at 12:53:00.949, 66 / 141.7 MB at 12:53:46.778 and 1 of 6.9 MB at 12:53:49.300); no dynamic-resolution
  change, no failed allocation, no draw drop there. hw36's single black frames had no release near them (dropped
  draws there). hw38 logs each released target (address, size, format, scale, frames unused) to tie them down.

## Console run hw38 (2026-11-17) and hw39: the tiled G-buffer resolves handed over, the water shader found
- The user: "the game ran pretty good"; clips (out/switch_runs/hw38: 14 clips, 6 screenshots; album deleted from the
  SD). No crash. Asked for further GPU / CPU work towards 30 fps, shaders left alone.
- hw38: no draw dropped all run (the bound shader copies: 128+ adopted as their originals). The restore from the image
  kept at the resolve: 4,057 copies (39 the same target, 287 decoded, the first frames before restore_wanted).
  Gameplay GPU (13 profiles): 62.9 ms a frame (hw36 / hw37 68-70 in the same area), 15-16 fps; colour to depth 2.33
  (the restore copy 1.03), resolves 6.36, depth resolves 1.80, uploads 0.31; 1280x704 draws 28.95, 1280x720 6.80,
  shadow map 3.40, 640x352 3.26, SMAA 2.3.
- The clocks: rex_stderr says sys-clk took the override (CPU 1785, GPU 768, memory 1600: 0x0), but rex_profile and the
  overlay show the GPU at 614.4 MHz in handheld (the console's own limit; sys-clk's config: handheld_gpu 460,
  handheld_charging_gpu 768). The GPU figures here are at 614 MHz.
- CPU: render thread 33.8 ms a frame for ~790 draws (43 us a draw); the game thread waits on the GPU (55 ms Swap to
  Swap). Three cores at 134-216 % of 300.
- The water: the pool visit brought one new mesh shader, PS DA303EE2B7C18634 (VS 063182A004054AB0, a 1,536-vertex
  grid): two scrolling reads of a 128x128 DXT1 (normals), a 3x3 PCF of the shadow atlas (the tree shadows on the
  surface), and one read of fetch slot 2 (B3319714: the HDR scene resolved into a 1280x704 fetch-format-54 texture) at
  a wave-distorted screen position: the refraction. Its result, through the fetch's conversion block, is tinted and
  lit: a refraction that reads ~0 gives exactly the flat, lit, shadowed olive surface. hw39's probe logs each slot's
  fetch constant at first sighting (format, signs, gamma, exponent adjust) to see how FC4 binds it.
- The traced frame (hw22) lists 61 resolves: the G-buffer's three 1280x704 targets each resolved in two tiles (0-864,
  864-1280; resolve flags "clear colour after": each resolve then clears its rect), ~11 320x176, 5 160x88, the bloom
  and grid chains. hw39: banjo_renut_tile_handover (A/B 237): the first tile's resolve hands the whole image over (the
  draws run once at full width, so it holds both tiles), the destination takes it at that tile's clear (TakeImageLocked,
  as at a whole clear), and the second tile's resolve is not drawn when only that clear wrote the target since (writes
  + 1, same generation). Six copies a frame and their reads left out.
- Resolves, depth resolves and colour-to-depth transfers are now labelled by size whenever the GPU profile runs (not
  only with banjo_renut_diag_gpu_shaders).
- SMAA (banjo_renut_smaa, the base's enhancement, 2.3 ms) is not FC4's picture; left on (the user's call).
- hw39 run: switch_profile_stacks on (1 kHz stack samples of every thread in logs/rex/rex_profile.log, a few fps) for
  the CPU work; the water probe's skip cycle off.
- hw38 footage, every frame of the 14 clips: one whole black frame (HUD gone too) at about 01:00:17.6 (clip
  01:00:20, frame 818), no target release near it (the skip cycle was still on there); the other flagged frames are
  water splashes. hw39 runs without the skip cycle, so a black frame there is not the probe's.

## Console run hw39 (2026-11-17) and hw40: shaders again, through overrides the console compiles
- The user: ran hw39; black frames seen; now wants shader work, "confident changes only", learning from hw30 / hw35.
- hw39: banjo_renut_tile_handover: 16,384 first tiles handed over, 16,384 images taken at their clear, 16,384 second
  tiles not drawn (all of them). Gameplay GPU (8 profiles, stack sampling on): 63.3 ms; resolves 5.00 (6.36 in hw38),
  colour to depth 2.23, depth resolves 1.76. By size: resolves from 1280x704 colour 1.64, 1280x720 colour 1.13,
  1280x704 depth 1.04 (the kept restore image's copy is in it), restore copy 0.98, 640x352 colour-to-depth 0.88.
- CPU (hw39 stack samples, 35 gameplay windows, symbolised with renut_hw39.elf): render thread (678) 40.7 %: memcpy
  9.9, ConvertVertices 9.4, FastDrawLocked 8.3, WholeGeometryTry 4.7, std::_Rb_tree_increment 4.2 (a map walked per
  draw), Replay 3.7, PushFloatConstants 3.7, DropReplacedRanges 3.6, free 3.3, BindStreams 2.6, utf8_to_utf16 2.3.
  Game threads: XThreadD7C042C0 31 % (sub_839134C8 21 % of it), two Core_1 / Core_0 workers 34 / 30 % (renut NewOp
  and recompiled functions), XMA decoder 7 %.
- What went wrong with shaders before: hw30's glsl_opt30 (_FC_SIGNS2 / _FC_GAMMA2, the fetch-conversion spec reaching
  the heaviest shaders) gave a dark teal picture, a negative sky and white rocks: a wrong transformation of the sign /
  gamma handling. hw30-32 and hw35 also ran PC-built packages (GLSL plus a DKSH cache compiled by the PC's uam, merged
  with the SD's); both GPU faults (2359-0001, notification 0xEA01: a GPU timeout) came with those packages only.
- hw40's way: no new package. banjo_renut_shader_overrides lists game shaders whose GLSL comes from
  shader_override/ps_<HASH>.glsl beside the NRO (CreateGameShader); the DKSH cache key is the GLSL text's FNV-1a, so
  the console compiles every variant of an override itself (no PC DKSH). "" turns them all off; a missing file falls
  back to the package.
- The overrides (12 of the heaviest pixel shaders): tools/deko3d_expfast.py's exponent-only path, nothing else. Why it
  is exact: with S4 | G3 == 0 every bit test in the conversion block (S's bits 0-3, G's bits 0-6 = S4 / G3 bits) is
  false, so each channel's select takes its raw texel, and the block's result is the texel times exp2(E): the fast
  path computes that directly. Checks: (1) the SD's package GLSL of each is byte for byte glsl_opt's; (2) undoing the
  inserted fast paths restores glsl_opt byte for byte (scratchpad undocheck.py), each fast path multiplying by its own
  block's exp2(float(E)); (3) the differential tests (tools/difftest, shtool + uam): 120 random inputs, and 120 with
  the sign / gamma bits forced to 0 (the fast path), every output bit equal for all 12. 5E48B9A1 left out (the test
  harness cannot evaluate cos). Shaders: D51046C5, 97F6587D, 4028C59B, C93EFBA9, 00C341C5, 24BC1A7E, EA4128A5,
  13854F17 (post / composites sampling the HDR scene at an exponent adjust), 1CBF5202 (G-buffer), 39DBD733, 50D2DE53,
  ECF970E2. Copies in out/shader_override_hw40 (game-derived: not in git).
- hw40 run: banjo_renut_diag_gpu_shaders and renut_gpu_profile_counters on (per-shader ms and pixel-shader invocations,
  to price each shader per pixel); stack sampling off; the water probe logs the device's fetch constants.
- **The single black frames (hw37, hw39), found:** hw39's two (01:55:15.7 and 01:55:18.5, clip 01:55:21 frames 262 /
  345: the opaque scene unlit and the gun gone, smoke, fire and HUD drawn) sit in a run of "1 idle render targets
  released ... 1.7 MB" every ~0.65 s (every retire check, 10 frames), as hw37's (12:53:48.8) sat in a run of one 6.9 MB
  target released every check: the same target made again and released again. The fast path (99.5 % of draws) reuses
  its targets without GetHostSurfaceLocked, the only place sasrt_used_frame was stamped, so a target only fast draws
  touched looked unused for 300 frames and was released, between one use and the next, and made again empty (6.9 MB:
  1280x704 RGBA16F, 1.7 MB: 640x352 RGBA16F). hw40: both draw paths stamp every bound colour and depth target each
  draw.

## Console run hw40 (2026-11-17) and hw41: 34 shader overrides, the restore draw left out
- The user: "saw a big boost"; wants more towards 30 fps. hw40 (out/switch_runs/hw40, 12 clips, 2 screenshots; album
  deleted from the SD): gameplay 18-19 fps (hw39 15-16), GPU 51-56 ms (hw39 62-65), render thread 33-43 ms. 25
  override GLSL loads logged (12 shaders, some twice), none missing. Idle-target releases no longer repeat (the hw40
  stamp fix).
- Per-shader with pixel counts (9 profiles 04:05:20-04:09:35, 50.1 ms timed): PS 1CBF5202 (G-buffer, override) 7.39 ms
  for 136 draws and only 0.64 M pixels (11.6 ns a pixel: per-draw / vertex cost, not shading), shadow map 2.22 (233
  depth-only draws), PS 39DBD733 2.06 (1.04 Mpx), lighting PS 6C05F76B 1.97 / 610E7809 1.87 / 56B2C93B 1.35 / 0A05D945
  0.98 at 7-13 ns a pixel (their conversion blocks are single-channel shadow taps of another shape, and with E = 0 they
  are skipped already: no fast path to gain), the restore draw PS 1999728A 1.18 (its words unused when the kept image
  restores), SMAA 2.2, resolves from 1280x704 colour 1.93.
- The water's refraction fetch (device constant, slot 2): 8A024802 13ADC0B6 0057E4FF 00A84D10 00000003 00000200: tiled,
  pitch 1280, format 0x36, 1280x704, swizzle xyzw, exponent adjust +2: as FC4's composites read the HDR scene (resolved
  at 2^-5); the coordinate is the pixel position (VPOS through gl_FragCoord) times v[33].zw plus the waves. Binding and
  coordinate look right; the dark surface is still open.
- hw41: 22 more overrides (every expfast-changed shader at 0.08 ms a frame or more in hw40, 5E48B9A1 and the restore
  shader left out): undo check, package identity and the differential tests (random and fast-path flags) all pass
  (C1155DBB: only 11 of 120 inputs compared, the rest discarded by its alpha test). 34 overrides in all; copies in
  out/shader_override_hw41.
- hw41: banjo_renut_restore_skip_draw (A/B 238): FC4's restore draw is not drawn when its depth will come from the
  kept image (same view and slot-0 texture as the view's last restore, the destination's kept image of its current
  resolve, mask F, no alpha test); the view is counted as written and the transfer copies the kept image (a skipped
  restore whose copy cannot run is logged as an error).
- hw41 run: sasrt_gpu_diag_profile_vs on (the per-shader lines by vertex shader too: what PS 1CBF5202's draws cost) and
  sasrt_deko3d_diag_barriers on (hw40 per frame: ~970 draws, ~100 fragment barriers, ~16 full, ~105 texture invalidations).

## Console run hw41 (2026-11-17) and hw42: SMAA off, the restore skip that never ran
- The user: "seems boosted"; wants SMAA off and more GPU / CPU work. hw41 (out/switch_runs/hw41, 9 clips, 1 screenshot;
  album deleted from the SD; no crash report): gameplay 17-19.5 fps, GPU 49-60 ms, render thread 27-43 ms; profile
  (7 profiles 05:19-05:22, 48.9 ms timed): PS 1CBF5202 6.19 ms (112.8 draws, 0.55 Mpx, 11.2 ns a pixel), 39DBD733 2.31,
  lighting 610E7809 2.18 / 56B2C93B 2.01 / 6C05F76B 1.68, SMAA 2.35 (edges 1.19, weights 0.73, blend 0.43), the restore
  draw PS 1999728A still 1.19, copies and resolves ~7.6 ms (depth resolves 768x768 1.15 for 3 cascades, colour to depth
  640x352 0.93, restore copied 0.88, colour 1280x704 fmt 10 0.99, depth 1280x704 0.95, 1280x720 fmt 20 0.93).
- banjo_renut_restore_skip_draw left no draw out in hw41 (no "left out" line; 4057 restores copied from the kept
  image): it compared slot 0's texture object pointer with the last restore's, and FC4's object is not the same from
  frame to frame. hw42 tests the data: a fetch constant of the draw naming the base page of the destination the view's
  last restore read; the reasons a restore is drawn after all are counted (logged at 64 / 1024 / 16384 restores).
- Barrier causes (sasrt_deko3d_diag_barriers, since the start): fragment barriers for a texture read 399 k (70 %),
  read+colour+merged 41 k, full for a copy 38 k, read+merged 34 k, full read+copy 20 k: the reads of what was just drawn.
- hw42: SMAA off in katamari_switch_defaults.toml (the user's call; the 360 game had none). The GPU profile splits PS
  1CBF5202 / 39DBD733 / 50D2DE53 by vertex shader (banjo_renut_diag_profile_vs_of_ps, with sasrt_gpu_diag_profile_vs):
  hw41's split covered only draws without a pixel shader. The water probe logs DA303EE2's blend / colour / depth
  control and pixel constants c33 c48 c65 c67-c69 c80 c81 (the hw41 screenshot: the whole surface near black, the
  specular only; its fetches bind as intended and the exponent adjust is applied).
- hw42, render thread (hw39's 1 kHz samples, the last run with stacks: memcpy 9.8 %, ConvertVertices 9.2 %,
  FastDrawLocked 8.3 %, WholeGeometryTry 4.7 %, std::_Rb_tree_increment 4.1 %, Replay 3.6 %, PushFloatConstants 3.6 %,
  DropReplacedRanges 3.5 %, _free_r 3.4 %; "utf8_to_utf16" 2.4 % is libnx's cache.o after it, the upload ring's clean):
  the stream cache's CopyPool walked each chunk's free map from the start for every copy, to its end in a chunk without
  room (Allocate asks the chunks in turn; FC4's cache sits at its 64 MB cap, 26 k streams): each chunk now keeps an
  upper bound of its largest free range (exact after a walk that found none) and is passed over below it, and a range
  taken keeps its map node for what is left (no free and allocation per copy). The same first fit, the same offsets.
- hw42 run: switch_profile_stacks on in the SD toml (costs a few fps) for the render and game threads' next list.
- hw42 PGO cycle (the user: "Yes PGO after"): app/out/switch-pgo-gen built from hw42's code (07:22, "Far Cry 4
  (profiling)", copy out/hw29/fc4-nx.pgo42.nro). On the SD: /switch/fc4-nx/fc4-nx-hw42.nro and fc4-nx-pgo.nro, no
  fc4-nx.nro (the folder browsable with both; fc4-nx.nro comes back with hw43). The training session writes
  pgo/banjo_pgo_<N>.stream beside the NRO (pgo/banjo_pgo_1.stream there is hw28's, 11-13: not merged); merge the new
  one alone (tools/pgo_merge.py <folder> pgo-inplace --gen-build out/hw29/fc4-nx.pgo42.nro, hw28's .gcda moved aside
  first), then app/out/switch-pgo-use: hw43.
- Players' defaults: renut_gpu_profile 0 (it timed 73 frames in every 30 s); the test runs' SD toml sets 30.

## Console runs hw42 and the PGO training (2026-11-17), hw43: the new profile
- The user: ran hw42, then the training NRO "a lot longer" (a car ride); enemies did not react to a bear and the camera
  tagged enemies (game behaviour, noted; PGO changes no semantics). Data in out/switch_runs/hw42 (21 clips, 12
  screenshots, album deleted from the SD; no crash report); the training stream pgo/banjo_pgo_2.stream (23.8 MB, one
  session) merged into pgo-inplace (825 .gcda; hw28's set kept in pgo-inplace.hw28). rex_profile.log holds only the
  training session (each session rewrites it): hw42's stacks are lost.
- hw42 gameplay 15-22 fps, GPU 44-68 ms (other places than hw41's; the training run's start, the same place as hw42's,
  read GPU 43-50), render thread 22-38 ms. Profile (12 profiles 06:59-07:05, 52.9 ms timed): PS 1CBF5202 6.09 ms, all
  89.5 draws with VS D13F2239 (4236 lines of GLSL: per-instance data fetched through the address window by
  POSITION.w, four fetches with an endian and format switch each); SMAA gone; PS 1999728A still 1.20 ms.
- The restore skip ran (1024 so far by 07:0x) but left out 44 of 1024: 947 "another texture" (FC4 restores other
  targets into the same view in turn), 33 no last restore. hw43 finds the words texture the draw reads by the base page
  of the fetch constants of the slots its pixel shader samples (its entry's textureFetchMask) among the resolve
  destinations (FindResolveTargetLocked), two of them: drawn.
- The water (screenshots 07:03-07:04): an opaque dark olive surface with the trees' shadows on it: the lighting and the
  shadow terms are there, the refraction (slot 2, the 1280x704 fmt 54 resolve) reads near black. Blend ONE / SRC_ALPHA
  (06010601), alpha 1 - TEXCOORD1.w; the device's pixel constants read 0 (the draws' constants are not in that image).
  hw43 run: banjo_renut_ab_targets "219,73,237,212,87" (the exponent bias of colour resolves, colour hand-over, tile
  hand-over, partial resolve keeping another format, resolve from sibling), each off 5 s then on 5 s, every switch
  logged ("[renut A/B] now off"): a target whose off half lights the water is the cause.
- hw43: banjo_renut_diag_vs_draws (SD toml: D13F2239): its draws' sizes, primitives and vertex fetch constants every
  4096 draws, called from SkipRestoreDrawLocked so that DrawStateLocked's control flow (its PGO profile) stays hw42's.
- hw43 = app/out/switch-pgo-use built clean with the new profile (ninja does not track .gcda files).

## Console run hw43 (2026-11-17, a new spawn area after the save) and hw44: the G-buffer VS specialised
- hw43 (out/switch_runs/hw43, 14 clips; no crash): 10-19 fps; this area draws ~2100 guest draws a frame (hw40's ~600):
  render thread 34-86 ms (~41 us a draw, as before), GPU 36-54. The render thread is the limit there. Its samples:
  memcpy 10.3 %, FastDrawLocked 9.4, _free_r 6.7 + _malloc_r 2.3, ConvertVertices 6.4, Replay 4.2, WholeGeometryTry 3.7,
  PushFloatConstants 4.0, DropReplacedRanges 2.8, _Rb_tree_increment 1.7 (4.1 in hw39: hw42's pool fix); the link
  registers name texture streaming (ReadLevel, Deko3DDevice::makeBlock) and resolves. The uam thread (core 2, 0x2B in
  boost) compiled 13 shaders of the new area at 2-6 s each, half its CPU in newlib's malloc / free, whose lock the render
  thread shares.
- Restore skip (hw43's base-page search): 821 of 1024 restores left out, 203 without a kept image of the current resolve.
- Water A/B: the lake stays dark with 73, 237 and 212 off (clip 09:16:37-09:17:07); 219 and 87 were never off while water
  was on screen. Still open.
- banjo_renut_diag_vs_draws (D13F2239): 1266 indices a draw (most 11048), triangle strips, ~113 k vertices a frame for
  6.1 ms: per-vertex cost. Its four bound fetches (instance data by POSITION.w) are inputs 7-10 (SharedConstants rows
  73-76); pass_fetchspec and FetchSpecWords cover rows 66-69 (inputs 0-3) only, so each vertex ran the 15-format
  decode switch four times (twice over, in both paths). hw44: shader_override/vs_D13F2239CB91A7DF.glsl = the package
  text with pass_fetchspec's rewrite of rows 73-76 (24 reads; undoing it gives the package text byte for byte; uam on
  the PC: 4 KB of code with types given, 44 KB the original), and banjo_renut_fetchspec_rows "D13F2239CB91A7DF:7":
  FetchSpecWords gives constants 920-923 from bound_fetch[7..10] for it (every other shader as before).
- sphaira 1.1.0 (NaGaa95's fork, sphaira.zip 4,366,519 bytes from its GitHub release; the user's request) installed
  at /switch/sphaira/sphaira.nro (the April copy kept as sphaira.nro.bak) for an on-console NSP forwarder.
- SD toml for hw44: stacks, water probe, VS split, barrier census, VS draws probe and the A/B cycle off (per-shader GPU
  profile every 30 s and logging stay).

## Console run hw44 (2026-11-17) and hw45: the render thread's first split, the texture thrash
- The user: tested hw44 (16 clips; the 22:23 crash report and the 22:27 clip are another NRO, ftpd), wants the render
  rewrite before the beta so the beta tests it. hw44 (20:12-20:17): 15-20 fps, render thread 17-57 ms, GPU 41-56;
  the VS override loaded; PS 1CBF5202 1.69 ms for 71.7 draws (23.6 us a draw; hw43 38.9 us in the same area).
- Texture thrash: FC4's banjo_renut_textures_reserve_mb 768 is above the whole budget left in play (266 MB of ~790),
  so EvictColdTexturesLocked was always in its urgent mode (left < reserve / 2) and released every texture not bound
  for 8 frames: 500-1450 every 10 s, made again from guest memory when next bound (texture uploads 900-1900 a second).
  The heap and the GPU region had 300-430 MB free (sasrt_memory_governor low mark 256, critical 128). hw45:
  banjo_renut_texture_urgency_by_heap (A/B 239): 8 frames only when the governor reads critical, 30 when low, else 120.
- banjo_renut_parallel_fills (A/B 240; worker core banjo_renut_parallel_fills_core 2, priority 0x2D): the first step of
  the render thread's split: a kick's vertex conversions and fetch copies (64 KB or more) cut into 32 KB pieces taken by
  the render thread and the worker; uncommitted ranges keep the serial path; TrackConvertedStream after them in order.
  The SD toml's A/B for hw45: "240" (off 5 s, on 5 s) to measure it.
- The render-thread rewrite in steps, each tested on the console: (1) hw45 fills; (2) the texture reads (ReadLevel's
  untiling) on the worker; (3) per-draw state work.

## Console run hw45 (2026-11-17 23:33-23:40): both steps measured, both off
- 19 clips, no crash. Gameplay 15-24 fps, render thread 22-53 ms, GPU 47-63 ms: in this area the GPU is the limit
  now (profile 23:36-23:40, 48 ms timed: lighting 6C05F76B 3.57 / 610E7809 2.13 / 68FD791C 1.60, G-buffer 50D2DE53
  3.05 / 1CBF5202 1.71 / 39DBD733 1.52 / 2419F081 1.52, composites D51046C5 2.04 / 97F6587D 1.81 / 00C341C5 1.15,
  resolves and copies ~9 ms: 1280x704 colour 1.78, 640x352 1.17, shadow cascades into the 2304x768 atlas 1.16,
  colour to depth 640x352 1.02, 1280x720 1.02, 1280x704 depth 0.97).
- A/B 240 (parallel fills), two cycles: on 33.5 / 36.2 ms render thread, off 29.7 / 34.0; GPU on 61.2 / 61.5, off
  55.9 / 61.0: no gain (the worker took 40 % of 656 k pieces, 254 KB a kick); the copies compete for the memory the GPU
  reads. Off by default.
- banjo_renut_texture_urgency_by_heap: still 100-1150 textures released every 10 s, now by the governor's critical
  mark: with textures kept longer the heap fell to 27-59 MB free (hw44 91-110); the GPU region keeps ~290 MB free in
  39 ranges (largest 29 MB) that the heap cannot use. Off by default (hw44's rule). The thrash is a memory limit:
  images 385 MB, buffers 104 MB, host command buffers 59 MB, stream cache pool 64 MB, upload rings 32 MB.
- The lighting shaders decode the 360's piecewise-linear gamma per fetch (7 blocks, 30 compares each): not the
  host's sRGB, so no exact hardware path.

## Console run hw45b (2026-11-18 01:03-01:08) and hw46: the conversion constants again, compiled on the console
- hw45b (hw45 NRO, both hw45 steps off): gameplay 14-22 fps, GPU 41-47 ms a frame, render thread 35-66 ms: both over
  the 33 ms budget. Busy window (hw45's 8 profiles, 47.8 ms): pixel-shader draws at 1280x704 24.3 ms, 1280x720 5.7,
  640x352 2.5; EDRAM copies (resolves, depth resolves, colour to depth) ~10 ms.
- Why hw30-32 / hw35 broke: both shader sets (fetchconv's split form, and hw35's expfast, an exact rewrite) came as
  PC-built packages whose DKSH the PC's uam compiled; the console's uam makes other bytes for the same text, and the
  emulator-based difftest cannot see a hardware-only fault (scheduling words, register counts). hw40's overrides of the
  same expfast text, compiled on the console, have run clean since. So the pass was never the fault.
- hw46: pass fetchconv also over a text it already took in part (tools/deko3d_glsl_opt.py: the hw29b package's
  shaders kept their split-form sign / gamma reads when it returned early). glsl_opt35 + fetchconv ->
  out/deko3d_shaders/glsl_opt46. The real variants of the hottest shaders (pipeline list, constants 950-957), PC uam:
  6C05F76B 1512 -> 509 instructions, 610E7809 1465 -> 480, 68FD791C 1732 -> 696, D51046C5 1056 -> 151 (44 -> 22 GPRs),
  00C341C5 378 -> 43 (33 -> 12 GPRs), 1CBF5202 639 -> 239-287, 97F6587D 621 -> 218, 50D2DE53 226 -> 93-108.
- Checks: tools/difftest/fetchconv_variants.py (shtool rebuilt in the scratchpad against _tools/ryujinx-fork/build,
  DIFFTEST_FLAGS=1471) over the 120 listed variants with 950-957, 40 trials: 104 bit-exact, 12 with 1-8 of 40 trials
  off by float rounding (max 1.2e-7: multiply-add fusion), 4 skipped (cos); --break caught 11 of 11.
- Shipped as overrides (no new package, no PC DKSH): 73 pixel shaders (hw45's top 70 by GPU time plus hw41's list),
  out/shader_override_hw46 (game-derived: not in git) -> shader_override/; the SD's toml names them
  (banjo_renut_shader_overrides) and the NRO's default list matches. switch_profile_stacks on for the render thread's
  next profile.

## Console run hw46 (2026-11-18 02:06-02:13): a GPU fault at the surface, the overrides mostly on their generic variants
- The user: ran a while, many activities; slower than before; crashed surfacing from water after a glide. Clips: colours
  normal everywhere (no teal), so hw30-32's colours were not the pass. Crash 2359-0001 (GPU queue failed at the
  present): error info type 1: 00000100 00000006 0079E000 00000001 (hw30-35: 0x1_00219000, 00406000, 00A22000,
  00B1E000; hw34's data bug 0x1_05242000).
- The session compiled 360 shader variants (uam average 400 -> 1050 ms), 3 code blocks (hw45: 2); the render thread
  took blocking compiles itself (nv50_ir in its stacks), 52-98 ms a frame until the end (32-45). Most of the override
  shaders' run-time variants carried no 950-957: the pipeline's generic (sasrt_words zero) while its own was built, and
  plume's generic variant kept 950-957 (not in genericDrops), so each new one compiled on the drawing thread. Per pixel
  the lighting shaders did not change (6C05F76B 7.5 -> 7.8 ns/px): still the generic code. The PC uam's instruction
  counts price 6C05F76B's old code at 2.8 ms for 0.37 M pixels at 768 MHz (measured 2.78): ALU-bound, so the folded
  variants (509 instructions) should show once they are the ones drawn. The SD's DKSH cache grew 2.2 MB (kept).
- Memory: the GPU region 982 MB with 353 MB free in 41 ranges, the heap at 11 MB (critical): ~1,000 textures released
  every 10 s by the reserve rule, image chunks given back 800 times (each made again: makeBlock + nvMapCreate 4.5 % of
  the render thread's link-register samples, ReadLevel 7.3 %). 4,005 of 4,837 prebuilt pipelines unused, none given
  back: ReleaseIdlePrebuiltPipelines is declared but was never called in this tree.
- hw47: (1) genericDrops takes 950-973 (the generic variant reads the same words from the constants); (2) the governor
  calls ReleaseIdlePrebuiltPipelines; (3) diagnostics: every memory block's GPU range recorded (live and the last 512
  destroyed), and at a queue failure the blocks around info[3]:info[2] and info[1]:info[0] logged, plus the bind trace
  (now 4,096 binds; banjo_deko3d_bind_trace on in the SD's toml).
- hw46b (2026-11-18 03:19-03:28; hw45 NRO, hw46's overrides, the DKSH cache warm from hw46; no crash): 54 compiles.
  20-25 fps around the world, render thread 22-30 ms (hw45b 35-66), GPU 40-43 ms: the GPU is the limit. Per pixel:
  6C05F76B 7.5 -> 5.6 ns/px, 610E7809 7.7 -> 6.2, D51046C5 2.0 -> 1.3, 39DBD733 2.0 -> 1.3, E3DCF3E1 5.4 -> 2.7. The
  folds cover nearly every hot shader there (the others 0.43 ms a frame). Profiled frames (36.7 ms): pixel-shader draws
  at 1280x704 15.0, 1280x720 5.1, 640x352 2.0; EDRAM copies ~9.6 (colour hand-over: per 10 s 3,405 not drawn, 2,497
  drawn after all because a draw writes the target again, 4,174 partial resolves into another size, 908 format or kind:
  copies near memory bandwidth, inherent to the 360's resolve rules); shadow maps ~0.9.
- hw47 built and on the SD (fc4-nx.hw47.nro, renut_hw47.elf; the new functions are inlined: the strings are in it).

## Console run hw47 (2026-11-18 04:33-04:38) and hw48: no crash; the tester package with a shader compiler NRO
- hw47 (out/switch_runs/hw47, 23 captures): no crash, no queue failure. 4,840 of 4,895 prebuilt pipelines given back
  unused (hw46: none); textures released by the reserve rule 436-568 every 10 s (hw46 ~1,000); 113 compiles. 19-25 fps,
  render thread 21-37 ms, GPU 42-51 ms in that area: the GPU is the limit. sasrt_gpu_gpr_cap stays off (measured
  slower: spills).
- The user: no installer; the testers get the NRO folder, a second NRO compiles the shaders on their console, and
  findings are combined. hw48:
  - sdk filesystem_posix.cpp: on the Switch, shader_compiler.txt beside the NRO names the folder it works on (first
    line; empty: /switch/fc4-nx): GetExecutableFolder() returns it, so settings, game_root, shaders, caches and logs are
    the game's. hbmenu lists one NRO a folder, hence switch/fc4-nx-shaders/fc4-nx-shaders.nro.
  - ShaderCompilerMode() (the file beside the real executable): background compile share 100 %, 3 prebuild workers;
    ShaderCompilerTick (the governor's tick, every 10 s) logs "[shader compiler]" progress and, once every listed
    pipeline is built (or waits for shaders no level loaded) and plume has no compile queued (twice, after a minute),
    writes shader_compiler_done.txt beside the NRO and exits (every cache record is flushed as written).
  - tools/merge_pipeline_lists.py (testers' pipeline_list.bin files, one record each), tools/make_beta_package.py (the
    two folders, the NACP name "Far Cry 4 shader compiler", the override shaders, the merged list, licences,
    docs/beta-readme.txt as README-BETA.txt). The package holds game-derived files: testers only, not the repository.
- hw48 built (fc4-nx.hw48.nro, renut_hw48.elf) and on the SD: switch/fc4-nx/fc4-nx.nro, and switch/fc4-nx-shaders/
  (fc4-nx-shaders.nro named "Far Cry 4 shader compiler", shader_compiler.txt). The user: pack it as on their Switch,
  the smooth one and the compiling one. So the package also carries the SD's deko3d_shaders.bin (the console's own
  compiles plus hw26's PC entries that ran clean since; --no-cache leaves it out): the game runs from the first start,
  the compiler only adds what a bigger list or new overrides need. out/beta/fc4-nx-beta-20261118 (603 MB, not in git).
- hw48's compiler on the console (out/switch_runs/hw48c): it worked (72 s: 4,923 of 4,931 listed pipelines built, 10
  shaders compiled, 4,625 read from the cache; shader_compiler_done.txt written), then crashed on its exit (2345-0102,
  a thread of this process in the exception handler): std::_Exit hands the NRO back to hbloader with the game's
  threads alive, and hbmenu loads over their heap (the case rex_app.cpp's OnClosing comment describes). hw48b: the
  app sets a quit handler at start (renut_app.h: the window closed on the UI thread), so the compiler quits as a
  player does (OnClosing: the title ended, then the system closes the application). Its rex profile / stderr logs go
  to its own folder (switch/fc4-nx-shaders/logs): harmless.
- hw48c (the user: the compiler playable but focused on compiling, slower; the game version as fast as it can be,
  reading the compiler's cache): ShaderCompilerTick no longer closes anything; it writes shader_compiler_status.txt
  beside the compiler NRO every 10 s ("The pipeline list is done" once every listed pipeline is built) and logs once
  when the list is done. The quit handler of hw48b is gone. The compiler keeps its compile share of 100 % and three
  prebuild workers; the game NRO keeps 10 % of core 2 for what the cache lacks (skipping those compiles would leave
  draws on the slower generic variants, as hw46 showed). Both share switch/fc4-nx/deko3d_shaders.bin. The SD's toml:
  switch_profile_stacks off again (it cost fps); the GPU profile lines stay for the GPU round's measurement.

## hw49 (2026-11-18): where the lighting's GPU time goes, fetches hoisted in the overrides' run-time path
- The lighting shaders run in two states, all three together (6C05F76B, 610E7809, 0A05D945, per profile block): 9.0-10.5
  ns/px (hw46 02:08-02:11, all of hw47 04:33-04:38, hw48 08:12-08:18) and 5.1-6.3 (hw46b 03:20-03:28, hw48 08:19-08:21;
  hw45b's unfolded code 7.3-7.9; hw45 23:36-23:40 drew 8.5-9.4 with its two steps on). hw48 changes state at 08:18:39,
  the minute its own variants of them (950-957 constant) finished compiling in the background (08:17:51-08:20:42): the
  slow state is the generic variant (hw47's genericDrops: the words read from SharedConstants), slower than even the
  code before fetchconv. hw46b was fast from the start: hw46 had compiled the same variants on the drawing thread. In
  hw47 the draw's own variants never compiled (5 minutes); each async compile, a draw's too, rests 9 times its length
  (backgroundCompileShare 10: plume_deko3d.cpp compileWorker), about 1.8 s of uam each.
- Why the generic one is slow: every fetch is followed by its conversion block (`if` on the words), and uam keeps source
  order and schedules inside a basic block, so the 16 fetches of 6C05F76B's generic variant issue one after another,
  each after the block before it: 16 texture latencies in a row per warp (the decompile: TEXS at 5, 70, 200, 330, 464,
  517, then the shadow taps each between two SYNCs). Its own variant has one block: the 6 G-buffer fetches issue
  together, then the 9 shadow taps.
- The folded variants are not ALU-bound any more: 6C05F76B's own variant is 507 instructions, 59 GPRs, 16 fetches (2.6
  ns/px if it issued an instruction a lane a cycle at 768 MHz; measured 5.6). Register caps (UAM_BANJO_MAX_GPR, the
  console's uam source): 56 spills 512-1536 bytes a warp, 48 1.5-3 KB, so occupancy is not for free (sasrt-nx measured
  caps slower). The PWL gamma decode is 16 instructions a channel; an exact rewrite with float compares instead of
  selects is 17: left alone. The PC uam in out/deko3d_tools is a stock build (no UAM_BANJO_FLAGS strings);
  app/thirdparty/uam built with MSYS2 mingw64 gcc in a scratch folder gives the same counts for these shaders and
  honours UAM_BANJO_MAX_GPR.
- Pass fetchhoist (tools/deko3d_glsl_opt.py, not in the default): each top-level `T _n = texture*(dk_tex_bK, ...);` of
  main() moves up past the statements and blocks before it that assign or declare nothing it reads and hold no discard /
  return / output write. 6C05F76B's generic variant: the 5 screen-space G-buffer fetches issue together at the start,
  the 9 shadow taps and the size query together; 1572 -> 1564 instructions, 58 GPRs both; its own variant 507 / 59
  unchanged. glsl_opt46 -> out/deko3d_shaders/glsl_opt49 (4,695 of 5,262 pixel shaders change; 58 of the 73 overrides).
  Every listed variant of the overrides and its generic form, console-source uam: instructions -0.8 % (own) and -0.9 %
  (generic), no scratch; 5 shaders need a step of 8 registers more in some variant (10AB85EA, 4028C59B, C93EFBA9,
  D2594A37, E3DCF3E1: they keep the hw46 text), so 53 change.
- Checks: tools/difftest/tree_variants.py (glsl_opt46 against glsl_opt49 on the pipeline list's variants, each also in
  its generic form with random conversion words; shtool against _tools/ryujinx-fork/build, console-source uam,
  DIFFTEST_FLAGS 1471; sin / cos added to the harness): 566 of 566 bit-exact over 40 trials; --break (the moved fetches
  at 1.5 times their coordinates) caught 509 of 566 (the 57 others: variants where the moved fetch reaches no output in
  12 trials, most of them discarded by the random alpha-test words; every variant with real 950-957 constants caught).
- Shipped: out/shader_override_hw49 (game-derived, not in git: hw46's 74 with the 53 hoisted) -> the SD's
  shader_override/; the list (banjo_renut_shader_overrides) is unchanged. The new texts are new cache keys: the console
  compiles those shaders' variants again, and until then draws their generic variants, now hoisted.
- To measure (asked for): run the game, not the shader compiler first, in hw48's area for about 10 minutes (the profile
  lines on): the first minutes draw the hoisted generic variants (hw48: 9.2-9.8 ns/px for the three lighting shaders),
  then the console's own compiles bring back the folded ones (hw48 after 08:19: 5.4-6.3).
- hw48d (the GPU round's hw49 item 6): plume's compile worker rested 9x each async compile at share 10, a draw's own
  requests included, so the folded variants of the lighting shaders took ~6 minutes (hw48) while their draws ran the
  generic ones (9-10 ns/px against 5.6). Now a variant a draw asked for (job->background false) rests at most as long
  as it compiled (share 50); a background thread's (the prebuild's) keeps backgroundCompileShare. make_beta_package.py
  takes out/shader_override_hw49 (fetchhoist) by default.
- Measured in hw48d's two runs (out/switch_runs/hw48d, a cold cache for the hoisted texts): the lighting shaders' own
  variants (950-957) compiled in neither (their run-time variant lines: the prebuild's base and {926, 990}, 11:11:39-57;
  the second run read those from the cache), so every lighting draw ran a variant that reads the words at run time, now
  hoisted. Per profile block (11:13:40-11:20:30, both areas): 6C05F76B 4.9-5.4 ns/px, 610E7809 5.6-6.1, 0A05D945
  5.2-5.7, against 9.0-10.5 for the same variants unhoisted (hw46, hw47, hw48 08:12-08:18) and 5.1-6.3 folded (hw46b,
  hw48 after 08:19). The run-time path now costs what the folded one does: about 4 ns/px less on ~0.8 Mpx a frame,
  ~3 ms a frame wherever a draw's own variant is not compiled yet (every tester's first visit). The folded code is
  unchanged, so the steady state is as before. (hw48d's section calls the tail's 6C05F76B folded: it was this variant.)
- Not helped by the hoist: 77D26809, B00E34F2, F1B3AED6 and 5ACAF337 in hw48d's heavier area (11:13:40-11:16:10) at
  15-24, 15-23, 20-25 and 8.2-8.6 ns/px ran their generic variants too (their own compiled only in the second run,
  11:17:15-37, 5ACAF337's in neither). There the run-time conversion is ALU, not latency (console-source uam, generic
  against own): 1347 / 594 instructions, 1578 / 831, 1601 / 660, 995 / 379; registers 70 / 68, 71 / 70, 70 / 70,
  46 / 42. The cure is the draws' own variants compiled before the area (hw50's variant_list.txt); what their folded
  variants cost there is not measured yet.

## Console run hw48d (2026-11-18 11:11-11:20): both NROs faulted; a cold cache for hw49's overrides; hw50
- out/switch_runs/hw48d (play 11:11-11:16, compiler 11:16-11:20; 13 captures, 14 earlier ones in album/early08).
  Both ended in 2359-0001: the GPU channel failed (dkQueueSubmitCommands / dkQueuePresentImage aborted after it).
  Error info type 1 (MMU fault): play 00000400 00000005 F9EF9000 00000001, compiler 00000A00 00000006 01FE6000 00000001.
  info[0] is the fault's kind (fifo_intr_mmu_fault_info: type 0, a PDE fault; client 4 / 0xA, GPC T1 units: texture
  reads; hw30-hw46's 0x100, 0x700, 0xA00 the same units). The address is most likely info[1]:info[2] (0x5_F9EF9000,
  0x6_01FE6000, inside the blocks' GPU range; hw30-35's info[1] 0: near-null). hw47's lookup used other pairings, so
  the blocks around these were not logged.
- Every fault came in a run that loaded shader code while drawing: hw46 360 compiles, hw48d's play run 200 (1918 cache
  reads), the compiler NRO at full speed; hw46b (54) and hw47 (113) did not fault. plume bump-allocates programs in
  GPU-cached code blocks at DK_SHADER_CODE_ALIGNMENT (0x100) after the one before, and invalidates the shader cache
  (not L2) before the next draw; the GPU prefetches up to DK_SHADER_CODE_UNUSABLE_SIZE (1 KiB) past a program's end,
  so a program written there could be fetched from lines cached before it was written: stale code, texture reads at
  stray addresses.
- Frame rate: the SD had hw49's overrides (fetchhoist, new text) but a cache compiled for hw46's, so every variant
  compiled again in the play NRO: 200 compiles (avg 858 ms), 6,146 draws on the generic variants, 15 draw waits
  (12.9 s); 10-20 fps, render thread 35-87 ms (the compile thread at up to 50 % of core 2 moves game threads onto
  core 1), GPU 50-68 ms. The tail (11:14:30-11:16:15, compiles done, a heavier area than hw47's): GPU 52 ms; main
  pass 30.3 ms (50D2DE53 3.0, 77D26809 2.6 at 20 ns/px, 5ACAF337 2.5, 6C05F76B 2.4 at 5.3: folded, 86AF0088 2.4),
  1280x720 passes 5.3, colour resolves 5.0, depth resolves 2.1, colour to depth 2.2.
- hw50: (1) each program starts 1.25 KiB past the end of the one before (plume loadCode); (2) the fault's kind and the
  blocks around info[1]:info[2] are logged; (3) variant_list.txt beside the pipeline list: every variant a run makes
  (shader name, stage, the constants that differ from its defaults) is appended every 10 s; the shader compiler NRO
  queues each listed variant whose shader a level has loaded and the cache lacks (Deko3DVariantListTick, every 5 s,
  48 a tick), and its status file counts them. The package ships the union of testers' lists.

## Console run hw50 (2026-11-18 23:50-00:05): no fault in either NRO; the tester beta
- out/switch_runs/hw50 (compiler.log, play.log, 23 captures). The compiler NRO first (6 min; the variant list did not
  exist yet, so it listed 0 and wrote 2,929 variants), then the play NRO (8.5 min, read 2,929 variants of 903 shaders).
  No GPU queue failure, no crash report (hw48d's two runs faulted at 4-5 minutes). The play NRO compiled 17 variants
  and read 2,320 from the cache in the background.
- Play NRO in the world: 14-27 fps, mostly 17-23; GPU 30-46 ms; render thread 23-63 ms, which follows the draws: about
  1,100-1,300 draws a frame cost 40-50 ms (35-40 us a draw), 400-700 draws 23-28 ms. Both are above 33 ms: next, the
  render thread's cost per draw and the GPU's main pass (30 ms of 52 in hw48d's tail).
- Not yet run on the console: the compiler NRO building listed variants its cache lacks (the list was empty at its
  start). The beta package ships the list with a cache that already has those variants.
- Tester beta: out/beta/fc4-nx-beta-20261119(.zip) (hw50 NROs, hw49's 74 overrides, the SD's DKSH cache, 4,991
  pipelines, 2,968 variants). For testers only (game-derived files).

## The port's options in the game's own menu (2026-12-22, app/src/fc4_options.cpp)
- Tiles: a page (20 bytes: type at 4, rows at 12) has rows (32 bytes: title text 16, most 20, tiles 24) of tiles (20
  bytes: type 4, index 8, text 12, picture 16). sub_82D3A960(page, type) copies one from the game's data: 11 the pause
  menu, 0 the title's Game Profile, 13 the map editor's. "SWITCH NX SETTINGS" is a tile of type 69 (the editor's user
  options) added to that copy; sub_82D30BE0 hands a tile to the screen, sub_82E5B380 stores its values (the name last
  but one). tools/fc4_gdb_tiles.py prints the running game's.
- CFCXOptionsUI (vtable 820A1198) builds an options page per category; the tile's is sub_82FECC98 (page 6), its changes
  come to sub_82FCB5E8(this, id, value, profile) when the page is left. Rows: sub_82E62A28(name, description, id, current,
  choices, enabled); texts are UTF-16; a list of one choice shows as "undefined". Ids are the game's up to 99, ours from
  900.
- **A hook of a function the generated code calls directly needs tools/direct_calls.py --redo** (app/generated): else the
  calls go to __imp__sub_X past the hook, without a word. Functions the hook file only calls are named __imp__sub_X there,
  or their calls all over the game become weak too.
- MSAA: FC4 draws to no multisampled target; msaa_level does nothing (its row is taken out of the overlay menu).
- The camera multiplies its angle by FOVScaleFactor ([8423AC34] + 60) every frame (sub_826D9D40): fc4_fov.
- sys-clk: the first byte of its context is "enabled"; switched off, it takes overrides without an error and changes
  nothing.

## 3D resolution changed in play (2026-12-22)
- Black but for the top lines, in some directions only, after a change in play. FC4 binds headers of 1280x16 for passes of
  1280x704; the size its targets must reach was learned by view shape and scale, and a new scale could not learn it again
  (more than twice the header's size is refused). kViewShapeMask is without the scale now. Checked: six heights from the
  pause menu, eight views each.

## The logo videos at the start (2026-12-22, app/src/fc4_boot.cpp)
- Stock 1020 / 460.8 / 1331, fps per 10 s: 20.6 / 28.8 / 24.6 before, 29.7 / 30.0 / 29.6 now (development build, log_level
  "warn"; with "info" the first logo loses about 2, the log is written by the game's own threads).
- The frame job (a "Core_0" worker) waits for the renderer's job (a "Core_1" worker, sub_828ACDE8). That one decoded the
  Bink 2 picture (up to 27 ms) and resolved the materials that load in the same seconds.
- Bink: the .bik files are KB2, 2 slices at 720p. sub_840BF350(bink, flags) decodes slices [flags & 15, + flags >> 4 & 15),
  0x100 begins the frame (sub_840BF1D0), 0x200 ends it; the claim counter is at bink + 320, the slices' number at + 324.
  fc4_bink_helpers threads take slices. When a frame is late the game decodes two pictures in it, so it fell behind fast.
- Material parameters: sub_827BD528 looked for every parameter in all 177 shader parameter layouts (list at 8423AFD8):
  168,000 calls of 18 us in 8 s. One index (fc4_parameter_index) finds them; checked on the console against the search:
  163,840 calls, 436,018 found, none different. It serves the materials that stream in during play too.
- GDB cannot watch the start: the runtime maps guest memory from its fault handler and the stub stops at every fault for
  ever. The port's sampler (switch_profile_stacks) and prototype_kernel_wait_census do; put the keys above the toml's
  first [table].
- fc4_clock_*_mhz = 1020 / 460 / 1331 holds stock clocks for a bench whatever the player's overlay says; the overrides
  found are put back on release.

## Village at stock clocks (2026-12-22; CPU 1020, GPU 460, memory 1331)
- PGO + LTO trained on the user's own play: 17.6 and 17.8 fps, the build before 17.8. No gain.
- The threads of cores 0-2 use 281 % of 300 %: about 157 ms of CPU a frame there, 30 fps allows 100.
- Shadow casters below 8 % of the map left out (game: 2 %): 603 -> 384 shadow draws, 18.2 -> 18.9 fps.

## Console run train1 (2026-12-22, the user, the PGO training build)
- About 8 minutes (walking, driving, the paraglider); crash 2359-0001 at the present: the GPU channel had failed. The
  dump of every 2 minutes survived. ninja does not see a new profile: the use step needs a fresh build folder.
- Not fixed: a warm light over shaded walls ends at a vertical line, x = 224 of 1280, in the village's stairs.

## The single black frames, and the light tiles (2026-12-23)
- **Black frames** (one frame, at every resolution, more often while the world loads): FC4 resolves its lit scene twice into
  the same texture, from its 2_10_10_10_FLOAT view and from a second, 16-bit view of the same EDRAM, whose surface it makes
  on its heap and frees right after. SyncColorViewLocked carries the scene over into the second view if the surface's format
  is 0x36. The render thread read that header late: in 4 of 4 caught frames its format word was 00000007 (1A2001B6 in every
  good one), nothing was carried over, and a cleared image was resolved over the scene. Now each draw, clear and resolve keeps
  the headers of its surfaces as they were when the game made it (banjo_renut_heap_surface_headers; before: only surfaces on
  a stack). The same run: 3 black frames before, 0 after (3,600 frames).
- Not the cause, measured in the black frames: shader variants (none swapped in, compiled or read), the tile lists' buffer
  (179 KB free, no list dropped; sub_838B6DE8 drops a list that does not fit), the tile grid, the images' growth.
- The recorder: banjo_renut_diag_black_watch = true (development build), black_<n>.txt and .ppm beside the game.
- **Black 16x16 tiles and patches without haze** (looking up and down, turning, the sleeves at the lower edge): the game lights
  each tile only within the depth range of a grid that is 3 frames old here. Checked on a clip: a patch without haze lay
  where the hut had been 3 frames before (4 frames, within one tile). banjo_renut_readback_grid_open = 2: every tile reaches to
  the grid's farthest, empty tiles are lit; a farthest that the GPU flushed to 0 (the arms) counts as near. Cost in the
  village: none measured (52.1 ms on, 52.2 off).
- **The cutscene after loading a save**: 13-14 fps at stock, GPU 70-78 ms (village 52). Two lighting shaders, C240E19B and
  56B2C93B (33 fetches, ~20 ns a pixel), take 14.4 ms there and 2.5 in the village.
- Done the same day: 21 more overrides (glsl_opt49 texts, banjo_renut_shader_overrides; in play they were never hot). Own
  variants 2,021 -> 523 instructions (C240E19B). Cutscene GPU 70.1 -> 58.8 ms, 13.4-14.2 -> 15.9-17.0 fps at stock once the
  console had built them (100 s of uam, once). Checked with tools/difftest/own_variants.py: 112 variants bit-exact, 13
  rounding only (6e-8 at most); B8ED5CB8B92A02BD differs in a third of the trials in every variant and was left out: do not
  ship its glsl_opt49 text. tree_variants.py is only for passes without constants: it leaves the words random.
- **The loading screen (KYRAT)**: 17-22 fps, GPU 45-58 ms. PS ECF970E2 (the UI) draws 9.5 Mpx a frame there, ten full
  screens blended over each other, 15.9 ms; the 3D scene is still drawn behind it.
- **The mist, done (2026-12-23)**: ECF970E2 and 5B04883C (the UI's two shaders) carry sRGB's encode and decode curve in their
  literals and apply one after the other: x stays x (1.2e-7 / 2.3e-7 at most over 18 variants, own_variants.py --literals).
  tools/ui_curve.py leaves the pair out and writes the Xenos gamma decode as the largest of its four lines (every float in
  0..1 gives the same bits: --check). 156 -> 90 instructions, 16 -> 4 of them MUFU, 1.67 -> 1.04 ns a pixel. Loading screen
  49.9 -> 38.1 ms of GPU, 17-22 -> 24-27 fps. Overrides only (out/shader_override_1223), no key.
- Dead end: every shader's literals as GLSL constants (tools/fold_literals.py, 288 registers in 82 of the 94 overrides):
  78,705 -> 79,136 instructions over 188 variants. uam gains nothing from them.
- **KYRAT was drawn twice a swap (2026-12-23)**: sub_828ECB20 draws the views of renderer + 1184 (224 bytes each, count in
  + 1188 >> 14) through sub_828EC960; during a load two of them have the same screen (state + 3344) and size, so the 3D
  pipeline on an empty world, the opaque cover and the mist all ran twice and the second drew over the first. One view in
  play and in cutscenes. fc4_skip_hidden_views: the first one's draws and resolves at 1280 / 640 wide are not replayed
  (g_view_hidden, set by queue items around the view). At stock: 17-22 -> 26.6-29.2 fps, GPU 44-58 -> 22 ms a frame; the
  load itself about 4 s shorter (31 s, one run). GPU profiles are sampled every 8th frame: a rule on frame & 7 fools them.
- **The black start**: LoadCache sought to each of the 14,793 records of deko3d_shaders.bin: 8.35 s. The base's index
  (deko3d_shaders.bin.idx, renut-nx's), lost when the beta renderer was restored: 2.8 s for the walk that writes it, 29 ms
  from the next start on.

## A new game played through, and the effects of the whole game (2026-12-23)
- **The session** (stock clocks unless said; bus, dinner, palace, escape, drive, forest, avalanche, Banapur; 50 min). fps and
  what limits: dinner 7-9 (GPU, 120 ms), palace 15-18 (CPU), run to the car 8-10 (GPU, 114 ms), drive with shooting 9-13 (CPU,
  the GPU never waited for), forest 13-17 (GPU), avalanche 10.6-12 (GPU), arrival in Banapur 8-9 (GPU, 105 ms), the new
  save's village 14.5-15 (CPU). No slowdown over time.
- **Why the scenes are slow**: character lighting shaders that were never trimmed (878B41D6, 0782817E, 5D002EEE and others,
  3,300-5,900 instructions, 47-61 ns a pixel).
- **Trimmed for the whole game**: the glsl_opt49 text of 1,046 of the 6,523 shaders is in the package (deko3d_glsl.bin) instead
  of in overrides. Each was compared with the old text (own_variants.py): exact or rounding only. 26 differ and keep the old
  text (5 of the first 159, 21 of the 876 of the lighting family). The variants are built on the PC beforehand:
  tools/deko3d_variant_cache.py from the console's pipeline_list.bin (variant_list.txt lacks the constants only the trimmed
  text knows, 951), and with --predicted the likely ones of scenes not played yet: 34,291 variants, 488 MB, none failed.
- **Measured at stock, trimmed and prebuilt**: arrival 10.7 -> 13.2-13.4 fps (93 -> 73-75 ms); palace cutscene 67 -> 59 ms,
  16.8 fps. In play nothing changed: palace 21.5 -> 21.3, village 19.9 -> 20.8, mission 20.4. The console built no variant in
  any of the runs.
- **What those runs do not show**: pt-avalanche loads into the arrival's cutscene, so the avalanche was not measured; the
  drive's run stood on a tutorial page; both village saves start at the same spot. Dinner, run to the car, drive, forest and
  avalanche have no value with the new package yet.
- **Unread resolves** (fc4_waste_census): 1.2 ms a frame in the village, mostly the water's copy. Not worth a change.
- **Open: light blocks**, black (palace beam, door) and white (gunfire), on the 16-pixel tile grid, in the outline of a
  spotlight's cone. Not reproduced from a save, also not with the user's settings. Ruled out: the tile lists' buffer. Less
  likely: readback_grid_open = 2 (no difference switching it in the palace, but no block appeared either way); the generic
  variants (all that were checked were exact). Next: fc4_diag_capture at the moment a block shows.
- **Open**: coloured 16-pixel strips for two frames on the bus; the helicopter's shadow pure black on the bus; black deep
  water (DA303EE2).
- **Debug settings** (fc4_debug_menu, app/src/fc4_options.cpp, README): both sticks pressed in five times show them at the end
  of the FAR CRY 4 NX page; fc4_diag_capture logs the next two frames' draws on L3 + R3. Compiles and links (n20), NOT tried
  on the console yet.
- **Prepared, not measured**: fc4_diag_early_all (wrong picture: what hidden surfaces cost; 3.4-6.4 world layers a pixel in the
  village) and the game's static shadow cache (fc4_diag_config_poke = "1908=1").
- **Saves**: not compressed; bytes 8-19 are x, y, z as big-endian floats, with little-endian copies further back. A teleport
  by save has not been tried.

## Copies the GPU does not need (2026-12-23, after the new game)

In-run A/B at stock (3-4 s a side); each has an off switch and falls back to the copy as before.

- **fc4_restore_swap** (A/B 254): the scene depth kept for the restore is the image itself, swapped, not two copies. Village
  43.6 -> 41.4 ms, +1.0 fps; forest 61.5-61.9 -> 59.3-60.0 ms. Some 4,000 swaps a run: 30 copied after all, none repaired,
  none dropped.
- **fc4_stencil_copy** (A/B 255): the half-resolution depth and stencil in one pass and one raw copy, not up to nine passes.
  Village 42.2 -> 41.3 ms; forest 59.7-60.3 -> 59.3-59.4 ms. fc4_diag_stencil_check: 80 comparisons, 0 pixels different.
- **fc4_shadow_direct** (A/B 247): the sun's three 768x768 parts drawn straight into a second atlas, swapped when complete.
  Village 42.6 -> 41.8 ms (six pairs, 0.6-1.0). 2,730 atlases, no part copied or put back.
- **fc4_cover_take** (A/B 249): a copy whose source the next draw covers whole is not made; the image is handed on. Which draws
  cover: 20 vertex shaders with a plain scale and offset, corners computed on the CPU, and the GPU's own count of samples equal
  to the target's before the pattern counts as known. Village 40.6 -> 40.2 ms (0.2-0.4). fc4_diag_cover_check: 192 counted
  again, 0 wrong. (Six pairs: 42.1 -> 41.8.)
- **Dead end: leaving out the scene copy nothing reads** (was fc4_skip_unread_copies): in the village and at the mission only one
  whole-screen copy a frame is drawn at once in play (the biased 2^-5 one) and it is always read; 14 pairs, +-0.05 ms. Out again.
- **Dead end: the half-size copy with a shader for that size** (was fc4_box2): -0.2 ms, within the noise. Out again.
- **Dead end: the depth of the solid draws first** (was fc4_depth_first): the world comes in 5-11 recordings of async command
  buffer calls (QueueAsyncCommandBufferCall, not QueueReplay, which nothing calls here). They were held on the render thread,
  the solid draws of all (175-236 of 223-297) drawn depth-only with their own vertex variants, then all replayed. The picture was
  the same, but the GPU took MORE: village 43.5 -> 46.2 and 40.4 -> 42.1 ms, mission 46.1 -> 48.4 and 49.6 -> 51.9 ms. The second
  pass over the geometry costs more than the hidden pixels. Out again; the patch: out/swarm/depth_first_and_unread.patch (local).
- **How the world pass uses the stencil** (from its census): nearly every draw tests NOTEQUAL on bit 0x40 (the hands and the
  weapon, 18 draws that write all bits) and replaces 0x8F or 0xBF; GEQUAL depth, depth write, all channels, no blending.
- **Runs g2 and g3 say nothing about shadows and covers**: the numbers 251 and 252 used there also switch the record slots
  (command_buffers.cpp) and the tile grid's empty tiles. 245-249 are free.
- **Dead end: the game's static shadow cache** (fc4_diag_config_poke = "1908=1"): forest 46.8 -> 47.6 ms, village 45.0 -> 44.0 ms.
- **Dead end: fc4_diag_early_all**. The forest run never left the title screen; the village one drew with variants that are not
  prebuilt and with solid leaves. It says nothing about what hidden surfaces cost.
- **The CPU is not the limit in the palace, the forest and the village** (fast build v15, p1 runs, tools/profile_by_thread.py):
  the busiest thread averages 38 / 36 / 54 % of a core, no function above 4 % of all. The drive with shooting is not measured.
- **"no kept image fits ... the depth decoded from a view without its words"**: 64 a run, all while starting and loading (also in
  the new game's session, 13:22, before its clips): not the light blocks' cause.
- **World pass** (1280x704): 17-20 ms a frame for 3.1-4.5 Mpx shaded on a 0.9 Mpx picture.
- **Arrival** (tour v1, all of the above on, against t5): 51.0 -> 46.1 ms of GPU a frame; copies 11.1 -> 8.7, depth/colour
  conversions 2.7 -> 0.5. Forest 46.8 -> 45.5 ms (other route).

## Open: a crash while a save loaded (2026-12-23 18:12:15, n25, the mission's save)

- Atmosphere report 02618608335, 2168-0006: libnx's mutexLock broke because svcArbitrateLock refused to wait: KickOff_hook ->
  LastCallback -> g_mutex (guest/callbacks.cpp). The lock held a waitable-looking owner that the kernel did not accept; the
  result is not kept. The render thread was idle; the lock's neighbours in memory are single counters. Seen once in some twelve
  loads of today's builds; the older reports (n1: a memory fault; train: dkQueuePresentImage) are others. Cause NOT known; no
  change of today touches threads or this lock, which does not rule them out.
- __wrap_svcArbitrateLock (sdk/src/ui/switch_perf.cpp, from n31): the first refusal is written to rex_crash.log with the owner,
  whether that thread exists, what the lock holds and the result. Two more loads of the mission's save (n31, n34) were clean.
- tools for it: out/swarm/bin/atmo.py REPORT ELF lists every thread of an Atmosphere report by name.

## The evening's build and the cutscene lights (2026-12-23)
- **Fast build v16 (85c38c68) against v15 (6af89d74)**, stock clocks, one run each, 10 s lines of two views: village 20.8 -> 22.4
  and 21.6 -> 24.4 fps (GPU 47.9 -> 42.9, 45.9 -> 40.5 ms), mission 19.7 -> 22.1 and 19.3 -> 20.4 (GPU 50.7 -> 43.3, 51.7 -> 48.8).
- **FSR (banjo_renut_upscale_filter = 3) costs nothing at 720 lines**: 22.3 / 24.6 fps with it, 22.4 / 24.4 without.
- **A player's settings write no log**: the Switch defaults have log_level = "off": no fc4.log lines, no rex_profile.log. A copy
  fetched after such a session is the run before it (read twice as the session's own on 2026-12-23). fc4.log also holds several
  runs: read by time. "warn" (the debug page's NORMAL) is enough for rex_profile.log (fps, clocks) and for a frame capture.
- **Cutscene cost**: arrival 63 ms of GPU a frame, palace 51-53, play 43-46. The extra is a few lights that filter a shadow map by
  hand, 25 single samples a pixel (5D002EEE, 79EC361C, 6443F00A: 13-21 ns a pixel; the main light, 9 samples, 6.6-6.9). The maps are
  sampled by points (fc4_diag_filters_of).
- **Runs j1, j2, k2, k3 and k4 say nothing about the new lights**: their variants were not in deko3d_shaders.bin. The console took
  9-14 s to compile each, and drew the generic form (2,400 instructions, not 740) meanwhile. Two different rewrites both came out
  43 % slower in the palace, which gave it away. k1 (the original text as a file) equals the package. Any new shader text: build
  its variants on the PC first (tools/fc4_forms.py --cache), and read "uam N compiles" in the log before believing a number.
- **Two rewrites, not measured yet, in no build**: tools/fc4_shadowsum_pass.py (four samples a fetch, summed as they arrive; the
  palace light 84 -> 72 registers) and tools/fc4_shadowskip_pass.py (no samples where the shadow cannot change the pixel; 612
  effects). Both only where the sum is proven. tools/difftest/gather_variants.py against the package's text: 124 and 120 drawn
  effects, none different beyond rounding; copies broken on purpose were caught.
- **3,974 of the package's 5,262 pixel shaders were never through pass_fetchconv**, 390 of them drawn so far. They take 0.2-0.7 ms a
  frame in the measured scenes; converted, their instructions fall to about 44 %. Small, but exact and for the whole game.
- **Copies left** (mission, 8.3 ms): 640x352 f10 0.95, 1280x720 -> 704 rows 0.88 at once and 0.45 after all, 1280x704 f10 0.87.
- **The natives library** (tools/natives_find.py): 284 matches, 32 sure; one is among the village's 400 busiest functions (0.1 %).
  Not worth adding for speed. The memory predictor has no rules for FC4, so it does nothing.
- **Debug page**: seen on the console (both sticks five times; the first three rows). The other three rows and what each switch does
  are not checked.
- **Teleport by save**: a copy of the village's save with the mission's position (big-endian at byte 8, little-endian once more
  further back; no checksum) loaded at the mission's spot, about 290 m away, the world and the weapon there. Far jumps: not tried.

## The light that ended at a straight vertical line (2026-12-23, the user's clips 21:23 and 21:24; found)
- **What it was**: FC4 has light regions (a house), boxes with an indirect light of their own. For each one on the screen, at
  640x352: PS C060FB03 fills a mask with 127, DEA2A339 adds 1 for the box's back faces behind a pixel and takes 1 for its
  front faces, F728A018 / 8B1C4CDD write the region's light where the mask is not 127, and the rectangle the box covers
  (multiples of 8) is resolved back into the light picture. With the box at the screen's left edge the rectangle is (0,0)-(144,
  352): left columns, the whole height, which banjo_renut_tile_handover took for the first of the G-buffer's two tiles. It
  handed the whole image over, and the destination lost what it held to the right: a left over light there, a straight edge
  on a multiple of 16 pixels. The right side was the wrong one.
- **Fix**: NoteTilesLocked (render/draw.cpp): left columns count as a first tile only when the last ones of the same width into
  the same destination were followed by the right columns from the same target, with only the clear between.
- **How it was found** (out/sd-backup/pt-shrine: the village's save at the shrine, camera -2984.3, -851.5, 271.7, then right
  stick left for 250 ms): the edge at 160, 192, 240, 272, 288, 336, 448 in seven views; banjo_renut_diag_skip_ps with
  banjo_renut_diag_skip_cycle leaves its shaders out one at a time (12, then 14 of them, one run each); [trace] resolve lines.
- **Ruled out on the way, each on the console**: a lamp's rectangle (no lamp or spotlight in the lists there), Zcull, fog and
  smoke, the light pass itself (4 draws, one shader, 44 whole rows; fc4_diag_capture now writes the tiles of each light draw).
- **How the game lists its lights**: sub_828E4EA8 fills lamps (80 bytes) and spotlights (1056), the job sub_838B8598 marks each
  tile's flags (sub_838B6098, sub_838B7498, the sun in sub_838B6330 / 6F70 / 6298), sub_838B7B50 draws a list of runs for each
  set of flags. sub_8276D6F0 is a lamp's radius: where its light is down to [+108] / [+112], less than its reach [+100].

## The cutscene flicker was the light line's bug (2026-12-24)
- The user's clip 21:55 (Sabal's scene): in seven of its nine bright frames the picture right of a straight edge is lit with the
  region mask's left over fill (0.498 squared is about 60 times the room's light); the edges are at 256, 127, 63, 16, 47, 112 and
  207, multiples of 16. Not reproduced on the console with the build before the fix (three runs of the scene).
- A colour target's image made for a hand-over (TakeImageLocked) was never cleared, other new targets are: ClearNewColourLocked.
  Likely the coloured strips on the bus; those were never reproduced.

## The game's script functions, its map and its texts (2026-12-24)
- **Lua**: 1,083 functions are registered as lua_pushcclosure (sub_82416730: function in r4) + lua_setfield (sub_82409C10: name in
  r5). TeleportEntityPos is 837BC5F0: sub_83767F28(entity id&, position&, bool) queues the game's own operation, with its loading
  screen for a long way. sub_837752F0(id&) is the local player's id, -1 without one.
- **Files**: a name's hash is CRC-64 (ISO, reflected, start 0) of the lower case path with backslashes. nbCF: a child count of 0xFE
  and a number refers to an earlier object by its number; a value's size of 0xFE is an offset back.
- **Places**: generated\worlds\fcc_main\mapobjectivemarkerslibrary.fcb has the map's 1,519 markers with place and text id; the 51
  with a spawn point are the 34 outposts, villages and safehouses and the 17 bell towers.
- **Texts**: languages\english\oasisstrings_compressed.bin: blocks of packed size, size, LZO1X; in a block a count, sorted name
  hashes, offsets, then each text's number and its UTF-16.
- **Borders**: sub_82A933F8 is the check for "Going out of bounds" each frame. After a teleport into an area the story has not opened
  its fade to black never ends (no player then): fc4_open_borders skips it, and a teleport switches that on.
- **Locked content** (Uplay rewards and others): the service sub_82C00628, asked by name in sub_82C05178; 12 bytes an entry, the
  name at 4, the flag at 8.
- **Menu tiles**: sub_82D11BD0 always hides the types 16, 19, 73 and 75. The texts have an "Offline Co-op" entry.
- **Online**: Storm (the network library) has a LAN manager (broadcast discovery, ports LanClientBroadcastPort and
  LanHostBroadcastPort) and the session has IsOfflineCoopSession; nothing of it was tried yet.

## Co-op without a server (planned, 2026-12-24)

State: with `xam_live_direct` and `guest_network` (both off by default) the game signs in, makes a session and reached
LoggedInRdy once; most starts hung or crashed just after the sign-in, in requests that need Ubisoft's connection. The three
"VIP" requests now fail at once (native/fc4_online.cpp), not tried on the console yet. No second player has joined yet.

- Sign-in states: sub_82C29270 sets them, sub_82C335D0 moves them on. The connection: sub_829B29B8, 0 without one. 321
  protocol functions then take a lock at guest address 0x60 (sub_82968598; the main thread waited there for ever).
- Direct join, way 1: the session settings' SearchIpAddress takes an address as text (port 9000 by default); read in
  sub_82FBEE60, searched in sub_82FAC2F0, with CSessionSearchIPOperation (table 8206D3A0). SearchPeerGuid may be needed.
- Way 2: an accepted Live invite. CGameInviteProvider_Live, XMessageGameInviteGetAcceptedInfo (0x00058023: fails here) and
  the notification 0x02000002. The session id's 8 bytes are ours to choose: the host's address and port can be the id.
- Next: a stable sign-in, Continue (Online), Host or Join with a code, a second player in Ryubing on the LAN, then the
  internet (the host's router has to let the friend in; the code shows the host's address).
- `fc4_diag_online` logs the steps and, after 5 s without a frame, where every thread waits.

## v17 and the installer's shader chain (2026-12-24)
- **v17** (fast build): village, Banapur, drive, avalanche with eight views each, clean and as fast as v16 or a little faster; a
  teleport to Ghale Homestead, a save there, the game restarted, the save loaded.
- **Known**: after SAVE & QUIT, CONTINUE (OFFLINE) on the title jumps back and loads nothing (v16 too, no teleport needed).
  Closing the game and starting it again works.
- **Where today's 6,523 shader texts come from**: glsl_exp through deko3d_glsl_opt.py as of 6c9aa93b (every shader), then for
  1,045 of them deko3d_expfast.py, fetchconv and fetchhoist as they are now, ui_curve.py for the UI's two and constants
  920-923 for VS D13F2239. Made again that way: 6,523 of 6,523 the same text.
- **The page's DXC is v2025.1, the PC's 1.9**: other text (`a + (-b)`, conditions turned round), the same results bit for bit
  before the passes. Pass onex (constant 926) finds its lines in the page's text and in none of the PC's, so the hot shaders
  have 20.7 % fewer instructions there, weighted by GPU time (58 shaders, 88.9 % of it). 57 of the 58 give the same bits as
  today's; B8ED5CB8 is one of the 26 fetchconv must leave alone. Not measured on the console yet.
- **The installer's package on the console (i1, i2; 2026-12-24)**: pictures right, but about half as fast as v17 with today's
  package at the same spots, also in the second run: village GPU 74 ms against 38-43, drive 98-113 against 49-56, avalanche 88-111
  against 45-52. Cause not known. To check first: the runs had none of the prebuilt variants (text hashes differ), so draws may still
  have used the generic pipelines while uam worked; measure again with the page's variants prebuilt (out/swarm/bin/mkcache.py,
  out/shader_work/chain_page). Not to be released before that is settled.

## A smaller install (2026-12-24)

- **Voices**: at its start the game tells its edition by sound_mexican/german/russian.dat (sub_8241FD48) and takes every voice
  of that edition as present. `app/src/native/fc4_voices.cpp`: a voice without its sound archive is not offered; the texts
  stay, the voices are English. The installer leaves an empty sound_mexican.dat for the check. About 0.35 GB a language.
- **Doubles**: 58,439 files of worlds/multicommon (525 MB) are in worlds/fcc_main too, same name, same bytes (all compared).
  Every open archive is asked in turn until one has the name (sub_8245BDC0, sub_8245B4B8 for one archive), so the installer
  leaves multicommon's copies out. Single-player does read multicommon: it cannot go as a whole.
- fcc_main.fat has 55 sub-indexes after its main entries (a count, then 20-byte entries, 142,298 in all; 8 bytes before the
  first): `tools/fc4_dunia_fat.py` reads only the main index. Without them 796 MB of the .dat look unused; they are not.
- What else could shrink: sound.dat and the voices (XMA inside, 1.9 GB with English) to Opus, the Bink movies (about 0.4 GB) to
  H.265. The worlds are LZMA already.
- `masseffect_io_warning_ms = -1` logs every read. Ryubing 1.3.272 now overflows its own stack about when the title should
  come (KThread.GetThreadName), with the full game too.
