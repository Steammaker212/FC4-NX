// From bejeweledblitz-nx's app/src/cpu/hot/h_8232AA58.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
// h_8232AA58.h: hand-written native of sub_8232AA58, the 3x3 matrix product out(r3) = a(r4) * b(r5) (row-major floats,
// 36 bytes each): out[i][j] = fadds(fmuls(a[i][2], b[2][j]), fadds(fmuls(a[i][1], b[1][j]), fadds(fmuls(a[i][0],
// b[0][j]), 0))), as three nested loops (rows, columns, the 3-term sum from the read-only 0.0f at 0x820ECFE0).
// Reference: app/generated/hot/n_8232AA58.h (docs/hand-natives.md). 1.3 % of a game's main thread on the console (the
// user's profile, 2026-10-29). Bejeweled 3's sub_822DFF80 (bejeweled3-nx h_822DFF80.h) is the same product unrolled,
// with fused multiply-adds; this one is the loop, with separate fmuls and fadds.
//
// Optimisation: when out's 36 bytes overlap neither input, the 18 inputs are read once, nine big-endian words of each
// matrix together, instead of 54 single loads in the loop (the original reads after every store because out may be an
// input: an in-place product), and the nine results are stored together; no loop counters.
// Audit:
//   - each element is the copy's sequence: f0 = 0.0 (double(float(0x00000000))), then for k = 0, 1, 2 f13 =
//     REX_FMULS(a[i][k], b[k][j]) (f11 = a, the first operand, as the copy's REX_FMULS(l_f11, l_f13)) and f0 =
//     REX_FADDS(f13, f0); stored as float(f0);
//   - without an overlap no store can change an input, so every load of the copy reads what the first read returns;
//     the stores are the copy's (out[0..8], the same bytes) and nothing reads them in between;
//   - the registers the copy writes back end as its last iteration (i = 2, j = 2, k = 2) leaves them: f0 the last sum,
//     f11 a[8], f13 the last product, f12 0.0; r6 0, r7 = r11 = r3 + 36, r8 32 ((6 + 2) << 2), r9 b's +32 low word
//     over the upper word of b - 4 (its 64-bit start, then 32-bit updates, as the copy computes it), r10 b + 12;
//     r3-r5 unchanged; the flush mode is switched off first, as the copy does; the save of r31 at -8(r1) is the copy's
//     REX_DEAD_SAVE of its zeroed local (r31 is not written back);
//   - addresses at or above 0xDFFFFFDC (the PC's physical window starts at 0xE0000000) and an overlap take the copy
//     (n_8232AA58::Native / NativeLogged), so an in-place product is the copy exactly.
#pragma once

// n_8232AA58.h (the copy) is included just before this file by app/generated/hot/localized_hooks.inc.

namespace bejeweledblitz::hot::h_8232AA58 {

inline bool Overlaps(uint32_t a, uint32_t b) { return a < b + 36u && b < a + 36u; }

template <bool kLog>
inline void Body(PPCContext& ctx, uint8_t* base) {
  const uint32_t o = ctx.r3.u32, pa = ctx.r4.u32, pb = ctx.r5.u32;
  if (Overlaps(o, pa) || Overlaps(o, pb) || o > 0xDFFFFFDBu || pa > 0xDFFFFFDBu || pb > 0xDFFFFFDBu) [[unlikely]] {
    if constexpr (kLog) n_8232AA58::NativeLogged(ctx, base); else n_8232AA58::Native(ctx, base);
    return;
  }
  // The copy's save of its r31 local (0) below the stack pointer.
  if constexpr (kLog) {
    REX_DEAD_SAVE(BEJEWELEDBLITZ_LOG_STORE_D_U64(ctx.r1.u32, -8, uint64_t(0)));
  } else {
    REX_DEAD_SAVE(REX_STORE_D_U64(ctx.r1.u32, -8, uint64_t(0)));
  }
  ctx.fpscr.disableFlushMode();
  PPCRegister zero;
  zero.u32 = REX_RO_U32(0x820ECFE0, 0x00000000);
  const double f12 = double(zero.f32);
  uint32_t wa[9], wb[9];
  std::memcpy(wa, REX_RAW_ADDR(pa), 36);
  std::memcpy(wb, REX_RAW_ADDR(pb), 36);
  double a[9], b[9];
  for (int i = 0; i < 9; ++i) {
    a[i] = double(std::bit_cast<float>(__builtin_bswap32(wa[i])));
    b[i] = double(std::bit_cast<float>(__builtin_bswap32(wb[i])));
  }
  uint32_t wo[9];
  double sum = 0.0, product = 0.0;
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) {
      sum = f12;
      for (int k = 0; k < 3; ++k) {
        product = REX_FMULS(a[3 * i + k], b[3 * k + j]);
        sum = REX_FADDS(product, sum);
      }
      wo[3 * i + j] = __builtin_bswap32(std::bit_cast<uint32_t>(float(sum)));
    }
  }
  if constexpr (kLog) ::bejeweledblitz::hot::LogBefore(base, o, 36);
  std::memcpy(REX_RAW_ADDR(o), wo, 36);
  // The registers as the copy leaves them.
  ctx.f0.f64 = sum;
  ctx.f11.f64 = a[8];
  ctx.f12.f64 = f12;
  ctx.f13.f64 = product;
  PPCRegister r9;
  r9.s64 = (ctx.r5.s64 + 8) + -12;
  r9.u32 = r9.u32 + 36u;
  ctx.r6.s64 = 0;
  ctx.r7.u64 = ctx.r3.u64 + 36;
  ctx.r11.u64 = ctx.r7.u64;
  ctx.r8.u64 = 32;
  ctx.r9 = r9;
  ctx.r10.s64 = ctx.r5.s64 + 12;
}

inline void Native(PPCContext& ctx, uint8_t* base) { Body<false>(ctx, base); }
inline void NativeLogged(PPCContext& ctx, uint8_t* base) { Body<true>(ctx, base); }

}  // namespace bejeweledblitz::hot::h_8232AA58
