// pgr3-nx (2026-12-16): faster forms of three Audio Worker natives, each beside the one it replaces:
//   n_82412BF8_v2  XAudio's router (the ramped channel mix under XAudio's lock)     replaces n_82412BF8  (pgr3_hand_audio.h)
//   n_8242A3A8_v2  the mono   16-bit PCM source (linear interpolation)              replaces n_8242A3A8  (pgr3_hand_audio_fx.h)
//   n_8242A488_v2  the stereo 16-bit PCM source                                     replaces n_8242A488
// Included like the tree's own natives: inside `namespace banjo::hand`, after pgr3_hand_common.h, pgr3_hand_audio.h and
// pgr3_hand_audio_fx.h (it uses their helpers and calls the old native when its switch bit is off); no #include lines.
// The switch: PGR3_AUDIO_V2_ON(bit) (default true; the integrator maps it to the run-time word of the in-run A/B). Bits:
// 1 the router, 2 the mono source, 3 the stereo source (4, the buffer clear 82414798, is not rewritten: see notes.md).
//
// Same rules as the natives they replace (pgr3_hand_common.h): INEXACT in hand.txt (they decline while the guard runs),
// every state word as the original writes it, a native declines (false, nothing written) where the old one declines, and
// the samples are BIT-IDENTICAL to the old native's (not merely within a rounding of the original's: the same multiply-
// adds in the same order on the same operands; only the loads, byte swaps, passes and prefetches differ). NEON only
// (__aarch64__, or PGR3_FAST_NEON_TEST on the PC through simde); anywhere else the old native runs.
//
// What is different from the old native:
//  Router (n_82412BF8_v2)
//   * An entry's gain that does not change (start == end: the steady state of a voice, step 0) is one splat register and
//     no gain adds: 8 vector operations a 64 bytes instead of 12 (and the same bits: g + 0 == g for a normal g).
//   * Routes into the same destination channel are mixed in ONE pass (up to 3 at a time): the destination is loaded,
//     byte-swapped and stored once for the group instead of once a route (the multiply-adds run in the entries' order on
//     the register, so the result is the old native's, each step rounded to single as the store would have made it).
//     Only with distinct source and destination buffers, the byte +32 clear (add mode) and entries that do not alias
//     any sample, the router or the lock; otherwise the old per-entry order (here: one route a pass).
//   * Prefetch: a line a stream of each pass kAhead blocks ahead (pldl1keep for the sources, pstl1keep for the
//     destination), and the first blocks of the next group's streams while the current one runs.
//  PCM sources (n_8242A3A8_v2, n_8242A488_v2)
//   * (round 2) the dispatcher's general-kernel calls (count not a multiple of 8, the source ending inside the call, negative
//     fraction, unaligned output) are no longer declined: pgr3_fx2::General runs the original's general kernel EXACTLY (samples,
//     state, r3, f1, flush mode), in blocks of 4 samples.
//   * The gather of the two frames i and i + 1 of each output sample is ONE load (a 32-bit pair for mono, 64 bits for
//     stereo) instead of two (mono) or four (stereo) halfword lane loads, then uzp to the old registers.
//   * The difference frame b - a is made in the integer domain (ssubl, exact) instead of converting b and subtracting
//     floats (the same value: both are exact multiples of 2^-15): two operations fewer a 8 samples a channel.

#ifndef PGR3_AUDIO_V2_ON
#define PGR3_AUDIO_V2_ON(bit) true
#endif

#if defined(__aarch64__) || defined(PGR3_FAST_NEON_TEST)
#define PGR3_FAST_NEON 1
#else
#define PGR3_FAST_NEON 0
#endif

namespace pgr3_fast {

#if PGR3_FAST_NEON

[[gnu::always_inline]] inline float32x4_t Ld4(const uint8_t* p) { return vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(p))); }
[[gnu::always_inline]] inline void St4(uint8_t* p, float32x4_t v) { vst1q_u8(p, vrev32q_u8(vreinterpretq_u8_f32(v))); }

// A line asked for ahead of its use. A hint: no fault, nothing read (the addresses may run past a channel).
[[gnu::always_inline]] inline void PfR(const uint8_t* p) { __builtin_prefetch(p, 0, 3); }  // prfm pldl1keep
[[gnu::always_inline]] inline void PfW(const uint8_t* p) { __builtin_prefetch(p, 1, 3); }  // prfm pstl1keep

// How many 64-byte blocks ahead each stream is asked for (A57: L2 hit ~20 cycles, a block of the mix ~10-12 cycles).
constexpr uint32_t kAhead = 6;
// Most routes the one-pass plan holds (more: the per-entry order).
constexpr uint32_t kMaxRoutes = 64;
// Most routes mixed into one destination in one pass.
constexpr uint32_t kGroup = 3;

// One entry of the router, ready to mix: the source channel and the ramp (lane k of the first vector, the step a vector).
struct Route {
  const uint8_t* p;
  pgr3_audio_mix::Ramp r;
  bool steady;  // step4 == 0 and every lane the same normal gain: the gain never changes
};

[[gnu::always_inline]] inline Route MakeRoute(const uint8_t* p, const pgr3_audio_mix::Ramp& r) {
  Route o;
  o.p = p;
  o.r = r;
  const uint32_t g0 = std::bit_cast<uint32_t>(r.g[0]);
  o.steady = r.step4 == 0.0f && std::bit_cast<uint32_t>(r.g[1]) == g0 && std::bit_cast<uint32_t>(r.g[2]) == g0 &&
             std::bit_cast<uint32_t>(r.g[3]) == g0 && std::isnormal(r.g[0]);
  return o;
}

// dst = dst + src_k * g_k for the K routes in order, over one channel (256 floats): per 64 bytes the destination loaded
// and stored once, each route's four source vectors multiply-added into it (vfmaq: the 360's vmaddfp, fused), the gains
// advanced as the old native advances them (four vectors, each + 4 * step4 * 4 a block) unless steady (CM bit k).
// The routes are unrolled by the index pack (a plain loop over k keeps the gains in a stack array).
struct Gains {
  float32x4_t g0, g1, g2, g3, s16;
};
template <bool kSteady>
[[gnu::always_inline]] inline Gains InitGains(const Route& r) {
  Gains o;
  if (kSteady) {
    o.g0 = o.g1 = o.g2 = o.g3 = vdupq_n_f32(r.r.g[0]);
    o.s16 = vdupq_n_f32(0.0f);
  } else {
    const float32x4_t s4 = vdupq_n_f32(r.r.step4);
    o.s16 = vdupq_n_f32(r.r.step4 * 4.0f);
    o.g0 = vld1q_f32(r.r.g);
    o.g1 = vaddq_f32(o.g0, s4);
    o.g2 = vaddq_f32(o.g1, s4);
    o.g3 = vaddq_f32(o.g2, s4);
  }
  return o;
}
template <bool kSteady>
[[gnu::always_inline]] inline void StepRoute(float32x4_t& x0, float32x4_t& x1, float32x4_t& x2, float32x4_t& x3,
                                             const uint8_t*& p, Gains& g) {
  x0 = vfmaq_f32(x0, Ld4(p), g.g0);
  x1 = vfmaq_f32(x1, Ld4(p + 16), g.g1);
  x2 = vfmaq_f32(x2, Ld4(p + 32), g.g2);
  x3 = vfmaq_f32(x3, Ld4(p + 48), g.g3);
  p += 64;
  if (!kSteady) {
    g.g0 = vaddq_f32(g.g0, g.s16);
    g.g1 = vaddq_f32(g.g1, g.s16);
    g.g2 = vaddq_f32(g.g2, g.s16);
    g.g3 = vaddq_f32(g.g3, g.s16);
  }
}
template <uint32_t K, uint32_t CM, size_t... I>
[[gnu::always_inline]] inline void MixAddI(uint8_t* d, const Route* r, std::index_sequence<I...>) {
  Gains g[K] = {InitGains<(CM >> I & 1u) != 0>(r[I])...};
  const uint8_t* p[K] = {r[I].p...};
  for (uint32_t b = 0; b < 16; ++b, d += 64) {
    PfW(d + 64 * kAhead);
    (PfR(p[I] + 64 * kAhead), ...);
    float32x4_t x0 = Ld4(d), x1 = Ld4(d + 16), x2 = Ld4(d + 32), x3 = Ld4(d + 48);
    (StepRoute<(CM >> I & 1u) != 0>(x0, x1, x2, x3, p[I], g[I]), ...);
    St4(d, x0);
    St4(d + 16, x1);
    St4(d + 32, x2);
    St4(d + 48, x3);
  }
}
template <uint32_t K, uint32_t CM>
[[gnu::always_inline]] inline void MixAdd(uint8_t* d, const Route* r) {
  MixAddI<K, CM>(d, r, std::make_index_sequence<K>());
}

template <uint32_t K, uint32_t M = 0>
[[gnu::always_inline]] inline void MixAddDispatch(uint32_t cm, uint8_t* d, const Route* r) {
  if (cm == M) {
    MixAdd<K, M>(d, r);
  } else if constexpr (M + 1 < (1u << K)) {
    MixAddDispatch<K, M + 1>(cm, d, r);
  }
}

// n (1 .. kGroup) routes, in one pass.
inline void MixGroup(uint8_t* d, const Route* r, uint32_t n) {
  uint32_t cm = 0;
  for (uint32_t k = 0; k < n; ++k) cm |= uint32_t(r[k].steady) << k;
  if (n == 1)
    MixAddDispatch<1>(cm, d, r);
  else if (n == 2)
    MixAddDispatch<2>(cm, d, r);
  else
    MixAddDispatch<3>(cm, d, r);
}

// The first blocks of a group's streams, asked for while the group before it runs.
[[gnu::always_inline]] inline void WarmGroup(const uint8_t* d, const Route* r, uint32_t n) {
  for (uint32_t b = 0; b < kAhead; ++b) {
    PfW(d + 64 * b);
    for (uint32_t k = 0; k < n; ++k) PfR(r[k].p + 64 * b);
  }
}

// dst = src * gain (the router's copy mode, vmulfp128): old RampScale with the steady gain and the prefetch.
template <bool kSteady>
[[gnu::always_inline]] inline void MixScale(uint8_t* d, const uint8_t* p, const pgr3_audio_mix::Ramp& r) {
  float32x4_t g0, g1, g2, g3, s16 = vdupq_n_f32(0.0f);
  if (kSteady) {
    g0 = g1 = g2 = g3 = vdupq_n_f32(r.g[0]);
  } else {
    const float32x4_t s4 = vdupq_n_f32(r.step4);
    s16 = vdupq_n_f32(r.step4 * 4.0f);
    g0 = vld1q_f32(r.g);
    g1 = vaddq_f32(g0, s4);
    g2 = vaddq_f32(g1, s4);
    g3 = vaddq_f32(g2, s4);
  }
  for (uint32_t b = 0; b < 16; ++b, d += 64, p += 64) {
    PfW(d + 64 * kAhead);
    PfR(p + 64 * kAhead);
    const float32x4_t a0 = Ld4(p), a1 = Ld4(p + 16), a2 = Ld4(p + 32), a3 = Ld4(p + 48);
    St4(d, vmulq_f32(a0, g0));
    St4(d + 16, vmulq_f32(a1, g1));
    St4(d + 32, vmulq_f32(a2, g2));
    St4(d + 48, vmulq_f32(a3, g3));
    if (!kSteady) {
      g0 = vaddq_f32(g0, s16);
      g1 = vaddq_f32(g1, s16);
      g2 = vaddq_f32(g2, s16);
      g3 = vaddq_f32(g3, s16);
    }
  }
}
inline void MixScaleRoute(uint8_t* d, const Route& r) {
  if (r.steady)
    MixScale<true>(d, r.p, r.r);
  else
    MixScale<false>(d, r.p, r.r);
}

// dst = src + dst over one channel (the router without entries, vaddfp), with the prefetch.
inline void AddChannel(uint8_t* d, const uint8_t* p) {
  for (uint32_t b = 0; b < 16; ++b, d += 64, p += 64) {
    PfW(d + 64 * kAhead);
    PfR(p + 64 * kAhead);
    const float32x4_t a0 = Ld4(p), a1 = Ld4(p + 16), a2 = Ld4(p + 32), a3 = Ld4(p + 48);
    const float32x4_t b0 = Ld4(d), b1 = Ld4(d + 16), b2 = Ld4(d + 32), b3 = Ld4(d + 48);
    St4(d, vaddq_f32(a0, b0));
    St4(d + 16, vaddq_f32(a1, b1));
    St4(d + 32, vaddq_f32(a2, b2));
    St4(d + 48, vaddq_f32(a3, b3));
  }
}

#endif  // PGR3_FAST_NEON

}  // namespace pgr3_fast

// ---------------------------------------------------------------------------------------------------------------------
// sub_82412BF8 - XAudio's router, as n_82412BF8 (pgr3_hand_audio.h; read its comment for what the function does and for
// the declines, which are copied), with the mix of pgr3_fast above. Under the lock: the entry list is planned (each entry
// read once, its start gain written as the original writes it) and then mixed destination channel by destination
// channel; if the plan does not hold (byte +32 set, the same source and destination samples, more than kMaxRoutes
// entries, entries over the samples / the router / the lock) the entries are mixed one by one in their order.
// ---------------------------------------------------------------------------------------------------------------------
namespace n_82412BF8_v2 {
#if PGR3_FAST_NEON
template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_AUDIO_V2_ON(1)) return n_82412BF8::Native<C>(ctx, base, s);
  if (!On(kN82412BF8) || !pgr3::Runs<S>()) [[unlikely]] return false;
  constexpr uint32_t kLock = 0x82949C80u;
  const uint32_t router = ctx.r3.u32, src_if = ctx.r4.u32, dst_if = ctx.r5.u32;
  if (src_if == 0 || dst_if == 0) [[unlikely]] return false;
  const uint32_t src_buf = src_if - 8u, dst_buf = dst_if - 8u;
  const uint32_t src_ch = pgr3::LdB(base, src_buf + 21u), src_smp = pgr3::LdW(base, src_buf + 28u);
  uint32_t dst_ch = pgr3::LdB(base, dst_buf + 21u);
  const uint32_t dst_smp = pgr3::LdW(base, dst_buf + 28u);
  const uint32_t mode = pgr3::LdB(base, router + 32u);
  if (mode == 1) {
    const uint32_t channels = pgr3::LdB(base, router + 29u);
    pgr3_audio_mix::FormatPlan plan;
    if (!pgr3_audio_mix::PlanFormat(base, dst_buf, pgr3::LdW(base, dst_buf + 24u), channels, 1u, plan)) [[unlikely]]
      return false;
    if (plan.code != 0) {
      ctx.r3.s64 = int64_t(int32_t(plan.code));
      return true;
    }
    dst_ch = channels;
  }
  if (src_ch > pgr3_audio_mix::kMaxChannels || dst_ch > pgr3_audio_mix::kMaxChannels || ((src_smp | dst_smp) & 15u))
    [[unlikely]] return false;
  const uint32_t src_bytes = src_ch << 10, dst_bytes = dst_ch << 10;
  if ((src_bytes && !detail::Straight(src_smp, src_bytes)) || (dst_bytes && !detail::Straight(dst_smp, dst_bytes)))
    [[unlikely]] return false;
  if (src_smp != dst_smp && pgr3_audio_mix::Overlap(src_smp, src_bytes, dst_smp, dst_bytes)) [[unlikely]] return false;
  if (pgr3_audio_mix::Overlap(dst_smp, dst_bytes, router, 36u)) [[unlikely]] return false;
  // Nothing written before this point.
  if (mode == 1) pgr3::StB(base, dst_buf + 21u, dst_ch);
  const uint64_t sp = ctx.r1.u64;
  ctx.r1.u64 = sp - 272u;
  C::__imp__KeRaiseIrqlToDpcLevel(ctx, base, s);
  const uint32_t irql = ctx.r3.u32, me = ctx.r13.u32;
  uint32_t depth = pgr3::LdW(base, kLock + 4u);
  if (depth == 0 || pgr3::LdW(base, kLock + 8u) != me) {
    ctx.r3.u64 = kLock;
    C::__imp__KeAcquireSpinLockAtRaisedIrql(ctx, base, s);
    pgr3::StW(base, kLock + 8u, me);
    pgr3::StB(base, kLock + 12u, irql);
    depth = pgr3::LdW(base, kLock + 4u);
  }
  pgr3::StW(base, kLock + 4u, depth + 1u);

  ctx.fpscr.enableFlushMode();
  uint8_t* const dp = ::banjo::hot::Raw(base, dst_smp);
  const uint8_t* const sp_ = ::banjo::hot::Raw(base, src_smp);
  const uint32_t count = pgr3::LdB(base, router + 20u);
  if (count != 0) {
    const float per_sample = pgr3::Bits(pgr3::LdW(base, 0x820AD4E0u));  // 1/256
    const float per_vector = pgr3::Bits(pgr3::LdW(base, 0x82001190u));  // 4
    const float lane[4] = {pgr3::Bits(pgr3::LdW(base, 0x82000850u)), pgr3::Bits(pgr3::LdW(base, 0x8200084Cu)),
                           pgr3::Bits(pgr3::LdW(base, 0x82000F64u)), pgr3::Bits(pgr3::LdW(base, 0x8200124Cu))};
    const uint32_t arr = pgr3::LdW(base, router + 24u);
    // The plan holds when nothing the entries or the lock words hold can be written by the mix, nor the mix by the entry
    // stores: add mode, two buffers, a short list laid out clear of the router, the samples and the lock.
    const bool plan_ok = pgr3::LdB(base, router + 32u) == 0 && src_smp != dst_smp && count <= pgr3_fast::kMaxRoutes &&
                         detail::Straight(arr, 12u * count) && !pgr3_audio_mix::Overlap(arr, 12u * count, router, 36u) &&
                         !pgr3_audio_mix::Overlap(arr, 12u * count, src_smp, src_bytes) &&
                         !pgr3_audio_mix::Overlap(arr, 12u * count, dst_smp, dst_bytes) &&
                         !pgr3_audio_mix::Overlap(arr, 12u * count, kLock, 16u);
    if (plan_ok) {
      using pgr3_fast::Route;
      Route routes[pgr3_fast::kMaxRoutes];
      uint8_t rdc[pgr3_fast::kMaxRoutes];
      uint32_t nr = 0;
      for (uint32_t i = 0; i < count; ++i) {
        const uint32_t e = arr + 12u * i;
        const uint32_t sc = pgr3::LdB(base, e), dc = pgr3::LdB(base, e + 1u);
        if (dc >= dst_ch || sc >= src_ch) continue;  // add mode: nothing, and the entry's start stays
        const uint32_t end_bits = pgr3::LdW(base, e + 8u);
        const float start = pgr3::Bits(pgr3::LdW(base, e + 4u)), end = pgr3::Bits(end_bits);
        if (!(start == 0.0f && end == 0.0f)) {  // not a silent route
          const float step = (end - start) * per_sample;
          pgr3_audio_mix::Ramp r;
          r.step4 = step * per_vector;
          for (uint32_t k = 0; k < 4; ++k) r.g[k] = std::fma(step, lane[k], start);
          routes[nr] = pgr3_fast::MakeRoute(sp_ + (sc << 10), r);
          rdc[nr++] = uint8_t(dc);
        }
        pgr3::StW(base, e + 4u, end_bits);  // the start of the next ramp
      }
      // Group by destination channel (the entries' order kept within one channel: a counting sort), mix kGroup at a time.
      if (nr == 1) {  // the common one: no sort
        pgr3_fast::WarmGroup(dp + (rdc[0] << 10), routes, 1);
        pgr3_fast::MixGroup(dp + (rdc[0] << 10), routes, 1);
        ::banjo::hot::Card(base, dst_smp + (rdc[0] << 10), 1024u);
      } else if (nr != 0) {
        uint32_t start_of[pgr3_audio_mix::kMaxChannels + 1] = {};
        for (uint32_t j = 0; j < nr; ++j) ++start_of[rdc[j] + 1u];
        for (uint32_t dc = 0; dc < dst_ch; ++dc) start_of[dc + 1u] += start_of[dc];
        Route sel[pgr3_fast::kMaxRoutes];
        uint32_t fill[pgr3_audio_mix::kMaxChannels];
        for (uint32_t dc = 0; dc < dst_ch; ++dc) fill[dc] = start_of[dc];
        for (uint32_t j = 0; j < nr; ++j) sel[fill[rdc[j]]++] = routes[j];
        for (uint32_t dc = 0; dc < dst_ch; ++dc) {
          const uint32_t ns = start_of[dc + 1u] - start_of[dc];
          if (ns == 0) continue;
          const Route* const rs = sel + start_of[dc];
          uint8_t* const d = dp + (dc << 10);
          pgr3_fast::WarmGroup(d, rs, ns < pgr3_fast::kGroup ? ns : pgr3_fast::kGroup);
          for (uint32_t j = 0; j < ns; j += pgr3_fast::kGroup) {
            const uint32_t m = ns - j < pgr3_fast::kGroup ? ns - j : pgr3_fast::kGroup;
            pgr3_fast::MixGroup(d, rs + j, m);
          }
          ::banjo::hot::Card(base, dst_smp + (dc << 10), 1024u);
        }
      }
    } else {
      const float* const pl = lane;
      for (uint32_t i = 0; i < pgr3::LdB(base, router + 20u); ++i) {
        const uint32_t e = pgr3::LdW(base, router + 24u) + 12u * i;
#if defined(RENUT_PREFETCH_AHEAD)
        pgr3::Prefetch(base, e + 60u);
#endif
        const uint32_t sc = pgr3::LdB(base, e), dc = pgr3::LdB(base, e + 1u);
        if (dc >= dst_ch) continue;
        const uint32_t dst = dst_smp + (dc << 10);
        uint8_t* const d = dp + (dc << 10);
        if (sc >= src_ch) {
          if (pgr3::LdB(base, router + 32u) != 0) {
            std::memset(d, 0, 1024);
            ::banjo::hot::Card(base, dst, 1024u);
          }
          continue;
        }
        const uint32_t end_bits = pgr3::LdW(base, e + 8u);
        const float start = pgr3::Bits(pgr3::LdW(base, e + 4u)), end = pgr3::Bits(end_bits);
        const bool scale = pgr3::LdB(base, router + 32u) != 0;
        const uint8_t* const p = sp_ + (sc << 10);
        if (start == 0.0f && end == 0.0f) {
          if (scale) {
            std::memset(d, 0, 1024);
            ::banjo::hot::Card(base, dst, 1024u);
          }
        } else {
          const float step = (end - start) * per_sample;
          pgr3_audio_mix::Ramp r;
          r.step4 = step * per_vector;
          for (uint32_t k = 0; k < 4; ++k) r.g[k] = std::fma(step, pl[k], start);
          const pgr3_fast::Route route = pgr3_fast::MakeRoute(p, r);
          if (scale)
            pgr3_fast::MixScaleRoute(d, route);
          else
            pgr3_fast::MixGroup(d, &route, 1);  // d and p may be the same memory: each block is read before it is written
          ::banjo::hot::Card(base, dst, 1024u);
        }
        pgr3::StW(base, e + 4u, end_bits);
      }
    }
  } else if (src_if != dst_if) {
    for (uint32_t ch = 0; ch < dst_ch; ++ch) {
      const uint32_t dst = dst_smp + (ch << 10);
      uint8_t* const d = dp + (ch << 10);
      const bool copy = pgr3::LdB(base, router + 32u) != 0;
      if (ch >= src_ch) {
        if (!copy) break;
        std::memset(d, 0, 1024);
      } else if (!copy) {
        pgr3_fast::AddChannel(d, sp_ + (ch << 10));
      } else {
        std::memmove(d, sp_ + (ch << 10), 1024);
      }
      ::banjo::hot::Card(base, dst, 1024u);
    }
  }

  depth = pgr3::LdW(base, kLock + 4u);
  if (depth != 0 && pgr3::LdW(base, kLock + 8u) == me) {
    --depth;
    pgr3::StW(base, kLock + 4u, depth);
    if (depth == 0) {
      const uint32_t saved = pgr3::LdB(base, kLock + 12u);
      pgr3::StB(base, kLock + 12u, 0);
      pgr3::StW(base, kLock + 8u, 0);
      ctx.r3.u64 = kLock;
      C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s);
      ctx.r3.u64 = saved;
      C::__imp__KfLowerIrql(ctx, base, s);
    }
  }
  ctx.r1.u64 = sp;
  ctx.r3.u64 = 0;
  return true;
}
#else
template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return n_82412BF8::Native<C>(ctx, base, s);
}
#endif
}  // namespace n_82412BF8_v2

// ---------------------------------------------------------------------------------------------------------------------
// sub_8242A3A8 / sub_8242A488 - the mono / stereo 16-bit PCM source, as pgr3_fx::Src<kStereo> (pgr3_hand_audio_fx.h; read
// its comment for the state words, the kernel and the declines, which are copied statement for statement) with the gather
// and the difference of the frames made as described at the top. Every state word, every decline and every output sample
// is the old native's, bit for bit.
// ---------------------------------------------------------------------------------------------------------------------
namespace pgr3_fast {
#if PGR3_FAST_NEON
[[gnu::always_inline]] inline float32x4_t V4f(float a, float b, float c, float d) {
  const float t[4] = {a, b, c, d};
  return vld1q_f32(t);
}
[[gnu::always_inline]] inline uint32x4_t U4w(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
  const uint32_t t[4] = {a, b, c, d};
  return vld1q_u32(t);
}
// Eight big-endian int16 pairs (a: frame i, b: frame i + 1; as loaded, memory order) as x / 32768 of a, and (b - a) / 32768
// (the difference made in the integers: exact, as are both floats it replaces), in two vectors each.
[[gnu::always_inline]] inline void Pcm8Pair(uint16x8_t ra, uint16x8_t rb, float32x4_t& a0, float32x4_t& a1,
                                            float32x4_t& d0, float32x4_t& d1) {
  const int16x8_t a = vreinterpretq_s16_u8(vrev16q_u8(vreinterpretq_u8_u16(ra)));
  const int16x8_t b = vreinterpretq_s16_u8(vrev16q_u8(vreinterpretq_u8_u16(rb)));
  a0 = vcvtq_n_f32_s32(vmovl_s16(vget_low_s16(a)), 15);
  a1 = vcvtq_n_f32_s32(vmovl_high_s16(a), 15);
  d0 = vcvtq_n_f32_s32(vsubl_s16(vget_low_s16(b), vget_low_s16(a)), 15);
  d1 = vcvtq_n_f32_s32(vsubl_high_s16(b, a), 15);
}
#endif
}  // namespace pgr3_fast

namespace pgr3_fx2 {
#if PGR3_FAST_NEON
using namespace pgr3_fx;

#ifndef PGR3_FAST_WHY
#define PGR3_FAST_WHY(n) ((void)0)  // the test counts why a call was declined
#endif
// The general converter kernel (sub_82422E28 mono / sub_82423168 stereo, the dispatcher's choice whenever the count is not a
// multiple of 8, the output is not 16-byte aligned, the source ends inside the call or the fraction is negative), made EXACT:
// every output word, every state word and r3 as the original leaves them (the exact native of natives-work/pgr3/audio_c2,
// whose decoding of the kernel this follows, restated for scalar / NEON arithmetic):
//   room = samples - outpos; d = (target - gain) * vrefp(float(room)); P = fctidz(fraction * 2^32), S = fctidz(step * 2^32).
//   Per output sample, f = float(rotr32(low32(P), 1)) * 2^-31 and the value (0 + a g) + (a (f (0 - g)) + b (f g)), a and b the
//   neighbouring input samples (while P < 0: a = the history float, b = the first frame; after: frames idx and idx + 1,
//   idx = P >> 32), then P += S, g += d. Then, if room is left, the frame before the end becomes the history word, P is
//   moved back by the frames passed, and position, gain, fraction, output position are stored.
// Declines (nothing written, the flush mode restored): as the exact native (a NaN anywhere in the results, room < 0, a
// denormal gain, more than 256 samples, a negative step, an output not 4-aligned, overlaps, ...), and an odd input address.
[[gnu::always_inline]] inline bool DeclineFlush(PPCContext& ctx, uint32_t csr0) {
  if (ctx.fpscr.csr != csr0) [[unlikely]] {
    ctx.fpscr.csr = csr0;
    ctx.fpscr.setcsr(csr0);
  }
  return false;
}
[[gnu::always_inline]] inline void PinV(simde__m128& v) {
#if defined(__x86_64__)
  __asm__ volatile("" : "+x"(v));
#else
  __asm__ volatile("" : "+w"(v));
#endif
}
[[gnu::always_inline]] inline bool DenormalW(uint32_t w) { return (w & 0x7F800000u) == 0 && (w & 0x007FFFFFu) != 0; }
[[gnu::always_inline]] inline float F31(uint32_t lo) {  // f of one sample from the low word of P
  const uint32_t rot = (lo >> 1) | (lo << 31);
  return float(rot) * 0x1p-31f;
}
[[gnu::always_inline]] inline float Lerp3(float a, float b, float f, float g) {
  const float neg = 0.0f - g;
  const float m1 = f * neg, m2 = f * g;
  const float p1 = a * g, p2 = a * m1, p3 = b * m2;
  return (0.0f + p1) + (p2 + p3);
}
[[gnu::always_inline]] inline float S16f(const uint8_t* p) {  // a big-endian int16 as the kernel's lvlx / vupkhsh / vcfsx 15 make it
  uint16_t h;
  std::memcpy(&h, p, 2);
  return float(int32_t(int16_t(__builtin_bswap16(h)))) * (1.0f / 32768.0f);
}

template <bool kStereo>
inline bool General(PPCContext& ctx, uint8_t* base) {
  using pgr3_fast::St4;
  using pgr3_fast::V4f;
  using pgr3_fast::U4w;
  constexpr uint32_t chans = kStereo ? 2u : 1u;
  constexpr uint32_t kMaxOut = 256;
  const uint32_t st = ctx.r3.u32;
  if ((st & 3u) != 0 || !detail::Straight(st, 52u + 4u * 8u)) [[unlikely]] { PGR3_FAST_WHY(1); return false; }
  const uint32_t ch = pgr3::LdB(base, st + 13u);
  if (ch == 0 || ch > 8) [[unlikely]] { PGR3_FAST_WHY(2); return false; }
  const uint32_t data = pgr3::LdW(base, st), frames = pgr3::LdW(base, st + 4u), pos = pgr3::LdW(base, st + 8u);
  const uint32_t outbuf = pgr3::LdW(base, st + 20u), cap = pgr3::LdW(base, st + 24u), outpos = pgr3::LdW(base, st + 28u);
  const int32_t room0 = int32_t(cap - outpos);
  if (room0 < 0) [[unlikely]] { PGR3_FAST_WHY(3); return false; }
  const int32_t avail = int32_t(frames - pos);
  const int32_t last = int32_t(uint32_t(avail) - 1u);
  const uint32_t inptr = data + ((ch * pos) << 1);
  const uint32_t outptr = (outpos << 2) + outbuf;
  if ((outptr & 3u) != 0 || (inptr & 1u) != 0) [[unlikely]] { PGR3_FAST_WHY(4); return false; }
  constexpr uint32_t cb = chans << 1;
  const uint64_t need = avail >= 1 ? uint64_t(uint32_t(avail)) : 1u;
  const uint64_t in_bytes = need * cb;
  const uint32_t emax = room0 < int32_t(kMaxOut) ? uint32_t(room0) : kMaxOut;
  const uint64_t out_bytes = uint64_t(chans - 1) * 1024u + 4u * (emax ? emax : 1u);
  const uint32_t state_bytes = 52u + 4u * chans;
  if (!detail::Straight(inptr, in_bytes) || !detail::Straight(outptr, out_bytes)) [[unlikely]] { PGR3_FAST_WHY(5); return false; }
  if (pgr3_audio_mix::Overlap(outptr, out_bytes, inptr, in_bytes) || pgr3_audio_mix::Overlap(outptr, out_bytes, st, state_bytes) ||
      pgr3_audio_mix::Overlap(inptr, in_bytes, st, state_bytes)) [[unlikely]] { PGR3_FAST_WHY(6); return false; }
  const uint8_t* const ip = Raw(base, inptr);
  const uint32_t tw = pgr3::LdW(base, st + 40u), gw0 = pgr3::LdW(base, st + 36u);
  if (DenormalW(tw) || DenormalW(gw0)) [[unlikely]] { PGR3_FAST_WHY(7); return false; }

  const uint32_t csr0 = ctx.fpscr.csr;
  ctx.fpscr.enableFlushMode();
  simde__m128 vg = simde_mm_set1_ps(std::bit_cast<float>(gw0));
  simde__m128 vd0 = simde_mm_sub_ps(simde_mm_set1_ps(std::bit_cast<float>(tw)), vg);
  PinV(vd0);
  simde__m128 vrec = REX_VREFP(simde_mm_cvtepi32_ps(simde_mm_set1_epi32(room0)));
  PinV(vrec);
  ctx.fpscr.disableFlushModeUnconditional();
  const double k32 = 4294967296.0;
  const double fracd = pgr3::LdF(base, st + 48u), stepd = pgr3::LdF(base, st + 44u);
  const double f12 = fracd * k32, f11 = stepd * k32;
  const double inv = pgr3::LdFD(base, 0x82001268u) / k32;
  const int64_t P0 = rex::ppc::fctidz(f12);
  const int64_t S0 = rex::ppc::fctidz(f11);
  ctx.fpscr.enableFlushModeUnconditional();
  simde__m128 vd = simde_mm_mul_ps(vd0, vrec);
  PinV(vd);
  PinV(vg);
  if (S0 < 0 || S0 > (int64_t(1) << 40) || P0 > (int64_t(1) << 62) || P0 < -(int64_t(1) << 62)) [[unlikely]] {
    PGR3_FAST_WHY(8);
    return DeclineFlush(ctx, csr0);
  }
  float g = simde_mm_cvtss_f32(vg);
  const float d = simde_mm_cvtss_f32(vd);

  float w[chans][kMaxOut];
  uint32_t nout = 0;
  bool nan = false, toomany = false;
  int64_t P = P0;
  const int64_t S1 = S0;
  int32_t room = room0;
  const uint8_t* const hist = Raw(base, st + 52u);

  if (P < 0) {  // the history sample and the first frame
    for (;;) {
      if (room <= 0) break;
      if (nout >= kMaxOut) { toomany = true; break; }
      const uint32_t lo = uint32_t(uint64_t(P));
      const float f = F31(lo);
      for (uint32_t c = 0; c < chans; ++c) {
        const float v = Lerp3(GetF(hist + 4u * c), S16f(ip + 2u * c), f, g);
        nan |= v != v;
        w[c][nout] = v;
      }
      ++nout;
      P = int64_t(uint64_t(P) + uint64_t(S1));
      --room;
      g = g + d;
      if (!(P < 0)) break;
    }
  }
  int64_t idx = (P >> 32) - (P >> 63);
  bool skip_tail = false;
  if (!toomany && idx < int64_t(last)) {
    for (;;) {
      if (room == 0) { skip_tail = true; break; }
      if (nout >= kMaxOut) { toomany = true; break; }
      if (room >= 4 && nout + 4u <= kMaxOut && ((P + 3 * S1) >> 32) < int64_t(last)) {
        // Four samples at once: the gathers, the fractions and the products as vectors, the gain chain in order.
        const uint32_t lo0 = uint32_t(uint64_t(P));
        const uint32_t sl = uint32_t(uint64_t(S1));
        const uint32x4_t lov = vaddq_u32(vdupq_n_u32(lo0), U4w(0u, sl, 2u * sl, 3u * sl));
        const uint32x4_t rot = vorrq_u32(vshrq_n_u32(lov, 1), vshlq_n_u32(lov, 31));
        const float32x4_t fv = vcvtq_n_f32_u32(rot, 31);
        const float g1 = g + d, g2 = g1 + d, g3 = g2 + d;
        const float32x4_t gv = pgr3_fast::V4f(g, g1, g2, g3);
        const uint8_t* q[4];
        for (uint32_t k = 0; k < 4; ++k) q[k] = ip + cb * uint32_t((P + int64_t(k) * S1) >> 32);
        const float32x4_t zero = vdupq_n_f32(0.0f);
        const float32x4_t neg = vsubq_f32(zero, gv);
        const float32x4_t m1 = vmulq_f32(fv, neg), m2 = vmulq_f32(fv, gv);
        float32x4_t a[chans], b[chans];
        if constexpr (!kStereo) {
          uint32x4_t wv = vld1q_dup_u32(reinterpret_cast<const uint32_t*>(q[0]));
          wv = vld1q_lane_u32(reinterpret_cast<const uint32_t*>(q[1]), wv, 1);
          wv = vld1q_lane_u32(reinterpret_cast<const uint32_t*>(q[2]), wv, 2);
          wv = vld1q_lane_u32(reinterpret_cast<const uint32_t*>(q[3]), wv, 3);
          const int32x4_t sw = vreinterpretq_s32_u8(vrev16q_u8(vreinterpretq_u8_u32(wv)));  // low half a, high half b
          a[0] = vcvtq_n_f32_s32(vshrq_n_s32(vshlq_n_s32(sw, 16), 16), 15);
          b[0] = vcvtq_n_f32_s32(vshrq_n_s32(sw, 16), 15);
        } else {
          uint64x2_t x0 = vld1q_dup_u64(reinterpret_cast<const uint64_t*>(q[0]));
          x0 = vld1q_lane_u64(reinterpret_cast<const uint64_t*>(q[1]), x0, 1);
          uint64x2_t x1 = vld1q_dup_u64(reinterpret_cast<const uint64_t*>(q[2]));
          x1 = vld1q_lane_u64(reinterpret_cast<const uint64_t*>(q[3]), x1, 1);
          const uint32x4_t u0 = vreinterpretq_u32_u64(x0), u1 = vreinterpretq_u32_u64(x1);
          const int32x4_t fa = vreinterpretq_s32_u8(vrev16q_u8(vreinterpretq_u8_u32(vuzp1q_u32(u0, u1))));  // frame i: low L, high R
          const int32x4_t fb = vreinterpretq_s32_u8(vrev16q_u8(vreinterpretq_u8_u32(vuzp2q_u32(u0, u1))));  // frame i + 1
          a[0] = vcvtq_n_f32_s32(vshrq_n_s32(vshlq_n_s32(fa, 16), 16), 15);
          a[1] = vcvtq_n_f32_s32(vshrq_n_s32(fa, 16), 15);
          b[0] = vcvtq_n_f32_s32(vshrq_n_s32(vshlq_n_s32(fb, 16), 16), 15);
          b[1] = vcvtq_n_f32_s32(vshrq_n_s32(fb, 16), 15);
        }
        uint32x4_t nanv = vdupq_n_u32(0);
        for (uint32_t c = 0; c < chans; ++c) {
          const float32x4_t p1 = vmulq_f32(a[c], gv), p2 = vmulq_f32(a[c], m1), p3 = vmulq_f32(b[c], m2);
          const float32x4_t r = vaddq_f32(vaddq_f32(zero, p1), vaddq_f32(p2, p3));
          vst1q_f32(&w[c][nout], r);
          nanv = vorrq_u32(nanv, vmvnq_u32(vceqq_f32(r, r)));
        }
        nan |= vmaxvq_u32(nanv) != 0;
        nout += 4;
        P += 4 * S1;
        idx = P >> 32;
        room -= 4;
        g = g3 + d;
        if (!(idx < int64_t(last))) break;
        continue;
      }
      const uint32_t lo = uint32_t(uint64_t(P));
      const float f = F31(lo);
      const uint8_t* const qa = ip + cb * uint32_t(idx);
      for (uint32_t c = 0; c < chans; ++c) {
        const float v = Lerp3(S16f(qa + 2u * c), S16f(qa + cb + 2u * c), f, g);
        nan |= v != v;
        w[c][nout] = v;
      }
      ++nout;
      P = int64_t(uint64_t(P) + uint64_t(S1));
      idx = P >> 32;
      --room;
      g = g + d;
      if (!(idx < int64_t(last))) break;
    }
  }
  if (toomany) [[unlikely]] { PGR3_FAST_WHY(9); return DeclineFlush(ctx, csr0); }
  bool copy_hist = false;
  if (!skip_tail && room != 0) {
    if (idx == int64_t(last)) {
      if (idx < 0) [[unlikely]] { PGR3_FAST_WHY(10); return DeclineFlush(ctx, csr0); }
      copy_hist = true;
      idx += 1;
    } else if (idx > int64_t(avail)) {
      P = int64_t(uint64_t(P) + (uint64_t(uint32_t(uint64_t(idx) - uint64_t(int64_t(avail)))) << 32));
    }
  }
  const uint32_t gw = std::bit_cast<uint32_t>(g);
  if (nan || (nout != 0 && (gw << 1) > 0xFF000000u)) [[unlikely]] { PGR3_FAST_WHY(11); return DeclineFlush(ctx, csr0); }

  // From here nothing declines.
  uint32_t hw[2] = {0, 0};
  if (copy_hist) {
    const double k = pgr3::LdF(base, 0x820DFF7Cu);
    const uint8_t* const hp = ip + uint32_t(last) * cb;
    for (uint32_t c = 0; c < chans; ++c) {
      uint16_t h;
      std::memcpy(&h, hp + 2u * c, 2);
      const int32_t v = int16_t(__builtin_bswap16(h));
      hw[c] = std::bit_cast<uint32_t>(float(REX_FMULS(double(float(v)), k)));
    }
  }
  P = int64_t(uint64_t(P) - (uint64_t(uint32_t(uint64_t(idx))) << 32));
  ctx.fpscr.disableFlushMode();
  const uint32_t frac_bits = std::bit_cast<uint32_t>(float(double(P) * inv));
  const uint32_t ptr_end = inptr + uint32_t(idx) * cb;
  const uint32_t q = (ptr_end - data) / (ch << 1);
  const uint32_t newpos = q < frames ? q : frames;
  const uint32_t o = ((outpos << 2) + 4u * nout) >> 2;
  const uint32_t newout = o < cap ? o : cap;
  uint8_t* const op = Raw(base, outptr);
  for (uint32_t c = 0; c < chans && nout; ++c) {
    uint8_t* const row = op + c * 1024u;
    uint32_t i = 0;
    for (; i + 4 <= nout; i += 4) St4(row + 4u * i, vld1q_f32(&w[c][i]));
    for (; i < nout; ++i) PutF(row + 4u * i, w[c][i]);
    ::banjo::hot::Card(base, outptr + c * 1024u, (nout - 1u) * 4u + 1u);
  }
  if (copy_hist) {
    for (uint32_t c = 0; c < chans; ++c) pgr3::StW(base, st + 52u + 4u * c, hw[c]);
    if (kStereo) ctx.f1.f64 = double(std::bit_cast<float>(hw[0]));  // the stereo kernel's last fmuls f1 (channel 0's word)
  }
  pgr3::StW(base, st + 36u, gw);
  pgr3::StW(base, st + 48u, frac_bits);
  pgr3::StW(base, st + 8u, newpos);
  pgr3::StW(base, st + 28u, newout);
  ctx.r3.u64 = uint64_t(uint32_t(outpos << 2)) + 4ull * nout;  // subf r3,r8,r7: the output bytes made, from the kernel's running pointer
  return true;
}

template <bool kStereo>
inline bool Src(PPCContext& __restrict ctx, uint8_t* base) {
  using pgr3_fast::V4f;
  using pgr3_fast::U4w;
  const uint32_t st = ctx.r3.u32;
  if (!detail::Straight(st, 52u)) [[unlikely]] return false;
  const uint32_t pcm = pgr3::LdW(base, st), frames = pgr3::LdW(base, st + 4u), fpos = pgr3::LdW(base, st + 8u);
  const uint32_t nch = pgr3::LdB(base, st + 13u);
  const uint32_t out0 = pgr3::LdW(base, st + 20u), outn = pgr3::LdW(base, st + 24u), opos = pgr3::LdW(base, st + 28u);
  const float step = F(base, st + 44u), frac = F(base, st + 48u);
  const uint32_t count32 = outn - opos;
  const uint32_t in = pcm + ((nch * fpos) << 1);
  const uint32_t out = out0 + (opos << 2);
  if (((count32 & 7u) | (out & 15u)) != 0) return General<kStereo>(ctx, base);  // the dispatcher's general kernel
  if (std::fpclassify(step) == FP_SUBNORMAL || std::fpclassify(frac) == FP_SUBNORMAL) [[unlikely]] { PGR3_FAST_WHY(20); return false; }
  const float fcount = float(double(int32_t(count32)));
  const float frem = float(double(int32_t(frames - fpos - 1u)));
  if (frem <= Fmadds(step, fcount, frac) || frac < 0.0f) return General<kStereo>(ctx, base);  // the source ends inside the call
  const int32_t count = int32_t(count32);
  if (count <= 0 || count > 4096 || nch == 0 || (in & 1u) || !(step >= 0.0f && step < 64.0f) ||
      !(frac < 1048576.0f)) [[unlikely]] {
    PGR3_FAST_WHY(21);
    return false;
  }
  const uint64_t pos = uint64_t(double(frac) * 4294967296.0), stp = uint64_t(double(step) * 4294967296.0);
  constexpr uint32_t kStride = kStereo ? 4u : 2u;
  const uint64_t last = pos + uint64_t(count - 1) * stp;
  const uint32_t span = kStride * (uint32_t(last >> 32) + 2u);
  const uint32_t obytes = 4u * uint32_t(count);
  if (!detail::Straight(in, span) || !detail::Straight(out, obytes) || !Apart(out, obytes, st, 52u)) [[unlikely]] {
    PGR3_FAST_WHY(22);
    return false;
  }
  if (kStereo && (!detail::Straight(out + 1024u, obytes) || !Apart(out + 1024u, obytes, st, 52u))) [[unlikely]] {
    PGR3_FAST_WHY(22);
    return false;
  }
  const float g0 = F(base, st + 36u);
  const uint32_t tgtw = pgr3::LdW(base, st + 40u);
  pgr3::StW(base, st + 36u, tgtw);
  const float delta = (pgr3::Bits(tgtw) - g0) / fcount;
  const float d8 = delta * 8.0f;
  ::banjo::hot::Card(base, out, obytes);
  if (kStereo) ::banjo::hot::Card(base, out + 1024u, obytes);
  const uint8_t* const src = Raw(base, in);
  uint8_t* const dst = Raw(base, out);
  const uint32_t blocks = uint32_t(count) >> 3;
  const uint32_t lo = uint32_t(pos), sl = uint32_t(stp);
  uint64_t P = pos;
  float32x4_t gl0 = vaddq_f32(vdupq_n_f32(g0), vmulq_f32(vdupq_n_f32(delta), V4f(0.0f, 1.0f, 2.0f, 3.0f)));
  float32x4_t gl1 = vaddq_f32(vdupq_n_f32(g0), vmulq_f32(vdupq_n_f32(delta), V4f(4.0f, 5.0f, 6.0f, 7.0f)));
  const float32x4_t vd8 = vdupq_n_f32(d8);
  uint32x4_t fl0 = vaddq_u32(vdupq_n_u32(lo), U4w(0u, sl, 2u * sl, 3u * sl));
  uint32x4_t fl1 = vaddq_u32(vdupq_n_u32(lo), U4w(4u * sl, 5u * sl, 6u * sl, 7u * sl));
  const uint32x4_t s8 = vdupq_n_u32(8u * sl);
  const bool unit = stp == (uint64_t(1) << 32);
  for (uint32_t b = 0; b < blocks; ++b, P += 8u * stp) {
    uint16x8_t r0, r1;
    [[maybe_unused]] uint16x8_t r2, r3;
    if (unit) {
      const uint8_t* const q = src + kStride * uint32_t(P >> 32);
      if constexpr (kStereo) {
        const uint16x8x2_t t0 = vld2q_u16(reinterpret_cast<const uint16_t*>(q));
        const uint16x8x2_t t1 = vld2q_u16(reinterpret_cast<const uint16_t*>(q + 4));
        r0 = t0.val[0];
        r1 = t0.val[1];
        r2 = t1.val[0];
        r3 = t1.val[1];
      } else {
        r0 = vld1q_u16(reinterpret_cast<const uint16_t*>(q));
        r1 = vld1q_u16(reinterpret_cast<const uint16_t*>(q + 2));
      }
    } else {
      // One load a sample: the frames i and i + 1 together (mono 32 bits, stereo 64), kept as the u32 / u64 lanes of four
      // (two) vectors, then the old registers by uzp.
#define PGR3_FAST_PTR(k) (src + kStride * uint32_t((P + uint64_t(k) * stp) >> 32))
      if constexpr (!kStereo) {
        uint32x4_t w0 = vld1q_dup_u32(reinterpret_cast<const uint32_t*>(PGR3_FAST_PTR(0)));
        w0 = vld1q_lane_u32(reinterpret_cast<const uint32_t*>(PGR3_FAST_PTR(1)), w0, 1);
        w0 = vld1q_lane_u32(reinterpret_cast<const uint32_t*>(PGR3_FAST_PTR(2)), w0, 2);
        w0 = vld1q_lane_u32(reinterpret_cast<const uint32_t*>(PGR3_FAST_PTR(3)), w0, 3);
        uint32x4_t w1 = vld1q_dup_u32(reinterpret_cast<const uint32_t*>(PGR3_FAST_PTR(4)));
        w1 = vld1q_lane_u32(reinterpret_cast<const uint32_t*>(PGR3_FAST_PTR(5)), w1, 1);
        w1 = vld1q_lane_u32(reinterpret_cast<const uint32_t*>(PGR3_FAST_PTR(6)), w1, 2);
        w1 = vld1q_lane_u32(reinterpret_cast<const uint32_t*>(PGR3_FAST_PTR(7)), w1, 3);
        const uint16x8_t h0 = vreinterpretq_u16_u32(w0), h1 = vreinterpretq_u16_u32(w1);
        r0 = vuzp1q_u16(h0, h1);  // frame i of samples 0 .. 7
        r1 = vuzp2q_u16(h0, h1);  // frame i + 1
      } else {
        uint64x2_t q0 = vld1q_dup_u64(reinterpret_cast<const uint64_t*>(PGR3_FAST_PTR(0)));
        q0 = vld1q_lane_u64(reinterpret_cast<const uint64_t*>(PGR3_FAST_PTR(1)), q0, 1);
        uint64x2_t q1 = vld1q_dup_u64(reinterpret_cast<const uint64_t*>(PGR3_FAST_PTR(2)));
        q1 = vld1q_lane_u64(reinterpret_cast<const uint64_t*>(PGR3_FAST_PTR(3)), q1, 1);
        uint64x2_t q2 = vld1q_dup_u64(reinterpret_cast<const uint64_t*>(PGR3_FAST_PTR(4)));
        q2 = vld1q_lane_u64(reinterpret_cast<const uint64_t*>(PGR3_FAST_PTR(5)), q2, 1);
        uint64x2_t q3 = vld1q_dup_u64(reinterpret_cast<const uint64_t*>(PGR3_FAST_PTR(6)));
        q3 = vld1q_lane_u64(reinterpret_cast<const uint64_t*>(PGR3_FAST_PTR(7)), q3, 1);
        // u32 lanes of q0: frame i (L R) of sample 0, frame i + 1 of sample 0, frame i of sample 1, frame i + 1 of sample 1.
        const uint32x4_t a0 = vuzp1q_u32(vreinterpretq_u32_u64(q0), vreinterpretq_u32_u64(q1));  // frame i, samples 0 .. 3
        const uint32x4_t b0 = vuzp2q_u32(vreinterpretq_u32_u64(q0), vreinterpretq_u32_u64(q1));  // frame i + 1
        const uint32x4_t a1 = vuzp1q_u32(vreinterpretq_u32_u64(q2), vreinterpretq_u32_u64(q3));  // samples 4 .. 7
        const uint32x4_t b1 = vuzp2q_u32(vreinterpretq_u32_u64(q2), vreinterpretq_u32_u64(q3));
        r0 = vuzp1q_u16(vreinterpretq_u16_u32(a0), vreinterpretq_u16_u32(a1));  // left i
        r1 = vuzp2q_u16(vreinterpretq_u16_u32(a0), vreinterpretq_u16_u32(a1));  // right i
        r2 = vuzp1q_u16(vreinterpretq_u16_u32(b0), vreinterpretq_u16_u32(b1));  // left i + 1
        r3 = vuzp2q_u16(vreinterpretq_u16_u32(b0), vreinterpretq_u16_u32(b1));  // right i + 1
      }
#undef PGR3_FAST_PTR
    }
    const float32x4_t gf0 = vmulq_f32(vcvtq_n_f32_u32(vshrq_n_u32(fl0, 1), 31), gl0);
    const float32x4_t gf1 = vmulq_f32(vcvtq_n_f32_u32(vshrq_n_u32(fl1, 1), 31), gl1);
    float32x4_t a0, a1, d0, d1;
    if constexpr (kStereo) {
      pgr3_fast::Pcm8Pair(r0, r2, a0, a1, d0, d1);
      pgr3::St4(dst + 32u * b, vfmaq_f32(vmulq_f32(a0, gl0), d0, gf0));
      pgr3::St4(dst + 32u * b + 16u, vfmaq_f32(vmulq_f32(a1, gl1), d1, gf1));
      pgr3_fast::Pcm8Pair(r1, r3, a0, a1, d0, d1);
      pgr3::St4(dst + 1024u + 32u * b, vfmaq_f32(vmulq_f32(a0, gl0), d0, gf0));
      pgr3::St4(dst + 1040u + 32u * b, vfmaq_f32(vmulq_f32(a1, gl1), d1, gf1));
    } else {
      pgr3_fast::Pcm8Pair(r0, r1, a0, a1, d0, d1);
      pgr3::St4(dst + 32u * b, vfmaq_f32(vmulq_f32(a0, gl0), d0, gf0));
      pgr3::St4(dst + 32u * b + 16u, vfmaq_f32(vmulq_f32(a1, gl1), d1, gf1));
    }
    gl0 = vaddq_f32(gl0, vd8);
    gl1 = vaddq_f32(gl1, vd8);
    fl0 = vaddq_u32(fl0, s8);
    fl1 = vaddq_u32(fl1, s8);
  }
  const uint64_t pend = pos + uint64_t(count) * stp;
  const uint32_t in_end = in + kStride * uint32_t(pend >> 32);
  const uint32_t q = (in_end - pcm) / (2u * nch);
  pgr3::StW(base, st + 8u, q < frames ? q : frames);
  const uint32_t on = (out + obytes - out0) >> 2;
  pgr3::StW(base, st + 28u, on < outn ? on : outn);
  const double fd = double(uint32_t(pend));
  const float fr = float(fd * 0x1p-32);
  pgr3::StW(base, st + 48u, std::bit_cast<uint32_t>(fr));
  ctx.r3.u64 = std::bit_cast<uint64_t>(fd);
  ctx.f1.f64 = double(fr);
  return true;
}
#endif
}  // namespace pgr3_fx2

namespace n_8242A3A8_v2 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_AUDIO_V2_ON(2)) return n_8242A3A8::Native(ctx, base, s);
#if PGR3_FAST_NEON
  if (!On(kN8242A3A8) || !pgr3::Runs<S>()) [[unlikely]] return false;
  return pgr3_fx2::Src<false>(ctx, base);
#else
  return n_8242A3A8::Native(ctx, base, s);
#endif
}
}  // namespace n_8242A3A8_v2

namespace n_8242A488_v2 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_AUDIO_V2_ON(3)) return n_8242A488::Native(ctx, base, s);
#if PGR3_FAST_NEON
  if (!On(kN8242A488) || !pgr3::Runs<S>()) [[unlikely]] return false;
  return pgr3_fx2::Src<true>(ctx, base);
#else
  return n_8242A488::Native(ctx, base, s);
#endif
}
}  // namespace n_8242A488_v2
