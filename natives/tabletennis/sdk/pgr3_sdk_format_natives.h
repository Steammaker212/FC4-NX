// Beautiful Katamari: SDK library natives ported from Project Gotham Racing 4 (pgr3_sdk_format_natives.h) by tools/port_natives.py.
// Written by that tool: do not edit. Only the natives whose function is the same instruction sequence in both
// games are here, with every guest address replaced by Katamari's; helpers come along when all their addresses map.
#pragma once

#include <cstdint>
#include <cstring>

#include <rex/ppc/context.h>
#include <rex/ppc/diet_ops.h>

#include "cpu/banjo_hot_common.h"

#ifndef SDKFMT_ON
#define SDKFMT_ON(k) true
#endif

namespace banjo::hand {
namespace sdkfmt {

enum FmtKey : uint32_t { kOutput, kOutputS, kSprintf, kSnprintf, kVsnprintf, kVsprintf, kSprintfS, kStrtoxl, kLd12, kMtOld12, kStrgtold12, kFltin2, kAtof, kStrtod,
                         kWOutput, kWOutputS, kSwprintfS, kVswprintfS, kSnwprintf, kVswprintf, kVsprintfS, kWcstoxl };

constexpr uint32_t kMaxOut = 4096;    // the longest output a native stages (longer: declined)

// _output's lookup tables (state machine), 0x8218.... and (secure) 0x8218.... in the image: high nibble = next state,
// low nibble = character class; class of a character = table[c - 32] & 15 (32 <= c <= 120, else 0); next state =
// table[class * stride + state] (stride 8, the secure one 9 with state 8 = bad format).
alignas(8) constexpr uint8_t kTab[96] = {
    0x06, 0x00, 0x00, 0x06, 0x00, 0x01, 0x00, 0x00, 0x10, 0x00, 0x03, 0x06, 0x00, 0x06, 0x02, 0x10, 0x04, 0x45, 0x45, 0x45,
    0x05, 0x05, 0x05, 0x05, 0x05, 0x35, 0x30, 0x00, 0x50, 0x00, 0x00, 0x00, 0x00, 0x28, 0x20, 0x38, 0x50, 0x58, 0x07, 0x08,
    0x00, 0x37, 0x30, 0x30, 0x57, 0x50, 0x07, 0x00, 0x00, 0x20, 0x20, 0x08, 0x00, 0x00, 0x00, 0x00, 0x08, 0x60, 0x68, 0x60,
    0x60, 0x60, 0x60, 0x00, 0x00, 0x78, 0x70, 0x78, 0x78, 0x78, 0x78, 0x08, 0x07, 0x08, 0x00, 0x00, 0x07, 0x00, 0x08, 0x08,
    0x08, 0x00, 0x00, 0x08, 0x00, 0x08, 0x00, 0x07, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
alignas(8) constexpr uint8_t kTabS[96] = {
    0x06, 0x80, 0x80, 0x86, 0x80, 0x81, 0x80, 0x00, 0x00, 0x10, 0x03, 0x86, 0x80, 0x86, 0x82, 0x80, 0x14, 0x05, 0x05, 0x45,
    0x45, 0x45, 0x85, 0x85, 0x85, 0x05, 0x00, 0x00, 0x30, 0x30, 0x80, 0x50, 0x80, 0x88, 0x00, 0x08, 0x00, 0x28, 0x27, 0x38,
    0x50, 0x57, 0x80, 0x00, 0x07, 0x00, 0x37, 0x30, 0x30, 0x50, 0x50, 0x88, 0x00, 0x00, 0x00, 0x20, 0x28, 0x80, 0x88, 0x80,
    0x80, 0x00, 0x00, 0x00, 0x60, 0x68, 0x60, 0x68, 0x68, 0x68, 0x08, 0x08, 0x07, 0x78, 0x70, 0x70, 0x77, 0x70, 0x70, 0x08,
    0x08, 0x00, 0x00, 0x08, 0x00, 0x08, 0x00, 0x07, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

// ---- guest memory (big-endian) --------------------------------------------------------------------------------------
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
[[gnu::always_inline]] inline bool Overlap(uint64_t a, uint64_t an, uint64_t b, uint64_t bn) {
  return a < b + bn && b < a + an;
}

struct Out {
  uint8_t b[kMaxOut];
  uint32_t n = 0;
  bool bad = false;
  [[gnu::always_inline]] void Put(uint8_t c) {
    if (n >= kMaxOut) { bad = true; return; }
    b[n++] = c;
  }
  void Fill(uint8_t c, int32_t k) {
    if (k > int32_t(kMaxOut)) { bad = true; return; }
    while (k-- > 0) Put(c);
  }
};
}  // namespace sdkfmt

// ---------------------------------------------------------------------------------------------------------------------
// Decimal string to 12-byte long double: __mtold12 (sub_824403D0) and __strgtold12 (sub_8243AE30), then _fltin2
// (sub_8243AD48), atof (sub_82436C50) and strtod (sub_8247....) on top of them with __ld12tod above.

namespace sdkfmt {
inline void Sth(uint8_t* b, uint32_t o, uint32_t v) { b[o] = uint8_t(v >> 8); b[o + 1] = uint8_t(v); }
inline void Stw(uint8_t* b, uint32_t o, uint32_t v) {
  b[o] = uint8_t(v >> 24); b[o + 1] = uint8_t(v >> 16); b[o + 2] = uint8_t(v >> 8); b[o + 3] = uint8_t(v);
}

// sub_824403D0 (__mtold12): the `count` digit values (one byte each, 0..9; the strgtold12 rounding makes one of them 10) in dig[] become the integer 10-ary N, normalised
// into the 12-byte long double at out[0..11]: halfword exponent (starts at 0x404E, minus the shifts), the 80 mantissa bits
// (top bit set), as the original builds them in its three words (the exponent halfword over the top of the first word).
// false: the original would not return (N == 0) or a digit byte is 128 or more.
inline bool MtOld12(const uint8_t* dig, int32_t count, uint8_t out[12]) {
  uint32_t A = 0, B = 0, C = 0;
  uint32_t exp = 16462;
  for (int32_t i = 0; i < count; ++i) {
    const uint32_t d = dig[i];
    if (d > 127) return false;  // (a byte the original sign-extends)
    // N = N * 10 + d on the three words (the original: ((N << 1) << 1) + N, << 1, + d, with carry tests)
    uint64_t c = uint64_t(C) * 10u + d;
    uint64_t b = uint64_t(B) * 10u + (c >> 32);
    uint64_t a = uint64_t(A) * 10u + (b >> 32);
    if (a >> 32) return false;  // more than 96 bits: not reachable with 25 digits
    C = uint32_t(c);
    B = uint32_t(b);
    A = uint32_t(a);
  }
  if ((A | B | C) == 0) return false;
  while (A == 0) {  // 16 bits at a time
    A = B >> 16;
    B = (B << 16) | (C >> 16);
    C = C << 16;
    exp = (exp - 16) & 0xFFFFu;
  }
  while (!(A & 0x8000u)) {
    A = (A << 1) | (B >> 31);
    B = (B << 1) | (C >> 31);
    C = C << 1;
    exp = (exp - 1) & 0xFFFFu;
  }
  Stw(out, 0, A);
  Stw(out, 4, B);
  Stw(out, 8, C);
  Sth(out, 0, exp);
  return true;
}
}  // namespace sdkfmt

// sub_824403D0 - __mtold12(digits, count, out): r3 = the digit values (bytes 0..9), r4 = how many (1..28), r5 = the 12 bytes
// to fill (the normalised long double). Declined: a digit byte of 128 or more, count 0 or above 28, an all-zero number (the original
// never returns), the output overlapping the digits. No register of the original is meant to survive (no exact=).
// Ported by tools/port_natives.py from PGR4 native 8248FC88 (same instructions, addresses remapped).
namespace n_824403D0 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!SDKFMT_ON(sdkfmt::kMtOld12)) [[unlikely]] return false;
  const uint32_t dig = ctx.r3.u32, count = ctx.r4.u32, out = ctx.r5.u32;
  if (count == 0 || count > 28 || !sdkfmt::Straight(out, 12) || !sdkfmt::Straight(dig, count)) return false;
  if (sdkfmt::Overlap(dig, count, out, 12)) return false;
  uint8_t d[28], o[12];
  for (uint32_t i = 0; i < count; ++i) d[i] = uint8_t(sdkfmt::R8(base, dig + i));
  if (!sdkfmt::MtOld12(d, int32_t(count), o)) return false;
  if (!s.Note(out, 12)) [[unlikely]] return true;
  std::memcpy(::banjo::hot::Raw(base, out), o, 12);
  ::banjo::hot::Card(base, out, 12);
  return true;
}
}  // namespace n_824403D0
}  // namespace banjo::hand