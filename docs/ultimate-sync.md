# Ultimate base sync

The base commit this port is at, and what each sync took (docs/syncing-a-port-prompt.md in the base).

LAST: 5c5e409a (2026-12-21)

## 2026-12-21: 4618885d -> 5c5e409a (5 commits)

- Taken with the base's tools/ult_port_sync.py: 4 clean, no conflicts, no HAND files (the 5th is the merge).
- What it brings: sdk/src/ui/switch_perf.cpp (pull request 5, masagrator) opens the clkrst and ts sessions for each
  reading and closes them again, instead of holding 3 clkrst and 2 ts sessions for the whole run. Those services have
  few sessions; the Status Monitor overlay (the same author's) reads them too, and the game froze the system when it
  was opened (2026-12-20). To check on the console: open Status Monitor in gameplay.
- Nothing regenerated: no generator, post_codegen, shader translator or uam change. No prompt changed.
- Keys: none turned on.

## 2026-12-20: the ultimate rebase at 4618885d

- 09c02196 merged the base at 4618885d; 9c9a5941 build fixes, stock clocks.
- c20d22e2 put back the hw50 (beta) renderer over the base's: the base's renderer drew FC4 with many faults on the
  console. Its renderer commits are therefore not in this port; the rest of the base is.
- The memory helpers (memory_runahead, memory_trail) are off (app/katamari_switch_defaults.toml): on three cores the
  run-ahead helper took ~69 % of core 2. FC4 has no rules of its own yet (no app/src/cpu/hot/prefetch_ahead.txt):
  docs/memory-predictor.md in the base, "Making a game's rules", needs a PC recorder build (-DRENUT_MISS_CENSUS=ON).
