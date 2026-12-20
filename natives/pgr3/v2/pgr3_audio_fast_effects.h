// pgr3-nx (2026-12-16): faster forms of the Audio Worker's voice-effect natives (pgr3_hand_audio_fx.h). Included inside
// `namespace banjo::hand` after pgr3_hand_audio_fx.h; no #include lines (the tree's header has them). Each native here has
// the signature and the declines of the one it replaces, keeps that one beside it (PGR3_AUDIO_V2_ON(bit) false: the old
// native runs), and returns false where the old one does. Notes: notes.md in this folder.
//
// Bits: 5 8239D0E0, 6 8239A5D0, 7 823974B0, 8 8239AA98, 9 8239BCF8, then the new natives from 10.
//
// The common idea of the two recursive filters (8239D0E0, 8239A5D0): a block of four samples is one matrix-vector product
// y = M [x[-2] .. x[3]] + A y[-1] + B y[-2] with the whole filter folded into the columns (the FIR taps, the recursion's
// impulse response and the output gain g), so that per block of four there are 8 (6) multiply-adds on the vector pipe
// instead of 10 (7) plus the shuffles and the gain multiply, and the loop-carried chain is two multiply-adds at the end.
// The channels run in pairs, their two chains side by side (the coefficients are the effect's: one set for both).

#ifndef PGR3_AUDIO_V2_ON
#define PGR3_AUDIO_V2_ON(bit) (true)
#endif
#if defined(__aarch64__) && !defined(PGR3_FX2_NEON)
#define PGR3_FX2_NEON 1
#endif

namespace pgr3_fx2 {

// n fused multiply-adds acc = fmaf(x, x, acc), bit for bit, in a few jumps. Inside one binade of acc (ulp u) every step adds the
// same whole number d of ulps (the nearest integer to x^2 / u; a tie goes to the even neighbour, so after one step it is a
// constant too), so a run of steps that stays in the binade is one multiply. Anything outside the plain range (zero, subnormal,
// huge, inf, NaN, a negative acc) runs the single steps.
[[gnu::always_inline]] inline float RepeatSquare(float acc, float x, uint32_t n) {
  while (n != 0) {
    const uint32_t bits = std::bit_cast<uint32_t>(acc);
    const uint32_t ex = (bits >> 23) & 0xFFu;
    const double ax = std::fabs(double(x));
    if (ex < 30u || ex > 250u || (bits >> 31) != 0 || !(ax >= 0x1p-40 && ax <= 0x1p40)) [[unlikely]] {
      acc = std::fmaf(x, x, acc);
      --n;
      continue;
    }
    const double r = ax * ax * std::bit_cast<double>(uint64_t(0x3FF + 150 - ex) << 52);  // x^2 / u, u = 2^(ex - 150): exact
    if (r >= 16777216.0) [[unlikely]] {  // one step is more than the binade
      acc = std::fmaf(x, x, acc);
      --n;
      continue;
    }
    const double q = std::floor(r), fr = r - q;
    uint64_t a = (bits & 0x7FFFFFu) | 0x800000u;  // acc / u
    uint64_t d = uint64_t(q);
    if (fr > 0.5) {
      ++d;
    } else if (fr == 0.5) {
      if (a & 1u) {  // an odd acc: one plain step makes it even
        acc = std::fmaf(x, x, acc);
        --n;
        continue;
      }
      d += d & 1u;
    }
    if (d == 0) return acc;  // x^2 is under half an ulp of acc: acc stays
    uint64_t k = (0xFFFFFFull - a) / d;
    if (k > n) k = n;
    if (k == 0) [[unlikely]] {  // the next step leaves the binade
      acc = std::fmaf(x, x, acc);
      --n;
      continue;
    }
    a += k * d;
    n -= uint32_t(k);
    acc = std::bit_cast<float>((bits & 0xFF800000u) | uint32_t(a & 0x7FFFFFu));
  }
  return acc;
}

#if defined(PGR3_FX2_NEON)
// A float's magnitude in [2^-30, 2^30]: the range in which the filters' output gain can be folded into their columns
// and taken out of the stored state again (a gain outside it, zero, infinite or NaN: the old native runs).
[[gnu::always_inline]] inline bool GainOk(float g) {
  const float a = std::fabs(g);
  return a >= 0x1p-30f && a <= 0x1p30f;
}
#endif


#if defined(PGR3_FX2_NEON)
// One block of four samples of K channels (the biquad): the channels' statements alternate so that their chains overlap.
template <int K>
[[gnu::always_inline]] inline void BiqStep(const float32x4_t (&C)[6], float32x4_t Ac, float32x4_t Bc, uint8_t* const (&p4)[K],
                                           uint32_t blk, float32x4_t (&xp)[K], float32x4_t (&yp)[K]) {
  float32x4_t x[K], w[K];
  for (int k = 0; k < K; ++k) x[k] = pgr3::Ld4(p4[k] + 16u * blk);
  for (int k = 0; k < K; ++k) w[k] = vmulq_laneq_f32(C[0], xp[k], 2);
  for (int k = 0; k < K; ++k) w[k] = vfmaq_laneq_f32(w[k], C[1], xp[k], 3);
  for (int k = 0; k < K; ++k) w[k] = vfmaq_laneq_f32(w[k], C[2], x[k], 0);
  for (int k = 0; k < K; ++k) w[k] = vfmaq_laneq_f32(w[k], C[3], x[k], 1);
  for (int k = 0; k < K; ++k) w[k] = vfmaq_laneq_f32(w[k], C[4], x[k], 2);
  for (int k = 0; k < K; ++k) w[k] = vfmaq_laneq_f32(w[k], C[5], x[k], 3);
  for (int k = 0; k < K; ++k) w[k] = vfmaq_laneq_f32(w[k], Bc, yp[k], 2);
  for (int k = 0; k < K; ++k) w[k] = vfmaq_laneq_f32(w[k], Ac, yp[k], 3);
  for (int k = 0; k < K; ++k) {
    pgr3::St4(p4[k] + 16u * blk, w[k]);
    xp[k] = x[k];
    yp[k] = w[k];
  }
}
// One block of the first-order filter (columns for x[-1] .. x[3] and the recursion); first: block 0 (x[-1] column from px).
template <int K, bool kFirst>
[[gnu::always_inline]] inline void OnePoleStep(const float32x4_t (&C)[5], float32x4_t D, float32x4_t Ac,
                                               uint8_t* const (&p4)[K], uint32_t blk, const float (&px)[K],
                                               float32x4_t (&xp)[K], float32x4_t (&wp)[K]) {
  float32x4_t x[K], w[K];
  for (int k = 0; k < K; ++k) x[k] = pgr3::Ld4(p4[k] + 16u * blk);
  for (int k = 0; k < K; ++k) w[k] = kFirst ? vmulq_n_f32(D, px[k]) : vmulq_laneq_f32(C[0], xp[k], 3);
  for (int k = 0; k < K; ++k) w[k] = vfmaq_laneq_f32(w[k], C[1], x[k], 0);
  for (int k = 0; k < K; ++k) w[k] = vfmaq_laneq_f32(w[k], C[2], x[k], 1);
  for (int k = 0; k < K; ++k) w[k] = vfmaq_laneq_f32(w[k], C[3], x[k], 2);
  for (int k = 0; k < K; ++k) w[k] = vfmaq_laneq_f32(w[k], C[4], x[k], 3);
  for (int k = 0; k < K; ++k) w[k] = vfmaq_laneq_f32(w[k], Ac, wp[k], 3);
  for (int k = 0; k < K; ++k) {
    pgr3::St4(p4[k] + 16u * blk, w[k]);
    xp[k] = x[k];
    wp[k] = w[k];
  }
}
#endif

#if defined(PGR3_FX2_NEON)
// ---- 823974B0 (the 4-band compressor): per sample, per channel, stage 1 = four biquads (bands A, B, C, D) in the lanes of
// one vector, stage 2 = two biquads (A, B on stage 1's A and B outputs), the stage-2 pairs of TWO channels in one vector.
struct CompCoef {
  float32x4_t B0, B1, P, Q;   // stage 1: b0, b1, -a1, -a2 of the bands {A, B, C, D}
  float32x4_t C0, C1, P2, Q2;  // stage 2 for two channels: {A, B, A, B}
  float32x4_t G[2];            // the output gains of the pair's channels, lanes {A2, B2, C, D}
};
template <int K>
struct CompState {
  float32x4_t xp[K];          // the previous block's scaled input (lanes 2, 3: x[-2], x[-1])
  float32x4_t a1[K], a2[K];   // stage 1's outputs a[-1], a[-2], lanes {A, B, C, D}
  float32x4_t ab1, ab2, z1, z2;  // stage 2's FIR history (a[-1], a[-2] of A, B) and outputs z[-1], z[-2]; lanes {A, B} x channels
  float32x4_t e[K];           // the squares summed, lanes {A2, B2, C, D}
};
[[gnu::always_inline]] inline float32x4_t Pack2(float32x4_t a, float32x4_t b) { return vcombine_f32(vget_low_f32(a), vget_low_f32(b)); }
// One sample (lane N of the block's vectors) of K channels; the outputs: m (output terms o x G), aN / zN the stage outputs.
template <int K, int N>
[[gnu::always_inline]] inline void CompSample(const CompCoef& c, CompState<K>& s, const float32x4_t (&S)[K],
                                              const float32x4_t (&Y)[K], float32x4_t (&m)[K], float32x4_t (&aN)[K],
                                              float32x4_t& zN) {
  float32x4_t a[K];
  for (int k = 0; k < K; ++k) a[k] = vmulq_laneq_f32(c.B0, S[k], N);
  for (int k = 0; k < K; ++k) a[k] = vfmaq_laneq_f32(a[k], c.B1, Y[k], N);
  for (int k = 0; k < K; ++k) a[k] = vfmaq_f32(a[k], c.Q, s.a2[k]);
  for (int k = 0; k < K; ++k) a[k] = vfmaq_f32(a[k], c.P, s.a1[k]);
  const float32x4_t ab = Pack2(a[0], a[K - 1]);
  float32x4_t z = vmulq_f32(c.C0, vaddq_f32(ab, s.ab2));
  z = vfmaq_f32(z, c.C1, s.ab1);
  z = vfmaq_f32(z, c.Q2, s.z2);
  z = vfmaq_f32(z, c.P2, s.z1);
  float32x4_t o[K];
  o[0] = vcombine_f32(vget_low_f32(z), vget_high_f32(a[0]));
  if constexpr (K == 2) o[1] = vcombine_f32(vget_high_f32(z), vget_high_f32(a[1]));
  for (int k = 0; k < K; ++k) s.e[k] = vfmaq_f32(s.e[k], o[k], o[k]);
  for (int k = 0; k < K; ++k) m[k] = vmulq_f32(o[k], c.G[k]);
  for (int k = 0; k < K; ++k) {
    s.a2[k] = s.a1[k];
    s.a1[k] = a[k];
    aN[k] = a[k];
  }
  s.ab2 = s.ab1;
  s.ab1 = ab;
  s.z2 = s.z1;
  s.z1 = z;
  zN = z;
}
// A block of four samples. kLast: the four stage-1 vectors and the four z vectors of the block go to aL / zL (the windows).
template <int K, bool kLast>
[[gnu::always_inline]] inline void CompBlock(const CompCoef& c, CompState<K>& s, uint8_t* const (&p4)[K], uint32_t blk, float gin,
                                             float32x4_t (&aL)[K][4], float32x4_t (&zL)[4]) {
  float32x4_t X[K], S[K], Y[K];
  for (int k = 0; k < K; ++k) X[k] = vmulq_n_f32(pgr3::Ld4(p4[k] + 16u * blk), gin);
  for (int k = 0; k < K; ++k) S[k] = vaddq_f32(X[k], vextq_f32(s.xp[k], X[k], 2));
  for (int k = 0; k < K; ++k) Y[k] = vextq_f32(s.xp[k], X[k], 3);
  float32x4_t m[4][K], aN[4][K];
  float32x4_t zN[4];
  CompSample<K, 0>(c, s, S, Y, m[0], aN[0], zN[0]);
  CompSample<K, 1>(c, s, S, Y, m[1], aN[1], zN[1]);
  CompSample<K, 2>(c, s, S, Y, m[2], aN[2], zN[2]);
  CompSample<K, 3>(c, s, S, Y, m[3], aN[3], zN[3]);
  for (int k = 0; k < K; ++k)
    pgr3::St4(p4[k] + 16u * blk, vpaddq_f32(vpaddq_f32(m[0][k], m[1][k]), vpaddq_f32(m[2][k], m[3][k])));
  for (int k = 0; k < K; ++k) s.xp[k] = X[k];
  if constexpr (kLast) {
    for (int n = 0; n < 4; ++n) {
      zL[n] = zN[n];
      for (int k = 0; k < K; ++k) aL[k][n] = aN[n][k];
    }
  }
}
#endif

}  // namespace pgr3_fx2

// ---------------------------------------------------------------------------------------------------------------------
// 8239D0E0, the biquad low-pass: see n_8239D0E0 above (this file's header comment, and notes.md).
//   With p = -a1, q = -a2 (the original's fneg'd coefficients) and h the impulse response of 1 / (1 - p z^-1 - q z^-2)
//   (h0 = 1, h1 = p, h(k) = p h(k-1) + q h(k-2)), a block of four outputs w = g y is
//     w_i = sum over m = -2..3 of C[m][i] x[m]  +  h(i+1) w[-1]  +  q h(i) w[-2]          (i = 0..3)
//   where C[m][i] = g * (b0 h(i-m) + b1 h(i-m-1) + b0 h(i-m-2)) restricted to the taps j = 0..i of the block (the taps of
//   x[-2], x[-1] that reach back into the previous block are the columns m = -2, -1). The recursion runs on w = g y
//   (the same recurrence); the stored y[n-1], y[n-2] are w / g again at the end (g in [2^-30, 2^30]: else the old
//   native). The coefficients are computed in double and rounded once.
namespace n_8239D0E0_v2 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
#if !defined(PGR3_FX2_NEON)
  return n_8239D0E0::Native<S>(ctx, base, s);
#else
  if (!PGR3_AUDIO_V2_ON(5)) return n_8239D0E0::Native<S>(ctx, base, s);
  if (!On(kN8239D0E0) || !pgr3::Runs<S>()) [[unlikely]] return false;
  using namespace pgr3_fx;
  const uint32_t self = ctx.r3.u32, sp = ctx.r1.u32;
  if (!detail::Straight(self, 340u) || !detail::Straight(sp + 20u, 4u)) [[unlikely]] return false;
  const uint8_t* const obj = Raw(base, self);
  if (!(::banjo::renut_gpu::g_pgr3_ks_mode & 128)) [[likely]] __builtin_prefetch(obj + 340, 0, 2);
  Frame f;
  if (!Off(base, 0x829489D3u) && obj[12] != 0) {
    if (!GetFrame(base, ctx.r4.u32, f) || obj[13] != 0 || f.nch > 6u) [[unlikely]] return false;
    if (f.nch && ((f.samples & 15u) || !detail::Straight(f.samples, 1024u * f.nch) ||
                  !Apart(f.samples, 1024u * f.nch, self, 340u))) [[unlikely]]
      return false;
  }
  const uint32_t nch = f.nch;
  const float g = F(base, self + 28u);
  if (nch != 0 && !pgr3_fx2::GainOk(g)) [[unlikely]] return n_8239D0E0::Native<S>(ctx, base, s);
  StackW(base, sp + 20u, self);  // stw r31,212(r1) after stwu r1,-192(r1)
  ctx.r3.u64 = 0;
  if (nch == 0) return true;
  const double p = -double(F(base, self + 36u)), q = -double(F(base, self + 40u));
  const double b0 = F(base, self + 44u), b1 = F(base, self + 48u), dg = g;
  ::banjo::hot::Card(base, f.samples, 1024u * nch);
  ::banjo::hot::Card(base, self + 52u, 16u * nch);
  ::banjo::hot::Card(base, self + 148u, 16u * nch);
  ::banjo::hot::Card(base, self + 244u, 16u * nch);
  // h0..h4, then the columns (x[-2], x[-1], x[0..3]) and the two recursion columns.
  double h[5] = {1.0, p, 0, 0, 0};
  for (int k = 2; k < 5; ++k) h[k] = p * h[k - 1] + q * h[k - 2];
  double col[6][4] = {};  // col[m + 2][i]
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j <= i; ++j) {
      col[j + 2][i] += b0 * h[i - j];
      col[j + 1][i] += b1 * h[i - j];
      col[j][i] += b0 * h[i - j];
    }
  float32x4_t C[6];
  for (int m = 0; m < 6; ++m) {
    const float t[4] = {float(dg * col[m][0]), float(dg * col[m][1]), float(dg * col[m][2]), float(dg * col[m][3])};
    C[m] = vld1q_f32(t);
  }
  const float ta[4] = {float(h[1]), float(h[2]), float(h[3]), float(h[4])};
  const float tb[4] = {float(q), float(q * h[1]), float(q * h[2]), float(q * h[3])};
  const float32x4_t Ac = vld1q_f32(ta), Bc = vld1q_f32(tb);
  uint32_t c = 0;
  // Two channels at a time (their chains interleaved), then the odd one.
  auto run = [&]<int K>(std::integral_constant<int, K>) {
    uint8_t* p4[K];
    uint8_t *xw[K], *y1w[K], *y2w[K];
    float32x4_t xp[K], yp[K];
    for (int k = 0; k < K; ++k) {
      xw[k] = Raw(base, self + 52u + 16u * (c + k));
      y1w[k] = Raw(base, self + 148u + 16u * (c + k));
      y2w[k] = Raw(base, self + 244u + 16u * (c + k));
      p4[k] = Raw(base, f.samples + 1024u * (c + k));
      xp[k] = pgr3::Ld4(xw[k]);
      const float t[4] = {0.0f, 0.0f, g * GetF(y2w[k] + 12), g * GetF(y1w[k] + 12)};
      yp[k] = vld1q_f32(t);
    }
    // Two blocks a trip: the carried vectors swap registers without copies.
    // Four blocks a trip (one cache line a channel): the line four lines on is asked for first (the rows come from the mixer's
    // stores a few microseconds earlier; the profile has the loop at about 40 cycles a block, not the 13 of its chain).
    const bool ahead = !(::banjo::renut_gpu::g_pgr3_ks_mode & 128);
    for (uint32_t blk = 0; blk < 64; blk += 4) {
      if (ahead)
        for (int k = 0; k < K; ++k) __builtin_prefetch(p4[k] + 16u * blk + 256u, 1);
      pgr3_fx2::BiqStep<K>(C, Ac, Bc, p4, blk, xp, yp);
      pgr3_fx2::BiqStep<K>(C, Ac, Bc, p4, blk + 1, xp, yp);
      pgr3_fx2::BiqStep<K>(C, Ac, Bc, p4, blk + 2, xp, yp);
      pgr3_fx2::BiqStep<K>(C, Ac, Bc, p4, blk + 3, xp, yp);
    }
    for (int k = 0; k < K; ++k) {
      pgr3::St4(xw[k], xp[k]);
      pgr3::St4(y1w[k], vdupq_n_f32(vgetq_lane_f32(yp[k], 3) / g));
      pgr3::St4(y2w[k], vdupq_n_f32(vgetq_lane_f32(yp[k], 2) / g));
    }
    c += K;
  };
  for (; c + 2 <= nch;) run(std::integral_constant<int, 2>{});
  if (c < nch) run(std::integral_constant<int, 1>{});
  return true;
#endif
}
}  // namespace n_8239D0E0_v2

// ---------------------------------------------------------------------------------------------------------------------
// 8239A5D0, the first-order filter. y[n] = (x[n] + x[n-1]) bg + a y[n-1], the sample becomes o y (block 0: the first
// term is (g x0 + px) b). On w = o y: w_i = sum over m = -1..3 of C[m][i] x[m] + a^(i+1) w[-1], C[m][i] = o bg (a^(i-m)
// [m >= 0] + a^(i-m-1)); in block 0 the column of x[-1] is o b a^i applied to px (px = g x[-1] is what the state holds).
namespace n_8239A5D0_v2 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
#if !defined(PGR3_FX2_NEON)
  return n_8239A5D0::Native<S>(ctx, base, s);
#else
  if (!PGR3_AUDIO_V2_ON(6)) return n_8239A5D0::Native<S>(ctx, base, s);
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
  const uint32_t nch = f.nch;
  const float g = F(base, self + 16u), o = F(base, self + 24u), b = F(base, self + 28u), a = F(base, self + 32u);
  if (nch != 0 && !pgr3_fx2::GainOk(o)) [[unlikely]] return n_8239A5D0::Native<S>(ctx, base, s);
  ctx.r3.u64 = 0;
  if (nch == 0) return true;
  const float bg = b * g;  // fmuls f12,f10,f11
  ::banjo::hot::Card(base, f.samples, 1024u * nch);
  ::banjo::hot::Card(base, self + 36u, 4u * nch);
  ::banjo::hot::Card(base, self + 60u, 4u * nch);
  const double da = a, dobg = double(o) * double(bg), dob = double(o) * double(b);
  double pw[5] = {1.0, da, da * da, da * da * da, da * da * da * da};
  double col[5][4] = {};  // col[m + 1][i]
  for (int i = 0; i < 4; ++i) {
    col[0][i] = dobg * pw[i];  // x[-1]: v0
    for (int j = 0; j <= i; ++j) {
      col[j + 1][i] += dobg * pw[i - j];  // x[j] in v(j)
      if (j + 1 <= i) col[j + 1][i] += dobg * pw[i - j - 1];  // x[j] in v(j+1)
    }
  }
  float32x4_t C[5];
  for (int m = 0; m < 5; ++m) {
    const float t[4] = {float(col[m][0]), float(col[m][1]), float(col[m][2]), float(col[m][3])};
    C[m] = vld1q_f32(t);
  }
  const float td[4] = {float(dob * pw[0]), float(dob * pw[1]), float(dob * pw[2]), float(dob * pw[3])};
  const float32x4_t D = vld1q_f32(td);
  const float ta[4] = {float(pw[1]), float(pw[2]), float(pw[3]), float(pw[4])};
  const float32x4_t Ac = vld1q_f32(ta);
  const bool ahead = !(::banjo::renut_gpu::g_pgr3_ks_mode & 128);
  uint32_t c = 0;
  auto run = [&]<int K>(std::integral_constant<int, K>) {
    uint8_t* p4[K];
    float32x4_t xp[K], wp[K];
    float px[K];
    for (int k = 0; k < K; ++k) {
      p4[k] = Raw(base, f.samples + 1024u * (c + k));
      px[k] = F(base, self + 36u + 4u * (c + k));
      wp[k] = vdupq_n_f32(o * F(base, self + 60u + 4u * (c + k)));
    }
    pgr3_fx2::OnePoleStep<K, true>(C, D, Ac, p4, 0, px, xp, wp);
    // 63 blocks: three a trip (the carried vectors rotate through three registers without copies).
    for (uint32_t blk = 1; blk < 64; blk += 3) {
      if (ahead)
        for (int k = 0; k < K; ++k) __builtin_prefetch(p4[k] + 16u * blk + 192);
      pgr3_fx2::OnePoleStep<K, false>(C, D, Ac, p4, blk, px, xp, wp);
      pgr3_fx2::OnePoleStep<K, false>(C, D, Ac, p4, blk + 1, px, xp, wp);
      pgr3_fx2::OnePoleStep<K, false>(C, D, Ac, p4, blk + 2, px, xp, wp);
    }
    for (int k = 0; k < K; ++k) {
      SetF(base, self + 60u + 4u * (c + k), vgetq_lane_f32(wp[k], 3) / o);
      SetF(base, self + 36u + 4u * (c + k), g * vgetq_lane_f32(xp[k], 3));
    }
    c += K;
  };
  for (; c + 2 <= nch;) run(std::integral_constant<int, 2>{});
  if (c < nch) run(std::integral_constant<int, 1>{});
  return true;
#endif
}
}  // namespace n_8239A5D0_v2

// ---------------------------------------------------------------------------------------------------------------------
// 823974B0, the 4-band crossover compressor (n_823974B0 above has the semantics). Same declines, same state words; the samples
// and the band energies are computed another way: per sample the FIR sums x[n] + x[n-2] are formed once per block (vector add
// of the block and its shift), stage 2 of two channels runs in the four lanes of one vector.
namespace n_823974B0_v2 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
#if !defined(PGR3_FX2_NEON)
  return n_823974B0::Native<S>(ctx, base, s);
#else
  if (!PGR3_AUDIO_V2_ON(7)) return n_823974B0::Native<S>(ctx, base, s);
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
  static constexpr uint32_t kBandFlag[4] = {0x829489A0u, 0x829489A8u, 0x829489B0u, 0x829489B8u};
  float gain[4], gstep[4];
  for (uint32_t b = 0; b < 4; ++b) {
    const float lv = cf(76u + 4u * b), gnow = cf(296u + 4u * b), gold = cf(312u + 4u * b);
    gain[b] = pgr3::LdB(base, kBandFlag[b]) != 0 ? lv * gold : 0.0f;
    const float d = gnow - gold;
    const float dl = d * lv;
    gstep[b] = dl * 0x1p-8f;
  }
  const float gin = cf(1312u);
  const float s1b0[4] = {cf(424), cf(428), cf(364), cf(432)}, s1b1[4] = {cf(436), cf(440), cf(376), cf(444)};
  const float s1p[4] = {-cf(400), -cf(404), -cf(340), -cf(408)}, s1q[4] = {-cf(412), -cf(416), -cf(352), -cf(420)};
  const float s2b0[2] = {cf(368), cf(372)}, s2b1[2] = {cf(380), cf(384)};
  const float s2p[2] = {-cf(344), -cf(348)}, s2q[2] = {-cf(356), -cf(360)};
  static constexpr uint32_t kWin[9] = {28, 34, 40, 46, 52, 58, 64, 70, 76};
  ::banjo::hot::Card(base, smp, 1024u * nch);
  for (uint32_t k = 0; k < 9; ++k) ::banjo::hot::Card(base, self + 16u * kWin[k], 16u * nch);
  pgr3_fx2::CompCoef cc;
  cc.B0 = vld1q_f32(s1b0);
  cc.B1 = vld1q_f32(s1b1);
  cc.P = vld1q_f32(s1p);
  cc.Q = vld1q_f32(s1q);
  {
    const float c0[4] = {s2b0[0], s2b0[1], s2b0[0], s2b0[1]}, c1[4] = {s2b1[0], s2b1[1], s2b1[0], s2b1[1]};
    const float p2[4] = {s2p[0], s2p[1], s2p[0], s2p[1]}, q2[4] = {s2q[0], s2q[1], s2q[0], s2q[1]};
    cc.C0 = vld1q_f32(c0);
    cc.C1 = vld1q_f32(c1);
    cc.P2 = vld1q_f32(p2);
    cc.Q2 = vld1q_f32(q2);
  }
  float32x4_t etot = vdupq_n_f32(0.0f);
  uint32_t ch = 0;
  auto run = [&]<int K>(std::integral_constant<int, K>) {
    uint8_t* p4[K];
    pgr3_fx2::CompState<K> st;
    float gv[K][4];
    for (int k = 0; k < K; ++k) {
      const uint32_t c = ch + k;
      auto win = [&](uint32_t w) { return ob + 16u * (w + c); };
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
      p4[k] = Raw(base, smp + 1024u * c);
      st.xp[k] = vld1q_f32(wx);
      st.a1[k] = V4(wa[3], wb[3], wc[3], wd[3]);
      st.a2[k] = V4(wa[2], wb[2], wc[2], wd[2]);
      st.e[k] = vdupq_n_f32(0.0f);
      if (k == 0) {
        st.ab1 = V4(wa2[3], wb2[3], wa2[3], wb2[3]);
        st.ab2 = V4(wa2[2], wb2[2], wa2[2], wb2[2]);
        st.z1 = V4(wza[3], wzb[3], wza[3], wzb[3]);
        st.z2 = V4(wza[2], wzb[2], wza[2], wzb[2]);
      } else {
        st.ab1 = vsetq_lane_f32(wa2[3], vsetq_lane_f32(wb2[3], st.ab1, 3), 2);
        st.ab2 = vsetq_lane_f32(wa2[2], vsetq_lane_f32(wb2[2], st.ab2, 3), 2);
        st.z1 = vsetq_lane_f32(wza[3], vsetq_lane_f32(wzb[3], st.z1, 3), 2);
        st.z2 = vsetq_lane_f32(wza[2], vsetq_lane_f32(wzb[2], st.z2, 3), 2);
      }
      // The output gains of this channel (lanes {A2, B2, C, D}), then the step for the next one.
      gv[k][0] = gain[1];
      gv[k][1] = gain[2];
      gv[k][2] = gain[0];
      gv[k][3] = gain[3];
      if (nch >= 6u) {
        if (c == 3) gv[k][0] = gv[k][1] = gv[k][3] = 0.0f;
        else gv[k][2] = 0.0f;
      }
      cc.G[k] = vld1q_f32(gv[k]);
      for (uint32_t b = 0; b < 4; ++b) gain[b] = gain[b] + gstep[b];
    }
    if constexpr (K == 1) {
      st.ab1 = vcombine_f32(vget_low_f32(st.ab1), vget_low_f32(st.ab1));
      st.ab2 = vcombine_f32(vget_low_f32(st.ab2), vget_low_f32(st.ab2));
      st.z1 = vcombine_f32(vget_low_f32(st.z1), vget_low_f32(st.z1));
      st.z2 = vcombine_f32(vget_low_f32(st.z2), vget_low_f32(st.z2));
    }
    float32x4_t aL[K][4], zL[4];
    const bool ahead = !(::banjo::renut_gpu::g_pgr3_ks_mode & 128);
    for (uint32_t blk = 0; blk < 63; ++blk) {
      if (ahead && (blk & 3u) == 0u)
        for (int k = 0; k < K; ++k) __builtin_prefetch(p4[k] + 16u * blk + 256u, 1);
      pgr3_fx2::CompBlock<K, false>(cc, st, p4, blk, gin, aL, zL);
    }
    pgr3_fx2::CompBlock<K, true>(cc, st, p4, 63, gin, aL, zL);
    for (int k = 0; k < K; ++k) {
      const uint32_t c = ch + k;
      auto win = [&](uint32_t w) { return ob + 16u * (w + c); };
      const float32x4_t t0 = vtrn1q_f32(aL[k][0], aL[k][1]), t1 = vtrn2q_f32(aL[k][0], aL[k][1]);
      const float32x4_t t2 = vtrn1q_f32(aL[k][2], aL[k][3]), t3 = vtrn2q_f32(aL[k][2], aL[k][3]);
      const float32x4_t ya = vcombine_f32(vget_low_f32(t0), vget_low_f32(t2));
      const float32x4_t yb = vcombine_f32(vget_low_f32(t1), vget_low_f32(t3));
      const float32x4_t yc = vcombine_f32(vget_high_f32(t0), vget_high_f32(t2));
      const float32x4_t yd = vcombine_f32(vget_high_f32(t1), vget_high_f32(t3));
      // z windows: lanes {A0, B0, A1, B1} over the four samples.
      const float32x4_t u0 = vtrn1q_f32(zL[0], zL[1]), u1 = vtrn2q_f32(zL[0], zL[1]);
      const float32x4_t u2 = vtrn1q_f32(zL[2], zL[3]), u3 = vtrn2q_f32(zL[2], zL[3]);
      const float32x4_t za = k == 0 ? vcombine_f32(vget_low_f32(u0), vget_low_f32(u2)) : vcombine_f32(vget_high_f32(u0), vget_high_f32(u2));
      const float32x4_t zb = k == 0 ? vcombine_f32(vget_low_f32(u1), vget_low_f32(u3)) : vcombine_f32(vget_high_f32(u1), vget_high_f32(u3));
      pgr3::St4(win(28), st.xp[k]);
      pgr3::St4(win(34), ya);
      pgr3::St4(win(40), yb);
      pgr3::St4(win(46), yc);
      pgr3::St4(win(52), ya);
      pgr3::St4(win(58), za);
      pgr3::St4(win(64), yb);
      pgr3::St4(win(70), zb);
      pgr3::St4(win(76), yd);
      etot = vaddq_f32(etot, st.e[k]);
    }
    ch += K;
  };
  for (; ch + 2 <= nch;) run(std::integral_constant<int, 2>{});
  if (ch < nch) run(std::integral_constant<int, 1>{});
  float energy[4];
  vst1q_f32(energy, etot);
  // The ring slot {C, A, B, D} and its index; the gains (once a call): as the current native.
  const uint32_t slot = self + 104u + (idx << 4);
  const float eq[4] = {energy[2], energy[0], energy[1], energy[3]};
  Put4(Raw(base, slot), eq);
  ::banjo::hot::Card(base, slot, 16u);
  pgr3::StW(base, self + 1316u, idx + 1u == 12u ? 0u : idx + 1u);
  const float sc = float(double(f.w1)) * 0x1p-8f;
  const float inv = 1.0f / (float(nch) * 3072.0f);
  const float flt_min = std::bit_cast<float>(0x00800000u);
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
#endif
}
}  // namespace n_823974B0_v2

// ---------------------------------------------------------------------------------------------------------------------
// 8239AA98, the level meter (n_8239AA98 above has the semantics; EXACT: every byte as the original's). The serial chain of
// 256 x channels fused multiply-adds of the same square is computed by pgr3_fx2::RepeatSquare (binade jumps), the rest as the
// current native.
namespace n_8239AA98_v2 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_AUDIO_V2_ON(8)) return n_8239AA98::Native<S>(ctx, base, s);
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
  float acc = 0.0f;
  for (uint32_t c = 0; c < nch; ++c) {
    const float x = F(base, x0 + 1024u * c);
    if (x == 0.0f) continue;
    acc = pgr3_fx2::RepeatSquare(acc, x, 256u);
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
}  // namespace n_8239AA98_v2

// ---------------------------------------------------------------------------------------------------------------------
// 8239A990 (NEW native; no earlier one): XAudio's peak meter. r3 = the effect, r4 = the frame buffer; returns 0. Switches:
// 0x829490B0, 0x829489C7, the enable byte +12. For each channel c (the buffer's channel count, at least 1; the original's test is
// signed) and each of its 256 samples x (samples + 1024 c): peak = (peak > |x|) ? peak : |x|, the peak being the float at +16,
// stored back (its card marked) after every sample. Console samples (stand_sdk3b: 79 of 8,588 on the Audio Worker): the scalar
// loop, a compare and a branch and a carded store a sample.
// The native: the same peak in one pass over 64 vectors a channel: the absolute values' bit patterns as unsigned integers order
// like the floats (denormals included), so the peak is an unsigned maximum; the old peak counts only where it is positive
// and not a NaN (the rule replaces anything else by the first sample). A sample that is a NaN (the rule forgets a NaN at the next
// sample) sends the call to the scalar loop in the original's order. One store of the result, one card.
// Exact: every guest byte, r3 = 0, and the flush mode off as the original leaves it. Declined: no buffer, a range that is not one
// stretch of memory or touches the effect's words +12 .. +20.
namespace n_8239A990_v2 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_AUDIO_V2_ON(10) || !pgr3::Runs<S>()) [[unlikely]] return false;
  using namespace pgr3_fx;
  const uint32_t self = ctx.r3.u32;
  if (!detail::Straight(self, 20u)) [[unlikely]] return false;
  if (Off(base, 0x829489C7u) || Raw(base, self)[12] == 0) {
    ctx.r3.u64 = 0;
    return true;
  }
  Frame f;
  if (!GetFrame(base, ctx.r4.u32, f)) [[unlikely]] return false;
  const uint32_t nch = f.nch;
  if (nch == 0) {
    ctx.r3.u64 = 0;
    return true;
  }
  const uint32_t span = 1024u * (nch - 1u) + 1024u;
  if (!detail::Straight(f.samples, span) || !Apart(f.samples, span, self + 12u, 8u)) [[unlikely]] return false;
  ctx.fpscr.disableFlushMode();
  const uint32_t w0 = pgr3::LdW(base, self + 16u);
  uint32_t best = (w0 >> 31) != 0 || (w0 & 0x7FFFFFFFu) > 0x7F800000u ? 0u : w0;
  bool nan = false;
#if defined(PGR3_FX2_NEON)
  {
    uint32x4_t m = vdupq_n_u32(0), n = vdupq_n_u32(0);
    const uint32x4_t mask = vdupq_n_u32(0x7FFFFFFFu);
    for (uint32_t c = 0; c < nch; ++c) {
      const uint8_t* const p = Raw(base, f.samples + 1024u * c);
      for (uint32_t i = 0; i < 1024; i += 64) {
        const uint32x4_t a = vandq_u32(vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(p + i))), mask);
        const uint32x4_t b = vandq_u32(vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(p + i + 16))), mask);
        const uint32x4_t d = vandq_u32(vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(p + i + 32))), mask);
        const uint32x4_t e = vandq_u32(vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(p + i + 48))), mask);
        m = vmaxq_u32(m, vmaxq_u32(vmaxq_u32(a, b), vmaxq_u32(d, e)));
      }
    }
    (void)n;
    const uint32_t top = vmaxvq_u32(m);
    nan = top > 0x7F800000u;
    if (top > best) best = top;
  }
#else
  for (uint32_t c = 0; c < nch && !nan; ++c) {
    const uint8_t* const p = Raw(base, f.samples + 1024u * c);
    for (uint32_t i = 0; i < 256; ++i) {
      uint32_t w;
      std::memcpy(&w, p + 4 * i, 4);
      w = __builtin_bswap32(w) & 0x7FFFFFFFu;
      if (w > 0x7F800000u) nan = true;
      if (w > best) best = w;
    }
  }
#endif
  float peak;
  if (!nan) {
    peak = std::bit_cast<float>(best);
  } else {  // the original's order, a NaN forgotten at the next sample
    double f0 = double(std::bit_cast<float>(w0));
    for (uint32_t c = 0; c < nch; ++c) {
      const uint8_t* const p = Raw(base, f.samples + 1024u * c);
      for (uint32_t i = 0; i < 256; ++i) {
        const double a = std::fabs(double(GetF(p + 4 * i)));
        if (!(f0 > a)) f0 = a;
      }
    }
    peak = float(f0);
  }
  pgr3::StW(base, self + 16u, std::bit_cast<uint32_t>(peak));
  ctx.r3.u64 = 0;
  return true;
}
}  // namespace n_8239A990_v2
