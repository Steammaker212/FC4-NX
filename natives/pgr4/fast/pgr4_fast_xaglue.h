// pgr4-nx (2026-12-16): speed forms of XAudio glue natives, each beside the one it replaces (see notes_xaglue.md for why
// only this one is rewritten: the rest has nothing to cut once the generated Calls structs ask the natives).
//   n_82914978_v2   (bit 2)  XAudio's ring write (sdk/pgr4_sdk_audio_g1_natives.h n_82914978)
// Included inside `namespace banjo::hand` after sdk/pgr4_sdk_audio_g1_natives.h and pgr4_fast_router.h; no #include lines.
//   PGR4_FAST_ON(bit) default true; PGR4_FAST_STAT(k) default ((void)0): k = 1100 .. 1103 for this native.
// EXACT as the native it replaces: every guest byte (the same stores in the same order, the same store cards), r3 (hand.txt
// exact=r3). It declines nowhere the old one does not; a call whose result word (r6) lies over the object's pointer word or the
// context entry is passed to the old native (counter 1101), so that loads hoisted over the first store never see a changed word.

#ifndef PGR4_FAST_ON
#define PGR4_FAST_ON(bit) true
#endif
#ifndef PGR4_FAST_STAT
#define PGR4_FAST_STAT(k) ((void)0)
#endif

namespace n_82914978_v2 {

// Write(this = r3, idx = r4, bytes = r5, out = r6): see the old native. The ring entry is 96 bytes at (word this+8) + 96 idx; its
// words 0, 4, 36, 68 and the halfword 82 are read once and tracked in locals (the old native reads them again after each store).
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::pgr4_sdk_audio_g1;
  if (!PGR4_FAST_ON(2)) return ::banjo::hand::n_82914978::Native(ctx, base, s);
  const u32 o = ctx.r3.u32, off = ctx.r4.u32 * 96u, out = ctx.r6.u32;
  const u32 e = LdW(base, o + 8u) + off;
  // no store may change a word read after it: the result word (r6) and the entry stay off the pointer word this+8 and off each other
  const auto hit = [](u64 a, u64 an, u64 b, u64 bn) { return a < b + bn && b < a + an; };
  if (hit(out, 4, e, 96) || hit(out, 4, u64(o) + 8u, 4) || hit(u64(o) + 8u, 4, e, 96)) [[unlikely]] {
    PGR4_FAST_STAT(1101);
    return ::banjo::hand::n_82914978::Native(ctx, base, s);
  }
  PGR4_FAST_STAT(1100);
  const u32 w0 = LdW(base, e);
  u32 w4 = LdW(base, e + 4u), w36 = LdW(base, e + 36u);
  const u32 w68 = LdW(base, e + 68u);
  const u32 h = LdH(base, e + 82u);
  G1_ST(StW(s, base, out, ((w36 & 31u) << 8) + w68 + h));
  const u32 sz = (w0 >> 22) & 31u;
  u32 r10 = ctx.r5.u32 << (((w4 >> 29) & 1u) + 1u);
  u32 r31 = 0;
  if (h != 0) {
    const u32 r8 = 256u - h;
    if (r10 < r8) {
      r31 = r10;
      G1_ST(StH(s, base, e + 82u, r10 + h));
      r10 = 0;
    } else {
      r31 = r8;
      r10 -= r8;
      G1_ST(StH(s, base, e + 82u, 0));
      u32 r9 = (w36 & 31u) + 1u;
      if (!(r9 < sz)) r9 = 0;
      w36 = (w36 & ~31u) | (r9 & 31u);
      G1_ST(StW(s, base, e + 36u, w36));
      w4 |= 0x80000000u;
      G1_ST(StW(s, base, e + 4u, w4));
      if (r9 == 0) r10 = 0;
    }
  }
  u32 r8 = (r10 >> 8) & 0xFFFFFFu;
  const u32 r30 = r10 & 0xFFu;
  const u32 cur = w36 & 31u;
  const u32 rd = (w0 >> 27) & 31u;
  u32 r9 = 0;
  if (rd > cur) r9 = rd - cur;
  else if (rd < cur || (w4 & 0x80000000u) == 0) r9 = sz - cur;
  if (r8 != 0) {
    if (!(r8 < r9)) r8 = r9;
    r10 = cur + r8;
    r31 += r8 << 8;
    r9 -= r8;
    if (!(r10 < sz)) r10 = 0;
    G1_ST(StW(s, base, e + 36u, (w36 & ~31u) | (r10 & 31u)));
    w4 |= 0x80000000u;
    G1_ST(StW(s, base, e + 4u, w4));
  }
  if (r30 != 0 && r9 != 0) {
    r31 += r30;
    G1_ST(StH(s, base, e + 82u, r30));
  }
  const u32 r3 = r31 >> (((w4 >> 29) & 1u) + 1u);
  ctx.r3.u64 = r3;
  const u32 t = LdW(base, e + 76u);
  G1_ST(StW(s, base, e + 76u, t + r3));
  return true;
}

}  // namespace n_82914978_v2
