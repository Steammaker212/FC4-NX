// From pgr3-nx's app/src/cpu/hot/pgr3_hand_audio.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
// pgr3-nx (2026-12-02): hand-written natives of the Audio Worker (XAudio's render callback). The rules: pgr3_hand_common.h. Included inside
// `namespace banjo::hand` at the end of banjo_hand_natives.h; no #include lines.
//
// This part: XAudio's mixer (docs/pgr3-natives-audio-mix.md). Three natives, all INEXACT in the hand.txt sense (they
// decline while the guard runs and in every form but the running one), each written so that the engine's state is the
// original's: every non-sample guest byte (buffer channel counts, routing gains kept in the entries, the lock's words,
// ring positions, filter state words) is written as the original writes it, in the same order, big-endian, with its
// store cards marked (once per range).
//   sub_82414798  a frame buffer's format change: the channel count, the clear of the new samples (an inlined memset)
//   sub_82412BF8  XAudio's router: the per-entry ramped channel mix under XAudio's lock
//   sub_82410420  XAudio's stereo-to-5.0 reverb (the effect sub_82412378 runs): 256 samples through 38 delay rings
// Declined (no native): sub_82412378 (the reverb's wrapper, 95 instructions, 0.0 % in the console samples: its cost is
// its callees) and sub_82414610 (10 instructions, a frame buffer's three words to the stack: inlined in its callers'
// copies and in the router native).

namespace pgr3_audio_mix {

constexpr uint32_t kMaxChannels = 8;  // a frame buffer with more channels than this declines (5.1 is 6)

[[gnu::always_inline]] inline bool Overlap(uint32_t a, uint32_t n, uint32_t b, uint32_t m) {
  return n != 0 && m != 0 && uint64_t(a) < uint64_t(b) + m && uint64_t(b) < uint64_t(a) + n;
}

// 256 / (48000 / rate), sub_82414798's two divwu and the clrlwi that keeps 16 bits. false: a zero divisor or
// quotient, where the original's twllei traps (the native declines; the copy keeps whatever the trap does).
[[gnu::always_inline]] inline bool FrameSamples(uint32_t rate, uint32_t& out) {
  if (rate == 48000u) {  // the usual rate: no division
    out = 256u;
    return true;
  }
  if (rate == 0) return false;
  const uint32_t q = 48000u / rate;
  if (q == 0) return false;
  out = (256u / q) & 0xFFFFu;
  return true;
}

// What sub_82414798 decides for the buffer object `buf`, a format of `rate` and `channels`, and `flags`.
struct FormatPlan {
  uint32_t code;         // the HRESULT it returns: 0, 0x8007000E (more samples than the buffer holds), 0x8000FFFF
  uint32_t clear_at;     // flags bit 1: the samples it zeroes (sub_82478FF0, the C runtime memset)
  uint32_t clear_bytes;
};
inline bool PlanFormat(uint8_t* base, uint32_t buf, uint32_t rate, uint32_t channels, uint32_t flags, FormatPlan& p) {
  uint32_t spf_new = 0, spf_cap = 0, spf_cur = 0;
  if (!FrameSamples(rate, spf_new) || !FrameSamples(pgr3::LdW(base, buf + 16u), spf_cap) ||
      !FrameSamples(pgr3::LdW(base, buf + 24u), spf_cur))
    return false;
  const uint32_t need = spf_new * channels;
  const uint32_t cap = pgr3::LdB(base, buf + 13u) * spf_cap;
  const uint32_t cur = spf_cur * pgr3::LdB(base, buf + 21u);
  p.clear_at = p.clear_bytes = 0;
  if (need > cap) {
    p.code = 0x8007000Eu;
    return true;
  }
  const bool all = (flags & 1u) != 0;
  if (!all && cur > need) {
    p.code = 0x8000FFFFu;
    return true;
  }
  p.code = 0;
  if (flags & 2u) {
    const uint32_t from = all ? 0u : cur;
    p.clear_at = pgr3::LdW(base, buf + 28u) + (from << 2);
    p.clear_bytes = (need - from) << 2;
  }
  return true;
}

// One routing entry's gain: lane k of the first vector (start + step * k, vmaddfp) and the step per vector (4 * step).
struct Ramp {
  float g[4];
  float step4;
};

#if defined(__aarch64__)
// dst = src * gain + dst over one channel (256 floats, 1 KB); four vectors a step, each loaded and stored once with one
// byte reversal, the gains of the four in four registers each advanced by 16 steps (the original: one vector a step,
// one gain advanced by 4 steps and stored to the stack each time). Fused multiply-adds (the 360's vmaddfp).
inline void RampAdd(uint8_t* d, const uint8_t* p, const Ramp& r) {
  const float32x4_t s4 = vdupq_n_f32(r.step4), s16 = vdupq_n_f32(r.step4 * 4.0f);
  float32x4_t g0 = vld1q_f32(r.g);
  float32x4_t g1 = vaddq_f32(g0, s4);
  float32x4_t g2 = vaddq_f32(g1, s4);
  float32x4_t g3 = vaddq_f32(g2, s4);
  for (uint32_t b = 0; b < 16; ++b, d += 64, p += 64) {
    const float32x4_t a0 = pgr3::Ld4(p), a1 = pgr3::Ld4(p + 16), a2 = pgr3::Ld4(p + 32), a3 = pgr3::Ld4(p + 48);
    const float32x4_t b0 = pgr3::Ld4(d), b1 = pgr3::Ld4(d + 16), b2 = pgr3::Ld4(d + 32), b3 = pgr3::Ld4(d + 48);
    pgr3::St4(d, vfmaq_f32(b0, a0, g0));
    pgr3::St4(d + 16, vfmaq_f32(b1, a1, g1));
    pgr3::St4(d + 32, vfmaq_f32(b2, a2, g2));
    pgr3::St4(d + 48, vfmaq_f32(b3, a3, g3));
    g0 = vaddq_f32(g0, s16);
    g1 = vaddq_f32(g1, s16);
    g2 = vaddq_f32(g2, s16);
    g3 = vaddq_f32(g3, s16);
  }
}
// dst = src * gain (the router's copy mode, vmulfp128).
inline void RampScale(uint8_t* d, const uint8_t* p, const Ramp& r) {
  const float32x4_t s4 = vdupq_n_f32(r.step4), s16 = vdupq_n_f32(r.step4 * 4.0f);
  float32x4_t g0 = vld1q_f32(r.g);
  float32x4_t g1 = vaddq_f32(g0, s4);
  float32x4_t g2 = vaddq_f32(g1, s4);
  float32x4_t g3 = vaddq_f32(g2, s4);
  for (uint32_t b = 0; b < 16; ++b, d += 64, p += 64) {
    const float32x4_t a0 = pgr3::Ld4(p), a1 = pgr3::Ld4(p + 16), a2 = pgr3::Ld4(p + 32), a3 = pgr3::Ld4(p + 48);
    pgr3::St4(d, vmulq_f32(a0, g0));
    pgr3::St4(d + 16, vmulq_f32(a1, g1));
    pgr3::St4(d + 32, vmulq_f32(a2, g2));
    pgr3::St4(d + 48, vmulq_f32(a3, g3));
    g0 = vaddq_f32(g0, s16);
    g1 = vaddq_f32(g1, s16);
    g2 = vaddq_f32(g2, s16);
    g3 = vaddq_f32(g3, s16);
  }
}
// dst = src + dst (the router without entries, vaddfp).
inline void AddChannel(uint8_t* d, const uint8_t* p) {
  for (uint32_t b = 0; b < 16; ++b, d += 64, p += 64) {
    const float32x4_t a0 = pgr3::Ld4(p), a1 = pgr3::Ld4(p + 16), a2 = pgr3::Ld4(p + 32), a3 = pgr3::Ld4(p + 48);
    const float32x4_t b0 = pgr3::Ld4(d), b1 = pgr3::Ld4(d + 16), b2 = pgr3::Ld4(d + 32), b3 = pgr3::Ld4(d + 48);
    pgr3::St4(d, vaddq_f32(a0, b0));
    pgr3::St4(d + 16, vaddq_f32(a1, b1));
    pgr3::St4(d + 32, vaddq_f32(a2, b2));
    pgr3::St4(d + 48, vaddq_f32(a3, b3));
  }
}
#else
// The PC: the same lane by lane (the gain advanced one vector at a time, as the original; multiply then add).
[[gnu::always_inline]] inline float LdF(const uint8_t* p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return std::bit_cast<float>(__builtin_bswap32(v));
}
[[gnu::always_inline]] inline void StF(uint8_t* p, float f) {
  const uint32_t v = __builtin_bswap32(std::bit_cast<uint32_t>(f));
  std::memcpy(p, &v, 4);
}
inline void RampAdd(uint8_t* d, const uint8_t* p, const Ramp& r) {
  float g[4] = {r.g[0], r.g[1], r.g[2], r.g[3]};
  for (uint32_t v = 0; v < 64; ++v, d += 16, p += 16) {
    float a[4], b[4];
    for (uint32_t k = 0; k < 4; ++k) {
      a[k] = LdF(p + 4 * k);
      b[k] = LdF(d + 4 * k);
    }
    for (uint32_t k = 0; k < 4; ++k) {
      const float product = a[k] * g[k];
      StF(d + 4 * k, product + b[k]);
      g[k] = g[k] + r.step4;
    }
  }
}
inline void RampScale(uint8_t* d, const uint8_t* p, const Ramp& r) {
  float g[4] = {r.g[0], r.g[1], r.g[2], r.g[3]};
  for (uint32_t v = 0; v < 64; ++v, d += 16, p += 16) {
    float a[4];
    for (uint32_t k = 0; k < 4; ++k) a[k] = LdF(p + 4 * k);
    for (uint32_t k = 0; k < 4; ++k) {
      StF(d + 4 * k, a[k] * g[k]);
      g[k] = g[k] + r.step4;
    }
  }
}
inline void AddChannel(uint8_t* d, const uint8_t* p) {
  for (uint32_t v = 0; v < 64; ++v, d += 16, p += 16) {
    float a[4], b[4];
    for (uint32_t k = 0; k < 4; ++k) {
      a[k] = LdF(p + 4 * k);
      b[k] = LdF(d + 4 * k);
    }
    for (uint32_t k = 0; k < 4; ++k) StF(d + 4 * k, a[k] + b[k]);
  }
}
#endif

}  // namespace pgr3_audio_mix

// ---------------------------------------------------------------------------------------------------------------------
// sub_82414798 - a frame buffer's format change (r3 = the buffer object, r4 = a format or 0 for the buffer's own at
// +12, r5 = flags). From its code: with 48000 / rate (rate at format+4, +16, +24; each a twllei trap at zero) it makes
// samples-per-frame figures: need = spf(format+4) * format channels (byte +1), capacity = spf(+16) * byte +13, current
// = spf(+24) * byte +21. need > capacity: returns 0x8007000E; flags bit 0 clear and current > need: 0x8000FFFF.
// Flags bit 1: zeroes the samples from current (bit 0: from 0) up to need, at the sample pointer +28, through
// sub_82478FF0 (the C runtime memset, inlined in the copy). Then byte +21 = format channels (read again after the
// clear), r3 = 0. Callers: sub_824148C0 (a tail call; sub_82412378 asks for 6 channels at 48 kHz, flags 3),
// sub_8241DA20 (flags 3), sub_8241AC98 and sub_82412BF8 (flags 1). They read r3 only.
// Console (con4_stereo, the race): 122 of 3277 Audio Worker samples (3.7 % of the thread, 1.0 % of a core), 114 of
// them in the inlined memset: 16 bytes a step as four word stores, each with its store-card test.
// The native: the same decisions (no division at 48 kHz), the clear as one memset with its cards marked once, byte +21
// after it as the original. EXACT by construction (the same bytes in the same order; r3 and r4 as the original leaves
// them), listed inexact as the other audio natives. Not written: the original's frame (its LR, r30, r31 saves and back
// chain below r1, dead after the return) and its scratch registers r0, r5-r12, ctr, cr0, cr6 (its callers read r3).
// Declines: a zero rate or a rate over 48000 (the original traps), a clear over 1 MB or not one stretch of memory.
// ---------------------------------------------------------------------------------------------------------------------
namespace n_82414798 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kN82414798) || !pgr3::Runs<S>()) [[unlikely]] return false;
  const uint32_t buf = ctx.r3.u32;
  const uint32_t fmt = ctx.r4.u32 != 0 ? ctx.r4.u32 : buf + 12u;
  const uint32_t flags = ctx.r5.u32 & 0xFFu;
  pgr3_audio_mix::FormatPlan plan;
  if (!pgr3_audio_mix::PlanFormat(base, buf, pgr3::LdW(base, fmt + 4u), pgr3::LdB(base, fmt + 1u), flags, plan))
    [[unlikely]] return false;
  if (plan.code != 0) {
    ctx.r3.s64 = int64_t(int32_t(plan.code));  // lis/ori: sign-extended
    ctx.r4.u64 = pgr3::LdB(base, buf + 21u);
    return true;
  }
  if (plan.clear_bytes != 0) {
    if (plan.clear_bytes > (1u << 20) || !detail::Straight(plan.clear_at, plan.clear_bytes)) [[unlikely]]
      return false;
    std::memset(::banjo::hot::Raw(base, plan.clear_at), 0, plan.clear_bytes);
    ::banjo::hot::Card(base, plan.clear_at, plan.clear_bytes);
  }
  const uint32_t channels = pgr3::LdB(base, fmt + 1u);
  pgr3::StB(base, buf + 21u, channels);
  ctx.r3.u64 = 0;
  ctx.r4.u64 = channels;
  return true;
}
}  // namespace n_82414798

// ---------------------------------------------------------------------------------------------------------------------
// sub_82412BF8 - XAudio's router (r3 = the router, r4 / r5 = the source / destination frame buffers, each an interface
// 8 bytes into its object, 0 for none). From its code (240 instructions):
//   - sub_82414610 of each buffer: the words +20, +24, +28 to the stack (channel count byte +21, sample pointer +28;
//     256 floats a channel, 1 KB apart). With router byte +32 == 1: sub_82414798(destination, its format with the
//     channel count of router byte +29, flags 1); an error is returned at once.
//   - XAudio's lock at 0x82949C80 (+4 depth, +8 owner r13, +12 the IRQL): KeRaiseIrqlToDpcLevel, then unless this
//     thread holds it KeAcquireSpinLockAtRaisedIrql, owner and IRQL stored; depth + 1.
//   - With entries (byte +20 of them, 12 bytes each at word +24: source channel byte, destination channel byte, start
//     gain +4, end gain +8): a destination channel past the count is skipped; a source channel past the count is
//     zeroed (memset, 823C6368) when byte +32 is set; else step = (end - start) * (1/256) (0x820AD4E0), the gains of
//     the first vector start + step * {0, 1, 2, 3} (vmaddfp, the lane constants at 0x82000850 .. 0x8200124C), and over
//     the 64 vectors: byte +32 clear dst = src * g + dst, set dst = src * g; g += 4 * step (0x82001190); then the
//     entry's start = its end (stfs f13,4(r10)).
//   - Without entries and with two different buffers: for each destination channel, a source channel adds (byte +32
//     clear) or copies (set, memcpy 823C17A0); past the source channels it ends (clear) or zeroes the channel (set).
//   - The lock released (depth - 1; at 0 the owner and IRQL cleared, KeReleaseSpinLockFromRaisedIrql, KfLowerIrql
//     to the saved IRQL); r3 = 0.
// Console (con4_stereo): 747 of 3277 Audio Worker samples (22.8 % of the thread, 9.3 % of a core); 657 of them in
// the ramp loop (copy +0x13C0..+0x1480): a vector a step with three tbl byte swaps, the gain vector stored to the
// stack, the store-card test of each vector store, the dcbt loop's prfm (59), and one add of the gain chain a vector.
// con2: 99 of 582 (17.0 %), 84 of them in the same windows. The copy also writes the flush mode twice an entry (the
// scalar fsubs, then an unconditional switch on for vmaddfp).
// The native: everything the original reads before its lock decided first (the format change, every range), then the
// lock through the same kernel calls, the entries in their order with each channel mixed four vectors a step
// (pgr3_audio_mix::RampAdd / RampScale / AddChannel), the cards of each destination channel marked once, the flush mode
// set once. INEXACT in the samples only: the four gain vectors advance by 16 steps (one rounding where the original
// makes four), the multiply-add fused; an entry whose start and end gains are both zero leaves the destination as it
// is (byte +32 clear: the original adds src * 0, which differs only for a -0 destination or a non-finite source) or
// zeroes it (set). Exact: the router entries' +4, the buffer's channel count, the lock's words and calls in the
// original's order, r3. Not written: the original's frame (the gain splats and stack copies, dead at the return), its
// scratch registers (r0, r3-r12, f0, f12, f13, v0, v7-v13, cr6).
// Declines (decided before anything is written, from what the original reads before its lock): no source or destination
// buffer, more than kMaxChannels channels, samples not 16-byte aligned, a range that is not one stretch of memory,
// source and destination samples that overlap without being the same, destination samples over the router's fields, a
// format change the original would trap on. The entries are read under the lock, as the original reads them.
// hand.txt calls=: the four kernel imports (the lock), by their import names.
// ---------------------------------------------------------------------------------------------------------------------
namespace n_82412BF8 {
template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kN82412BF8) || !pgr3::Runs<S>()) [[unlikely]] return false;
  constexpr uint32_t kLock = 0x82949C80u;
  const uint32_t router = ctx.r3.u32, src_if = ctx.r4.u32, dst_if = ctx.r5.u32;
  if (src_if == 0 || dst_if == 0) [[unlikely]] return false;
  const uint32_t src_buf = src_if - 8u, dst_buf = dst_if - 8u;
  // sub_82414610 of each buffer (its +21 and +28; its stack copy is not kept).
  const uint32_t src_ch = pgr3::LdB(base, src_buf + 21u), src_smp = pgr3::LdW(base, src_buf + 28u);
  uint32_t dst_ch = pgr3::LdB(base, dst_buf + 21u);
  const uint32_t dst_smp = pgr3::LdW(base, dst_buf + 28u);
  const uint32_t mode = pgr3::LdB(base, router + 32u);
  if (mode == 1) {
    const uint32_t channels = pgr3::LdB(base, router + 29u);
    pgr3_audio_mix::FormatPlan plan;
    // sub_82414798(destination, {byte +1 = channels, word +4 = the destination's word +24}, 1): flags 1 never clears.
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
  if (mode == 1) pgr3::StB(base, dst_buf + 21u, dst_ch);  // sub_82414798's stb r4,21(r31)
  const uint64_t sp = ctx.r1.u64;
  ctx.r1.u64 = sp - 272u;  // the original's frame, where its calls run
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

  ctx.fpscr.enableFlushMode();  // the VMX unit's mode (the copy switches it per entry; the scalar step math with it)
  uint8_t* const dp = ::banjo::hot::Raw(base, dst_smp);
  const uint8_t* const sp_ = ::banjo::hot::Raw(base, src_smp);
  // Under the lock, as the original: the entry count, the entry array, byte +32 read again at each step (another
  // thread changes the routing under this lock; an entry's +4 store could reach the router's own fields).
  if (pgr3::LdB(base, router + 20u) != 0) {
    const float per_sample = pgr3::Bits(pgr3::LdW(base, 0x820AD4E0u));  // 1/256
    const float per_vector = pgr3::Bits(pgr3::LdW(base, 0x82001190u));  // 4
    const float lane[4] = {pgr3::Bits(pgr3::LdW(base, 0x82000850u)), pgr3::Bits(pgr3::LdW(base, 0x8200084Cu)),
                           pgr3::Bits(pgr3::LdW(base, 0x82000F64u)), pgr3::Bits(pgr3::LdW(base, 0x8200124Cu))};
    for (uint32_t i = 0; i < pgr3::LdB(base, router + 20u); ++i) {
      const uint32_t e = pgr3::LdW(base, router + 24u) + 12u * i;
#if defined(RENUT_PREFETCH_AHEAD)
      // pgr3-nx (2026-12-14): the memory predictor's rule for this function (82412D2C ahead 52: the entries some passes on),
      // which the generated copy has and this native replaces. Asks only: nothing read, no fault.
      pgr3::Prefetch(base, e + 60u);
#endif
      const uint32_t sc = pgr3::LdB(base, e), dc = pgr3::LdB(base, e + 1u);
      if (dc >= dst_ch) continue;
      const uint32_t dst = dst_smp + (dc << 10);
      uint8_t* const d = dp + (dc << 10);
      if (sc >= src_ch) {
        if (pgr3::LdB(base, router + 32u) != 0) {  // memset(dst, 0, 1024); the entry's gains stay
          std::memset(d, 0, 1024);
          ::banjo::hot::Card(base, dst, 1024u);
        }
        continue;
      }
      // The entry read whole before its channel is written (as the original: f13, f0 and the bytes first).
      const uint32_t end_bits = pgr3::LdW(base, e + 8u);
      const float start = pgr3::Bits(pgr3::LdW(base, e + 4u)), end = pgr3::Bits(end_bits);
      const bool scale = pgr3::LdB(base, router + 32u) != 0;
      const uint8_t* const p = sp_ + (sc << 10);
      if (start == 0.0f && end == 0.0f) {  // a silent route
        if (scale) {
          std::memset(d, 0, 1024);
          ::banjo::hot::Card(base, dst, 1024u);
        }
      } else {
        const float step = (end - start) * per_sample;  // fsubs, fmuls
        pgr3_audio_mix::Ramp r;
        r.step4 = step * per_vector;  // fmuls
        for (uint32_t k = 0; k < 4; ++k) r.g[k] = std::fma(step, lane[k], start);  // vmaddfp
        if (scale)
          pgr3_audio_mix::RampScale(d, p, r);
        else
          pgr3_audio_mix::RampAdd(d, p, r);
        ::banjo::hot::Card(base, dst, 1024u);
      }
      pgr3::StW(base, e + 4u, end_bits);
    }
  } else if (src_if != dst_if) {
    for (uint32_t ch = 0; ch < dst_ch; ++ch) {
      const uint32_t dst = dst_smp + (ch << 10);
      uint8_t* const d = dp + (ch << 10);
      const bool copy = pgr3::LdB(base, router + 32u) != 0;
      if (ch >= src_ch) {
        if (!copy) break;
        std::memset(d, 0, 1024);  // 823C6368
      } else if (!copy) {
        pgr3_audio_mix::AddChannel(d, sp_ + (ch << 10));
      } else {
        std::memmove(d, sp_ + (ch << 10), 1024);  // 823C17A0 (the same memory or none of it: tested above)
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
}  // namespace n_82412BF8

// n_82410420: left out, its code is the game's own (recompiled) with edits; natives.csv says what it does.
