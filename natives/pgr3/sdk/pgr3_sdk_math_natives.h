// Project Gotham Racing 3 (XDK 2.0.2099, title 4D5307D1) - hand-written natives of the statically linked C runtime's
// DOUBLE-PRECISION MATH routines (sin, cos, atan, atan2, exp, the integer classifier pow uses, the matherr-style wrappers
// asin / acos, tan, log / log10, fmod, modf, pow) and the C++ runtime's dynamic_cast core.
//
// Form: the same as Katamari's katamari_sdk_math_natives.h and banjo_hand_natives.h (namespace banjo::hand::n_<ADDR>,
// template <class S> bool Native(PPCContext&, uint8_t*, S&)); false declines (nothing written yet, except that the flush
// mode may already be off, which every original also switches off before it does any arithmetic) and the recompiled
// copy runs. Every native was written from the processed generated code of THIS game's function
// (app/generated/renut_recomp.*.cpp), statement by statement; notes.md has the identity, evidence, constants, order of
// operations, writes and register effects of each.
//
// How to put it in: include after banjo_hand_natives.h. Nothing here needs another file: Raw, Card and PhysOff come from
// cpu/banjo_hot_common.h. PGR3M_ON(key) is the kill switch (default on); the integrator defines it before the include,
// e.g.   #define PGR3M_ON(k) ::banjo::hand::On(<the id of the same name>)   and adds one id per key of pgr3m::Key.
//
// Floating-point rules shared by all of them (the originals' own):
//   * every double operation is the same operation in the same order as in the generated code; std::fma stands where the
//     guest has a fused instruction (fmadd, fmsub, fnmsub, fnmadd) and nowhere else; a product that the guest adds or
//     subtracts in a SEPARATE instruction goes through K() (an empty asm that keeps it a rounded product), so that no
//     compiler flag (-ffp-contract=fast) can fuse it;
//   * fnmsub / fnmadd are REX_FNEG_FUSED (the tree's macro: plain negation or rex::ppc::FusedNeg as the generated code is
//     built), so the native does whatever the generated code is built to do;
//   * the flush mode is switched off (ctx.fpscr.disableFlushMode()) where every original switches it off: at its first
//     floating-point operation (in the classifier: after the denormal exit, as the original);
//   * a NaN INPUT is declined (the machine copy runs): which NaN comes out of two NaN operands depends on the operand
//     order of the host instruction, which a compiler is free to commute. A NaN in anything the native would write that
//     the original computes (a register or a stack word) is declined too; NaN constants the original loads from the
//     image are written as the image holds them;
//   * constants are the image's bit patterns (verified by the host test, which runs the originals over the image).
#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include <rex/ppc/context.h>
#include <rex/ppc/diet_ops.h>

#include "cpu/banjo_hot_common.h"

#ifndef PGR3M_ON
#define PGR3M_ON(k) true
#endif
#ifndef REX_FNEG_FUSED
#define REX_FNEG_FUSED(x) (-(x))
#endif

namespace banjo::hand {
namespace pgr3m {

enum Key : uint32_t { kSin, kCos, kAtan, kAtan2, kExp, kFpclass, kAsinAcos, kTan, kLog, kFmod, kModf, kPow, kDynCast };

constexpr uint64_t kSign = 0x8000000000000000ull;
constexpr uint64_t kQNanIndefinite = 0xFFF8000000000000ull;  // the word at 0x82543028
constexpr uint64_t kPosInf = 0x7FF0000000000000ull;          // the word at 0x82543020
constexpr uint64_t kOne = 0x3FF0000000000000ull;             // 0x82001268
constexpr uint64_t kHalf = 0x3FE0000000000000ull;            // 0x8200C0B0
// The sign-extended 64-bit register images the originals build with lis / addi.
constexpr uint64_t kLis8200 = 0xFFFFFFFF82000000ull;  // lis r,-32256
constexpr uint64_t kLis8254 = 0xFFFFFFFF82540000ull;  // lis r,-32172

[[gnu::always_inline]] inline double D(uint64_t b) { return std::bit_cast<double>(b); }
[[gnu::always_inline]] inline uint64_t B(double d) { return std::bit_cast<uint64_t>(d); }
// The result of a separate guest multiply stays a rounded product (no fusion with a following add or subtract).
[[gnu::always_inline]] inline double K(double t) {
#if defined(__aarch64__) || defined(_M_ARM64)
  __asm__("" : "+w"(t));
#elif defined(__x86_64__) || defined(__i386__)
  __asm__("" : "+x"(t));
#endif
  return t;
}
// lfs at byte offset off of a table of big-endian doubles held as bit patterns (the image is big-endian: the word at
// offset 0 is the HIGH half of entry 0), converted to double as the original does (double(float)).
[[gnu::always_inline]] inline double Fw(const uint64_t* t, uint32_t off) {
  const uint32_t w = uint32_t(t[off >> 3] >> ((off & 4u) ? 0 : 32));
  return double(std::bit_cast<float>(w));
}
// lfd at byte offset off.
[[gnu::always_inline]] inline double Td(const uint64_t* t, uint32_t off) { return D(t[off >> 3]); }
[[gnu::always_inline]] inline double Neg(double d) { return D(B(d) ^ kSign); }   // fneg: the bits' sign flipped
[[gnu::always_inline]] inline double Abs(double d) { return D(B(d) & ~kSign); }  // fabs
[[gnu::always_inline]] inline bool IsNan(double d) { return d != d; }
[[gnu::always_inline]] inline bool Ge0(double d) { return ::rex::ppc::GeZeroAnyMode(d); }  // fsel's test
// An int64 result register (fctid / fctidz) as the register's double image, and back.
[[gnu::always_inline]] inline double I2D(int64_t v) { return D(uint64_t(v)); }
[[gnu::always_inline]] inline double FromInt(double regimage) { return double(int64_t(B(regimage))); }  // fcfid

// Stack words (and the other guest words the natives store).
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
[[gnu::always_inline]] inline uint64_t R64(uint8_t* base, uint32_t a) {
  uint64_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 8);
  return __builtin_bswap64(v);
}
[[gnu::always_inline]] inline uint32_t R32(uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline uint32_t R16(uint8_t* base, uint32_t a) {
  uint16_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 2);
  return __builtin_bswap16(v);
}
[[gnu::always_inline]] inline uint32_t R8(uint8_t* base, uint32_t a) { return *::banjo::hot::Raw(base, a); }
// n >= 1 bytes from a on one side of the PC build's physical-address split (and no wrap round 4 GB).
[[gnu::always_inline]] inline bool Straight(uint32_t a, uint32_t n) {
  if (uint64_t(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(a + n - 1u);
}

// ---------------------------------------------------------------------------------------------------------------------
// The image's constant tables as big-endian bit patterns, entry i = the doubleword at table + 8 i.
// 0x82542890: sin / cos. Floats at +24 {0.0, 1.0}, +32 {-1.0, 0.5}.
constexpr uint64_t kSinTbl[16] = {
    0x3FF921FB54442D18ull, 0x3FD45F306DC9C883ull, 0x41AA39DE00000000ull, 0x000000003F800000ull,
    0xBF8000003F000000ull, 0x400921FB54400000ull, 0x3DE0B4611A600000ull, 0xBFC5555555555555ull,
    0x3F811111111110B0ull, 0xBF2A01A01A013E1Aull, 0x3EC71DE3A524F063ull, 0xBE5AE6454B5DC0ABull,
    0x3DE6123C686AD430ull, 0xBD6AE420DC08499Cull, 0x3CE880FF6993DF95ull, 0x0000000000000000ull,
};
// 0x82542910: atan / atan2. +168 and +176 are floats {0.0, 0.5} and {1.0, 0.0}.
constexpr uint64_t kAtanTbl[28] = {
    0x3E46A09E667F3BCDull, 0x3FF921FB54442D18ull, 0x400921FB54442D18ull, 0x3FD126145E9ECD56ull,
    0x3FE76CF5D0B09955ull, 0x3FFBB67AE8584CAAull, 0x7FD0000000000000ull, 0xC02B60A651061CE2ull,
    0xC034817FB9E2BCCBull, 0xC020FD3F5C8D6A63ull, 0xBFEACD7AD9B187BDull, 0x4044887CBCC495A9ull,
    0x40558A12040B6DA5ull, 0x404DCA0A320DA3D7ull, 0x402E0C49E14AC710ull, 0x3FF0000000000000ull,
    0x0000000000000000ull, 0x3FE0C152382D7366ull, 0x3FF921FB54442D18ull, 0x3FF0C152382D7366ull,
    0x0010000000000000ull, 0x000000003F000000ull, 0x3F80000000000000ull, 0x4415AF1D78B58C40ull,
    0x3FF921FB54400000ull, 0x3DD0B4611A600000ull, 0x8247BE9800000000ull, 0x0000000000000000ull,
};

}  // namespace pgr3m


namespace pgr3m {
// The C runtime's floating-point environment helper sub_82485030(r3 = 248, r4 = 0xFFFFFFFFC007FEFF) that every matherr-style
// wrapper (asin / acos, tan, log, fmod, modf, pow) calls first and last: mffs, a read-modify-write of the low word through
// the stack at r1 - 8 / r1 - 4, mtfsf. The first call clears the rounding bits (to-nearest for the whole computation), the
// second puts the old ones back. A native takes only the case the host is already in round-to-nearest (loadFromHost() == 0,
// the game never leaves it): then both calls store zeros, leave r3 = 248, r5 = 0, r6 = 0, and mtfsf changes nothing. The
// loadFromHost / storeFromGuest calls are the original's own, in its order, so the context's csr word ends as the original's.
constexpr uint64_t kFpcMask = 0xFFFFFFFFC007FEFFull;  // r4 = lis -16377 | 65279
[[gnu::always_inline]] inline bool FpcEnter(PPCContext& ctx) {
  if (ctx.fpscr.loadFromHost() != 0) return false;
  ctx.fpscr.storeFromGuest(0);
  return true;
}
[[gnu::always_inline]] inline void FpcLeave(PPCContext& ctx) {
  (void)ctx.fpscr.loadFromHost();
  ctx.fpscr.storeFromGuest(0);
}
// sub_82486E80: round to nearest even by the 2^52 trick (the C runtime's nearbyint); f4 = 0.0 and f5 = 2^52 are written
// always, f6 = |x| when x != 0, f1 when x is rounded.
struct NearOut {
  double f1, f4, f5, f6;
  bool wrote_f6;
};
[[gnu::always_inline]] inline NearOut Nearbyint(double f1) {
  NearOut o;
  o.f4 = 0.0;
  o.f5 = D(0x4330000000000000ull);
  o.f6 = 0.0;
  o.wrote_f6 = false;
  o.f1 = f1;
  if (f1 == o.f4) return o;
  o.f6 = Abs(f1);
  o.wrote_f6 = true;
  if (!(o.f6 < o.f5)) return o;
  if (!(f1 < o.f4)) {
    o.f4 = f1 + o.f5;
    o.f1 = o.f4 - o.f5;
  } else {
    o.f4 = f1 - o.f5;
    o.f1 = o.f4 + o.f5;
  }
  return o;
}
}  // namespace pgr3m

// A guest store of the native: noted first (the guard's write log), then made; if the log says the run is over, the native
// returns true without writing the rest (the first agent's convention).
#define PGR3M_ST64(a, v) do { if (!s.Note((a), 8)) [[unlikely]] return true; ::banjo::hand::pgr3m::W64(base, (a), (v)); } while (0)
#define PGR3M_ST32(a, v) do { if (!s.Note((a), 4)) [[unlikely]] return true; ::banjo::hand::pgr3m::W32(base, (a), (v)); } while (0)
#define PGR3M_ST16(a, v) do { if (!s.Note((a), 2)) [[unlikely]] return true; ::banjo::hand::pgr3m::W16(base, (a), (v)); } while (0)

// =====================================================================================================================
// sub_8247A2A0 - the integer classifier pow uses: r3 = 2 if x (f1) is an even integer (zero included), 1 if an odd
// integer, 0 otherwise (non-integers, denormals, infinities, NaN, integers beyond 2^63 where fctid saturates). The integer
// test is double(fctid(x)) == x in the guest's rounding mode, the parity test the same on x * 0.5. Stores x at r1 + 16.
// A nonzero denormal returns 0 BEFORE the flush mode is switched off (as the original). No NaN result is possible, so a
// NaN x is not declined. Registers: r3, f13 (only when the integer test passed). Guest writes: 8 bytes at r1 + 16.
namespace n_8247A2A0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr3m;
  if (!PGR3M_ON(kFpclass)) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  const uint32_t slot = ctx.r1.u32 + 16u;
  if (!Straight(slot, 8)) [[unlikely]] return false;
  const uint64_t xb = B(x);
  uint64_t r3;
  bool wrote_f13 = false;
  double f13 = 0.0;
  if ((uint32_t(xb >> 48) & 0x7FF0u) == 0 && ((uint32_t(xb >> 32) & 0xFFFFFu) != 0 || uint32_t(xb) != 0)) {
    r3 = 0;  // a nonzero denormal
  } else {
    ctx.fpscr.disableFlushMode();
    double f0 = double(::rex::ppc::fctid(x));
    if (!(f0 == x)) {
      r3 = 0;
    } else {
      f0 = x * D(kHalf);
      f13 = double(::rex::ppc::fctid(f0));
      wrote_f13 = true;
      r3 = (f13 == f0) ? 2 : 1;
    }
  }
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  W64(base, slot, xb);
  if (wrote_f13) ctx.f13.f64 = f13;
  ctx.r3.u64 = r3;
  return true;
}
}  // namespace n_8247A2A0

// =====================================================================================================================
// sub_82479650 sin(x) and sub_82479728 cos(x), table at 0x82542890 (a table lookup per use as the originals).
// sin: n = round(|x| / pi) (fctid, the guest's rounding mode), r = |x| - n pi in two fused steps (pi as 3.14159265346825 +
// 1.2154e-10), a degree-13 odd polynomial in r^2, sign flipped for odd n, times the sign of x (+-1.0 by fsel); |x| >= 2.2e8
// (and +-inf) gives the indefinite NaN constant from the image. x = +-0 returns with f1 unchanged.
// Guest writes: sin: |x| bits at r1 - 8 and the int64 n (fctidz) at r1 - 16; cos: the int64 n at r1 - 16.
// Registers: sin f1 (not for +-0), f2-f13, r8, r9, r10; cos f1-f11, f12, f13, r9, r10. Declines: NaN x, stack straddle.
namespace n_82479650 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr3m;
  if (!PGR3M_ON(kSin)) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  const uint32_t r1 = ctx.r1.u32;
  if (IsNan(x) || !Straight(r1 - 16u, 16)) [[unlikely]] return false;
  ctx.fpscr.disableFlushMode();
  double f12 = Abs(x);
  double f9 = Fw(kSinTbl, 28), f0 = Fw(kSinTbl, 32);
  f0 = Ge0(x) ? f9 : f0;
  f9 = Td(kSinTbl, 8);
  f9 = f9 * f12;
  double f13 = Td(kSinTbl, 40), f11 = Td(kSinTbl, 48), f10 = Td(kSinTbl, 112);
  double f8 = I2D(::rex::ppc::fctid(f9));
  f9 = f0;
  f0 = FromInt(f8);
  double f6 = REX_FNEG_FUSED(std::fma(f13, f0, -f12));
  double f7 = I2D(::rex::ppc::fctidz(f0));
  const uint64_t n = B(f7);  // stored at r1 - 16 and read back
  f13 = REX_FNEG_FUSED(std::fma(f11, f0, -f6));
  f11 = Td(kSinTbl, 104);
  f0 = f13 * f13;
  double f5 = std::fma(f10, f0, f11);
  f11 = Td(kSinTbl, 96);
  double f4 = std::fma(f5, f0, f11);
  f11 = Td(kSinTbl, 88);
  double f3 = std::fma(f4, f0, f11);
  f11 = Td(kSinTbl, 80);
  const uint64_t r9 = n & 1u;
  double f2 = std::fma(f3, f0, f11);
  f11 = Td(kSinTbl, 72);
  f10 = std::fma(f2, f0, f11);
  f11 = Td(kSinTbl, 64);
  f8 = std::fma(f10, f0, f11);
  f11 = Td(kSinTbl, 56);
  f7 = std::fma(f8, f0, f11);
  f11 = D(kOne);
  f6 = std::fma(f7, f0, f11);
  f0 = f6 * f13;
  if (r9 != 0) f0 = Neg(f0);
  f13 = Td(kSinTbl, 16);
  f5 = f0 * f9;
  f4 = f12 - f13;
  const uint64_t xabs = B(f12);
  f0 = Ge0(f4) ? D(kQNanIndefinite) : f5;
  if (IsNan(f2) || IsNan(f3) || IsNan(f4) || IsNan(f5) || IsNan(f6) || IsNan(f7) || IsNan(f8) || IsNan(f10))
    [[unlikely]] return false;
  if (!s.Note(r1 - 16u, 16)) [[unlikely]] return true;
  W64(base, r1 - 16u, n);
  W64(base, r1 - 8u, xabs);
  if (xabs != 0) ctx.f1.f64 = f0;
  ctx.f2.f64 = f2;
  ctx.f3.f64 = f3;
  ctx.f4.f64 = f4;
  ctx.f5.f64 = f5;
  ctx.f6.f64 = f6;
  ctx.f7.f64 = f7;
  ctx.f8.f64 = f8;
  ctx.f9.f64 = f9;
  ctx.f10.f64 = f10;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  ctx.r8.u64 = xabs;
  ctx.r9.u64 = r9;
  ctx.r10.u64 = kLis8254;
  return true;
}
}  // namespace n_82479650

namespace n_82479728 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr3m;
  if (!PGR3M_ON(kCos)) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  const uint32_t r1 = ctx.r1.u32;
  if (IsNan(x) || !Straight(r1 - 16u, 8)) [[unlikely]] return false;
  double f12 = Abs(x);
  double f0 = Td(kSinTbl, 0);
  ctx.fpscr.disableFlushMode();
  double f13 = Fw(kSinTbl, 36);
  double f10 = Td(kSinTbl, 40);
  const double f11a = f0 + f12;
  double f11 = f11a;
  f0 = Td(kSinTbl, 8);
  double f9 = Td(kSinTbl, 48), f8 = Td(kSinTbl, 112);
  f0 = f0 * f11;
  double f7 = I2D(::rex::ppc::fctid(f0));
  f0 = FromInt(f7);
  f7 = f0;
  f0 = f0 - f13;
  double f6 = I2D(::rex::ppc::fctidz(f7));
  const uint64_t n = B(f6);  // stored at r1 - 16 and read back
  double f5 = REX_FNEG_FUSED(std::fma(f10, f0, -f12));
  f10 = Td(kSinTbl, 104);
  f13 = REX_FNEG_FUSED(std::fma(f9, f0, -f5));
  f0 = f13 * f13;
  double f4 = std::fma(f8, f0, f10);
  f10 = Td(kSinTbl, 96);
  double f3 = std::fma(f4, f0, f10);
  f10 = Td(kSinTbl, 88);
  double f2 = std::fma(f3, f0, f10);
  f10 = Td(kSinTbl, 80);
  const uint64_t r9 = n & 1u;
  double f1 = std::fma(f2, f0, f10);
  f10 = Td(kSinTbl, 72);
  f9 = std::fma(f1, f0, f10);
  f10 = Td(kSinTbl, 64);
  f8 = std::fma(f9, f0, f10);
  f10 = Td(kSinTbl, 56);
  f7 = std::fma(f8, f0, f10);
  f10 = D(kOne);
  f6 = std::fma(f7, f0, f10);
  f0 = f6 * f13;
  if (r9 != 0) f0 = Neg(f0);
  f10 = Td(kSinTbl, 16);
  f5 = f11a - f10;
  f11 = Fw(kSinTbl, 24);
  const bool zero = (f12 == f11);
  f13 = D(kQNanIndefinite);
  f1 = Ge0(f5) ? f13 : f0;
  if (zero) f1 = Fw(kSinTbl, 28);
  if (IsNan(f2) || IsNan(f3) || IsNan(f4) || IsNan(f5) || IsNan(f6) || IsNan(f7) || IsNan(f8) || IsNan(f9) ||
      IsNan(f10) || IsNan(f11a) || (!Ge0(f5) && IsNan(f1)))
    [[unlikely]] return false;
  if (!s.Note(r1 - 16u, 8)) [[unlikely]] return true;
  W64(base, r1 - 16u, n);
  ctx.f1.f64 = f1;
  ctx.f2.f64 = f2;
  ctx.f3.f64 = f3;
  ctx.f4.f64 = f4;
  ctx.f5.f64 = f5;
  ctx.f6.f64 = f6;
  ctx.f7.f64 = f7;
  ctx.f8.f64 = f8;
  ctx.f9.f64 = f9;
  ctx.f10.f64 = f10;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  ctx.r9.u64 = r9;
  ctx.r10.u64 = kLis8254;
  return true;
}
}  // namespace n_82479728

// =====================================================================================================================
// atan (sub_8247A088) and atan2 (sub_8247A170): the same reduction and rational polynomial with the table at 0x82542910.
namespace pgr3m {
// The polynomial block shared by both (0x8247A0E8.. / 0x8247A214..): f13 = the reduced argument, r10 the quadrant index;
// returns f0 = f13 + f13 * f0 * P / Q (negated when r10 > 1, signed 32-bit) and the registers f10-f12 as the original leaves them.
struct AtanOut {
  double f0, f10, f11, f12;
};
[[gnu::always_inline]] inline AtanOut AtanTail(double f13, uint64_t r10) {
  AtanOut o;
  double f0 = K(f13 * f13);
  double f11 = Td(kAtanTbl, 112);
  double f12 = Td(kAtanTbl, 80);
  const bool gt = int32_t(uint32_t(r10)) > 1;
  double f10 = f11 + f0;
  f11 = Td(kAtanTbl, 72);
  f11 = std::fma(f12, f0, f11);
  f12 = Td(kAtanTbl, 104);
  f10 = std::fma(f10, f0, f12);
  f12 = Td(kAtanTbl, 64);
  f11 = std::fma(f11, f0, f12);
  f12 = Td(kAtanTbl, 96);
  f10 = std::fma(f10, f0, f12);
  f12 = Td(kAtanTbl, 56);
  f11 = std::fma(f11, f0, f12);
  f12 = Td(kAtanTbl, 88);
  f12 = std::fma(f10, f0, f12);
  f0 = f11 * f0;
  f0 = f0 * f13;
  f0 = f0 / f12;
  f0 = f0 + f13;
  if (gt) f0 = Neg(f0);
  o.f0 = f0;
  o.f10 = f10;
  o.f11 = f11;
  o.f12 = f12;
  return o;
}
}  // namespace pgr3m

// sub_8247A088 - atan(x). |x| > 1: x := 1 / |x| (r10 = 2); then if the argument exceeds tan(pi/12) = 0.2679...:
// x := (sqrt3 x - 1) / (sqrt3 + x) (r10 += 1); the polynomial; the table word {0, pi/6, pi/2, pi/3} indexed by r10 added;
// the sign of x applied by fsel. |x| > 4.49e307 (and +-inf) returns +-pi/2 at once (r10 untouched there); x = +-0 returns
// with f1 unchanged. Stores |x| (bits) at r1 - 16. Registers: f1 (not for +-0), f10-f13, r10.
namespace n_8247A088 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr3m;
  if (!PGR3M_ON(kAtan)) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  const uint32_t slot = ctx.r1.u32 - 16u;
  if (IsNan(x) || !Straight(slot, 8)) [[unlikely]] return false;
  const uint64_t xabs = B(x) & ~kSign;
  double f13 = D(xabs);
  ctx.fpscr.disableFlushMode();
  double f0 = Fw(kAtanTbl, 176);  // 1.0
  double f12 = ctx.f12.f64, f11 = ctx.f11.f64, f10 = ctx.f10.f64;
  uint64_t r10 = ctx.r10.u64;
  bool big = false;
  if (f13 > f0) {
    f12 = Td(kAtanTbl, 48);  // 4.49e307
    if (f13 > f12) {
      f0 = D(kAtanTbl[1]);  // pi/2, raw bits (lfd into f0)
      big = true;
    } else {
      r10 = 2;
      f13 = f0 / f13;
    }
  } else {
    r10 = 0;
  }
  if (!big) {
    f12 = Td(kAtanTbl, 24);
    if (f13 > f12) {
      f12 = Td(kAtanTbl, 40);
      r10 = r10 + 1;
      f11 = f12 + f13;
      f0 = std::fma(f12, f13, -f0);
      f13 = f0 / f11;
    }
    const AtanOut o = AtanTail(f13, r10);
    f10 = o.f10;
    f11 = o.f11;
    f12 = o.f12;
    r10 = uint32_t(uint32_t(r10) << 3);
    f13 = Td(kAtanTbl, 128 + uint32_t(r10));
    f0 = f13 + o.f0;
  }
  f13 = Neg(f0);
  const double res = Ge0(x) ? f0 : f13;
  if (IsNan(res) || IsNan(f10) || IsNan(f11) || IsNan(f12)) [[unlikely]] return false;
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  W64(base, slot, xabs);
  if (xabs != 0) ctx.f1.f64 = res;
  ctx.f10.f64 = f10;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  ctx.r10.u64 = r10;
  return true;
}
}  // namespace n_8247A088

// sub_8247A170 - atan2(y = f1, x = f2). Stores f1 at r1 + 16 and f2 at r1 + 24. x = +-0: y = +-0 gives y unchanged (x = +0)
// or +-pi (x = -0, the sign of y), else +-pi/2 / (pi - pi/2); otherwise the quotient min(|y|,|x|) / max(|y|,|x|) (r10 = 2
// when |y| > |x|) through the same reduction and polynomial as atan, then pi - r for x < 0 (fsel on f2) and the sign of y
// (the high word of the stored f1). Registers: f1 (not when x = +0 and y = +-0), f10-f13, r9, r10.
namespace n_8247A170 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr3m;
  if (!PGR3M_ON(kAtan2)) [[unlikely]] return false;
  const double y = ctx.f1.f64, x = ctx.f2.f64;
  const uint32_t slot = ctx.r1.u32 + 16u;
  if (IsNan(y) || IsNan(x) || !Straight(slot, 16)) [[unlikely]] return false;
  ctx.fpscr.disableFlushMode();
  const uint64_t yb = B(y), xb = B(x);
  double f0 = Fw(kAtanTbl, 168);  // 0.0
  double f12 = ctx.f12.f64, f13 = ctx.f13.f64, f11 = ctx.f11.f64, f10 = ctx.f10.f64;
  uint64_t r10 = ctx.r10.u64, r9 = ctx.r9.u64;
  double f1 = y;
  bool set_f1 = false;
  bool done = false;
  if (x == f0) {
    if (y == f0) {
      r10 = uint32_t(xb >> 32) & 0x80000000u;
      if (r10 != 0) {
        r10 = uint32_t(yb >> 32) & 0x80000000u;
        f0 = Td(kAtanTbl, 16);  // pi
        f1 = (r10 == 0) ? f0 : Neg(f0);
        set_f1 = true;
      }
      done = true;
    } else {
      f0 = Td(kAtanTbl, 8);  // pi/2 raw bits
    }
  } else {
    f12 = Abs(x);
    r10 = 0;
    f13 = Abs(y);
    f0 = f12;
    if (f13 > f0) {
      f0 = f13;
      r10 = 2;
      f13 = f12;
    }
    f13 = f13 / f0;
    f0 = Td(kAtanTbl, 24);
    if (f13 > f0) {
      f0 = Td(kAtanTbl, 40);
      r10 = r10 + 1;
      f12 = Fw(kAtanTbl, 176);  // 1.0
      f11 = f0 + f13;
      f0 = std::fma(f0, f13, -f12);
      f13 = f0 / f11;
    }
    const AtanOut o = AtanTail(f13, r10);
    f10 = o.f10;
    f11 = o.f11;
    f12 = o.f12;
    r10 = uint32_t(uint32_t(r10) << 3);
    r9 = uint64_t(kLis8254 + 10512u + 128u);
    f13 = Td(kAtanTbl, 128 + uint32_t(r10));
    f0 = f13 + o.f0;
  }
  if (!done) {
    f13 = Td(kAtanTbl, 16);  // pi
    f13 = f13 - f0;
    f1 = Ge0(x) ? f0 : f13;
    if ((uint32_t(yb >> 32) & 0x80000000u) != 0) f1 = Neg(f1);
    set_f1 = true;
  }
  if ((set_f1 && IsNan(f1)) || IsNan(f10) || IsNan(f11) || IsNan(f12) || IsNan(f13)) [[unlikely]] return false;
  if (!s.Note(slot, 16)) [[unlikely]] return true;
  W64(base, slot, yb);
  W64(base, slot + 8u, xb);
  if (set_f1) ctx.f1.f64 = f1;
  ctx.f10.f64 = f10;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  ctx.r9.u64 = r9;
  ctx.r10.u64 = r10;
  return true;
}
}  // namespace n_8247A170

// =====================================================================================================================
// sub_8247D750 - exp(x), table at 0x82120598 and the constants 0x821205B0.. (all read through REX_RO_U64 by the original).
// n = round(x log2 e) (fctid), r = x - n ln2 (one fused step, ln2 = 0x3FE62E42FEFA39EF), a rational function
// 0.5 + r P / (Q - r P) (as r P / (Q - r P) + 0.5), the result scaled by adding n + 1 to the exponent field THROUGH THE
// STACK (the low word of fctiwz(n) stored at r1 - 32 and read back; when n + 1 != 0 the result is stored three times and
// the halfword at r1 - 32 replaced), then fsel clamps: x - 709.78 >= 0 gives +inf, -708.39 - x >= 0 gives +0 (the +0
// wins). Guest writes: stw of the fctiwz low word at r1 - 32 with its store card always; when scaled the f64 result at
// r1 - 24, r1 - 16 and r1 - 32 (the last with its top halfword replaced). Registers: f1, f10-f13, r8 (scaled path only),
// r9, r10. Declines: NaN x, a NaN in the computed values that are written (the huge-argument garbage), stack straddle.
namespace n_8247D750 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr3m;
  if (!PGR3M_ON(kExp)) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  const uint32_t r1 = ctx.r1.u32;
  if (IsNan(x) || !Straight(r1 - 32u, 24)) [[unlikely]] return false;
  const uint32_t slot = r1 - 32u;
  double f13 = D(0x3FE62E42FEFA39EFull);
  double f0 = D(0x3FF71547652B8ECBull);
  ctx.fpscr.disableFlushMode();
  f0 = x * f0;
  double f12 = D(0x3EF152A46F58DC1Cull), f11 = D(0x3F403F996FDE3809ull);
  f0 = I2D(::rex::ppc::fctid(f0));
  f0 = FromInt(f0);
  f13 = REX_FNEG_FUSED(std::fma(f0, f13, -x));
  const uint32_t word = uint32_t(uint64_t(::rex::ppc::fctiwz(f0)));  // low word of f10: stored at r9 = r1 - 32, read back
  double f10 = D(0x3F7C70E46FB3F6E0ull);
  f0 = f13 * f13;
  f10 = std::fma(f0, f12, f10);
  f12 = D(0x3FAC718E714251B3ull);
  f11 = std::fma(f0, f11, f12);
  f12 = D(0x3FD0000000000000ull);
  f10 = std::fma(f10, f0, f12);
  f12 = D(0x3FE0000000000000ull);
  f11 = std::fma(f11, f0, f12);
  f0 = K(f10 * f13);
  f13 = f11 - f0;
  uint64_t r10 = uint64_t(word) + 1u;  // ctx.r10.s64 = word + 1 (word zero-extended)
  f0 = f0 / f13;
  f0 = f0 + f12;
  if (IsNan(f0)) [[unlikely]] return false;
  uint64_t r9 = uint64_t(int64_t(ctx.r1.s64) + -32);
  uint64_t r8 = ctx.r8.u64;
  const bool scaled = uint32_t(r10) != 0;
  uint64_t fb = B(f0);
  uint16_t top = 0;
  if (scaled) {
    // f0 stored at -24, -16, -32; lhz at -24 and -16 read the top halfword h of f0; the exponent field is replaced by
    // h's exponent + n + 1 (through r9 = extsh(((h >> 4) & 0x7FF) - 1022)), the halfword stored back at -32.
    const uint32_t h = uint32_t(fb >> 48);
    r8 = h;
    r9 = (h >> 4) & 0x7FFu;
    r9 = uint64_t(int64_t(r9) + -1022);
    r9 = uint64_t(int64_t(int16_t(r9)));
    r10 = r9 + r10;
    r10 = uint64_t(int64_t(r10) + 1022);
    r10 = uint32_t(uint32_t(r10) << 4);
    r8 = r8 & 32783u;
    r10 = r10 | r8;
    top = uint16_t(r10);
  }
  // clamps
  f12 = D(0x40862E42FEFA39F8ull);
  const double f10b = x - f12;
  f11 = D(0xC086232BDD7ABCDAull);
  f11 = f11 - x;
  f13 = D(kPosInf);
  f12 = D(0x0000000000000000ull);
  const double fin = scaled ? D((fb & 0x0000FFFFFFFFFFFFull) | (uint64_t(top) << 48)) : f0;
  const double g = Ge0(f10b) ? f13 : fin;
  const double f1 = Ge0(f11) ? f12 : g;
  if (IsNan(f1) || IsNan(f11)) [[unlikely]] return false;
  if (!s.Note(slot, scaled ? 24 : 4)) [[unlikely]] return true;
  W32(base, slot, word);
  ::banjo::hot::Card(base, slot, 4);
  if (scaled) {
    W64(base, slot + 8u, fb);   // -24
    W64(base, slot + 16u, fb);  // -16
    W64(base, slot, fb);        // -32
    W16(base, slot, top);
  }
  ctx.f1.f64 = f1;
  ctx.f10.f64 = f10b;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  ctx.r8.u64 = r8;
  ctx.r9.u64 = r9;
  ctx.r10.u64 = kLis8200;
  return true;
}
}  // namespace n_8247D750

// =====================================================================================================================
// sub_8247AAA0 - tan(x), the matherr-style wrapper (frame 144 bytes, f30 / f31 and r30 / r31 saved). Calls the floating-point
// environment helper first and last (see pgr3m::FpcEnter), 82484EB8 (fpclass) for inf / NaN, the error reporters 82484B78 /
// 82484C80 for the special results, 82486E80 (round to nearest even) for n = round(x * 2/pi).
//   n = round(x * 2/pi) (2/pi = 0x3FE45F306DC9C883), r = x - n pi/2 in two fused steps (pi/2 = 0x3FF921FB54400000 +
//   0x3DD0B4611A600000), |r| < 1.0537e-8: p = r, q = 1; else the rational function p = r (...), q = (...) in r^2; even n:
//   p / q, odd n: q / -p (the parity from the low word of fctidz(|n|) stored at r1 + 80).
// Covered: finite x, |x| <= 298156826.86 (0x41B1C5831ADD62E4), x = +-0 (returns x), the host in round-to-nearest, a finite
// result with the reduced argument either 0 or normal. Declined (the machine copy runs): x inf or NaN (82484EB8 and the
// reporters), |x| above the limit (reporter, code 40), a denormal nonzero reduced argument (82484E80 and the reporter, code
// 18), a NaN result, any rounding mode but nearest, a stack straddle.
// Guest writes (all of the original's, in its order): lr word at r1 - 8, zeros for the saves of r30 / r31 / f30 / f31 at
// r1 - 24 / - 16 / - 40 / - 32 (the saved registers are locals of the original), the back chain at r1 - 144, f1 at r1 + 16,
// the helper's zeros at r1 - 152 .. r1 - 145, the reduced argument at r1 - 56, the low word of fctidz(|n|) at r1 - 64 (with its
// store card), the helper's zeros again (the second call). Registers: f1, f2 (not for x = 0), f4-f6, f11-f13, r3, r4, r5, r6,
// r10, lr (rewritten as its low word).
namespace n_8247AAA0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr3m;
  if (!PGR3M_ON(kTan)) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  const uint32_t R = ctx.r1.u32;
  if (R < 0x1000u || !Straight(R - 152u, 176)) [[unlikely]] return false;
  if (!FpcEnter(ctx)) [[unlikely]] return false;
  const uint64_t xb = B(x);
  if ((uint32_t(xb >> 48) & 0x7FF0u) == 0x7FF0u) [[unlikely]] return false;  // inf or NaN
  ctx.fpscr.disableFlushMode();
  const uint32_t R1 = R - 144u;  // the frame's r1
  const uint64_t r1n = (ctx.r1.u64 & 0xFFFFFFFF00000000ull) | R1;
  const uint32_t lrw = uint32_t(ctx.lr);
  // the common head of the original's stores
  const bool zero = (x == 0.0);
  double f2 = ctx.f2.f64, f10 = ctx.f10.f64, f11 = ctx.f11.f64, f12 = ctx.f12.f64, f13 = ctx.f13.f64;
  NearOut nb{};
  bool reduced = false;
  uint64_t rbits = 0;
  uint32_t nword = 0;
  uint64_t r10 = 0;
  double result = x;
  if (!zero) {
    double f0 = Abs(x);
    f13 = D(0x41B1C5831ADD62E4ull);
    if (f0 > f13) [[unlikely]] return false;  // reporter, code 40
    f0 = D(0x3FE45F306DC9C883ull);
    double f1 = x * f0;
    nb = Nearbyint(f1);
    f1 = nb.f1;
    f12 = Abs(f1);
    r10 = uint64_t(int64_t(r1n) + 80);
    f0 = D(0x3FF921FB54400000ull);
    f0 = REX_FNEG_FUSED(std::fma(f0, f1, -x));
    f13 = D(0x3DD0B4611A600000ull);
    f1 = REX_FNEG_FUSED(std::fma(f13, f1, -f0));
    rbits = B(f1);
    nword = uint32_t(uint64_t(::rex::ppc::fctidz(f12)));
    f0 = (f1 < 0.0) ? Neg(f1) : f1;
    f13 = D(0x3E46A09E667F3BCDull);
    double p, q;
    if (f0 < f13) {
      q = D(0x3FF0000000000000ull);  // f0 = RO 1.0
      f12 = f1;
      p = f12;
      // the exponent / fraction test of the stored word: a nonzero denormal goes to the reporter
      const uint32_t hi = uint32_t(rbits >> 32), lo = uint32_t(rbits);
      if ((hi & 0x7FF00000u) == 0 && ((hi & 0xFFFFFu) != 0 || lo != 0)) [[unlikely]] return false;
    } else {
      f0 = f1 * f1;
      f11 = D(0x3F6C0E82A63BAADFull);
      f12 = D(0x3EA0B774F07678E9ull);
      f13 = D(0x3EF2BAB72EA2C724ull);
      f11 = REX_FNEG_FUSED(std::fma(f0, f13, -f11));
      f13 = D(0x3F346F6499094841ull);
      f12 = std::fma(f0, f12, -f13);
      f13 = D(0x3FC112B5E54D0900ull);
      f11 = std::fma(f11, f0, -f13);
      f13 = D(0x3F9A479EA17E2159ull);
      f10 = std::fma(f12, f0, f13);
      f13 = D(0x3FF0000000000000ull);
      f12 = D(0x3FDDDEB047FBD9D5ull);
      f11 = std::fma(f11, f0, f13);
      f10 = std::fma(f10, f0, -f12);
      f12 = f11 * f1;
      f0 = std::fma(f10, f0, f13);
      p = f12;
      q = f0;
    }
    if ((nword & 1u) != 0) {
      f13 = Neg(p);
      f2 = q / f13;
    } else {
      f2 = p / q;
      // (f13 keeps the value the branch left)
    }
    f12 = p;  // (the register f12 holds p in both branches)
    result = f2;
    reduced = true;
  }
  if (IsNan(result) || IsNan(f10) || IsNan(f11) || IsNan(f12)) [[unlikely]] return false;
  // ---- commit (the original's stores in order)
  PGR3M_ST32(R - 8u, lrw);
  PGR3M_ST64(R - 24u, 0);
  PGR3M_ST64(R - 16u, 0);
  PGR3M_ST64(R - 40u, 0);
  PGR3M_ST64(R - 32u, 0);
  PGR3M_ST32(R1, R);
  PGR3M_ST64(R1 + 160u, xb);
  PGR3M_ST64(R1 - 8u, 0);  // helper, first call: mffs word, then r6 = 0 in the low word
  if (reduced) {
    PGR3M_ST64(R1 + 88u, rbits);
    PGR3M_ST32(R1 + 80u, nword);
    ::banjo::hot::Card(base, R1 + 80u, 4);
  }
  PGR3M_ST64(R1 - 8u, 0);  // helper, second call
  FpcLeave(ctx);
  ctx.r3.u64 = 248;
  ctx.r4.u64 = kFpcMask;
  ctx.r5.u64 = 0;
  ctx.r6.u64 = 0;
  if (reduced) {
    ctx.r10.u64 = r10;
    ctx.f4.f64 = nb.f4;
    ctx.f5.f64 = nb.f5;
    if (nb.wrote_f6) ctx.f6.f64 = nb.f6;
    ctx.f2.f64 = f2;
    ctx.f10.f64 = f10;
    ctx.f11.f64 = f11;
    ctx.f12.f64 = f12;
    ctx.f13.f64 = f13;
  }
  ctx.f1.f64 = result;
  ctx.lr = lrw;
  return true;
}
}  // namespace n_8247AAA0

// =====================================================================================================================
// sub_8247D830 - the log / log10 wrapper (r4 = 26: natural log through the thunk sub_8247DA58, r4 = 27: log10 through
// sub_8247DA50; both thunks are 2 instructions). Frame 144 bytes (as tan). Uses the frexp sub_82484F40 (crt group; its normal
// path is inlined here: m in [0.5, 1) with the exponent stored through r4 = r1 + 80).
//   x = m 2^e; m > sqrt(0.5) (0x3FE6A09E667F3BCD): f = (m - 0.5) - 0.5, u = m + 1; else f = m - 0.5, u = (m - 0.5) + 1 and
//   e - 1 (stored back at r1 + 80); z = f / (0.5 u); the rational function z + z^3 R(z^2) (0x4041D5804B67CE0F, 0x4030624A2016AFED
//   ... ) and e ln2 added as e * 0.693359375 + (-2.1219e-4 e) in two fused steps; log10 multiplies by 0x3FDBCB7B1526E50E.
//   x == 1 returns +0.
// Covered: finite normal x > 0, the host in round-to-nearest. Declined: x <= 0, inf, NaN (reporters 82484B78 / 82484C80 or the
// 82484EB8 classifier), a denormal x (the frexp loop), a NaN result, any rounding mode but nearest, a stack straddle.
// Guest writes: as tan (lr word, the four saves as zeros, back chain, f1 at r1 + 16 of the old frame, helper zeros) then, for
// x != 1: frexp's stores (x at r1n + 16, -8, -16, the halfword at -16, e at r1n + 80 with its card), e - 1 at r1n + 80 (the
// m <= sqrt(0.5) side), the int64 e at r1n + 88, the helper's zeros again. Registers: f1, f2, f7-f13, r3-r10, lr.
namespace n_8247D830 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr3m;
  if (!PGR3M_ON(kLog)) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  const uint32_t R = ctx.r1.u32;
  if (R < 0x1000u || !Straight(R - 152u, 176)) [[unlikely]] return false;
  if (!FpcEnter(ctx)) [[unlikely]] return false;
  const uint64_t xb = B(x);
  const uint32_t hw = uint32_t(xb >> 48);
  if ((hw & 0x7FF0u) == 0x7FF0u) [[unlikely]] return false;  // inf / NaN
  if (!(x > 0.0)) [[unlikely]] return false;                   // zero and negative: reporters
  if ((hw & 0x7FF0u) == 0) [[unlikely]] return false;         // denormal: frexp's loop
  ctx.fpscr.disableFlushMode();
  const uint32_t R1 = R - 144u;
  const uint32_t lrw = uint32_t(ctx.lr);
  const uint64_t r31 = ctx.r4.u64;
  const double one = D(kOne);
  const bool is_one = (x == one);
  double result;
  double f2 = ctx.f2.f64, f7 = ctx.f7.f64, f8 = ctx.f8.f64, f9 = ctx.f9.f64, f10 = ctx.f10.f64, f11 = ctx.f11.f64, f12 = ctx.f12.f64,
         f13 = ctx.f13.f64;
  uint64_t r7 = ctx.r7.u64, r8 = ctx.r8.u64, r9 = ctx.r9.u64, r10 = ctx.r10.u64;
  uint32_t e = 0, e2 = 0;
  bool wrote_e2 = false;
  uint64_t xm = 0;  // frexp's result bits
  uint16_t tophw = 0;
  if (is_one) {
    result = 0.0;
  } else {
    // frexp (sub_82484F40), normal path
    e = ((hw & 0x7FF0u) >> 4) - 1022u;  // r9 = r11 - 1022 (r11 = (hw >> 4) & 0xFFF, the sign bit excluded by the mask above)
    r7 = hw;
    r8 = hw;
    tophw = uint16_t((hw & 0x800Fu) | 0x3FE0u);
    xm = (xb & 0x0000FFFFFFFFFFFFull) | (uint64_t(tophw) << 48);
    const double m = D(xm);
    // log's own part
    r10 = 0xFFFFFFFF8200C000ull;
    f13 = D(kHalf);
    double f0 = D(0x3FE6A09E667F3BCDull);
    const bool gt = m > f0;
    f0 = m - f13;
    uint32_t eword = e;
    if (gt) {
      f12 = m + one;
      f0 = f0 - f13;
    } else {
      r10 = uint64_t(e);
      f12 = f0 + one;
      r10 = uint64_t(int64_t(r10) + -1);
      eword = uint32_t(r10);
      wrote_e2 = true;
      e2 = eword;
    }
    r9 = uint64_t(int64_t(int32_t(eword)));
    f13 = f12 * f13;
    f10 = D(0x3FE6300000000000ull);
    const bool is10 = (int32_t(uint32_t(r31)) == 27);
    f11 = D(0x3FE94415B356BD29ull);
    r10 = 0xFFFFFFFF82120000ull;
    f13 = f0 / f13;
    f9 = D(0x4041D5804B67CE0Full);
    f0 = f13 * f13;
    f8 = f0 - f9;
    f9 = D(0x3F2BD0105C610CA8ull);
    f12 = FromInt(D(r9));
    f7 = f12 * f9;
    f9 = D(0x4030624A2016AFEDull);
    f9 = REX_FNEG_FUSED(std::fma(f0, f11, -f9));
    f11 = D(0x40738083FA15267Eull);
    f8 = std::fma(f8, f0, f11);
    f11 = D(0x405007FF12B3B59Aull);
    f9 = std::fma(f9, f0, -f11);
    f11 = D(0x40880BFE9C0D9077ull);
    f11 = std::fma(f8, f0, -f11);
    f0 = f9 * f0;
    f0 = f0 / f11;
    f0 = f0 + one;
    f0 = std::fma(f0, f13, -f7);
    f2 = std::fma(f12, f10, f0);
    if (is10) {
      f0 = D(0x3FDBCB7B1526E50Eull);
      f2 = f2 * f0;
    }
    result = f2;
    if (IsNan(f2) || IsNan(f7) || IsNan(f8) || IsNan(f9) || IsNan(f11) || IsNan(f12) || IsNan(f13)) [[unlikely]] return false;
  }
  // ---- commit
  PGR3M_ST32(R - 8u, lrw);
  PGR3M_ST64(R - 24u, 0);
  PGR3M_ST64(R - 16u, 0);
  PGR3M_ST64(R - 40u, 0);
  PGR3M_ST64(R - 32u, 0);
  PGR3M_ST32(R1, R);
  PGR3M_ST64(R1 + 160u, xb);
  PGR3M_ST64(R1 - 8u, 0);  // the helper, first call
  if (!is_one) {
    PGR3M_ST64(R1 + 16u, xb);  // frexp: stfd f1,16(r1)
    PGR3M_ST64(R1 - 8u, xb);
    PGR3M_ST64(R1 - 16u, xb);
    PGR3M_ST16(R1 - 16u, tophw);
    PGR3M_ST32(R1 + 80u, e);  // *r4 = e (REX_STORE_D_U32_C: its card)
    ::banjo::hot::Card(base, R1 + 80u, 4);
    if (wrote_e2) PGR3M_ST32(R1 + 80u, e2);
    PGR3M_ST64(R1 + 88u, r9);
  }
  PGR3M_ST64(R1 - 8u, 0);  // the helper, second call
  FpcLeave(ctx);
  ctx.r3.u64 = 248;
  ctx.r4.u64 = kFpcMask;
  ctx.r5.u64 = 0;
  ctx.r6.u64 = 0;
  if (!is_one) {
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
  }
  ctx.f1.f64 = result;
  ctx.lr = lrw;
  return true;
}
}  // namespace n_8247D830

// =====================================================================================================================
// sub_82479360 - asin (r4 = 0, entered through the thunk sub_82479640) and acos (r4 = 1, thunk sub_82479648): the matherr-style
// wrapper, frame 160 bytes (f29-f31 saved; the error codes 13 / 14 = acos / asin, as the fpieee operation numbering minus
// one that log = 26, ldexp = 25, pow = 29 and tan = 32 follow). Uses 82484EB8 (fpclass), the exponent adder 82484E80 and the
// sqrt thunk 82479358, the helper 82485030 first and last.
//   |x| < 1.0537e-8: the polynomial is skipped (p = |x|); |x| <= 0.5: z = x^2; 0.5 < |x| < 1: the argument is reduced to
//   -2 sqrt((1 - |x|) / 2) (82484E80 with -1, sqrt, negation, 82484E80 with +1) and z = its square is the old f31; |x| = 1:
//   z = 0. A rational function in z (5 + 5 coefficients) gives f2 = p + p z P / Q; then asin: f2 (+ 2 pi/4 when |x| > 0.5),
//   the sign of x; acos: pi/2 - f2 (x >= 0, |x| <= 0.5), -f2 (x >= 0.5), pi + f2 (x < 0 with |x| > 0.5 or ...) from the table at
//   0x82120320 {0, pi/4, pi/2, pi/4, ...}. asin(+-0) returns x at once.
// Covered: r4 = 0 or 1 (exactly), finite x with |x| <= 1, the host in round-to-nearest. Declined: r4 anything else, |x| above 1
// (reporter, code 8), inf, NaN, a nonzero denormal |x| (reporter 18), NaN results, other rounding modes, stack straddle.
// Guest writes: the saves of f29 / f30 / f31 as zeros at r1 - 72 / - 64 / - 56 (locals of the original), the back chain at
// r1 - 160, f1 at r1 + 16, the helper's zeros, the |x| < eps path stores |x| at r1n + 80, the reduction path the three
// words of 82484E80 each call (at r1n - 8, + 16, - 16 and the halfword at - 16), the helper's zeros again.
// Registers: f1, f2, f12, f13, r3, r4, r5, r6, r10.
namespace n_82479360 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr3m;
  if (!PGR3M_ON(kAsinAcos)) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  const uint32_t R = ctx.r1.u32;
  if (ctx.r4.u64 > 1u) [[unlikely]] return false;
  const bool acos = ctx.r4.u64 == 1u;
  if (R < 0x1000u || !Straight(R - 168u, 192)) [[unlikely]] return false;
  if (!FpcEnter(ctx)) [[unlikely]] return false;
  const uint64_t xb = B(x);
  if ((uint32_t(xb >> 48) & 0x7FF0u) == 0x7FF0u) [[unlikely]] return false;  // inf / NaN
  ctx.fpscr.disableFlushMode();
  const uint32_t R1 = R - 160u;
  const double zero = 0.0;
  double f2 = ctx.f2.f64, f12 = ctx.f12.f64, f13 = ctx.f13.f64;
  uint64_t r10 = ctx.r10.u64;
  double result = x;
  // the paths' guest stores (values; the addresses are the original's)
  bool st_tiny = false;
  uint64_t tiny_bits = 0;
  int nE80 = 0;
  uint64_t e80_in[2] = {0, 0};
  uint16_t e80_hw[2] = {0, 0};
  bool early = false;  // the original returns before the polynomial (f2 / f12 / f13 / r10 untouched)
  if (x == zero && !acos) {
    early = true;  // asin(+-0) = x
  } else {
    double f1 = (x < zero) ? Neg(x) : x;  // ctx.f1 = |x|
    uint64_t r30 = ctx.r4.u64;
    double f31 = D(kQNanIndefinite);
    bool poly = true;
    if (f1 < D(0x3E46A09E667F3BCDull)) {
      f2 = f1;
      st_tiny = true;
      tiny_bits = B(f2);
      const uint32_t hi = uint32_t(tiny_bits >> 32), lo = uint32_t(tiny_bits);
      if ((hi & 0x7FF00000u) == 0 && ((hi & 0xFFFFFu) != 0 || lo != 0)) [[unlikely]] return false;  // reporter 18
      poly = false;
    } else if (f1 > D(kHalf)) {
      r30 = 1u - ctx.r4.u64;
      const double one = D(kOne);
      if (f1 > one) [[unlikely]] return false;  // reporter 8
      if (f1 == one) {
        if (acos && !(x < zero)) {
          early = true;  // acos(1) = +0
          result = zero;
        } else {
          f1 = zero;
          f31 = zero;
        }
      } else {
        // f1 = 1 - |x| scaled by 2^-1 (82484E80, r4 = -1); f31 = it; f1 = -sqrt(f1) scaled by 2^1 (82484E80, r4 = 1)
        f1 = one - f1;
        {
          const uint64_t b = B(f1);
          const uint32_t hw = uint32_t(b >> 48);
          const uint32_t e = (hw >> 4) & 0x7FFu;
          r10 = hw & 32783u;
          const uint16_t h = uint16_t(uint32_t((e - 1u) << 4) | uint32_t(r10));
          e80_in[0] = b;
          e80_hw[0] = h;
          nE80 = 1;
          f1 = D((b & 0x0000FFFFFFFFFFFFull) | (uint64_t(h) << 48));
        }
        f31 = f1;
        f1 = Neg(std::sqrt(f1));
        {
          const uint64_t b = B(f1);
          const uint32_t hw = uint32_t(b >> 48);
          const uint32_t e = (hw >> 4) & 0x7FFu;
          r10 = hw & 32783u;
          const uint16_t h = uint16_t(uint32_t((e + 1u) << 4) | uint32_t(r10));
          e80_in[1] = b;
          e80_hw[1] = h;
          nE80 = 2;
          f1 = D((b & 0x0000FFFFFFFFFFFFull) | (uint64_t(h) << 48));
        }
      }
    } else {
      f31 = f1 * f1;
    }
    if (!early) {
      if (poly) {
        double f0 = D(0x3FE64BBDB5E61E65ull);
        f13 = D(0x4037D2E86EF9861Full);
        f12 = f31 - f13;
        f13 = D(0x40244E1764EC3927ull);
        f13 = REX_FNEG_FUSED(std::fma(f31, f0, -f13));
        f0 = D(0x4062DE7C96591C70ull);
        f12 = std::fma(f12, f31, f0);
        f0 = D(0x4043D82CA9A6DA9Full);
        f13 = std::fma(f13, f31, -f0);
        f0 = D(0x4077DDCEFC56A848ull);
        f12 = std::fma(f12, f31, -f0);
        f0 = D(0x404C9AA7360AD48Aull);
        f13 = std::fma(f13, f31, f0);
        f0 = D(0x407A124F101EB843ull);
        f12 = std::fma(f12, f31, f0);
        f0 = D(0x403B5E55A83A0A62ull);
        f13 = std::fma(f13, f31, -f0);
        f0 = D(0x406486C03E2B87CCull);
        f0 = std::fma(f12, f31, -f0);
        f13 = f13 * f31;
        f13 = f13 * f1;
        f0 = f13 / f0;
        f2 = f0 + f1;
      }
      // the table at 0x82120320: {0.0, pi/4, pi/2, pi/4}
      static constexpr uint64_t kT[4] = {0x0000000000000000ull, 0x3FE921FB54442D18ull, 0x3FF921FB54442D18ull,
                                         0x3FE921FB54442D18ull};
      if (!acos) {
        if (r30 != 0) {
          const double t = D(kT[r30 & 3]);
          f13 = t + f2;
          f2 = f13 + t;
        }
        if (x < zero) f2 = Neg(f2);
      } else {
        double t;
        if (!(x < zero)) {
          t = D(kT[r30 & 3]);
          f13 = t - f2;
        } else {
          r10 = uint32_t(uint32_t(r30) << 3);
          t = D(kT[(r30 + 2) & 3]);
          f13 = t + f2;
        }
        f2 = f13 + t;
      }
      result = f2;
    }
  }
  if (IsNan(result) || IsNan(f2) || IsNan(f12) || IsNan(f13)) [[unlikely]] return false;
  // ---- commit (the original's stores in order)
  PGR3M_ST64(R - 72u, 0);
  PGR3M_ST64(R - 64u, 0);
  PGR3M_ST64(R - 56u, 0);
  PGR3M_ST32(R1, R);
  PGR3M_ST64(R1 + 176u, xb);
  PGR3M_ST64(R1 - 8u, 0);  // the helper, first call
  if (st_tiny) PGR3M_ST64(R1 + 80u, tiny_bits);
  for (int i = 0; i < nE80; i++) {
    PGR3M_ST64(R1 - 8u, e80_in[i]);
    PGR3M_ST64(R1 + 16u, e80_in[i]);
    PGR3M_ST64(R1 - 16u, e80_in[i]);
    PGR3M_ST16(R1 - 16u, e80_hw[i]);
  }
  PGR3M_ST64(R1 - 8u, 0);  // the helper, second call
  FpcLeave(ctx);
  ctx.r3.u64 = 248;
  ctx.r4.u64 = kFpcMask;
  ctx.r5.u64 = 0;
  ctx.r6.u64 = 0;
  ctx.f1.f64 = result;
  if (!early) {
    ctx.r10.u64 = r10;
    ctx.f2.f64 = f2;
    ctx.f12.f64 = f12;
    ctx.f13.f64 = f13;
  }
  return true;
}
}  // namespace n_82479360

// =====================================================================================================================
// sub_8247E300 - modf(x = f1, double* ip = r4), the matherr-style wrapper (frame 144 bytes). It calls the floating-point
// environment helper three times: (r3 = 0, r4 = 0) reads the control word, (r3 = *(0x825429F8) = 249, r4 = the mask) puts
// the rounding bits to 1 = round toward zero for the computation, and the last restores them. ip = round-to-nearest-even
// by 2^52 (82486E80) under round-toward-zero = trunc(x); the fraction x - ip is stored at r1 + 80 and returned; a zero
// fraction takes the sign of x through the stack halfword (sth at r1 + 80). *ip is stored with its card.
// Covered: finite x, the host in round-to-nearest on entry, ip pointing at 8 bytes that do not touch the frame.
// Declined: x inf or NaN (reporters 82484B78 / 82484C80, copysign 82479D30), other entry rounding modes, ip over the frame,
// a stack straddle.
// Guest writes: the save of f31 (zero) at r1 - 48, the back chain at r1 - 144, x at r1 + 16, the helper's stores (three
// calls), the fraction at r1n + 80 (and its sign halfword), *ip. Registers: f1, f4, f5, f6, r3 (= 249), r4 (the mask), r5,
// r6 (= 0), r10 (zero fraction only).
namespace n_8247E300 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr3m;
  if (!PGR3M_ON(kModf)) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  const uint32_t R = ctx.r1.u32;
  const uint32_t ip = ctx.r4.u32;
  if (R < 0x1000u || !Straight(R - 152u, 176) || !Straight(ip, 8) || uint32_t(ip - (R - 152u)) < 176u ||
      uint32_t(R - 152u - ip) < 8u)
    [[unlikely]] return false;
  if (ctx.r4.u64 >> 32) [[unlikely]] return false;
  const uint64_t xb = B(x);
  const uint32_t xhw = uint32_t(xb >> 48);
  if ((xhw & 0x7FF0u) == 0x7FF0u) [[unlikely]] return false;  // inf / NaN
  if (ctx.fpscr.loadFromHost() != 0) [[unlikely]] return false;  // helper call 1: mffs
  ctx.fpscr.storeFromGuest(0);                                   //               mtfsf (the old word back)
  (void)ctx.fpscr.loadFromHost();                                // helper call 2: mffs
  ctx.fpscr.storeFromGuest(1);                                   //               mtfsf: round toward zero
  ctx.fpscr.disableFlushMode();
  const uint32_t R1 = R - 144u;
  NearOut nb = Nearbyint(x);
  double frac = x - nb.f1;
  const uint64_t ipb = B(nb.f1);
  uint64_t fracb = B(frac);
  const bool fz = (frac == 0.0);
  uint32_t r10 = 0;
  uint16_t signed_hw = 0;
  if (fz) {
    r10 = uint32_t(fracb >> 48);
    signed_hw = uint16_t((xhw & 0x8000u) | r10);
    frac = D((fracb & 0x0000FFFFFFFFFFFFull) | (uint64_t(signed_hw) << 48));
  }
  (void)ctx.fpscr.loadFromHost();  // helper call 3: mffs (reads 1)
  ctx.fpscr.storeFromGuest(0);     //               mtfsf: the old bits back
  PGR3M_ST64(R - 48u, 0);
  PGR3M_ST32(R1, R);
  PGR3M_ST64(R1 + 160u, xb);
  PGR3M_ST64(R1 - 8u, 0);  // call 1
  PGR3M_ST32(R1 - 4u, 0);
  PGR3M_ST64(R1 - 8u, 0);  // call 2
  PGR3M_ST32(R1 - 4u, 1);
  PGR3M_ST64(R1 + 80u, fracb);
  PGR3M_ST64(ip, ipb);
  ::banjo::hot::Card(base, ip, 8);
  if (fz) PGR3M_ST16(R1 + 80u, signed_hw);
  PGR3M_ST64(R1 - 8u, 1);  // call 3: mffs word = 1
  PGR3M_ST32(R1 - 4u, 0);
  ctx.r3.u64 = 249;
  ctx.r4.u64 = kFpcMask;
  ctx.r5.u64 = 0;
  ctx.r6.u64 = 0;
  ctx.f4.f64 = nb.f4;
  ctx.f5.f64 = nb.f5;
  if (nb.wrote_f6) ctx.f6.f64 = nb.f6;
  if (fz) ctx.r10.u64 = r10;
  ctx.f1.f64 = frac;
  return true;
}
}  // namespace n_8247E300

// =====================================================================================================================
// sub_8247BA30 - fmod(x = f1, y = f2), the matherr-style wrapper (frame 176 bytes) with the shift-by-exponent loop:
//   a = |x|, b = |y|; while a >= b: (ma, ea) = frexp(a), (mb, eb) = frexp(b), a = a - ldexp(mb, ea - (ma < mb)); the result
//   is a with the sign of x. frexp is sub_82484F40 (crt group), the exponent setter is sub_82484E40 (crt group); both are
//   inlined here for NORMAL operands (the denormal loops and the +53 rescale are declined).
// Covered: finite x, y with y != 0, both zero or normal (x = +-0 returns x), the host in round-to-nearest. Declined: inf, NaN,
// y = 0 (reporters 82484D58 / 82484C00), a denormal x or y (the +53 rescale and the frexp loop), other rounding modes, a
// stack straddle.
// Guest writes (final contents; the loop's repeated stores are collapsed to the last): the back chain at r1 - 176, x at
// r1n + 16 / y at r1n + 24 (192 / 200 of the new frame), the helper's zeros at r1n - 8; after at least one iteration:
// the scaled y at r1n - 16 (e40's result), the mantissa of y at r1n + 16, the exponents at r1n + 84 (of a) and r1n + 80 (of b).
// Registers: f1, r3 (248), r4 (the mask), r5, r6 (0), r9, r10 (the iteration's), r7, r8 (iteration: the hi halfword of y).
namespace n_8247BA30 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr3m;
  if (!PGR3M_ON(kFmod)) [[unlikely]] return false;
  const double x = ctx.f1.f64, y = ctx.f2.f64;
  const uint32_t R = ctx.r1.u32;
  if (R < 0x1000u || !Straight(R - 184u, 216)) [[unlikely]] return false;
  const uint64_t xb = B(x), yb = B(y);
  const uint32_t xhw = uint32_t(xb >> 48), yhw = uint32_t(yb >> 48);
  if ((yhw & 0x7FF0u) == 0x7FF0u || (xhw & 0x7FF0u) == 0x7FF0u) [[unlikely]] return false;  // inf / NaN
  if (y == 0.0) [[unlikely]] return false;                                                   // reporter
  if ((yhw & 0x7FF0u) == 0) [[unlikely]] return false;                                       // denormal y
  const bool xzero = (x == 0.0);
  if (!xzero && (xhw & 0x7FF0u) == 0) [[unlikely]] return false;                             // denormal x
  if (!FpcEnter(ctx)) [[unlikely]] return false;
  ctx.fpscr.disableFlushMode();
  const uint32_t R1 = R - 176u;
  double result;
  uint64_t r7 = ctx.r7.u64, r8 = ctx.r8.u64, r9 = ctx.r9.u64, r10 = ctx.r10.u64;
  r9 = xhw & 0x7FF0u;
  r10 = xhw;
  bool iter = false;
  uint64_t last_e40 = 0, last_my = 0;
  uint32_t last_ea = 0, last_eb = 0;
  if (xzero) {
    result = x;
  } else {
    double a = Abs(x);
    const double b = Abs(y);
    const bool neg = x < 0.0;
    if (a >= b) {
      // frexp(b) is loop-invariant: the mantissa my in [0.5, 1) (exponent field 1022) and e30
      const uint32_t eb_field = (yhw & 0x7FF0u) >> 4;
      const uint32_t eb = eb_field - 1022u;
      const uint64_t bb = B(b);  // f30 = |y|: frexp and the exponent setter see its bits
      const uint64_t myb = (bb & 0x800FFFFFFFFFFFFFull) | (uint64_t(0x3FE0u) << 48);
      const double my = D(myb);
      uint32_t ea = 0;
      uint64_t e40bits = 0;
      do {
        const uint64_t ab = B(a);
        const uint32_t ea_field = uint32_t(ab >> 52) & 0x7FFu;
        ea = ea_field - 1022u;
        const double mx = D((ab & 0x800FFFFFFFFFFFFFull) | (uint64_t(0x3FE0u) << 48));
        uint32_t e = ea;
        if (mx < my) e = e - 1u;
        // 82484E40(my, e): the exponent field = e + 1022 through the halfword
        const uint32_t h = uint32_t(myb >> 48);
        const uint16_t nh = uint16_t(((e + 1022u) << 4) | (h & 0x800Fu));
        e40bits = (myb & 0x0000FFFFFFFFFFFFull) | (uint64_t(nh) << 48);
        a = a - D(e40bits);
        if (IsNan(a)) [[unlikely]] return false;
        if (ea_field == 0) [[unlikely]] return false;  // (cannot happen: a >= b > 0 normal)
      } while (a >= b);
      iter = true;
      last_e40 = e40bits;
      last_my = myb;
      last_ea = ea;
      last_eb = eb;
      r7 = yhw & 0x7FFFu;
      r8 = yhw & 0x7FFFu;
      r9 = uint64_t(int64_t(int32_t(eb)));
      r10 = uint32_t(myb >> 48) & 0x800Fu;
    }
    result = neg ? Neg(a) : a;
  }
  (void)FpcLeave;
  // ---- commit
  PGR3M_ST32(R1, R);
  PGR3M_ST64(R1 + 192u, xb);
  PGR3M_ST64(R1 + 200u, yb);
  PGR3M_ST64(R1 - 8u, 0);  // the helper, first call
  if (iter) {
    PGR3M_ST64(R1 + 16u, last_my);   // frexp / e40: the mantissa of b
    PGR3M_ST64(R1 - 16u, last_e40);  // e40's result
    PGR3M_ST32(R1 + 84u, last_ea);
    PGR3M_ST32(R1 + 80u, last_eb);
    ::banjo::hot::Card(base, R1 + 80u, 4);
    ::banjo::hot::Card(base, R1 + 84u, 4);
  }
  PGR3M_ST64(R1 - 8u, 0);  // the helper, second call
  FpcLeave(ctx);
  ctx.r3.u64 = 248;
  ctx.r4.u64 = kFpcMask;
  ctx.r5.u64 = 0;
  ctx.r6.u64 = 0;
  if (iter) {
    ctx.r7.u64 = r7;
    ctx.r8.u64 = r8;
  }
  ctx.r9.u64 = r9;
  ctx.r10.u64 = r10;
  ctx.f1.f64 = result;
  return true;
}
}  // namespace n_8247BA30

// ==== END OF NATIVES ====
}  // namespace banjo::hand
