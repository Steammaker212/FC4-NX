// pgr4_fast_crt.h, part 1: pow (sub_828D92F0), a hand-written fast path in front of the converted native.
// Included by pgr4_fast_crt.h only (the namespaces and macros are opened there).

namespace pgr4fast {

// The words of the image at 0x82242658 (pow's tables and constants), index = (address - 0x82242658) / 8. test/ checks every
// entry against the image at run time.
constexpr uint64_t kPowT[43] = {
    0x0000000000000000ull, 0x3FF0000000000000ull, 0x3FEEA4AFA2A490DAull, 0x3FED5818DCFBA487ull, 0x3FEC199BDD85529Cull,
    0x3FEAE89F995AD3ADull, 0x3FE9C49182A3F090ull, 0x3FE8ACE5422AA0DBull, 0x3FE7A11473EB0187ull, 0x3FE6A09E667F3BCDull,
    0x3FE5AB07DD485429ull, 0x3FE4BFDAD5362A27ull, 0x3FE3DEA64C123422ull, 0x3FE306FE0A31B715ull, 0x3FE2387A6E756238ull,
    0x3FE172B83C7D517Bull, 0x3FE0B5586CF9890Full, 0x3FE0000000000000ull, 0x0000000000000000ull, 0xBC8EA00000000000ull,
    0x3C71100000000000ull, 0x3C6C600000000000ull, 0xBC74100000000000ull, 0x3C86300000000000ull, 0x3C7AE00000000000ull,
    0x3C89B00000000000ull, 0x3C88A80000000000ull, 0x3FF71547652B82FEull, 0x3FDC551D94AE0BF8ull, 0x3FB555555555554Dull,
    0x3F899999999E080Eull, 0x3F6249242E278DACull, 0x3F3C78FDDB4AFC28ull, 0x3FE62E42FEFA39EFull, 0x3FCEBFBDFF82C4CEull,
    0x3FAC6B08D703026Dull, 0x3F83B2AB6E131D98ull, 0x3F55D87E18D7CD9Full, 0x3F242F7AE0384C74ull, 0x3EEF4EDDE392CC80ull,
    0x40E4000000000000ull, 0xC0E3FC0000000000ull, 0x4060000000000000ull};
constexpr uint64_t kPowYLimit = 0x4415AF1D78B58C40ull;  // the double at 0x82A7E920: |y| above it is the original's overflow / underflow exit

[[gnu::always_inline]] inline double Dbl(uint64_t b) { return std::bit_cast<double>(b); }
[[gnu::always_inline]] inline uint64_t Bits(double d) { return std::bit_cast<uint64_t>(d); }
[[gnu::always_inline]] inline void Put32(uint8_t* base, uint32_t a, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 4);
}
[[gnu::always_inline]] inline void Put64(uint8_t* base, uint32_t a, uint64_t v) {
  v = __builtin_bswap64(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 8);
}

// sub_828D90F8, the integer classifier: r3 = 2 (even integer), 1 (odd integer), 0 (not an integer or a denormal);
// f13 is written only on the paths that reach the halving test.
struct PowCls {
  uint32_t r3;
  bool f13set;
  double f13;
};
[[gnu::always_inline]] inline PowCls PowClassify(double v) {
  const uint64_t b = Bits(v);
  const uint32_t hi = uint32_t(b >> 48);
  if ((hi & 0x7FF0u) == 0 && (b & 0xFFFFFFFFFFFFFull) != 0) return {0, false, 0.0};
  double f0 = double(::rex::ppc::fctid(v));
  if (!(f0 == v)) return {0, false, 0.0};
  f0 = v * 0.5;
  const double f13 = double(::rex::ppc::fctid(f0));
  return {f13 == f0 ? 2u : 1u, true, f13};
}

// The original's frame words, written once each when the call is taken.
struct PowStores {
  uint32_t S0, F;
  uint64_t xb, yb;
  bool pro = true;
  // extras
  bool ex = false;
  uint64_t f31b = 0, resb = 0;
  uint32_t e1 = 0, iword = 0, diff = 0;
  bool hasDiff = false;
  bool hasF16 = false, hasY16 = false;
};

template <class S>
[[gnu::always_inline]] inline bool PowCommit(uint8_t* base, S& s, PPCContext& ctx, const PowStores& w) {
  const uint32_t S0 = w.S0, F = w.F;
  // prologue: lr word, the two dead saves, the back chain, the spills of x and y
  if (!s.Note(S0 - 24u, 20u) || !s.Note(F, 4u) || !s.Note(S0 + 16u, 16u)) [[unlikely]] return false;
  Put64(base, S0 - 24u, 0);
  Put64(base, S0 - 16u, 0);
  Put32(base, S0 - 8u, uint32_t(ctx.lr));
  Put32(base, F, S0);
  Put64(base, S0 + 16u, w.xb);
  Put64(base, S0 + 24u, w.yb);
  if (w.hasY16) {
    if (!s.Note(F + 16u, 8u)) [[unlikely]] return false;
    Put64(base, F + 16u, w.yb);
  }
  if (w.ex) {
    if (!s.Note(F - 16u, 16u) || !s.Note(F + 16u, 8u) || !s.Note(F + 80u, 4u) || !s.Note(F + 88u, w.hasDiff ? 8u : 4u)) [[unlikely]] return false;
    Put64(base, F - 16u, w.resb);
    Put64(base, F - 8u, w.xb);
    Put64(base, F + 16u, w.f31b);
    Put32(base, F + 80u, w.e1);
    Put32(base, F + 88u, w.iword);
    if (w.hasDiff) Put32(base, F + 92u, w.diff);
    ::banjo::hot::Card(base, F + 80u, 4u);
    ::banjo::hot::Card(base, F + 88u, 4u);
  }
  return true;
}

}  // namespace pgr4fast

// sub_828D92F0 - pow(x = f1, y = f2). Fast paths (exact: registers, the frame words, the flush mode as the original) for
//   y = 0; x = +-0 with y > 0; x > 0 normal with a finite y of at most 1e20: the squaring path (x and y integers, 0 < y <= 128)
//   and the general table path whose index difference is not 1. Everything else (NaN, infinities, denormal or negative x,
//   x = 0 with y < 0, the log branch, overflow / underflow) goes to the converted native of this week unchanged.
// Stats: 2400 taken general, 2401 taken squaring, 2402 taken x = 0, 2403 taken y = 0, 2410 NaN, 2411 r1 / stack straddle,
//   2412 infinity exponent field, 2413 negative x, 2414 denormal x, 2415 |y| > 1e20, 2416 log branch taken (counted, not declined), 2417 overflow / underflow
//   exit, 2418 x = 0 with y < 0, 2419 table index out of range, 2420 whole call declined by the converted native too.
namespace n_828D92F0_v2 {
using namespace pgr4fast;

template <class S>
[[gnu::noinline]] inline bool Fast(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  const uint32_t S0 = ctx.r1.u32;
  if (ctx.r1.u64 >> 32) [[unlikely]] { PGR4_FAST_STAT(2411); return false; }
  const double x = ctx.f1.f64, y = ctx.f2.f64;
  if (x != x || y != y) [[unlikely]] { PGR4_FAST_STAT(2410); return false; }
  if (!sdkfmt::Straight(S0 - 192u, 224u)) [[unlikely]] { PGR4_FAST_STAT(2411); return false; }
  ctx.fpscr.disableFlushMode();
  const uint64_t xb = Bits(x), yb = Bits(y);
  PowStores w;
  w.S0 = S0;
  w.F = S0 - 176u;
  w.xb = xb;
  w.yb = yb;
  if (y == 0.0) {
    if (!PowCommit(base, s, ctx, w)) [[unlikely]] return true;
    ctx.f1.f64 = 1.0;
    ctx.lr = uint32_t(ctx.lr);
    PGR4_FAST_STAT(2403);
    return true;
  }
  if (x == 0.0) {
    if (y < 0.0) [[unlikely]] { PGR4_FAST_STAT(2418); return false; }
    const PowCls c = PowClassify(y);
    w.hasY16 = true;
    if (!PowCommit(base, s, ctx, w)) [[unlikely]] return true;
    ctx.r3.u64 = c.r3;
    if (c.f13set) ctx.f13.f64 = c.f13;
    ctx.f1.f64 = c.r3 == 1 ? x : 0.0;
    ctx.lr = uint32_t(ctx.lr);
    PGR4_FAST_STAT(2402);
    return true;
  }
  const uint32_t xh = uint32_t(xb >> 48), yh = uint32_t(yb >> 48);
  if ((xh & 0x7FF0u) == 0x7FF0u || (yh & 0x7FF0u) == 0x7FF0u) [[unlikely]] { PGR4_FAST_STAT(2412); return false; }
  if (x < 0.0) [[unlikely]] { PGR4_FAST_STAT(2413); return false; }
  if ((xh & 0x7FF0u) == 0) [[unlikely]] { PGR4_FAST_STAT(2414); return false; }
  const double ay = std::fabs(y);
  if (ay > Dbl(kPowYLimit)) [[unlikely]] { PGR4_FAST_STAT(2415); return false; }
  // frexp(x): m in [0.5, 1) with x's sign (x > 0 here), exponent e1 - the registers it leaves
  const int64_t e1 = int64_t((xh >> 4) & 0x7FFu) - 1022;
  const uint64_t mb = (xb & 0x800FFFFFFFFFFFFFull) | 0x3FE0000000000000ull;
  double f29 = Dbl(mb);
  uint64_t r3 = ctx.r3.u64, r4, r7 = xh, r8 = xh, r9 = uint64_t(e1), r10 = ctx.r10.u64;
  double f8 = ctx.f8.f64, f9 = ctx.f9.f64, f10 = ctx.f10.f64, f11 = ctx.f11.f64, f12 = ctx.f12.f64, f13 = ay;
  (void)r3;
  (void)f8;
  (void)f9;
  (void)f10;
  (void)f11;
  (void)f12;
  (void)r10;
  bool intpath = false;
  PowCls cy{0, false, 0.0};
  if (!(y > 128.0)) {
    const PowCls cx = PowClassify(x);
    if (cx.r3 != 0) {
      cy = PowClassify(y);
      if (cy.r3 != 0 && y > 0.0) intpath = true;
    }
  }
  double f31;
  uint64_t r30 = 0;
  double f6 = ctx.f6.f64, f7 = ctx.f7.f64;
  bool setF67 = false, logp = false;
  if (intpath) {
    // x and y integers, 0 < y <= 128: m^y by squaring, the exponent e1 * y added back
    const uint32_t yi = uint32_t(::rex::ppc::fctiwz(y));
    r10 = uint32_t(e1);
    const int64_t r31 = int64_t(int32_t(yi)) * int64_t(int32_t(uint32_t(e1)));
    f31 = 1.0;
    int32_t r11 = int32_t(yi);
    f13 = cy.f13;
    if (r11 != 0) {
      do {
        r10 = uint32_t(r11) & 1u;
        if (r10) f31 = f31 * f29;
        f29 = f29 * f29;
        r11 = r11 >> 1;
      } while (r11 != 0);
    }
    const uint64_t f31b = Bits(f31);
    r3 = uint64_t(int64_t(int16_t(int32_t((f31b >> 52) & 0x7FFu) - 1022)));
    r4 = r3 + uint64_t(r31);
    if (int32_t(r4) > 2560 || int32_t(r4) < -2557) [[unlikely]] { PGR4_FAST_STAT(2417); return false; }
    w.iword = yi;
    w.hasDiff = false;
  } else {
    // the table path
    constexpr int64_t kR31 = int64_t(int32_t(0x82242658u));
    uint32_t r11 = 1;
    if (!(f29 > Dbl(kPowT[9]))) r11 = 9;
    if (!(f29 > Dbl(kPowT[4 + r11]))) r11 += 4;
    if (!(f29 > Dbl(kPowT[2 + r11]))) r11 += 2;
    const uint32_t e1u = uint32_t(e1);
    const uint32_t ra = e1u << 4;
    uint64_t r9n = uint64_t(ra) - r11;   // subf. r9,r11,r10
    uint64_t r10n = uint64_t(r11) - ra;  // subf r10,r10,r11
    if (!(int32_t(r9n) < 0)) r10n = r9n;
    logp = int32_t(r10n) == 1;  // the original calls log (sub_828DB7C8) here
    const double f26 = 1.0;
    const double f27 = 0.0;
    const double f30 = y;
    const double kSixteenth = Dbl(0x3FB0000000000000ull);
    f31 = kSixteenth;
    r9 = r9n;
    r10 = uint64_t(uint32_t(r11 << 3));
    double f0;
    if (!logp) {
      r8 = uint64_t(kR31 + 8);
      r7 = uint64_t(kR31 + 144);
      f11 = Dbl(kPowT[32]);
      f10 = Dbl(kPowT[27]);
      uint32_t t1 = r11 + 1;
      t1 = uint32_t(int32_t(t1) >> 1);
      f9 = double(int64_t(int32_t(uint32_t(r9n))));
      const double fa = Dbl(kPowT[1 + r11]);
      f12 = f29 - fa;
      const double f0a = fa + f29;
      f13 = Dbl(kPowT[18 + t1]);
      f13 = f12 - f13;
      f12 = f9 * f31;
      f9 = Dbl(kPowT[28]);
      f13 = f13 / f0a;
      r10 = uint64_t(int64_t(int32_t(uint32_t(r9n))));
      f0 = 2.0;
      f0 = f13 * f0;
      f13 = f0 * f0;
      f8 = f0 * f9;
      f9 = Dbl(kPowT[31]);
      f9 = std::fma(f13, f11, f9);
      f11 = Dbl(kPowT[30]);
      f9 = std::fma(f9, f13, f11);
      f11 = Dbl(kPowT[29]);
      f11 = std::fma(f9, f13, f11);
      f13 = f11 * f13;
      f13 = f13 * f0;
      f13 = std::fma(f13, f10, f8);
      f13 = f13 + f0;
    } else {
      // log(x) of the original (sub_828DB7C8), x > 0 normal; x == 1 returns 0 at once
      f8 = 1.0;
      double lg;
      if (x == 1.0) {
        lg = 0.0;
      } else {
        const uint32_t lexp = uint32_t((xh >> 4) & 0xFFFu);
        int64_t l10 = int64_t(lexp) - 1022;
        const double fm = f29;  // the same mantissa the frexp above made (same bits)
        double lf0, lf12, lf13;
        if (fm > Dbl(0x3FE6A09E667F3BCDull)) {
          lf12 = fm - 0.5;
          const double lf11 = fm + f8;
          lf0 = lf12 - 0.5;
          lf13 = lf11 * 0.5;
        } else {
          lf0 = fm - 0.5;
          l10 -= 1;
          lf12 = lf0 + f8;
          lf13 = lf12 * 0.5;
        }
        const int64_t l9 = int64_t(int32_t(l10));
        lf13 = lf0 / lf13;
        const double d10 = Dbl(0x3FE6300000000000ull);
        double lf11 = Dbl(0x3FE94415B356BD29ull);
        const double q0 = lf13 * lf13;
        double lf9 = Dbl(0x4041D5804B67CE0Full);
        f7 = q0 - lf9;
        lf9 = Dbl(0x3F2BD0105C610CA8ull);
        const double lf12b = double(l9);
        f6 = lf12b * lf9;
        lf9 = Dbl(0x4030624A2016AFEDull);
        lf9 = -std::fma(q0, lf11, -lf9);
        lf11 = Dbl(0x40738083FA15267Eull);
        f7 = std::fma(f7, q0, lf11);
        lf11 = Dbl(0x405007FF12B3B59Aull);
        lf9 = std::fma(lf9, q0, -lf11);
        lf11 = Dbl(0x40880BFE9C0D9077ull);
        lf11 = std::fma(f7, q0, -lf11);
        double lz = lf9 * q0;
        lz = lz / lf11;
        lz = lz + f8;
        lz = std::fma(lz, lf13, -f6);
        lg = std::fma(lf12b, d10, lz);
        f9 = lf9;
        setF67 = true;
      }
      f0 = Dbl(kPowT[27]);
      f13 = f27;
      f12 = lg * f0;
      r10 = 0;  // overwritten below
    }
    // y log2 x in four pieces of 1/16
    f10 = f13 * f30;
    f0 = Dbl(0x4030000000000000ull);
    f11 = f30 * f0;
    f13 = double(::rex::ppc::fctid(f11));
    f13 = f13 * f31;
    f11 = f30 - f13;
    f11 = std::fma(f11, f12, f10);
    f10 = f11 * f0;
    f10 = double(::rex::ppc::fctid(f10));
    f10 = f10 * f31;
    f13 = std::fma(f13, f12, f10);
    f11 = f11 - f10;
    f12 = f13 * f0;
    f12 = double(::rex::ppc::fctid(f12));
    f12 = f12 * f31;
    f13 = f13 - f12;
    f13 = f13 + f11;
    f11 = f13 * f0;
    f11 = double(::rex::ppc::fctid(f11));
    f11 = f11 * f31;
    f12 = f12 + f11;
    f13 = f13 - f11;
    f0 = f12 * f0;
    f12 = Dbl(kPowT[40]);
    if (f0 > f12) [[unlikely]] { PGR4_FAST_STAT(2417); return false; }
    f12 = Dbl(kPowT[41]);
    if (f0 < f12) [[unlikely]] { PGR4_FAST_STAT(2417); return false; }
    const uint32_t iw = uint32_t(::rex::ppc::fctiwz(f0));
    uint64_t rr11 = iw;
    if (f13 > f27) {
      rr11 = uint64_t(int64_t(rr11) + 1);
      f13 = f13 - f31;
    }
    f0 = Dbl(kPowT[39]);
    r10 = uint32_t(rr11) == 0 ? 32u : uint32_t(__builtin_clz(uint32_t(rr11)));
    f12 = Dbl(kPowT[38]);
    int64_t q9 = int64_t(int32_t(uint32_t(rr11)) >> 4);
    const bool ca = (int32_t(uint32_t(rr11)) < 0) && ((uint32_t(rr11) & 0xFu) != 0);
    f12 = std::fma(f13, f0, f12);
    f0 = Dbl(kPowT[37]);
    r10 = uint32_t(r10) == 0 ? 32u : uint32_t(__builtin_clz(uint32_t(r10)));
    q9 = q9 + (ca ? 1 : 0);
    r9 = uint64_t(q9);
    r10 = (uint32_t(r10) >> 5) & 1u;
    r10 = r10 ^ 1u;
    r30 = r10 + r9;
    r10 = uint64_t(kR31 + 8);
    r9 = uint64_t(uint32_t(uint32_t(r30) << 4));
    f12 = std::fma(f12, f13, f0);
    f0 = Dbl(kPowT[36]);
    uint64_t q11 = r9 - rr11;
    q11 = uint64_t(uint32_t(uint32_t(q11) << 3));
    f12 = std::fma(f12, f13, f0);
    f0 = Dbl(kPowT[35]);
    f12 = std::fma(f12, f13, f0);
    f0 = Dbl(kPowT[34]);
    f12 = std::fma(f12, f13, f0);
    f0 = Dbl(kPowT[33]);
    f0 = std::fma(f12, f13, f0);
    const uint32_t eIdx = uint32_t(q11) >> 3;
    if (eIdx > 16u) [[unlikely]] { PGR4_FAST_STAT(2419); return false; }
    f12 = Dbl(kPowT[1 + eIdx]);
    f0 = std::fma(f0, f13, f26);
    f31 = f0 * f12;
    const uint64_t f31b = Bits(f31);
    r3 = uint64_t(int64_t(int16_t(int32_t((f31b >> 52) & 0x7FFu) - 1022)));
    r4 = r3 + r30;
    w.iword = iw;
    w.diff = uint32_t(r9n);
    w.hasDiff = !logp;
  }
  // the tail: range of the exponent, then the exponent put back (sub_828E5988)
  if (int32_t(r4) > 1024 || int32_t(r4) < -1021) [[unlikely]] { PGR4_FAST_STAT(2417); return false; }
  const uint64_t f31b = Bits(f31);
  const uint64_t r10t = (f31b >> 48) & 32783u;
  const uint32_t nh = (uint32_t((int64_t(r4) + 1022) << 4) | uint32_t(r10t)) & 0xFFFFu;
  const uint64_t resb = (f31b & 0x0000FFFFFFFFFFFFull) | (uint64_t(nh) << 48);
  w.ex = true;
  w.f31b = f31b;
  w.resb = resb;
  w.e1 = uint32_t(e1);
  if (!PowCommit(base, s, ctx, w)) [[unlikely]] return true;
  ctx.r3.u64 = r3;
  ctx.r4.u64 = r4;
  ctx.r7.u64 = r7;
  ctx.r8.u64 = r8;
  ctx.r9.u64 = r9;
  ctx.r10.u64 = r10t;
  ctx.f1.f64 = Dbl(resb) * 1.0;
  ctx.f13.f64 = f13;
  if (!intpath) {
    ctx.f8.f64 = f8;
    ctx.f9.f64 = f9;
    ctx.f10.f64 = f10;
    ctx.f11.f64 = f11;
    ctx.f12.f64 = f12;
    if (setF67) {
      ctx.f6.f64 = f6;
      ctx.f7.f64 = f7;
    }
  }
  ctx.lr = uint32_t(ctx.lr);
  PGR4_FAST_STAT(intpath ? 2401 : 2400);
  if (logp) PGR4_FAST_STAT(2416);
  return true;
}

template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_FAST_ON(24)) [[unlikely]] return false;  // off: the recompiled code runs
  if (Fast(ctx, base, s)) [[likely]] return true;
  PGR4_FAST_STAT(2420);
  return false;
}
}  // namespace n_828D92F0_v2
