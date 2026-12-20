// pgr4-nx (2026-12-16): the speed rewrite of XAudio's router (the ramped mix of a voice into the output channels).
//   n_82912A88_v2   the native of sub_82912A88 (the mixer's block routine)
// and, because 82912960 (the kernel, pgr4_hand_audio2.h) has no other caller than 82912A88's two paths, it does the kernel's
// work itself (no C::sub_82912960 call; with the bit off, or where it declines, the recompiled code runs).
//
// Included like the tree's own natives: inside `namespace banjo::hand`, after sdk/pgr4_sdk_audio_g1_natives.h (it uses its
// helpers, macros and the old native); no #include lines. NEON only (__aarch64__, or PGR4_FAST_NEON_TEST on the PC through
// simde); anywhere else the old native runs.
//
//   PGR4_FAST_ON(bit)  run-time test of the A/B word, default true. Bit 1 = this native (old native when false).
//   PGR4_FAST_STAT(k)  counters, default ((void)0). k = 1000 .. 1029 for this native (listed in notes.md).
//
// EXACT, as the native it replaces: every guest byte (samples, entry words, lock words, store cards), r1 and r3 (hand.txt:
// exact=r1,r3), the flush-mode state, the calls the original makes in its order (the kernel imports of the lock,
// 82915588 in the format-change mode). It never declines: whatever it does not do in its fast form (an alias between the
// entries and the samples, more than 64 entries, source and destination overlapping) it does as the original does, entry by
// entry (the same kernels, one route a pass, the entry read when its turn comes). Only a sample buffer that is not one
// stretch of host memory goes to the old native, before anything is done.
//
// What is different from the old native (details and cycle arithmetic in notes.md):
//  * the kernel's mix loop: 48 AArch64 instructions a 64 bytes in the old compile, 24..26 here (rev32 instead of tbl, no
//    register moves, no per-load index arithmetic); a steady gain (start == end, a voice at rest) is one splat register and
//    no gain adds; the same fused multiply-adds in the same order, so the samples are the old native's bit for bit.
//  * routes into the same destination channel are mixed in ONE pass (up to 3 at a time, in the entries' order, the
//    destination loaded and stored once; each step rounded to single as the store between two passes rounded it).
//  * copy mode (byte +26 set): only the last route into a channel is made (the earlier ones are overwritten whole), the
//    1 KB copies and clears of the no-entry path are inline.
//  * the first two calls of the original (82915400: three words of each buffer object to the frame) are inline; the frame
//    words nobody reads afterwards are not written.
//  * a prefetch of the source and destination lines kAhead blocks ahead (a hint; PGR4_FAST_ROUTER_AHEAD 0 turns it off).

#ifndef PGR4_FAST_ON
#define PGR4_FAST_ON(bit) true
#endif
#ifndef PGR4_FAST_STAT
#define PGR4_FAST_STAT(k) ((void)0)
#endif
#ifndef PGR4_FAST_ROUTER_AHEAD
#define PGR4_FAST_ROUTER_AHEAD 6
#endif

#if defined(__aarch64__) || defined(PGR4_FAST_NEON_TEST)
#define PGR4_FR_NEON 1
#else
#define PGR4_FR_NEON 0
#endif

namespace pgr4_fast_router {

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;
using ::banjo::hand::pgr4_sdk_audio_g1::LdB;
using ::banjo::hand::pgr4_sdk_audio_g1::LdW;

// Counter numbers (PGR4_FAST_STAT).
enum : unsigned {
  kStCalls = 1000,        // calls taken by the new native
  kStOldBuffers,          // 1001: sent to the old native: a sample buffer that is not one stretch of host memory
  kStFormat,              // 1002: byte +26 == 1 (82915588 called)
  kStNoEntries,           // 1003: no entries (pass-through of channel to channel)
  kStPlanAdd,             // 1004: entries, add mode, planned (grouped)
  kStPlanCopy,            // 1005: entries, copy mode, planned (last route a channel)
  kStSlowCount,           // 1006: entries mixed one by one: more than kMaxRoutes entries
  kStSlowAlias,           // 1007: the sum of the refusal counters 1022..1028 (one for every term of the plan that refused)
  kStRoutesSteady,        // 1008: routes with a steady gain
  kStRoutesRamp,          // 1009: routes with a ramping gain
  kStGroup1,              // 1010: passes with 1 / 2 / 3 routes (add mode)
  kStGroup2,              // 1011
  kStGroup3,              // 1012
  kStCopyDead,            // 1013: copy-mode routes not made (overwritten by a later route into the same channel)
  kStCopyZero,            // 1014: channels cleared (copy mode, no source channel)
  kStNoEntAdd,            // 1015: no-entry path: channels added
  kStNoEntCopy,           // 1016: no-entry path: channels copied
  kStSkippedEntries,      // 1017: entries with a channel index out of range (nothing done)
  kStUnlocked,            // 1018: calls that made the outer lock
  kStCopyRoutes,          // 1019: copy-mode routes made
  kStZeroCall,            // 1020: a clear of 1 KB that is not 128-aligned: the original's XMemSet call
  kStCopyCall,            // 1021: a copy of 1 KB that is not 128-aligned or overlaps: the original's XMemCpy call
  kStRefStraight,         // 1022: plan refused: the entry list is not one stretch of host memory
  kStRefListRouter,       // 1023: plan refused: the entry list overlaps the router's fields +16 .. +26
  kStRefListSource,       // 1024: plan refused: the entry list overlaps the source channels
  kStRefListDest,         // 1025: plan refused: the entry list overlaps the destination channels
  kStRefRouterDest,       // 1026: plan refused: the router's fields overlap the destination channels
  kStRefSourceDest,       // 1027: plan refused: source and destination channels overlap
  kStRefCopyAlign,        // 1028: plan refused: copy mode, destination not on a 128-byte line, and an entry clears a channel
};

[[gnu::always_inline]] inline bool Straight(u32 a, u64 n) {
  if (u64(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(u32(a + n - 1u));
}
[[gnu::always_inline]] inline bool Overlap(u32 a, u64 an, u32 b, u64 bn) {
  return an != 0 && bn != 0 && u64(a) < u64(b) + bn && u64(b) < u64(a) + an;
}

constexpr u32 kLock = 0x82CAD214u;
constexpr u32 kMaxRoutes = 64;  // entries the one-pass plan holds
constexpr u32 kGroup = 3;       // most routes mixed into one destination in one pass
constexpr u32 kAhead = PGR4_FAST_ROUTER_AHEAD;

#if PGR4_FR_NEON

using f32x4 = float32x4_t;

[[gnu::always_inline]] inline f32x4 Ld4(const u8* p) { return vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(p))); }
[[gnu::always_inline]] inline void St4(u8* p, f32x4 v) { vst1q_u8(p, vrev32q_u8(vreinterpretq_u8_f32(v))); }
// a * b + c as the build's vmaddfp: one fused multiply-add (REX_VMX_FUSED_MADD, the Switch's), else a multiply and an add.
#if defined(REX_VMX_FUSED_MADD) || defined(PGR4_FAST_TEST_FUSED)
[[gnu::always_inline]] inline f32x4 Madd(f32x4 a, f32x4 b, f32x4 c) { return vfmaq_f32(c, a, b); }
#else
[[gnu::always_inline]] inline f32x4 Madd(f32x4 a, f32x4 b, f32x4 c) { return vaddq_f32(vmulq_f32(a, b), c); }
#endif
// a line asked for ahead of its use: a hint (no fault, nothing read)
[[gnu::always_inline]] inline void PfR([[maybe_unused]] const u8* p) {
  if constexpr (kAhead != 0) __builtin_prefetch(p, 0, 3);
}
[[gnu::always_inline]] inline void PfW([[maybe_unused]] const u8* p) {
  if constexpr (kAhead != 0) __builtin_prefetch(p, 1, 3);
}

// One route, ready to mix: the source channel, the lane gains of the first vector (start + step * k, as the original
// builds them) and 4 * step (the original's second stored float), and whether the gain never changes.
struct Route {
  const u8* p;
  float g[4];
  float s4;
  bool steady;
};

struct Gains {
  f32x4 g0, g1, g2, g3, s16;
};
// The kernel's four gain vectors of a block of 16 samples and their step: g, g + s, g + (s + s), g + ((s + s) + s) and
// (s + s) + (s + s), s = splat(4 * step) (the original's v13 + v0, v13 + v11, v13 + v10 and v11 + v11 of 82912960).
template <bool kSteady>
[[gnu::always_inline]] inline Gains InitGains(const Route& r) {
  Gains o;
  if constexpr (kSteady) {
    o.g0 = o.g1 = o.g2 = o.g3 = vdupq_n_f32(r.g[0]);
    o.s16 = vdupq_n_f32(0.0f);
  } else {
    const f32x4 s = vdupq_n_f32(r.s4);
    const f32x4 s2 = vaddq_f32(s, s);
    const f32x4 s3 = vaddq_f32(s2, s);
    o.g0 = vld1q_f32(r.g);
    o.g1 = vaddq_f32(o.g0, s);
    o.g2 = vaddq_f32(o.g0, s2);
    o.g3 = vaddq_f32(o.g0, s3);
    o.s16 = vaddq_f32(s2, s2);
  }
  return o;
}
template <bool kSteady>
[[gnu::always_inline]] inline void StepRoute(f32x4& x0, f32x4& x1, f32x4& x2, f32x4& x3, const u8*& p, Gains& g) {
  x0 = Madd(Ld4(p), g.g0, x0);
  x1 = Madd(Ld4(p + 16), g.g1, x1);
  x2 = Madd(Ld4(p + 32), g.g2, x2);
  x3 = Madd(Ld4(p + 48), g.g3, x3);
  p += 64;
  if constexpr (!kSteady) {
    g.g0 = vaddq_f32(g.g0, g.s16);
    g.g1 = vaddq_f32(g.g1, g.s16);
    g.g2 = vaddq_f32(g.g2, g.s16);
    g.g3 = vaddq_f32(g.g3, g.s16);
  }
}
// dst = dst + src_k * g_k for the K routes in order, over one channel (256 floats): per 64 bytes the destination loaded
// and stored once. CM bit k = route k has a steady gain. (The order of operations inside a block is the original's: the
// four destination vectors are loaded before any store, so a source that overlaps the destination reads what the old
// kernel read.)
template <u32 K, u32 CM, size_t... I>
[[gnu::always_inline]] inline void MixAddI(u8* d, const Route* r, std::index_sequence<I...>) {
  Gains g[K] = {InitGains<(CM >> I & 1u) != 0>(r[I])...};
  const u8* p[K] = {r[I].p...};
  for (u32 b = 0; b < 16; ++b, d += 64) {
    if constexpr (kAhead != 0) {
      PfW(d + 64 * kAhead);
      (PfR(p[I] + 64 * kAhead), ...);
    }
    f32x4 x0 = Ld4(d), x1 = Ld4(d + 16), x2 = Ld4(d + 32), x3 = Ld4(d + 48);
    (StepRoute<(CM >> I & 1u) != 0>(x0, x1, x2, x3, p[I], g[I]), ...);
    St4(d, x0);
    St4(d + 16, x1);
    St4(d + 32, x2);
    St4(d + 48, x3);
  }
}
template <u32 K, u32 M = 0>
[[gnu::always_inline]] inline void MixAddDispatch(u32 cm, u8* d, const Route* r) {
  if (cm == M) {
    MixAddI<K, M>(d, r, std::make_index_sequence<K>());
  } else if constexpr (M + 1 < (1u << K)) {
    MixAddDispatch<K, M + 1>(cm, d, r);
  }
}
// n (1 .. kGroup) routes, in one pass.
inline void MixGroup(u8* d, const Route* r, u32 n) {
  u32 cm = 0;
  for (u32 k = 0; k < n; ++k) cm |= u32(r[k].steady) << k;
  if (n == 1)
    MixAddDispatch<1>(cm, d, r);
  else if (n == 2)
    MixAddDispatch<2>(cm, d, r);
  else
    MixAddDispatch<3>(cm, d, r);
}
// The first blocks of a pass's streams, asked for before it (and while the one before it runs).
[[gnu::always_inline]] inline void Warm([[maybe_unused]] const u8* d, [[maybe_unused]] const Route* r, [[maybe_unused]] u32 n) {
  if constexpr (kAhead != 0) {
    for (u32 b = 0; b < kAhead; ++b) {
      PfW(d + 64 * b);
      for (u32 k = 0; k < n; ++k) PfR(r[k].p + 64 * b);
    }
  }
}

// dst = src * gain (the router's copy mode, vmulfp128 v11 * v13): the gain of vector i is g(i-1) + 4 * step, a chain
// of 64 adds (the original's v0 = v0 + v12 once a vector); steady: no chain. Four vectors a step, loaded before they are
// stored; the chain in the original's order.
template <bool kSteady>
[[gnu::always_inline]] inline void MixScale(u8* d, const u8* p, const Route& r) {
  f32x4 g = kSteady ? vdupq_n_f32(r.g[0]) : vld1q_f32(r.g);
  const f32x4 s4 = vdupq_n_f32(r.s4);
  for (u32 b = 0; b < 16; ++b, d += 64, p += 64) {
    if constexpr (kAhead != 0) {
      PfW(d + 64 * kAhead);
      PfR(p + 64 * kAhead);
    }
    const f32x4 a0 = Ld4(p), a1 = Ld4(p + 16), a2 = Ld4(p + 32), a3 = Ld4(p + 48);
    if constexpr (kSteady) {
      St4(d, vmulq_f32(a0, g));
      St4(d + 16, vmulq_f32(a1, g));
      St4(d + 32, vmulq_f32(a2, g));
      St4(d + 48, vmulq_f32(a3, g));
    } else {
      const f32x4 g1 = vaddq_f32(g, s4), g2 = vaddq_f32(g1, s4), g3 = vaddq_f32(g2, s4);
      St4(d, vmulq_f32(a0, g));
      St4(d + 16, vmulq_f32(a1, g1));
      St4(d + 32, vmulq_f32(a2, g2));
      St4(d + 48, vmulq_f32(a3, g3));
      g = vaddq_f32(g3, s4);
    }
  }
}
inline void MixScaleRoute(u8* d, const Route& r) {
  if (r.steady)
    MixScale<true>(d, r.p, r);
  else
    MixScale<false>(d, r.p, r);
}
// The same, one vector at a time, each stored before the next is loaded (source and destination overlapping: the order
// of the original's 64-step loop).
inline void MixScaleSeq(u8* d, const u8* p, const Route& r) {
  f32x4 g = vld1q_f32(r.g);
  const f32x4 s4 = vdupq_n_f32(r.s4);
  for (u32 i = 0; i < 64; ++i, d += 16, p += 16) {
    const f32x4 a = Ld4(p);
    St4(d, vmulq_f32(a, g));
    g = vaddq_f32(g, s4);
  }
}

#endif  // PGR4_FR_NEON

// One entry's gain, computed as the original computes it (the scalar statements are the original's, the same macros).
struct Prep {
  u32 start_bits;  // the start gain as stored to the frame (stfs of the lfs: a signalling NaN quieted)
  float step, step4;
  double f13;      // the end gain (lfs), stored back as the next start
  bool steady;     // the gain never changes: step 0 and a normal (or +0) gain
};
[[gnu::always_inline]] inline Prep MakePrep(PPCContext& ctx, u8* base, u32 e, double f27, double f26) {
  Prep o;
  o.f13 = REX_LOAD_D_F64ANY(e, 8);
  const u32 fb0 = REX_LOAD_D_U32(e, 4);
  double f0 = rex::ppc::SingleToDoublePure(fb0);
  o.start_bits = rex::ppc::QuietSingleBits(fb0);
  ctx.fpscr.disableFlushMode();
  f0 = REX_FSUBS(o.f13, f0);
  f0 = REX_FMULS_L(f0, f27);
  o.step = float(f0);
  f0 = REX_FMULS_L(f0, f26);
  o.step4 = float(f0);
  ctx.fpscr.enableFlushModeUnconditional();
  const float st = std::bit_cast<float>(o.start_bits);
  o.steady = (std::bit_cast<u32>(o.step) << 1) == 0 && (std::isnormal(st) || o.start_bits == 0u);
  return o;
}

#if PGR4_FR_NEON
// The route of an entry (lane gains start + step * k as vmaddfp(splat step, {0,1,2,3}, splat start)).
[[gnu::always_inline]] inline Route MakeRoute(const u8* p, const Prep& pr, const float (&lane)[4]) {
  Route r;
  r.p = p;
  r.s4 = pr.step4;
  r.steady = pr.steady;
  const f32x4 g = Madd(vdupq_n_f32(pr.step), vld1q_f32(lane), vdupq_n_f32(std::bit_cast<float>(pr.start_bits)));
  vst1q_f32(r.g, g);
  return r;
}
#endif

// The store of an entry's end gain into its start word (stfs f13,4(entry): the lfs / stfs round trip as the original).
template <class S>
[[gnu::always_inline]] inline bool StEnd(S& s, u8* base, u32 e, double f13) {
  if (!s.Note(e + 4u, 4)) [[unlikely]] return false;
  REX_STORE_D_F32ANY(e, 4, f13);
  ::banjo::hot::Card(base, e + 4u, 1);
  return true;
}

// The lane constants the original builds on the stack (lfs of four image words, stfs): 0, 1, 2, 3.
struct Consts {
  double f27, f26;  // 2^-8 and 4.0
  float lane[4];
};
[[gnu::always_inline]] inline Consts LoadConsts([[maybe_unused]] u8* base) {
  Consts c;
  c.f27 = rex::ppc::SingleToDoubleAnyMode(REX_RO_U32(0x821AA730, 0x3B800000));
  c.f26 = rex::ppc::SingleToDoubleAnyMode(REX_RO_U32(0x82000FC4, 0x40800000));
  c.lane[0] = std::bit_cast<float>(u32(REX_RO_U32(0x82258A0C, 0x00000000)));
  c.lane[1] = std::bit_cast<float>(u32(REX_RO_U32(0x82258A24, 0x3F800000)));
  c.lane[2] = std::bit_cast<float>(u32(REX_RO_U32(0x821B5D88, 0x40000000)));
  c.lane[3] = std::bit_cast<float>(u32(REX_RO_U32(0x8200139C, 0x40400000)));
  return c;
}

// 1024 bytes cleared / copied as the original's XMemSet (826A50F0) / XMemCpy (826A4B88) do: those zero whole 128-byte
// cache lines (dcbzl) and store partial vectors at the ends, which is a plain memset / memcpy only for 128-aligned
// addresses; anything else is the original's call, made as it makes it. Returns false when a guard note failed.
template <class C, class S>
inline bool ZeroKb(PPCContext& ctx, u8* base, S& s, u32 dst) {
  if ((dst & 127u) == 0) [[likely]] {
    if (!s.Note(dst, 1024)) [[unlikely]] return false;
    std::memset(::banjo::hot::Raw(base, dst), 0, 1024);
    ::banjo::hot::Card(base, dst, 1024);
    ::banjo::hot::Card(base, dst + 1024u, 1);  // the original's closing stvrx (no bytes) marks the card of the end address
    return true;
  }
  PGR4_FAST_STAT(kStZeroCall);
  ctx.r3.u64 = dst;
  ctx.r4.s64 = 0;
  ctx.r5.s64 = 1024;
  C::sub_826A50F0(ctx, base, s);
  return !s.Stopped();
}
template <class C, class S>
inline bool CopyKb(PPCContext& ctx, u8* base, S& s, u32 dst, u32 src) {
  if (((dst | src) & 127u) == 0 && !Overlap(dst, 1024, src, 1024)) [[likely]] {
    if (!s.Note(dst, 1024)) [[unlikely]] return false;
    std::memcpy(::banjo::hot::Raw(base, dst), ::banjo::hot::Raw(base, src), 1024);
    ::banjo::hot::Card(base, dst, 1024);
    return true;
  }
  PGR4_FAST_STAT(kStCopyCall);
  ctx.r3.u64 = dst;
  ctx.r4.u64 = src;
  ctx.r5.s64 = 1024;
  C::sub_826A4B88(ctx, base, s);
  return !s.Stopped();
}

#if PGR4_FR_NEON
// The entries of the router, under the lock (the loop of the original from 0x82912BA4, the copy mode from 0x82912C7C).
// Returns false when a guard store note failed (the caller returns true at once).
template <class C, class S>
inline bool Entries(PPCContext& ctx, u8* base, S& s, u32 self, u32 count, u32 in_ch, u32 in_smp, u32 out_ch, u32 out_smp) {
  const Consts k = LoadConsts(base);
  // The original's vector accesses (lvx128 / stvx128) take the address & ~15: the mix works on the buffers rounded down to
  // 16 bytes; its memset / memcpy calls use the addresses as they are.
  const u32 in_a = in_smp & ~15u, out_a = out_smp & ~15u;
  const u32 in_bytes = in_ch << 10, out_bytes = out_ch << 10;  // the bytes the vector accesses touch: [in_a, in_a + in_bytes)
  u8* const dh = ::banjo::hot::Raw(base, out_a);
  const u8* const sh = ::banjo::hot::Raw(base, in_a);
  const u32 arr = LdW(base, self + 20u);
  const u32 mode = LdB(base, self + 26u);
  // The plan holds when nothing the mix stores can change what is read later and the list is read once. The router object is
  // 28 bytes (CreateObject allocates 28): the fields the function reads are the bytes +16 .. +26 (count, list pointer, capacity,
  // channel byte, mode); the list (12 x n bytes from the same allocator) usually lies right behind the object.
  const u64 rl = 12ull * count;
  const bool t_cnt = count > kMaxRoutes;
  const bool t_str = !t_cnt && !Straight(arr, rl);
  const bool t_lr = !t_cnt && Overlap(arr, rl, self + 16u, 11u);
  const bool t_ls = !t_cnt && Overlap(arr, rl, in_a, in_bytes);
  const bool t_ld = !t_cnt && Overlap(arr, rl, out_a, out_bytes);
  const bool t_rd = Overlap(self + 16u, 11u, out_a, out_bytes);
  const bool t_sd = Overlap(in_a, in_bytes, out_a, out_bytes);
  // copy mode: an entry that clears a channel (a valid destination, no source channel) is the original's memset, which zeroes whole
  // 128-byte lines; with the destination off a line it can reach a neighbour, so the order matters: entry by entry.
  bool t_ca = false;
  if (mode != 0 && (out_smp & 127u) != 0 && !t_cnt && !t_str) {
    for (u32 i = 0; i < count; ++i) {
      const u32 e = arr + 12u * i;
      if (LdB(base, e + 1u) < out_ch && LdB(base, e) >= in_ch) { t_ca = true; break; }
    }
  }
  const bool plan_ok = !(t_cnt || t_str || t_lr || t_ls || t_ld || t_rd || t_sd || t_ca);
  if (!plan_ok) {
    if (t_str) { PGR4_FAST_STAT(kStRefStraight); PGR4_FAST_STAT(kStSlowAlias); }
    if (t_lr) { PGR4_FAST_STAT(kStRefListRouter); PGR4_FAST_STAT(kStSlowAlias); }
    if (t_ls) { PGR4_FAST_STAT(kStRefListSource); PGR4_FAST_STAT(kStSlowAlias); }
    if (t_ld) { PGR4_FAST_STAT(kStRefListDest); PGR4_FAST_STAT(kStSlowAlias); }
    if (t_rd) { PGR4_FAST_STAT(kStRefRouterDest); PGR4_FAST_STAT(kStSlowAlias); }
    if (t_sd) { PGR4_FAST_STAT(kStRefSourceDest); PGR4_FAST_STAT(kStSlowAlias); }
    if (t_ca) { PGR4_FAST_STAT(kStRefCopyAlign); PGR4_FAST_STAT(kStSlowAlias); }
    if (t_cnt) PGR4_FAST_STAT(kStSlowCount);
    // As the original: the entry read when its turn comes, one route a pass, the mode and the count read again each time.
    u32 cnt = count;
    for (u32 i = 0, off = 0;;) {
      const u32 e = LdW(base, self + 20u) + off;
      const u32 sc = LdB(base, e), dc = LdB(base, e + 1u);
      if (dc < out_ch) {
        const u32 dst = out_a + (dc << 10);
        if (sc < in_ch) {
          const u32 src = in_a + (sc << 10);
          const Prep pr = MakePrep(ctx, base, e, k.f27, k.f26);
          const Route r = MakeRoute(::banjo::hot::Raw(base, src), pr, k.lane);
          if (!s.Note(dst, 1024)) [[unlikely]] return false;
          u8* const dp = ::banjo::hot::Raw(base, dst);
          if (LdB(base, self + 26u) == 0) {
            ctx.fpscr.enableFlushMode();
            MixGroup(dp, &r, 1);
          } else if (Overlap(src, 1024, dst, 1024)) {
            MixScaleSeq(dp, r.p, r);
          } else {
            MixScaleRoute(dp, r);
          }
          ::banjo::hot::Card(base, dst, 1024);
          if (!StEnd(s, base, e, pr.f13)) [[unlikely]] return false;
        } else if (LdB(base, self + 26u) != 0) {
          if (!ZeroKb<C>(ctx, base, s, out_smp + (dc << 10))) [[unlikely]] return false;
        }
      }
      cnt = LdB(base, self + 16u);
      ++i;
      off += 12u;
      if (!(i < cnt)) break;
    }
    return true;
  }

  // The plan: every entry read once (its end gain written as the next start), then mixed channel by channel.
  Route routes[kMaxRoutes];
  u8 rdc[kMaxRoutes];
  u32 nr = 0;
  if (mode == 0) {
    PGR4_FAST_STAT(kStPlanAdd);
    for (u32 i = 0; i < count; ++i) {
      const u32 e = arr + 12u * i;
      const u32 sc = LdB(base, e), dc = LdB(base, e + 1u);
      if (dc >= out_ch || sc >= in_ch) {
        PGR4_FAST_STAT(kStSkippedEntries);
        continue;
      }
      const Prep pr = MakePrep(ctx, base, e, k.f27, k.f26);
      routes[nr] = MakeRoute(sh + (sc << 10), pr, k.lane);
      rdc[nr++] = u8(dc);
      PGR4_FAST_STAT(pr.steady ? kStRoutesSteady : kStRoutesRamp);
      if (!StEnd(s, base, e, pr.f13)) [[unlikely]] return false;
    }
    if (nr != 0) ctx.fpscr.enableFlushMode();
    // group by destination channel, the entries' order kept inside one
    u32 doneBits[(kMaxRoutes + 31) / 32] = {};
    Route grp[kGroup];
    for (u32 i = 0; i < nr; ++i) {
      if (doneBits[i >> 5] >> (i & 31) & 1u) continue;
      u32 n = 0;
      const u32 dc = rdc[i];
      u32 j = i;
      for (; j < nr && n < kGroup; ++j) {
        if (rdc[j] == dc && !(doneBits[j >> 5] >> (j & 31) & 1u)) {
          grp[n++] = routes[j];
          doneBits[j >> 5] |= 1u << (j & 31);
        }
      }
      const u32 dst = out_a + (dc << 10);
      if (!s.Note(dst, 1024)) [[unlikely]] return false;
      u8* const dp = dh + (dc << 10);
      Warm(dp, grp, n);
      MixGroup(dp, grp, n);
      ::banjo::hot::Card(base, dst, 1024);
      PGR4_FAST_STAT(n == 1 ? kStGroup1 : n == 2 ? kStGroup2 : kStGroup3);
    }
    return true;
  }

  // copy mode: the last entry into each destination channel decides it (a route, or a clear); the earlier ones are
  // overwritten whole. Every entry's end gain is still written.
  PGR4_FAST_STAT(kStPlanCopy);
  u8 last[256];
  std::memset(last, 0xFF, out_ch);
  bool any = false;
  for (u32 i = 0; i < count; ++i) {
    const u32 e = arr + 12u * i;
    const u32 sc = LdB(base, e), dc = LdB(base, e + 1u);
    if (dc >= out_ch) {
      PGR4_FAST_STAT(kStSkippedEntries);
      continue;
    }
    if (sc >= in_ch) {
      if (last[dc] != 0xFF) PGR4_FAST_STAT(kStCopyDead);
      last[dc] = 0xFE;  // clear (a clear that a later route overwrites still marked the card of its end address)
      ::banjo::hot::Card(base, out_smp + (dc << 10) + 1024u, 1);
      continue;
    }
    const Prep pr = MakePrep(ctx, base, e, k.f27, k.f26);
    any = true;
    PGR4_FAST_STAT(pr.steady ? kStRoutesSteady : kStRoutesRamp);
    if (last[dc] != 0xFF) PGR4_FAST_STAT(kStCopyDead);
    routes[nr] = MakeRoute(sh + (sc << 10), pr, k.lane);
    last[dc] = u8(nr);
    rdc[nr++] = u8(dc);
    if (!StEnd(s, base, e, pr.f13)) [[unlikely]] return false;
  }
  (void)any;
  for (u32 dc = 0; dc < out_ch; ++dc) {
    const u32 w = last[dc];
    if (w == 0xFF) continue;
    if (w == 0xFE) {
      PGR4_FAST_STAT(kStCopyZero);
      if (!ZeroKb<C>(ctx, base, s, out_smp + (dc << 10))) [[unlikely]] return false;
    } else {
      const u32 dst = out_a + (dc << 10);
      if (!s.Note(dst, 1024)) [[unlikely]] return false;
      MixScaleRoute(dh + (dc << 10), routes[w]);
      PGR4_FAST_STAT(kStCopyRoutes);
      ::banjo::hot::Card(base, dst, 1024);
    }
  }
  return true;
}
#endif  // PGR4_FR_NEON

}  // namespace pgr4_fast_router

// ---------------------------------------------------------------------------------------------------------------------
// sub_82912A88 - XAudio's router: r3 = the router (+16 entries (byte), +20 the entry list (12 bytes: source channel,
// destination channel, start gain, end gain), +25 / +26 the format-change channel count and the mode byte), r4 / r5 =
// the source and destination buffer objects + 8 (0: none). The header comment above says what
// differs from the original.
// ---------------------------------------------------------------------------------------------------------------------
namespace n_82912A88_v2 {

template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_FAST_ON(1)) return false;  // the recompiled code runs
#if PGR4_FR_NEON
  using namespace ::banjo::hand::pgr4_sdk_audio_g1;
  namespace R = ::banjo::hand::pgr4_fast_router;
  const u32 self = ctx.r3.u32, a4 = ctx.r4.u32, a5 = ctx.r5.u32;
  // The two buffer objects (82915400 of the original: this + 20 / 24 / 28 of each; the channel byte is at +21).
  const u32 oin = a4 ? a4 - 8u : 0u, oout = a5 ? a5 - 8u : 0u;
  const u32 in_ch = LdB(base, oin + 21u), in_smp = LdW(base, oin + 28u);
  const u32 mode0 = LdB(base, self + 26u);
  const u32 out_ch = mode0 == 1u ? LdB(base, self + 25u) : LdB(base, oout + 21u);
  const u32 out_smp = LdW(base, oout + 28u);
  if ((in_ch && !R::Straight(in_smp & ~15u, (u64(in_ch) << 10) + 16)) || (out_ch && !R::Straight(out_smp & ~15u, (u64(out_ch) << 10) + 16))) [[unlikely]] {
    PGR4_FAST_STAT(R::kStOldBuffers);
    return false;  // the recompiled code runs
  }
  PGR4_FAST_STAT(R::kStCalls);
  G1_ENTER(288);
  if (mode0 == 1u) {  // the format change: the record at the frame, then SubmitBuffer (82915588)
    PGR4_FAST_STAT(R::kStFormat);
    G1_ST(StWs(s, base, sp1 + 96u, LdW(base, oout + 20u)));
    G1_ST(StWs(s, base, sp1 + 100u, LdW(base, oout + 24u)));
    G1_ST(StWs(s, base, sp1 + 104u, LdW(base, oout + 28u)));
    G1_ST(StBs(s, base, sp1 + 97u, LdB(base, self + 25u)));
    ctx.r3.u64 = a5 ? ctx.r5.u64 - 8u : 0u;
    ctx.r4.s64 = i64(sp1) + 96;
    ctx.r5.s64 = 1;
    G1_CALL(C::sub_82915588(ctx, base, s));
    if (ctx.r3.s32 < 0) [[unlikely]] {
      G1_LEAVE();
      return true;
    }
  }
  // The lock (the original's, statement by statement).
  G1_CALL(C::__imp__KeRaiseIrqlToDpcLevel(ctx, base, s));
  const u32 irql = ctx.r3.u32, me = ctx.r13.u32;
  u32 depth = LdW(base, R::kLock + 4u);
  if (depth == 0 || LdW(base, R::kLock + 8u) != me) {
    ctx.r3.u64 = R::kLock;
    G1_CALL(C::__imp__KeAcquireSpinLockAtRaisedIrql(ctx, base, s));
    G1_ST(StW(s, base, R::kLock + 8u, me));
    G1_ST(StB(s, base, R::kLock + 12u, irql));
    depth = LdW(base, R::kLock + 4u);
  }
  G1_ST(StW(s, base, R::kLock + 4u, depth + 1u));
  u32 r9 = depth + 1u;  // the original's r9 where it is not reloaded

  const u32 count = LdB(base, self + 16u);
  bool unlock_reload = true;
  if (count != 0) {
    if (!R::Entries<C>(ctx, base, s, self, count, in_ch, in_smp, out_ch, out_smp)) [[unlikely]] return true;
  } else {
    PGR4_FAST_STAT(R::kStNoEntries);
    unlock_reload = false;
    if (a4 != a5 && out_ch != 0) {
      const u32 in_a = in_smp & ~15u, out_a = out_smp & ~15u;  // the kernel's vector accesses are rounded down
      u8* const dh = ::banjo::hot::Raw(base, out_a);
      const u8* const sh = ::banjo::hot::Raw(base, in_a);
      R::Route unity;
      unity.g[0] = 1.0f;
      unity.s4 = 0.0f;
      unity.steady = true;
      for (u32 ch = 0; ch < out_ch; ++ch) {
        const u32 md = LdB(base, self + 26u);
        const u32 dst = out_smp + (ch << 10), src = in_smp + (ch << 10);  // as given (memcpy / memset)
        if (ch < in_ch) {
          if (md == 0) {  // dst + src * 1.0: the kernel with gain 1, step 0
            const u32 dsta = out_a + (ch << 10);
            if (!s.Note(dsta, 1024)) [[unlikely]] return true;
            ctx.fpscr.enableFlushMode();
            unity.p = sh + (ch << 10);
            R::MixGroup(dh + (ch << 10), &unity, 1);
            ::banjo::hot::Card(base, dsta, 1024);
            PGR4_FAST_STAT(R::kStNoEntAdd);
          } else {
            PGR4_FAST_STAT(R::kStNoEntCopy);
            if (!R::CopyKb<C>(ctx, base, s, dst, src)) [[unlikely]] return true;
          }
        } else {
          if (md == 0) {
            unlock_reload = true;
            break;
          }
          PGR4_FAST_STAT(R::kStCopyZero);
          if (!R::ZeroKb<C>(ctx, base, s, dst)) [[unlikely]] return true;
        }
      }
      unlock_reload = true;
    }
  }
  // The unlock.
  if (unlock_reload) r9 = LdW(base, R::kLock + 4u);
  if (r9 != 0 && LdW(base, R::kLock + 8u) == me) {
    const u32 d1 = r9 - 1u;
    G1_ST(StW(s, base, R::kLock + 4u, d1));
    if (d1 == 0) {
      const u32 lvl = LdB(base, R::kLock + 12u);
      G1_ST(StB(s, base, R::kLock + 12u, 0));
      G1_ST(StW(s, base, R::kLock + 8u, 0));
      ctx.r3.u64 = R::kLock;
      G1_CALL(C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s));
      ctx.r3.u64 = lvl;
      G1_CALL(C::__imp__KfLowerIrql(ctx, base, s));
      PGR4_FAST_STAT(R::kStUnlocked);
    }
  }
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
#else
  return false;  // the recompiled code runs
#endif
}

}  // namespace n_82912A88_v2

// ---------------------------------------------------------------------------------------------------------------------
// sub_82929768 - the audio thread's 4-channel float unity-rate source: n frames of four interleaved floats deinterleaved
// into four planar channels 1 KB apart, each frame multiplied by a gain that steps (float adds, one serial chain) after
// every frame. The old native (banjo_hand_natives.h, namespace n_82929768: read its comment for the object's layout and its
// declines) does one frame at a time through scalar loads, four multiplies and four stores a frame.
//   n_82929768_v2   bit 6 of PGR4_FAST_ON. The same declines, writes, stack doubleword, cards and results as the old native
//                   (EXACT, the same single-precision multiplies and adds in the same order: float(a) * float(b) and
//                   float(a) + float(b) are what REX_FMULS / REX_FADDS are in this build); four frames a step: one
//                   de-interleaving load (ld4) of 64 bytes, four vector multiplies by the four gains of the chain, four
//                   16-byte stores, one plane each. Needs REX_FMULS as float arithmetic (not REX_SINGLE_FLOATS_OFF).
//   Counters: 1030 calls taken, 1031 declined, 1032 frames in the vector step, 1033 frames in the scalar tail.
// ---------------------------------------------------------------------------------------------------------------------
namespace n_82929768_v2 {

template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_FAST_ON(6)) return ::banjo::hand::n_82929768::Native(ctx, base, s);
#if PGR4_FR_NEON && !defined(REX_SINGLE_FLOATS_OFF)
  if (!katamari::KOn(kP4Deinterleave)) [[unlikely]] return false;
  const uint32_t obj = ctx.r3.u32, sp = ctx.r1.u32;
  if (!detail::Straight(obj, 44) || !detail::Straight(sp - 16u, 8)) [[unlikely]] return false;
  if (pgr4::Overlap(obj, 44, sp - 16u, 8)) [[unlikely]] return false;
  const uint32_t w0 = pgr4::GetW(base, obj), w4 = pgr4::GetW(base, obj + 4), w8 = pgr4::GetW(base, obj + 8);
  const uint8_t b13 = *::banjo::hot::Raw(base, obj + 13);
  const uint32_t w20 = pgr4::GetW(base, obj + 20), w24 = pgr4::GetW(base, obj + 24), w28 = pgr4::GetW(base, obj + 28);
  if (b13 == 0) [[unlikely]] return false;
  const uint64_t avail = uint64_t(w4) - uint64_t(w8), room = uint64_t(w24) - uint64_t(w28);
  const uint64_t cnt = int32_t(uint32_t(avail)) < int32_t(uint32_t(room)) ? avail : room;
  const int32_t n = int32_t(uint32_t(cnt));
  if (n < 1 || n > (1 << 20)) [[unlikely]] {
    PGR4_FAST_STAT(1031);
    return false;
  }
  const uint32_t in0 = (uint32_t(int64_t(int32_t(uint32_t(b13))) * int64_t(int32_t(w8))) << 2) + w0;
  const uint32_t out0 = (w28 << 2) + w20;
  const uint32_t in_len = uint32_t(n) * 16u, out_len = 3072u + uint32_t(n) * 4u;
  if (!detail::Straight(in0, in_len) || !detail::Straight(out0, out_len)) [[unlikely]] return false;
  if (pgr4::Overlap(out0, out_len, in0, in_len) || pgr4::Overlap(out0, out_len, obj, 44) ||
      pgr4::Overlap(out0, out_len, sp - 16u, 8) || pgr4::Overlap(in0, in_len, sp - 16u, 8)) [[unlikely]]
    return false;
  PGR4_FAST_STAT(1030);
  s.Hand(kP4Deinterleave, uint32_t(n));
  using namespace pgr4_fast_router;
  auto f32 = [&](uint32_t a) {
    const uint32_t w = pgr4::GetW(base, a);
    float f;
    std::memcpy(&f, &w, 4);
    return f;
  };
  auto put = [&](uint32_t a, float f) {
    uint32_t w;
    std::memcpy(&w, &f, 4);
    pgr4::PutW(base, a, w);
  };
  ctx.fpscr.disableFlushMode();
  double f0d = double(f32(obj + 36));
  const int64_t frames = int64_t(int32_t(uint32_t(room)));
  double f13 = double(f32(obj + 40));
  f13 = REX_FSUBS(f13, f0d);
  if (!s.Note(sp - 16u, 8)) [[unlikely]] return true;
  pgr4::PutW(base, sp - 16u, uint32_t(uint64_t(frames) >> 32));
  pgr4::PutW(base, sp - 12u, uint32_t(uint64_t(frames)));
  double f12 = double(frames);
  f12 = double(float(f12));
  f13 = REX_FDIVS(f13, f12);
  for (uint32_t k = 0; k < 4; ++k)
    if (!s.Note(out0 + 1024u * k, uint32_t(n) * 4u)) [[unlikely]] return true;
  const uint8_t* ip = ::banjo::hot::Raw(base, in0);
  uint8_t* op = ::banjo::hot::Raw(base, out0);
  float g = float(f0d);
  const float d = float(f13);
  int32_t i = 0;
  for (; i + 4 <= n; i += 4, ip += 64, op += 16) {
    const float g1 = g + d, g2 = g1 + d, g3 = g2 + d, g4 = g3 + d;
    const float gl[4] = {g, g1, g2, g3};
    const f32x4 gv = vld1q_f32(gl);
    const float32x4x4_t x = vld4q_f32(reinterpret_cast<const float*>(ip));  // plane k, frame j = word 4j + k (big-endian bits)
    for (int k = 0; k < 4; ++k) {
      const f32x4 xk = vreinterpretq_f32_u8(vrev32q_u8(vreinterpretq_u8_f32(x.val[k])));
      vst1q_u8(op + 1024 * k, vrev32q_u8(vreinterpretq_u8_f32(vmulq_f32(xk, gv))));
    }
    g = g4;
  }
  PGR4_FAST_STAT(1032);
  for (; i < n; ++i, ip += 16, op += 4) {  // the last frames: one at a time, as the old native
    for (int k = 3; k >= 0; --k) {
      uint32_t w;
      std::memcpy(&w, ip + 4 * k, 4);
      w = __builtin_bswap32(w);
      const float v = std::bit_cast<float>(w) * g;
      w = __builtin_bswap32(std::bit_cast<uint32_t>(v));
      std::memcpy(op + 1024 * k, &w, 4);
    }
    g = g + d;
    PGR4_FAST_STAT(1033);
  }
  const uint32_t ipe = in0 + uint32_t(n) * 16u, ope = out0 + uint32_t(n) * 4u;
  ::banjo::hot::Card(base, out0, out_len);
  const uint32_t used = rex::ppc::divwu(ipe - w0, uint32_t(b13) << 2);
  const uint32_t new8 = used < w4 ? used : w4;
  const uint32_t filled = (ope - w20) >> 2;
  const uint32_t new28 = filled < w24 ? filled : w24;
  if (!s.Note(obj + 8, 4)) [[unlikely]] return true;
  pgr4::PutW(base, obj + 8, new8);
  if (!s.Note(obj + 36, 4)) [[unlikely]] return true;
  put(obj + 36, g);
  if (!s.Note(obj + 28, 4)) [[unlikely]] return true;
  pgr4::PutW(base, obj + 28, new28);
  ::banjo::hot::Card(base, obj + 8, 32);
  return true;
#else
  return ::banjo::hand::n_82929768::Native(ctx, base, s);
#endif
}

}  // namespace n_82929768_v2
