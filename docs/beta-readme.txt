Far Cry 4 for the Switch (FC4-NX) - tester beta
================================================

You need: a Switch running homebrew (Atmosphere, hbmenu), an exFAT SD card with about 9 GB free, your own Far Cry 4
disc (Xbox 360), and sys-clk for the intended clocks (the game asks for CPU 1785 / GPU 768 MHz; without sys-clk it runs
at the stock clocks, much slower).

1. Copy the "switch" folder of this package to the root of the SD card (it adds switch/fc4-nx and switch/fc4-nx-shaders).
2. Extract your disc image and copy its files (default.xex, common.dat, common.fat and the rest) into
   switch/fc4-nx/game_root/ on the SD card.
Two hbmenu entries, one game folder (switch/fc4-nx), one shader cache (switch/fc4-nx/deko3d_shaders.bin):

3. "Far Cry 4" is the version to play: everything set for the most frame rate. It loads its shaders from the cache
   (the package already holds the shaders compiled on a Switch, so it runs smoothly from the first start). A shader
   the cache lacks is compiled slowly in the background, on a sliver of one core, so play stays smooth; until it is
   there that draw uses a slower general version of the shader.
4. "Far Cry 4 shader compiler" is the same game, playable, but focused on compiling: it builds every shader in
   switch/fc4-nx/pipeline_list.bin that the cache lacks and every new one you meet, at full speed. Expect a lower
   frame rate while it works. It also builds every shader variant in switch/fc4-nx/variant_list.txt (the versions
   of each shader that draws ask for) once a level has loaded that shader, so start a save and stand in the world
   until the status file says done. Use it after installing a new package (new optimised shaders, bigger lists) and
   for exploring new areas; then play with "Far Cry 4", which uses what it compiled. Its progress is in
   switch/fc4-nx-shaders/shader_compiler_status.txt ("The pipeline list is done" when the list is finished). It does
   not close by itself: quit it as you quit the game.

What to expect (beta, 2026-11-19): native 720p with the game's own look; menus at 30 fps, the open world at about
17-25 fps (both the GPU and the drawing thread are still above the 33 ms a frame that 30 fps needs; work goes on).
The first minutes in a new area can stutter while shaders compile. Crashes: send the crash report and the log.

Settings: switch/fc4-nx/katamari.toml (written at the first start; the comments explain each one).

Sending findings back (this is how the shader work of all testers gets combined):
- switch/fc4-nx/pipeline_list.bin and switch/fc4-nx/variant_list.txt: every pipeline your game built and every shader
  variant its draws asked for (shader names, render states and numbers, no game data). The lists of all testers are
  merged so the next package's compiler builds every area's shaders and variants before anyone plays there.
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
