// tabletennis-nx (2026-12-12): XAudio's 16-bit PCM source with linear interpolation, from the natives library: pgr3-nx's
// natives of sub_8242A3A8 (mono) and sub_8242A488 (stereo), here sub_824801B8 and sub_82480298: the same words but for the
// constants' addresses (their values checked in the image: the same), and the same aligned kernels (82473FA0, 82474260) and
// general kernels (82478C38, 82478F78). The game's XMA sounds are decoded to 16-bit PCM and resampled here. The rules:
// tabletennis_hand_natives.h. Included inside `namespace banjo::hand` at the end of banjo_hand_natives.h; no #include lines.
//
// r3 = the source state st: +0 the PCM (big-endian int16 frames), +4 its frames, +8 the frame position, +13 the channels
// (byte), +20 the output (big-endian floats; stereo: the right channel 1024 bytes on), +24 its samples, +28 the output
// position, +36 / +40 the gain now / its target, +44 the step (frames a sample), +48 the fraction of a frame.
//   The dispatcher: in = +0 + 2 * channels * position, out = +20 + 4 * output position, n = +24 - +28. The aligned kernel
//   when n % 8 == 0, out % 16 == 0, float(frames - position - 1) > fmadds(step, float(n), fraction) (or unordered) and
//   fraction >= 0 (or NaN); else the general kernel.
//   The kernel: +36 = +40; the position in 32.32 fixed point; for each block of 8 samples, sample k reads frame i = P >> 32
//   and i + 1 (P = position + k * step), its fraction (P mod 2^32) >> 1 (vcfux 31), its gain g (the first block's g0 +
//   delta * k, then 8 delta a block; delta = (target - g0) / n), and makes vmaddfp(b - a, fraction * g, a * g). Then
//   +8 = min((in end - +0) / (2 * channels), +4), +28 = min((out end - +20) / 4, +24), +48 = float((P mod 2^32) * 2^-32);
//   r3 = the bits of that double, f1 the float.
// Exact, unlike pgr3-nx's (which fuses the last multiply-add everywhere and leaves the flush mode as it finds it): the
// multiply-add is REX_VMADDFP, as this platform's generated code has it, and the flush mode is the generated code's: off
// for the scalar steps, on for the vectors. `inexact` in hand.txt: the kernels' dead stack words are not written.
// Declined (the copy runs, its dispatcher choosing as above): the general kernel's cases; n <= 0 or n > 4096; no channels
// (the original's divwu traps); odd in; a step outside [0, 64) or a fraction outside [0, 2^20) (NaN included), or either
// subnormal; a range that is not one stretch of memory; the output over the state or the input.
namespace tt_pcm {

using V = simde__m128;

// Eight samples' values as two float vectors x / 32768 (vupkhsh / vupklsh, vcfsx 15), and eight fractions (vsrw 1, vcfux 31).
#if defined(__aarch64__)
struct Half {
  uint16x8_t v = vdupq_n_u16(0);
  [[gnu::always_inline]] void Floats(V& lo, V& hi) const {
    const int16x8_t s = vreinterpretq_s16_u8(vrev16q_u8(vreinterpretq_u8_u16(v)));
    lo = simde__m128_from_neon_f32(vcvtq_n_f32_s32(vmovl_s16(vget_low_s16(s)), 15));
    hi = simde__m128_from_neon_f32(vcvtq_n_f32_s32(vmovl_s16(vget_high_s16(s)), 15));
  }
};
template <int k>
[[gnu::always_inline]] inline void Lane(Half& h, const uint8_t* q) {
  h.v = vld1q_lane_u16(reinterpret_cast<const uint16_t*>(q), h.v, k);
}
#else
struct Half {
  int32_t v[8] = {};
  [[gnu::always_inline]] void Floats(V& lo, V& hi) const {
    const V scale = simde_mm_set1_ps(1.0f / 32768.0f);
    lo = simde_mm_mul_ps(simde_mm_cvtepi32_ps(simde_mm_loadu_si128(reinterpret_cast<const simde__m128i*>(v))), scale);
    hi = simde_mm_mul_ps(simde_mm_cvtepi32_ps(simde_mm_loadu_si128(reinterpret_cast<const simde__m128i*>(v + 4))), scale);
  }
};
template <int k>
[[gnu::always_inline]] inline void Lane(Half& h, const uint8_t* q) {
  h.v[k] = int16_t(uint16_t(q[0] << 8 | q[1]));
}
#endif
[[gnu::always_inline]] inline V Fraction(const uint32_t f[4]) {
  // Below 2^31 after the shift, so the signed conversion gives the unsigned one's value; the scale is a power of two.
  alignas(16) const int32_t i[4] = {int32_t(f[0] >> 1), int32_t(f[1] >> 1), int32_t(f[2] >> 1), int32_t(f[3] >> 1)};
  return simde_mm_mul_ps(simde_mm_cvtepi32_ps(simde_mm_load_si128(reinterpret_cast<const simde__m128i*>(i))),
                         simde_mm_set1_ps(0x1p-31f));
}
// Four floats in memory order, big-endian (lane 0 first).
[[gnu::always_inline]] inline void Put(uint8_t* d, V v) {
  tt::F4 f;
  std::memcpy(&f, &v, 16);
  tt::St4(d, f);
}

// The eight frames of a block (frame i in a, frame i + 1 in b; stereo: the right channel's in ar, br).
template <bool kStereo, int... k>
[[gnu::always_inline]] inline void Gather(std::integer_sequence<int, k...>, const uint8_t* src, uint64_t P, uint64_t step,
                                          Half& a, Half& b, Half& ar, Half& br) {
  constexpr uint32_t kStride = kStereo ? 4u : 2u;
  (
      [&] {
        const uint8_t* const q = src + kStride * uint32_t((P + uint64_t(k) * step) >> 32);
        Lane<k>(a, q);
        Lane<k>(b, q + kStride);
        if constexpr (kStereo) {
          Lane<k>(ar, q + 2);
          Lane<k>(br, q + 6);
        }
      }(),
      ...);
}

template <bool kStereo>
inline bool Run(PPCContext& __restrict ctx, uint8_t* base) {
  const uint32_t st = ctx.r3.u32;
  if (!detail::Straight(st, 52u)) [[unlikely]] return false;
  const uint32_t pcm = tt::LdW(base, st), frames = tt::LdW(base, st + 4u), fpos = tt::LdW(base, st + 8u);
  const uint32_t nch = tt::LdB(base, st + 13u);
  const uint32_t out0 = tt::LdW(base, st + 20u), outn = tt::LdW(base, st + 24u), opos = tt::LdW(base, st + 28u);
  const float step = tt::LdF(base, st + 44u), frac = tt::LdF(base, st + 48u);
  const uint32_t count32 = outn - opos;
  const uint32_t in = pcm + ((nch * fpos) << 1);  // mullw, rlwinm 1, add: modulo 2^32
  const uint32_t out = out0 + (opos << 2);
  if (((count32 & 7u) | (out & 15u)) != 0) return false;  // the general kernel
  const auto subnormal = [](float f) {
    const uint32_t b = std::bit_cast<uint32_t>(f) & 0x7FFFFFFFu;
    return b != 0 && b < 0x00800000u;
  };
  if (subnormal(step) || subnormal(frac)) [[unlikely]] return false;
  const int32_t count = int32_t(count32);
  if (count <= 0 || count > 4096 || nch == 0 || (in & 1u) || !(step >= 0.0f && step < 64.0f) ||
      !(frac >= 0.0f && frac < 1048576.0f)) [[unlikely]]
    return false;
  const float fcount = float(count);  // at most 4096: exact
  const float left = float(double(int32_t(frames - fpos - 1u)));
  if (left <= __builtin_fmaf(step, fcount, frac)) return false;  // the general kernel
  const uint64_t pos = uint64_t(double(frac) * 4294967296.0), stp = uint64_t(double(step) * 4294967296.0);
  constexpr uint32_t kStride = kStereo ? 4u : 2u;
  const uint64_t last = pos + uint64_t(count - 1) * stp;
  const uint32_t span = kStride * (uint32_t(last >> 32) + 2u);  // up to frame i + 1 of the last sample
  const uint32_t obytes = 4u * uint32_t(count), oall = kStereo ? 1024u + obytes : obytes;
  if (!detail::Straight(in, span) || !detail::Straight(out, oall) || tt::Overlap(out, oall, st, 52u) ||
      tt::Overlap(out, oall, in, span) || (kStereo && obytes > 1024u)) [[unlikely]]
    return false;

  const float g0 = tt::LdF(base, st + 36u);
  const uint32_t target = tt::LdW(base, st + 40u);
  ctx.fpscr.disableFlushMode();
  const float delta = (std::bit_cast<float>(target) - g0) / fcount;  // fsubs, fdivs
  const float delta8 = delta * 8.0f;                                // fmuls by the 8.0 at 0x820058BC
  tt::StW(base, st + 36u, target);
  ::banjo::hot::Card(base, out, obytes);
  if constexpr (kStereo) ::banjo::hot::Card(base, out + 1024u, obytes);
  const uint8_t* const src = ::banjo::hot::Raw(base, in);
  uint8_t* const dst = ::banjo::hot::Raw(base, out);
  const uint32_t lo = uint32_t(pos), sl = uint32_t(stp);

  ctx.fpscr.enableFlushMode();
  const V vg = simde_mm_set1_ps(g0), vd = simde_mm_set1_ps(delta), vd8 = simde_mm_set1_ps(delta8);
  V gain0 = simde_mm_add_ps(vg, simde_mm_mul_ps(vd, simde_mm_setr_ps(0.0f, 1.0f, 2.0f, 3.0f)));
  V gain1 = simde_mm_add_ps(vg, simde_mm_mul_ps(vd, simde_mm_setr_ps(4.0f, 5.0f, 6.0f, 7.0f)));
  uint64_t P = pos;
  for (uint32_t at = 0; at < obytes; at += 32u, P += 8u * stp) {
    Half a, b, ar, br;
    Gather<kStereo>(std::make_integer_sequence<int, 8>{}, src, P, stp, a, b, ar, br);
    uint32_t f[8];
    for (uint32_t k = 0; k < 8; ++k) f[k] = lo + (at / 4u + k) * sl;
    const V fg0 = simde_mm_mul_ps(Fraction(f), gain0), fg1 = simde_mm_mul_ps(Fraction(f + 4), gain1);
    const auto channel = [&](const Half& x, const Half& y, uint8_t* d) {
      V x0, x1, y0, y1;
      x.Floats(x0, x1);
      y.Floats(y0, y1);
      Put(d, REX_VMADDFP(simde_mm_sub_ps(y0, x0), fg0, simde_mm_mul_ps(x0, gain0)));
      Put(d + 16, REX_VMADDFP(simde_mm_sub_ps(y1, x1), fg1, simde_mm_mul_ps(x1, gain1)));
    };
    channel(a, b, dst + at);
    if constexpr (kStereo) channel(ar, br, dst + 1024u + at);
    gain0 = simde_mm_add_ps(gain0, vd8);
    gain1 = simde_mm_add_ps(gain1, vd8);
  }
  ctx.fpscr.disableFlushMode();

  const uint64_t end = pos + uint64_t(count) * stp;
  const uint32_t in_end = in + kStride * uint32_t(end >> 32);
  const uint32_t at_frame = (in_end - pcm) / (2u * nch), at_out = (out + obytes - out0) >> 2;
  tt::StW(base, st + 8u, at_frame < frames ? at_frame : frames);
  tt::StW(base, st + 28u, at_out < outn ? at_out : outn);
  const double rest = double(uint32_t(end));
  const float fraction = float(rest * 0x1p-32);
  tt::StW(base, st + 48u, std::bit_cast<uint32_t>(fraction));
  ctx.r3.u64 = std::bit_cast<uint64_t>(rest);
  ctx.f1.f64 = double(fraction);
  return true;
}

}  // namespace tt_pcm

// sub_824801B8 - the mono source; sub_82480298 - the stereo one.
namespace n_824801B8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!tt::On(kN824801B8) || !tt::Runs<S>()) [[unlikely]] return false;
#if TT_HAND_CHECK
  if (tt::CheckWanted(kN824801B8)) [[unlikely]] return tt::CheckPcm(ctx, base, kN824801B8, &tt_pcm::Run<false>);
#endif
  return tt_pcm::Run<false>(ctx, base);
}
}  // namespace n_824801B8

namespace n_82480298 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!tt::On(kN82480298) || !tt::Runs<S>()) [[unlikely]] return false;
#if TT_HAND_CHECK
  if (tt::CheckWanted(kN82480298)) [[unlikely]] return tt::CheckPcm(ctx, base, kN82480298, &tt_pcm::Run<true>);
#endif
  return tt_pcm::Run<true>(ctx, base);
}
}  // namespace n_82480298
