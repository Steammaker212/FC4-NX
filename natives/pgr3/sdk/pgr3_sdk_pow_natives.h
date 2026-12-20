// Project Gotham Racing 3 (XDK 2.0.2099, title 4D5307D1) - hand-written native of the statically linked C runtime's pow(x, y)
// (sub_8247A498), with the callees it makes inlined as arithmetic on locals (the integer classifier 8247A2A0, _fpclass 82479D88,
// frexp 82484F40, the exponent helpers 82484E68 / 82484E40, the floating-point control helper 82485030 and, in one branch, the
// log wrapper 8247D830 behind the thunk 8247DA58) and the infinity-case helper sub_8247A310 as its own native.
//
// Form: as the other natives of this game (namespace banjo::hand::n_<ADDR>, template <class S> bool Native(PPCContext&,
// uint8_t*, S&)); false declines before any guest byte is written (the host's flush mode may already be off, which the original
// also switches off before its first floating-point operation) and the recompiled copy runs. Written from the processed
// generated code of THIS game's function, statement by statement; notes.md has the structure, the writes and the register
// effects. Where the originals' callees write stack words (all of them, each into a frame of the caller), every word the original
// leaves behind is written with the value the original leaves, in the original's order.
//
// Floating-point rules (the originals' own): every double operation is the same operation in the same order; std::fma stands where
// the guest has a fused instruction and nowhere else; each separate guest multiply goes through K() (an empty asm that keeps the
// product a rounded product, so that -ffp-contract=fast cannot fuse it with a following add or subtract). The host must be in
// round-to-nearest (the C runtime's wrapper forces it for the body; the native takes only the case where it is already so).
// NaN and infinite operands, denormal bases, and every call that reaches an error reporter (82484B78 / 82484C00 / 82484C80 /
// 82484D58) are declined.
#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include <rex/ppc/context.h>
#include <rex/ppc/diet_ops.h>

#include "cpu/banjo_hot_common.h"

#ifndef PGR3P_ON
#define PGR3P_ON(k) true
#endif
#ifndef PGR3P_PATH
#define PGR3P_PATH(n) ((void)0)  // the test counts the paths taken
#endif
#ifndef PGR3P_NO
#define PGR3P_NO(n) false  // the test counts the reasons for declining
#endif
#ifndef REX_FNEG_FUSED
#define REX_FNEG_FUSED(x) (-(x))
#endif

namespace banjo::hand {
namespace pgr3p {

enum Key : uint32_t { kPow, kPowInf };

constexpr uint64_t kOne = 0x3FF0000000000000ull;
constexpr uint64_t kSign = 0x8000000000000000ull;
constexpr uint64_t kFpcMask = 0xFFFFFFFFC007FEFFull;  // r4 = lis -16377 | 65279 (the control helper's mask)

[[gnu::always_inline]] inline double D(uint64_t b) { return std::bit_cast<double>(b); }
[[gnu::always_inline]] inline uint64_t B(double d) { return std::bit_cast<uint64_t>(d); }
// The result of a separate guest multiply stays a rounded product.
[[gnu::always_inline]] inline double K(double t) {
#if defined(__aarch64__) || defined(_M_ARM64)
  __asm__("" : "+w"(t));
#elif defined(__x86_64__) || defined(__i386__)
  __asm__("" : "+x"(t));
#endif
  return t;
}
[[gnu::always_inline]] inline bool IsNan(double d) { return d != d; }
[[gnu::always_inline]] inline bool Straight(uint32_t a, uint32_t n) {
  if (uint64_t(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(a + n - 1u);
}
[[gnu::always_inline]] inline void W64(uint8_t* base, uint32_t a, uint64_t v) {
  v = __builtin_bswap64(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 8);
}
[[gnu::always_inline]] inline void W32(uint8_t* base, uint32_t a, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 4);
}
[[gnu::always_inline]] inline void W16(uint8_t* base, uint32_t a, uint16_t v) {
  v = __builtin_bswap16(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 2);
}

// The C runtime's floating-point environment helper sub_82485030 (r3 = 248, r4 = kFpcMask), called first and last by every
// matherr-style wrapper: with the host already in round-to-nearest both calls store zeros, leave r3 = 248, r5 = r6 = 0 and the
// mtfsf changes nothing. The loadFromHost / storeFromGuest calls are the original's own so the context's csr word ends as its.
// With loadFromHost() == 0 the host's rounding bits are already those storeFromGuest(0) would write (it then changes nothing,
// not even the cached word), so only the loads remain: the entry's (the test) and the last one's, which leaves the cached csr word
// as the original's last helper call does.
[[gnu::always_inline]] inline bool FpcEnter(PPCContext& ctx) { return ctx.fpscr.loadFromHost() == 0; }
[[gnu::always_inline]] inline void FpcLeave(PPCContext& ctx) { (void)ctx.fpscr.loadFromHost(); }

// The library's table at 0x821203C8 as bit patterns, entry i = the doubleword at 0x821203C8 + 8 i (the image is big-endian):
// [1..17] 2^(-j/16) for j = 0..16, [18..26] the low-order corrections, [27..] the polynomial constants, [40] 40960.0, [41] -40928.0,
// [42] 128.0.
constexpr uint64_t kTbl[43] = {
    0x0000000000000000ull, 0x3FF0000000000000ull, 0x3FEEA4AFA2A490DAull, 0x3FED5818DCFBA487ull, 0x3FEC199BDD85529Cull,
    0x3FEAE89F995AD3ADull, 0x3FE9C49182A3F090ull, 0x3FE8ACE5422AA0DBull, 0x3FE7A11473EB0187ull, 0x3FE6A09E667F3BCDull,
    0x3FE5AB07DD485429ull, 0x3FE4BFDAD5362A27ull, 0x3FE3DEA64C123422ull, 0x3FE306FE0A31B715ull, 0x3FE2387A6E756238ull,
    0x3FE172B83C7D517Bull, 0x3FE0B5586CF9890Full, 0x3FE0000000000000ull, 0x0000000000000000ull, 0xBC8EA00000000000ull,
    0x3C71100000000000ull, 0x3C6C600000000000ull, 0xBC74100000000000ull, 0x3C86300000000000ull, 0x3C7AE00000000000ull,
    0x3C89B00000000000ull, 0x3C88A80000000000ull, 0x3FF71547652B82FEull, 0x3FDC551D94AE0BF8ull, 0x3FB555555555554Dull,
    0x3F899999999E080Eull, 0x3F6249242E278DACull, 0x3F3C78FDDB4AFC28ull, 0x3FE62E42FEFA39EFull, 0x3FCEBFBDFF82C4CEull,
    0x3FAC6B08D703026Dull, 0x3F83B2AB6E131D98ull, 0x3F55D87E18D7CD9Full, 0x3F242F7AE0384C74ull, 0x3EEF4EDDE392CC80ull,
    0x40E4000000000000ull, 0xC0E3FC0000000000ull, 0x4060000000000000ull,
};
[[gnu::always_inline]] inline double Tb(uint32_t i) { return D(kTbl[i]); }
constexpr uint64_t kLimit = 0x4415AF1D78B58C40ull;   // 1e20 (0x825429C8): |y| above it takes the reporter / overflow branch
constexpr uint64_t kTwo = 0x4000000000000000ull;     // 0x8200C0A0
constexpr uint64_t kHalf = 0x3FE0000000000000ull;    // 0x8200C0B0
constexpr uint64_t kSixteen = 0x4030000000000000ull; // 0x820E85D0
constexpr uint64_t kSixteenth = 0x3FB0000000000000ull;  // 0x82117908


// sub_8247A310 - pow's infinity cases: x (f1) or y (f2) is +-inf (NaN operands are not accepted). The original stores the answer
// through r5 (always, when x or y is infinite) and returns r3 = r30: 1 only for y = -inf with |x| == 1 (the caller then reports,
// the stored word is the indefinite NaN). The sign of x is dropped for the |x| comparisons with 1.0. Fields: the value stored,
// the classifier call (x = -inf: it spills y at r1 - 112 and sets f13 for an integer y), f13 = 1.0 in the y = +-inf paths, r10.
struct InfOut {
  uint64_t r30, sval, r10;
  bool stored, cls, f13set;
  double f13;
};
[[gnu::always_inline]] inline InfOut Inf310(uint64_t xb, uint64_t yb) {
  InfOut o{};
  const double x = D(xb), y = D(yb);
  const double ax = (x < 0.0) ? D(xb ^ kSign) : x;
  const double one = D(kOne);
  const uint64_t pinf = 0x7FF0000000000000ull;
  const uint32_t yhi = uint32_t(yb >> 32), ylo = uint32_t(yb), xhi = uint32_t(xb >> 32), xlo = uint32_t(xb);
  o.stored = false;
  if (yhi == 0x7FF00000u || (yhi == 0xFFF00000u && ylo == 0)) {  // y = +-inf (the low word is zero: NaN is not accepted)
    o.r10 = ylo;
    o.f13set = true;
    o.f13 = one;
    o.stored = true;
    if (yhi == 0x7FF00000u) {
      o.sval = (ax > one) ? pinf : (ax < one) ? 0 : kOne;
    } else if (ax > one) {
      o.sval = 0;
    } else if (ax < one) {
      o.sval = pinf;
    } else {
      o.r30 = 1;
      o.sval = 0xFFF8000000000000ull;
    }
    return o;
  }
  o.r10 = xhi;
  if (xhi == 0x7FF00000u) {
    if (xlo != 0) return o;
    o.stored = true;
    o.sval = (y > 0.0) ? pinf : (y < 0.0) ? 0 : kOne;
  } else if (xhi == 0xFFF00000u && xlo == 0) {
    o.stored = true;
    o.cls = true;
    uint64_t c = 0;
    if (!((uint32_t(yb >> 48) & 0x7FF0u) == 0 && (yb << 1) != 0)) {
      const double f0 = double(::rex::ppc::fctid(y));
      if (f0 == y) {
        const double h = y * D(0x3FE0000000000000ull);
        o.f13 = double(::rex::ppc::fctid(h));
        o.f13set = true;
        c = (o.f13 == h) ? 2 : 1;
      }
    }
    if (y > 0.0) o.sval = (c == 1) ? (pinf | kSign) : pinf;
    else if (y >= 0.0) o.sval = kOne;                  // y == 0
    else o.sval = (c == 1) ? kSign : 0;
  }
  return o;
}
}  // namespace pgr3p

// =====================================================================================================================
// sub_8247A498 - pow(x = f1, y = f2). 386 instructions, 67 callers, 7 console samples (main thread). Frame 208 bytes.
// Structure (f29 = x, f31 = y, f28 = frexp mantissa of |x|, f26 = sign multiplier):
//   helper(248, mask); fpclass(y): zero -> result 1.0; fpclass(x): zero -> y > 0: the result is x (odd integer y) or +0, else a
//   reporter; inf / NaN either -> 8247A310 or a reporter; x < 0 needs an integer y (classifier 8247A2A0: 1 odd, 2 even; else the
//   domain reporter), f26 = -1 for odd y, x = |x|; |y| > 1e20 -> overflow / underflow reporters (or 1.0 when x == 1);
//   frexp(|x|) = m 2^e;
//   (a) y <= 128, x and y integers, y > 0: x^y = (m^y) 2^(e y) by squaring, the exponent put back by 82484E40 (a reporter when
//       the exponent leaves [-2557, 2560] or [-1021, 1024] after the multiply);
//   (b) otherwise 2^(y log2 x) in split precision: m's table index (16 e - idx), the log2 of m / table[idx] by the odd series
//       (|16e - idx| == 1: the log wrapper's ln x times log2 e), y log2 x split into 1/16 pieces, 2^-(j/16) from the table and a
//       degree-6 polynomial; the exponent put back by 82484E40; reporters when the exponent leaves the double range.
// Declined (before any write): inf / NaN x or y (y == 0 accepts any x), a nonzero denormal x (frexp's loop), every call the original
// takes to an error reporter, |y| > 1e20, a NaN in anything computed, a rounding mode but nearest, a stack straddle.
// Guest writes (all into the caller's and the nested frames, in the original's order): see the journal below.
// Registers written: r3 (248), r4 (the helper mask), r5, r6 (0), r7 - r10, f1, f2, f7 - f13 as the original leaves them.
namespace n_8247A498 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr3p;
  if (!PGR3P_ON(kPow)) [[unlikely]] return PGR3P_NO(1);
  const uint32_t R = ctx.r1.u32;
  if (R < 0x1000u || !Straight(R - 368u, 400u)) [[unlikely]] return PGR3P_NO(2);
  const uint64_t xb = ctx.f1.u64, yb = ctx.f2.u64;
  const uint32_t yhw = uint32_t(yb >> 48), xhw = uint32_t(xb >> 48);
  const bool yinf = (yhw & 0x7FF0u) == 0x7FF0u;
  if (yinf && (yb << 12) != 0) [[unlikely]] return PGR3P_NO(3);  // y NaN
  const bool yzero = (yb << 1) == 0;
  const bool xzero = (xb << 1) == 0;
  const bool xinf = (xhw & 0x7FF0u) == 0x7FF0u;
  if (!yzero) {
    if (xinf && (xb << 12) != 0) [[unlikely]] return PGR3P_NO(4);  // x NaN
    if (!xzero && !xinf && (xhw & 0x7FF0u) == 0) [[unlikely]] return PGR3P_NO(5);  // denormal x: frexp's loop
  }
  if (!FpcEnter(ctx)) [[unlikely]] return PGR3P_NO(6);

  const uint32_t A = R - 208u;  // the function's r1
  const uint32_t lrw = uint32_t(ctx.lr);
  // What the original leaves in the stack words (only the last value of each word is written, at the end):
  uint64_t slot16 = yb;       // A + 16: the scratch doubleword every callee spills its argument to
  bool gen = false;           // the general path ran (frexp, A - 16, A + 80, A + 88 written)
  int32_t eg = 0;             // frexp's exponent (A + 80)
  int a88mode = 0;            // A + 88: 1 = word n, 2 = doubleword d then word kw, 3 = word kw only
  uint32_t a88n = 0, a88kw = 0;
  uint64_t a88d = 0, nbits = 0;
  bool logbr = false, lone = false;  // the log wrapper ran (its frame at A - 144), x == 1.0
  uint64_t lxlb = 0, lm64 = 0, lr9_f = 0;
  uint32_t le_f = 0;
  bool inf310 = false, cls310 = false, s80 = false;  // the infinity helper ran (frame at A - 128); a spill at A - 80
  uint64_t sval = 0, v80 = 0;

  uint64_t r3 = ctx.r3.u64, r4 = ctx.r4.u64, r5 = ctx.r5.u64, r6 = ctx.r6.u64, r7 = ctx.r7.u64, r8 = ctx.r8.u64, r9 = ctx.r9.u64,
           r10 = ctx.r10.u64;
  double f1 = ctx.f1.f64, f2 = ctx.f2.f64, f7 = ctx.f7.f64, f8 = ctx.f8.f64, f9 = ctx.f9.f64, f10 = ctx.f10.f64, f11 = ctx.f11.f64,
         f12 = ctx.f12.f64, f13 = ctx.f13.f64;
  double result;  // f31 / f1 at the end

  // prologue: stwu, the two argument spills, the control helper (first call)
  r3 = 248;
  r4 = kFpcMask;
  r5 = 0;
  r6 = 0;
  // _fpclass(y) (sub_82479D88: its frame at A - 96; the dead LR save at A - 8)
  const auto fpclass_r10 = [&](uint64_t bits) -> uint64_t {
    const uint32_t hw = uint32_t(bits >> 48);
    if ((hw & 0x7FF0u) == 0x7FF0u) {  // infinity: the classifier 82484EB8 spills it at A - 80 and leaves hi / lo in r10 / r9
      s80 = true;
      v80 = bits;
      r9 = uint32_t(bits);
      return uint32_t(bits >> 32);
    }
    if ((hw & 0x7FF0u) == 0) {
      const uint32_t hi = uint32_t(bits >> 32) & 0xFFFFFu;
      if (hi != 0) return hi;
      const uint32_t lo = uint32_t(bits);
      if (lo != 0) return lo;
    }
    return 0xFFFFFFFF82000000ull;
  };
  r10 = fpclass_r10(yb);
  if (yzero) {
    PGR3P_PATH(0);
    result = D(kOne);
    goto finish;
  }
  ctx.fpscr.disableFlushMode();  // the first floating-point operation of every other path
  slot16 = xb;
  r10 = fpclass_r10(xb);
  {
    // the integer classifier (sub_8247A2A0): stores the argument at A + 16; r3 = 2 even, 1 odd, 0 other; f13 on integers
    const auto classify = [&](double v) -> uint64_t {
      const uint64_t vb = B(v);
      slot16 = vb;
      if ((uint32_t(vb >> 48) & 0x7FF0u) == 0 && (vb << 1) != 0) return 0;  // a nonzero denormal
      const double f0 = double(::rex::ppc::fctid(v));
      if (!(f0 == v)) return 0;
      const double h = v * D(kHalf);
      f13 = double(::rex::ppc::fctid(h));
      return f13 == h ? 2 : 1;
    };

    double f29 = D(xb), f31 = D(yb), f26 = D(kOne);
    if (xzero) {
      PGR3P_PATH(1);
      r3 = classify(f31);
      if (!(f31 >= 0.0)) [[unlikely]] return PGR3P_NO(7);  // y < 0: the reporter (zero to a negative power)
      result = (r3 == 1) ? f29 : 0.0;                // y > 0 (y == 0 left above)
      goto finish;
    }
    // A58C: the exponent test reads back the halfwords stored at R + 16, R + 24
    r9 = yhw;
    r10 = yhw & 0x7FF0u;
    if (xinf || yinf) {
      // A9EC: neither is a NaN (declined above); the infinity helper answers
      PGR3P_PATH(9);
      r10 = xhw & 0x7FF8u;
      if ((yhw & 0x7FF8u) == 0x7FF0u) r9 = uint32_t(yb);
      f2 = f31;
      const InfOut o = Inf310(xb, yb);
      r9 = 0x7FF00000u;
      r10 = o.r10;
      if (o.f13set) f13 = o.f13;
      if (o.r30 != 0) [[unlikely]] return PGR3P_NO(20);  // y = -inf with |x| == 1: the reporter
      inf310 = true;
      cls310 = o.cls;
      sval = o.sval;
      result = D(sval);
      goto finish;
    }
    if (xb >> 63) {  // x < 0
      r3 = classify(f31);
      PGR3P_PATH(2);
      if (r3 == 1) {
        f26 = D(0xBFF0000000000000ull);
        PGR3P_PATH(3);
      } else if (r3 != 2) [[unlikely]] {
        return PGR3P_NO(19);  // y not an integer: the domain reporter
      }
      f29 = D(B(f29) ^ kSign);
    }
    {
      const double f0 = (f31 < 0.0) ? D(B(f31) ^ kSign) : f31;
      f13 = D(kLimit);
      if (f0 > f13) [[unlikely]] return PGR3P_NO(8);
    }
    // frexp(f29): normal path (a nonzero denormal was declined above)
    const uint64_t ab = B(f29);
    const uint32_t ahw = uint32_t(ab >> 48);
    const int32_t e = int32_t((ahw & 0x7FF0u) >> 4) - 1022;
    r4 = A + 80u;
    r7 = ahw;
    r8 = ahw;
    r9 = uint64_t(int64_t(e));
    const uint16_t tophw = uint16_t((ahw & 0x800Fu) | 0x3FE0u);
    slot16 = ab;
    gen = true;
    eg = e;
    const double f28 = D((ab & 0x0000FFFFFFFFFFFFull) | (uint64_t(tophw) << 48));
    const double one = D(kOne);
    double f30;
    uint64_t r30, r31;
    bool general = true;
    if (!(f31 > Tb(42))) {  // y <= 128
      if (classify(f29) != 0) {
        r3 = classify(f31);
        if (r3 != 0 && f31 > 0.0) general = false;
      }
    }
    if (!general) {
      PGR3P_PATH(4);
      // (a) small integer power by squaring of the mantissa
      const uint32_t n = uint32_t(::rex::ppc::fctiwz(f31));
      a88mode = 1;
      a88n = n;
      r10 = uint32_t(e);
      f30 = one;
      r31 = uint64_t(int64_t(int32_t(n)) * int64_t(e));
      double fm = f28;
      uint32_t k = n;
      while (k != 0) {
        if (k & 1u) f30 = K(f30 * fm);
        fm = K(fm * fm);
        k = uint32_t(int32_t(k) >> 1);
      }
      slot16 = B(f30);
      r3 = uint64_t(int64_t(int16_t(int32_t((uint32_t(B(f30) >> 48) >> 4) & 0x7FFu) - 1022)));
      r4 = r3 + r31;
    } else {
      // (b) 2^(y log2 x)
      PGR3P_PATH(5);
      r31 = 0xFFFFFFFF821203C8ull;
      uint64_t r11 = 1;
      if (!(f28 > Tb(9))) r11 = 9;
      r10 = uint32_t(r11 << 3);
      r9 = r31 + 32;
      double f0 = Tb(4 + uint32_t(r11));
      if (!(f28 > f0)) r11 += 4;
      r10 = uint32_t(r11 << 3);
      r9 = r31 + 16;
      f0 = Tb(2 + uint32_t(r11));
      if (!(f28 > f0)) r11 += 2;
      r10 = uint64_t(uint32_t(e));
      r10 = uint32_t(r10 << 4);
      r9 = r10 - r11;
      const bool lt = int32_t(uint32_t(r9)) < 0;
      r10 = r11 - r10;
      if (!lt) r10 = r9;
      const bool diff1 = int32_t(uint32_t(r10)) == 1;
      r10 = 0xFFFFFFFF82110000ull;
      f30 = D(kSixteenth);
      if (diff1) {
        PGR3P_PATH(6);
        // the log wrapper (sub_8247D830 through the thunk 8247DA58, r4 = 26) on f29 > 0, finite, normal; R of its frame = A
        const uint64_t xlb = B(f29);
        const uint32_t hw = uint32_t(xlb >> 48);
        const double xl = f29;
        const bool is_one = (xl == one);
        if (is_one) PGR3P_PATH(7);
        // inside the wrapper: the control helper again (first call)
        if (!FpcEnter(ctx)) [[unlikely]] return PGR3P_NO(9);
        double lf2 = f2, lf7 = f7, lf8 = f8, lf9 = f9, lf10 = f10, lf11 = f11, lf12 = f12, lf13 = f13;
        uint64_t lr7 = r7, lr8 = r8, lr9 = r9, lr10 = r10;
        double lres;
        uint32_t le = 0, le2 = 0;
        bool wrote_e2 = false;
        uint16_t ltop = 0;
        logbr = true;
        lone = is_one;
        lxlb = xlb;
        if (is_one) {
          lres = 0.0;
        } else {
          le = ((hw & 0x7FF0u) >> 4) - 1022u;
          lr7 = hw;
          lr8 = hw;
          ltop = uint16_t((hw & 0x800Fu) | 0x3FE0u);
          const uint64_t xm = (xlb & 0x0000FFFFFFFFFFFFull) | (uint64_t(ltop) << 48);
          const double m = D(xm);
          lr10 = 0xFFFFFFFF8200C000ull;
          lf13 = D(kHalf);
          double g0 = Tb(9);
          const bool gt = m > g0;
          g0 = m - lf13;
          uint32_t eword = le;
          if (gt) {
            lf12 = m + one;
            g0 = g0 - lf13;
          } else {
            lr10 = uint64_t(le);
            lf12 = g0 + one;
            lr10 = uint64_t(int64_t(lr10) + -1);
            eword = uint32_t(lr10);
            wrote_e2 = true;
            le2 = eword;
          }
          lr9 = uint64_t(int64_t(int32_t(eword)));
          lf13 = K(lf12 * lf13);
          lf10 = D(0x3FE6300000000000ull);
          lf11 = D(0x3FE94415B356BD29ull);
          lr10 = 0xFFFFFFFF82120000ull;
          lf13 = g0 / lf13;
          lf9 = D(0x4041D5804B67CE0Full);
          g0 = K(lf13 * lf13);
          lf8 = g0 - lf9;
          lf9 = D(0x3F2BD0105C610CA8ull);
          lf12 = double(int64_t(lr9));
          lf7 = K(lf12 * lf9);
          lf9 = D(0x4030624A2016AFEDull);
          lf9 = REX_FNEG_FUSED(std::fma(g0, lf11, -lf9));
          lf11 = D(0x40738083FA15267Eull);
          lf8 = std::fma(lf8, g0, lf11);
          lf11 = D(0x405007FF12B3B59Aull);
          lf9 = std::fma(lf9, g0, -lf11);
          lf11 = D(0x40880BFE9C0D9077ull);
          lf11 = std::fma(lf8, g0, -lf11);
          g0 = K(lf9 * g0);
          g0 = g0 / lf11;
          g0 = g0 + one;
          g0 = std::fma(g0, lf13, -lf7);
          lf2 = std::fma(lf12, lf10, g0);
          lres = lf2;
          if (IsNan(lf2) || IsNan(lf7) || IsNan(lf8) || IsNan(lf9) || IsNan(lf11) || IsNan(lf12) || IsNan(lf13)) [[unlikely]] return PGR3P_NO(10);
          lm64 = xm;
          le_f = wrote_e2 ? le2 : le;
          lr9_f = lr9;
        }
        FpcLeave(ctx);
        r3 = 248;
        r4 = kFpcMask;
        r5 = 0;
        r6 = 0;
        if (!is_one) {
          r7 = lr7;
          r8 = lr8;
          r9 = lr9;
          r10 = lr10;
          f2 = lf2;
          f7 = lf7;
          f8 = lf8;
          f9 = lf9;
          f10 = lf10;
          f11 = lf11;
          f12 = lf12;
          f13 = lf13;
        }
        f1 = lres;
        // back in pow: r3..r6 as the wrapper leaves them; f10 = ln x * log2 e, f13 = 0
        f0 = Tb(27);
        f13 = 0.0;
        f10 = K(f1 * f0);
      } else {
        PGR3P_PATH(8);
        uint64_t rr10 = uint32_t(r11 << 3);
        f12 = Tb(32);
        r8 = r31 + 8;
        f11 = Tb(27);
        r11 = r11 + 1;
        r7 = r31 + 144;
        r11 = uint64_t(int64_t(int32_t(uint32_t(r11)) >> 1));
        f0 = Tb(1 + uint32_t(rr10 >> 3));
        f10 = f28 - f0;
        r10 = uint64_t(int64_t(int32_t(uint32_t(r9))));
        r11 = uint32_t(r11 << 3);
        f0 = f0 + f28;
        a88mode = 2;
        a88d = r10;
        f9 = double(int64_t(r10));
        f13 = Tb(18 + uint32_t(r11 >> 3));
        f13 = f10 - f13;
        f10 = K(f9 * f30);
        f9 = Tb(28);
        f13 = f13 / f0;
        f0 = D(kTwo);
        f0 = K(f13 * f0);
        f13 = K(f0 * f0);
        f8 = K(f0 * f9);
        f9 = Tb(31);
        f9 = std::fma(f13, f12, f9);
        f12 = Tb(30);
        f9 = std::fma(f9, f13, f12);
        f12 = Tb(29);
        f12 = std::fma(f9, f13, f12);
        f13 = K(f12 * f13);
        f13 = K(f13 * f0);
        f13 = std::fma(f13, f11, f8);
        f13 = f13 + f0;
      }
      // A86C: y log2 x in 1/16 pieces
      {
        double g0;
        f11 = K(f13 * f31);
        g0 = D(kSixteen);
        f12 = K(f31 * g0);
        f13 = double(::rex::ppc::fctid(f12));
        f13 = K(f13 * f30);
        f12 = f31 - f13;
        f12 = std::fma(f12, f10, f11);
        f11 = K(f12 * g0);
        f11 = double(::rex::ppc::fctid(f11));
        f11 = K(f11 * f30);
        f13 = std::fma(f13, f10, f11);
        f9 = f12 - f11;
        f12 = K(f13 * g0);
        f12 = double(::rex::ppc::fctid(f12));
        f12 = K(f12 * f30);
        f13 = f13 - f12;
        f13 = f13 + f9;
        f11 = K(f13 * g0);
        f11 = double(::rex::ppc::fctid(f11));
        f11 = K(f11 * f30);
        f12 = f12 + f11;
        f13 = f13 - f11;
        g0 = K(f12 * g0);
        f12 = Tb(40);
        if (g0 > f12) [[unlikely]] return PGR3P_NO(11);  // overflow reporter
        f12 = Tb(41);
        if (g0 < f12) [[unlikely]] return PGR3P_NO(12);  // underflow reporter
        if (IsNan(g0) || IsNan(f13)) [[unlikely]] return PGR3P_NO(13);
        const uint32_t kw = uint32_t(::rex::ppc::fctiwz(g0));
        a88kw = kw;
        if (a88mode != 2) a88mode = 3;
        uint64_t r11 = kw;
        if (f13 > 0.0) {
          r11 = r11 + 1;
          f13 = f13 - f30;
        }
        g0 = Tb(39);
        r10 = (uint32_t(r11) == 0) ? 32u : uint32_t(__builtin_clz(uint32_t(r11)));
        f12 = Tb(38);
        r9 = uint64_t(int64_t(int32_t(uint32_t(r11)) >> 4));
        const uint64_t ca = ((int32_t(uint32_t(r11)) < 0) && ((uint32_t(r11) & 0xFu) != 0)) ? 1 : 0;
        f12 = std::fma(f13, g0, f12);
        g0 = Tb(37);
        r10 = (uint32_t(r10) == 0) ? 32u : uint32_t(__builtin_clz(uint32_t(r10)));
        r9 = r9 + ca;
        r10 = ((uint32_t(r10) >> 5) & 1u) ^ 1u;
        r30 = r10 + r9;
        r10 = r31 + 8;
        r9 = uint32_t(r30 << 4);
        f12 = std::fma(f12, f13, g0);
        g0 = Tb(36);
        r11 = r9 - r11;
        r11 = uint32_t(r11 << 3);
        f12 = std::fma(f12, f13, g0);
        g0 = Tb(35);
        f12 = std::fma(f12, f13, g0);
        g0 = Tb(34);
        f12 = std::fma(f12, f13, g0);
        g0 = Tb(33);
        g0 = std::fma(f12, f13, g0);
        if ((uint32_t(r11) >> 3) > 16u) [[unlikely]] return PGR3P_NO(14);
        f12 = Tb(1 + uint32_t(uint32_t(r11) >> 3));
        g0 = std::fma(g0, f13, one);
        f30 = K(g0 * f12);
        if (IsNan(f30)) [[unlikely]] return PGR3P_NO(15);
        slot16 = B(f30);  // sub_82484E68 (f1 = f30)
        r3 = uint64_t(int64_t(int16_t(int32_t((uint32_t(B(f30) >> 48) >> 4) & 0x7FFu) - 1022)));
        r4 = r3 + r30;
      }
    }
    // A98C: put the exponent back (sub_82484E40); the reporter branches are declined
    if (int32_t(uint32_t(r4)) > 1024) [[unlikely]] return PGR3P_NO(16);
    if (int32_t(uint32_t(r4)) < -1021) [[unlikely]] return PGR3P_NO(17);
    {
      const uint64_t fb = B(f30);
      uint64_t t = r4 + 1022;
      slot16 = fb;
      t = uint32_t(t << 4);
      r10 = uint32_t(fb >> 48) & 0x800Fu;
      t = t | r10;
      const uint64_t nb = (fb & 0x0000FFFFFFFFFFFFull) | (uint64_t(uint16_t(t)) << 48);
      nbits = nb;
      result = K(D(nb) * f26);
    }
  }
finish:
  // the control helper (second call): zeros at A - 8
  FpcLeave(ctx);
  r3 = 248;
  r4 = kFpcMask;
  r5 = 0;
  r6 = 0;
  if (IsNan(result)) [[unlikely]] return PGR3P_NO(18);

  // ---- commit: the last value of every word the original writes, in the original's order of first write
  uint8_t* const P = ::banjo::hot::Raw(base, R - 368u);
#define P_ST64(a, v) do { if (!s.Note((a), 8)) [[unlikely]] return true; uint64_t t_ = __builtin_bswap64(uint64_t(v)); std::memcpy(P + ((a) - (R - 368u)), &t_, 8); } while (0)
#define P_ST32(a, v) do { if (!s.Note((a), 4)) [[unlikely]] return true; uint32_t t_ = __builtin_bswap32(uint32_t(v)); std::memcpy(P + ((a) - (R - 368u)), &t_, 4); } while (0)
  P_ST32(A, R);
  P_ST64(R + 16u, xb);
  P_ST64(R + 24u, yb);
  P_ST32(A - 96u, A);
  P_ST64(A - 8u, 0);
  if (s80) P_ST64(A - 80u, v80);
  if (inf310) {
    P_ST64(A - 24u, 0);
    P_ST64(A - 16u, 0);
    P_ST64(A - 40u, 0);
    P_ST64(A - 32u, 0);
    P_ST32(A - 128u, A);
    P_ST64(A + 24u, yb);
    if (cls310) P_ST64(A - 112u, yb);
    P_ST64(A + 88u, sval);
    ::banjo::hot::Card(base, A + 88u, 8);
  }
  if (logbr) {
    P_ST64(A - 24u, 0);
    P_ST64(A - 40u, 0);
    P_ST64(A - 32u, 0);
    P_ST32(A - 144u, A);
    P_ST64(A - 152u, 0);
    if (!lone) {
      P_ST64(A - 128u, lxlb);
      P_ST64(A - 160u, lm64);
      P_ST32(A - 64u, le_f);
      ::banjo::hot::Card(base, A - 64u, 4);
      P_ST64(A - 56u, lr9_f);
    }
  }
  if (gen) {
    P_ST64(A - 16u, nbits);
    P_ST32(A + 80u, uint32_t(eg));
    ::banjo::hot::Card(base, A + 80u, 4);
    if (a88mode == 1) P_ST32(A + 88u, a88n);
    if (a88mode == 2) P_ST64(A + 88u, a88d);
    if (a88mode >= 2) P_ST32(A + 88u, a88kw);
  }
  P_ST64(A + 16u, slot16);
#undef P_ST64
#undef P_ST32
  ctx.r3.u64 = r3;
  ctx.r4.u64 = r4;
  ctx.r5.u64 = r5;
  ctx.r6.u64 = r6;
  ctx.r7.u64 = r7;
  ctx.r8.u64 = r8;
  ctx.r9.u64 = r9;
  ctx.r10.u64 = r10;
  ctx.f2.f64 = f2;
  ctx.f7.f64 = f7;
  ctx.f8.f64 = f8;
  ctx.f9.f64 = f9;
  ctx.f10.f64 = f10;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  ctx.f1.f64 = result;
  ctx.lr = lrw;  // the _fpclass epilogue writes the LR back from its stack word (zero-extended)
  return true;
}
}  // namespace n_8247A498
// =====================================================================================================================
// sub_8247A310 - pow's infinity helper (1 caller, 8247A498): (x = f1, y = f2, out = r5) -> r3. Frame 128 bytes. Called only with an
// infinity in x or y; the native takes any x and y but NaN (the original's unordered compares are not transcribed).
//   y = +inf: |x| > 1 -> +inf, |x| < 1 -> +0, |x| == 1 -> 1.0;  y = -inf: the reverse, and |x| == 1 -> r3 = 1 with the indefinite NaN;
//   x = +inf: y > 0 -> +inf, y < 0 -> +0, y == 0 -> 1.0;  x = -inf: the classifier 8247A2A0 on y (odd integer), y > 0 -> -+inf,
//   y == 0 -> 1.0, y < 0 -> -+0;  otherwise nothing is stored and r3 = 0.
// Guest writes: the LR word at r1 - 8, four dead saves (zero) at r1 - 24, - 16, - 40, - 32, the back chain at r1 - 128, x and y at
// r1 + 16 and r1 + 24, the classifier's spill of y at r1 - 112 (x = -inf), the answer at *r5 (a card). Registers: r3, r9, r10, f13
// (y = +-inf: 1.0, x = -inf: the classifier's), f1 (= y, x = -inf), lr. Declines: a NaN operand, a stack straddle, an out address that overlaps the frame.
namespace n_8247A310 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr3p;
  if (!PGR3P_ON(kPowInf)) [[unlikely]] return false;
  const uint32_t R = ctx.r1.u32;
  const uint32_t out = ctx.r5.u32;
  const uint64_t xb = ctx.f1.u64, yb = ctx.f2.u64;
  if (R < 0x1000u || !Straight(R - 136u, 184u) || !Straight(out, 8u)) [[unlikely]] return false;
  if (uint64_t(out) + 8 > R - 136u && out < R + 48u) [[unlikely]] return false;  // the out word must be outside the frame
  if (((uint32_t(xb >> 48) & 0x7FF0u) == 0x7FF0u && (xb << 12) != 0) || ((uint32_t(yb >> 48) & 0x7FF0u) == 0x7FF0u && (yb << 12) != 0)) [[unlikely]]
    return false;
  ctx.fpscr.disableFlushMode();
  const uint32_t lrw = uint32_t(ctx.lr);
  const InfOut o = Inf310(xb, yb);
  uint8_t* const P = ::banjo::hot::Raw(base, R - 136u);
#define P_ST64(a, v) do { if (!s.Note((a), 8)) [[unlikely]] return true; uint64_t t_ = __builtin_bswap64(uint64_t(v)); std::memcpy(P + ((a) - (R - 136u)), &t_, 8); } while (0)
#define P_ST32(a, v) do { if (!s.Note((a), 4)) [[unlikely]] return true; uint32_t t_ = __builtin_bswap32(uint32_t(v)); std::memcpy(P + ((a) - (R - 136u)), &t_, 4); } while (0)
  P_ST32(R - 8u, lrw);
  P_ST64(R - 24u, 0);
  P_ST64(R - 16u, 0);
  P_ST64(R - 40u, 0);
  P_ST64(R - 32u, 0);
  P_ST32(R - 128u, R);
  P_ST64(R + 16u, xb);
  P_ST64(R + 24u, yb);
  if (o.cls) P_ST64(R - 112u, yb);
#undef P_ST64
#undef P_ST32
  if (o.stored) {
    if (!s.Note(out, 8)) [[unlikely]] return true;
    W64(base, out, o.sval);
    ::banjo::hot::Card(base, out, 8);
  }
  ctx.r3.u64 = o.r30;
  ctx.r9.u64 = 0x7FF00000u;
  ctx.r10.u64 = o.r10;
  if (o.f13set) ctx.f13.f64 = o.f13;
  if (o.cls) ctx.f1.u64 = yb;  // fmr f1,f31 before the classifier call
  ctx.lr = lrw;
  return true;
}
}  // namespace n_8247A310
}  // namespace banjo::hand
