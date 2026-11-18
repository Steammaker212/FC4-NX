Far Cry 4 for the Switch (FC4-NX) - tester beta
================================================

You need: a Switch running homebrew (Atmosphere, hbmenu), an exFAT SD card with about 9 GB free, your own Far Cry 4
disc (Xbox 360), and sys-clk for the intended clocks (the game asks for CPU 1785 / GPU 768 MHz; without sys-clk it runs
at the stock clocks, much slower).

1. Copy the "switch" folder of this package to the root of the SD card (it adds switch/fc4-nx and switch/fc4-nx-shaders).
2. Extract your disc image and copy its files (default.xex, common.dat, common.fat and the rest) into
   switch/fc4-nx/game_root/ on the SD card.
3. Start "Far Cry 4" in hbmenu and play. The package already holds the shaders compiled on a Switch
   (switch/fc4-nx/deko3d_shaders.bin), so it runs smoothly from the first start. A shader the cache does not have yet
   is compiled while you play (a short hitch the first time, kept for the next time).
4. "Far Cry 4 shader compiler" (the second hbmenu entry) compiles, on your console, every shader in
   switch/fc4-nx/pipeline_list.bin that the cache lacks, then goes back to hbmenu by itself (a summary is written to
   switch/fc4-nx-shaders/shader_compiler_done.txt). Run it when a new package brings new optimised shaders or a bigger
   pipeline list, or if you started without the cache. The game starts behind it: leave it at the menus. With a full
   cache it is done in a few minutes; from nothing it can take an hour (keep the console charging).

Settings: switch/fc4-nx/katamari.toml (written at the first start; the comments explain each one).

Sending findings back (this is how the shader work of all testers gets combined):
- switch/fc4-nx/pipeline_list.bin: every pipeline your game built (shader names and render states, no game data). The
  lists of all testers are merged so the next package's compiler knows every area's shaders.
- switch/fc4-nx/fc4.log from a run, with the area and what you did, and any crash report from atmosphere/crash_reports.
  The log is off by default; for test runs add these lines to switch/fc4-nx/katamari.toml (they cost a little speed):
      log_level = "info"
      log_file = "sdmc:/switch/fc4-nx/fc4.log"
  and for the per-shader GPU times (docs/shader-contributor-guide.md):
      renut_gpu_profile = 30.0
      banjo_renut_diag_gpu_shaders = true
      renut_gpu_profile_counters = true
- Clips or screenshots of anything that looks wrong.
- Shader optimisers: docs/shader-contributor-guide.md in the repository (github.com/Steammaker212/FC4-NX).

This package is for testers. It holds files made from the game, so do not upload or share it publicly.
