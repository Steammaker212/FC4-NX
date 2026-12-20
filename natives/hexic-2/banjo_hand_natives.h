// From hexic2-nx-ult's app/src/cpu/hot/banjo_hand_natives.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
namespace banjo::hand {

// The natives' own keys (banjo_hot_guest.cpp), each read once: 0 not read yet, 1 off, 2 on.
// katamari-nx: kMatCopy / kMatMul / kMatTranslation are Beautiful Katamari's (the end of this file); kMemset serves its
// C runtime memset too. N&B's other natives stay for reference: hand.txt does not list them here, so they never compile.
enum : uint32_t {
  kMemcpy = 0,
  kMemset = 1,
  kConstants = 2,
  kFlush = 3,
  kAudioFilter = 4,
  kXAudioMix = 5,
  kMatCopy = 6,
  kMatMul = 7,
  kMatTranslation = 8,
  kMatIdentity = 9,
  kMatCompare = 10,
  kCopyWords = 11,
  kStringHash = 12,
  kVec4Update = 13,
  kMatProduct = 14,
  kVecSet = 15,
  kSphereBox = 16,
  kRotate = 17,
  kTransform = 18,
  kIntegrate = 19,
  kSine = 20,
  kXformChain = 21,  // katamari-nx (2026-11-01, rc10): sub_82277E70
  kBoxTest = 22,     // sub_82265C08
  kXlateMul = 23,    // sub_8223A970
  // hexic2-nx (2026-11-04, its two-player console profile; the end of this file): Hexic 2's own.
  kHexicMatrixProduct = 24,  // sub_923B9060, sub_923B9148
  kHexicConstants = 25,      // sub_9211A0A0, sub_9211A1A8 (their own compile: r7 and r3 saved first)
  kHexicMatrixCopy = 26,     // sub_923B8E00
  kNatives = 27
};
extern uint8_t g_state[kNatives];
uint8_t Init(uint32_t which);
[[gnu::always_inline]] inline bool On(uint32_t which) {
  const uint8_t state = g_state[which];
  if (state == 2) [[likely]] return true;
  return state == 0 && Init(which) == 2;
}

// ---------------------------------------------------------------------------------------------------------------------
// katamari-nx (2026-10-30): Beautiful Katamari's hand-written natives. Chosen from the PC sampling profile of title,
// menus, intro and the first gameplay (docs/katamari-notes.md, "Hot functions"): the hottest guest functions that are
// pure data transforms, whose result can be written exactly from what the generated code does. The tree walkers of
// ranks 3-5 (virtual calls, a scene graph) are left to the localized copies (localized.txt).
//
// Every one reproduces EVERY register its original writes (hand.txt: exact= names all of them), so the guard compares
// everything, and calls the same flush-mode switch at the same point. They decline (the generated copy runs) where
// the generated code's result is not a plain copy: a single-precision signalling NaN (the generated lfs / stfs pair
// widens to double and back, which quiets it on both hosts), a destination ahead of an overlapping source, a range
// that is not one stretch of memory.

// ---------------------------------------------------------------------------------------------------------------------
// katamari-nx (2026-10-30 evening): five more, chosen from the Ryujinx (ARM) profile of the package rc1
// (docs/katamari-notes.md, "Hot functions on ARM").

// ---------------------------------------------------------------------------------------------------------------------
// katamari-nx (2026-10-31): seven more natives, the user's request "hand optimise the top 7 functions of your choice".
// Chosen from the console profile of rc3 (builds/2026-10-31_0030_rc3_dlc_full, handheld clocks, two levels): the
// hottest guest functions that are pure data transforms with no guest call. (The hottest of all either call other
// guest functions, are already natives through their callees, are interlocked reference counts the guard cannot
// compare, or are the movie and audio codecs.) Unlike the first Katamari natives these follow banjo-nx's rule for
// scratch: the volatile registers the original leaves behind are not reproduced (hand.txt names the ones that are),
// so the work is the guest memory, the return value and the host flush mode, which the guard compares as before.

}  // namespace banjo::hand

namespace banjo::hand {

// ---------------------------------------------------------------------------------------------------------------------
// katamari-nx (2026-11-01, the user's request after the rc9 console run: "optimise these two sub_82277E70 and
// sub_822683D0 by hand"). docs/katamari-notes.md, "rc10".

// n_82277E70: left out, its code is the game's own (recompiled) with edits; natives.csv says what it does.

// hexic2-nx (2026-11-04): from the two-player console profile, main thread at 102 % of a core at 42-48 fps (hand.txt has the evidence).
//
// sub_923B9060 and sub_923B9148, inside the hottest function sub_923B54C8: a 4x4 matrix product, sixteen vmsum4fp128. The generated form
// makes each dot product alone: a multiply, two pairwise adds and a duplicate, with word merges to bring the results together. Here four
// dot products share their adds: 16 multiplies and 12 pairwise adds where it had 16 and 32, and no merges of the results. Each dot product
// is still (m0 + m1) + (m2 + m3), the pairs and their order as simde_mm_dp_ps compiles (faddp, faddp), so the bits are the same.
// Scratch not reproduced (hand.txt): v0-v13. ARM only: elsewhere the generated copy runs, and the guard checks this form on the emulator.
namespace hexic2 {
#if defined(__aarch64__)
[[gnu::always_inline]] inline float32x4_t LoadRev(const uint8_t* p) {
  const uint8x16_t v = vrev64q_u8(vld1q_u8(p));
  return vreinterpretq_f32_u8(vextq_u8(v, v, 8));
}
[[gnu::always_inline]] inline void StoreRev(uint8_t* p, float32x4_t x) {
  const uint8x16_t v = vrev64q_u8(vreinterpretq_u8_f32(x));
  vst1q_u8(p, vextq_u8(v, v, 8));
}
// { a.b, c.d, e.f, g.h }, each dot product (m0 + m1) + (m2 + m3).
[[gnu::always_inline]] inline float32x4_t Dots(float32x4_t a, float32x4_t b, float32x4_t c, float32x4_t d, float32x4_t e, float32x4_t f,
                                               float32x4_t g, float32x4_t h) {
  return vpaddq_f32(vpaddq_f32(vmulq_f32(a, b), vmulq_f32(c, d)), vpaddq_f32(vmulq_f32(e, f), vmulq_f32(g, h)));
}
template <bool kTransposed, class S>
[[gnu::always_inline]] inline bool MatrixProduct(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kHexicMatrixProduct) || ::banjo::renut_gpu::g_ab_off.load(std::memory_order_relaxed) == 256) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32 & ~15u, b = ctx.r4.u32 & ~15u, dst = ctx.r5.u32 & ~15u;
  if (!detail::Straight(dst, 64) || !detail::Straight(a, 64) || !detail::Straight(b, 64)) [[unlikely]] return false;
  s.Hand(kHexicMatrixProduct, 64);
  const uint8_t* pa = ::banjo::hot::Raw(base, a);
  const uint8_t* pb = ::banjo::hot::Raw(base, b);
  // As in Katamari's matrix natives: the original switches the mode before its first vmsum4fp128; loads do not depend on it, so the switch
  // comes first and everything is read after it.
  ctx.fpscr.enableFlushMode();
  __asm__ __volatile__("" ::: "memory");
  // In the generated code's register layout: word i of a guest vector in lane 3 - i.
  const float32x4_t a0 = LoadRev(pa), a1 = LoadRev(pa + 16), a2 = LoadRev(pa + 32), a3 = LoadRev(pa + 48);
  const float32x4_t b0 = LoadRev(pb), b1 = LoadRev(pb + 16), b2 = LoadRev(pb + 32), b3 = LoadRev(pb + 48);
  const float32x4_t t0 = vzip1q_f32(a3, a1), t1 = vzip1q_f32(a2, a0), t2 = vzip2q_f32(a3, a1), t3 = vzip2q_f32(a2, a0);
  // Column j of a: word j of each row.
  const float32x4_t c3 = vzip1q_f32(t0, t1), c2 = vzip2q_f32(t0, t1), c1 = vzip1q_f32(t2, t3), c0 = vzip2q_f32(t2, t3);
  float32x4_t r0, r1, r2, r3;
  if constexpr (kTransposed) {
    // sub_923B9148: word i of output row j is row i of b dotted with column j of a.
    r0 = Dots(b3, c0, b2, c0, b1, c0, b0, c0);
    r1 = Dots(b3, c1, b2, c1, b1, c1, b0, c1);
    r2 = Dots(b3, c2, b2, c2, b1, c2, b0, c2);
    r3 = Dots(b3, c3, b2, c3, b1, c3, b0, c3);
  } else {
    // sub_923B9060: word j of output row i is row i of b dotted with column j of a.
    r0 = Dots(b0, c3, b0, c2, b0, c1, b0, c0);
    r1 = Dots(b1, c3, b1, c2, b1, c1, b1, c0);
    r2 = Dots(b2, c3, b2, c2, b2, c1, b2, c0);
    r3 = Dots(b3, c3, b3, c2, b3, c1, b3, c0);
  }
  if (!s.Note(dst, 64)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, 64);
  uint8_t* d = ::banjo::hot::Raw(base, dst);
  StoreRev(d, r0);
  StoreRev(d + 16, r1);
  StoreRev(d + 32, r2);
  StoreRev(d + 48, r3);
  ctx.r7.s64 = ctx.r4.s64 + 32;
  ctx.r8.s64 = ctx.r4.s64 + 16;
  ctx.r9.s64 = ctx.r5.s64 + 48;
  ctx.r10.s64 = ctx.r5.s64 + 32;
  return true;
}
#else
template <bool kTransposed, class S>
[[gnu::always_inline]] inline bool MatrixProduct(PPCContext&, uint8_t*, S&) {
  return false;
}
#endif
}  // namespace hexic2

namespace n_923B9060 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return hexic2::MatrixProduct<false>(ctx, base, s);
}
}  // namespace n_923B9060

namespace n_923B9148 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return hexic2::MatrixProduct<true>(ctx, base, s);
}
}  // namespace n_923B9148

// sub_9211A0A0 and sub_9211A1A8: Direct3D's float-constant writers, the same job as banjo-nx's and sa2-nx's natives of them, about 320 calls a
// frame in a battle: r3 = device, r4 = first constant, r5 = source (any alignment), r6 = count of 16-byte vectors, r7 = dirty bits. The
// originals assemble each vector from lvlx + lvrx + vor (byte loops in the generated form) and store it. Facts used:
//   * first they store r7 at 48(r1) and r3 at -64(r1), before reading the source, which may be on the stack: the same here, in that order;
//   * the four-at-a-time loop loads before it stores: ranges that overlap are DECLINED, as are ranges that wrap around 4 GB and a count with
//     anything in its upper half (r9 = r6 counts down as 64 bits);
//   * the dirty mask is read after the copy, in the same order here.
// Scratch not reproduced (hand.txt): r4, r5, r6, r8-r10, v0, v7-v13.
namespace constants_hexic2 {
template <class S>
[[gnu::always_inline]] inline bool Upload(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s, uint32_t first, uint32_t mask_offset) {
  if (!On(kHexicConstants) || ::banjo::renut_gpu::g_ab_off.load(std::memory_order_relaxed) == 256) [[unlikely]] return false;
  if (ctx.r6.u64 >> 32) [[unlikely]] return false;
  const uint32_t count = ctx.r6.u32, src = ctx.r5.u32, device = ctx.r3.u32, mask = device + mask_offset, sp = ctx.r1.u32;
  const uint32_t dst = (((ctx.r4.u32 + first) << 4) + device) & ~15u;
  if (mask > 0xFFFFFFF7u || count > 0x0FFFFFFFu) [[unlikely]] return false;
  const uint32_t bytes = count << 4;
  if (count) {
    if (!detail::Straight(dst, bytes) || !detail::Straight(src, bytes)) [[unlikely]] return false;
    if (uint32_t(src - dst) < bytes || uint32_t(dst - src) < bytes) [[unlikely]] return false;
  }
  s.Hand(kHexicConstants, count);
  if (!s.Note(sp + 48, 8)) [[unlikely]] return true;
  const uint64_t r7_be = __builtin_bswap64(ctx.r7.u64);
  std::memcpy(::banjo::hot::Raw(base, sp + 48), &r7_be, 8);
  if (!s.Note(sp - 64, 4)) [[unlikely]] return true;
  const uint32_t r3_be = __builtin_bswap32(device);
  std::memcpy(::banjo::hot::Raw(base, sp - 64), &r3_be, 4);
  if (count) {
    if (!s.Note(dst, bytes)) [[unlikely]] return true;
    ::banjo::hot::Card(base, dst, bytes);
    uint8_t* d = ::banjo::hot::Raw(base, dst);
    const uint8_t* p = ::banjo::hot::Raw(base, src);
    if (count <= 8) {
      const uint8_t* const end = p + bytes;
      do {
        detail::S16(d, detail::L16(p));
        d += 16;
        p += 16;
      } while (p != end);
    } else {
      std::memcpy(d, p, bytes);
    }
  }
  if (!s.Note(mask, 8)) [[unlikely]] return true;
  ::banjo::hot::Card(base, mask, 8);
  uint64_t m;
  std::memcpy(&m, ::banjo::hot::Raw(base, mask), 8);
  m |= r7_be;
  std::memcpy(::banjo::hot::Raw(base, mask), &m, 8);
  return true;
}
}  // namespace constants_hexic2

namespace n_9211A0A0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return constants_hexic2::Upload(ctx, base, s, 112, 0);
}
}  // namespace n_9211A0A0

namespace n_9211A1A8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return constants_hexic2::Upload(ctx, base, s, 368, 8);
}
}  // namespace n_9211A1A8

// sub_923B8E00: a 4x4 matrix copy, r3 to r4, sixteen lfs f0 / stfs f0 pairs: about 100 calls a frame. Here the 64 bytes as they are. Declined
// where the generated code's result is not a plain copy: a signalling NaN (the load and store quiet it) and ranges that overlap (it copies
// word by word in its own order). r3 == r4 does nothing, as the original's first test does.
namespace n_923B8E00 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kHexicMatrixCopy) || ::banjo::renut_gpu::g_ab_off.load(std::memory_order_relaxed) == 256) [[unlikely]] return false;
  const uint32_t src = ctx.r3.u32, dst = ctx.r4.u32;
  if (src == dst) return true;
  if (!detail::Straight(src, 64) || !detail::Straight(dst, 64)) [[unlikely]] return false;
  if (uint32_t(dst - src) < 64u || uint32_t(src - dst) < 64u) [[unlikely]] return false;
  const uint8_t* p = ::banjo::hot::Raw(base, src);
  uint32_t snan = 0;
  for (uint32_t k = 0; k < 64; k += 4) {
    uint32_t w;
    std::memcpy(&w, p + k, 4);
    w = __builtin_bswap32(w);
    snan |= uint32_t((w & 0x7FC00000u) == 0x7F800000u) & uint32_t((w & 0x003FFFFFu) != 0);
  }
  if (snan) [[unlikely]] return false;
  s.Hand(kHexicMatrixCopy, 64);
  if (!s.Note(dst, 64)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, 64);
  detail::CopySmall(::banjo::hot::Raw(base, dst), p, 64);
  return true;
}
}  // namespace n_923B8E00

}  // namespace banjo::hand

// ---- hexic2-nx

namespace banjo::hand {

// The natives' own keys (banjo_hot_guest.cpp), each read once: 0 not read yet, 1 off, 2 on.
// katamari-nx: kMatCopy / kMatMul / kMatTranslation are Beautiful Katamari's (the end of this file); kMemset serves its
// C runtime memset too. N&B's other natives stay for reference: hand.txt does not list them here, so they never compile.
enum : uint32_t {
  kMatrixProduct = 0,  // hexic2-nx: sub_923B9060, sub_923B9148
  kConstants = 1,      // hexic2-nx: sub_9211A0A0, sub_9211A1A8
  kMatrixCopy = 2,     // hexic2-nx: sub_923B8E00
  kNatives = 3
};
extern uint8_t g_state[kNatives];
uint8_t Init(uint32_t which);
[[gnu::always_inline]] inline bool On(uint32_t which) {
  const uint8_t state = g_state[which];
  if (state == 2) [[likely]] return true;
  return state == 0 && Init(which) == 2;
}

// hexic2-nx (2026-11-04): from the two-player console profile, main thread at 102 % of a core at 42-48 fps (hand.txt has the evidence).
//
// sub_923B9060 and sub_923B9148, inside the hottest function sub_923B54C8: a 4x4 matrix product, sixteen vmsum4fp128. The generated form
// makes each dot product alone: a multiply, two pairwise adds and a duplicate, with word merges to bring the results together. Here four
// dot products share their adds: 16 multiplies and 12 pairwise adds where it had 16 and 32, and no merges of the results. Each dot product
// is still (m0 + m1) + (m2 + m3), the pairs and their order as simde_mm_dp_ps compiles (faddp, faddp), so the bits are the same.
// Scratch not reproduced (hand.txt): v0-v13. ARM only: elsewhere the generated copy runs, and the guard checks this form on the emulator.
namespace hexic2 {
#if defined(__aarch64__)
[[gnu::always_inline]] inline float32x4_t LoadRev(const uint8_t* p) {
  const uint8x16_t v = vrev64q_u8(vld1q_u8(p));
  return vreinterpretq_f32_u8(vextq_u8(v, v, 8));
}
[[gnu::always_inline]] inline void StoreRev(uint8_t* p, float32x4_t x) {
  const uint8x16_t v = vrev64q_u8(vreinterpretq_u8_f32(x));
  vst1q_u8(p, vextq_u8(v, v, 8));
}
// { a.b, c.d, e.f, g.h }, each dot product (m0 + m1) + (m2 + m3).
[[gnu::always_inline]] inline float32x4_t Dots(float32x4_t a, float32x4_t b, float32x4_t c, float32x4_t d, float32x4_t e, float32x4_t f,
                                               float32x4_t g, float32x4_t h) {
  return vpaddq_f32(vpaddq_f32(vmulq_f32(a, b), vmulq_f32(c, d)), vpaddq_f32(vmulq_f32(e, f), vmulq_f32(g, h)));
}
template <bool kTransposed, class S>
[[gnu::always_inline]] inline bool MatrixProduct(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kMatrixProduct) || ::banjo::renut_gpu::g_ab_off.load(std::memory_order_relaxed) == 81) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32 & ~15u, b = ctx.r4.u32 & ~15u, dst = ctx.r5.u32 & ~15u;
  if (!detail::Straight(dst, 64) || !detail::Straight(a, 64) || !detail::Straight(b, 64)) [[unlikely]] return false;
  s.Hand(kMatrixProduct, 64);
  const uint8_t* pa = ::banjo::hot::Raw(base, a);
  const uint8_t* pb = ::banjo::hot::Raw(base, b);
  // As in Katamari's matrix natives: the original switches the mode before its first vmsum4fp128; loads do not depend on it, so the switch
  // comes first and everything is read after it.
  ctx.fpscr.enableFlushMode();
  __asm__ __volatile__("" ::: "memory");
  // In the generated code's register layout: word i of a guest vector in lane 3 - i.
  const float32x4_t a0 = LoadRev(pa), a1 = LoadRev(pa + 16), a2 = LoadRev(pa + 32), a3 = LoadRev(pa + 48);
  const float32x4_t b0 = LoadRev(pb), b1 = LoadRev(pb + 16), b2 = LoadRev(pb + 32), b3 = LoadRev(pb + 48);
  const float32x4_t t0 = vzip1q_f32(a3, a1), t1 = vzip1q_f32(a2, a0), t2 = vzip2q_f32(a3, a1), t3 = vzip2q_f32(a2, a0);
  // Column j of a: word j of each row.
  const float32x4_t c3 = vzip1q_f32(t0, t1), c2 = vzip2q_f32(t0, t1), c1 = vzip1q_f32(t2, t3), c0 = vzip2q_f32(t2, t3);
  float32x4_t r0, r1, r2, r3;
  if constexpr (kTransposed) {
    // sub_923B9148: word i of output row j is row i of b dotted with column j of a.
    r0 = Dots(b3, c0, b2, c0, b1, c0, b0, c0);
    r1 = Dots(b3, c1, b2, c1, b1, c1, b0, c1);
    r2 = Dots(b3, c2, b2, c2, b1, c2, b0, c2);
    r3 = Dots(b3, c3, b2, c3, b1, c3, b0, c3);
  } else {
    // sub_923B9060: word j of output row i is row i of b dotted with column j of a.
    r0 = Dots(b0, c3, b0, c2, b0, c1, b0, c0);
    r1 = Dots(b1, c3, b1, c2, b1, c1, b1, c0);
    r2 = Dots(b2, c3, b2, c2, b2, c1, b2, c0);
    r3 = Dots(b3, c3, b3, c2, b3, c1, b3, c0);
  }
  if (!s.Note(dst, 64)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, 64);
  uint8_t* d = ::banjo::hot::Raw(base, dst);
  StoreRev(d, r0);
  StoreRev(d + 16, r1);
  StoreRev(d + 32, r2);
  StoreRev(d + 48, r3);
  ctx.r7.s64 = ctx.r4.s64 + 32;
  ctx.r8.s64 = ctx.r4.s64 + 16;
  ctx.r9.s64 = ctx.r5.s64 + 48;
  ctx.r10.s64 = ctx.r5.s64 + 32;
  return true;
}
#else
template <bool kTransposed, class S>
[[gnu::always_inline]] inline bool MatrixProduct(PPCContext&, uint8_t*, S&) {
  return false;
}
#endif
}  // namespace hexic2

// sub_9211A0A0 and sub_9211A1A8: Direct3D's float-constant writers, the same job as banjo-nx's and sa2-nx's natives of them, about 320 calls a
// frame in a battle: r3 = device, r4 = first constant, r5 = source (any alignment), r6 = count of 16-byte vectors, r7 = dirty bits. The
// originals assemble each vector from lvlx + lvrx + vor (byte loops in the generated form) and store it. Facts used:
//   * first they store r7 at 48(r1) and r3 at -64(r1), before reading the source, which may be on the stack: the same here, in that order;
//   * the four-at-a-time loop loads before it stores: ranges that overlap are DECLINED, as are ranges that wrap around 4 GB and a count with
//     anything in its upper half (r9 = r6 counts down as 64 bits);
//   * the dirty mask is read after the copy, in the same order here.
// Scratch not reproduced (hand.txt): r4, r5, r6, r8-r10, v0, v7-v13.
namespace constants {
template <class S>
[[gnu::always_inline]] inline bool Upload(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s, uint32_t first, uint32_t mask_offset) {
  if (!On(kConstants) || ::banjo::renut_gpu::g_ab_off.load(std::memory_order_relaxed) == 81) [[unlikely]] return false;
  if (ctx.r6.u64 >> 32) [[unlikely]] return false;
  const uint32_t count = ctx.r6.u32, src = ctx.r5.u32, device = ctx.r3.u32, mask = device + mask_offset, sp = ctx.r1.u32;
  const uint32_t dst = (((ctx.r4.u32 + first) << 4) + device) & ~15u;
  if (mask > 0xFFFFFFF7u || count > 0x0FFFFFFFu) [[unlikely]] return false;
  const uint32_t bytes = count << 4;
  if (count) {
    if (!detail::Straight(dst, bytes) || !detail::Straight(src, bytes)) [[unlikely]] return false;
    if (uint32_t(src - dst) < bytes || uint32_t(dst - src) < bytes) [[unlikely]] return false;
  }
  s.Hand(kConstants, count);
  if (!s.Note(sp + 48, 8)) [[unlikely]] return true;
  const uint64_t r7_be = __builtin_bswap64(ctx.r7.u64);
  std::memcpy(::banjo::hot::Raw(base, sp + 48), &r7_be, 8);
  if (!s.Note(sp - 64, 4)) [[unlikely]] return true;
  const uint32_t r3_be = __builtin_bswap32(device);
  std::memcpy(::banjo::hot::Raw(base, sp - 64), &r3_be, 4);
  if (count) {
    if (!s.Note(dst, bytes)) [[unlikely]] return true;
    ::banjo::hot::Card(base, dst, bytes);
    uint8_t* d = ::banjo::hot::Raw(base, dst);
    const uint8_t* p = ::banjo::hot::Raw(base, src);
    if (count <= 8) {
      const uint8_t* const end = p + bytes;
      do {
        detail::S16(d, detail::L16(p));
        d += 16;
        p += 16;
      } while (p != end);
    } else {
      std::memcpy(d, p, bytes);
    }
  }
  if (!s.Note(mask, 8)) [[unlikely]] return true;
  ::banjo::hot::Card(base, mask, 8);
  uint64_t m;
  std::memcpy(&m, ::banjo::hot::Raw(base, mask), 8);
  m |= r7_be;
  std::memcpy(::banjo::hot::Raw(base, mask), &m, 8);
  return true;
}
}  // namespace constants

namespace n_9211A0A0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return constants::Upload(ctx, base, s, 112, 0);
}
}  // namespace n_9211A0A0

namespace n_9211A1A8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return constants::Upload(ctx, base, s, 368, 8);
}
}  // namespace n_9211A1A8

// sub_923B8E00: a 4x4 matrix copy, r3 to r4, sixteen lfs f0 / stfs f0 pairs: about 100 calls a frame. Here the 64 bytes as they are. Declined
// where the generated code's result is not a plain copy: a signalling NaN (the load and store quiet it) and ranges that overlap (it copies
// word by word in its own order). r3 == r4 does nothing, as the original's first test does.
namespace n_923B8E00 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kMatrixCopy) || ::banjo::renut_gpu::g_ab_off.load(std::memory_order_relaxed) == 81) [[unlikely]] return false;
  const uint32_t src = ctx.r3.u32, dst = ctx.r4.u32;
  if (src == dst) return true;
  if (!detail::Straight(src, 64) || !detail::Straight(dst, 64)) [[unlikely]] return false;
  if (uint32_t(dst - src) < 64u || uint32_t(src - dst) < 64u) [[unlikely]] return false;
  const uint8_t* p = ::banjo::hot::Raw(base, src);
  uint32_t snan = 0;
  for (uint32_t k = 0; k < 64; k += 4) {
    uint32_t w;
    std::memcpy(&w, p + k, 4);
    w = __builtin_bswap32(w);
    snan |= uint32_t((w & 0x7FC00000u) == 0x7F800000u) & uint32_t((w & 0x003FFFFFu) != 0);
  }
  if (snan) [[unlikely]] return false;
  s.Hand(kMatrixCopy, 64);
  if (!s.Note(dst, 64)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, 64);
  detail::CopySmall(::banjo::hot::Raw(base, dst), p, 64);
  return true;
}
}  // namespace n_923B8E00

}  // namespace banjo::hand
