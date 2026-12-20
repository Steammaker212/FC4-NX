// From pgr3-nx's app/src/cpu/hot/pgr3_hand_audio_fx.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
// pgr3-nx (2026-12-02): hand-written natives of the Audio Worker, XAudio's voice effects. The rules:
// pgr3_hand_common.h. Included inside `namespace banjo::hand` at the end of banjo_hand_natives.h; no #include lines.
//
// The batch (docs/pgr3-natives-audio-fx.md): the per-voice effects and the PCM source fetch the Audio Worker (XAudio's
// render-driver callback) runs, chosen from the console's race profiles of 2026-12-01 (out/console_runs/con2, London;
// con4_stereo, Tokyo; tools/switch_hot_pcs.py, tools/pgr3_profile_functions.py, ELF app/out/switch/renut):
//   8239D0E0  biquad low-pass, up to 6 channels             con2 race 7.6 % of a core; con4: 258 of 3277 thread samples
//   823974B0  4-band crossover compressor (6 biquads)       4.0 %; 278 of 3277
//   8242A3A8  16-bit mono PCM source, linear interpolation  4.3 %; 147 of 3277
//   8242A488  the same, stereo                              2.2 %; 18 of 3277 (con2: 14 of 582)
//   8239BCF8  rear-channel matrix and its level follower    1.1 %; 115 of 3277 (con2, all reports: 57 of 582)
//   8239A5D0  first-order filter                            3.6 %; 95 of 3277
//   8239AA98  level meter                                   1.4 %; 91 of 3277
// Declined (no native): 8242DF98 (a dispatcher of three virtual calls, 0.5 % of the thread), 82419730 (a voice driver
// of ~10 calls, 0.4 %).
//
// Every native here is INEXACT in hand.txt (it declines while the guard runs: pgr3::Runs<S>()); 8239AA98 and 8239BCF8
// compute every byte exactly anyway (the same single-precision operations in the same order). None calls a guest
// function (no calls=). Rules common to the file:
//   - The effects' switches are the image's debug bytes (0x829490B0: all effects off; one byte per effect) and the
//     effect's own enable byte (+12, or +1320): a switched-off call returns at once with r3 = 0, as the original.
//   - GetProcessingData (sub_82414638, r4 = the frame buffer) copies the buffer's words +12 (its byte 1 is the channel
//     count), +16 and +20 (the samples: 256 big-endian floats a channel, a channel every 1024 bytes) into the caller's
//     frame; read here directly (declined: no buffer, r4 = 0).
//   - Not written: the originals' own frames (register saves, the words GetProcessingData fills, the scratch words their
//     lvlx tricks go through): stack below r1, dead once they return. r1 and the non-volatile registers are left as they
//     came; r3 = 0 where the original returns 0 (the source fetch: what it leaves, see Src).
//   - Each written range outside the stack marks its store cards once (::banjo::hot::Card).
//   - Flush-to-zero: the inexact parts run in whatever mode the thread is in (no switch); the exact parts switch it off
//     as the generated statements do (ctx.fpscr.disableFlushMode(), a cached test).
//   - NEON under __aarch64__ (the console); a scalar form elsewhere (the PC) with the same state handling.

namespace pgr3_fx {

using ::banjo::hot::Raw;

// A big-endian guest float at a host pointer, and back (no card: the caller marks the range).
[[gnu::always_inline]] inline float GetF(const uint8_t* p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return std::bit_cast<float>(__builtin_bswap32(v));
}
[[gnu::always_inline]] inline void PutF(uint8_t* p, float f) {
  const uint32_t v = __builtin_bswap32(std::bit_cast<uint32_t>(f));
  std::memcpy(p, &v, 4);
}
[[gnu::always_inline]] inline void Get4(const uint8_t* p, float v[4]) {
  for (uint32_t k = 0; k < 4; ++k) v[k] = GetF(p + 4 * k);
}
[[gnu::always_inline]] inline void Put4(uint8_t* p, const float v[4]) {
  for (uint32_t k = 0; k < 4; ++k) PutF(p + 4 * k, v[k]);
}
// A guest float by address; a guest float stored with its card marked.
[[gnu::always_inline]] inline float F(uint8_t* base, uint32_t a) { return GetF(Raw(base, a)); }
[[gnu::always_inline]] inline void SetF(uint8_t* base, uint32_t a, float f) {
  pgr3::StW(base, a, std::bit_cast<uint32_t>(f));
}
// A stack word (the generated code's stack stores mark no card).
[[gnu::always_inline]] inline void StackW(uint8_t* base, uint32_t a, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(Raw(base, a), &v, 4);
}
// fmadds / fmsubs as the generated statements compute them (REX_FMADDS: rounded once in single precision).
[[gnu::always_inline]] inline float Fmadds(float a, float b, float c) {
  return float(REX_FMADDS(double(a), double(b), double(c)));
}
// [a, a + an) and [b, b + bn) share no byte (an, bn > 0; neither wraps: the caller checked Straight).
[[gnu::always_inline]] inline bool Apart(uint32_t a, uint32_t an, uint32_t b, uint32_t bn) {
  return !(uint32_t(a - b) < bn || uint32_t(b - a) < an);
}
// The image's debug switches: all effects off (0x829490B0), or this effect off.
[[gnu::always_inline]] inline bool Off(uint8_t* base, uint32_t flag) {
  return pgr3::LdB(base, 0x829490B0u) != 0 || pgr3::LdB(base, flag) != 0;
}
// GetProcessingData's three words (sub_82414638: r11 = r3 - 8, words r11 + 20 / 24 / 28).
struct Frame {
  uint32_t w1 = 0, samples = 0, nch = 0;
};
[[gnu::always_inline]] inline bool GetFrame(uint8_t* base, uint32_t fb, Frame& f) {
  if (fb == 0 || !detail::Straight(fb + 12u, 12u)) return false;
  f.nch = (pgr3::LdW(base, fb + 12u) >> 16) & 0xFFu;
  f.w1 = pgr3::LdW(base, fb + 16u);
  f.samples = pgr3::LdW(base, fb + 20u);
  return true;
}

#if defined(__aarch64__)
[[gnu::always_inline]] inline float32x4_t V4(float a, float b, float c, float d) {
  const float t[4] = {a, b, c, d};
  return vld1q_f32(t);
}
[[gnu::always_inline]] inline float32x2_t V2(float a, float b) {
  const float t[2] = {a, b};
  return vld1_f32(t);
}
[[gnu::always_inline]] inline uint32x4_t U4(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
  const uint32_t t[4] = {a, b, c, d};
  return vld1q_u32(t);
}
// Eight big-endian int16 (as loaded, memory order) as two float vectors of x / 32768 (vupkhsh / vupklsh, vcfsx 15).
[[gnu::always_inline]] inline void Pcm8(uint16x8_t raw, float32x4_t& lo, float32x4_t& hi) {
  const int16x8_t v = vreinterpretq_s16_u8(vrev16q_u8(vreinterpretq_u8_u16(raw)));
  lo = vcvtq_n_f32_s32(vmovl_s16(vget_low_s16(v)), 15);
  hi = vcvtq_n_f32_s32(vmovl_s16(vget_high_s16(v)), 15);
}
#endif

// ---------------------------------------------------------------------------------------------------------------------
// XAudio's 16-bit PCM source with linear interpolation: the dispatchers 8242A3A8 (mono) and 8242A488 (stereo) and
// their aligned kernels 8241E190 / 8241E450 (the general kernels 82422E28 / 82423168 are left to the copy). r3 = the
// source state st: +0 the PCM (big-endian int16 frames), +4 its frames, +8 the frame position, +13 the channels (byte),
// +20 the output (big-endian floats; stereo: the right channel 1024 bytes on), +24 its samples, +28 the output position,
// +36 / +40 the gain now / its target, +44 the step (frames a sample, float), +48 the fraction of a frame (float).
//   The dispatcher: in = +0 + 2 * channels * position, out = +20 + 4 * output position, n = +24 - +28. The kernel when
//   n % 8 == 0, out % 16 == 0, float(frames - position - 1) > fmadds(step, float(n), fraction) (or unordered) and
//   fraction >= 0 (or NaN); else the general kernel.
//   The kernel: +36 = +40; the position in 32.32 fixed point (fctidz of fraction and step times 2^32); for each block of
//   8 samples, sample k reads frame i = P >> 32 and i + 1 (P = position + k * step), its fraction (P mod 2^32) >> 1
//   (vcfux 31), its gain g0 + delta * k (delta = (target - g0) / n, two vectors stepped by 8 delta a block), and makes
//   a * g + (b - a) * (fraction * g) (vmaddfp). Then +8 = min((in end - +0) / (2 * channels), +4), +28 = min((out end -
//   +20) / 4, +24), +48 = float((P mod 2^32) * 2^-32); r3 = the bits of that double (82480E90's u64 -> double), f1 the
//   float.
// Console samples (con4, 8242A3A8's copy: 147): 63 at +0xc40 alone, the 16 lvlx emulations a block (an aligned load, a
// table load, tbl, ext #14: the halfword gathers), then the store-card check of each vector store. The native: the
// positions in 64-bit integers (the same values: the copy's own arithmetic, exact), each halfword by one lane load (by
// one vector load at a step of exactly 1.0), the gains and fractions as the original's vectors, one card per range.
// Exactness: every state word exactly as the original; the samples differ only where vmaddfp's fusion does (the
// native fuses).
// Declined (the copy runs, its dispatcher choosing as above): the general kernel's cases; n <= 0 or n > 4096; no
// channels (the original's divwu traps); odd in; a step outside [0, 64) or a fraction outside [0, 2^20) (NaN
// included); a range that is not one stretch of memory; the output over the state.
template <bool kStereo>
inline bool Src(PPCContext& __restrict ctx, uint8_t* base) {
  const uint32_t st = ctx.r3.u32;
  if (!detail::Straight(st, 52u)) [[unlikely]] return false;
  const uint32_t pcm = pgr3::LdW(base, st), frames = pgr3::LdW(base, st + 4u), fpos = pgr3::LdW(base, st + 8u);
  const uint32_t nch = pgr3::LdB(base, st + 13u);
  const uint32_t out0 = pgr3::LdW(base, st + 20u), outn = pgr3::LdW(base, st + 24u), opos = pgr3::LdW(base, st + 28u);
  const float step = F(base, st + 44u), frac = F(base, st + 48u);
  const uint32_t count32 = outn - opos;
  const uint32_t in = pcm + ((nch * fpos) << 1);  // mullw, rlwinm 1, add: modulo 2^32
  const uint32_t out = out0 + (opos << 2);
  if (((count32 & 7u) | (out & 15u)) != 0) return false;  // the general kernel
  // The dispatcher's test runs with flush-to-zero off in the generated code; a subnormal step or fraction (the only
  // operands the mode could change here) is declined rather than the mode switched before a possible decline.
  if (std::fpclassify(step) == FP_SUBNORMAL || std::fpclassify(frac) == FP_SUBNORMAL) [[unlikely]] return false;
  const float fcount = float(double(int32_t(count32)));
  const float frem = float(double(int32_t(frames - fpos - 1u)));
  if (frem <= Fmadds(step, fcount, frac) || frac < 0.0f) return false;  // the general kernel (unordered: this one)
  const int32_t count = int32_t(count32);
  if (count <= 0 || count > 4096 || nch == 0 || (in & 1u) || !(step >= 0.0f && step < 64.0f) ||
      !(frac < 1048576.0f)) [[unlikely]]
    return false;
  const uint64_t pos = uint64_t(double(frac) * 4294967296.0), stp = uint64_t(double(step) * 4294967296.0);
  constexpr uint32_t kStride = kStereo ? 4u : 2u;
  const uint64_t last = pos + uint64_t(count - 1) * stp;
  const uint32_t span = kStride * (uint32_t(last >> 32) + 2u);  // up to frame i + 1 of the last sample
  const uint32_t obytes = 4u * uint32_t(count);
  if (!detail::Straight(in, span) || !detail::Straight(out, obytes) || !Apart(out, obytes, st, 52u)) [[unlikely]]
    return false;
  if (kStereo && (!detail::Straight(out + 1024u, obytes) || !Apart(out + 1024u, obytes, st, 52u))) [[unlikely]]
    return false;
  // lfs f0,36(r31) before stfs f13,36(r31).
  const float g0 = F(base, st + 36u);
  const uint32_t tgtw = pgr3::LdW(base, st + 40u);
  pgr3::StW(base, st + 36u, tgtw);
  const float delta = (pgr3::Bits(tgtw) - g0) / fcount;  // fsubs, fdivs
  const float d8 = delta * 8.0f;                         // fmuls by the 8.0 at 0x82000EA8
  ::banjo::hot::Card(base, out, obytes);
  if (kStereo) ::banjo::hot::Card(base, out + 1024u, obytes);
  const uint8_t* const src = Raw(base, in);
  uint8_t* const dst = Raw(base, out);
  const uint32_t blocks = uint32_t(count) >> 3;
  const uint32_t lo = uint32_t(pos), sl = uint32_t(stp);
  uint64_t P = pos;
#if defined(__aarch64__)
  // The gains (vmulfp then vaddfp by the constants {0,1,2,3} / {4,5,6,7} at 0x820F22B0 / C0) and the fractions' low
  // words (vadduwm), as the original's four vectors.
  float32x4_t gl0 = vaddq_f32(vdupq_n_f32(g0), vmulq_f32(vdupq_n_f32(delta), V4(0.0f, 1.0f, 2.0f, 3.0f)));
  float32x4_t gl1 = vaddq_f32(vdupq_n_f32(g0), vmulq_f32(vdupq_n_f32(delta), V4(4.0f, 5.0f, 6.0f, 7.0f)));
  const float32x4_t vd8 = vdupq_n_f32(d8);
  uint32x4_t fl0 = vaddq_u32(vdupq_n_u32(lo), U4(0u, sl, 2u * sl, 3u * sl));
  uint32x4_t fl1 = vaddq_u32(vdupq_n_u32(lo), U4(4u * sl, 5u * sl, 6u * sl, 7u * sl));
  const uint32x4_t s8 = vdupq_n_u32(8u * sl);
  const bool unit = stp == (uint64_t(1) << 32);  // a step of exactly 1.0: frames i, i + 1, ..., the fraction fixed
  for (uint32_t b = 0; b < blocks; ++b, P += 8u * stp) {
    uint16x8_t r0 = vdupq_n_u16(0), r1 = r0;  // mono: frames i, i + 1; stereo: left i, right i
    [[maybe_unused]] uint16x8_t r2 = r0, r3 = r0;  // stereo: left i + 1, right i + 1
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
#define PGR3_FX_LANE(k)                                                                                    \
  {                                                                                                        \
    const uint16_t* const q =                                                                              \
        reinterpret_cast<const uint16_t*>(src + kStride * uint32_t((P + uint64_t(k) * stp) >> 32));        \
    r0 = vld1q_lane_u16(q, r0, k);                                                                         \
    r1 = vld1q_lane_u16(q + 1, r1, k);                                                                     \
    if constexpr (kStereo) {                                                                               \
      r2 = vld1q_lane_u16(q + 2, r2, k);                                                                   \
      r3 = vld1q_lane_u16(q + 3, r3, k);                                                                   \
    }                                                                                                      \
  }
      PGR3_FX_LANE(0)
      PGR3_FX_LANE(1)
      PGR3_FX_LANE(2)
      PGR3_FX_LANE(3)
      PGR3_FX_LANE(4)
      PGR3_FX_LANE(5)
      PGR3_FX_LANE(6)
      PGR3_FX_LANE(7)
#undef PGR3_FX_LANE
    }
    const float32x4_t gf0 = vmulq_f32(vcvtq_n_f32_u32(vshrq_n_u32(fl0, 1), 31), gl0);
    const float32x4_t gf1 = vmulq_f32(vcvtq_n_f32_u32(vshrq_n_u32(fl1, 1), 31), gl1);
    float32x4_t a0, a1, b0, b1;
    if constexpr (kStereo) {
      // Mono layout: r0 = frame i, r1 = frame i + 1. Stereo: r0 / r2 = left i / i + 1, r1 / r3 = right.
      Pcm8(r0, a0, a1);
      Pcm8(r2, b0, b1);
      pgr3::St4(dst + 32u * b, vfmaq_f32(vmulq_f32(a0, gl0), vsubq_f32(b0, a0), gf0));
      pgr3::St4(dst + 32u * b + 16u, vfmaq_f32(vmulq_f32(a1, gl1), vsubq_f32(b1, a1), gf1));
      Pcm8(r1, a0, a1);
      Pcm8(r3, b0, b1);
      pgr3::St4(dst + 1024u + 32u * b, vfmaq_f32(vmulq_f32(a0, gl0), vsubq_f32(b0, a0), gf0));
      pgr3::St4(dst + 1040u + 32u * b, vfmaq_f32(vmulq_f32(a1, gl1), vsubq_f32(b1, a1), gf1));
    } else {
      Pcm8(r0, a0, a1);
      Pcm8(r1, b0, b1);
      pgr3::St4(dst + 32u * b, vfmaq_f32(vmulq_f32(a0, gl0), vsubq_f32(b0, a0), gf0));
      pgr3::St4(dst + 32u * b + 16u, vfmaq_f32(vmulq_f32(a1, gl1), vsubq_f32(b1, a1), gf1));
    }
    gl0 = vaddq_f32(gl0, vd8);
    gl1 = vaddq_f32(gl1, vd8);
    fl0 = vaddq_u32(fl0, s8);
    fl1 = vaddq_u32(fl1, s8);
  }
#else
  float gl[8];
  for (uint32_t k = 0; k < 8; ++k) {
    const float m = delta * float(k);
    gl[k] = g0 + m;
  }
  auto pcm16 = [](const uint8_t* q) { return float(int16_t(uint16_t(q[0] << 8 | q[1]))) * (1.0f / 32768.0f); };
  for (uint32_t b = 0; b < blocks; ++b, P += 8u * stp) {
    for (uint32_t k = 0; k < 8; ++k) {
      const uint64_t Pk = P + uint64_t(k) * stp;
      const uint8_t* const q = src + kStride * uint32_t(Pk >> 32);
      const float fr = float(uint32_t(lo + (8u * b + k) * sl) >> 1) * 0x1p-31f;  // (P mod 2^32) >> 1, vcfux 31
      const float gf = fr * gl[k];
      for (uint32_t c = 0; c < (kStereo ? 2u : 1u); ++c) {
        const float a = pcm16(q + 2u * c), bb = pcm16(q + kStride + 2u * c);
        const float ag = a * gl[k];
        PutF(dst + 1024u * c + 32u * b + 4u * k, ag + (bb - a) * gf);
      }
    }
    for (uint32_t k = 0; k < 8; ++k) gl[k] = gl[k] + d8;
  }
#endif
  // The end, as 8241E190 / 8241E450's: the frame position (divwu by 2 * channels, at most +4), the output position (at
  // most +24), the fraction (82480E90: the u64 as a double; fmul by 2^-32 at 0x820F22A0; frsp).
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

}  // namespace pgr3_fx

// ---------------------------------------------------------------------------------------------------------------------
// sub_8239D0E0 - XAudio's resonant low-pass (a biquad per channel). r3 = the effect, r4 = the frame buffer; returns 0.
//   Switches: 0x829490B0, 0x829489D3, the enable byte +12. Byte +13 set: the coefficients are made again first (pow, sin,
//   cos through real calls; a parameter change only) - DECLINED. Coefficients (floats): +28 the output gain g, +36 a1,
//   +40 a2, +44 b0 (= b2), +48 b1. Per channel c (at most 6): the last four inputs at +52 + 16c, y[n-1] at +148 + 16c
//   and y[n-2] at +244 + 16c (a quadword each, the value in all four lanes); per sample
//     y = b0 x + b1 x[n-1] + b0 x[n-2] - a1 y[n-1] - a2 y[n-2], the sample becomes g * y.
//   The original makes the three-tap sum with vmsum4fp128 (a dot product with a 0 in lane 0) and the recursion with two
//   vmaddfp a sample, 16 samples a loop, the buffer pointer reloaded from its frame at each of the four stores.
// Console samples (con4, its copy: 258; con2: 27): spread over the 16 dot products a block (each fmul + 2 faddp in the
// copy, +0x980 - +0xac0), the recursion's fmla chain (+0xb80 - +0xbd4), and the pointer's stack round trip with a
// store-card check at each vector store (+0xb40, +0xbdc, +0xc24).
// The native: per block of four samples the three taps as three fused vector multiply-adds, and the recursion in the
// block (state-space) form Y = L F + A y[n-1] + B y[n-2] (L the 4x4 lower-triangular matrix of the all-pole part's
// impulse response h, A = h[1..4], B = a2's column): one chain of two multiply-adds a block instead of eight; no
// horizontal sums, no stack traffic, one card per range.
// Exactness: the samples and the filter state (inexact: fused, block form); the state stored as the original stores it
// (the last four inputs; y[n-1] and y[n-2] in all four lanes). The home slot write stw r31,212(r1) (old r1 + 20, the
// caller's frame) is made. r3 = 0.
// Declined: byte +13 set, no buffer, more than 6 channels, samples not 16-byte aligned (lvx would round down), ranges
// that are not one stretch of memory or that overlap the effect.
namespace n_8239D0E0 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kN8239D0E0) || !pgr3::Runs<S>()) [[unlikely]] return false;
  using namespace pgr3_fx;
  const uint32_t self = ctx.r3.u32, sp = ctx.r1.u32;
  if (!detail::Straight(self, 340u) || !detail::Straight(sp + 20u, 4u)) [[unlikely]] return false;
  const uint8_t* const obj = Raw(base, self);
  // pgr3-nx (2026-12-15, in-run A/B 462): the generated code's rule at this function's load of byte 13 (prefetch_ahead.txt:
  // 8239D13C ahead 327f, the filter's last state words into the second cache), which never ran where this native does.
  if (!(::banjo::renut_gpu::g_pgr3_ks_mode & 128)) [[likely]] __builtin_prefetch(obj + 340, 0, 2);
  Frame f;
  if (!Off(base, 0x829489D3u) && obj[12] != 0) {
    if (!GetFrame(base, ctx.r4.u32, f) || obj[13] != 0 || f.nch > 6u) [[unlikely]] return false;
    if (f.nch && ((f.samples & 15u) || !detail::Straight(f.samples, 1024u * f.nch) ||
                  !Apart(f.samples, 1024u * f.nch, self, 340u))) [[unlikely]]
      return false;
  }
  StackW(base, sp + 20u, self);
  ctx.r3.u64 = 0;
  const uint32_t nch = f.nch;
  if (nch == 0) return true;
  const float a1n = -F(base, self + 36u), a2n = -F(base, self + 40u);  // the fneg'd coefficients (v0, v13)
  const float b0 = F(base, self + 44u), b1 = F(base, self + 48u), g = F(base, self + 28u);
  ::banjo::hot::Card(base, f.samples, 1024u * nch);
  ::banjo::hot::Card(base, self + 52u, 16u * nch);
  ::banjo::hot::Card(base, self + 148u, 16u * nch);
  ::banjo::hot::Card(base, self + 244u, 16u * nch);
#if defined(__aarch64__)
  // y[n] = F[n] + p y[n-1] + q y[n-2]: impulse response h0 = 1, h1 = p, h(k) = p h(k-1) + q h(k-2).
  const double p = a1n, q = a2n;
  const double h1 = p, h2 = p * h1 + q, h3 = p * h2 + q * h1, h4 = p * h3 + q * h2;
  const float32x4_t c0 = V4(1.0f, float(h1), float(h2), float(h3)), c1 = V4(0.0f, 1.0f, float(h1), float(h2));
  const float32x4_t c2 = V4(0.0f, 0.0f, 1.0f, float(h1)), c3 = V4(0.0f, 0.0f, 0.0f, 1.0f);
  const float32x4_t ca = V4(float(h1), float(h2), float(h3), float(h4));
  const float32x4_t cb = V4(float(q), float(q * h1), float(q * h2), float(q * h3));
  const float32x4_t vb1 = vdupq_n_f32(b1), vb0 = vdupq_n_f32(b0);
  for (uint32_t c = 0; c < nch; ++c) {
    uint8_t* const xw = Raw(base, self + 52u + 16u * c);
    uint8_t* const y1w = Raw(base, self + 148u + 16u * c);
    uint8_t* const y2w = Raw(base, self + 244u + 16u * c);
    float32x4_t xp = pgr3::Ld4(xw);
    float32x4_t yp = V4(0.0f, 0.0f, GetF(y2w + 12), GetF(y1w + 12));  // lane 3 of each, as sample 0 reads them
    uint8_t* p4 = Raw(base, f.samples + 1024u * c);
    for (uint32_t blk = 0; blk < 64; ++blk, p4 += 16) {
      const float32x4_t x = pgr3::Ld4(p4);
      float32x4_t fir = vmulq_f32(x, vb0);
      fir = vfmaq_f32(fir, vextq_f32(xp, x, 3), vb1);  // x[n-1]
      fir = vfmaq_f32(fir, vextq_f32(xp, x, 2), vb0);  // x[n-2]
      float32x4_t y = vmulq_laneq_f32(c0, fir, 0);
      y = vfmaq_laneq_f32(y, c1, fir, 1);
      y = vfmaq_laneq_f32(y, c2, fir, 2);
      y = vfmaq_laneq_f32(y, c3, fir, 3);
      y = vfmaq_laneq_f32(y, cb, yp, 2);
      y = vfmaq_laneq_f32(y, ca, yp, 3);
      pgr3::St4(p4, vmulq_n_f32(y, g));
      xp = x;
      yp = y;
    }
    pgr3::St4(xw, xp);
    pgr3::St4(y1w, vdupq_laneq_f32(yp, 3));
    pgr3::St4(y2w, vdupq_laneq_f32(yp, 2));
  }
#else
  for (uint32_t c = 0; c < nch; ++c) {
    uint8_t* const xw = Raw(base, self + 52u + 16u * c);
    uint8_t* const y1w = Raw(base, self + 148u + 16u * c);
    uint8_t* const y2w = Raw(base, self + 244u + 16u * c);
    float win[4];
    Get4(xw, win);
    float x1 = win[3], x2 = win[2], y1 = GetF(y1w + 12), y2 = GetF(y2w + 12);
    uint8_t* const p4 = Raw(base, f.samples + 1024u * c);
    for (uint32_t i = 0; i < 256; ++i) {
      const float x = GetF(p4 + 4 * i);
      const float y = b0 * x + b1 * x1 + b0 * x2 + a1n * y1 + a2n * y2;
      PutF(p4 + 4 * i, g * y);
      if (i >= 252) win[i - 252] = x;
      x2 = x1;
      x1 = x;
      y2 = y1;
      y1 = y;
    }
    const float v1[4] = {y1, y1, y1, y1}, v2[4] = {y2, y2, y2, y2};
    Put4(xw, win);
    Put4(y1w, v1);
    Put4(y2w, v2);
  }
#endif
  return true;
}
}  // namespace n_8239D0E0

// ---------------------------------------------------------------------------------------------------------------------
// sub_823974B0 - XAudio's 4-band crossover compressor. r3 = the effect, r4 = the frame buffer; returns 0.
//   Switches: 0x829490B0, 0x82948990, 0x82948998, the enable byte +1320. Per channel (at most 6; channel ch's state at
//   +16 (K + ch) for the nine K below) six biquads (each y = b0 x + b1 x[n-1] + b0 x[n-2] - a1 y[n-1] - a2 y[n-2]; the
//   original: nine vmsum4fp128 dot products a sample, one sample at a time, 4 x 64 a channel) on the input x times +1312:
//     band C  low:    b0 +364, b1 +376, a1 +340, a2 +352   (history +16 x 46)
//     band A  stage 1: b0 +424, b1 +436, a1 +400, a2 +412  (+16 x 52; its output's window again at +16 x 34)
//             stage 2 on A's output: b0 +368, b1 +380, a1 +344, a2 +356  (+16 x 58)
//     band B  stage 1: b0 +428, b1 +440, a1 +404, a2 +416  (+16 x 64; again at +16 x 40)
//             stage 2: b0 +372, b1 +384, a1 +348, a2 +360  (+16 x 70)
//     band D:          b0 +432, b1 +444, a1 +408, a2 +420  (+16 x 76)
//   (the scaled input's window at +16 x 28; each window the last four values, the oldest first). The output sample is
//   gC C + gA A2 + gB B2 + gD D; with 6 channels channel 3 (LFE) gets gC C only and the others the rest. The band gains:
//   start (+76.. x +312.., or 0 where the band's debug byte 0x829489A0 / A8 / B0 / B8 is 0), plus a step ((+296.. -
//   +312..) x +76.. / 256) after each channel. The squares of each band's outputs are summed over all channels into the
//   ring slot +104 + 16 idx ({C, A, B, D}; idx = +1316, then idx + 1 modulo 12). Then each band's gain: the mean
//   square of the 12 slots over 3072 x channels, rms = its square root (+ FLT_MIN); target = rms > +12.. ? +28.. +
//   +12.. (1 - +28..) / rms : 1; the gain +296.. moves toward it by (target - gain) / (+44.. or +60.. x (+16 of the
//   buffer) / 256) (attack / release), clamped to [0, 1]; the old gains go to +312...
// Console samples (con4, its copy: 278 of 3277, the thread's largest effect): the dot products (fmul + 2 faddp each)
// and the coefficient vectors reloaded from the host stack in the sample loop (+0x1140 - +0x12c0, 21 % of them at
// +0x11c0 alone).
// The native: the four stage-1 biquads in the four lanes of one vector (all take the same input), the two stage-2 ones
// in two lanes, the recursion's terms last in each chain; 11 multiply-adds a sample instead of 36 multiplies and 27
// pairwise adds; each output by one pairwise sum per sample; the coefficients in registers; one card per range.
// Exactness: the samples, the filter windows, the band sums and the gains are audio state (inexact: fused, reordered;
// the gain's reciprocal and square root computed, not estimated); idx exactly. The windows hold the last four values
// as the original's. r3 = 0.
// Declined: no buffer, no channels or more than 6, idx >= 12, samples not 16-byte aligned, ranges not one stretch of
// memory or overlapping the effect.
namespace n_823974B0 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kN823974B0) || !pgr3::Runs<S>()) [[unlikely]] return false;
  using namespace pgr3_fx;
  const uint32_t self = ctx.r3.u32;
  if (!detail::Straight(self, 1324u)) [[unlikely]] return false;
  uint8_t* const ob = Raw(base, self);
  if (Off(base, 0x82948990u) || pgr3::LdB(base, 0x82948998u) != 0 || ob[1320] == 0) {
    ctx.r3.u64 = 0;
    return true;
  }
  Frame f;
  if (!GetFrame(base, ctx.r4.u32, f)) [[unlikely]] return false;
  const uint32_t nch = f.nch, smp = f.samples, idx = pgr3::LdW(base, self + 1316u);
  if (nch == 0 || nch > 6u || idx >= 12u || (smp & 15u) || !detail::Straight(smp, 1024u * nch) ||
      !Apart(smp, 1024u * nch, self, 1324u)) [[unlikely]]
    return false;
  auto cf = [&](uint32_t off) { return GetF(ob + off); };
  // The band gains (index 0 C, 1 A, 2 B, 3 D: the order of +76.., +296.., +312.. and the energy quadword).
  static constexpr uint32_t kBandFlag[4] = {0x829489A0u, 0x829489A8u, 0x829489B0u, 0x829489B8u};
  float gain[4], gstep[4];
  for (uint32_t b = 0; b < 4; ++b) {
    const float lv = cf(76u + 4u * b), gnow = cf(296u + 4u * b), gold = cf(312u + 4u * b);
    gain[b] = pgr3::LdB(base, kBandFlag[b]) != 0 ? lv * gold : 0.0f;
    const float d = gnow - gold;
    const float dl = d * lv;
    gstep[b] = dl * 0x1p-8f;  // the 1/256 at 0x820AD4E0
  }
  const float gin = cf(1312u);
  // Stage 1 in lanes {A, B, C, D}; stage 2 in lanes {A, B}. a1 / a2 negated (the original's fneg).
  const float s1b0[4] = {cf(424), cf(428), cf(364), cf(432)}, s1b1[4] = {cf(436), cf(440), cf(376), cf(444)};
  const float s1p[4] = {-cf(400), -cf(404), -cf(340), -cf(408)}, s1q[4] = {-cf(412), -cf(416), -cf(352), -cf(420)};
  const float s2b0[2] = {cf(368), cf(372)}, s2b1[2] = {cf(380), cf(384)};
  const float s2p[2] = {-cf(344), -cf(348)}, s2q[2] = {-cf(356), -cf(360)};
  static constexpr uint32_t kWin[9] = {28, 34, 40, 46, 52, 58, 64, 70, 76};
  ::banjo::hot::Card(base, smp, 1024u * nch);
  for (uint32_t k = 0; k < 9; ++k) ::banjo::hot::Card(base, self + 16u * kWin[k], 16u * nch);
  float energy[4];  // lanes {A2, B2, C, D}
#if defined(__aarch64__)
  const float32x4_t B0 = vld1q_f32(s1b0), B1 = vld1q_f32(s1b1), P = vld1q_f32(s1p), Q = vld1q_f32(s1q);
  const float32x2_t C0 = vld1_f32(s2b0), C1 = vld1_f32(s2b1), P2 = vld1_f32(s2p), Q2 = vld1_f32(s2q);
  float32x4_t e = vdupq_n_f32(0.0f);
#else
  float e[4] = {0.0f, 0.0f, 0.0f, 0.0f};
#endif
  for (uint32_t ch = 0; ch < nch; ++ch) {
    auto win = [&](uint32_t k) { return ob + 16u * (k + ch); };
    float wx[4], wa2[4], wb2[4], wc[4], wa[4], wza[4], wb[4], wzb[4], wd[4];
    Get4(win(28), wx);
    Get4(win(34), wa2);
    Get4(win(40), wb2);
    Get4(win(46), wc);
    Get4(win(52), wa);
    Get4(win(58), wza);
    Get4(win(64), wb);
    Get4(win(70), wzb);
    Get4(win(76), wd);
    // The output gains of this channel (lanes {A2, B2, C, D}).
    float gv[4] = {gain[1], gain[2], gain[0], gain[3]};
    if (nch >= 6u) {
      if (ch == 3) gv[0] = gv[1] = gv[3] = 0.0f;
      else gv[2] = 0.0f;
    }
    uint8_t* p4 = Raw(base, smp + 1024u * ch);
#if defined(__aarch64__)
    float xm1 = wx[3], xm2 = wx[2];
    float32x4_t s1m1 = V4(wa[3], wb[3], wc[3], wd[3]), s1m2 = V4(wa[2], wb[2], wc[2], wd[2]);
    float32x2_t gm1 = V2(wa2[3], wb2[3]), gm2 = V2(wa2[2], wb2[2]);
    float32x2_t s2m1 = V2(wza[3], wzb[3]), s2m2 = V2(wza[2], wzb[2]);
    const float32x4_t G = vld1q_f32(gv);
    float32x4_t l0 = s1m1, l1 = s1m1, l2 = s1m1, l3 = s1m1, X = vdupq_n_f32(0.0f);
    float32x2_t z0 = s2m1, z1 = s2m1, z2 = s2m1, z3 = s2m1;
    // One sample: the stage-1 vector a, the stage-2 pair z; returns its output terms (O x G, O = {A2, B2, C, D}).
    auto step = [&](float x0, float32x4_t& ao, float32x2_t& zo) {
      float32x4_t a = vmulq_n_f32(B0, x0);
      a = vfmaq_f32(a, B1, vdupq_n_f32(xm1));
      a = vfmaq_f32(a, B0, vdupq_n_f32(xm2));
      a = vfmaq_f32(a, Q, s1m2);
      a = vfmaq_f32(a, P, s1m1);
      const float32x2_t ab = vget_low_f32(a);
      float32x2_t z = vmul_f32(Q2, s2m2);
      z = vfma_f32(z, C1, gm1);
      z = vfma_f32(z, C0, gm2);
      z = vfma_f32(z, C0, ab);
      z = vfma_f32(z, P2, s2m1);
      xm2 = xm1;
      xm1 = x0;
      s1m2 = s1m1;
      s1m1 = a;
      gm2 = gm1;
      gm1 = ab;
      s2m2 = s2m1;
      s2m1 = z;
      ao = a;
      zo = z;
      const float32x4_t o = vcombine_f32(z, vget_high_f32(a));
      e = vfmaq_f32(e, o, o);
      return vmulq_f32(o, G);
    };
    for (uint32_t blk = 0; blk < 64; ++blk, p4 += 16) {
      X = vmulq_n_f32(pgr3::Ld4(p4), gin);
      const float32x4_t m0 = step(vgetq_lane_f32(X, 0), l0, z0);
      const float32x4_t m1 = step(vgetq_lane_f32(X, 1), l1, z1);
      const float32x4_t m2 = step(vgetq_lane_f32(X, 2), l2, z2);
      const float32x4_t m3 = step(vgetq_lane_f32(X, 3), l3, z3);
      pgr3::St4(p4, vpaddq_f32(vpaddq_f32(m0, m1), vpaddq_f32(m2, m3)));
    }
    // The windows: the last four values of each series (transposed from the last block's lanes).
    const float32x4_t t0 = vtrn1q_f32(l0, l1), t1 = vtrn2q_f32(l0, l1), t2 = vtrn1q_f32(l2, l3), t3 = vtrn2q_f32(l2, l3);
    const float32x4_t ya = vcombine_f32(vget_low_f32(t0), vget_low_f32(t2));
    const float32x4_t yb = vcombine_f32(vget_low_f32(t1), vget_low_f32(t3));
    const float32x4_t yc = vcombine_f32(vget_high_f32(t0), vget_high_f32(t2));
    const float32x4_t yd = vcombine_f32(vget_high_f32(t1), vget_high_f32(t3));
    const float32x4_t za = vcombine_f32(vzip1_f32(z0, z1), vzip1_f32(z2, z3));
    const float32x4_t zb = vcombine_f32(vzip2_f32(z0, z1), vzip2_f32(z2, z3));
    pgr3::St4(win(28), X);
    pgr3::St4(win(34), ya);
    pgr3::St4(win(40), yb);
    pgr3::St4(win(46), yc);
    pgr3::St4(win(52), ya);
    pgr3::St4(win(58), za);
    pgr3::St4(win(64), yb);
    pgr3::St4(win(70), zb);
    pgr3::St4(win(76), yd);
#else
    float xm1 = wx[3], xm2 = wx[2];
    float s1m1[4] = {wa[3], wb[3], wc[3], wd[3]}, s1m2[4] = {wa[2], wb[2], wc[2], wd[2]};
    float gm1[2] = {wa2[3], wb2[3]}, gm2[2] = {wa2[2], wb2[2]};
    float s2m1[2] = {wza[3], wzb[3]}, s2m2[2] = {wza[2], wzb[2]};
    float lastx[4] = {}, lasta[4][4] = {}, lastz[4][2] = {};
    for (uint32_t i = 0; i < 256; ++i) {
      const float x0 = GetF(p4 + 4 * i) * gin;
      float a[4], z[2];
      for (uint32_t l = 0; l < 4; ++l)
        a[l] = s1b0[l] * x0 + s1b1[l] * xm1 + s1b0[l] * xm2 + s1q[l] * s1m2[l] + s1p[l] * s1m1[l];
      for (uint32_t l = 0; l < 2; ++l)
        z[l] = s2q[l] * s2m2[l] + s2b1[l] * gm1[l] + s2b0[l] * gm2[l] + s2b0[l] * a[l] + s2p[l] * s2m1[l];
      const float o[4] = {z[0], z[1], a[2], a[3]};
      float out = 0.0f;
      for (uint32_t l = 0; l < 4; ++l) {
        e[l] += o[l] * o[l];
        out += o[l] * gv[l];
      }
      PutF(p4 + 4 * i, out);
      xm2 = xm1;
      xm1 = x0;
      for (uint32_t l = 0; l < 4; ++l) {
        s1m2[l] = s1m1[l];
        s1m1[l] = a[l];
      }
      for (uint32_t l = 0; l < 2; ++l) {
        gm2[l] = gm1[l];
        gm1[l] = a[l];
        s2m2[l] = s2m1[l];
        s2m1[l] = z[l];
      }
      if (i >= 252) {
        lastx[i - 252] = x0;
        for (uint32_t l = 0; l < 4; ++l) lasta[i - 252][l] = a[l];
        for (uint32_t l = 0; l < 2; ++l) lastz[i - 252][l] = z[l];
      }
    }
    float ya[4], yb[4], yc[4], yd[4], za[4], zb[4];
    for (uint32_t k = 0; k < 4; ++k) {
      ya[k] = lasta[k][0];
      yb[k] = lasta[k][1];
      yc[k] = lasta[k][2];
      yd[k] = lasta[k][3];
      za[k] = lastz[k][0];
      zb[k] = lastz[k][1];
    }
    Put4(win(28), lastx);
    Put4(win(34), ya);
    Put4(win(40), yb);
    Put4(win(46), yc);
    Put4(win(52), ya);
    Put4(win(58), za);
    Put4(win(64), yb);
    Put4(win(70), zb);
    Put4(win(76), yd);
#endif
    for (uint32_t b = 0; b < 4; ++b) gain[b] = gain[b] + gstep[b];  // vaddfp128 after each channel
  }
#if defined(__aarch64__)
  vst1q_f32(energy, e);
#else
  for (uint32_t l = 0; l < 4; ++l) energy[l] = e[l];
#endif
  // The ring slot {C, A, B, D} and its index.
  const uint32_t slot = self + 104u + (idx << 4);
  const float eq[4] = {energy[2], energy[0], energy[1], energy[3]};
  Put4(Raw(base, slot), eq);
  ::banjo::hot::Card(base, slot, 16u);
  pgr3::StW(base, self + 1316u, idx + 1u == 12u ? 0u : idx + 1u);
  // The gains (once a call; the original's estimates and their Newton steps computed outright).
  const float sc = float(double(f.w1)) * 0x1p-8f;   // the buffer's +16 word, fcfid, frsp, x 1/256
  const float inv = 1.0f / (float(nch) * 3072.0f);  // the 3072.0 at 0x820DF1B0
  const float flt_min = std::bit_cast<float>(0x00800000u);  // 0x820010B4
  float gnew[4], gold[4];
  for (uint32_t b = 0; b < 4; ++b) {
    float sum = 0.0f;
    for (uint32_t k = 0; k < 12; ++k) sum = sum + cf(104u + 16u * k + 4u * b);
    const float rms = std::sqrt(sum * inv) + flt_min;
    const float thr = cf(12u + 4u * b), rat = cf(28u + 4u * b);
    const float att = cf(44u + 4u * b), rel = cf(60u + 4u * b), now = cf(296u + 4u * b);
    const float knee = thr - thr * rat;
    const float target = rms > thr ? knee * (1.0f / rms) + rat : 1.0f;
    const float d = target - now;
    float gg = target > now ? (1.0f / (rel * sc)) * d + now : (1.0f / (att * sc)) * d + now;
    if (gg > 1.0f) gg = 1.0f;
    if (gg < 0.0f) gg = 0.0f;
    gold[b] = now;
    gnew[b] = gg;
  }
  Put4(ob + 312u, gold);
  Put4(ob + 296u, gnew);
  ::banjo::hot::Card(base, self + 296u, 32u);
  ctx.r3.u64 = 0;
  return true;
}
}  // namespace n_823974B0

// ---------------------------------------------------------------------------------------------------------------------
// sub_8242A3A8 / sub_8242A488 - the mono / stereo 16-bit PCM source (pgr3_fx::Src above).
namespace n_8242A3A8 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kN8242A3A8) || !pgr3::Runs<S>()) [[unlikely]] return false;
  return pgr3_fx::Src<false>(ctx, base);
}
}  // namespace n_8242A3A8

namespace n_8242A488 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kN8242A488) || !pgr3::Runs<S>()) [[unlikely]] return false;
  return pgr3_fx::Src<true>(ctx, base);
}
}  // namespace n_8242A488

// ---------------------------------------------------------------------------------------------------------------------
// sub_8239BCF8 - the rear-channel matrix (four channels, whatever the buffer's count). r3 = the effect, r4 = the frame
// buffer; returns 0. Switches: 0x829490B0, 0x829489D1 (no enable byte). Channels 0 and 1 times +12; then
//   - with the byte at 0x8252680C: ch2 = ch0 - ch1, ch3 = ch1 - ch0; the squares of ch0 then ch1 summed (fmadds, one
//     sample at a time) into slot +32 + 4 idx, of ch2 then ch3 into +288 + 4 idx (idx = +28, then idx + 1 modulo 64);
//     r1 = sqrt(sum of the 64 slots at +32 x 2^-15) -> +544, r2 likewise from +288 -> +548; when r2 is not 0 a gain
//     ramp over the 256 samples of ch2 and ch3 toward a target -> +552 (the scalar formula below, the original's);
//   - else with the byte at 0x8252680D: ch2 = ch0 x +16, ch3 = ch1 x +16.
// Console samples (con2 from the first report: 57 of 582, 9.8 % of the thread; con4: 115 of 3277): the slot
// accumulations, a chain through guest memory (the slot reloaded, byte-swapped, fmadd, swapped, stored, its card
// checked, each sample, +0x7c0, +0xa40 ...), +12 reloaded at each sample, the ramp's integers through the stack (std,
// lfd, fcfid).
// The native: the element-wise work in vectors (single-precision multiplies and subtractions: the same results), the
// two slot chains in registers side by side, the ramp's index vector in registers; one card per range.
// Exactness: every byte as the original (the same single-precision operations in the same order; the flush mode
// switched off as the generated statements do). r3 = 0.
// Declined: no buffer, idx >= 64 (with the matrix on), ranges not one stretch of memory or overlapping the effect.
namespace n_8239BCF8 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kN8239BCF8) || !pgr3::Runs<S>()) [[unlikely]] return false;
  using namespace pgr3_fx;
  const uint32_t self = ctx.r3.u32;
  if (!detail::Straight(self, 556u)) [[unlikely]] return false;
  if (Off(base, 0x829489D1u)) {
    ctx.r3.u64 = 0;
    return true;
  }
  Frame f;
  if (!GetFrame(base, ctx.r4.u32, f)) [[unlikely]] return false;
  const uint32_t smp = f.samples;
  if (!detail::Straight(smp, 4096u) || !Apart(smp, 4096u, self, 556u)) [[unlikely]] return false;
  const bool mix = pgr3::LdB(base, 0x8252680Cu) != 0;
  const bool copy = !mix && pgr3::LdB(base, 0x8252680Du) != 0;
  const uint32_t idx = mix ? pgr3::LdW(base, self + 28u) : 0u;
  if (idx >= 64u) [[unlikely]] return false;
  ctx.fpscr.disableFlushMode();
  ::banjo::hot::Card(base, smp, (mix || copy) ? 4096u : 2048u);
  uint8_t* const c0 = Raw(base, smp);
  uint8_t* const c1 = c0 + 1024;
  uint8_t* const c2 = c0 + 2048;
  uint8_t* const c3 = c0 + 3072;
  const float k12 = F(base, self + 12u);
  const float k16 = F(base, self + 16u);
#if defined(__aarch64__)
  for (uint32_t i = 0; i < 1024; i += 16) {
    const float32x4_t a = vmulq_n_f32(pgr3::Ld4(c0 + i), k12), b = vmulq_n_f32(pgr3::Ld4(c1 + i), k12);
    pgr3::St4(c0 + i, a);
    pgr3::St4(c1 + i, b);
    if (mix) {
      pgr3::St4(c2 + i, vsubq_f32(a, b));
      pgr3::St4(c3 + i, vsubq_f32(b, a));
    } else if (copy) {
      pgr3::St4(c2 + i, vmulq_n_f32(a, k16));
      pgr3::St4(c3 + i, vmulq_n_f32(b, k16));
    }
  }
#else
  for (uint32_t i = 0; i < 1024; i += 4) {
    const float a = GetF(c0 + i) * k12, b = GetF(c1 + i) * k12;
    PutF(c0 + i, a);
    PutF(c1 + i, b);
    if (mix) {
      PutF(c2 + i, a - b);
      PutF(c3 + i, b - a);
    } else if (copy) {
      PutF(c2 + i, a * k16);
      PutF(c3 + i, b * k16);
    }
  }
#endif
  ctx.r3.u64 = 0;
  if (!mix) return true;
  // The two slots: ch0 then ch1 (contiguous), ch2 then ch3, one fmadds a sample in order, from the 0.0 stored first.
  float acc1 = 0.0f, acc2 = 0.0f;
  for (uint32_t i = 0; i < 2048; i += 4) {
    const float u = GetF(c0 + i), v = GetF(c2 + i);
    acc1 = Fmadds(u, u, acc1);
    acc2 = Fmadds(v, v, acc2);
  }
  SetF(base, self + 32u + 4u * idx, acc1);
  SetF(base, self + 288u + 4u * idx, acc2);
  pgr3::StW(base, self + 28u, idx + 1u == 64u ? 0u : idx + 1u);
  float sum1 = 0.0f, sum2 = 0.0f;
  for (uint32_t k = 0; k < 64; ++k) {
    sum1 = sum1 + F(base, self + 32u + 4u * k);
    sum2 = sum2 + F(base, self + 288u + 4u * k);
  }
  const float kScale = std::bit_cast<float>(0x38000000u);  // 2^-15 at 0x820DFF7C
  const float m1 = sum1 * kScale, m2 = sum2 * kScale;
  const float r1 = float(std::sqrt(double(m1))), r2 = float(std::sqrt(double(m2)));
  SetF(base, self + 544u, r1);
  SetF(base, self + 548u, r2);
  if (r2 == 0.0f) return true;
  // The target and the ramp (the original's statements, in order).
  const float one = 1.0f;                     // 0x820DFE54
  const float inv = one / r2;                 // f9
  float ratio = Fmadds(inv, r1, -8.0f);
  if (ratio < one) ratio = one;               // fcmpu, bge: NaN stays
  const float t8 = F(base, self + 16u) * r1;  // f8
  const float c24 = F(base, self + 24u), c20 = F(base, self + 20u);
  const float m24 = one - c24, m20 = one - c20;  // f1, f2
  const float f7 = t8 * inv;
  const float f6 = f7 / ratio;
  const float prev = F(base, self + 552u);
  const float f5 = Fmadds(f6, 0.5f, one);  // the 0.5 at 0x82001090
  const float f4 = one / f5;
  const float f3 = one - f4;
  const float target = f3 * 2.0f;  // the 2.0 at 0x82000F64
  const float start = Fmadds(c24, prev, m24);
  const float f12 = c20 * target;
  const float f11 = Fmadds(m20, prev, f12);
  const float f10 = f11 - prev;
  const float slope = f10 * std::bit_cast<float>(0x3B800000u);  // 1/256 at 0x820AD4E0
  // Sample i of ch2 and ch3 times float(i) x slope + start (fmuls then fadds).
#if defined(__aarch64__)
  float32x4_t iv = V4(0.0f, 1.0f, 2.0f, 3.0f);
  const float32x4_t four = vdupq_n_f32(4.0f), vs = vdupq_n_f32(slope), v0 = vdupq_n_f32(start);
  for (uint32_t i = 0; i < 1024; i += 16) {
    const float32x4_t gr = vaddq_f32(vmulq_f32(iv, vs), v0);
    pgr3::St4(c2 + i, vmulq_f32(gr, pgr3::Ld4(c2 + i)));
    pgr3::St4(c3 + i, vmulq_f32(gr, pgr3::Ld4(c3 + i)));
    iv = vaddq_f32(iv, four);
  }
#else
  for (uint32_t i = 0; i < 256; ++i) {
    const float m = float(i) * slope;
    const float gr = m + start;
    PutF(c2 + 4 * i, gr * GetF(c2 + 4 * i));
    PutF(c3 + 4 * i, gr * GetF(c3 + 4 * i));
  }
#endif
  SetF(base, self + 552u, target);
  return true;
}
}  // namespace n_8239BCF8

// ---------------------------------------------------------------------------------------------------------------------
// sub_8239A5D0 - XAudio's first-order filter. r3 = the effect, r4 = the frame buffer; returns 0. Switches: 0x829490B0,
// 0x829489C6, the enable byte +12. With g = +16, o = +24, b = +28, a = +32, per channel c (at most 6) with y = +60 + 4c
// and px = +36 + 4c (g times the last input of the previous call):
//   y0 = (g x0 + px) b + a y; y[n] = (x[n] + x[n-1]) (b g) + a y[n-1] (n = 1 .. 255); the sample becomes o y;
//   then +60 + 4c = y[255], +36 + 4c = g x[255].
// Console samples (con4: 95 of 3277; con2 16 of 582): the recursion's fmul / fmadd chain and its five stores a loop,
// each byte-swapped with its store-card check (+0x280 - +0x340).
// The native: blocks of four in state-space form (Y = L V + A y[n-1], L the lower-triangular matrix of a's powers):
// one multiply-add a block on the chain instead of eight; one card per range.
// Exactness: the samples and y (inexact: fused, block form); px = g x[255] exactly (fmuls). r3 = 0.
// Declined: no buffer, more than 6 channels, ranges not one stretch of memory or overlapping the effect.
namespace n_8239A5D0 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kN8239A5D0) || !pgr3::Runs<S>()) [[unlikely]] return false;
  using namespace pgr3_fx;
  const uint32_t self = ctx.r3.u32;
  if (!detail::Straight(self, 84u)) [[unlikely]] return false;
  Frame f;
  if (!Off(base, 0x829489C6u) && Raw(base, self)[12] != 0) {
    if (!GetFrame(base, ctx.r4.u32, f) || f.nch > 6u) [[unlikely]] return false;
    if (f.nch && (!detail::Straight(f.samples, 1024u * f.nch) || !Apart(f.samples, 1024u * f.nch, self, 84u)))
      [[unlikely]] return false;
  }
  ctx.r3.u64 = 0;
  const uint32_t nch = f.nch;
  if (nch == 0) return true;
  const float g = F(base, self + 16u), o = F(base, self + 24u), b = F(base, self + 28u), a = F(base, self + 32u);
  const float bg = b * g;
  ::banjo::hot::Card(base, f.samples, 1024u * nch);
  ::banjo::hot::Card(base, self + 36u, 4u * nch);
  ::banjo::hot::Card(base, self + 60u, 4u * nch);
#if defined(__aarch64__)
  const double a1 = a, a2 = a1 * a1, a3 = a2 * a1, a4 = a3 * a1;
  const float32x4_t c0 = V4(1.0f, float(a1), float(a2), float(a3)), c1 = V4(0.0f, 1.0f, float(a1), float(a2));
  const float32x4_t c2 = V4(0.0f, 0.0f, 1.0f, float(a1)), c3 = V4(0.0f, 0.0f, 0.0f, 1.0f);
  const float32x4_t ca = V4(float(a1), float(a2), float(a3), float(a4));
  for (uint32_t c = 0; c < nch; ++c) {
    const float px = F(base, self + 36u + 4u * c);
    float32x4_t yv = vdupq_n_f32(F(base, self + 60u + 4u * c));
    uint8_t* p4 = Raw(base, f.samples + 1024u * c);
    float32x4_t xp = vdupq_n_f32(0.0f);
    // pgr3-nx (2026-12-15, in-run A/B 462): the generated code's rule in this loop (prefetch_ahead.txt: 8239A670 ahead
    // 192, three lines on in the samples), which never ran where this native does: once a line.
    const bool ahead = !(::banjo::renut_gpu::g_pgr3_ks_mode & 128);
    for (uint32_t blk = 0; blk < 64; ++blk, p4 += 16) {
      if (ahead && (blk & 3u) == 0u) __builtin_prefetch(p4 + 192);
      const float32x4_t x = pgr3::Ld4(p4);
      float32x4_t v = vmulq_n_f32(vaddq_f32(x, vextq_f32(xp, x, 3)), bg);
      if (blk == 0) v = vsetq_lane_f32(std::fma(g, vgetq_lane_f32(x, 0), px) * b, v, 0);
      float32x4_t y = vmulq_laneq_f32(c0, v, 0);
      y = vfmaq_laneq_f32(y, c1, v, 1);
      y = vfmaq_laneq_f32(y, c2, v, 2);
      y = vfmaq_laneq_f32(y, c3, v, 3);
      y = vfmaq_laneq_f32(y, ca, yv, 3);
      pgr3::St4(p4, vmulq_n_f32(y, o));
      xp = x;
      yv = y;
    }
    SetF(base, self + 60u + 4u * c, vgetq_lane_f32(yv, 3));
    SetF(base, self + 36u + 4u * c, g * vgetq_lane_f32(xp, 3));
  }
#else
  for (uint32_t c = 0; c < nch; ++c) {
    uint8_t* const p4 = Raw(base, f.samples + 1024u * c);
    float y = F(base, self + 60u + 4u * c);
    float xl = GetF(p4);
    y = std::fma(std::fma(g, xl, F(base, self + 36u + 4u * c)), b, a * y);
    PutF(p4, o * y);
    for (uint32_t i = 1; i < 256; ++i) {
      const float x = GetF(p4 + 4 * i);
      y = std::fma(x + xl, bg, a * y);
      PutF(p4 + 4 * i, o * y);
      xl = x;
    }
    SetF(base, self + 60u + 4u * c, y);
    SetF(base, self + 36u + 4u * c, g * xl);
  }
#endif
  return true;
}
}  // namespace n_8239A5D0

// ---------------------------------------------------------------------------------------------------------------------
// sub_8239AA98 - XAudio's level meter. r3 = the effect, r4 = the frame buffer; returns 0. Switches: 0x829490B0,
// 0x829489C8, the enable byte +12. With idx = +16: the slot +20 + 4 idx is set to 0.0 and, for each channel c, the
// square of ONE sample (the float at samples + 4 x channels + 1024 c: the original indexes by the channel count where a
// loop counter was meant) added 256 times (fmadds); idx + 1 modulo 12; +68 = sqrt(sum of the 12 slots / (3072 x
// channels)) (fadds in order, fdivs, fsqrt, frsp).
// Console samples (con4: 91 of 3277; con2 7 of 582): the chain through guest memory (the slot, idx, the sample pointer
// and the channel count reloaded from memory and the stack, byte-swapped, at each of the 256 x channels fmadds; 26 of
// 28 samples of the hottest window on the slot's reload, +0x2a8).
// The native: the chain in a register (a sample of +-0 adds nothing: skipped, the same bits), everything else once.
// Exactness: every byte as the original (the same fmadds chain and sums; the flush mode switched off as the generated
// statements do). r3 = 0.
// Declined: no buffer, no channels, idx >= 12, the samples it reads not one stretch of memory or over the effect's
// words +16 .. +72.
namespace n_8239AA98 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kN8239AA98) || !pgr3::Runs<S>()) [[unlikely]] return false;
  using namespace pgr3_fx;
  const uint32_t self = ctx.r3.u32;
  if (!detail::Straight(self, 72u)) [[unlikely]] return false;
  if (Off(base, 0x829489C8u) || Raw(base, self)[12] == 0) {
    ctx.r3.u64 = 0;
    return true;
  }
  Frame f;
  if (!GetFrame(base, ctx.r4.u32, f)) [[unlikely]] return false;
  const uint32_t nch = f.nch, idx = pgr3::LdW(base, self + 16u);
  if (nch == 0 || idx >= 12u) [[unlikely]] return false;
  const uint32_t x0 = f.samples + 4u * nch, span = 1024u * (nch - 1u) + 4u;
  if (!detail::Straight(x0, span) || !Apart(x0, span, self + 16u, 56u)) [[unlikely]] return false;
  ctx.fpscr.disableFlushMode();
  float acc = 0.0f;  // the 0.0 at 0x820DF9E8, stored into the slot first
  for (uint32_t c = 0; c < nch; ++c) {
    const float x = F(base, x0 + 1024u * c);
    if (x == 0.0f) continue;  // fmadds(+-0, +-0, acc) = acc (acc is never -0: it starts at +0 and only grows)
    for (uint32_t k = 0; k < 256; ++k) acc = Fmadds(x, x, acc);
  }
  SetF(base, self + 20u + 4u * idx, acc);
  pgr3::StW(base, self + 16u, idx + 1u == 12u ? 0u : idx + 1u);
  float sum = 0.0f;
  for (uint32_t k = 0; k < 12; ++k) sum = sum + F(base, self + 20u + 4u * k);
  const float q = sum / float(3072u * nch);
  SetF(base, self + 68u, float(std::sqrt(double(q))));
  ctx.r3.u64 = 0;
  return true;
}
}  // namespace n_8239AA98
