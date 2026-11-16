// fc4-nx (2026-11-10, banjo_renut_color_to_depth): see edram_transfer.cpp.
#pragma once

#include <cstdint>

namespace renut::gpu {
struct HostSurface;
// Before a depth target is bound: if a 32-bit colour target over the same EDRAM was written after it, the depth and
// stencil become that colour target's words (as on the console, where both are the same memory). Caller holds the
// render lock; the framebuffer bound before is unbound.
bool ColorToDepthBeforeBindLocked(HostSurface *depth);  // true: it drew (the bound state is gone)
// Whether ColorToDepthBeforeBindLocked would draw now (fc4-nx 2026-11-10: a depth hand-over is settled before it).
bool ColorToDepthDueLocked(HostSurface *depth);
// fc4-nx (2026-11-12, hw28, banjo_renut_color_to_depth_stencil_bits): the stencil bits the game's draws can set or test
// (RB_DEPTHCONTROL with RB_STENCILREFMASK / _BF, each new pipeline key) and its clears' values: the colour-to-depth
// transfer draws the stencil passes of those bits only.
void NoteStencilState(uint32_t depth_control, uint32_t ref_mask, uint32_t ref_mask_bf);
void NoteStencilClear(uint32_t value);
// fc4-nx (2026-11-13, hw29b): the same state, per depth target (HostSurface::stencil_needed_bits).
void NoteStencilUse(HostSurface *depth, uint32_t depth_control, uint32_t ref_mask, uint32_t ref_mask_bf);
// fc4-nx (2026-11-16, hw36): banjo_renut_diag_alias_writers.
bool AliasWritersOn();
} // namespace renut::gpu
