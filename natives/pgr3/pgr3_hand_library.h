// From pgr3-nx's app/src/cpu/hot/pgr3_hand_library.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
// pgr3-nx (2026-12-14, the user: "see if PGR3 can use any new natives it doesn't have from the natives library"): natives of
// other ports whose original functions tools/natives_find.py found in PGR3, the same instructions at another address. Their
// code is the library's (natives/, GPL-3.0, the ports named below), with PGR3's addresses and switches. No #include lines: part
// of banjo_hand_natives.h, inside its namespace.
// Found too and not taken: the C runtime's _finite (sub_82479D68; PGR4's native: no direct call in PGR3), and sub_8242A568 and
// sub_8242A648 (sisters of the PCM sources sub_8242A3A8 / 8242A488 by shape, but over other decoders, sub_8241E780: the native
// here does not cover them, and no profile of PGR3 has them).

// From kameo-nx (its n_820C9C38 / n_820C9D80, XDK 2.0.2135 of the same family).
// Direct3D's two shader float-constant writers (every constant upload of every draw):
//   sub_823C9DB0: r3 = device, r4 = first constant, r5 = source (any alignment), r6 = count of 16-byte vectors.
//                 Destination ((r3 + (r4 + 120) * 16) & ~15) + 16 k; dirty mask at r3 + 16.
//   sub_823C9EF8: the same with (r4 + 376) and the dirty mask at r3 + 24.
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
namespace lib_constants {

template <class S>
[[gnu::always_inline]] inline bool Upload(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s,
                                          uint32_t first, uint32_t mask_offset, uint32_t id) {
  if (!On(id)) [[unlikely]] return false;
  if (ctx.r6.u64 >> 32) [[unlikely]] return false;
  const uint32_t count = ctx.r6.u32, src = ctx.r5.u32, device = ctx.r3.u32, sp = ctx.r1.u32;
  const uint32_t mask = device + mask_offset;
  const uint32_t dst = (((ctx.r4.u32 + first) << 4) + device) & ~15u;
  s.Hand(id, count);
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

}  // namespace lib_constants

namespace n_823C9DB0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return lib_constants::Upload(ctx, base, s, 120, 16, kN823C9DB0);
}
}  // namespace n_823C9DB0

namespace n_823C9EF8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return lib_constants::Upload(ctx, base, s, 376, 24, kN823C9EF8);
}
}  // namespace n_823C9EF8

// From blur-nx (its n_82954218).
namespace lib_crt {
// The moves above 128 bytes, out of line.
[[gnu::noinline]] inline void MoveLarge(uint8_t* d, const uint8_t* s, uint32_t n) { std::memmove(d, s, n); }
}  // namespace lib_crt

// sub_82478CF0 - memcpy(r3 = dst, r4 = src, r5 = n), forward: bytes until dst is word-aligned (at most n), then words
// (lwz / stw, or four lbz merged by rlwimi when the source is not word-aligned), the last 0-3 bytes.
// Registers: r4 = src + n, r6 = dst + n, r5 = n - the head bytes; with any words: r7 = the last word (big-endian, its
// upper word zero), and when the source after the head is not word-aligned r8 / r9 / r10 = that word's bytes 2 / 1 / 0.
// A forward copy is a memmove unless dst lies inside (src, src + n) (then it repeats what it already copied): declined.
// Declined too: n >= 2^31, ranges that wrap 4 GB or cross the physical-view boundary.
namespace n_82478CF0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kN82478CF0)) [[unlikely]] return false;
  const uint64_t d64 = ctx.r3.u64, s64 = ctx.r4.u64, n64 = ctx.r5.u64;
  if (n64 >= 0x80000000ull) [[unlikely]] return false;
  const uint32_t d = uint32_t(d64), src = uint32_t(s64), n = uint32_t(n64);
  if (n != 0) {
    if (!detail::Straight(d, n) || !detail::Straight(src, n)) [[unlikely]] return false;
    if (uint32_t(d - src) - 1u < n - 1u) [[unlikely]] return false;  // src < d < src + n: a forward smear
  }
  const uint32_t mis = d & 3u;
  const uint32_t head = mis ? (n < 4u - mis ? n : 4u - mis) : 0u;
  const uint32_t words = (n - head) >> 2;
  s.Hand(kN82478CF0, n);
  // The last word's source bytes, read before the copy (the copy may overwrite them when dst < src).
  uint32_t last = 0;
  if (words != 0) {
    const uint8_t* q = ::banjo::hot::Raw(base, src + head + 4u * (words - 1u));
    last = uint32_t(q[0]) << 24 | uint32_t(q[1]) << 16 | uint32_t(q[2]) << 8 | uint32_t(q[3]);
  }
  if (n != 0) {
    if (!s.Note(d, n)) [[unlikely]] return true;
    ::banjo::hot::Card(base, d, n);
    uint8_t* dp = ::banjo::hot::Raw(base, d);
    const uint8_t* sp = ::banjo::hot::Raw(base, src);
    if (n <= 64u)
      detail::CopySmall(dp, sp, n);
    else if (n <= 128u)
      detail::CopyMedium(dp, sp, n);
    else
      lib_crt::MoveLarge(dp, sp, n);
  }
  ctx.r4.u64 = s64 + n64;
  ctx.r5.u64 = n64 - head;
  ctx.r6.u64 = d64 + n64;
  if (words != 0) {
    ctx.r7.u64 = last;
    if ((src + head) & 3u) {
      ctx.r8.u64 = (last >> 8) & 0xFFu;
      ctx.r9.u64 = (last >> 16) & 0xFFu;
      ctx.r10.u64 = last >> 24;
    }
  }
  return true;
}

}  // namespace n_82478CF0

// From bangaio-nx (its n_82424250): the XDK C runtime's memmove: r3 = dst, r4 = src, r5 = n, r3 returned. dst == src: nothing;
// dst > src, signed: its own backward copy, DECLINED; else a tail call of memcpy sub_824788D0, whose native serves
// (n_82C111C0, banjo_hand_natives.h).
namespace n_8247E910 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kN8247E910)) [[unlikely]] return false;
  const int32_t dst = ctx.r3.s32, src = ctx.r4.s32;
  if (dst == src) return true;
  if (dst > src) return false;
  return n_82C111C0::Native(ctx, base, s);
}
}  // namespace n_8247E910
