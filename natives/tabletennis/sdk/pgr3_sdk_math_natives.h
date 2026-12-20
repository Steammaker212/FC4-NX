// Beautiful Katamari: SDK library natives ported from Project Gotham Racing 4 (pgr3_sdk_math_natives.h) by tools/port_natives.py.
// Written by that tool: do not edit. Only the natives whose function is the same instruction sequence in both
// games are here, with every guest address replaced by Katamari's; helpers come along when all their addresses map.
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
constexpr uint64_t kHalf = 0x3FE0000000000000ull;            // 0x8207A1D0
constexpr uint64_t kLis8254 = 0xFFFFFFFF82540000ull;  // lis r,-32172
// tabletennis-nx (2026-12-18, after tools/port_natives.py): this game's atan / atan2 table, lis r11,-32164 + addi 2944 in
// sub_824350C8 and sub_824351B0 (PGR3's is kLis8254 + 10512: a sum the port tool does not remap; the Switch guard caught r9).
constexpr uint64_t kTtAtanTbl = 0xFFFFFFFF825C0B80ull;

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
// 0x8254....: atan / atan2. +168 and +176 are floats {0.0, 0.5} and {1.0, 0.0}.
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

// A guest store of the native: noted first (the guard's write log), then made; if the log says the run is over, the native
// returns true without writing the rest (the first agent's convention).
#define PGR3M_ST64(a, v) do { if (!s.Note((a), 8)) [[unlikely]] return true; ::banjo::hand::pgr3m::W64(base, (a), (v)); } while (0)
#define PGR3M_ST32(a, v) do { if (!s.Note((a), 4)) [[unlikely]] return true; ::banjo::hand::pgr3m::W32(base, (a), (v)); } while (0)
#define PGR3M_ST16(a, v) do { if (!s.Note((a), 2)) [[unlikely]] return true; ::banjo::hand::pgr3m::W16(base, (a), (v)); } while (0)

// =====================================================================================================================
// sub_824352E0 - the integer classifier pow uses: r3 = 2 if x (f1) is an even integer (zero included), 1 if an odd
// integer, 0 otherwise (non-integers, denormals, infinities, NaN, integers beyond 2^63 where fctid saturates). The integer
// test is double(fctid(x)) == x in the guest's rounding mode, the parity test the same on x * 0.5. Stores x at r1 + 16.
// A nonzero denormal returns 0 BEFORE the flush mode is switched off (as the original). No NaN result is possible, so a
// NaN x is not declined. Registers: r3, f13 (only when the integer test passed). Guest writes: 8 bytes at r1 + 16.
// Ported by tools/port_natives.py from PGR4 native 8247A2A0 (same instructions, addresses remapped).
namespace n_824352E0 {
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
}  // namespace n_824352E0

// =====================================================================================================================
// atan (sub_824350C8) and atan2 (sub_824351B0): the same reduction and rational polynomial with the table at 0x8254.....
namespace pgr3m {
// The polynomial block shared by both (0x82435128.. / 0x82435254..): f13 = the reduced argument, r10 the quadrant index;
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

// sub_824351B0 - atan2(y = f1, x = f2). Stores f1 at r1 + 16 and f2 at r1 + 24. x = +-0: y = +-0 gives y unchanged (x = +0)
// or +-pi (x = -0, the sign of y), else +-pi/2 / (pi - pi/2); otherwise the quotient min(|y|,|x|) / max(|y|,|x|) (r10 = 2
// when |y| > |x|) through the same reduction and polynomial as atan, then pi - r for x < 0 (fsel on f2) and the sign of y
// (the high word of the stored f1). Registers: f1 (not when x = +0 and y = +-0), f10-f13, r9, r10.
// Ported by tools/port_natives.py from PGR4 native 8247A170 (same instructions, addresses remapped).
namespace n_824351B0 {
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
    r9 = uint64_t(kTtAtanTbl + 128u);  // (PGR3: kLis8254 + 10512 + 128)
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
}  // namespace n_824351B0
}  // namespace banjo::hand