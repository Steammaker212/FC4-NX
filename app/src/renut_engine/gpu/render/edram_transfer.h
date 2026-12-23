// fc4-nx (2026-11-10, banjo_renut_color_to_depth): see edram_transfer.cpp.
#pragma once

#include <cstdint>

namespace renut::gpu {
struct HostSurface;
struct HostTexture;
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
// fc4-nx (2026-11-16, hw37, banjo_renut_color_to_depth_copy): at each colour target a draw writes (after its write_seq):
// a draw of banjo_renut_depth_restore_ps writing all four channels of its one target, alpha test off, sampling one
// depth resolve's words (BindEffects::depth_words of the bound slots, texture_mask's bits) is noted on that target.
struct BindEffects;
bool RestoreCopyOn();
bool RestoreSwapOn();  // fc4-nx (2026-12-23): fc4_restore_swap and its A/B (254)
bool RestoreImageCurrent(const HostTexture *t);  // its restore_image is its last resolve's
bool SnapshotRestoreDepthLocked(HostSurface *surface, HostTexture *dest);  // render/draw.cpp
void RestoreSwapConsumeLocked(HostSurface *depth, HostTexture *t);  // render/draw.cpp: the image given to 'depth'
bool RestoreSkipOn();  // fc4-nx (2026-11-17, hw41): banjo_renut_restore_skip_draw and its A/B (238)
bool IsRestorePs(uint64_t ps_hash);  // banjo_renut_depth_restore_ps lists it
void NoteRestoreDraw(HostSurface *color, uint64_t ps_hash, uint32_t mask, uint32_t color_count, uint32_t alpha_func,
                     const BindEffects *fx, uint32_t texture_mask);
} // namespace renut::gpu
