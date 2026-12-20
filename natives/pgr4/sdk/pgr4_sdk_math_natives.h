// Project Gotham Racing 4 (XDK 2.0.6132, title 4D5307F9) - hand-written natives of the statically linked C runtime's
// DOUBLE-PRECISION MATH routines (asin / acos kernel, asin, atan, atan2, sin, cos, tan, the integer classifier pow uses,
// log, exp, fmod, acos) and the helpers around them.
//
// Form: the same as Katamari's katamari_sdk_math_natives.h and PGR3's pgr3_sdk_math_natives.h (namespace
// banjo::hand::n_<ADDR>, template <class S> bool Native(PPCContext&, uint8_t*, S&)); false declines (nothing written yet,
// except that the flush mode may already be off, which every original also switches off before it does any arithmetic)
// and the recompiled copy runs. Eleven of them (sin, cos, tan, asin, the asin / acos kernel, atan, atan2, the classifier,
// log, exp, fmod) have the instruction words of Katamari's natives with other table addresses: they are Katamari's code
// with this game's tables and register images, every one re-read from this game's image and tested against this game's
// generated code (notes.md).
//
// How to put it in: include after banjo_hand_natives.h. Nothing here needs another file: Raw, Card and PhysOff come from
// cpu/banjo_hot_common.h. PGR4M_ON(key) is the kill switch (default on); the integrator defines it before the include,
// e.g.   #define PGR4M_ON(k) ::banjo::hand::On(<the id of the same name>)   and adds one id per key of pgr4m::Key.
//
// Floating-point rules shared by all of them (the originals' own):
//   * every double operation is the same operation in the same order as in the generated code; std::fma stands where the
//     guest has a fused instruction and nowhere else; a product that the guest adds or subtracts in a SEPARATE
//     instruction goes through K() (an empty asm that keeps it a rounded product), so that no compiler flag
//     (-ffp-contract=fast) can fuse it;
//   * fnmsub / fnmadd are REX_FNEG_FUSED (the tree's macro: plain negation or rex::ppc::FusedNeg as the generated code is
//     built);
//   * the flush mode is switched off (ctx.fpscr.disableFlushMode()) where every original switches it off: at its first
//     floating-point operation (in the classifier: after the denormal exit, as the original);
//   * a NaN INPUT or a NaN RESULT is declined (the machine copy runs): which NaN comes out of two NaN operands depends on
//     the operand order of the host instruction, which the compiler is free to commute;
//   * constants are the image's bit patterns (verified against out/renut_image.bin by the host test).
#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include <rex/ppc/context.h>
#include <rex/ppc/diet_ops.h>

#include "cpu/banjo_hot_common.h"

#ifndef PGR4M_ON
#define PGR4M_ON(k) true
#endif
#ifndef REX_FNEG_FUSED
#define REX_FNEG_FUSED(x) (-(x))
#endif

namespace banjo::hand {
namespace pgr4m {

enum Key : uint32_t { kAsin, kAtan, kAtan2, kSin, kCos, kTan, kFpclass, kLog, kExp, kFmod, kPow, kPowInf, kLog10, kSinh, kCosh, kTanh, kModf, kAcos };

constexpr uint64_t kSign = 0x8000000000000000ull;
constexpr uint64_t kQNanIndefinite = 0xFFF8000000000000ull;  // the word at 0x82A7EFD8 (-nan), read by sin / cos / tan / fmod / log
constexpr uint64_t kOne = 0x3FF0000000000000ull;             // 0x820012C0
constexpr uint64_t kHalf = 0x3FE0000000000000ull;            // 0x820012E0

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
[[gnu::always_inline]] inline double Neg(double d) { return D(B(d) ^ kSign); }  // fneg: the bits' sign flipped
[[gnu::always_inline]] inline double Abs(double d) { return D(B(d) & ~kSign); }  // fabs
[[gnu::always_inline]] inline bool IsNan(double d) { return d != d; }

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
[[gnu::always_inline]] inline uint32_t R8(uint8_t* base, uint32_t a) { return *::banjo::hot::Raw(base, a); }
// n >= 1 bytes from a on one side of the PC build's physical-address split (and no wrap round 4 GB).
[[gnu::always_inline]] inline bool Straight(uint32_t a, uint32_t n) {
  if (uint64_t(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(a + n - 1u);
}

// ---------------------------------------------------------------------------------------------------------------------
// The image's constant tables as big-endian bit patterns, entry i = the doubleword at table + 8 i. (Read from
// out/renut_image.bin; every number below is quoted by notes.md.)

// 0x82A7E8A0: asin / acos. Bytes 0..15 are four floats {0.0, 1.0, 2.0, 0.5}; +16.. doubles.
constexpr uint64_t kAsinTbl[16] = {
    0x000000003F800000ull, 0x400000003F000000ull, 0x0000000000000000ull, 0x3FF921FB54442D18ull,
    0x400921FB54442D18ull, 0x3FF921FB54442D18ull, 0xC03B5E55A83A0A62ull, 0x404C9AA7360AD48Aull,
    0xC043D82CA9A6DA9Full, 0x40244E1764EC3927ull, 0xBFE64BBDB5E61E65ull, 0xC06486C03E2B87CCull,
    0x407A124F101EB843ull, 0xC077DDCEFC56A848ull, 0x4062DE7C96591C70ull, 0xC037D2E86EF9861Full,
};
// 0x82A7E928: atan / atan2. +168 and +176 are floats {0.0, 0.5} and {1.0, 0.0}.
constexpr uint64_t kAtanTbl[24] = {
    0x3E46A09E667F3BCDull, 0x3FF921FB54442D18ull, 0x400921FB54442D18ull, 0x3FD126145E9ECD56ull,
    0x3FE76CF5D0B09955ull, 0x3FFBB67AE8584CAAull, 0x7FD0000000000000ull, 0xC02B60A651061CE2ull,
    0xC034817FB9E2BCCBull, 0xC020FD3F5C8D6A63ull, 0xBFEACD7AD9B187BDull, 0x4044887CBCC495A9ull,
    0x40558A12040B6DA5ull, 0x404DCA0A320DA3D7ull, 0x402E0C49E14AC710ull, 0x3FF0000000000000ull,
    0x0000000000000000ull, 0x3FE0C152382D7366ull, 0x3FF921FB54442D18ull, 0x3FF0C152382D7366ull,
    0x0010000000000000ull, 0x000000003F000000ull, 0x3F80000000000000ull, 0x3FF921FB54400000ull,
};
// 0x82A7E820: sin / cos. Floats at +24 {0.0, 1.0}, +32 {-1.0, 0.5}.
constexpr uint64_t kSinTbl[16] = {
    0x3FF921FB54442D18ull, 0x3FD45F306DC9C883ull, 0x41AA39DE00000000ull, 0x000000003F800000ull,
    0xBF8000003F000000ull, 0x400921FB54400000ull, 0x3DE0B4611A600000ull, 0xBFC5555555555555ull,
    0x3F811111111110B0ull, 0xBF2A01A01A013E1Aull, 0x3EC71DE3A524F063ull, 0xBE5AE6454B5DC0ABull,
    0x3DE6123C686AD430ull, 0xBD6AE420DC08499Cull, 0x3CE880FF6993DF95ull, 0x0000000000000000ull,
};
// 0x82A7E9E0: tan's pi/2 high and low parts.
constexpr uint64_t kTanTbl[2] = {0x3FF921FB54400000ull, 0x3DD0B4611A600000ull};
// 0x82A7E9F0: exp. Floats at +104 {0.0, 0.5}.
constexpr uint64_t kExpTbl[16] = {
    0x40862E42FEFA39F8ull, 0xC086232BDD7ABCDAull, 0x7FF0000000000000ull, 0x3AB0000000000000ull,
    0x3FF71547652B8ECBull, 0x3FE6300000000000ull, 0xBF2BD0105C610CA8ull, 0x3FD0000000000000ull,
    0x3F7C70E46FB3F6E0ull, 0x3EF152A46F58DC1Cull, 0x3FE0000000000000ull, 0x3FAC718E714251B3ull,
    0x3F403F996FDE3809ull, 0x000000003F000000ull, 0x000000032E000000ull, 0x82A7EA6482CAC1F8ull,
};
// 0x82242828: log (entries 0..16; the originals read them at 0x82242828 .. 0x822428A0; entry 16 = DBL_MAX at 0x82240BD0).
constexpr uint64_t kLogTbl[17] = {
    0x3FE6A09E667F3BCDull, 0x3FE6300000000000ull, 0xBF2BD0105C610CA8ull, 0x3FDBCB7B1526E50Eull,
    0xC05007FF12B3B59Aull, 0x4030624A2016AFEDull, 0xBFE94415B356BD29ull, 0xC0880BFE9C0D9077ull,
    0x40738083FA15267Eull, 0xC041D5804B67CE0Full, 0x40880BFE9C0D9077ull, 0x405007FF12B3B59Aull,
    0x3F2BD0105C610CA8ull, 0x4041D5804B67CE0Full, 0x3FE94415B356BD29ull, 0x4340000000000000ull,
    0x7FEFFFFFFFFFFFFFull,
};

// The sign-extended 64-bit register images the originals build with lis / addi.
constexpr int64_t kLis82A8 = -2102919168;  // lis r,-32088: 0xFFFFFFFF82A80000
constexpr int64_t kLis8200 = -2113929216;  // lis r,-32256: 0xFFFFFFFF82000000
constexpr int64_t kLis8224 = -2111569920;  // lis r,-32220: 0xFFFFFFFF82240000

}  // namespace pgr4m

// ---------------------------------------------------------------------------------------------------------------------
// sub_828D8DA0 - the shared asin / acos kernel: f1 = x, r4 = 0 asin(x), r4 = 1 acos(x) (any other r4 is declined: the
// original indexes its constant table with it). |x| > 0.5 is reduced with sqrt((1 - |x|) * 0.5); a rational polynomial in
// x^2 (5 + 5 coefficients); the table words {0, pi/2, pi, pi/2} added back; fsel on the sign of x. r4 = 0 and x = +-0
// returns x at once. Writes no guest memory. Registers: f1, f10-f13, r10 (and r9 for acos).
namespace n_828D8DA0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) {
  using namespace pgr4m;
  if (!PGR4M_ON(kAsin)) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  const uint64_t r4 = ctx.r4.u64;
  if (uint32_t(r4) > 1u || IsNan(x)) [[unlikely]] return false;
  ctx.fpscr.disableFlushMode();
  double f13 = Abs(x);
  double f0 = Fw(kAsinTbl, 12);  // 0.5
  double f12 = ctx.f12.f64, f11 = ctx.f11.f64, f10 = ctx.f10.f64;
  uint64_t r10;
  if (f13 > f0) {
    f12 = Fw(kAsinTbl, 4);  // 1.0
    r10 = uint64_t(1) - r4;
    f13 = f12 - f13;
    f11 = Fw(kAsinTbl, 8);  // 2.0
    f0 = f13 * f0;
    f13 = std::sqrt(f0);
    f13 = f13 * f11;
    f13 = Neg(f13);
  } else {
    r10 = r4;
    f0 = f13 * f13;
    if (uint32_t(r4) == 0) {
      f12 = Fw(kAsinTbl, 0);  // 0.0
      if (x == f12) {         // fcmpu; beqlr
        ctx.f13.f64 = f13;
        ctx.f12.f64 = f12;
        ctx.r10.u64 = r10;
        return true;
      }
    }
  }
  f0 = K(f0);
  f11 = Td(kAsinTbl, 120);
  f10 = f11 + f0;
  f12 = Td(kAsinTbl, 80);
  f11 = Td(kAsinTbl, 72);
  r10 = uint32_t(uint32_t(r10) << 3);
  f11 = std::fma(f12, f0, f11);
  f12 = Td(kAsinTbl, 112);
  f10 = std::fma(f10, f0, f12);
  f12 = Td(kAsinTbl, 64);
  f11 = std::fma(f11, f0, f12);
  f12 = Td(kAsinTbl, 104);
  f10 = std::fma(f10, f0, f12);
  f12 = Td(kAsinTbl, 56);
  f11 = std::fma(f11, f0, f12);
  f12 = Td(kAsinTbl, 96);
  f10 = std::fma(f10, f0, f12);
  f12 = Td(kAsinTbl, 48);
  f11 = std::fma(f11, f0, f12);
  f12 = Td(kAsinTbl, 88);
  f12 = std::fma(f10, f0, f12);
  f0 = f11 * f0;
  f0 = f0 * f13;
  f0 = f0 / f12;
  f0 = f0 + f13;
  double f1;
  if (uint32_t(r4) == 0) {
    f13 = Td(kAsinTbl, 16 + uint32_t(r10));
    f0 = f13 + f0;
    f13 = Neg(f0);
    f1 = ::rex::ppc::GeZeroAnyMode(x) ? f0 : f13;
    if (IsNan(f1)) [[unlikely]] return false;
  } else {
    const uint64_t r9 = uint64_t(kLis82A8 + -5984 + 16);
    f13 = Td(kAsinTbl, 16 + uint32_t(r10));
    f12 = Td(kAsinTbl, 32 + uint32_t(r10));
    f13 = f13 - f0;
    f0 = f12 + f0;
    f1 = ::rex::ppc::GeZeroAnyMode(x) ? f13 : f0;
    if (IsNan(f1)) [[unlikely]] return false;
    ctx.r9.u64 = r9;
  }
  ctx.f1.f64 = f1;
  ctx.f10.f64 = f10;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  ctx.r10.u64 = r10;
  return true;
}
}  // namespace n_828D8DA0

// sub_828D8E98 - asin(x): the same kernel with the table index fixed (0 or 1) and its pi/2 term loaded early (f9).
// x = +-0 returns x. No guest memory written. Registers: f1, f9-f13, r9, r10.
namespace n_828D8E98 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) {
  using namespace pgr4m;
  if (!PGR4M_ON(kAsin)) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  if (IsNan(x)) [[unlikely]] return false;
  ctx.fpscr.disableFlushMode();
  double f13 = Abs(x);
  double f0 = Fw(kAsinTbl, 12);  // 0.5
  double f12 = ctx.f12.f64, f11 = ctx.f11.f64, f10 = ctx.f10.f64;
  uint64_t r10;
  if (f13 > f0) {
    f12 = Fw(kAsinTbl, 4);  // 1.0
    r10 = 1;
    f13 = f12 - f13;
    f11 = Fw(kAsinTbl, 8);  // 2.0
    f0 = f13 * f0;
    f13 = std::sqrt(f0);
    f13 = f13 * f11;
    f13 = Neg(f13);
  } else {
    f12 = Fw(kAsinTbl, 0);  // 0.0
    r10 = 0;
    f0 = f13 * f13;
    if (x == f12) {  // fcmpu; beqlr
      ctx.f13.f64 = f13;
      ctx.f12.f64 = f12;
      ctx.r10.u64 = r10;
      return true;
    }
  }
  f0 = K(f0);
  f11 = Td(kAsinTbl, 120);
  r10 = uint32_t(uint32_t(r10) << 3);
  f10 = f11 + f0;
  f12 = Td(kAsinTbl, 80);
  f11 = Td(kAsinTbl, 72);
  const uint64_t r9 = uint64_t(kLis82A8 + -5984 + 16);
  f11 = std::fma(f12, f0, f11);
  f12 = Td(kAsinTbl, 112);
  const double f9 = Td(kAsinTbl, 16 + uint32_t(r10));
  f10 = std::fma(f10, f0, f12);
  f12 = Td(kAsinTbl, 64);
  f11 = std::fma(f11, f0, f12);
  f12 = Td(kAsinTbl, 104);
  f10 = std::fma(f10, f0, f12);
  f12 = Td(kAsinTbl, 56);
  f11 = std::fma(f11, f0, f12);
  f12 = Td(kAsinTbl, 96);
  f10 = std::fma(f10, f0, f12);
  f12 = Td(kAsinTbl, 48);
  f11 = std::fma(f11, f0, f12);
  f12 = Td(kAsinTbl, 88);
  f12 = std::fma(f10, f0, f12);
  f0 = f11 * f0;
  f0 = f0 * f13;
  f0 = f0 / f12;
  f0 = f0 + f13;
  f0 = f0 + f9;
  f13 = Neg(f0);
  const double f1 = ::rex::ppc::GeZeroAnyMode(x) ? f0 : f13;
  if (IsNan(f1)) [[unlikely]] return false;
  ctx.f1.f64 = f1;
  ctx.f9.f64 = f9;
  ctx.f10.f64 = f10;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  ctx.r9.u64 = r9;
  ctx.r10.u64 = r10;
  return true;
}
}  // namespace n_828D8E98

// ---------------------------------------------------------------------------------------------------------------------
// atan (sub_828D97F0) and atan2 (sub_828D98D8): the same reduction and rational polynomial with the table at 0x82A7E928.
namespace pgr4m {
// The polynomial block shared by both (instructions 0x827E9110.. / 0x827E923C..): f0 = f13^2 in, f0 = f13 + f13 * f0 * P / Q
// out; f10-f12 as the original leaves them. r10 > 1 (signed 32-bit) negates the result before the table word is added.
struct AtanOut {
  double f0, f10, f11, f12, f13;
  uint64_t r10;
};
[[gnu::always_inline]] inline AtanOut AtanTail(double f13, uint64_t r10, double f12) {
  AtanOut o;
  double f0 = K(f13 * f13);
  double f11 = Td(kAtanTbl, 112);
  f12 = Td(kAtanTbl, 80);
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
  o.f13 = f13;
  o.r10 = r10;
  return o;
}
}  // namespace pgr4m

// sub_828D97F0 - atan(x). |x| > 1: x := 1 / |x| (r10 = 2); then if the argument exceeds tan(pi/12) = 0.2679...:
// x := (sqrt3 x - 1) / (sqrt3 + x) (r10 += 1); the polynomial; the table word {0, pi/6, pi/2, pi/3} indexed by r10 added;
// the sign of x applied by fsel. |x| > 4.49e307 returns +-pi/2 at once (r10 untouched there); x = +-0 returns x.
// Stores |x| (bits) at r1 - 16. Registers: f1, f10-f13, r9? no: r10 only (+ r11 local, f0 local).
namespace n_828D97F0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr4m;
  if (!PGR4M_ON(kAtan)) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  const uint32_t slot = ctx.r1.u32 - 16u;
  if (IsNan(x) || !Straight(slot, 8)) [[unlikely]] return false;
  ctx.fpscr.disableFlushMode();
  const uint64_t xabs = B(x) & ~kSign;
  double f13 = D(xabs);
  double f12 = ctx.f12.f64, f11 = ctx.f11.f64, f10 = ctx.f10.f64;
  uint64_t r10 = ctx.r10.u64;
  double f0 = Fw(kAtanTbl, 176);  // 1.0
  double res;
  if (f13 > f0) {
    f12 = Td(kAtanTbl, 48);  // 4.49e307
    if (f13 > f12) {
      res = D(kAtanTbl[1]);  // pi/2, raw bits (lfd into f0 as u64)
      goto sign;
    }
    r10 = 2;
    f13 = f0 / f13;
  } else {
    r10 = 0;
  }
  f12 = Td(kAtanTbl, 24);
  if (f13 > f12) {
    f12 = Td(kAtanTbl, 40);
    r10 = r10 + 1;
    f11 = f12 + f13;
    f0 = std::fma(f12, f13, -f0);
    f13 = f0 / f11;
  }
  {
    const AtanOut o = AtanTail(f13, r10, f12);
    f10 = o.f10;
    f11 = o.f11;
    f12 = o.f12;
    f13 = o.f13;
    r10 = uint32_t(uint32_t(o.r10) << 3);
    f13 = Td(kAtanTbl, 128 + uint32_t(r10));
    res = f13 + o.f0;
  }
sign:
  if (xabs != 0) {
    f13 = Neg(res);
    const double f1 = ::rex::ppc::GeZeroAnyMode(x) ? res : f13;
    if (IsNan(f1)) [[unlikely]] return false;
    ctx.f1.f64 = f1;
  }
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  W64(base, slot, xabs);
  ctx.f10.f64 = f10;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  ctx.r10.u64 = r10;
  return true;
}
}  // namespace n_828D97F0

// sub_828D98D8 - atan2(y = f1, x = f2). Stores f1 at r1 + 16 and f2 at r1 + 24. x = +-0: y = +-0 gives +-0 (x = +0) or
// +-pi (x = -0), else +-pi/2; otherwise the quotient min(|y|,|x|) / max(|y|,|x|) (r10 = 2 when |y| > |x|) through the same
// reduction and polynomial as atan, then pi - r for x < 0 (fsel on f2) and the sign of y (high word of the stored f1).
// Registers: f1, f10-f13, r9, r10.
namespace n_828D98D8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr4m;
  if (!PGR4M_ON(kAtan2)) [[unlikely]] return false;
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
  if (x == f0) {
    if (y == f0) {
      r10 = uint32_t(xb >> 32) & 0x80000000u;
      if (r10 != 0) {
        r10 = uint32_t(yb >> 32) & 0x80000000u;
        f0 = D(kAtanTbl[2]);  // pi
        if (r10 != 0) f1 = Neg(f0); else f1 = f0;
        set_f1 = true;
      }
      goto commit;
    }
    f0 = D(kAtanTbl[1]);  // pi/2 raw bits
    goto tail;
  }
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
  {
    const AtanOut o = AtanTail(f13, r10, f12);
    f10 = o.f10;
    f11 = o.f11;
    f12 = o.f12;
    f13 = o.f13;
    r10 = uint32_t(uint32_t(o.r10) << 3);
    r9 = uint64_t(kLis82A8 + -5848 + 128);
    f13 = Td(kAtanTbl, 128 + uint32_t(r10));
    f0 = f13 + o.f0;
  }
tail:
  f13 = D(kAtanTbl[2]);  // pi
  f13 = f13 - f0;
  f1 = ::rex::ppc::GeZeroAnyMode(x) ? f0 : f13;
  if ((uint32_t(yb >> 32) & 0x80000000u) != 0) f1 = Neg(f1);  // r11 (a local of the original) = high word of the stored f1
  set_f1 = true;
commit:
  if (set_f1 && IsNan(f1)) [[unlikely]] return false;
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
}  // namespace n_828D98D8

// ---------------------------------------------------------------------------------------------------------------------
// sin (sub_828D84C8) and cos (sub_828D8598), table at 0x82A7E820.
// sin: n = round(|x| / pi) (fctid, the guest's rounding mode), r = |x| - n pi in two fused steps (pi as 3.14159265346825 +
// 1.2154e-10), a degree-13 odd polynomial, sign flipped for odd n, multiplied by the sign of x (+-1.0 chosen by fsel);
// |x| >= 2.2e8 gives the indefinite NaN (declined, as every NaN result). x = +-0 returns x. Stores |x| bits at r1 - 8
// and the int64 n (fctidz) at r1 - 16. Registers: f1, f8-f13, r10.
namespace n_828D84C8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr4m;
  if (!PGR4M_ON(kSin)) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  const uint32_t slot = ctx.r1.u32 - 16u;
  if (IsNan(x) || !Straight(slot, 16)) [[unlikely]] return false;
  ctx.fpscr.disableFlushMode();
  const uint64_t xabs = B(x) & ~kSign;
  double f12 = D(xabs);
  double f0 = Fw(kSinTbl, 28);  // 1.0
  double f9 = Fw(kSinTbl, 32);  // -1.0
  f9 = ::rex::ppc::GeZeroAnyMode(x) ? f0 : f9;
  f0 = Td(kSinTbl, 8);  // 1/pi
  f0 = f0 * f12;
  double f13 = Td(kSinTbl, 40);
  double f11 = Td(kSinTbl, 48);
  double f10 = Td(kSinTbl, 112);
  f0 = double(::rex::ppc::fctid(f0));
  f13 = REX_FNEG_FUSED(std::fma(f13, f0, -f12));
  const int64_t f8 = ::rex::ppc::fctidz(f0);
  f13 = REX_FNEG_FUSED(std::fma(f11, f0, -f13));
  f11 = Td(kSinTbl, 104);
  f0 = K(f13 * f13);
  f10 = std::fma(f10, f0, f11);
  f11 = Td(kSinTbl, 96);
  f10 = std::fma(f10, f0, f11);
  f11 = Td(kSinTbl, 88);
  f10 = std::fma(f10, f0, f11);
  f11 = Td(kSinTbl, 80);
  const bool odd = (uint64_t(f8) & 1u) != 0;
  f10 = std::fma(f10, f0, f11);
  f11 = Td(kSinTbl, 72);
  f10 = std::fma(f10, f0, f11);
  f11 = Td(kSinTbl, 64);
  f10 = std::fma(f10, f0, f11);
  f11 = Td(kSinTbl, 56);
  f10 = std::fma(f10, f0, f11);
  f11 = D(kOne);
  f0 = std::fma(f10, f0, f11);
  f0 = f0 * f13;
  if (odd) f0 = Neg(f0);
  f13 = f0 * f9;
  double f1 = x;
  if (xabs != 0) {
    f0 = Td(kSinTbl, 16);  // 220000000.0
    f12 = f12 - f0;
    f0 = D(kQNanIndefinite);
    f1 = ::rex::ppc::GeZeroAnyMode(f12) ? f0 : f13;
    if (IsNan(f1)) [[unlikely]] return false;
  }
  if (!s.Note(slot, 16)) [[unlikely]] return true;
  W64(base, slot + 8u, xabs);
  W64(base, slot, uint64_t(f8));
  ctx.f1.f64 = f1;
  ctx.f8.s64 = f8;
  ctx.f9.f64 = f9;
  ctx.f10.f64 = f10;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  ctx.r10.u64 = xabs;
  return true;
}
}  // namespace n_828D84C8

// sub_828D8598 - cos(x): n = round((|x| + pi/2) / pi) - 0.5 (fctid of the quotient, the guest's rounding mode; the same
// reduction constants and polynomial as sin), then the result is multiplied by nothing else (cos is even): the sign
// comes from n's parity only. |x| == 0 returns 1.0; |x| + pi/2 >= 2.2e8 gives the indefinite NaN (declined).
// Stores the int64 fctidz of the rounded quotient at r1 - 16. Registers: f1, f7-f13, r10.
namespace n_828D8598 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr4m;
  if (!PGR4M_ON(kCos)) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  const uint32_t slot = ctx.r1.u32 - 16u;
  if (IsNan(x) || !Straight(slot, 8)) [[unlikely]] return false;
  ctx.fpscr.disableFlushMode();
  double f12 = Abs(x);
  double f0 = Td(kSinTbl, 0);  // pi/2
  double f13 = Fw(kSinTbl, 36);  // 0.5
  double f10 = Td(kSinTbl, 40);
  double f11 = f0 + f12;
  f0 = Td(kSinTbl, 8);  // 1/pi
  double f9 = Td(kSinTbl, 48);
  double f8 = Td(kSinTbl, 112);
  f0 = f0 * f11;
  f0 = double(::rex::ppc::fctid(f0));
  const double f7 = f0;
  f0 = f0 - f13;
  const int64_t q = ::rex::ppc::fctidz(f7);
  f13 = REX_FNEG_FUSED(std::fma(f10, f0, -f12));
  f10 = Td(kSinTbl, 104);
  f13 = REX_FNEG_FUSED(std::fma(f9, f0, -f13));
  f0 = K(f13 * f13);
  f9 = std::fma(f8, f0, f10);
  f10 = Td(kSinTbl, 96);
  f9 = std::fma(f9, f0, f10);
  f10 = Td(kSinTbl, 88);
  f9 = std::fma(f9, f0, f10);
  f10 = Td(kSinTbl, 80);
  const bool odd = (uint64_t(q) & 1u) != 0;
  f9 = std::fma(f9, f0, f10);
  f10 = Td(kSinTbl, 72);
  f9 = std::fma(f9, f0, f10);
  f10 = Td(kSinTbl, 64);
  f9 = std::fma(f9, f0, f10);
  f10 = Td(kSinTbl, 56);
  f9 = std::fma(f9, f0, f10);
  f10 = D(kOne);
  f0 = std::fma(f9, f0, f10);
  f0 = f0 * f13;
  if (odd) f0 = Neg(f0);
  const uint64_t xabs = B(f12);
  f13 = Fw(kSinTbl, 24);  // 0.0
  double f1;
  if (f12 == f13) {
    f1 = Fw(kSinTbl, 28);  // 1.0
  } else {
    f13 = Td(kSinTbl, 16);  // 220000000.0
    f12 = f11 - f13;
    f13 = D(kQNanIndefinite);
    f1 = ::rex::ppc::GeZeroAnyMode(f12) ? f13 : f0;
    if (IsNan(f1)) [[unlikely]] return false;
  }
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  W64(base, slot, uint64_t(q));
  ctx.f1.f64 = f1;
  ctx.f7.f64 = f7;
  ctx.f8.f64 = f8;
  ctx.f9.f64 = f9;
  ctx.f10.f64 = f10;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  ctx.r10.u64 = uint64_t(kLis8200);
  (void)xabs;
  return true;
}
}  // namespace n_828D8598

// ---------------------------------------------------------------------------------------------------------------------
// sub_828D9A80 - tan(x): n = round(x * 2/pi) (fctid), r = x - n pi/2 in two fused steps (pi/2 as 1.5707963267341256 +
// 6.0771005e-11... high and low from 0x82A7E9E0), a rational function; the quotient is p / q for even n and -q / p for
// odd n; |x| >= 2.2e8 gives the indefinite NaN (declined). x = +-0 returns x at once, with nothing written. Stores the int64
// n (fctid) at r1 - 16. Registers: f1, f9-f13, r10.
namespace n_828D9A80 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr4m;
  if (!PGR4M_ON(kTan)) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  const uint32_t slot = ctx.r1.u32 - 16u;
  if (IsNan(x) || !Straight(slot, 8)) [[unlikely]] return false;
  ctx.fpscr.disableFlushMode();
  if (x == 0.0) return true;  // f1 == 0.0 (RO 0x820012A8): beqlr, nothing written
  double f0 = D(0x3FE45F306DC9C883ull);
  f0 = x * f0;
  double f12 = Td(kTanTbl, 0);
  double f11 = Td(kTanTbl, 8);
  double f9 = D(0x3EA0B774F07678E9ull);
  double f10 = D(0x3EF2BAB72EA2C724ull);
  const int64_t q = ::rex::ppc::fctid(f0);
  double f13 = double(q);
  f0 = REX_FNEG_FUSED(std::fma(f12, f13, -x));
  f12 = D(0x3F6C0E82A63BAADFull);
  f13 = REX_FNEG_FUSED(std::fma(f11, f13, -f0));
  f0 = K(f13 * f13);
  f11 = REX_FNEG_FUSED(std::fma(f0, f10, -f12));
  const bool odd = (uint64_t(q) & 1u) != 0;
  f12 = D(0x3F346F6499094841ull);
  f10 = std::fma(f0, f9, -f12);
  f12 = D(0x3FC112B5E54D0900ull);
  f11 = std::fma(f11, f0, -f12);
  f12 = D(0x3F9A479EA17E2159ull);
  f10 = std::fma(f10, f0, f12);
  f12 = D(kOne);
  f9 = std::fma(f11, f0, f12);
  f11 = D(0x3FDDDEB047FBD9D5ull);
  f11 = std::fma(f10, f0, -f11);
  f13 = f9 * f13;
  f0 = std::fma(f11, f0, f12);
  if (!odd) {
    f0 = f13 / f0;
  } else {
    f13 = Neg(f13);
    f0 = f0 / f13;
  }
  f12 = Abs(x);
  f13 = D(0x41B1C5831ADD62E4ull);
  f12 = f12 - f13;
  f13 = D(kQNanIndefinite);
  const double f1 = ::rex::ppc::GeZeroAnyMode(f12) ? f13 : f0;
  if (IsNan(f1)) [[unlikely]] return false;
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  W64(base, slot, uint64_t(q));
  ctx.f1.f64 = f1;
  ctx.f9.f64 = f9;
  ctx.f10.f64 = f10;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  ctx.r10.u64 = uint64_t(kLis8224);
  return true;
}
}  // namespace n_828D9A80

// ---------------------------------------------------------------------------------------------------------------------
// sub_828D90F8 - classifier used by pow: r3 = 2 if x is an even integer (zero included), 1 if x is an odd integer, 0
// otherwise (non-integers, denormals, infinities, NaN, integers beyond 2^63). The integer test is
// double(fctid(x)) == x in the guest's rounding mode, the parity test the same on x * 0.5. Stores x at r1 + 16. A nonzero
// denormal returns 0 BEFORE the flush mode is switched off (as the original does). Registers: r3, f13 (when reached).
namespace n_828D90F8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr4m;
  if (!PGR4M_ON(kFpclass)) [[unlikely]] return false;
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
}  // namespace n_828D90F8

// ---------------------------------------------------------------------------------------------------------------------
// sub_828DB7C8 - natural log(x) (table at 0x82242828). x == 1 returns +0. +inf returns x. x = +-0 returns -inf. Negative
// numbers, -inf and NaN give the indefinite NaN (declined). Otherwise x = m 2^e with m in [0.5, 1) (the exponent field of a
// copy of x replaced by 0x3FE, a denormal first scaled by 2^53), m reduced by sqrt(0.5) (m - 0.5 over 0.5 (m + 1) style:
// f = (m - 0.5) - 0.5 and 0.5 (f + 1) or (m - 0.5) and 0.5 ((m - 0.5) + 1) with e - 1), a rational function of f^2 and
// e ln 2 as 0.693359375 e + (-2.1219e-4) e added in two fused steps. Stores x (or x * 2^53 for a denormal) at r1 + 16,
// and e as int64 at r1 - 16 (the positive finite path only). Registers: f1, f6-f13, r9, r10, (f8 always).
namespace n_828DB7C8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr4m;
  if (!PGR4M_ON(kLog)) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  const uint32_t sp = ctx.r1.u32;
  if (IsNan(x) || !Straight(sp - 16u, 32)) [[unlikely]] return false;
  ctx.fpscr.disableFlushMode();
  const uint64_t xb = B(x);
  const double f8 = D(kOne);
  if (x == f8) {  // log(1) = +0
    if (!s.Note(sp + 16u, 8)) [[unlikely]] return true;
    W64(base, sp + 16u, xb);
    ctx.f8.f64 = f8;
    ctx.f1.u64 = 0;
    return true;
  }
  uint64_t r10 = uint32_t(xb >> 48) & 0x7FF0u;
  if (r10 == 0x7FF0u) {  // infinity or NaN
    if (!(x > D(kLogTbl[16]))) return false;  // -inf, NaN: the indefinite NaN
    if (!s.Note(sp + 16u, 8)) [[unlikely]] return true;  // +inf: f1 is returned unchanged
    W64(base, sp + 16u, xb);
    ctx.f8.f64 = f8;
    ctx.r10.u64 = r10;
    return true;
  }
  if (!(x > 0.0)) {
    if (x != 0.0) return false;  // negative: the indefinite NaN
    if (!s.Note(sp + 16u, 8)) [[unlikely]] return true;  // zero: -inf (the +inf word at 0x82A7EFD0, negated)
    W64(base, sp + 16u, xb);
    ctx.f8.f64 = f8;
    ctx.r9.u64 = uint64_t(kLis8200);
    ctx.r10.u64 = r10;
    ctx.f1.u64 = 0xFFF0000000000000ull;
    return true;
  }
  // x > 0, finite.
  uint32_t r11 = uint32_t(xb >> 48);  // the halfword at r1 + 16
  uint64_t f1bits = xb;
  if (x < D(0x0010000000000000ull)) {  // denormal: scaled by 2^53, stored again at r1 + 16
    f1bits = B(x * D(kLogTbl[15]));
    r11 = uint32_t(f1bits >> 48);
    r10 = uint64_t(int64_t((r11 >> 4) & 0x7FFu) + -1075);
  } else {
    r10 = uint64_t(int64_t((uint32_t(r10) >> 4) & 0xFFFu) + -1022);
  }
  r11 = (r11 & 32783u) | 16352u;  // exponent field -> 0x3FE: m in [0.5, 1)
  double f0 = D((uint64_t(r11) << 48) | (f1bits & 0x0000FFFFFFFFFFFFull));
  double f13 = D(kLogTbl[0]);  // sqrt(0.5)
  const bool gt = f0 > f13;
  f13 = D(kHalf);
  double f12, f11;
  if (gt) {
    f12 = f0 - f13;
    f11 = f0 + f8;
    f0 = f12 - f13;
    f13 = f11 * f13;
  } else {
    f0 = f0 - f13;
    r10 = r10 + uint64_t(int64_t(-1));
    f12 = f0 + f8;
    f13 = f12 * f13;
    f11 = ctx.f11.f64;
  }
  const uint64_t r9 = uint64_t(int64_t(int32_t(uint32_t(r10))));  // the exponent e, stored at r1 - 16
  f13 = f0 / f13;
  r10 = uint64_t(kLis8224);
  const double f10 = D(kLogTbl[1]);  // 0.693359375
  f11 = D(kLogTbl[14]);
  f0 = K(f13 * f13);
  double f9 = D(kLogTbl[13]);
  double f7 = f0 - f9;
  f9 = D(kLogTbl[12]);
  f12 = double(int64_t(r9));
  const double f6 = K(f12 * f9);
  f9 = D(kLogTbl[5]);
  f9 = REX_FNEG_FUSED(std::fma(f0, f11, -f9));
  f11 = D(kLogTbl[8]);
  f7 = std::fma(f7, f0, f11);
  f11 = D(kLogTbl[11]);
  f9 = std::fma(f9, f0, -f11);
  f11 = D(kLogTbl[10]);
  f11 = std::fma(f7, f0, -f11);
  f0 = f9 * f0;
  f0 = f0 / f11;
  f0 = f0 + f8;
  f0 = std::fma(f0, f13, -f6);
  const double f1 = std::fma(f12, f10, f0);
  if (IsNan(f1)) [[unlikely]] return false;
  if (!s.Note(sp - 16u, 8) || !s.Note(sp + 16u, 8)) [[unlikely]] return true;
  W64(base, sp + 16u, f1bits);
  W64(base, sp - 16u, r9);
  ctx.f1.f64 = f1;
  ctx.f6.f64 = f6;
  ctx.f7.f64 = f7;
  ctx.f8.f64 = f8;
  ctx.f9.f64 = f9;
  ctx.f10.f64 = f10;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  ctx.r9.u64 = r9;
  ctx.r10.u64 = r10;
  return true;
}
}  // namespace n_828DB7C8

// ---------------------------------------------------------------------------------------------------------------------
// sub_828D9B58 - exp(x) (table at 0x82A7E9F0). n = round(x * log2 e) (fctid, the guest's rounding mode) and
// r = x - n ln 2 in two fused steps; a rational function in r^2; 0.5 + r P / (Q - r P); scaled by 2^(n+1) by ADDING n + 1
// to the exponent field through the stack (n + 1 == 0: not scaled); x > 709.78 gives +inf, x < -708.39 gives +0.
// Stores the low word of fctiwz(n) at r1 - 32 (with its card), and, when scaled, the result at r1 - 32 / - 24 / - 16.
// Registers: f1, f8-f13, r8, r9, r10 (r8, r9 only when scaled).
namespace n_828D9B58 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr4m;
  if (!PGR4M_ON(kExp)) [[unlikely]] return false;
  const double x = ctx.f1.f64;
  const uint32_t sp = ctx.r1.u32;
  if (IsNan(x) || !Straight(sp - 32u, 32)) [[unlikely]] return false;
  ctx.fpscr.disableFlushMode();
  double f0 = Td(kExpTbl, 32);  // log2(e)
  f0 = f0 * x;
  double f13 = Td(kExpTbl, 40);
  double f12 = Td(kExpTbl, 48);
  double f11 = Td(kExpTbl, 72);
  double f10 = Td(kExpTbl, 96);
  const double f9 = Fw(kExpTbl, 108);  // 0.5
  f0 = double(::rex::ppc::fctid(f0));
  f13 = REX_FNEG_FUSED(std::fma(f13, f0, -x));
  const int64_t f8 = ::rex::ppc::fctiwz(f0);
  f13 = REX_FNEG_FUSED(std::fma(f12, f0, -f13));
  f12 = Td(kExpTbl, 64);
  f0 = K(f13 * f13);
  f11 = std::fma(f11, f0, f12);
  f12 = Td(kExpTbl, 88);
  f10 = std::fma(f10, f0, f12);
  f12 = Td(kExpTbl, 56);
  f11 = std::fma(f11, f0, f12);
  f12 = Td(kExpTbl, 80);
  f12 = std::fma(f10, f0, f12);
  f0 = K(f11 * f13);
  const uint32_t nlow = uint32_t(f8);  // the word stored at r1 - 32 and read back
  uint64_t r10 = uint64_t(nlow) + 1;
  const bool scale = int32_t(uint32_t(r10)) != 0;  // n + 1 != 0
  f13 = f12 - f0;
  f0 = f0 / f13;
  f0 = f0 + f9;
  const uint64_t f0orig = B(f0);
  uint64_t f0patched = f0orig;
  uint64_t r9 = ctx.r9.u64, r8 = ctx.r8.u64;
  if (scale) {
    const uint32_t top = uint32_t(f0orig >> 48);  // the halfword read at r1 - 24 and r1 - 16
    r9 = (top >> 4) & 0x7FFu;
    r9 = uint64_t(int64_t(r9) + -1022);
    r9 = uint64_t(int64_t(int16_t(uint16_t(r9))));
    r8 = top;
    r10 = r9 + r10;
    r10 = uint64_t(int64_t(r10) + 1022);
    r10 = uint32_t(uint32_t(r10) << 4);
    r8 = r8 & 32783u;
    r10 = r10 | r8;
    f0patched = (f0orig & 0x0000FFFFFFFFFFFFull) | (uint64_t(uint16_t(r10)) << 48);  // sth r10,-32(r1)
    f0 = D(f0patched);
  }
  f13 = Td(kExpTbl, 0);
  f11 = x - f13;
  f13 = Td(kExpTbl, 8);
  f12 = Td(kExpTbl, 16);
  f10 = f13 - x;
  f13 = Fw(kExpTbl, 104);  // 0.0
  f0 = ::rex::ppc::GeZeroAnyMode(f11) ? f12 : f0;
  const double f1 = ::rex::ppc::GeZeroAnyMode(f10) ? f13 : f0;
  if (IsNan(f1)) [[unlikely]] return false;
  if (!s.Note(sp - 32u, scale ? 24u : 4u)) [[unlikely]] return true;
  ::banjo::hot::Card(base, sp - 32u, 4);  // stw through r10: REX_STORE_U32_C
  if (scale) {
    W64(base, sp - 24u, f0orig);
    W64(base, sp - 16u, f0orig);
    W64(base, sp - 32u, f0patched);
  } else {
    W32(base, sp - 32u, nlow);
  }
  ctx.f1.f64 = f1;
  ctx.f8.s64 = f8;
  ctx.f9.f64 = f9;
  ctx.f10.f64 = f10;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  ctx.r8.u64 = r8;
  ctx.r9.u64 = r9;
  ctx.r10.u64 = r10;
  return true;
}
}  // namespace n_828D9B58


// ---------------------------------------------------------------------------------------------------------------------
// sub_828DAC10 - fmod(x = f1, y = f2): integer arithmetic only (no floating-point operation; NaN results are the constant
// word at 0x82A7EFD8, not computed, so nothing is declined for them). x infinite or NaN: the indefinite NaN; y infinite:
// x unchanged (a NaN y: the indefinite NaN); |x| < |y|: x unchanged; y = 0: the indefinite NaN; x = 0: x. Otherwise the
// 53-bit significands are aligned and reduced by a shift-and-subtract loop (clz-normalised), the result rebuilt with the
// sign of x. Stores f1 at r1 + 16, f2 at r1 + 24 (always) and the sign word / result at r1 - 16 (once the general
// path is reached). Registers: f1 (when it changes), r4-r10.
namespace n_828DAC10 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr4m;
  if (!PGR4M_ON(kFmod)) [[unlikely]] return false;
  const uint32_t sp = ctx.r1.u32;
  if (!Straight(sp - 16u, 48)) [[unlikely]] return false;
  const uint64_t xb = B(ctx.f1.f64), yb = B(ctx.f2.f64);
  uint64_t r4 = ctx.r4.u64, r5 = ctx.r5.u64, r6 = ctx.r6.u64, r7 = ctx.r7.u64, r8 = ctx.r8.u64, r9 = ctx.r9.u64,
           r10 = ctx.r10.u64, r11 = 0;
  uint64_t f1 = ctx.f1.u64;
  bool wr16 = false;
  uint64_t v16 = 0;
  const auto clz = [](uint64_t v) -> uint64_t {  // cntlzd then extsw: 0..64
    return uint64_t(int64_t(int32_t(v == 0 ? 64u : uint32_t(__builtin_clzll(v)))));
  };
  const auto sld = [](uint64_t v, uint64_t n) -> uint64_t { return (n & 0x40) ? 0 : (v << (n & 0x7F)); };
  const auto srd = [](uint64_t v, uint64_t n) -> uint64_t { return (n & 0x40) ? 0 : (v >> (n & 0x7F)); };
  r11 = uint32_t(xb >> 48) & 0x7FF0u;
  if (r11 == 32752u) goto nan;
  r11 = uint32_t(yb >> 48) & 0x7FF0u;
  if (r11 != 32752u) goto general;
  {
    r11 = uint32_t(yb >> 32);
    const bool hi_inf = uint32_t(r11) == 0x7FF00000u;
    r10 = 2146435072;
    r10 = uint32_t(yb);
    if (hi_inf) {
      if (uint32_t(r10) == 0) goto done;
    }
    r9 = uint64_t(int64_t(-1048576));
    if (uint32_t(r11) != uint32_t(r9)) goto nan;
    if (uint32_t(r10) == 0) goto done;
    goto nan;
  }
general:
  r10 = yb;
  r7 = xb;
  r11 = r10 & 0x7FFFFFFFFFFFFFFFull;
  r9 = r7 & 0x7FFFFFFFFFFFFFFFull;
  if (r9 < r11) goto done;
  r4 = r7 & 0x8000000000000000ull;
  r8 = std::rotl(r10, 12) & 0x7FF;
  r10 = std::rotl(r10, 11) & 0x7FFFFFFFFFFFFFFFull;
  r9 = 1;
  r11 = std::rotl(r7, 12) & 0x7FF;
  wr16 = true;
  v16 = r4;
  r10 = r10 & 0xFFFFFFFFFFFFF800ull;
  r6 = std::rotl(r9, 63);
  if (int64_t(r8) != 0) goto y_normal;
  if (r10 == 0) goto nan;
  r9 = clz(r10);
  r8 = uint64_t(1) - r9;
  r5 = sld(r10, r9 & 0xFF);
  goto x_part;
y_normal:
  r5 = r10 | r6;
x_part:
  r10 = 0;
  r10 = (std::rotl(r7, 11) & 0x7FFFFFFFFFFFF800ull) | (r10 & 0x80000000000007FFull);
  if (int64_t(r11) != 0) goto x_normal;
  if (r10 == 0) goto done;
  r11 = clz(r10);
  r10 = sld(r10, r11 & 0xFF);
  r11 = uint64_t(1) - r11;
  goto x_ready;
x_normal:
  r10 = r10 | r6;
x_ready:
  r7 = std::rotl(r5, 63) & 0x7FFFFFFFFFFFFFFFull;
  goto loop_test;
loop_body:
  r9 = r5;
  if (r10 < r5) r9 = r7;
  r10 = r10 - r9;
  r9 = clz(r10);
  r11 = r11 - r9;
  r10 = sld(r10, r9 & 0xFF);
loop_test:
  if (int64_t(r11) > int64_t(r8)) goto loop_body;
  if (r11 != r8) goto finish;
  if (r10 < r5) goto finish;
  r10 = r10 - r5;
  r9 = clz(r10);
  r11 = r11 - r9;
  r10 = sld(r10, r9 & 0xFF);
finish:
  if (r10 == 0) goto result_f1;  // f1 = the word at r1 - 16 (the sign: +-0)
  if (int64_t(r11) > 0) goto assemble;
  r9 = uint64_t(1) - r11;
  r11 = 0;
  r10 = srd(r10, r9 & 0xFF);
assemble:
  r11 = std::rotl(r11, 52) & 0xFFF0000000000000ull;
  r10 = std::rotl(r10, 53) & 0x000FFFFFFFFFFFFFull;
  r11 = r10 + r11;
  r11 = r11 + r4;
  v16 = r11;
result_f1:
  f1 = v16;
  goto done;
nan:
  f1 = kQNanIndefinite;
done:
  if (!s.Note(sp + 16u, 16) || (wr16 && !s.Note(sp - 16u, 8))) [[unlikely]] return true;
  W64(base, sp + 16u, xb);
  W64(base, sp + 24u, yb);
  if (wr16) W64(base, sp - 16u, v16);
  ctx.f1.u64 = f1;
  ctx.r4.u64 = r4;
  ctx.r5.u64 = r5;
  ctx.r6.u64 = r6;
  ctx.r7.u64 = r7;
  ctx.r8.u64 = r8;
  ctx.r9.u64 = r9;
  ctx.r10.u64 = r10;
  return true;
}
}  // namespace n_828DAC10

// pow (sub_828D92F0) has its native in fast/pgr4_fast_crt.h. Its special-value helper (sub_828D9168), log10 (sub_828DB948), sinh, cosh,
// tanh and modf (sub_828E0168 / 828E03D0 / 828E0598 / 828E0698) have none: they are short wrappers that run seldom or never, and the
// kernels they call (log, exp) have their natives above.

// sub_828D8F60 - acos(x): `li r4,1; b sub_828D8DA0`. 19 callers. Declines what the kernel declines (a NaN x, |x| > 1: the NaN result).
namespace n_828D8F60 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr4m;
  if (!PGR4M_ON(kAcos)) [[unlikely]] return false;
  const PPCRegister r4 = ctx.r4;
  ctx.r4.u64 = 1;
  if (!n_828D8DA0::Native(ctx, base, s)) [[unlikely]] {
    ctx.r4 = r4;
    return false;
  }
  return true;
}
}  // namespace n_828D8F60

}  // namespace banjo::hand
