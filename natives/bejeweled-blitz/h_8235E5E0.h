// From bejeweledblitz-nx's app/src/cpu/hot/h_8235E5E0.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
// h_8235E5E0.h: hand-written native of sub_8235E5E0, the game's "is r4 the render target" test: s =
// D3DDevice_GetRenderTarget(this->[184], 0) (an AddRef), the result is s == r4, and s is released again
// (D3DResource_Release). Reference: app/generated/hot/n_8235E5E0.h (docs/hand-natives.md). The twin of h_8230B9D0.h
// (the same code with another device field and the comparison the other way round); the user's console profile
// (2026-10-29) has it among the GetRenderTarget hook's callers.
//
// Optimisation and audit: those of h_8230B9D0.h (Renut's renderer: the render target read from the device as the hook
// reads it, the AddRef / Release pair left out when the surface's count is at least 1; otherwise the copy). On the
// copy's path for a surface the registers end as it leaves them: r3 = r11 = the result (1 same, 0 not), r4 = 0, r10 =
// s - 1, r12 = the link register at entry, r1 back to its value, ctx.lr = 0x8235E664 (set before the release); the back
// chain store at r1 - 128 is the copy's.
#pragma once

#include "renut_engine/gpu/banjo_renut_select.h"

// n_8235E5E0.h (the copy) is included just before this file by app/generated/hot/localized_hooks.inc.

namespace bejeweledblitz::hot::h_8235E5E0 {

inline void Native(PPCContext& ctx, uint8_t* base) {
  constexpr uint32_t kRenderTargets = 0x3148;  // renut_engine/gpu/d3d/d3d.h kDeviceOffsetRenderTargets
  if (!::banjo::renut_gpu::Active()) [[unlikely]] {
    n_8235E5E0::Native(ctx, base);
    return;
  }
  const uint32_t device = REX_LOAD_D_U32(ctx.r3.u32, 184);
  const uint32_t surface = device ? REX_LOAD_D_U32(device, kRenderTargets) : 0u;
  if (!surface || REX_LOAD_D_U32(surface, 4) == 0) [[unlikely]] {
    n_8235E5E0::Native(ctx, base);
    return;
  }
  PPCRegister l_r1 = ctx.r1;
  const uint32_t ea = -128 + l_r1.u32;
  REX_CHAIN_STORE(REX_STORE_U32(ea, l_r1.u32));
  l_r1.u32 = ea;
  l_r1.s64 = l_r1.s64 + 128;
  const uint32_t same = surface == ctx.r4.u32 ? 1u : 0u;
  ctx.r12.u64 = ctx.lr;
  ctx.r4.s64 = 0;
  ctx.r10.s64 = int64_t(uint64_t(surface)) + -1;
  ctx.r11.u64 = same;
  ctx.r3.u64 = same;
  ctx.r1 = l_r1;
  ctx.lr = 0x8235E664;
}

}  // namespace bejeweledblitz::hot::h_8235E5E0
