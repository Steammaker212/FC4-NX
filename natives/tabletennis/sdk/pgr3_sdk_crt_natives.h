// Beautiful Katamari: SDK library natives ported from Project Gotham Racing 4 (pgr3_sdk_crt_natives.h) by tools/port_natives.py.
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

#ifndef PGR3_CRT_ON
#define PGR3_CRT_ON(k) true
#endif

// A register write the generated code wraps in REX_DEAD_DEF (a result no caller reads: tools/dead_ctx_defs.py leaves it
// out unless the build keeps dead defs) is wrapped the same way here, so the native writes it exactly where the original
// does. Builds whose headers do not define the macro write it.
#ifdef REX_DEAD_DEF
#define PGR3_DEAD_DEF(reg, statement) REX_DEAD_DEF(reg, statement)
#else
#define PGR3_DEAD_DEF(reg, statement) statement
#endif

namespace banjo::hand {
namespace pgr3crt {

enum CrtKey : uint32_t {
  kStrchr, kStrrchr, kStrncmp, kStrncpy, kWcsncpy, kWcsncmp, kStrncat, kWcslen, kStrnicmp, kStricmp, kCaseMap,
  kMemchr, kWcscmp, kWcsstr, kStrspn, kStrcspn, kWcscpy, kWcscat, kWcsncat, kStrlen, kTowlower, kMbtowc,
  kCtype, kFloatBits, kU64ToDouble, kRint, kFrexpLdexp, kStatus, kFrexp, kFpClass, kXtoa, kDiv, kFpCtl, kMisc, kSecure, kRintWrap
};

[[gnu::always_inline]] inline uint32_t R8(uint8_t* base, uint32_t a) { return *::banjo::hot::Raw(base, a); }
[[gnu::always_inline]] inline uint32_t R16(uint8_t* base, uint32_t a) {
  uint16_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 2);
  return __builtin_bswap16(v);
}
[[gnu::always_inline]] inline uint32_t R32(uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline void W32(uint8_t* base, uint32_t a, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 4);
}
[[gnu::always_inline]] inline void W64(uint8_t* base, uint32_t a, uint64_t v) {
  v = __builtin_bswap64(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 8);
}
// n >= 1 bytes from a on one side of the physical-address split of the PC build (and no wrap round 4 GB).
[[gnu::always_inline]] inline bool Straight(uint32_t a, uint32_t n) {
  if (uint64_t(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(a + n - 1u);
}
// Do [a, a + an) and [b, b + bn) share a byte? (64-bit, no wrap; an, bn >= 1)
[[gnu::always_inline]] inline bool Overlap(uint32_t a, uint64_t an, uint32_t b, uint64_t bn) {
  return uint64_t(a) < uint64_t(b) + bn && uint64_t(b) < uint64_t(a) + an;
}
[[gnu::always_inline]] inline double D(uint64_t bits) { return std::bit_cast<double>(bits); }
[[gnu::always_inline]] inline uint64_t B(double d) { return std::bit_cast<uint64_t>(d); }
constexpr uint64_t kSign = 0x8000000000000000ull;
}  // namespace pgr3crt

// sub_82435070 - strrchr: the LAST occurrence (the original keeps overwriting r3 while the byte matches and goes on to
// the terminator). r4 == 0: the terminator's address. Not found: r3 = 0. Reads only.
// Ported by tools/port_natives.py from PGR4 native 8247C0F0 (same instructions, addresses remapped).
namespace n_82435070 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kStrrchr)) [[unlikely]] return false;
  uint32_t p = ctx.r3.u32;
  const int32_t c = ctx.r4.s32;
  if (c == 0) {
    while (pgr3crt::R8(base, p) != 0) ++p;
    ctx.r3.u32 = p;
    return true;
  }
  bool found = false;
  uint32_t last = 0;
  for (;; ++p) {
    const uint32_t b = pgr3crt::R8(base, p);
    if (int32_t(b) == c) {
      found = true;
      last = p;
    } else if (b == 0) {
      break;
    }
  }
  if (found)
    ctx.r3.u32 = last;  // mr r3,r9 copies the whole register; r9's upper half is r3's own
  else
    ctx.r3.s64 = 0;
  return true;
}
}  // namespace n_82435070

// sub_8256D5A8 - wcsncmp: r3, r4 = 16-bit strings, r5 = n (0 gives 0). r3 = a[i] - b[i] (guest-order characters,
// 64-bit difference) at the first position with a[i] == 0 or a difference, else at the n-th. Reads only.
// Ported by tools/port_natives.py from PGR4 native 8247E650 (same instructions, addresses remapped).
namespace n_8256D5A8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kWcsncmp)) [[unlikely]] return false;
  const uint32_t n = ctx.r5.u32, a = ctx.r3.u32, b = ctx.r4.u32;
  if (n == 0) {
    ctx.r3.s64 = 0;
    return true;
  }
  uint32_t i = 0;
  for (uint32_t m = n - 1u; m != 0; --m, ++i) {
    const uint32_t ca = pgr3crt::R16(base, a + 2u * i);
    if (ca == 0 || ca != pgr3crt::R16(base, b + 2u * i)) break;
  }
  ctx.r3.u64 = uint64_t(pgr3crt::R16(base, a + 2u * i)) - uint64_t(pgr3crt::R16(base, b + 2u * i));
  return true;
}
}  // namespace n_8256D5A8

// sub_8243AD00 - round to nearest integer (ties to even) by the 2^52 trick: f4 = 0.0, f5 = 2^52 (both read-only
// constants of the image, 0x82001F40 and 0x82001F48), flush mode off; x == 0 or |x| not below 2^52 (NaN included):
// unchanged; else f6 = |x| and f1 = (x + 2^52) - 2^52 (x > 0) or (x - 2^52) + 2^52 (x < 0), f4 the intermediate.
// Ported by tools/port_natives.py from PGR4 native 82486E80 (same instructions, addresses remapped).
namespace n_8243AD00 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kRint)) [[unlikely]] return false;
  const double c = pgr3crt::D(0x4330000000000000ull);
  const double x = ctx.f1.f64;
  ctx.fpscr.disableFlushMode();
  ctx.f4.u64 = 0;
  ctx.f5.f64 = c;
  PPCCRRegister cr0{};
  cr0.compare(x, 0.0);  // the original's own compare (the host's status flags stay the same)
  if (cr0.eq) return true;
  const double f6 = pgr3crt::D(pgr3crt::B(x) & ~pgr3crt::kSign);
  ctx.f6.f64 = f6;
  cr0.compare(f6, c);
  if (!cr0.lt) return true;
  volatile double mid;  // the two steps stay two steps (no (x + c) - c folding)
  cr0.compare(x, 0.0);
  if (cr0.lt) {
    mid = x - c;
    ctx.f4.f64 = mid;
    ctx.f1.f64 = mid + c;
  } else {
    mid = x + c;
    ctx.f4.f64 = mid;
    ctx.f1.f64 = mid - c;
  }
  return true;
}
}  // namespace n_8243AD00

// sub_8243E6A0 - r3 = (the double at *r3 >= 0.0) as 1 / 0 (a NaN gives 0); f13 = that double. Reads only.
// Ported by tools/port_natives.py from PGR4 native 82482778 (same instructions, addresses remapped).
namespace n_8243E6A0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kFloatBits)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32;
  const uint64_t hi = pgr3crt::R32(base, a), lo = pgr3crt::R32(base, a + 4u);
  const double x = pgr3crt::D((hi << 32) | lo);
  ctx.f13.f64 = x;
  PPCCRRegister cr6{};
  rex::ppc::CompareAnyMode(cr6, x, 0.0);  // the original's own compare (denormals exact in either flush mode)
  ctx.r3.s64 = (!cr6.lt && !cr6.so) ? 1 : 0;
  return true;
}
}  // namespace n_8243E6A0
}  // namespace banjo::hand