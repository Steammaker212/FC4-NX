// From pgr4-nx-natives's app/src/cpu/hot/pgr4_hand_audio3.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
// ---------------------------------------------------------------------------------------------------------------------
// sub_82816A40 - a stream's buffer moved out and cleared: r3 and r4 two objects. The buffer word is at (r3 +16) +
// (r4 +44) (call that word P); the copy target object is (r3 +20) + (r4 +48) (O). It calls sub_8280F1C8 with r3 = O,
// r4 = the buffer *P, r5 = r4 + 4, which copies (O +24) 1 KB blocks from the buffer to ((O +8) << 2) + (r4 +28) with
// sub_827FF840 (its native n_827FF840: each block's 32-byte line in front cleared, then the copy; the count read again
// after each block) and sets the byte O +13 to 1; then it clears five KB from *P (read again for each KB) by eight
// dcbz128 a KB, the KB's address kept in the stack word r1 - 112 + 80 and the KB number in + 84, both stored and read
// back around every clear.
// Console (e50 race, XT@827FF688): 31 samples in its own in-place symbol, 22 of them in the clear on the stack reloads
// beside the DC ZVA pairs (the same cost as round 1's sub_827E35D0), 9 in the copies. Here: the copies block by block as
// n_827FF840 makes them, then one clear of the 5 KB and one card pass; the frame words as the copy leaves them (the
// link register's save at r1 - 8, r31's at r1 - 16, the back chain at r1 - 112, P at + 88, the last KB's address at
// + 80 and 5 at + 84, sub_8280F1C8's back chain at r1 - 240).
// Registers as the copy leaves them: r1, r3, r4, r5, r9, r10; with blocks copied also r6-r8 and v0-v13 (sub_827FF840's
// native's: r6-r9 its offsets, v0-v13 the last round's vectors). The link register as the copy's mtlr leaves it.
// Declines: the 1 KB copy native off (its key), a frame under 64 KB or over the physical view's edge, any object word
// in the frame, more than 4096 blocks, a destination or source not 16-byte aligned, ranges that wrap or cross the view,
// the source overlapping what the copies write, the copies writing the count word or P, the byte O +13 on P, the clear
// over the frame or P.
namespace n_82816A40 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace pgr4a;
  if (!katamari::KOn(kP4Clear5K) || !katamari::KOn(kP4Copy1K)) [[unlikely]] return false;
  const uint32_t sp = ctx.r1.u32;
  if (sp < 0x10000u || !detail::Straight(sp - 240u, 240)) [[unlikely]] return false;
  const uint32_t F = sp - 112u, F2 = F - 128u;
  // A guest word the copy reads after its first stores (the frame): outside the frame, inside one view.
  auto word = [&](uint32_t a) { return detail::Straight(a, 4) && !pgr4::Overlap(a, 4, F2, 240); };
  const uint32_t a3 = ctx.r3.u32, a4 = ctx.r4.u32;
  if (!word(a4 + 48u) || !word(a3 + 20u) || !word(a3 + 16u) || !word(a4 + 44u)) [[unlikely]] return false;
  const uint64_t obj64 = uint64_t(pgr4::GetW(base, a3 + 20u)) + pgr4::GetW(base, a4 + 48u);
  const uint64_t p64 = uint64_t(pgr4::GetW(base, a3 + 16u)) + pgr4::GetW(base, a4 + 44u);
  const uint32_t P = uint32_t(p64), O = uint32_t(obj64);
  if (!word(P)) [[unlikely]] return false;
  const uint32_t buf = pgr4::GetW(base, P);
  const uint64_t r5 = ctx.r4.u64 + 4u;
  const uint32_t a10 = uint32_t(r5) + 24u;
  if (!word(a10) || !detail::Straight(O, 28) || pgr4::Overlap(O, 28, F2, 240) || pgr4::Overlap(O + 13u, 1, P, 4))
      [[unlikely]]
    return false;
  const uint32_t r10 = pgr4::GetW(base, a10);
  const uint64_t dst64 = uint64_t(uint32_t(pgr4::GetW(base, O + 8u) << 2)) + r10;
  const uint32_t count = pgr4::GetW(base, O + 24u);
  if (count > 4096u) [[unlikely]] return false;
  const uint32_t dst = uint32_t(dst64), w0 = dst & ~31u;
  const uint32_t clen = count * 1024u, wlen = dst + clen - w0;
  if (count) {
    if (((dst | buf) & 15u) || !detail::Straight(w0, wlen) || !detail::Straight(buf, clen) ||
        pgr4::Overlap(w0, wlen, buf, clen) || pgr4::Overlap(w0, wlen, F2, 240) ||
        pgr4::Overlap(w0, wlen, O + 24u, 4) || pgr4::Overlap(w0, wlen, P, 4)) [[unlikely]]
      return false;
  }
  // Nothing writes P before the clear, so the clear starts at the buffer's 128-byte line.
  const uint32_t z0 = buf & ~127u;
  if (!detail::Straight(z0, 5120) || pgr4::Overlap(z0, 5120, F2, 240) || pgr4::Overlap(z0, 5120, P, 4)) [[unlikely]]
    return false;
  s.Hand(kP4Clear5K, clen + 5120u);
  if (!s.Note(sp - 16u, 16) || !s.Note(F, 4) || !s.Note(F + 80u, 12) || !s.Note(F2, 4)) [[unlikely]] return true;
  PPCRegister r12{};
  REX_LR_READ(r12);
  REX_DEAD_LR_SAVE(pgr4::PutW(base, sp - 8u, r12.u32));
  REX_DEAD_SAVE(PutD(base, sp - 16u, 0));
  REX_CHAIN_STORE(pgr4::PutW(base, F, sp));
  pgr4::PutW(base, F + 88u, P);
  REX_CHAIN_STORE(pgr4::PutW(base, F2, F));  // sub_8280F1C8's stwu
  if (count) {
    if (!s.Note(w0, wlen)) [[unlikely]] return true;
    // n_827FF840 block by block: a block 16 bytes past a 32-byte line first clears the 16 bytes in front of it (the
    // last 16 of the block before), then copies its KB.
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t d = dst + 1024u * i;
      if (d & 31u) std::memset(::banjo::hot::Raw(base, d & ~31u), 0, d & 31u);
      std::memcpy(::banjo::hot::Raw(base, d), ::banjo::hot::Raw(base, buf + 1024u * i), 1024);
    }
    CardV(base, w0, wlen);
    // The last block's vectors, read by n_827FF840 right after its copy (the clear below zeroes the buffer).
    using katamari::LoadV;
    using katamari::PutV;
    const uint8_t* const q = ::banjo::hot::Raw(base, buf + 1024u * (count - 1u)) + 768;
    PutV(ctx.v0, LoadV(q));
    PutV(ctx.v13, LoadV(q + 16));
    PutV(ctx.v12, LoadV(q + 32));
    PutV(ctx.v11, LoadV(q + 48));
    PutV(ctx.v10, LoadV(q + 64));
    PutV(ctx.v9, LoadV(q + 80));
    PutV(ctx.v8, LoadV(q + 96));
    PutV(ctx.v7, LoadV(q + 112));
    PutV(ctx.v6, LoadV(q + 128));
    PutV(ctx.v5, LoadV(q + 144));
    PutV(ctx.v4, LoadV(q + 160));
    PutV(ctx.v3, LoadV(q + 176));
    PutV(ctx.v2, LoadV(q + 192));
    PutV(ctx.v1, LoadV(q + 208));
  }
  if (!s.Note(O + 13u, 1)) [[unlikely]] return true;
  *::banjo::hot::Raw(base, O + 13u) = 1;
  CardV(base, O + 13u, 1);
  if (!s.Note(z0, 5120)) [[unlikely]] return true;
  std::memset(::banjo::hot::Raw(base, z0), 0, 5120);
  CardV(base, z0, 5120);
  pgr4::PutW(base, F + 80u, (4u << 10) + buf);
  pgr4::PutW(base, F + 84u, 5);
  r12.u64 = pgr4::GetW(base, sp - 8u);
  REX_LR_WRITE(r12);
  // The copy's return writes back r1, r3, r4, r5, r9, r10 (its locals: r5 = r4 + 4, r9 the count or n_827FF840's
  // 224, r10 the clear's last offset 896); the 1 KB copies' calls leave r6-r8 and v0-v13.
  ctx.r5.u64 = r5;
  ctx.r9.s64 = count ? 224 : 0;
  ctx.r10.s64 = 896;
  if (count) {
    ctx.r3.u64 = dst64 + 1024ull * count;
    ctx.r4.u64 = uint64_t(buf) + 1024ull * count;
    ctx.r6.s64 = 176;
    ctx.r7.s64 = 192;
    ctx.r8.s64 = 208;
  } else {
    ctx.r3.u64 = obj64;
    ctx.r4.u64 = buf;
  }
  return true;
}

}  // namespace n_82816A40

// ---------------------------------------------------------------------------------------------------------------------
// sub_82805FC0 - a voice's play position advanced by one block: r3 = the voice, r4 = its parameters. The pitch is
// interpolated from +104 to +108 by the parameter +12 (fsubs, fmadds), times 256 (from 0x8219A354): its integer part
// (fctidz, stored to the stack word r1 - 112 + 80 by stfiwx and read back) is added to the position +92, the rest
// (the integer as a doubleword through the same stack slot: std, fcfid, frsp; fsubs) to the fraction +100, which
// carries one into +92 at 1.0. When +92 reaches (+48) << 9 the voice's loop or end callbacks run (indirect calls); every
// sixth frame of the global counter at 0x82C94C34 the pitch's end becomes its start (+104 = +108, a quieted copy).
// When the voice's word +80 is set and bit 18 of that object's word +4 too, it first calls sub_82805EB0 (a lock).
// Console (e50 race, XT@827FF688): 22 samples in its own in-place symbol, 13 in this block: 6 on the read of the stack
// word just stored by stfiwx, the rest on the byte-reversed object loads and stores and their card tests. Here: the
// copy's operations in the same order and precision (the same macros), the integer taken from the register; the stack
// words stored as the copy leaves them (the link register's save at r1 - 8, r30's and r31's at r1 - 24 / r1 - 16, the
// back chain at r1 - 112, the doubleword at + 80).
// Registers as the copy leaves them: f11, f12, f13, r1, r3 (0), r9, r10. The flush mode as the copy sets it (disableFlushMode, before the
// arithmetic: the end-of-voice decline comes after it, where the copy would set the same mode before any float
// operation); the link register as the copy's mtlr leaves it.
// Declines: the lock call (word +80 set with its bit 18), the position reaching its end (the callbacks), a frame under
// 64 KB or over the view's edge, the voice's words +48..+123, the parameter word or the lock word in the frame or over
// the view's edge, the counter word on the voice's stored words.
namespace n_82805FC0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace pgr4a;
  if (!katamari::KOn(kP4VoicePos)) [[unlikely]] return false;
  const uint32_t sp = ctx.r1.u32;
  if (sp < 0x10000u || !detail::Straight(sp - 112u, 112)) [[unlikely]] return false;
  const uint32_t F = sp - 112u, v = ctx.r3.u32, prm = ctx.r4.u32 + 12u;
  if (!detail::Straight(v + 48u, 76) || pgr4::Overlap(v + 48u, 76, F, 112) || !detail::Straight(prm, 4) ||
      pgr4::Overlap(prm, 4, F, 112)) [[unlikely]]
    return false;
  const uint32_t lockobj = pgr4::GetW(base, v + 80u);
  if (lockobj) {
    if (!detail::Straight(lockobj + 4u, 4) || pgr4::Overlap(lockobj + 4u, 4, F, 112)) [[unlikely]] return false;
    if ((pgr4::GetW(base, lockobj + 4u) >> 18) & 1u) [[unlikely]] return false;  // sub_82805EB0 (a real call)
  }
  constexpr uint32_t kCounter = 0x82C94C34u;
  if (pgr4::Overlap(kCounter, 4, v + 92u, 12) || pgr4::Overlap(kCounter, 4, F, 112)) [[unlikely]] return false;
  // The block's arithmetic (the copy's statements, in the flush mode it sets).
  ctx.fpscr.disableFlushMode();
  double f0 = double(REX_LOAD_D_F32(v, 104));
  double f13 = double(REX_LOAD_D_F32(v, 108));
  f13 = REX_FSUBS(f13, f0);
  const double f12 = double(REX_LOAD_D_F32(prm, 0));
  const double f11 = double(REX_LOAD_D_F32(v, 100));
  const uint32_t pos = pgr4::GetW(base, v + 92u);
  f13 = REX_FMADDS_KNOWN(f13, f12, f0);
  f0 = double(std::bit_cast<float>(uint32_t(REX_RO_U32(0x8219A354, 0x43800000))));
  f0 = REX_FMULS(f13, f0);
  const uint32_t whole = uint32_t(uint64_t(rex::ppc::fctidz(f0)));  // stfiwx's low word, read back by lwz
  uint64_t r11 = uint64_t(pos) + whole;
  double fi = double(int64_t(uint64_t(whole)));  // std / lfd (forwarded) / fcfid
  fi = double(float(fi));
  f0 = REX_FSUBS(f0, fi);
  const double one = double(std::bit_cast<float>(uint32_t(REX_RO_U32(0x82258A24, 0x3F800000))));
  f0 = REX_FADDS(f0, f11);
  const float frac1 = float(f0);
  const bool carry = !(f0 < one);
  float frac2 = frac1;
  if (carry) {
    r11 += 1u;
    f0 = REX_FSUBS(f0, one);
    frac2 = float(f0);
  }
  const uint32_t limit = uint32_t(pgr4::GetW(base, v + 48u) << 9);
  if (!(uint32_t(r11) < limit)) [[unlikely]] return false;  // the loop / end callbacks (indirect calls)
  s.Hand(kP4VoicePos, 1);
  if (!s.Note(sp - 24u, 24) || !s.Note(F, 4) || !s.Note(F + 80u, 8) || !s.Note(v + 92u, 4) ||
      !s.Note(v + 100u, 4)) [[unlikely]]
    return true;
  PPCRegister r12{};
  REX_LR_READ(r12);
  REX_DEAD_LR_SAVE(pgr4::PutW(base, sp - 8u, r12.u32));
  REX_DEAD_SAVE(PutD(base, sp - 24u, 0));
  REX_DEAD_SAVE(PutD(base, sp - 16u, 0));
  REX_CHAIN_STORE(pgr4::PutW(base, F, sp));
  CardV(base, F + 80u, 4);  // stfiwx (a carded store); then std over it
  PutD(base, F + 80u, uint64_t(whole));
  pgr4::PutW(base, v + 92u, uint32_t(r11));
  StF(base, v + 100u, frac2);
  CardV(base, v + 92u, 4);
  CardV(base, v + 100u, 4);
  // Every sixth frame: +104 = +108 (the copy's quieted single copy).
  const uint32_t cnt = pgr4::GetW(base, kCounter);
  if (cnt % 6u == 5u) {
    if (!s.Note(v + 104u, 4)) [[unlikely]] return true;
    pgr4::PutW(base, v + 104u, rex::ppc::QuietSingleBits(pgr4::GetW(base, v + 108u)));
    CardV(base, v + 104u, 4);
  }
  r12.u64 = pgr4::GetW(base, sp - 8u);
  REX_LR_WRITE(r12);
  // The copy's return writes back f11, f12, f13, r1, r3, r9, r10: the fraction and the parameter as loaded, 1.0, and
  // the counter test's 2q and 6q (q = the counter / 6 by mulhwu with 0xAAAAAAAB, then >> 2).
  const uint32_t q = uint32_t((uint64_t(cnt) * 0xAAAAAAABull) >> 32) >> 2;
  const uint32_t q2 = q << 1;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = one;
  ctx.r3.u64 = 0;
  ctx.r9.u64 = q2;
  ctx.r10.u64 = uint32_t(uint32_t(uint64_t(q) + q2) << 1);
  return true;
}

}  // namespace n_82805FC0

// ---------------------------------------------------------------------------------------------------------------------
// sub_828057D0 - a voice's pitch set from a ratio (reached through a virtual call): r3 = the voice, f1 = the ratio.
// The voice's integer +44 (stored to the stack doubleword r1 - 16 and loaded back for fcfid, frsp) times the global
// float at 0x82A6D3DC times f1 (fmuls twice), clamped to [1/256, 4] by two fsel (from the constants 0x821AA730 and
// 0x82000FC4), stored to +108 as a single.
// Console (e50 race, XT@827FF688): 19 samples, all in its generated function (it had no machine copy: this round gives
// it a localized.txt line). The two clamps are each an fsel test, in the copies an integer test of the double's bits
// (fmov to a general register, two compares) on the chain from the load to the store. Here: the copy's operations
// (the same macros, the flush mode as the copy sets it) with each clamp as one float compare: the same truth table for
// a double made from a single, never a double denormal, in either flush mode (a NaN and a negative take the constant,
// -0.0 and +0.0 keep the value).
// Writes: the stack doubleword, +108 and its card. Registers as the copy leaves them: f12, f13; the flush mode.
// Declines: the stack doubleword, the voice's words or the global over the view's edge, the global on the stack slot.
namespace n_828057D0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace pgr4a;
  if (!katamari::KOn(kP4PitchClamp)) [[unlikely]] return false;
  const uint32_t sp = ctx.r1.u32, o = ctx.r3.u32;
  constexpr uint32_t kScale = 0x82A6D3DCu;
  if (!detail::Straight(sp - 16u, 8) || !detail::Straight(o + 44u, 4) || !detail::Straight(o + 108u, 4) ||
      pgr4::Overlap(kScale, 4, sp - 16u, 8)) [[unlikely]]
    return false;
  const uint32_t w = pgr4::GetW(base, o + 44u);
  s.Hand(kP4PitchClamp, 1);
  if (!s.Note(sp - 16u, 8)) [[unlikely]] return true;
  PutD(base, sp - 16u, uint64_t(w));
  ctx.fpscr.disableFlushMode();
  double f13 = double(float(double(int64_t(uint64_t(w)))));  // lfd of the doubleword just stored, fcfid, frsp
  double f0 = double(REX_LOAD_D_F32(0x82A70000u, -11300));
  f0 = REX_FMULS(f13, f0);
  f13 = double(std::bit_cast<float>(uint32_t(REX_RO_U32(0x821AA730, 0x3B800000))));
  f0 = REX_FMULS_L(f0, ctx.f1.f64);
  double f12 = REX_FSUBS(f0, f13);
  f0 = f12 >= 0.0 ? f0 : f13;  // fsel: f12 is a single's value (no double denormal)
  f13 = double(std::bit_cast<float>(uint32_t(REX_RO_U32(0x82000FC4, 0x40800000))));
  f12 = REX_FSUBS(f13, f0);
  f0 = f12 >= 0.0 ? f0 : f13;
  if (!s.Note(o + 108u, 4)) [[unlikely]] return true;
  StF(base, o + 108u, float(f0));
  CardV(base, o + 108u, 4);
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  return true;
}

}  // namespace n_828057D0
