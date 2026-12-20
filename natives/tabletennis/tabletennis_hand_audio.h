// tabletennis-nx (2026-12-12): the audio threads' hand-written natives (XAudio / XACT, XDK 2.0.2417), from the natives
// library: pgr4-nx's deinterleave and pgr3-nx's buffer format change and router. The rules: tabletennis_hand_natives.h.
// Included inside `namespace banjo::hand` at the end of banjo_hand_natives.h; no #include lines.

// ---------------------------------------------------------------------------------------------------------------------
// sub_8247BD70 - a voice's deinterleave with a gain ramp: pgr4-nx's native of sub_82929768 (77 words: the same routine,
// four instructions scheduled elsewhere), here as one template for the four channel counts this game links: sub_8247BB40
// (1 channel), sub_8247BC50 (2), sub_8247BD70 (4), sub_8247BEA8 (6).
// r3 = a stream object. The source: n frames of kCh floats from +0 + 4 * (byte +13 * word +8); the destination: kCh planar
// channels 1 KB apart from +20 + 4 * word +28; n = min(+4 - +8, +24 - +28), a signed compare. Every sample of a frame is
// multiplied by the gain (from +36), which steps by (+40 - gain) / float(+24 - +28) after the frame. Then +8 = min((source
// end - +0) / (4 * byte +13), +4), +28 = min((destination end - +20) / 4, +24), +36 = the gain; the doubleword at r1 - 16
// keeps the sign-extended room (fcfid goes through it).
// Exact: fmuls, fadds, fsubs and fdivs of single-precision inputs are the single-precision operations; the gain is one
// add a frame, in order; flush mode off, as there. Four frames are read and written at a time.
// Declined: a zero byte +13 (the original's divide traps), n < 1 (its do-while would run 2^32 times) or over 2^20, ranges
// that wrap, any overlap between the destination, the source, the object's 44 bytes and the stack doubleword. Scratch left
// alone: r4-r11, f0-f13.
namespace tt {
template <uint32_t kCh, class S>
[[gnu::always_inline]] inline bool Deinterleave(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s,
                                                uint32_t which) {
  const uint32_t obj = ctx.r3.u32, sp = ctx.r1.u32;
  if (!detail::Straight(obj, 44) || !detail::Straight(sp - 16u, 8) || Overlap(obj, 44, sp - 16u, 8)) [[unlikely]]
    return false;
  const uint32_t w0 = LdW(base, obj), w4 = LdW(base, obj + 4), w8 = LdW(base, obj + 8);
  const uint32_t b13 = LdB(base, obj + 13);
  const uint32_t w20 = LdW(base, obj + 20), w24 = LdW(base, obj + 24), w28 = LdW(base, obj + 28);
  if (b13 == 0) [[unlikely]] return false;
  const uint32_t avail = w4 - w8, room = w24 - w28;
  const int32_t n = int32_t(avail) < int32_t(room) ? int32_t(avail) : int32_t(room);
  if (n < 1 || n > (1 << 20)) [[unlikely]] return false;
  const uint32_t in0 = ((b13 * w8) << 2) + w0, out0 = (w28 << 2) + w20;
  const uint32_t in_len = uint32_t(n) * 4u * kCh, out_len = 1024u * (kCh - 1u) + uint32_t(n) * 4u;
  if (!detail::Straight(in0, in_len) || !detail::Straight(out0, out_len)) [[unlikely]] return false;
  if (Overlap(out0, out_len, in0, in_len) || Overlap(out0, out_len, obj, 44) || Overlap(out0, out_len, sp - 16u, 8) ||
      Overlap(in0, in_len, sp - 16u, 8) || (kCh > 1 && n > 256)) [[unlikely]]
    return false;
  s.Hand(which, uint32_t(n));
  ctx.fpscr.disableFlushMode();
  float g = LdF(base, obj + 36);
  const float target = LdF(base, obj + 40);
  if (!s.Note(sp - 16u, 8)) [[unlikely]] return true;
  const int64_t frames = int64_t(int32_t(room));
  StkW(base, sp - 16u, uint32_t(uint64_t(frames) >> 32));
  StkW(base, sp - 12u, uint32_t(uint64_t(frames)));
  const float step = (target - g) / float(double(frames));
  for (uint32_t k = 0; k < kCh; ++k)
    if (!s.Note(out0 + 1024u * k, uint32_t(n) * 4u)) [[unlikely]] return true;
  const uint8_t* p = ::banjo::hot::Raw(base, in0);
  uint8_t* d = ::banjo::hot::Raw(base, out0);
  int32_t i = 0;
  for (; i + 4 <= n; i += 4) {
    const float g0 = g, g1 = g0 + step, g2 = g1 + step, g3 = g2 + step;
    g = g3 + step;
    const F4 gv = {g0, g1, g2, g3};
    if constexpr (kCh == 1) {
      St4(d, Ld4(p) * gv);
    } else if constexpr (kCh == 2) {
      const F4 a = Ld4(p), b = Ld4(p + 16);
      St4(d, __builtin_shufflevector(a, b, 0, 2, 4, 6) * gv);
      St4(d + 1024, __builtin_shufflevector(a, b, 1, 3, 5, 7) * gv);
    } else if constexpr (kCh == 4) {
      const F4 a = Ld4(p), b = Ld4(p + 16), c = Ld4(p + 32), e = Ld4(p + 48);
      const F4 ab0 = __builtin_shufflevector(a, b, 0, 4, 1, 5), ab1 = __builtin_shufflevector(a, b, 2, 6, 3, 7);
      const F4 ce0 = __builtin_shufflevector(c, e, 0, 4, 1, 5), ce1 = __builtin_shufflevector(c, e, 2, 6, 3, 7);
      St4(d, __builtin_shufflevector(ab0, ce0, 0, 1, 4, 5) * gv);
      St4(d + 1024, __builtin_shufflevector(ab0, ce0, 2, 3, 6, 7) * gv);
      St4(d + 2048, __builtin_shufflevector(ab1, ce1, 0, 1, 4, 5) * gv);
      St4(d + 3072, __builtin_shufflevector(ab1, ce1, 2, 3, 6, 7) * gv);
    } else {
      for (uint32_t k = 0; k < kCh; ++k) {
        const F4 x = {BeF(p + 4 * k), BeF(p + 4 * (k + kCh)), BeF(p + 4 * (k + 2 * kCh)), BeF(p + 4 * (k + 3 * kCh))};
        St4(d + 1024u * k, x * gv);
      }
    }
    p += 16u * kCh;
    d += 16;
  }
  for (; i < n; ++i) {
    for (uint32_t k = 0; k < kCh; ++k) BeF(d + 1024u * k, BeF(p + 4 * k) * g);
    g = g + step;
    p += 4u * kCh;
    d += 4;
  }
  for (uint32_t k = 0; k < kCh; ++k) ::banjo::hot::Card(base, out0 + 1024u * k, uint32_t(n) * 4u);
  const uint32_t used = (in0 + in_len - w0) / (b13 << 2);
  const uint32_t filled = (out0 + uint32_t(n) * 4u - w20) >> 2;
  if (!s.Note(obj + 8, 4)) [[unlikely]] return true;
  StW(base, obj + 8, used < w4 ? used : w4);
  if (!s.Note(obj + 36, 4)) [[unlikely]] return true;
  StW(base, obj + 36, std::bit_cast<uint32_t>(g));
  if (!s.Note(obj + 28, 4)) [[unlikely]] return true;
  StW(base, obj + 28, filled < w24 ? filled : w24);
  return true;
}
}  // namespace tt

#define TT_DEINTERLEAVE(ID, CH)                                                                                   \
  namespace n_##ID {                                                                                              \
  template <class S>                                                                                              \
  [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {                    \
    if (!tt::On(kN##ID)) [[unlikely]] return false;                                                               \
    return tt::Deinterleave<CH>(ctx, base, s, kN##ID);                                                            \
  }                                                                                                               \
  }
TT_DEINTERLEAVE(8247BB40, 1)
TT_DEINTERLEAVE(8247BC50, 2)
TT_DEINTERLEAVE(8247BD70, 4)
TT_DEINTERLEAVE(8247BEA8, 6)
#undef TT_DEINTERLEAVE

// ---------------------------------------------------------------------------------------------------------------------
// XAudio's frame buffers and router: pgr3-nx's natives (pgr3_hand_audio.h), made exact.
namespace tt_mix {

constexpr uint32_t kMaxChannels = 8;

// 256 / (48000 / rate), the format change's two divwu and the clrlwi that keeps 16 bits. false: a zero divisor or
// quotient, where the original's twllei traps.
[[gnu::always_inline]] inline bool FrameSamples(uint32_t rate, uint32_t& out) {
  if (rate == 48000u) {
    out = 256u;
    return true;
  }
  if (rate == 0) return false;
  const uint32_t q = 48000u / rate;
  if (q == 0) return false;
  out = (256u / q) & 0xFFFFu;
  return true;
}

struct FormatPlan {
  uint32_t code;  // the HRESULT: 0, 0x8007000E (more samples than the buffer holds), 0x8000FFFF
  uint32_t clear_at, clear_bytes;
};
// What sub_8246A0E8 decides for the buffer object `buf`, a format of `rate` and `channels`, and `flags`.
inline bool PlanFormat(uint8_t* base, uint32_t buf, uint32_t rate, uint32_t channels, uint32_t flags, FormatPlan& p) {
  uint32_t spf_new = 0, spf_cap = 0, spf_cur = 0;
  if (!FrameSamples(rate, spf_new) || !FrameSamples(tt::LdW(base, buf + 16u), spf_cap) ||
      !FrameSamples(tt::LdW(base, buf + 24u), spf_cur))
    return false;
  const uint32_t need = spf_new * channels;
  const uint32_t cap = tt::LdB(base, buf + 13u) * spf_cap;
  const uint32_t cur = spf_cur * tt::LdB(base, buf + 21u);
  p.code = p.clear_at = p.clear_bytes = 0;
  if (need > cap) {
    p.code = 0x8007000Eu;
    return true;
  }
  const bool all = (flags & 1u) != 0;
  if (!all && cur > need) {
    p.code = 0x8000FFFFu;
    return true;
  }
  if (flags & 2u) {
    const uint32_t from = all ? 0u : cur;
    p.clear_at = tt::LdW(base, buf + 28u) + (from << 2);
    p.clear_bytes = (need - from) << 2;
  }
  return true;
}

using V = simde__m128;
[[gnu::always_inline]] inline V L(const uint8_t* p) { return simde_mm_castsi128_ps(katamari::LoadV(p)); }
[[gnu::always_inline]] inline void St(uint8_t* p, V v) { katamari::StoreV(p, simde_mm_castps_si128(v)); }

// One channel of 256 samples, 64 vectors: dst = src * g + dst (vmaddfp, as this build rounds it: REX_VMADDFP) or dst = src
// * g, g one add a vector in order, as the original's. Four vectors a step.
template <bool kScale>
inline void Ramp(uint8_t* d, const uint8_t* p, V g, V step) {
  for (uint32_t b = 0; b < 16; ++b, d += 64, p += 64) {
    const V g1 = simde_mm_add_ps(g, step), g2 = simde_mm_add_ps(g1, step), g3 = simde_mm_add_ps(g2, step);
    const V a0 = L(p), a1 = L(p + 16), a2 = L(p + 32), a3 = L(p + 48);
    if constexpr (kScale) {
      St(d, simde_mm_mul_ps(a0, g));
      St(d + 16, simde_mm_mul_ps(a1, g1));
      St(d + 32, simde_mm_mul_ps(a2, g2));
      St(d + 48, simde_mm_mul_ps(a3, g3));
    } else {
      const V b0 = L(d), b1 = L(d + 16), b2 = L(d + 32), b3 = L(d + 48);
      St(d, REX_VMADDFP(a0, g, b0));
      St(d + 16, REX_VMADDFP(a1, g1, b1));
      St(d + 32, REX_VMADDFP(a2, g2, b2));
      St(d + 48, REX_VMADDFP(a3, g3, b3));
    }
    g = simde_mm_add_ps(g3, step);
  }
}
inline void AddChannel(uint8_t* d, const uint8_t* p) {
  for (uint32_t b = 0; b < 64; ++b, d += 16, p += 16) St(d, simde_mm_add_ps(L(p), L(d)));
}

}  // namespace tt_mix

// sub_8246A0E8 - a frame buffer's format change (r3 = the buffer object, r4 = a format or 0 for the buffer's own at +12,
// r5 = flags): pgr3-nx's native of sub_82414798 (the same 73 words). Samples a frame for the new rate, the capacity and the
// current format; too many for the buffer: 0x8007000E; flags bit 0 clear and fewer than now: 0x8000FFFF; flags bit 1: the
// samples from the current count (bit 0: from 0) up to the new one zeroed (the C runtime memset); then byte +21 = the
// channels and r3 = 0. Not written: the original's frame below r1 (dead), its scratch r5-r11. Declined: a rate the
// original would trap on, a clear over 1 MB or not one stretch of memory, or over the object itself.
namespace n_8246A0E8 {
[[gnu::always_inline]] inline bool Run(PPCContext& __restrict ctx, uint8_t* base) {
  const uint32_t buf = ctx.r3.u32, fmt = ctx.r4.u32 != 0 ? ctx.r4.u32 : buf + 12u;
  tt_mix::FormatPlan plan;
  if (!tt_mix::PlanFormat(base, buf, tt::LdW(base, fmt + 4u), tt::LdB(base, fmt + 1u), ctx.r5.u32 & 0xFFu, plan))
    [[unlikely]] return false;
  if (plan.code != 0) {
    ctx.r3.s64 = int64_t(int32_t(plan.code));
    return true;
  }
  if (plan.clear_bytes != 0) {
    if (plan.clear_bytes > (1u << 20) || !detail::Straight(plan.clear_at, plan.clear_bytes) ||
        tt::Overlap(plan.clear_at, plan.clear_bytes, buf, 32) || tt::Overlap(plan.clear_at, plan.clear_bytes, fmt, 8))
      [[unlikely]] return false;
    std::memset(::banjo::hot::Raw(base, plan.clear_at), 0, plan.clear_bytes);
    ::banjo::hot::Card(base, plan.clear_at, plan.clear_bytes);
  }
  tt::StB(base, buf + 21u, tt::LdB(base, fmt + 1u));
  ctx.r3.u64 = 0;
  return true;
}
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!tt::On(kN8246A0E8) || !tt::Runs<S>()) [[unlikely]] return false;
#if TT_HAND_CHECK
  if (tt::CheckWanted(kN8246A0E8)) [[unlikely]]
    return tt::CheckFormat(ctx, base, [](PPCContext& c, uint8_t* b) { return Run(c, b); });
#endif
  return Run(ctx, base);
}
}  // namespace n_8246A0E8

// sub_824696F8 - XAudio's router (r3 = the router, r4 / r5 = the source / destination frame buffers, each an interface 8
// bytes into its object): pgr3-nx's native of sub_82412BF8 (the same 240 words but for the router's fields, at +16, +20,
// +25 and +26 here against +20, +24, +29 and +32, and the constants' addresses).
//   - Byte +26 == 1: the destination's format changed to byte +25 channels first (sub_8246A0E8, flags 1); an error returns.
//   - XAudio's lock at 0x825F7C50 (+4 depth, +8 owner r13, +12 the IRQL), through the same four kernel calls in the same
//     order.
//   - With entries (byte +16 of them, 12 bytes each at word +20: source channel, destination channel, start gain +4, end
//     gain +8): a destination past the count is skipped; a source past it zeroes the destination when byte +26 is set; else
//     over 64 vectors dst = src * g + dst (byte +26 clear) or dst = src * g, g = start + step * {0, 1, 2, 3}, then + 4 *
//     step a vector, step = (end - start) / 256; the entry's start becomes its end.
//   - Without entries and with two different buffers: a source channel adds or copies; past the source channels it ends
//     (clear) or zeroes the channel (set).
// EXACT in every sample, unlike pgr3-nx's: its four gains advance by 16 steps at once and silent routes are skipped; here
// the gain takes the original's one add a vector (the chain is 64 adds a channel) and no route is skipped. `inexact` in
// hand.txt because of the frame (r1 - 272: gain splats and stack copies, dead at the return) and the lock's real calls,
// which the guard cannot follow: the PC check compares it instead. Scratch left alone: r4-r12, f0, f12, f13, v0, v7-v13.
// Declined, before anything is written: no source or destination, more than 8 channels, samples not 16-aligned or not one
// stretch of memory, source and destination that overlap without being the same, destination samples over the router or
// its entries, a format change the original would trap on.
namespace n_824696F8 {
template <class C, class S>
inline bool Run(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  constexpr uint32_t kLock = 0x825F7C50u;
  const uint32_t router = ctx.r3.u32, src_if = ctx.r4.u32, dst_if = ctx.r5.u32;
  if (src_if == 0 || dst_if == 0) [[unlikely]] return false;
  const uint32_t src_buf = src_if - 8u, dst_buf = dst_if - 8u;
  const uint32_t src_ch = tt::LdB(base, src_buf + 21u), src_smp = tt::LdW(base, src_buf + 28u);
  uint32_t dst_ch = tt::LdB(base, dst_buf + 21u);
  const uint32_t dst_smp = tt::LdW(base, dst_buf + 28u), mode = tt::LdB(base, router + 26u);
  if (mode == 1) {
    const uint32_t channels = tt::LdB(base, router + 25u);
    tt_mix::FormatPlan plan;
    if (!tt_mix::PlanFormat(base, dst_buf, tt::LdW(base, dst_buf + 24u), channels, 1u, plan)) [[unlikely]] return false;
    if (plan.code != 0) {
      ctx.r3.s64 = int64_t(int32_t(plan.code));
      return true;
    }
    dst_ch = channels;
  }
  if (src_ch > tt_mix::kMaxChannels || dst_ch > tt_mix::kMaxChannels || ((src_smp | dst_smp) & 15u)) [[unlikely]]
    return false;
  const uint32_t src_bytes = src_ch << 10, dst_bytes = dst_ch << 10;
  if ((src_bytes && !detail::Straight(src_smp, src_bytes)) || (dst_bytes && !detail::Straight(dst_smp, dst_bytes)))
    [[unlikely]] return false;
  if (src_smp != dst_smp && tt::Overlap(src_smp, src_bytes, dst_smp, dst_bytes)) [[unlikely]] return false;
  if (tt::Overlap(dst_smp, dst_bytes, router, 32u)) [[unlikely]] return false;
  // Nothing written before this point.
  if (mode == 1) tt::StB(base, dst_buf + 21u, dst_ch);
  const uint64_t sp = ctx.r1.u64;
  ctx.r1.u64 = sp - 272u;  // the original's frame, where its calls run
  C::__imp__KeRaiseIrqlToDpcLevel(ctx, base, s);
  const uint32_t irql = ctx.r3.u32, me = ctx.r13.u32;
  uint32_t depth = tt::LdW(base, kLock + 4u);
  if (depth == 0 || tt::LdW(base, kLock + 8u) != me) {
    ctx.r3.u64 = kLock;
    C::__imp__KeAcquireSpinLockAtRaisedIrql(ctx, base, s);
    tt::StW(base, kLock + 8u, me);
    tt::StB(base, kLock + 12u, irql);
    depth = tt::LdW(base, kLock + 4u);
  }
  tt::StW(base, kLock + 4u, depth + 1u);

  uint8_t* const dp = ::banjo::hot::Raw(base, dst_smp);
  const uint8_t* const pp = ::banjo::hot::Raw(base, src_smp);
  // Under the lock the entries and byte +26 are read again at each step, as the original: another thread changes the
  // routing under this lock.
  if (tt::LdB(base, router + 16u) != 0) {
    const float per_vector = tt::LdF(base, 0x8200590Cu), per_sample = tt::LdF(base, 0x8200596Cu);  // 4, 1/256
    // the lane constants 0, 1, 2, 3 (the register layout: the first word in lane 3)
    const tt_mix::V lanes = simde_mm_set_ps(tt::LdF(base, 0x82003DA8u), tt::LdF(base, 0x82003DACu),
                                            tt::LdF(base, 0x82003EB8u), tt::LdF(base, 0x82005910u));
    for (uint32_t i = 0; i < tt::LdB(base, router + 16u); ++i) {
      const uint32_t e = tt::LdW(base, router + 20u) + 12u * i;
      const uint32_t sc = tt::LdB(base, e), dc = tt::LdB(base, e + 1u);
      if (dc >= dst_ch) continue;
      const uint32_t dst = dst_smp + (dc << 10);
      uint8_t* const d = dp + (dc << 10);
      const bool scale = tt::LdB(base, router + 26u) != 0;
      if (sc >= src_ch) {
        if (scale) {
          std::memset(d, 0, 1024);
          ::banjo::hot::Card(base, dst, 1024u);
        }
        continue;
      }
      const uint32_t end_bits = tt::LdW(base, e + 8u);
      const float start = tt::LdF(base, e + 4u);
      ctx.fpscr.disableFlushMode();  // the step's scalar arithmetic, as the original's
      const float step = (std::bit_cast<float>(end_bits) - start) * per_sample;
      const float step4 = step * per_vector;
      ctx.fpscr.enableFlushMode();
      const tt_mix::V g = REX_VMADDFP(simde_mm_set1_ps(step), lanes, simde_mm_set1_ps(start));
      const uint8_t* const p = pp + (sc << 10);
      if (scale)
        tt_mix::Ramp<true>(d, p, g, simde_mm_set1_ps(step4));
      else
        tt_mix::Ramp<false>(d, p, g, simde_mm_set1_ps(step4));
      ::banjo::hot::Card(base, dst, 1024u);
      tt::StW(base, e + 4u, end_bits);  // stfs f13,4(r10): the start of the next ramp
    }
  } else if (src_if != dst_if) {
    ctx.fpscr.enableFlushMode();
    for (uint32_t ch = 0; ch < dst_ch; ++ch) {
      const uint32_t dst = dst_smp + (ch << 10);
      uint8_t* const d = dp + (ch << 10);
      const bool copy = tt::LdB(base, router + 26u) != 0;
      if (ch >= src_ch) {
        if (!copy) break;
        std::memset(d, 0, 1024);
      } else if (!copy) {
        tt_mix::AddChannel(d, pp + (ch << 10));
      } else {
        std::memmove(d, pp + (ch << 10), 1024);  // (the same memory or none of it: tested above)
      }
      ::banjo::hot::Card(base, dst, 1024u);
    }
  }

  depth = tt::LdW(base, kLock + 4u);
  if (depth != 0 && tt::LdW(base, kLock + 8u) == me) {
    --depth;
    tt::StW(base, kLock + 4u, depth);
    if (depth == 0) {
      const uint32_t saved = tt::LdB(base, kLock + 12u);
      tt::StB(base, kLock + 12u, 0);
      tt::StW(base, kLock + 8u, 0);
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

template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!tt::On(kN824696F8) || !tt::Runs<S>()) [[unlikely]] return false;
#if TT_HAND_CHECK
  if (tt::CheckWanted(kN824696F8)) [[unlikely]] return tt::CheckRouter(ctx, base, [](PPCContext& c, uint8_t* b) {
    ::banjo::hot::Fast f;
    return Run<C>(c, b, f);
  });
#endif
  return Run<C>(ctx, base, s);
}
}  // namespace n_824696F8
