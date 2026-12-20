// From pgr4-nx-natives's app/src/cpu/hot/pgr4_hand_audio.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
// (a helper made from the game's own code: left out)

namespace pgr4a {

[[gnu::always_inline]] inline float F32(uint32_t w) {
  float f;
  std::memcpy(&f, &w, 4);
  return f;
}
[[gnu::always_inline]] inline uint32_t U32(float f) {
  uint32_t w;
  std::memcpy(&w, &f, 4);
  return w;
}
// A guest float word as the generated code reads it into a register (lfs: single to double).
[[gnu::always_inline]] inline float LdF(uint8_t* base, uint32_t a) { return F32(pgr4::GetW(base, a)); }
[[gnu::always_inline]] inline void StF(uint8_t* base, uint32_t a, float f) { pgr4::PutW(base, a, U32(f)); }
[[gnu::always_inline]] inline void PutD(uint8_t* base, uint32_t a, uint64_t v) {
  const uint64_t be = __builtin_bswap64(v);
  std::memcpy(::banjo::hot::Raw(base, a), &be, 8);
}
[[gnu::always_inline]] inline uint64_t GetD(uint8_t* base, uint32_t a) {
  uint64_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 8);
  return __builtin_bswap64(v);
}
// The store cards of [a, a + n) as the copies' own stores mark them (banjo_hot_prelude.h's card runs): only the pages
// whose card Renut reads, each card byte written only when it is not zero yet. ::banjo::hot::Card does the same for a
// range of one or two pages but clears every page's card for a longer one (cards nothing reads); this keeps the card
// bytes the copy leaves, page by page, for any length.
[[gnu::always_inline]] inline void CardV(uint8_t* base, uint32_t a, uint32_t n) {
#if !defined(BLUR_CARD_RUN_ALL_PAGES)
  if (!n) return;
  const uint32_t last = uint32_t((uint64_t(a) + n - 1) >> 12);
  for (uint32_t page = a >> 12; page <= last; ++page) ::banjo::hot::CardPage(base, page);
#else
  ::banjo::hot::Card(base, a, n);
#endif
}
// A single's bits are a NaN (quiet or signalling).
[[gnu::always_inline]] inline bool NaN(uint32_t w) { return (w & 0x7FFFFFFFu) > 0x7F800000u; }
// fcmpu's "equal" of two singles on their bits: both zeros, or the same bits and not a NaN (no float compare, so the
// flush mode does not enter: a denormal equals only itself, as with the flush mode off).
[[gnu::always_inline]] inline bool SameF(uint32_t a, uint32_t b) {
  if (((a | b) << 1) == 0) return true;
  return a == b && (a & 0x7FFFFFFFu) <= 0x7F800000u;
}

}  // namespace pgr4a

// n_8280B878: left out, its code is the game's own (recompiled) with edits; natives.csv says what it does.

// ---------------------------------------------------------------------------------------------------------------------
// sub_827E35D0 - clears r4 kilobytes from r3 (a voice's or bus's channel blocks before it is mixed into): for block i,
// eight dcbz128 (each clears the 128-byte line holding its address: [(r3 & ~127) + 1024 i, + 1024)), the block's address
// kept in the stack word r1 - 16 and the block number in r1 - 12 (0 stored first), each read back after every clear.
// The same routine as sub_8280F230's loop (its native above, n_8280F230), called directly with the buffer and count.
// Console (e50 race, XT@827FF688): 61 samples inside the node copy n_827E5CD0 (2.1 % of the thread; its hottest
// member), on the reload of the stack word right after each pair of DC ZVA (the stack word, the card test and the clear
// alternate; the clear itself stays). Here: one clear of the whole range and one card pass,
// the two stack words as the loop leaves them. Registers as the copy leaves them: r10 = 896 (after any block).
// Declines: over 4096 blocks, ranges that wrap or cross the physical view, a cleared range over the stack words (the
// original would read the cleared values back).
namespace n_827E35D0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace pgr4a;
  if (!katamari::KOn(kP4ZeroKBlocks)) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, count = ctx.r4.u32, sp = ctx.r1.u32;
  if (count > 4096u || !detail::Straight(sp - 16u, 8)) [[unlikely]] return false;
  const uint32_t z0 = dst & ~127u, zlen = count * 1024u;
  if (count && (!detail::Straight(z0, zlen) || pgr4::Overlap(z0, zlen, sp - 16u, 8))) [[unlikely]] return false;
  s.Hand(kP4ZeroKBlocks, zlen);
  if (!s.Note(sp - 12u, 4)) [[unlikely]] return true;
  pgr4::PutW(base, sp - 12u, count);  // 0 first, then each block's next number: the count stays
  if (count == 0) return true;
  if (!s.Note(sp - 16u, 4) || !s.Note(z0, zlen)) [[unlikely]] return true;
  pgr4::PutW(base, sp - 16u, dst + (count - 1u) * 1024u);
  std::memset(::banjo::hot::Raw(base, z0), 0, zlen);
  CardV(base, z0, zlen);
  ctx.r10.s64 = 896;
  return true;
}

}  // namespace n_827E35D0

// ---------------------------------------------------------------------------------------------------------------------
// sub_827E3D10 - a gain ramp over one 1 KB channel block: r3 = destination, r4 = source (256 floats; the same block or
// another), f1 = the gain at sample 0, f2 = the gain at sample 256: d[i] = s[i] * (f1 + i * (f2 - f1) / 256) in single
// precision (fsubs, fmuls by 1/256 from 0x821AA730, fcfid / frsp of the index, fmadds, fmuls). When r3 != r4 first the
// eight dcbz (32 zero bytes at (r3 + 128 k) & ~31). Unrolled by eight: each pass stores its eight indices to the stack
// doublewords r1 - 112 .. r1 - 56 (std) and converts them from there (lfd, fcfid). Blur's sub_822E48F8 (blur-nx's
// native n_822E48F8) is the same ramp in another build of Bizarre Creations' mixer, unrolled by four.
// Console (e50 race, XT@827FF688): 18 samples inlined in the voice node's copy n_827E5CD0; the eight index stores
// a pass (a byte reverse and a store each) and the reloads are what the copy keeps of the stack round trip after the
// codegen's store forwarding. Here: each index converted in a register, the doublewords stored once with the last
// pass's values. The arithmetic is the copy's (REX_FSUBS_L, REX_FMULS, REX_FMADDS in the order it uses them).
// Writes: the copy's frame saves (zero) at r1 - 40 .. - 8, the zones (r3 != r4), d[0..256) and its cards, the eight
// index doublewords. Flush mode off, as the copy leaves it. Registers as the copy leaves them: f2-f13, r3-r10.
// Declines: ranges that wrap or cross the physical view, a source that is not the destination and overlaps it or its
// zones, the stack words overlapping either block or the zones.
namespace n_827E3D10 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace pgr4a;
  if (!katamari::KOn(kP4Ramp)) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, src = ctx.r4.u32, sp = ctx.r1.u32;
  const bool zero = dst != src;
  const uint32_t zlo = dst & ~31u, zlen = (dst - zlo) + 1024u;  // the zones lie inside [zlo, zlo + zlen)
  if (!detail::Straight(zlo, zlen) || !detail::Straight(src, 1024) || !detail::Straight(sp - 112u, 112)) [[unlikely]]
    return false;
  if (zero && pgr4::Overlap(src, 1024, zlo, zlen)) [[unlikely]] return false;
  if (pgr4::Overlap(sp - 112u, 112, zlo, zlen) || pgr4::Overlap(sp - 112u, 112, src, 1024)) [[unlikely]] return false;
  s.Hand(kP4Ramp, 1024);
  if (!s.Note(sp - 112u, 112)) [[unlikely]] return true;
  if (zero) {
    for (uint32_t k = 0; k < 8; ++k)
      if (!s.Note((dst + 128u * k) & ~31u, 32)) [[unlikely]] return true;
  }
  if (!s.Note(dst, 1024)) [[unlikely]] return true;
  // The frame saves (r30, r31, f29-f31: locals of the copy, zero).
  PutD(base, sp - 16u, 0);
  PutD(base, sp - 8u, 0);
  PutD(base, sp - 40u, 0);
  PutD(base, sp - 32u, 0);
  PutD(base, sp - 24u, 0);
  if (zero) {
    for (uint32_t k = 0; k < 8; ++k) {
      const uint32_t z = (dst + 128u * k) & ~31u;
      std::memset(::banjo::hot::Raw(base, z), 0, 32);
      CardV(base, z, 32);
    }
  }
  ctx.fpscr.disableFlushMode();
  const double f1 = ctx.f1.f64;
  PPCRegister temp{};
  temp.u32 = REX_RO_U32(0x821AA730, 0x3B800000);
  const double f13a = REX_FSUBS_L(ctx.f2.f64, f1);
  const double f0 = REX_FMULS(f13a, double(temp.f32));
  const uint8_t* const p = ::banjo::hot::Raw(base, src);
  uint8_t* const q = ::banjo::hot::Raw(base, dst);
  double f2 = 0, f3 = 0, f4 = 0, f5 = 0, f6 = 0, f7 = 0, f8 = 0, f9 = 0, f10 = 0, f11 = 0, f12 = 0, f13 = 0;
  for (uint32_t i = 0; i < 256; i += 8) {
    const uint8_t* a = p + 4u * i;
    uint8_t* d = q + 4u * i;
    f13 = double(F32(katamari::LoadW(a)));
    f12 = double(F32(katamari::LoadW(a + 4)));
    f11 = double(F32(katamari::LoadW(a + 8)));
    f10 = double(F32(katamari::LoadW(a + 12)));
    f9 = double(F32(katamari::LoadW(a + 16)));
    f8 = double(F32(katamari::LoadW(a + 20)));
    f7 = double(F32(katamari::LoadW(a + 24)));
    f6 = REX_FMADDS(double(float(double(int64_t(i)))), f0, f1);
    f5 = REX_FMADDS(double(float(double(int64_t(i + 1)))), f0, f1);
    f4 = REX_FMADDS(double(float(double(int64_t(i + 2)))), f0, f1);
    f3 = REX_FMADDS(double(float(double(int64_t(i + 3)))), f0, f1);
    f2 = REX_FMADDS(double(float(double(int64_t(i + 4)))), f0, f1);
    const double f31 = REX_FMADDS(double(float(double(int64_t(i + 5)))), f0, f1);
    const double f30 = REX_FMADDS(double(float(double(int64_t(i + 6)))), f0, f1);
    StF(base, dst + 4u * i, float(REX_FMULS(f6, f13)));
    StF(base, dst + 4u * i + 4u, float(REX_FMULS(f5, f12)));
    StF(base, dst + 4u * i + 8u, float(REX_FMULS(f4, f11)));
    f12 = double(F32(katamari::LoadW(a + 28)));  // read after the first three stores, as the original
    StF(base, dst + 4u * i + 12u, float(REX_FMULS(f3, f10)));
    StF(base, dst + 4u * i + 16u, float(REX_FMULS(f2, f9)));
    StF(base, dst + 4u * i + 20u, float(REX_FMULS(f31, f8)));
    StF(base, dst + 4u * i + 24u, float(REX_FMULS(f30, f7)));
    const double f29 = REX_FMADDS(double(float(double(int64_t(i + 7)))), f0, f1);
    f13 = REX_FMULS(f29, f12);
    StF(base, dst + 4u * i + 28u, float(f13));
    (void)d;
  }
  CardV(base, dst, 1024);
  for (uint32_t k = 0; k < 8; ++k) PutD(base, sp - 112u + 8u * k, 248u + k);  // the last pass's indices
  ctx.f2.f64 = f2;
  ctx.f3.f64 = f3;
  ctx.f4.f64 = f4;
  ctx.f5.f64 = f5;
  ctx.f6.f64 = f6;
  ctx.f7.f64 = f7;
  ctx.f8.f64 = f8;
  ctx.f9.f64 = f9;
  ctx.f10.f64 = f10;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  ctx.r8.u64 = ctx.r4.u64 - ctx.r3.u64;
  ctx.r9.s64 = ctx.r4.s64 + 12 + 1024;
  ctx.r10.s64 = ctx.r3.s64 + 4 + 1024;
  ctx.r3.u64 = 253;
  ctx.r4.u64 = 252;
  ctx.r5.u64 = 251;
  ctx.r6.u64 = 255;
  ctx.r7.u64 = 256;
  return true;
}

}  // namespace n_827E3D10

// n_8280DBD8: left out, its code is the game's own (recompiled) with edits; natives.csv says what it does.

// ---------------------------------------------------------------------------------------------------------------------
// sub_8280C500 - the effect stage's check of a 1 KB channel block (r3 = 256 floats): r3 = 1 when every sample is finite
// and |x| <= 100 (0x8218CE54), else 0 at the first that is not. Finiteness is sub_828D8C78 (8 instructions, inlined):
// the sample as a double stored to the stack word r1 + 16 (stfd) and its top halfword read back (lhz) for the
// exponent. Console (e50 race, XT@827FF688): 13 samples inside the effect stage's copy n_827E45A8, on the sample loads
// of the loop; each sample is converted (lfs), stored as a doubleword to the stack, read back as a halfword (a narrower
// load of a store just made) and loaded and converted again for the |x| test. Here: both tests on the single's bits
// (exponent 0xFF: not finite; magnitude bits over 0x42C80000: over 100; NaNs have stopped at the first test), the
// conversion (rex::ppc::SingleToDoubleAnyMode, the copy's) and the stack doubleword only for the last sample tested.
// Writes what the copy writes: its frame saves (the link register at r1 - 8 as REX_DEAD_LR_SAVE stores it, zeros for
// the locals r30, r31, f31 at r1 - 24 / - 16 / - 32), the back chain at r1 - 112, the last sample's double at r1 - 96.
// Registers as the copy leaves them: f1 (the last sample, as a double), r3. Declines: the block or the frame wrapping
// or crossing the physical view, the block overlapping the frame.
namespace n_8280C500 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace pgr4a;
  if (!katamari::KOn(kP4BlockCheck)) [[unlikely]] return false;
  const uint32_t p = ctx.r3.u32, sp = ctx.r1.u32;
  if (!detail::Straight(p, 1024) || !detail::Straight(sp - 112u, 112) || pgr4::Overlap(p, 1024, sp - 112u, 112))
      [[unlikely]]
    return false;
  s.Hand(kP4BlockCheck, 1024);
  if (!s.Note(sp - 112u, 112)) [[unlikely]] return true;
  PPCRegister r12{};
  REX_LR_READ(r12);
  REX_DEAD_LR_SAVE(pgr4::PutW(base, sp - 8u, r12.u32));
  REX_DEAD_SAVE(PutD(base, sp - 24u, 0));
  REX_DEAD_SAVE(PutD(base, sp - 16u, 0));
  REX_DEAD_SAVE(PutD(base, sp - 32u, 0));
  REX_CHAIN_STORE(pgr4::PutW(base, sp - 112u, sp));
  const uint8_t* q = ::banjo::hot::Raw(base, p);
  uint32_t i = 0, w = 0, ok = 1;
  for (; i < 256; ++i) {
    w = katamari::LoadW(q + 4u * i);
    if ((w & 0x7F800000u) == 0x7F800000u || (w & 0x7FFFFFFFu) > 0x42C80000u) {
      ok = 0;
      break;
    }
  }
  if (i == 256) w = katamari::LoadW(q + 1020);
  const double f1 = rex::ppc::SingleToDoubleAnyMode(w);
  PutD(base, sp - 96u, std::bit_cast<uint64_t>(f1));
  ctx.f1.f64 = f1;
  ctx.r3.u64 = ok;
  return true;
}

}  // namespace n_8280C500

// ---------------------------------------------------------------------------------------------------------------------
// sub_828D8C78 - is f1 finite (the C runtime's _finite of a double): stfd f1,16(r1), lhz of the doubleword's top
// halfword, r3 = 0 when its exponent field is all ones (infinity or NaN), else 1. 8 instructions, inlined (a member)
// into the copies of its callers (the effect stage's block check before its native, the XAudio limiter check
// sub_8280E918 and six others). Console (e50 race, XT@8291DA20): 7 samples inside n_8280E918 alone, on the halfword
// load of the doubleword just stored (a narrower load of a store in flight). Here: the doubleword stored as the
// original does (r1 + 16; a stack store, no card), r3 from the register's bits. Registers as the copy leaves them: r3.
// Declines: the stack doubleword wrapping or crossing the physical view.
namespace n_828D8C78 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace pgr4a;
  if (!katamari::KOn(kP4Finite)) [[unlikely]] return false;
  const uint32_t a = ctx.r1.u32 + 16u;
  if (!detail::Straight(a, 8)) [[unlikely]] return false;
  s.Hand(kP4Finite, 0);
  if (!s.Note(a, 8)) [[unlikely]] return true;
  const uint64_t d = ctx.f1.u64;
  PutD(base, a, d);
  ctx.r3.u64 = (uint32_t(d >> 48) & 0x7FF0u) == 0x7FF0u ? 0u : 1u;
  return true;
}

}  // namespace n_828D8C78
