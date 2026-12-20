// From bejeweledblitz-nx's app/src/cpu/hot/h_8230B9D0.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
// h_8230B9D0.h: hand-written native of sub_8230B9D0, the game's "did the render target change" test, made for every
// sprite: s = D3DDevice_GetRenderTarget(this->[364], 0) (an AddRef), the result is s != this->[288], and s is released
// again (D3DResource_Release). Reference: app/generated/hot/n_8230B9D0.h (docs/hand-natives.md). The user's console
// profile (2026-10-29), a game's main thread: the function 1.0 %, Renut's GetRenderTarget hook 0.9 %, and part of
// AddRefResource 1.5 % and the Release hook 1.1 % (atomic read-modify-writes on the surface's count, two a sprite).
//
// Optimisation: with Renut's renderer (both calls are Renut's hooks then, renut_engine/gpu/d3d/hooks/state.cpp and
// resource.cpp), the render target is read from the device as the GetRenderTarget hook reads it (the device's
// RenderTargets[0], d3d.h kDeviceOffsetRenderTargets 0x3148), and the AddRef / Release pair is left out: it adds 1 to the
// surface's count and takes it off again.
// Audit:
//   - the hooks run through rex::ppc::HostToGuestFunction, which writes only ctx.r3 (their return values); the copy
//     overwrites both returns (r3 = the result at the end), so the pair's only effect is the count's +1 and -1;
//   - the pair is left out only when the count (big-endian word at s + 4) is at least 1: then AddRef's texture-level
//     branch (count becoming 1) and Release's destroy (count reaching 0) cannot run, and the count ends as it was. A
//     count of 0, no surface (the copy's error path, sub_823043A8), or another renderer: the copy runs, calls and all;
//   - the registers end as the copy leaves them on its path (s != 0, so r30 = 0 and the release is made): r3 = r11 =
//     the result (1 changed, 0 same), r4 = 0 (stored for the first call), r10 = s - 1, r12 = the link register at entry
//     (stored for the first call), r1 back to its value; ctx.lr as the copy last set it (0x8230BA58, before the
//     release); the back chain store at r1 - 128 is the copy's (REX_CHAIN_STORE).
#pragma once

#include "renut_engine/gpu/banjo_renut_select.h"

// n_8230B9D0.h (the copy) is included just before this file by app/generated/hot/localized_hooks.inc.

namespace bejeweledblitz::hot::h_8230B9D0 {

inline void Native(PPCContext& ctx, uint8_t* base) {
  constexpr uint32_t kRenderTargets = 0x3148;  // renut_engine/gpu/d3d/d3d.h kDeviceOffsetRenderTargets
  if (!::banjo::renut_gpu::Active()) [[unlikely]] {
    n_8230B9D0::Native(ctx, base);
    return;
  }
  const uint32_t self = ctx.r3.u32;
  const uint32_t device = REX_LOAD_D_U32(self, 364);
  const uint32_t surface = device ? REX_LOAD_D_U32(device, kRenderTargets) : 0u;
  if (!surface || REX_LOAD_D_U32(surface, 4) == 0) [[unlikely]] {
    n_8230B9D0::Native(ctx, base);
    return;
  }
  // The copy's frame: the back chain word, r1 lowered by 128 and raised again.
  PPCRegister l_r1 = ctx.r1;
  const uint32_t ea = -128 + l_r1.u32;
  REX_CHAIN_STORE(REX_STORE_U32(ea, l_r1.u32));
  l_r1.u32 = ea;
  l_r1.s64 = l_r1.s64 + 128;
  const uint32_t changed = surface != REX_LOAD_D_U32(self, 288) ? 1u : 0u;
  ctx.r12.u64 = ctx.lr;
  ctx.r4.s64 = 0;
  ctx.r10.s64 = int64_t(uint64_t(surface)) + -1;
  ctx.r11.u64 = changed;
  ctx.r3.u64 = changed;
  ctx.r1 = l_r1;
  ctx.lr = 0x8230BA58;
}

}  // namespace bejeweledblitz::hot::h_8230B9D0
