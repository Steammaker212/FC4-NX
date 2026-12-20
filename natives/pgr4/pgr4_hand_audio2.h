// From pgr4-nx-natives's app/src/cpu/hot/pgr4_hand_audio2.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
namespace pgr4a2 {

// A guest vector as the copies hold it (lvx128: the 16 bytes reversed, so lane 3 is the guest's element 0).
[[gnu::always_inline]] inline simde__m128 LdV(uint8_t* base, uint32_t a) {
  return simde_mm_castsi128_ps(REX_BSWAP128(simde_mm_load_si128((simde__m128i*)::banjo::hot::Raw(base, a))));
}
[[gnu::always_inline]] inline void StV(uint8_t* base, uint32_t a, simde__m128 v) {
  simde_mm_store_si128((simde__m128i*)::banjo::hot::Raw(base, a), REX_BSWAP128(simde_mm_castps_si128(v)));
}
[[gnu::always_inline]] inline void SetV(PPCVRegister& r, simde__m128 v) { simde_mm_store_ps(r.f32, v); }

}  // namespace pgr4a2

// ---------------------------------------------------------------------------------------------------------------------
// sub_82912960 - XAudio's ramped channel mix (XAUDIO's MixFrameBufferChannel, hand-written VMX in the library): r3 =
// the destination channel, r4 = the source, r5 = the gain at the first sample (a vector, address rounded down to 16),
// r6 = the gain step per sample (likewise), r7 = the samples. dcbt of every 128 bytes of the destination first, then
// the four lanes' gains g0 = gain, g1 = g0 + s, g2 = g0 + 2s, g3 = g0 + (2s + s), step 4s = 2s + 2s (flush on), and per
// 64 bytes: dst_k = src_k * g_k + dst_k (vmaddfp, fused in this build), the four destination vectors loaded before
// the four stores, each gain + 4s.
// REUSED: banjo-nx's native of the same library routine (n_rex_XAudioMixFrameBufferChannel: Banjo's XDK has it at a
// fixed 256 samples; this build's takes r7, so the block count and the registers are this copy's).
// Console (e50 race, XT@8291DA20): 86 samples inside the XAudio router copy n_82912A88 (its callee; 5.1 % of the
// thread): 26 on the four stores (each a guard note and a store-card test, a byte reversal), 17 on the loads, 16 on the
// dcbt loop, 9 on the flush-mode switch. Here: the copy's operations block by block, the card tests made once for the
// destination's range. The dcbt loop and the switch stay (the copy's).
// Writes: the zero the copy stores at r1 - 8 (its r31 save), the destination blocks and their cards. Flush mode on.
// Registers as the copy leaves them: r3-r10, v0-v13.
// Declines: a destination or source not 16-byte aligned, ranges that wrap or cross the physical view, the r31 save
// slot inside the destination.
namespace n_82912960 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace pgr4a2;
  if (!katamari::KOn(kP4RampMix)) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, src = ctx.r4.u32, gp = ctx.r5.u32 & ~15u, stp = ctx.r6.u32 & ~15u;
  const uint32_t n = ctx.r7.u32, sp = ctx.r1.u32;
  const uint32_t lines = (n >> 5) & 0x1FFFFFFu, quads = n >> 2;
  const uint32_t blocks = quads ? ((quads - 1u) >> 2) + 1u : 0u;
  const uint32_t len = 64u * blocks;
  if (((dst | src) & 15u) || !detail::Straight(gp, 16) || !detail::Straight(stp, 16) ||
      !detail::Straight(sp - 8u, 8)) [[unlikely]]
    return false;
  if (len && (!detail::Straight(dst, len) || !detail::Straight(src, len) || pgr4::Overlap(dst, len, sp - 8u, 8)))
      [[unlikely]]
    return false;
  if (lines && !detail::Straight(dst, 128u * lines)) [[unlikely]] return false;
  s.Hand(kP4RampMix, n);
  if (!s.Note(sp - 8u, 8)) [[unlikely]] return true;
  if (len && !s.Note(dst, len)) [[unlikely]] return true;
  REX_DEAD_SAVE(pgr4a::PutD(base, sp - 8u, 0));
  uint64_t r9 = ctx.r9.u64;
  const uint64_t lines64 = lines;
  for (uint32_t i = 0; i < lines; ++i) {
    r9 = uint32_t(i << 7);
    REX_PREFETCH(uint32_t(r9) + dst, 0);
  }
  simde__m128 v0 = LdV(base, stp);
  ctx.fpscr.enableFlushMode();
  simde__m128 v11 = simde_mm_add_ps(v0, v0);
  simde__m128 v13 = LdV(base, gp);
  simde__m128 v12 = simde_mm_add_ps(v13, v0);
  simde__m128 v10 = simde_mm_add_ps(v11, v0);
  v0 = simde_mm_add_ps(v11, v11);
  v11 = simde_mm_add_ps(v13, v11);
  v10 = simde_mm_add_ps(v13, v10);
  if (!quads) {
    ctx.r9.u64 = r9;
    ctx.r10.u64 = lines64;
    SetV(ctx.v0, v0);
    SetV(ctx.v10, v10);
    SetV(ctx.v11, v11);
    SetV(ctx.v12, v12);
    SetV(ctx.v13, v13);
    return true;
  }
  simde__m128 v1{}, v2{}, v3{}, v4{}, v5{}, v6{}, v7{}, v8{}, v9{};
  uint32_t d = dst, q = src;
  for (uint32_t b = 0; b < blocks; ++b, d += 64u, q += 64u) {
    v8 = v13;
    v9 = LdV(base, d + 48);
    v4 = LdV(base, q + 48);
    v3 = LdV(base, q);
    v7 = v12;
    v6 = v11;
    v9 = REX_VMADDFP(v4, v10, v9);
    v2 = LdV(base, d);
    v8 = REX_VMADDFP(v3, v8, v2);
    v5 = LdV(base, q + 32);
    v4 = LdV(base, q + 16);
    v13 = simde_mm_add_ps(v13, v0);
    v1 = LdV(base, d + 16);
    v3 = LdV(base, d + 32);
    v7 = REX_VMADDFP(v4, v7, v1);
    v6 = REX_VMADDFP(v5, v6, v3);
    v12 = simde_mm_add_ps(v12, v0);
    v11 = simde_mm_add_ps(v11, v0);
    v10 = simde_mm_add_ps(v10, v0);
    StV(base, d + 48, v9);
    StV(base, d, v8);
    StV(base, d + 16, v7);
    StV(base, d + 32, v6);
  }
  pgr4a::CardV(base, dst, len);
  // The registers as the copy's 64-bit arithmetic leaves them (the arguments' upper halves included).
  const uint64_t r5 = ctx.r3.u64 - ctx.r4.u64;
  const uint64_t r11 = ctx.r4.u64 + 32u + 64u * uint64_t(blocks - 1u);  // the source's +32 of the last block
  const uint64_t r10e = ctx.r3.u64 + 48u + 64u * uint64_t(blocks - 1u);   // the last block's +48
  ctx.r3.s64 = -32;
  ctx.r4.s64 = -16;
  ctx.r5.u64 = r5;
  ctx.r6.u64 = r5 + r11;
  ctx.r7.u64 = r10e - 32u;
  ctx.r8.u64 = r10e - 48u;
  ctx.r9.u64 = 0;
  ctx.r10.u64 = r10e + 64u;
  SetV(ctx.v0, v0);
  SetV(ctx.v1, v1);
  SetV(ctx.v2, v2);
  SetV(ctx.v3, v3);
  SetV(ctx.v4, v4);
  SetV(ctx.v5, v5);
  SetV(ctx.v6, v6);
  SetV(ctx.v7, v7);
  SetV(ctx.v8, v8);
  SetV(ctx.v9, v9);
  SetV(ctx.v10, v10);
  SetV(ctx.v11, v11);
  SetV(ctx.v12, v12);
  SetV(ctx.v13, v13);
  return true;
}

}  // namespace n_82912960

// ---------------------------------------------------------------------------------------------------------------------
// sub_826A4B88 - XMemCpy (the XDK's XMCORE block copy): r3 = destination, r4 = source, r5 = bytes; r3 returned. Under
// 16 bytes: a doubleword (both 8-aligned, 8 or more), words through the C runtime's small memcpy sub_828D8238, then
// bytes (the loop steps by the word at 0x82A639D0, 1). From 16: dcbt of the source's first KB, the destination's
// head to 16 by stvlx, then 16-byte chunks to its 128 alignment (lvx / vperm / stvx), the first whole line dcbzl'd
// with its counter and limit kept in the stack words r1 - 176 + 80 / 84 (stored and reloaded each pass), 128-byte
// blocks (raw lvx / stvx when the source is 16-aligned then, dcbzl ahead; else the unaligned block copier
// sub_826B2250), 16-byte chunks and the tail by stvrx. Every zeroed line lies inside the destination, so what memory
// keeps is the copy of the bytes.
// Console (e50 race): about 45 samples on the audio threads, inside the copies of the mixer's voice functions
// (n_82801120 24, n_82805820 15, n_827EB728 / n_827EC6E0 5) and more on the game's other threads, which inline it
// into many copies: spread over the 16-byte loads and stores, each store with a guard note and a store-card test, the
// stack round trips of the dcbzl loop's counter, the prefetch loop. Here: one copy of the bytes and one card pass,
// and the frame words the copy leaves (the back chain at r1 - 176; from 16 bytes the chunk count at +88, the block
// bytes at +92, the dcbzl limit at +84 and its counter at +80, and lvsl's permute vector stored at (+96) & ~15).
// REUSED: the memcpy natives' contract of banjo-nx / sa2-nx (r3 and r1 kept, the copy one memmove and one card range);
// XMemCpy itself had no native in any port (pokersmash-nx set it aside), so its frame words are this native's.
// Registers as the copy leaves them: r1, r3. Declines: zero-length or overlapping ranges, ranges that wrap or cross the
// physical view, either range over the frame words, the byte loop's step word not 1.
namespace n_826A4B88 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4XMemCpy)) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, src = ctx.r4.u32, n = ctx.r5.u32, sp = ctx.r1.u32;
  const uint32_t F = sp - 176u;
  if (!n || !detail::Straight(dst, n) || !detail::Straight(src, n) || pgr4::Overlap(dst, n, src, n) ||
      !detail::Straight(F, 128) || pgr4::Overlap(dst, n, F, 128) || pgr4::Overlap(src, n, F, 128)) [[unlikely]]
    return false;
  if (n < 16) {
    // The bytes the byte loop copies: what is left after the doubleword and the words.
    uint32_t left = n, at = src;
    if (left >= 8 && !(at & 7u)) left -= 8, at += 8;
    if (!(at & 3u) && left >= 4) left &= 3u;
    if (left && pgr4::GetW(base, 0x82A639D0u) != 1u) [[unlikely]] return false;
  }
  s.Hand(kP4XMemCpy, n);
  if (!s.Note(F, 128) || !s.Note(dst, n)) [[unlikely]] return true;
  pgr4::PutW(base, F, sp);
  if (n >= 16) {
    const uint32_t head = (0u - dst) & 15u;
    const uint32_t rest = n - head;
    uint32_t r8 = ((0u - dst) >> 4) & 7u;
    if ((rest >> 4) < r8) r8 = rest >> 4;
    const uint32_t r28 = (rest - (r8 << 4)) & 0xFFFFFF80u;
    const uint32_t r10 = r28 < 128u ? r28 : 128u;
    pgr4::PutW(base, F + 88, r8);
    pgr4::PutW(base, F + 92, r28);
    pgr4::PutW(base, F + 84, r10);
    pgr4::PutW(base, F + 80, r10 ? 128u : 0u);
    const uint32_t r31 = src + head;
    simde_mm_store_si128((simde__m128i*)::banjo::hot::Raw(base, (F + 96u) & ~15u),
                         REX_BSWAP128(simde_mm_load_si128((simde__m128i*)&VectorShiftTableL[(r31 & 0xF) * 16])));
  }
  std::memmove(::banjo::hot::Raw(base, dst), ::banjo::hot::Raw(base, src), n);
  pgr4a::CardV(base, dst, n);
  return true;
}

}  // namespace n_826A4B88

// ---------------------------------------------------------------------------------------------------------------------
// sub_82818178 - int16 PCM to float: r3 = n samples (at most 1024: more calls an assert), r4 = the big-endian int16
// input (any 2-byte address), r5 = the float output: out[i] = in[i] * 2^-15. dcbt of the input first; then single
// samples until the output is 16-byte aligned (each through the stack doubleword r1 - 192 + 80: std, lfd, fcfid,
// frsp, fmuls by 2^-15 from 0x82223178), 32 at a time (lvlx / lvrx, vupkhsh / vupklsh, vcfsx 15), 8 at a time, 4 at a
// time (through the stack doublewords +80, +88, +96, +104), then single samples (+104). Every form gives the same
// exact value (an int16 times 2^-15 is a float).
// REUSED: blur-nx's native of the same routine in Blur's build (n_822D92D8: "int16 -> float x 2^-15", the same
// structure and constant), written again for this build's loop bounds and frame words.
// Console (e50 race, XT@827FF688): 30 samples (its own in-place symbol), most in the 32-sample loop: of 28 inside it,
// 9 on the eight vector stores of each pass (each a guard note and a store-card test), 4 on the unaligned input
// loads and their merged-load checks, 3 on the dcbt loop. Here: the samples converted in one pass with one card range;
// the frame words as the copy's loops leave them. The dcbt loop stays.
// Writes: the back chain at r1 - 192, the stack doublewords the scalar loops leave, the output and its cards. Flush
// mode off, as the copy leaves it. Registers as the copy leaves them: r1, r3 (n less the last singles).
// Declines: n over 1024 (the copy calls its assert), an output not 4-byte aligned, ranges that wrap or cross the
// physical view, the output overlapping the input or the frame words.
namespace n_82818178 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4Pcm16)) [[unlikely]] return false;
  const uint32_t n = ctx.r3.u32, in = ctx.r4.u32, out = ctx.r5.u32, sp = ctx.r1.u32;
  const uint32_t F = sp - 192u;
  if (n > 1024u || (out & 3u) || !detail::Straight(F, 112) || !detail::Straight(in, 2u * n + 2u) ||
      !detail::Straight(out, 4u * n + 4u) || pgr4::Overlap(out, 4u * n, in, 2u * n) ||
      pgr4::Overlap(out, 4u * n, F, 112) || pgr4::Overlap(in, 2u * n, F, 112)) [[unlikely]]
    return false;
  // The copy's loop bounds: the head (to the output's 16-byte alignment), 32s, 8s, 4s, then singles.
  uint32_t i = 0;
  uint32_t head = 0;
  if (out & 15u)
    for (uint32_t r8 = out & 15u; r8 < 16u && head < n; r8 += 4u) ++head;
  i = head;
  uint32_t e = (((n - i) & ~31u) + i) & ~31u;
  if (i < e) i += 32u * (((e - i - 1u) >> 5) + 1u);
  e = (((n - i) & ~7u) + i) & ~7u;
  if (i < e) i += 8u * (((e - i - 1u) >> 3) + 1u);
  const uint32_t quad_from = i;
  uint32_t quads = 0;
  if (int32_t(n - i) >= 4) quads = ((n - i - 4u) >> 2) + 1u;
  i += 4u * quads;
  if (i > n) [[unlikely]] return false;  // (never: the copy's bounds stay inside n)
  s.Hand(kP4Pcm16, n);
  if (!s.Note(F, 112) || !s.Note(out, 4u * n)) [[unlikely]] return true;
  pgr4::PutW(base, F, sp);
  const uint8_t* p = ::banjo::hot::Raw(base, in);
  uint8_t* q = ::banjo::hot::Raw(base, out);
  for (uint32_t k = 0; k < n; ++k) {
    uint16_t h;
    std::memcpy(&h, p + 2u * k, 2);
    const float f = float(int16_t(__builtin_bswap16(h))) * 0x1p-15f;
    const uint32_t w = __builtin_bswap32(std::bit_cast<uint32_t>(f));
    std::memcpy(q + 4u * k, &w, 4);
  }
  pgr4a::CardV(base, out, 4u * n);
  // The stack doublewords: the last sample through each (the head's +80, the 4s' +80..+104, the singles' +104).
  auto sample = [&](uint32_t k) {
    uint16_t h;
    std::memcpy(&h, p + 2u * k, 2);
    return uint64_t(int64_t(int16_t(__builtin_bswap16(h))));
  };
  if (head) pgr4a::PutD(base, F + 80, sample(head - 1u));
  if (quads) {
    const uint32_t k = quad_from + 4u * (quads - 1u);
    for (uint32_t j = 0; j < 4; ++j) pgr4a::PutD(base, F + 80 + 8 * j, sample(k + j));
  }
  if (i < n) pgr4a::PutD(base, F + 104, sample(n - 1u));
  ctx.fpscr.disableFlushMode();
  ctx.r3.u64 = i;  // the samples counted before the singles (whose loop leaves r3 alone)
  return true;
}

}  // namespace n_82818178
