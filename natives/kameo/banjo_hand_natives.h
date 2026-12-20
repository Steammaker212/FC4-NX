// From kameo-nx's app/src/cpu/hot/banjo_hand_natives.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
namespace banjo::hand {

// The natives' own keys (banjo_hot_guest.cpp), each read once: 0 not read yet, 1 off, 2 on.
enum : uint32_t {
  kMemcpy,
  kMemset,
  kConstants,
  kMatrix,
  kNatives
};
extern uint8_t g_state[kNatives];
uint8_t Init(uint32_t which);
[[gnu::always_inline]] inline bool On(uint32_t which) {
  const uint8_t state = g_state[which];
  if (state == 2) [[likely]] return true;
  return state == 0 && Init(which) == 2;
}

// kameo-nx (2026-11-03, the first console profile; the evidence is in hand.txt). All three from banjo-nx's natives, each
// checked here against this game's own statements (XDK 2.0.2135 compiled them differently from N&B's).

// sub_8255D400 - XDK C runtime memcpy: r3 = dst, r4 = src, r5 = n (its 32-bit part); returns r3 as it came.
//
// The original stores r3 at -8(r1) first (a real store, reloaded at every return), then copies FORWARD: a byte head up to
// 8-byte dst alignment, then by the alignment of src: 128-byte blocks and doublewords (8-aligned), the same in words
// (4-aligned), or bytes (any other). dcbt / dcbtst are hints; the two `b .` after its block loops cannot be reached (the
// source pointer passes its limit before the block count ends). Facts used:
//   * every size and address is the 32-bit part (cmplw, rlwinm, ea = u32 + u32);
//   * no loop reads past src + n or writes past dst + n;
//   * units run upward and each unit's loads come before its stores: for dst <= src the result is memmove's, for ranges
//     that do not overlap a plain copy. For dst > src with dst - src < n the forward copy smears: DECLINED;
//   * n == 0 copies nothing (the save of r3 still happens).
// Also declined: ranges that wrap around 4 GB, and a destination that covers the save slot.
// Scratch the original leaves and this does not reproduce (hand.txt): r0, r4-r12.
namespace n_8255D400 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kMemcpy)) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, src = ctx.r4.u32, n = ctx.r5.u32, slot = ctx.r1.u32 - 8u;
  s.Hand(kMemcpy, n);
  if (n) {
    if (uint32_t(dst - src - 1u) < n - 1u) [[unlikely]] return false;  // dst > src, dst - src < n
    if (!detail::Straight(dst, n) || !detail::Straight(src, n)) [[unlikely]] return false;
    if (uint64_t(uint32_t(slot + 7u - dst)) < uint64_t(n) + 7u) [[unlikely]] return false;  // dst covers the slot
  }
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  const uint64_t saved = __builtin_bswap64(ctx.r3.u64);
  std::memcpy(::banjo::hot::Raw(base, slot), &saved, 8);
  if (n == 0) return true;
  if (!s.Note(dst, n)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, n);
  uint8_t* d = ::banjo::hot::Raw(base, dst);
  const uint8_t* p = ::banjo::hot::Raw(base, src);
  if (n <= 64) {
    detail::CopySmall(d, p, n);
  } else if (n <= 128) {
    detail::CopyMedium(d, p, n);
  } else if (uint32_t(src - dst) < n) {
    std::memmove(d, p, n);  // dst < src (or equal), overlapping: the forward copy is memmove
  } else {
    std::memcpy(d, p, n);
  }
  return true;
}

}  // namespace n_8255D400

// sub_82554238 - XDK C runtime memset: r3 = dst, r4 = value (its low byte), r5 = n; r3 is not written.
//
// Under 16 bytes: single stb. From 16: the byte splatted into a vector (two table lookups, a shift and an or, then vspltb);
// stvlx up to 16-byte alignment, 16-byte stores up to 128-byte alignment, then blocks of 128 (dcbz128 alone for a zero
// value; for any other, dcbz128 of the block four ahead and eight stvx), 16-byte stores, and stvrx for the rest, which
// writes nothing at an aligned address. Each byte of [dst, dst + n) ends as the value and nothing outside changes; nothing
// reads the destination. Facts used:
//   * every size and address is the 32-bit part; ctr = r5 is 64-bit on the byte path: anything in r5's upper half is DECLINED;
//   * the 16-byte step is a word of the image's data (0x82720314). It is 16 there (read from out/renut_image.bin); a game
//     that changed it would change the loops, so it is read here as there, and anything else is DECLINED;
//   * ranges that wrap around 4 GB are declined.
// Scratch not reproduced (hand.txt): r4-r10, v0, v12, v13.
namespace n_82554238 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kMemset)) [[unlikely]] return false;
  if (ctx.r5.u64 >> 32) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, n = ctx.r5.u32;
  s.Hand(kMemset, n);
  if (n == 0) return true;
  if (!detail::Straight(dst, n)) [[unlikely]] return false;
  if (n >= 16) {
    uint32_t step;
    std::memcpy(&step, ::banjo::hot::Raw(base, 0x82720314u), 4);
    if (__builtin_bswap32(step) != 16u) [[unlikely]] return false;
  }
  if (!s.Note(dst, n)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, n);
  uint8_t* d = ::banjo::hot::Raw(base, dst);
  if (n <= 64) {
    detail::FillSmall(d, ctx.r4.u8, n);
  } else {
    std::memset(d, int(ctx.r4.u8), n);
  }
  return true;
}

}  // namespace n_82554238

// Direct3D's two shader float-constant writers (every constant upload of every draw):
//   sub_820C9C38: r3 = device, r4 = first constant, r5 = source (any alignment), r6 = count of 16-byte vectors.
//                 Destination ((r3 + (r4 + 120) * 16) & ~15) + 16 k; dirty mask at r3 + 16.
//   sub_820C9D80: the same with (r4 + 376) and the dirty mask at r3 + 24.
// XDK 2.0.2135's compile differs from N&B's: the mask comes from r4 and r6, not from r7, and r4, r6 and r3 go to the stack first
// (28(r1), 44(r1), -32(r1), real stores; r3 is read back for the mask). The originals copy four vectors per iteration, then
// one per iteration: lvlx + lvrx + vor is an unaligned 16-byte load (lvrx at an aligned address loads nothing), stvx128 an
// aligned store, dcbt are hints. Facts used:
//   * every address is the 32-bit part. r9 = r6 is decremented as 64 bits: a count with anything in its upper half is
//     DECLINED, and so is one the signed loop counters could not hold;
//   * the four-at-a-time loop loads its four vectors before it stores them: ranges that overlap are DECLINED, as are
//     ranges that wrap around 4 GB, and a destination over the three stack words (the original reads them back);
//   * the source is read after the stack stores here as there, and the mask after the copy.
// The mask's bits, as the original's statements: the blocks of four registers from r4 >> 2 to (r4 + r6 - 1) >> 2.
// Scratch not reproduced (hand.txt): r4-r10, v0, v7-v13.
namespace constants {

template <class S>
[[gnu::always_inline]] inline bool Upload(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s,
                                          uint32_t first, uint32_t mask_offset) {
  if (!On(kConstants)) [[unlikely]] return false;
  if (ctx.r6.u64 >> 32) [[unlikely]] return false;
  const uint32_t count = ctx.r6.u32, src = ctx.r5.u32, device = ctx.r3.u32, sp = ctx.r1.u32;
  const uint32_t mask = device + mask_offset;
  const uint32_t dst = (((ctx.r4.u32 + first) << 4) + device) & ~15u;
  s.Hand(kConstants, count);
  if (mask > 0xFFFFFFF7u) [[unlikely]] return false;
  if (count > 0x0FFFFFFFu) [[unlikely]] return false;
  const uint32_t bytes = count << 4;
  if (count) {
    if (!detail::Straight(dst, bytes) || !detail::Straight(src, bytes)) [[unlikely]] return false;
    if (uint32_t(src - dst) < bytes || uint32_t(dst - src) < bytes) [[unlikely]] return false;
    // [sp - 32, sp + 48) holds the three stack words.
    if (uint32_t(sp - 32u - dst) < bytes || uint32_t(dst - (sp - 32u)) < 80u) [[unlikely]] return false;
  }
  const uint32_t r4_be = __builtin_bswap32(ctx.r4.u32), r6_be = __builtin_bswap32(count), r3_be = __builtin_bswap32(device);
  if (!s.Note(sp + 28u, 4)) [[unlikely]] return true;
  std::memcpy(::banjo::hot::Raw(base, sp + 28u), &r4_be, 4);
  if (!s.Note(sp + 44u, 4)) [[unlikely]] return true;
  std::memcpy(::banjo::hot::Raw(base, sp + 44u), &r6_be, 4);
  if (!s.Note(sp - 32u, 4)) [[unlikely]] return true;
  std::memcpy(::banjo::hot::Raw(base, sp - 32u), &r3_be, 4);
  if (count) {
    if (!s.Note(dst, bytes)) [[unlikely]] return true;
    ::banjo::hot::Card(base, dst, bytes);
    uint8_t* d = ::banjo::hot::Raw(base, dst);
    const uint8_t* p = ::banjo::hot::Raw(base, src);
    if (count <= 8) {
      const uint8_t* const end = p + bytes;  // (a pointer cursor: no store here can alias the loop's bound)
      do {
        detail::S16(d, detail::L16(p));
        d += 16;
        p += 16;
      } while (p != end);
    } else {
      std::memcpy(d, p, bytes);
    }
  }
  const uint64_t low = ctx.r4.u32 >> 2;
  const uint32_t last = uint32_t(ctx.r4.u64 + ctx.r6.u64 - 1u);
  const uint64_t blocks = ((uint64_t(last >> 2) - low) & 0xFFFFFFFFull) & 0x7F;
  const uint64_t run = uint64_t(int64_t(INT64_MIN) >> (blocks > 0x3F ? 0x3F : blocks));
  const uint64_t bits = (low & 0x40) ? 0 : (run >> (low & 0x7F));
  if (!s.Note(mask, 8)) [[unlikely]] return true;
  ::banjo::hot::Card(base, mask, 8);
  uint64_t m;
  std::memcpy(&m, ::banjo::hot::Raw(base, mask), 8);
  m |= __builtin_bswap64(bits);
  std::memcpy(::banjo::hot::Raw(base, mask), &m, 8);
  return true;
}

}  // namespace constants

namespace n_820C9C38 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return constants::Upload(ctx, base, s, 120, 16);
}
}  // namespace n_820C9C38

namespace n_820C9D80 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return constants::Upload(ctx, base, s, 376, 24);
}
}  // namespace n_820C9D80

// kameo-nx (2026-11-03, the second console profile; the evidence is in hand.txt). The game's two 4x4 matrix multiplies:
//   sub_820E0CE0: r3 = A, r4 = B, r5 = out: out = B x A, row by row;
//   sub_820E0DC8: the same with the result transposed (the bone palette's form, called in a loop by sub_820E5100).
// The generated statements transpose A, take sixteen dot products (vmsum4fp128: simde_mm_dp_ps, a multiply, two faddp and a
// dup each, and only one lane of the sixteen results is used), and shuffle the sixteen results back together. What each
// result is, read from those statements, with k the guest's word in a row:
//     (B x A)[j][i] = (B[j][3] * A[3][i] + B[j][2] * A[2][i]) + (B[j][1] * A[1][i] + B[j][0] * A[0][i])
// (faddp pairs the host's lanes 0-1 and 2-3, and the 16-byte swap puts the guest's word 3 in lane 0.) Here the same multiplies
// and the same additions in the same pairs, four results at a time: no transpose of A, no dup, no shuffles of results.
// Facts used:
//   * all eight loads come before the first store, as there: out may be A or B;
//   * every address is (register + 16 k) & ~15 on the 32-bit part: the rows of one matrix are contiguous. Ranges that wrap
//     around 4 GB are DECLINED;
//   * flush mode goes on before the multiplies and stays on, as there (the same statement);
//   * a multiply or an add of two NaNs returns the first operand's: GCC already treats both as commutative, so the
//     generated code does not fix that order either, and a NaN stays a NaN.
// Scratch not reproduced (hand.txt): r3, r4, r6-r11, v0-v13. r5 is not written by the originals, and sub_820E5100 reads it
// after the call. Off AArch64 the natives decline (the PC runs the generated copies).
namespace matrix {

// Whether this call is the native's (a, b and out are the registers). Apply writes the result. They take the three values
// themselves so that sub_820E5100's loop (tools/hand_copies.py) hands no register over through the context.
[[gnu::always_inline]] inline bool Ready([[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t b, [[maybe_unused]] uint32_t out) {
#if defined(__aarch64__)
  if (!On(kMatrix)) [[unlikely]] return false;
  return detail::Straight(a & ~15u, 64) && detail::Straight(b & ~15u, 64) && detail::Straight(out & ~15u, 64);
#else
  return false;
#endif
}

template <bool kTranspose, class S>
[[gnu::always_inline]] inline void Apply(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s, uint32_t reg_a,
                                         uint32_t reg_b, uint32_t reg_out) {
#if defined(__aarch64__)
  const uint32_t a = reg_a & ~15u, b = reg_b & ~15u, out = reg_out & ~15u;
  s.Hand(kMatrix, 64);
  const uint8_t* const pa = ::banjo::hot::Raw(base, a);
  const uint8_t* const pb = ::banjo::hot::Raw(base, b);
  // Lane k is the guest's word k.
  const auto row = [](const uint8_t* p) { return vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(p))); };
  const float32x4_t a0 = row(pa), a1 = row(pa + 16), a2 = row(pa + 32), a3 = row(pa + 48);
  const float32x4_t b0 = row(pb), b1 = row(pb + 16), b2 = row(pb + 32), b3 = row(pb + 48);
  ctx.fpscr.enableFlushMode();
  const auto times = [&](float32x4_t r) {
    return vaddq_f32(vaddq_f32(vmulq_laneq_f32(a3, r, 3), vmulq_laneq_f32(a2, r, 2)),
                     vaddq_f32(vmulq_laneq_f32(a1, r, 1), vmulq_laneq_f32(a0, r, 0)));
  };
  float32x4_t r0 = times(b0), r1 = times(b1), r2 = times(b2), r3 = times(b3);
  if constexpr (kTranspose) {
    const float32x4x2_t low = vtrnq_f32(r0, r1), high = vtrnq_f32(r2, r3);
    r0 = vcombine_f32(vget_low_f32(low.val[0]), vget_low_f32(high.val[0]));
    r1 = vcombine_f32(vget_low_f32(low.val[1]), vget_low_f32(high.val[1]));
    r2 = vcombine_f32(vget_high_f32(low.val[0]), vget_high_f32(high.val[0]));
    r3 = vcombine_f32(vget_high_f32(low.val[1]), vget_high_f32(high.val[1]));
  }
  if (!s.Note(out, 64)) [[unlikely]] return;
  ::banjo::hot::Card(base, out, 64);
  uint8_t* const d = ::banjo::hot::Raw(base, out);
  vst1q_u8(d, vrev32q_u8(vreinterpretq_u8_f32(r0)));
  vst1q_u8(d + 16, vrev32q_u8(vreinterpretq_u8_f32(r1)));
  vst1q_u8(d + 32, vrev32q_u8(vreinterpretq_u8_f32(r2)));
  vst1q_u8(d + 48, vrev32q_u8(vreinterpretq_u8_f32(r3)));
#else
  (void)ctx;
  (void)base;
  (void)reg_a;
  (void)reg_b;
  (void)reg_out;
#endif
}

}  // namespace matrix

namespace n_820E0CE0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!matrix::Ready(ctx.r3.u32, ctx.r4.u32, ctx.r5.u32)) [[unlikely]] return false;
  matrix::Apply<false>(ctx, base, s, ctx.r3.u32, ctx.r4.u32, ctx.r5.u32);
  return true;
}
}  // namespace n_820E0CE0

namespace n_820E0DC8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!matrix::Ready(ctx.r3.u32, ctx.r4.u32, ctx.r5.u32)) [[unlikely]] return false;
  matrix::Apply<true>(ctx, base, s, ctx.r3.u32, ctx.r4.u32, ctx.r5.u32);
  return true;
}
}  // namespace n_820E0DC8

}  // namespace banjo::hand
