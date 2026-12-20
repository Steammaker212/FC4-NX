// Project Gotham Racing 4 (XDK 2.0.6132, title 4D5307F9) - hand-written natives of the statically linked C runtime
// (strings, wide strings, ctype, small float helpers, integer conversions).
//
// Form: banjo_hand_natives.h's (namespace banjo::hand::n_<ADDR>, template <class S> bool Native(PPCContext&, uint8_t*,
// S&)); false declines (nothing written) and the recompiled copy runs. Every native was written from this tree's
// processed generated code (app/generated/renut_recomp.*.cpp) of the function, instruction by instruction, and ran
// against that code in test/ (the recompiled originals copied verbatim and compiled for the PC, both run on random and
// edge-case calls with the game image loaded at 0x82000000, every register and guest byte compared). notes.md has the
// identity, evidence, writes and registers of each.
//
// How to put it in (natives/README.md, "Put one in"): the block below can be included after banjo_hand_natives.h or its
// namespaces copied to the end of that file. It depends only on cpu/banjo_hot_common.h (Raw, Card, PhysOff). The kill
// switch PGR4_CRT_ON(key) defaults to "on"; the integrator may define it before the include, e.g.
//     #define PGR4_CRT_ON(k) ::banjo::hand::pgr4::KOn(<the key of the same name>)
// and add one key per CrtKey. No native calls s.Hand.
//
// Conventions shared by all of them (the originals' own):
//   * every address is the 32-bit part of its register; loops step in 32-bit address arithmetic (the lbz / lhz of the
//     originals), results that the original builds with 64-bit addi / mr keep their 64-bit form;
//   * what the originals leave in r4-r10 / cr / ctr as scratch is not reproduced unless hand_lines.txt lists the register
//     in exact=;
//   * guest stores are noted (s.Note) before they happen and their card marked, as the memcpy native does; the stack
//     words the helpers store are noted too.
#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include <rex/ppc/context.h>
#include <rex/ppc/diet_ops.h>

#include "cpu/banjo_hot_common.h"

#ifndef PGR4_CRT_ON
#define PGR4_CRT_ON(k) true
#endif

namespace banjo::hand {
namespace pgr4crt {

enum CrtKey : uint32_t {
  kStrchr, kStrrchr, kStrncmp, kStrncpy, kWcsncpy, kStrncat, kWcslen, kStrnicmp, kStricmp, kCaseMap,
  kMemchr, kWcscmp, kWcsstr, kStrspn, kStrcspn, kWcscpy, kStrlen, kMbtowc, kStrstr, kStrnlen, kStrpbrk, kStrcmp, kMemcmp,
  kWcschr, kWcscspn, kWcsnlen, kFloorCeil, kCtlMap, kWctype, kWcaseMap, kLwr, kWdigit,
  kCtype, kFloatBits, kU64ToDouble, kRint, kFrexpLdexp, kStatus, kFrexp, kFpClass, kXtoa, kFpCtl, kMisc, kSecure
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

}  // namespace pgr4crt

// ---------------------------------------------------------------------------------------------------------------------
// Strings (byte).

// sub_828DAF50 - strchr: r3 = string, r4 = character (compared as a 32-bit int with the zero-extended byte).
// r4 == 0 gives the terminator's address; a byte equal to r4 returns its address; the terminator (r4 != 0) returns 0.
// r3 = the address in its low half (the original's lbz-update writes the u32 only: the upper half stays), or 0 (li).
// r6 = the last byte loaded. Reads only.
namespace n_828DAF50 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kStrchr)) [[unlikely]] return false;
  uint32_t p = ctx.r3.u32;
  const int32_t c = ctx.r4.s32;
  if (c == 0) {
    uint32_t b;
    while ((b = pgr4crt::R8(base, p)) != 0) ++p;
    ctx.r3.u32 = p;
    ctx.r6.u64 = 0;
    return true;
  }
  for (;;) {
    const uint32_t b = pgr4crt::R8(base, p);
    if (b == 0) {
      ctx.r3.s64 = 0;
      ctx.r6.u64 = 0;
      return true;
    }
    if (int32_t(b) == c) {
      ctx.r3.u32 = p;
      ctx.r6.u64 = b;
      return true;
    }
    ++p;
  }
}
}  // namespace n_828DAF50

// sub_828DB010 - strrchr: the LAST occurrence (the original keeps overwriting r3 while the byte matches and goes on to
// the terminator). r4 == 0: the terminator's address. Not found: r3 = 0. Reads only.
namespace n_828DB010 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kStrrchr)) [[unlikely]] return false;
  uint32_t p = ctx.r3.u32;
  const int32_t c = ctx.r4.s32;
  if (c == 0) {
    while (pgr4crt::R8(base, p) != 0) ++p;
    ctx.r3.u32 = p;
    return true;
  }
  bool found = false;
  uint32_t last = 0;
  for (;; ++p) {
    const uint32_t b = pgr4crt::R8(base, p);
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
}  // namespace n_828DB010

// sub_828DAF00 - strncmp: r3, r4 = strings, r5 = n (as a signed 32-bit int: n <= 0 gives 0). r3 = a[i] - b[i]
// (zero-extended bytes, 64-bit difference) of the last pair looked at: the first with a difference, a[i] == 0, or the
// n-th. Reads only.
namespace n_828DAF00 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kStrncmp)) [[unlikely]] return false;
  if (ctx.r5.s32 <= 0) {
    ctx.r3.s64 = 0;
    return true;
  }
  const uint32_t n = ctx.r5.u32, a = ctx.r3.u32, b = ctx.r4.u32;
  for (uint32_t i = 0;; ++i) {
    const int64_t ca = pgr4crt::R8(base, a + i), cb = pgr4crt::R8(base, b + i), d = ca - cb;
    if (i + 1u == n || ca == 0 || d != 0) {
      ctx.r3.s64 = d;
      return true;
    }
  }
}
}  // namespace n_828DAF00

// sub_828D8D40 - strncpy: r3 = dst, r4 = src, r5 = n. n bytes at dst: the source up to and including its terminator (at
// most n), then zero padding. r3 is not written (the original keeps it). Declined: anything in r5's upper half, source
// bytes that overlap the destination (the original reads while it writes) unless dst == src, ranges that wrap 4 GB or
// straddle the PC's physical split.
namespace n_828D8D40 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kStrncpy)) [[unlikely]] return false;
  if (ctx.r5.u64 >> 32) [[unlikely]] return false;
  const uint32_t n = ctx.r5.u32, dst = ctx.r3.u32, src = ctx.r4.u32;
  if (n == 0) return true;
  uint32_t k = 0;  // source bytes read (the terminator included)
  while (k < n) {
    const uint32_t c = pgr4crt::R8(base, src + k);
    ++k;
    if (c == 0) break;
  }
  if (!pgr4crt::Straight(dst, n) || !pgr4crt::Straight(src, k)) [[unlikely]] return false;
  if (dst != src && pgr4crt::Overlap(src, k, dst, n)) [[unlikely]] return false;
  if (!s.Note(dst, n)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, n);
  uint8_t* d = ::banjo::hot::Raw(base, dst);
  if (dst != src) std::memcpy(d, ::banjo::hot::Raw(base, src), k);
  if (k < n) std::memset(d + k, 0, n - k);
  return true;
}
}  // namespace n_828D8D40

// sub_828E47F0 - wcsncpy: the same with 16-bit characters (n characters = 2 n bytes, copied as they lie).
namespace n_828E47F0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kWcsncpy)) [[unlikely]] return false;
  if (ctx.r5.u64 >> 32) [[unlikely]] return false;
  const uint32_t n = ctx.r5.u32, dst = ctx.r3.u32, src = ctx.r4.u32;
  if (n == 0) return true;
  if (n > 0x7FFFFFFFu) [[unlikely]] return false;
  uint32_t k = 0;  // characters read (the terminator included)
  while (k < n) {
    const uint32_t c = pgr4crt::R16(base, src + 2u * k);
    ++k;
    if (c == 0) break;
  }
  const uint32_t nb = n * 2u, kb = k * 2u;
  if (!pgr4crt::Straight(dst, nb) || !pgr4crt::Straight(src, kb)) [[unlikely]] return false;
  if (dst != src && pgr4crt::Overlap(src, kb, dst, nb)) [[unlikely]] return false;
  if (!s.Note(dst, nb)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, nb);
  uint8_t* d = ::banjo::hot::Raw(base, dst);
  if (dst != src) std::memcpy(d, ::banjo::hot::Raw(base, src), kb);
  if (k < n) std::memset(d + kb, 0, nb - kb);
  return true;
}
}  // namespace n_828E47F0

// sub_828E0C88 - strncat: r3 = dst string, r4 = src, r5 = n. Appends t = min(n, strlen(src)) bytes at the destination's
// terminator and then a terminator (t + 1 bytes written in all). r3 is not written. Declined: the bytes written
// overlapping the bytes read from the source, ranges that wrap 4 GB or straddle the PC's physical split.
namespace n_828E0C88 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kStrncat)) [[unlikely]] return false;
  const uint32_t n = ctx.r5.u32, dst = ctx.r3.u32, src = ctx.r4.u32;
  uint32_t e = dst;
  while (pgr4crt::R8(base, e) != 0) ++e;
  uint32_t t = 0;
  while (t < n && pgr4crt::R8(base, src + t) != 0) ++t;
  const uint32_t w = t + 1u;  // bytes written; also an upper bound of the bytes read from the source (t + 1)
  if (t == 0xFFFFFFFFu) [[unlikely]] return false;
  if (!pgr4crt::Straight(e, w) || !pgr4crt::Straight(src, w)) [[unlikely]] return false;
  if (pgr4crt::Overlap(src, w, e, w)) [[unlikely]] return false;
  if (!s.Note(e, w)) [[unlikely]] return true;
  ::banjo::hot::Card(base, e, w);
  uint8_t* d = ::banjo::hot::Raw(base, e);
  if (t) std::memcpy(d, ::banjo::hot::Raw(base, src), t);
  d[t] = 0;
  return true;
}
}  // namespace n_828E0C88

// sub_828E17E8 - _strnicmp: r3, r4 = strings, r5 = n (its 32-bit part; 0 gives 0). Both bytes are lower-cased
// ('A'..'Z' + 32), n counts down; the loop ends at n == 0, a[i] == 0 (after lowering) or a difference; r3 = the lowered
// a - the lowered b as the 64-bit difference.
namespace n_828E17E8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kStrnicmp)) [[unlikely]] return false;
  uint32_t n = ctx.r5.u32, a = ctx.r3.u32, b = ctx.r4.u32;
  if (n == 0) {
    ctx.r3.s64 = 0;
    return true;
  }
  for (;;) {
    uint64_t c1 = pgr4crt::R8(base, a++), c2 = pgr4crt::R8(base, b++);
    if (uint32_t(c1 - 65u) <= 25u) c1 += 32;
    if (uint32_t(c2 - 65u) <= 25u) c2 += 32;
    if (--n == 0 || c1 == 0 || c1 != c2) {
      ctx.r3.u64 = c1 - c2;
      return true;
    }
  }
}
}  // namespace n_828E17E8

// sub_828DB550 - _stricmp: r3 = a - b of the zero-extended bytes at the first position; b == 0 returns that (NOT
// lower-cased); equal bytes go on; otherwise both are lowered ('A'..'Z' | 32) and their difference returned when it is
// not 0.
namespace n_828DB550 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kStricmp)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32, b = ctx.r4.u32;
  for (uint32_t i = 0;; ++i) {
    uint64_t cb = pgr4crt::R8(base, b + i), ca = pgr4crt::R8(base, a + i);
    uint64_t d = ca - cb;
    if (cb == 0) {
      ctx.r3.u64 = d;
      return true;
    }
    if (d == 0) continue;
    if (cb >= 65 && cb <= 90) cb |= 32;
    if (ca >= 65 && ca <= 90) ca |= 32;
    d = ca - cb;
    if (d != 0) {
      ctx.r3.u64 = d;
      return true;
    }
  }
}
}  // namespace n_828DB550

// sub_828DCCC8 - tolower: 'A'..'Z' (the unsigned 32-bit test of r3 - 65) gets r3 + 32 (64-bit addi); anything else
// returns r3 as it came. sub_828E0CD8 - toupper: 'a'..'z' gets r3 - 32.
namespace n_828DCCC8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kCaseMap)) [[unlikely]] return false;
  if (uint32_t(ctx.r3.u64 - 65u) <= 25u) ctx.r3.s64 = ctx.r3.s64 + 32;
  return true;
}
}  // namespace n_828DCCC8
namespace n_828E0CD8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kCaseMap)) [[unlikely]] return false;
  if (uint32_t(ctx.r3.u64 - 97u) <= 25u) ctx.r3.s64 = ctx.r3.s64 - 32;
  return true;
}
}  // namespace n_828E0CD8

// sub_828DAB10 - memchr(r3 = buffer, r4 = character, r5 = count): the count as a signed 32-bit int (0 gives 0); the
// bytes compare as zero-extended values with r4 as a signed 32-bit int (a character above 255 or negative never
// matches); a match returns its address (the low half; the upper half of r3 stays), none returns 0. The count is
// consumed modulo 2^32 (the original's ctr tests its low word): counts above 0x7FFFFFFF are declined. r5 = count - 1
// (64-bit) after the first compare and r6 = the last byte read are reproduced. Reads only.
namespace n_828DAB10 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kMemchr)) [[unlikely]] return false;
  const uint32_t n = ctx.r5.u32;
  if (n == 0) {
    ctx.r3.s64 = 0;
    return true;
  }
  if (n > 0x7FFFFFFFu) [[unlikely]] return false;
  const int32_t c = ctx.r4.s32;
  const uint32_t p0 = ctx.r3.u32;
  uint32_t b = 0;
  uint32_t i = 0;
  bool hit = false;
  for (; i < n; ++i) {
    b = pgr4crt::R8(base, p0 + i);
    if (int32_t(b) == c) {
      hit = true;
      break;
    }
  }
  ctx.r5.s64 = ctx.r5.s64 - 1;
  ctx.r6.u64 = b;
  if (hit) {
    ctx.r3.u32 = p0 + i;
  } else {
    ctx.r3.s64 = 0;
  }
  return true;
}
}  // namespace n_828DAB10

// sub_828E25B0 - strlen: r3 = the byte count before the first 0 (the original reads aligned words and finds the zero
// byte with the 0x7F7F7F7F trick; exact per byte). Reads only; the bytes it reads are within the words of the bytes
// this reads. r8 (scratch) is not reproduced.
namespace n_828E25B0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kStrlen)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32;
  uint32_t len = 0;
  while (pgr4crt::R8(base, a + len) != 0) ++len;
  ctx.r3.u64 = len;
  return true;
}
}  // namespace n_828E25B0

// sub_828E4850 - wcsstr(r3 = haystack, r4 = needle), 16-bit characters: an empty needle returns r3 unchanged; an empty
// haystack 0; otherwise the first position (before the haystack's terminator) where the whole needle matches, as
// r3 + 2 * offset in 64 bits, else 0. Reads only. r8, r9, r10 (scratch) are not reproduced.
namespace n_828E4850 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kWcsstr)) [[unlikely]] return false;
  const uint32_t nd = ctx.r4.u32, hs = ctx.r3.u32;
  if (pgr4crt::R16(base, nd) == 0) return true;
  for (uint32_t off = 0;; ++off) {
    if (pgr4crt::R16(base, hs + 2u * off) == 0) {
      ctx.r3.s64 = 0;
      return true;
    }
    for (uint32_t i = 0;; ++i) {
      const uint32_t n = pgr4crt::R16(base, nd + 2u * i);
      if (n == 0) {
        ctx.r3.u64 += 2ull * off;
        return true;
      }
      if (pgr4crt::R16(base, hs + 2u * (off + i)) != n) break;
    }
  }
}
}  // namespace n_828E4850

// sub_828DAD98 - wcscmp(r3, r4): the sign of the first difference of the 16-bit characters (-1, 0, 1 as the full 64-bit
// register); the scan ends at the first difference or when b's character is 0. Reads only. r4, r10 (scratch) not
// reproduced.
namespace n_828DAD98 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kWcscmp)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32, b = ctx.r4.u32;
  for (uint32_t i = 0;; ++i) {
    const int32_t ca = int32_t(pgr4crt::R16(base, a + 2u * i)), cb = int32_t(pgr4crt::R16(base, b + 2u * i));
    const int32_t d = ca - cb;
    if (d != 0) {
      ctx.r3.s64 = d < 0 ? -1 : 1;
      return true;
    }
    if (cb == 0) {
      ctx.r3.u64 = 0;
      return true;
    }
  }
}
}  // namespace n_828DAD98

// sub_828DBA58 - strcspn(r3 = string, r4 = set) and sub_828E4460 - strspn: the original builds a 256-bit set in the 32
// bytes below r1 (zeroed, then one bit per character of r4, the terminator's bit added in strcspn only) and walks r3;
// r3 = the index of the first character in the set (strcspn; the terminator is in the set) or not in it (strspn). The
// 32 guest bytes at r1 - 32 (the final set) are stored and noted. Declined: the set string or the walked string
// overlapping the stack bytes (the original reads while it writes them). r6-r10, r11 (scratch) are not reproduced.
namespace pgr4crt {
template <bool Cspn>
[[gnu::always_inline]] inline bool SpanSet(PPCContext& __restrict ctx, uint8_t* base, auto& s) {
  const uint32_t sp = ctx.r1.u32 - 32u, str = ctx.r3.u32, set = ctx.r4.u32;
  if (!Straight(sp, 32)) [[unlikely]] return false;
  uint8_t bits[32] = {};
  uint32_t nset = 0;
  for (;; ++nset) {
    const uint32_t c = R8(base, set + nset);
    if (c == 0) break;
    bits[c >> 3] |= uint8_t(1u << (c & 7));
  }
  if (Cspn) bits[0] |= 1;
  uint32_t i = 0;
  for (;; ++i) {
    const uint32_t c = R8(base, str + i);
    const bool in = (bits[c >> 3] & (1u << (c & 7))) != 0;
    if (Cspn ? in : !in) break;
  }
  // the walked bytes (i + 1) and the set string (nset + 1) must not be the stack words (the original reads them after
  // and while writing)
  if (Overlap(str, uint64_t(i) + 1u, sp, 32) || Overlap(set, uint64_t(nset) + 1u, sp, 32)) [[unlikely]] return false;
  if (!s.Note(sp, 32)) [[unlikely]] return true;
  if (nset != 0) ::banjo::hot::Card(base, sp, 32);  // the zero fill and the terminator bit are stack stores (no card); the set's characters' bit stores are carded
  std::memcpy(::banjo::hot::Raw(base, sp), bits, 32);
  ctx.r3.u64 = i;
  return true;
}
}  // namespace pgr4crt
namespace n_828DBA58 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kStrcspn)) [[unlikely]] return false;
  return pgr4crt::SpanSet<true>(ctx, base, s);
}
}  // namespace n_828DBA58
namespace n_828E4460 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kStrspn)) [[unlikely]] return false;
  return pgr4crt::SpanSet<false>(ctx, base, s);
}
}  // namespace n_828E4460

// ---------------------------------------------------------------------------------------------------------------------
// Strings (wide) and the ctype table.

// sub_828DBF18 - wcslen: r3 = the number of 16-bit characters before the first 0 (the original's byte difference
// 2 (len + 1), shifted right by one as a signed 32-bit value, minus 1). r10 = the last character read (0).
namespace n_828DBF18 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kWcslen)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32;
  uint32_t len = 0;
  while (pgr4crt::R16(base, a + 2u * len) != 0) {
    ++len;
    if (len > 0x3FFFFFF0u) [[unlikely]] return false;
  }
  const uint64_t diff = 2ull * (uint64_t(len) + 1u);
  ctx.r3.s64 = int64_t(int32_t(uint32_t(diff)) >> 1) - 1;
  ctx.r10.u64 = 0;
  return true;
}
}  // namespace n_828DBF18

// sub_828DBF40 - wcscpy(r3 = dst, r4 = src): the characters up to and including the terminator are copied one by one
// (r3 is not written). r10 = the last character loaded (0), r4 as the original leaves it is not reproduced. Declined: the
// written range overlapping the range read (the original reads while it writes), ranges that wrap 4 GB or straddle the
// PC's physical split.
namespace n_828DBF40 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kWcscpy)) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, src = ctx.r4.u32;
  uint32_t k = 0;  // characters including the terminator
  for (;;) {
    ++k;
    if (pgr4crt::R16(base, src + 2u * (k - 1u)) == 0) break;
    if (k > 0x3FFFFFF0u) [[unlikely]] return false;
  }
  const uint32_t kb = 2u * k;
  if (!pgr4crt::Straight(dst, kb) || !pgr4crt::Straight(src, kb)) [[unlikely]] return false;
  if (dst != src && pgr4crt::Overlap(src, kb, dst, kb)) [[unlikely]] return false;
  if (!s.Note(dst, kb)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, kb);
  if (dst != src) std::memcpy(::banjo::hot::Raw(base, dst), ::banjo::hot::Raw(base, src), kb);
  ctx.r10.u64 = 0;
  return true;
}
}  // namespace n_828DBF40

// The ctype table lookups (MSVC's flags: 1 upper, 2 lower, 4 digit, 8 space, 0x80 hex, 0x100 alpha): the table is the
// pointer at 0x82A7F1B0 (0x82A7F0E8 + 200), indexed by the 32-bit r3 shifted left once; r3 = the halfword & mask; r10 =
// the shifted index.
//   828E1C18 mask 0x4 (isdigit)  828E1C38 mask 0x80 (isxdigit)  828E1C58 mask 0x8 (isspace)
namespace pgr4crt {
template <uint32_t Mask>
[[gnu::always_inline]] inline bool Ctype(PPCContext& __restrict ctx, uint8_t* base) {
  const uint32_t tbl = R32(base, 0x82A7F0E8u + 200u);
  const uint32_t idx = ctx.r3.u32 << 1;
  ctx.r10.u64 = idx;
  ctx.r3.u64 = R16(base, idx + tbl) & Mask;
  return true;
}
}  // namespace pgr4crt
#define PGR4_CRT_CTYPE_NATIVE(ADDR, MASK)                                                                                 \
  namespace n_##ADDR {                                                                                                   \
  template <class S>                                                                                                      \
  [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {          \
    if (!PGR4_CRT_ON(pgr4crt::kCtype)) [[unlikely]] return false;                                                         \
    return pgr4crt::Ctype<MASK>(ctx, base);                                                                               \
  }                                                                                                                       \
  }
PGR4_CRT_CTYPE_NATIVE(828E1C18, 0x4u)
PGR4_CRT_CTYPE_NATIVE(828E1C38, 0x80u)
PGR4_CRT_CTYPE_NATIVE(828E1C58, 0x8u)
#undef PGR4_CRT_CTYPE_NATIVE

// sub_828E9B98 - _chvalidator(c, mask): c + 1 above 256 (unsigned) gives 0; else the locale's ctype table (the pointer at
// [[0x82A7F1C8] + 200]) halfword at c << 1, and r4 (r10 = c << 1). sub_828E3320 - the lead-byte test: the same table at
// (c << 1) & 0x1FE, & 0x8000 (r10 = that index; the original sign-extends the mask: r3 = (halfword & 0xFFFF8000) as a
// u32).
namespace n_828E9B98 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kCtype)) [[unlikely]] return false;
  if (uint32_t(ctx.r3.u64 + 1u) > 256u) {
    ctx.r3.s64 = 0;
    return true;
  }
  const uint32_t t1 = pgr4crt::R32(base, 0x82A7F1C8u), t2 = pgr4crt::R32(base, t1 + 200u);
  const uint32_t idx = ctx.r3.u32 << 1;
  ctx.r10.u64 = idx;
  ctx.r3.u64 = uint64_t(pgr4crt::R16(base, t2 + idx)) & ctx.r4.u64;
  return true;
}
}  // namespace n_828E9B98
namespace n_828E3320 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kCtype)) [[unlikely]] return false;
  const uint32_t t1 = pgr4crt::R32(base, 0x82A7F1C8u), t2 = pgr4crt::R32(base, t1 + 200u);
  const uint32_t idx = (ctx.r3.u32 << 1) & 0x1FEu;
  ctx.r10.u64 = idx;
  ctx.r3.u64 = pgr4crt::R16(base, idx + t2) & 0xFFFF8000u;
  return true;
}
}  // namespace n_828E3320

// sub_828F4E30 - the "C" locale's mbtowc(r3 = wchar_t* out (may be 0), r4 = char* (0 gives 0), r5 = byte count (0 gives
// 0)): a 0 byte stores a 0 character (if r3 != 0) and returns 0; any other byte stores it zero-extended as a 16-bit
// character (if r3 != 0) and returns 1. One halfword stored, noted and carded.
namespace n_828F4E30 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kMbtowc)) [[unlikely]] return false;
  if (ctx.r4.u32 == 0 || ctx.r5.u32 == 0) {
    ctx.r3.s64 = 0;
    return true;
  }
  const uint32_t b = pgr4crt::R8(base, ctx.r4.u32);
  const uint32_t dst = ctx.r3.u32;
  if (dst != 0) {
    if (!pgr4crt::Straight(dst, 2)) [[unlikely]] return false;
    if (!s.Note(dst, 2)) [[unlikely]] return true;
    ::banjo::hot::Card(base, dst, 2);
    uint8_t* d = ::banjo::hot::Raw(base, dst);
    d[0] = 0;
    d[1] = uint8_t(b);
  }
  ctx.r3.s64 = b != 0 ? 1 : 0;
  return true;
}
}  // namespace n_828F4E30

// ---------------------------------------------------------------------------------------------------------------------
// Floating point helpers (their stack words are real guest stores).

// sub_828D8C40 - _copysign(f1, f2): stores f1 at r1 + 16, f2 at r1 + 24, and the result at r1 - 16 (the original first
// stores 0.0 there, then the low word and the high word: the final bytes are the result's). f1 = the bits of f1 with the
// sign of f2; r9 = f1's low word, r10 = the result's high word.
namespace n_828D8C40 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kFloatBits)) [[unlikely]] return false;
  const uint32_t a = ctx.r1.u32 + 16u, r = ctx.r1.u32 - 16u;
  if (!pgr4crt::Straight(a, 16) || !pgr4crt::Straight(r, 8)) [[unlikely]] return false;
  const uint64_t x = pgr4crt::B(ctx.f1.f64), y = pgr4crt::B(ctx.f2.f64);
  const uint64_t res = (x & ~pgr4crt::kSign) | (y & pgr4crt::kSign);
  if (!s.Note(a, 16) || !s.Note(r, 8)) [[unlikely]] return true;
  pgr4crt::W64(base, a, x);
  pgr4crt::W64(base, a + 8u, y);
  pgr4crt::W64(base, r, res);
  ctx.r9.u64 = uint32_t(x);
  ctx.r10.u64 = uint32_t(res >> 32);
  ctx.f1.u64 = res;
  return true;
}
}  // namespace n_828D8C40

// sub_828E1270 - unsigned 64-bit integer r3 to double by truncation (no rounding: the 53 leading bits): r5 = the count
// of leading zeros (64 for 0) or the biased exponent 1086 - that count, r3 = the double's bits, f1 = the double; the bits
// are stored at r1 - 8 (and read back). 0 gives +0.0.
namespace n_828E1270 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kU64ToDouble)) [[unlikely]] return false;
  const uint32_t slot = ctx.r1.u32 - 8u;
  if (!pgr4crt::Straight(slot, 8)) [[unlikely]] return false;
  const uint64_t x = ctx.r3.u64;
  uint64_t r3, r5;
  if (x == 0) {
    r5 = 64;
    r3 = 0;
  } else {
    const uint64_t lz = uint64_t(__builtin_clzll(x));
    r5 = 1086 - lz;
    const uint64_t sh = x << lz;
    r3 = (__builtin_rotateleft64(r5, 52) & 0x7FF0000000000000ull) |
         ((__builtin_rotateleft64(sh, 53) & 0xFFFFFFFFFFFFFull) & 0x800FFFFFFFFFFFFFull);
  }
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  pgr4crt::W64(base, slot, r3);
  ctx.r5.u64 = r5;
  ctx.r3.u64 = r3;
  ctx.f1.u64 = r3;
  return true;
}
}  // namespace n_828E1270

// sub_828E75C0 - round to nearest integer (ties to even) by the 2^52 trick: f4 = 0.0, f5 = 2^52 (both read-only
// constants of the image, 0x82263860 and 0x82263868), flush mode off; x == 0 or |x| not below 2^52 (NaN included):
// unchanged; else f6 = |x| and f1 = (x + 2^52) - 2^52 (x > 0) or (x - 2^52) + 2^52 (x < 0), f4 the intermediate.
namespace n_828E75C0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kRint)) [[unlikely]] return false;
  const double c = pgr4crt::D(0x4330000000000000ull);
  const double x = ctx.f1.f64;
  ctx.fpscr.disableFlushMode();
  ctx.f4.u64 = 0;
  ctx.f5.f64 = c;
  PPCCRRegister cr0{};
  cr0.compare(x, 0.0);  // the original's own compare (the host's status flags stay the same)
  if (cr0.eq) return true;
  const double f6 = pgr4crt::D(pgr4crt::B(x) & ~pgr4crt::kSign);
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
}  // namespace n_828E75C0

// The exponent helpers (stack words as stored by the original; hi = the top 16 bits of f1's bits):
//  828E5988 "set exponent": f1 = f1 with its top halfword replaced by (((r4 + 1022) << 4) | (hi & 0x800F)); stores f1 at
//    r1 + 16 and the result at r1 - 16; r10 = hi & 0x800F.
//  828E59B0 r3 = (int16)(((hi >> 4) & 0x7FF) - 1022) (frexp's exponent); stores f1 at r1 + 16.
//  828E59C8 "add to exponent": top halfword = ((((hi >> 4) & 0x7FF) + r4) << 4 | (hi & 0x800F)) & 0xFFFF; stores f1 at
//    r1 - 8, r1 + 16 and the result at r1 - 16 (r1 - 8 keeps f1); r10 = hi & 0x800F.
//  828E5A00 _fpclass-like: 1 +inf, 2 -inf, 3 quiet NaN, 4 signalling NaN, else 0; stores f1 at r1 + 16; r9 = the low
//    word, r10 = the high word.
namespace n_828E5988 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kFrexpLdexp)) [[unlikely]] return false;
  const uint32_t a = ctx.r1.u32 + 16u, r = ctx.r1.u32 - 16u;
  if (!pgr4crt::Straight(a, 8) || !pgr4crt::Straight(r, 8)) [[unlikely]] return false;
  const uint64_t x = pgr4crt::B(ctx.f1.f64);
  const uint32_t hi = uint32_t(x >> 48);
  const uint32_t nh = ((uint32_t(ctx.r4.u32 + 1022u) << 4) | (hi & 0x800Fu)) & 0xFFFFu;
  const uint64_t res = (uint64_t(nh) << 48) | (x & 0x0000FFFFFFFFFFFFull);
  if (!s.Note(a, 8) || !s.Note(r, 8)) [[unlikely]] return true;
  pgr4crt::W64(base, a, x);
  pgr4crt::W64(base, r, res);
  ctx.r10.u64 = hi & 0x800Fu;
  ctx.f1.u64 = res;
  return true;
}
}  // namespace n_828E5988
namespace n_828E59B0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kFrexpLdexp)) [[unlikely]] return false;
  const uint32_t a = ctx.r1.u32 + 16u;
  if (!pgr4crt::Straight(a, 8)) [[unlikely]] return false;
  const uint64_t x = pgr4crt::B(ctx.f1.f64);
  if (!s.Note(a, 8)) [[unlikely]] return true;
  pgr4crt::W64(base, a, x);
  ctx.r3.s64 = int16_t(int64_t((x >> 52) & 0x7FFu) - 1022);
  return true;
}
}  // namespace n_828E59B0
namespace n_828E59C8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kFrexpLdexp)) [[unlikely]] return false;
  const uint32_t a = ctx.r1.u32 + 16u, r = ctx.r1.u32 - 16u;
  if (!pgr4crt::Straight(a, 8) || !pgr4crt::Straight(r, 16)) [[unlikely]] return false;
  const uint64_t x = pgr4crt::B(ctx.f1.f64);
  const uint32_t hi = uint32_t(x >> 48);
  const uint32_t e = (hi >> 4) & 0x7FFu;
  const uint32_t nh = ((uint32_t(e + ctx.r4.u32) << 4) | (hi & 0x800Fu)) & 0xFFFFu;
  const uint64_t res = (uint64_t(nh) << 48) | (x & 0x0000FFFFFFFFFFFFull);
  if (!s.Note(a, 8) || !s.Note(r, 16)) [[unlikely]] return true;
  pgr4crt::W64(base, a, x);
  pgr4crt::W64(base, r, res);
  pgr4crt::W64(base, r + 8u, x);
  ctx.r10.u64 = hi & 0x800Fu;
  ctx.f1.u64 = res;
  return true;
}
}  // namespace n_828E59C8
namespace n_828E5A00 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kFpClass)) [[unlikely]] return false;
  const uint32_t a = ctx.r1.u32 + 16u;
  if (!pgr4crt::Straight(a, 8)) [[unlikely]] return false;
  const uint64_t x = pgr4crt::B(ctx.f1.f64);
  const uint32_t hi = uint32_t(x >> 32), lo = uint32_t(x);
  int64_t r;
  if (hi == 0x7FF00000u && lo == 0)
    r = 1;
  else if (hi == 0xFFF00000u && lo == 0)
    r = 2;
  else {
    const uint32_t k = (hi >> 16) & 0x7FF8u;
    if (k == 0x7FF8u)
      r = 3;
    else if (k == 0x7FF0u)
      r = ((hi & 0x7FFFFu) != 0 || lo != 0) ? 4 : 0;
    else
      r = 0;
  }
  if (!s.Note(a, 8)) [[unlikely]] return true;
  pgr4crt::W64(base, a, x);
  ctx.r9.u64 = lo;
  ctx.r10.u64 = hi;
  ctx.r3.s64 = r;
  return true;
}
}  // namespace n_828E5A00

// sub_828E6218 - an exception-flag word to a status code: bit 0x20 -> 5, else 0x08 -> 1, else 0x04 -> 2, else 0x01 -> 3,
// else (r3 << 1) & 4 (that is: bit 0x02 -> 4, else 0).
namespace n_828E6218 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kStatus)) [[unlikely]] return false;
  const uint32_t v = ctx.r3.u32;
  uint64_t r;
  if (v & 0x20u)
    r = 5;
  else if (v & 0x08u)
    r = 1;
  else if (v & 0x04u)
    r = 2;
  else if (v & 0x01u)
    r = 3;
  else
    r = (v << 1) & 4u;
  ctx.r3.u64 = r;
  return true;
}
}  // namespace n_828E6218

// sub_828E5A88 - frexp(f1, int* r4): stores f1 at r1 + 16, the exponent as a 32-bit word at *r4 and returns the mantissa
// in [0.5, 1) as f1 (zero: exponent 0 and f1 unchanged; a denormal is normalised by shifting its 64-bit mantissa
// left until the lowest exponent bit sets, the exponent counting down from -1021). The stack words at r1 + 16, r1 - 8 and
// r1 - 16 are written as the original leaves them; r9 = the exponent. Declined: *r4 overlapping the stack words
// [r1 - 16, r1 + 24), ranges that wrap or straddle the PC's physical split. r5-r8, r10 (scratch) are not reproduced.
namespace n_828E5A88 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kFrexp)) [[unlikely]] return false;
  const uint32_t sp = ctx.r1.u32, out = ctx.r4.u32;
  if (!pgr4crt::Straight(sp - 16u, 40) || !pgr4crt::Straight(out, 4)) [[unlikely]] return false;
  if (pgr4crt::Overlap(out, 4, sp - 16u, 40)) [[unlikely]] return false;
  const uint64_t x = pgr4crt::B(ctx.f1.f64);
  uint64_t s16 = x, m8 = 0, m16 = 0;
  PPCCRRegister cr6{};
  rex::ppc::CompareAnyMode(cr6, ctx.f1.f64, 0.0);  // the original's own compare (also the host's status flags)
  bool zero = cr6.eq, w8 = false;
  int64_t r9;
  uint64_t f1 = x;
  if (zero) {
    r9 = 0;
  } else {
    const uint32_t hi16 = uint32_t(x >> 48);
    w8 = true;
    if ((hi16 & 0x7FF0u) != 0 || ((x & 0x000FFFFFFFFFFFFFull) == 0)) {
      r9 = int64_t((hi16 & 0x7FF0u) >> 4) - 1022;
      m8 = m16 = x;
    } else {
      uint32_t hi = uint32_t(x >> 32), lo = uint32_t(x);
      rex::ppc::CompareAnyMode(cr6, ctx.f1.f64, 0.0);
      const bool neg = cr6.lt;
      r9 = -1021;
      uint32_t t16;
      do {
        const uint32_t carry = lo >> 31;
        hi = (hi << 1) | carry;
        lo <<= 1;
        --r9;
        t16 = hi >> 16;
      } while ((t16 & 0x10u) == 0);
      uint32_t r11 = t16 & 0xFFEFu;
      if (neg) r11 |= 0x8000u;
      s16 = (uint64_t(r11) << 48) | (uint64_t(hi & 0xFFFFu) << 32) | lo;
      m8 = m16 = s16;
    }
    const uint32_t t = (uint32_t(m8 >> 48) & 0x800Fu) | 16352u;
    f1 = (uint64_t(t) << 48) | (m16 & 0x0000FFFFFFFFFFFFull);
    m16 = f1;
  }
  if (!s.Note(sp + 16u, 8) || (w8 && !s.Note(sp - 16u, 16)) || !s.Note(out, 4)) [[unlikely]] return true;
  ::banjo::hot::Card(base, out, 4);
  pgr4crt::W64(base, sp + 16u, s16);
  if (w8) {
    pgr4crt::W64(base, sp - 8u, m8);
    pgr4crt::W64(base, sp - 16u, m16);
  }
  pgr4crt::W32(base, out, uint32_t(r9));
  ctx.r9.s64 = r9;
  ctx.f1.u64 = f1;
  return true;
}
}  // namespace n_828E5A88

// The floating-point status/control word helpers (the original reads the host's rounding mode with
// ctx.fpscr.loadFromHost() and writes it with ctx.fpscr.storeFromGuest(), through a stack word at r1 - 8; the natives
// call the same two and store the same words).
//  828E6660 and 828E66C4: r3 = the rounding word (0 nearest, 1 zero, 2 up, 3 down); r1 - 8 = it as a 64-bit word.
//  828E6630 (r3 = new bits, r4 = mask): the word becomes (old & ~r4) | ((r3 ^ 248) & r4); r3 = old ^ 248; r5, r6 as the
//    original leaves them; r1 - 8 = the new word.
//  828E6670: the word becomes old & 4 (r3 = 4); f1 = that.  828E6694: old | r3 (r5 = r3 | old); f1 = that.
//  828E66B4: the word becomes r3 (its rounding bits); f1 = the word at r1 - 8 with its low half replaced.
namespace n_828E6660 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kFpCtl)) [[unlikely]] return false;
  const uint32_t slot = ctx.r1.u32 - 8u;
  if (!pgr4crt::Straight(slot, 8)) [[unlikely]] return false;
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  const uint64_t m = ctx.fpscr.loadFromHost();
  pgr4crt::W64(base, slot, m);
  ctx.r3.u64 = uint32_t(m);
  return true;
}
}  // namespace n_828E6660
namespace n_828E66C4 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kFpCtl)) [[unlikely]] return false;
  return n_828E6660::Native(ctx, base, s);
}
}  // namespace n_828E66C4
namespace n_828E6630 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kFpCtl)) [[unlikely]] return false;
  const uint32_t slot = ctx.r1.u32 - 8u;
  if (!pgr4crt::Straight(slot, 8)) [[unlikely]] return false;
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  const uint64_t m = uint32_t(ctx.fpscr.loadFromHost());
  const uint64_t r5 = (ctx.r3.u64 ^ 248u) & ctx.r4.u64;
  const uint64_t r6 = (m & ~ctx.r4.u64) | r5;
  pgr4crt::W64(base, slot, uint32_t(r6));
  ctx.r5.u64 = r5;
  ctx.r6.u64 = r6;
  ctx.r3.u64 = m ^ 248u;
  ctx.fpscr.storeFromGuest(uint32_t(r6));
  return true;
}
}  // namespace n_828E6630
namespace n_828E6670 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kFpCtl)) [[unlikely]] return false;
  const uint32_t slot = ctx.r1.u32 - 8u;
  if (!pgr4crt::Straight(slot, 8)) [[unlikely]] return false;
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  const uint64_t m = uint32_t(ctx.fpscr.loadFromHost());
  const uint64_t r5 = 4u & m;
  pgr4crt::W64(base, slot, uint32_t(r5));
  ctx.r3.u64 = 4;
  ctx.r5.u64 = r5;
  ctx.f1.u64 = uint32_t(r5);
  ctx.fpscr.storeFromGuest(uint32_t(r5));
  return true;
}
}  // namespace n_828E6670
namespace n_828E6694 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kFpCtl)) [[unlikely]] return false;
  const uint32_t slot = ctx.r1.u32 - 8u;
  if (!pgr4crt::Straight(slot, 8)) [[unlikely]] return false;
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  const uint64_t m = uint32_t(ctx.fpscr.loadFromHost());
  const uint64_t r5 = ctx.r3.u64 | m;
  pgr4crt::W64(base, slot, uint32_t(r5));
  ctx.r5.u64 = r5;
  ctx.f1.u64 = uint32_t(r5);
  ctx.fpscr.storeFromGuest(uint32_t(r5));
  return true;
}
}  // namespace n_828E6694
namespace n_828E66B4 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kFpCtl)) [[unlikely]] return false;
  const uint32_t slot = ctx.r1.u32 - 8u;
  if (!pgr4crt::Straight(slot, 8)) [[unlikely]] return false;
  if (!s.Note(slot + 4u, 4)) [[unlikely]] return true;
  const uint64_t hi = pgr4crt::R32(base, slot);
  pgr4crt::W32(base, slot + 4u, ctx.r3.u32);
  ctx.f1.u64 = (hi << 32) | ctx.r3.u32;
  ctx.fpscr.storeFromGuest(ctx.r3.u32);
  return true;
}
}  // namespace n_828E66B4

// ---------------------------------------------------------------------------------------------------------------------
// Number routines.

// sub_828E3BC8 - the C runtime's integer-to-text core (_itoa / _ultoa): r3 = value (32-bit part), r4 = buffer, r5 = radix,
// r6 = negative flag (r6 as a signed 32-bit int != 0: '-' is stored first and the value negated). The digits (a
// remainder above 9 is 'a' + remainder - 10) are made least significant first, a terminator stored, then the digits
// reversed in place. Final bytes: ['-'] digits(most significant first) 0. Result r3 = 0 (the last quotient). Declined:
// radix below 2 (radix 0 traps, 1 never ends), ranges that wrap or straddle the PC's physical split.
namespace n_828E3BC8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kXtoa)) [[unlikely]] return false;
  const uint32_t radix = ctx.r5.u32;
  if (radix < 2u) [[unlikely]] return false;
  const bool neg = ctx.r6.s32 != 0;
  uint32_t v = neg ? uint32_t(0u - ctx.r3.u64) : ctx.r3.u32;
  uint8_t digits[40];
  uint32_t nd = 0;
  do {
    const uint32_t d = v % radix;
    v /= radix;
    digits[nd++] = uint8_t(d > 9u ? d + 87u : d + 48u);
  } while (v != 0);
  const uint32_t dst = ctx.r4.u32, total = (neg ? 1u : 0u) + nd + 1u;
  if (!pgr4crt::Straight(dst, total)) [[unlikely]] return false;
  if (!s.Note(dst, total)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, total);
  uint8_t* d = ::banjo::hot::Raw(base, dst);
  if (neg) *d++ = '-';
  for (uint32_t i = 0; i < nd; ++i) d[i] = digits[nd - 1u - i];
  d[nd] = 0;
  ctx.r3.u64 = 0;
  return true;
}
}  // namespace n_828E3BC8

// ---------------------------------------------------------------------------------------------------------------------
// Small tables and words.

// sub_828DD228 - the operating-system error number to errno map: the 45 (key, value) word pairs at 0x82A7EAA0 are
// searched for r3 (32-bit); a hit gives the value; else 19..36 give 13, 188..202 give 8, anything else 22. Reads only.
namespace n_828DD228 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kMisc)) [[unlikely]] return false;
  constexpr uint32_t kTable = 0x82A7EAA0u;
  const uint32_t key = ctx.r3.u32;
  for (uint32_t i = 0; i < 45; ++i) {
    if (pgr4crt::R32(base, kTable + 8u * i) == key) {
      ctx.r3.u64 = pgr4crt::R32(base, kTable + 8u * i + 4u);
      return true;
    }
  }
  if (uint32_t(ctx.r3.u64 - 19u) <= 17u)
    ctx.r3.s64 = 13;
  else
    ctx.r3.s64 = (uint32_t(ctx.r3.u64 - 188u) <= 14u) ? 8 : 22;
  return true;
}
}  // namespace n_828DD228

// sub_828DBA28 - the word at 0x82A7EA60 is replaced by (old & ~r4) | (r3 & r4) and the old word returned in r3 (r8, r9,
// r10 as the original leaves them). One 32-bit word stored, noted and carded.
namespace n_828DBA28 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kMisc)) [[unlikely]] return false;
  constexpr uint32_t kWord = 0x82A7EA60u;
  if (!pgr4crt::Straight(kWord, 4)) [[unlikely]] return false;
  const uint64_t old = pgr4crt::R32(base, kWord);
  const uint64_t r9 = ctx.r3.u64 & ctx.r4.u64, r8 = old & ~ctx.r4.u64;
  if (!s.Note(kWord, 4)) [[unlikely]] return true;
  ::banjo::hot::Card(base, kWord, 4);
  pgr4crt::W32(base, kWord, uint32_t(r8 | r9));
  ctx.r10.s64 = int64_t(int32_t(0x82A80000u));  // lis r10,-32088
  ctx.r9.u64 = r9;
  ctx.r8.u64 = r8;
  ctx.r3.u64 = old;
  return true;
}
}  // namespace n_828DBA28

// sub_828E2438 - r3 = the address 0x82A7EEE0 (a "C" locale name) when r4 is 0, or points to "" or to "C"; else 0. Reads
// only.
namespace n_828E2438 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kMisc)) [[unlikely]] return false;
  const uint32_t p = ctx.r4.u32;
  bool c_locale = (p == 0);
  if (!c_locale) {
    const uint32_t b = pgr4crt::R8(base, p);
    if (b == 0)
      c_locale = true;
    else if (b == 67u && pgr4crt::R8(base, p + 1u) == 0)
      c_locale = true;
  }
  ctx.r3.s64 = c_locale ? int64_t(int32_t(0x82A7EEE0u)) : 0;
  return true;
}
}  // namespace n_828E2438

// ---------------------------------------------------------------------------------------------------------------------
// The "secure" string routines (strcat_s, wcscpy_s, wcscat_s, strncpy_s, wcsncpy_s, wcsncat_s, a null-checked _wcsicmp
// and _strnicmp). Each of them has a stack frame of its own: before anything else it stores the link register at r1 - 8,
// a never-written local r31 (0) at r1 - 16 and the back chain (r1) at r1 - 96, then checks its arguments and, on any
// invalid argument or a destination that is too small, calls the errno / invalid-parameter functions. The natives take
// the success paths only (and the truncation result 80 of the _TRUNCATE forms): where the original would call (null
// pointers, size 0, no room) they decline before writing anything. The three frame stores are made exactly as the
// generated code makes them (through REX_DEAD_LR_SAVE / REX_DEAD_SAVE / REX_CHAIN_STORE where the build defines them,
// so a build that leaves them out leaves them out here too).
namespace pgr4crt {
struct FramePlan {
  bool lr = false, nv = false, chain = false;
  uint32_t nvw = 1;     // non-volatile words stored just below the link register word (r31 at -16; r30, r31 at -24, -16)
  uint32_t size = 96;   // the frame (the back chain word is at r1 - size)
};
template <bool Nv, uint32_t NvWords = 1, uint32_t Size = 96>
[[gnu::always_inline]] inline FramePlan PlanFrame() {
  FramePlan p;
  p.nvw = NvWords;
  p.size = Size;
#ifdef REX_DEAD_LR_SAVE
  REX_DEAD_LR_SAVE(p.lr = true);
#else
  p.lr = true;
#endif
  if constexpr (Nv) {
#ifdef REX_DEAD_SAVE
    REX_DEAD_SAVE(p.nv = true);
#else
    p.nv = true;
#endif
  }
#ifdef REX_CHAIN_STORE
  REX_CHAIN_STORE(p.chain = true);
#else
  p.chain = true;
#endif
  return p;
}
template <class S>
[[gnu::always_inline]] inline bool FrameNote(const FramePlan& p, uint32_t r1, S& s) {
  return (!p.lr || s.Note(r1 - 8u, 4)) && (!p.nv || s.Note(r1 - 8u * (p.nvw + 1u), 8u * p.nvw)) &&
         (!p.chain || s.Note(r1 - p.size, 4));
}
[[gnu::always_inline]] inline void FrameWrite(const FramePlan& p, uint8_t* base, const PPCContext& ctx) {
  const uint32_t r1 = ctx.r1.u32;
  if (p.lr) W32(base, r1 - 8u, uint32_t(ctx.lr));
  if (p.nv)
    for (uint32_t k = 0; k < p.nvw; ++k) W64(base, r1 - 8u * (p.nvw + 1u) + 8u * k, 0);
  if (p.chain) W32(base, r1 - p.size, r1);
}
// Characters of W bytes (1 or 2, guest byte order for 2).
template <int W>
[[gnu::always_inline]] inline uint32_t RC(uint8_t* base, uint32_t a) {
  if constexpr (W == 1) return R8(base, a); else return R16(base, a);
}
constexpr uint32_t kLimit = 0x10000000u;  // string lengths the natives look at (longer: declined)
// The part a secure native shares: do the checks of its destination range, note and write the frame and the copy.
// dst/src/units: copy `units` characters from src to dst and store `term` zero characters after them (0 or 1).
template <int W, class S>
[[gnu::always_inline]] inline bool SecureWrite(PPCContext& __restrict ctx, uint8_t* base, S& s, const FramePlan& plan,
                                               uint32_t dst, uint32_t src, uint32_t units, uint32_t zeros, uint32_t reads = ~0u) {
  if (ctx.r1.u64 >> 32) [[unlikely]] return false;  // the frame's stwu / addi would drop r1's upper half (idea 41's r1l.u64 = ea)
  if (reads == ~0u) reads = units;                 // source characters the original reads (its terminator included)
  const uint32_t nb = (units + zeros) * W;  // bytes written at dst
  const uint32_t r1 = ctx.r1.u32;
  if (nb != 0 && !Straight(dst, nb)) [[unlikely]] return false;
  if (units != 0 && !Straight(src, units * W)) [[unlikely]] return false;
  if (!Straight(r1 - 96u, 96)) [[unlikely]] return false;
  if (nb != 0 && Overlap(dst, nb, r1 - 96u, 96)) [[unlikely]] return false;
  if (reads != 0 && nb != 0 && dst != src && Overlap(src, uint64_t(reads) * W, dst, nb)) [[unlikely]] return false;
  if (reads > units && !Straight(src, reads * W)) [[unlikely]] return false;
  if (!FrameNote(plan, r1, s)) [[unlikely]] return true;
  if (nb != 0 && !s.Note(dst, nb)) [[unlikely]] return true;
  FrameWrite(plan, base, ctx);
  if (nb != 0) {
    ::banjo::hot::Card(base, dst, nb);
    uint8_t* d = ::banjo::hot::Raw(base, dst);
    if (units != 0 && dst != src) std::memcpy(d, ::banjo::hot::Raw(base, src), units * W);
    if (zeros) std::memset(d + units * W, 0, zeros * W);
  }
  return true;
}
// Length of the string at a in characters (the terminator not counted), looking at no more than `max` characters;
// returns max + 1 when there is no terminator within them.
template <int W>
[[gnu::always_inline]] inline uint32_t Len(uint8_t* base, uint32_t a, uint32_t max) {
  uint32_t i = 0;
  while (i < max) {
    if (RC<W>(base, a + uint32_t(W) * i) == 0) return i;
    ++i;
  }
  return max + 1;
}
}  // namespace pgr4crt

// wcscpy_s(r3 = dst, r4 = size in characters, r5 = src) 828DC0A8 and strcpy_s 828D9D10 (bytes): success (r3 = 0) when dst, src and
// size are valid and the source with its terminator fits; the characters up to and including the terminator are copied.
namespace pgr4crt {
template <int W, class S>
[[gnu::always_inline]] inline bool CpyS(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  const uint32_t dst = ctx.r3.u32, size = ctx.r4.u32, src = ctx.r5.u32;
  if (dst == 0 || size == 0 || src == 0 || size > kLimit) [[unlikely]] return false;
  const uint32_t t = Len<W>(base, src, size);  // terminator index (< size) or size + 1
  if (t >= size) [[unlikely]] return false;
  const auto plan = PlanFrame<true>();
  if (!SecureWrite<W>(ctx, base, s, plan, dst, src, t + 1u, 0)) [[unlikely]] return false;
  ctx.r3.u64 = 0;
  return true;
}
}  // namespace pgr4crt
namespace n_828DC0A8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kSecure)) [[unlikely]] return false;
  return pgr4crt::CpyS<2>(ctx, base, s);
}
}  // namespace n_828DC0A8
namespace n_828D9D10 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kSecure)) [[unlikely]] return false;
  return pgr4crt::CpyS<1>(ctx, base, s);
}
}  // namespace n_828D9D10

// wcscat_s(r3 = dst, r4 = size, r5 = src) 828E0FB0 and strcat_s 828DB6B0 (bytes): the destination's terminator is looked for
// inside size; the source with its terminator is appended when it fits (e + t + 1 <= size); r3 = 0.
namespace pgr4crt {
template <int W, class S>
[[gnu::always_inline]] inline bool CatS(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  const uint32_t dst = ctx.r3.u32, size = ctx.r4.u32, src = ctx.r5.u32;
  if (dst == 0 || size == 0 || src == 0 || size > kLimit) [[unlikely]] return false;
  const uint32_t e = Len<W>(base, dst, size);
  if (e >= size) [[unlikely]] return false;  // no terminator inside size
  const uint32_t t = Len<W>(base, src, size - e);
  if (t >= size - e) [[unlikely]] return false;
  const auto plan = PlanFrame<true>();
  if (!SecureWrite<W>(ctx, base, s, plan, dst + uint32_t(W) * e, src, t + 1u, 0)) [[unlikely]] return false;
  ctx.r3.u64 = 0;
  return true;
}
}  // namespace pgr4crt
namespace n_828E0FB0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kSecure)) [[unlikely]] return false;
  return pgr4crt::CatS<2>(ctx, base, s);
}
}  // namespace n_828E0FB0
namespace n_828DB6B0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kSecure)) [[unlikely]] return false;
  return pgr4crt::CatS<1>(ctx, base, s);
}
}  // namespace n_828DB6B0

// wcsncpy_s(r3 = dst, r4 = size, r5 = src, r6 = count) 828E10C8 and strncpy_s 828DB308 (bytes). count 0: a terminator is stored
// at dst (r3 = 0; dst 0 with size 0 and count 0 does nothing); count -1 (_TRUNCATE): the source is copied with its
// terminator when it fits, else size - 1 characters and a terminator (r3 = 80); otherwise n = min(strlen(src), count)
// characters and a terminator when size > n (r3 = 0). Everything else (null dst or src, size 0, no room) is declined.
namespace pgr4crt {
template <int W, class S>
[[gnu::always_inline]] inline bool NcpyS(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  const uint32_t dst = ctx.r3.u32, size = ctx.r4.u32, src = ctx.r5.u32, count = ctx.r6.u32;
  if (size > kLimit) [[unlikely]] return false;
  const auto plan = PlanFrame<true>();
  if (dst == 0) {
    if (count != 0 || size != 0 || (ctx.r1.u64 >> 32)) [[unlikely]] return false;
    if (!Straight(ctx.r1.u32 - 96u, 96)) [[unlikely]] return false;
    if (!FrameNote(plan, ctx.r1.u32, s)) [[unlikely]] return true;
    FrameWrite(plan, base, ctx);
    ctx.r3.u64 = 0;
    return true;
  }
  if (size == 0) [[unlikely]] return false;
  uint32_t units, zeros = 1, reads = 0;
  uint64_t result = 0;
  if (count == 0) {
    units = 0;
  } else {
    if (src == 0) [[unlikely]] return false;
    if (ctx.r6.s32 == -1) {
      const uint32_t t = Len<W>(base, src, size);  // terminator index < size, or size + 1
      if (t < size) {
        units = reads = t + 1u;
        zeros = 0;
      } else {
        units = size - 1u;
        reads = size;  // the original copies size characters and overwrites the last
        result = 80;
      }
    } else {
      const uint32_t lim = count < size ? count : size;
      const uint32_t t = Len<W>(base, src, lim);   // terminator index < lim, or lim + 1
      const uint32_t n = t < lim ? t : lim;
      if (n >= size) [[unlikely]] return false;    // no room for the terminator
      units = n;
      reads = t < lim ? t + 1u : n;                // the terminator is copied (read) when it comes first
    }
  }
  if (!SecureWrite<W>(ctx, base, s, plan, dst, src, units, zeros, reads)) [[unlikely]] return false;
  ctx.r3.u64 = result;
  return true;
}
}  // namespace pgr4crt
namespace n_828E10C8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kSecure)) [[unlikely]] return false;
  return pgr4crt::NcpyS<2>(ctx, base, s);
}
}  // namespace n_828E10C8
namespace n_828DB308 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kSecure)) [[unlikely]] return false;
  return pgr4crt::NcpyS<1>(ctx, base, s);
}
}  // namespace n_828DB308

// wcsncat_s(r3 = dst, r4 = size, r5 = src, r6 = count) 828E0E18 and strncat_s 828DC190 (bytes): the destination's terminator is looked for inside size
// (e, room = size - e); count 0: a terminator at dst + e; count -1: the source with its terminator when it fits in the
// room, else room - 1 characters and a terminator at dst[size - 1] (r3 = 80); otherwise n = min(strlen(src), count)
// characters and a terminator when room > n. Everything else is declined.
namespace pgr4crt {
template <int W, class S>
[[gnu::always_inline]] inline bool NcatS(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  const uint32_t dst = ctx.r3.u32, size = ctx.r4.u32, src = ctx.r5.u32, count = ctx.r6.u32;
  if (dst == 0 || size == 0 || size > pgr4crt::kLimit) [[unlikely]] return false;
  if (count != 0 && src == 0) [[unlikely]] return false;
  const uint32_t e = Len<W>(base, dst, size);
  if (e >= size) [[unlikely]] return false;
  const uint32_t room = size - e;
  uint32_t units, zeros = 1, reads = 0;
  uint64_t result = 0;
  if (count == 0) {
    units = 0;
  } else if (ctx.r6.s32 == -1) {
    const uint32_t t = Len<W>(base, src, room);
    if (t < room) {
      units = reads = t + 1u;
      zeros = 0;
    } else {
      units = room - 1u;
      reads = room;
      result = 80;
    }
  } else {
    const uint32_t lim = count < room ? count : room;
    const uint32_t t = Len<W>(base, src, lim);
    const uint32_t n = t < lim ? t : lim;
    if (n >= room) [[unlikely]] return false;
    units = n;
    reads = t < lim ? t + 1u : n;
  }
  const auto plan = PlanFrame<true>();
  if (!SecureWrite<W>(ctx, base, s, plan, dst + uint32_t(W) * e, src, units, zeros, reads)) [[unlikely]] return false;
  ctx.r3.u64 = result;
  return true;
}
}  // namespace pgr4crt
namespace n_828E0E18 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kSecure)) [[unlikely]] return false;
  return pgr4crt::NcatS<2>(ctx, base, s);
}
}  // namespace n_828E0E18
namespace n_828DC190 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kSecure)) [[unlikely]] return false;
  return pgr4crt::NcatS<1>(ctx, base, s);
}
}  // namespace n_828DC190

// _wcsicmp(r3 = a, r4 = b) 828E49A8 with its null checks: both strings walked in step with 'A'..'Z' lowered; the walk ends at
// a's lowered character 0 or a difference; r3 = lowered a - lowered b (64-bit). Null pointers are declined. Reads
// only (and the frame stores: the link register and the back chain).
namespace n_828E49A8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kSecure)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32, b = ctx.r4.u32;
  if (a == 0 || b == 0 || (ctx.r1.u64 >> 32)) [[unlikely]] return false;
  uint32_t la, lb;
  for (uint32_t i = 0;; ++i) {
    uint32_t ca = pgr4crt::R16(base, a + 2u * i), cb = pgr4crt::R16(base, b + 2u * i);
    la = (ca >= 65u && ca <= 90u) ? ca + 32u : ca;
    lb = (cb >= 65u && cb <= 90u) ? cb + 32u : cb;
    if (la == 0 || la != lb) break;
  }
  const auto plan = pgr4crt::PlanFrame<false>();
  const uint32_t r1 = ctx.r1.u32;
  if (!pgr4crt::Straight(r1 - 96u, 96)) [[unlikely]] return false;
  if (!pgr4crt::FrameNote(plan, r1, s)) [[unlikely]] return true;
  pgr4crt::FrameWrite(plan, base, ctx);
  ctx.r3.u64 = uint64_t(la) - uint64_t(lb);
  return true;
}
}  // namespace n_828E49A8

// _strnicmp(r3 = a, r4 = b, r5 = n) with null checks, 828E1848: null a or b, n 0 aside (0 gives 0 as in 828E17E8) and n above
// 0x7FFFFFFF are declined; otherwise the compare of 828E17E8 (see n_828E17E8); the frame stores as above.
namespace n_828E1848 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kSecure)) [[unlikely]] return false;
  if (ctx.r3.u32 == 0 || ctx.r4.u32 == 0 || ctx.r5.u32 > 0x7FFFFFFFu || (ctx.r1.u64 >> 32)) [[unlikely]] return false;
  const auto plan = pgr4crt::PlanFrame<true>();
  const uint32_t r1 = ctx.r1.u32;
  if (!pgr4crt::Straight(r1 - 96u, 96)) [[unlikely]] return false;
  if (!pgr4crt::FrameNote(plan, r1, s)) [[unlikely]] return true;
  pgr4crt::FrameWrite(plan, base, ctx);
  uint32_t n = ctx.r5.u32, a = ctx.r3.u32, b = ctx.r4.u32;
  if (n == 0) {
    ctx.r3.s64 = 0;
    return true;
  }
  for (;;) {
    uint64_t c1 = pgr4crt::R8(base, a++), c2 = pgr4crt::R8(base, b++);
    if (uint32_t(c1 - 65u) <= 25u) c1 += 32;
    if (uint32_t(c2 - 65u) <= 25u) c2 += 32;
    if (--n == 0 || c1 == 0 || c1 != c2) {
      ctx.r3.u64 = c1 - c2;
      return true;
    }
  }
}
}  // namespace n_828E1848


// ---------------------------------------------------------------------------------------------------------------------
// Routines this game's compile has as separate functions that the PGR3 / Katamari work did not cover: strstr, strnlen, strcmp, memcmp,
// strpbrk, wcschr, wcscspn, wcsnlen, floor and ceil, and a few table readers.

// sub_828DAF90 - strstr: r3 = haystack, r4 = needle. Empty needle: r3 returned as it came; an empty haystack 0; otherwise
// the first position where the whole needle matches (bytes compared as sign-extended bytes: equality is byte equality),
// else 0. A match is r3 + offset in 64 bits (the original steps r3 with addi). Reads only; r8-r11 (scratch) not reproduced.
namespace n_828DAF90 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kStrstr)) [[unlikely]] return false;
  const uint32_t nd = ctx.r4.u32, hs = ctx.r3.u32;
  if (pgr4crt::R8(base, nd) == 0) return true;
  for (uint32_t off = 0;; ++off) {
    if (pgr4crt::R8(base, hs + off) == 0) {
      ctx.r3.s64 = 0;
      return true;
    }
    for (uint32_t i = 0;; ++i) {
      const uint32_t n = pgr4crt::R8(base, nd + i);
      if (n == 0) {
        ctx.r3.u64 += off;
        return true;
      }
      if (pgr4crt::R8(base, hs + off + i) != n) break;
    }
  }
}
}  // namespace n_828DAF90

// sub_828E1240 - strnlen(r3 = string, r4 = count): the number of bytes before the first 0, at most r4 (compared as an
// unsigned 32-bit count; 0 gives 0). Reads only. r10, r11 (scratch) are not reproduced.
namespace n_828E1240 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kStrnlen)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32, n = ctx.r4.u32;
  uint32_t len = 0;
  if (n != 0) {
    do {
      if (pgr4crt::R8(base, a + len) == 0) break;
      ++len;
    } while (len < n);
  }
  ctx.r3.u64 = len;
  return true;
}
}  // namespace n_828E1240

// sub_828F30E8 - wcsnlen(r3 = string, r4 = count): the same with 16-bit characters (the count in characters).
namespace n_828F30E8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kWcsnlen)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32, n = ctx.r4.u32;
  uint32_t len = 0;
  if (n != 0) {
    do {
      if (pgr4crt::R16(base, a + 2u * len) == 0) break;
      ++len;
    } while (len < n);
  }
  ctx.r3.u64 = len;
  return true;
}
}  // namespace n_828F30E8

// sub_828E2BC0 - strcmp(r3, r4): -1, 0 or 1 (the full 64-bit register) from the first byte pair that differs (zero-extended
// bytes); the walk ends at a difference or at b's terminator. Reads only.
namespace n_828E2BC0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kStrcmp)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32, b = ctx.r4.u32;
  for (uint32_t i = 0;; ++i) {
    const int32_t ca = int32_t(pgr4crt::R8(base, a + i)), cb = int32_t(pgr4crt::R8(base, b + i));
    const int32_t d = ca - cb;
    if (d != 0 || cb == 0) {
      ctx.r3.s64 = d == 0 ? 0 : (d < 0 ? -1 : 1);
      return true;
    }
  }
}
}  // namespace n_828E2BC0

// sub_828E2C00 - memcmp(r3, r4, r5 = count (its 32-bit part)): whole eight-byte blocks (count >> 3 of them, read as
// big-endian doublewords) are compared first: the first block that differs gives -1 or 1 (unsigned compare of the
// doublewords = the first differing byte); then the last count & 7 bytes one by one: the difference (a - b of the
// zero-extended bytes, 64-bit) of the first pair that differs, else 0. A count below 8 only runs the byte loop. Reads only.
namespace n_828E2C00 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kMemcmp)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32, b = ctx.r4.u32, n = ctx.r5.u32;
  uint32_t i = 0;
  if (n >= 8) {
    for (uint32_t blk = 0; blk < (n >> 3); ++blk, i += 8) {
      uint32_t k = 0;
      for (; k < 8; ++k)
        if (pgr4crt::R8(base, a + i + k) != pgr4crt::R8(base, b + i + k)) break;
      if (k < 8) {
        ctx.r3.s64 = pgr4crt::R8(base, a + i + k) < pgr4crt::R8(base, b + i + k) ? -1 : 1;
        return true;
      }
    }
  }
  for (uint32_t t = n < 8 ? n : (n & 7u); t != 0; --t, ++i) {
    const uint64_t ca = pgr4crt::R8(base, a + i), cb = pgr4crt::R8(base, b + i);
    if (ca != cb || t == 1) {
      ctx.r3.u64 = ca - cb;
      return true;
    }
  }
  ctx.r3.s64 = 0;
  return true;
}
}  // namespace n_828E2C00

// sub_828E0CF0 - strpbrk(r3 = string, r4 = set): like strcspn's walk but the set has no terminator bit: r3 = the address of
// the first character of the string that is in the set (r3 + index in 64 bits), else 0. The original builds the 256-bit set in
// the 32 bytes below r1 (zeroed, then one bit per character of the set: carded stores); those 32 guest bytes are stored
// and noted. Declined: the set string or the walked string overlapping the stack bytes. r5-r11 (scratch) not reproduced.
namespace n_828E0CF0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kStrpbrk)) [[unlikely]] return false;
  const uint32_t sp = ctx.r1.u32 - 32u, str = ctx.r3.u32, set = ctx.r4.u32;
  if (!pgr4crt::Straight(sp, 32)) [[unlikely]] return false;
  uint8_t bits[32] = {};
  uint32_t nset = 0;
  for (;; ++nset) {
    const uint32_t c = pgr4crt::R8(base, set + nset);
    if (c == 0) break;
    bits[c >> 3] |= uint8_t(1u << (c & 7));
  }
  uint32_t i = 0;
  bool hit = false;
  for (;; ++i) {
    const uint32_t c = pgr4crt::R8(base, str + i);
    if (c == 0) break;
    if (bits[c >> 3] & (1u << (c & 7))) {
      hit = true;
      break;
    }
  }
  if (pgr4crt::Overlap(str, uint64_t(i) + 1u, sp, 32) || pgr4crt::Overlap(set, uint64_t(nset) + 1u, sp, 32)) [[unlikely]] return false;
  if (!s.Note(sp, 32)) [[unlikely]] return true;
  ::banjo::hot::Card(base, sp, 32);
  std::memcpy(::banjo::hot::Raw(base, sp), bits, 32);
  if (hit)
    ctx.r3.u64 += i;
  else
    ctx.r3.s64 = 0;
  return true;
}
}  // namespace n_828E0CF0

// sub_828E2DF0 - wcschr(r3 = string, r4 = character, its low 16 bits): the address (r3 + 2 * index, 64-bit) of the first
// 16-bit character equal to it, the terminator included (character 0 finds it); else 0. Reads only.
namespace n_828E2DF0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kWcschr)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32, c = ctx.r4.u32 & 0xFFFFu;
  uint32_t i = 0;
  for (;; ++i) {
    const uint32_t x = pgr4crt::R16(base, a + 2u * i);
    if (x == c) {
      ctx.r3.u64 += 2ull * i;
      return true;
    }
    if (x == 0) {
      ctx.r3.s64 = 0;
      return true;
    }
  }
}
}  // namespace n_828E2DF0

// sub_828E3B68 - wcscspn(r3 = string, r4 = set), 16-bit characters: r3 = the index of the first character of the string that
// is in the set (the set's terminator is not part of it), or the string's length: ((r10 - r3) as the 32-bit low word) >> 1
// (arithmetic). Reads only. Declined: an index of 2^30 or more (the original's shift would wrap).
namespace n_828E3B68 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kWcscspn)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32, set = ctx.r4.u32;
  uint32_t i = 0;
  for (;; ++i) {
    const uint32_t c = pgr4crt::R16(base, a + 2u * i);
    if (c == 0) break;
    bool in = false;
    for (uint32_t k = 0;; ++k) {
      const uint32_t m = pgr4crt::R16(base, set + 2u * k);
      if (m == 0) break;
      if (m == c) {
        in = true;
        break;
      }
    }
    if (in) break;
    if (i > 0x3FFFFFF0u) [[unlikely]] return false;
  }
  ctx.r3.u64 = i;
  return true;
}
}  // namespace n_828E3B68

// sub_828E4BC8 - r3 = (the double at *r3 >= 0.0) as 1 / 0 by the original's own compare (bge: a NaN gives 1); f13 = that
// double. The constant 0.0 is the image's word at 0x820012A8. Reads only.
namespace n_828E4BC8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kFloatBits)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32;
  const uint64_t hi = pgr4crt::R32(base, a), lo = pgr4crt::R32(base, a + 4u);
  const double x = pgr4crt::D((hi << 32) | lo);
  ctx.f13.f64 = x;
  PPCCRRegister cr6{};
  rex::ppc::CompareAnyMode(cr6, x, 0.0);  // the original's own compare
  ctx.r3.s64 = cr6.lt ? 0 : 1;
  return true;
}
}  // namespace n_828E4BC8

// sub_828DB5A8 - ceil(f1) and sub_828D90B8 - floor(f1), as the original: t = fctidz(x); f0 = double(t); with the flush mode
// off: f12 = 1e18 - |x| (1e18 is the image's word at 0x82242650), f11 = -|x|, f10 = f0 -/+ x, f13 = f0 +/- 1.0 (the image's
// 1.0 at 0x820012C0); f0 = (f10 >= 0) ? f0 : f13 (fsel); f0 = (f12 >= 0) ? f0 : x; f1 = (f11 >= 0) ? x : f0. f10-f13 are
// left as the original leaves them; f0 is a local.
namespace pgr4crt {
template <bool Ceil>
[[gnu::always_inline]] inline bool FloorCeil(PPCContext& __restrict ctx) {
  const double x = ctx.f1.f64;
  double f0 = double(::rex::ppc::fctidz(x));
  ctx.fpscr.disableFlushMode();
  const uint64_t ax = B(x) & ~kSign;
  const double f12 = D(0x43ABC16D674EC800ull) - D(ax);
  const double f11 = D(ax ^ kSign);
  const double f10 = Ceil ? f0 - x : x - f0;
  const double f13 = Ceil ? f0 + 1.0 : f0 - 1.0;
  f0 = ::rex::ppc::GeZeroAnyMode(f10) ? f0 : f13;
  f0 = ::rex::ppc::GeZeroAnyMode(f12) ? f0 : x;
  ctx.f1.f64 = ::rex::ppc::GeZeroAnyMode(f11) ? x : f0;
  ctx.f10.f64 = f10;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  return true;
}
}  // namespace pgr4crt
namespace n_828DB5A8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kFloorCeil)) [[unlikely]] return false;
  return pgr4crt::FloorCeil<true>(ctx);
}
}  // namespace n_828DB5A8
namespace n_828D90B8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kFloorCeil)) [[unlikely]] return false;
  return pgr4crt::FloorCeil<false>(ctx);
}
}  // namespace n_828D90B8

// sub_828E1A00 - a flag word to a control word (a pure function of r3): the low two bits give 0 / 0x300 / 0x200 / 0x100 for
// 0 / 1 / 2 / 3; bit 0x08 adds 1, 0x20 adds 2, 0x40 adds 4, 0x10 adds 8, 0x80 adds 16; the result has 0x80000 or'ed in
// (r3 is the 64-bit or). r10, r11 (scratch) are not reproduced.
namespace n_828E1A00 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kCtlMap)) [[unlikely]] return false;
  const uint32_t v = ctx.r3.u32;
  uint32_t r = 0;
  switch (v & 3u) {
    case 1: r = 768; break;
    case 2: r = 512; break;
    case 3: r = 256; break;
    default: break;
  }
  if (v & 0x08u) r |= 1;
  if (v & 0x20u) r |= 2;
  if (v & 0x40u) r |= 4;
  if (v & 0x10u) r |= 8;
  if (v & 0x80u) r |= 16;
  ctx.r3.u64 = r | 0x80000u;
  return true;
}
}  // namespace n_828E1A00

// sub_828F30B0 and sub_828F3068 - the wide-character ctype lookup for characters below 256: r3 = the halfword at
// (the pointer at 0x82A7EE94) + 2 * (r3 & 0xFFFF) ANDed with r4's low 16 bits; 0 for a character of 256 or above (0xFFFF
// included). Reads only; r9-r11 (scratch) are not reproduced. (828F3068 masks the result with r4 once more: the same value.)
namespace pgr4crt {
[[gnu::always_inline]] inline bool WCtype(PPCContext& __restrict ctx, uint8_t* base) {
  const uint32_t c = ctx.r3.u32 & 0xFFFFu;
  if (c >= 256u) {
    ctx.r3.s64 = 0;
    return true;
  }
  const uint32_t tbl = R32(base, 0x82A7EE94u);
  ctx.r3.u64 = R16(base, tbl + 2u * c) & (ctx.r4.u32 & 0xFFFFu);
  return true;
}
}  // namespace pgr4crt
namespace n_828F30B0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kWctype)) [[unlikely]] return false;
  return pgr4crt::WCtype(ctx, base);
}
}  // namespace n_828F30B0
namespace n_828F3068 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kWctype)) [[unlikely]] return false;
  return pgr4crt::WCtype(ctx, base);
}
}  // namespace n_828F3068

// sub_828F4150 - a wide-character case map through the locale table: the table pointer is the word at 0x82A7F1CC. A character
// above 255 (the unsigned 32-bit compare) looks at the flag byte at table + ((c >> 8) & 0xFF) + 29: with bit 4 clear r3 is
// returned as it came; with it set the two ranges of halfwords at 0x82CACFA8 ([lo1, hi1] with the delta at +4, then [lo2,
// hi2] with the delta at +10) are tried and r3 (64-bit) plus the delta returned, else r3 as it came. A character of 255 or
// below: the flag byte at table + c + 29 with bit 0x10 set gives the byte at table + c + 285, else r3 as it came. r10, r11
// (scratch) are not reproduced. Reads only.
namespace n_828F4150 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kWcaseMap)) [[unlikely]] return false;
  const uint32_t c = ctx.r3.u32;
  const uint32_t tbl = pgr4crt::R32(base, 0x82A7F1CCu);
  if (c <= 255u) {
    const uint32_t a = uint32_t(uint64_t(tbl) + ctx.r3.u64);
    if ((pgr4crt::R8(base, a + 29u) & 0x10u) == 0x10u) ctx.r3.u64 = pgr4crt::R8(base, a + 285u);
    return true;
  }
  if ((pgr4crt::R8(base, tbl + ((c >> 8) & 0xFFu) + 29u) & 4u) == 0) return true;
  constexpr uint32_t kR = 0x82CACFA8u;
  if (c >= pgr4crt::R16(base, kR) && c <= pgr4crt::R16(base, kR + 2u)) {
    ctx.r3.u64 += pgr4crt::R16(base, kR + 4u);
    return true;
  }
  if (c < pgr4crt::R16(base, kR + 6u)) return true;
  if (c > pgr4crt::R16(base, kR + 8u)) return true;
  ctx.r3.u64 += pgr4crt::R16(base, kR + 10u);
  return true;
}
}  // namespace n_828F4150

// _wcsnicmp(r3 = a, r4 = b, r5 = n) with null checks, 828E48C8: n 0 gives 0 (before the pointers are looked at); null a or b is
// declined; otherwise both strings are walked in step with 'A'..'Z' lowered, n counting down (its 32-bit part); the walk
// ends at n == 0, a lowered a character of 0 or a difference; r3 = lowered a - lowered b (64-bit). The frame stores: the link
// register and the back chain (no r31 word).
namespace n_828E48C8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kSecure)) [[unlikely]] return false;
  uint32_t n = ctx.r5.u32, a = ctx.r3.u32, b = ctx.r4.u32;
  if (n != 0 && (a == 0 || b == 0)) [[unlikely]] return false;
  if (ctx.r1.u64 >> 32) [[unlikely]] return false;
  const auto plan = pgr4crt::PlanFrame<false>();
  const uint32_t r1 = ctx.r1.u32;
  if (!pgr4crt::Straight(r1 - 96u, 96)) [[unlikely]] return false;
  if (!pgr4crt::FrameNote(plan, r1, s)) [[unlikely]] return true;
  pgr4crt::FrameWrite(plan, base, ctx);
  if (n == 0) {
    ctx.r3.s64 = 0;
    return true;
  }
  for (;;) {
    uint32_t la = pgr4crt::R16(base, a), lb = pgr4crt::R16(base, b);
    a += 2u;
    b += 2u;
    if (la >= 65u && la <= 90u) la += 32u;
    if (lb >= 65u && lb <= 90u) lb += 32u;
    if (--n == 0 || la == 0 || la != lb) {
      ctx.r3.u64 = uint64_t(la) - uint64_t(lb);
      return true;
    }
  }
}
}  // namespace n_828E48C8


// ---------------------------------------------------------------------------------------------------------------------
// In-place lower-casing (_strlwr, _strlwr_s, _wcslwr_s) and a compare with null checks.

// sub_828E2D60 - _strlwr(r3 = string): every byte that is 'A'..'Z' (as a signed byte) gets + 32, up to the terminator; frame of 96
// (the link register at r1 - 8 and the back chain at r1 - 96 stored); a null string is declined (the original calls its error
// handlers). sub_828E2C90 - _strlwr_s(r3 = string, r4 = size): the same when strnlen(string, size) < size (the string with
// its terminator fits), r3 = 0; a frame of 112 (the link register at -8, the two never-written locals r30 and r31 as zeros
// at -24 and -16, the back chain at -112). sub_828E3118 - _wcslwr_s: the same with 16-bit characters. Only the changed
// characters are stored (noted and carded). Declined: null, a string that does not fit, a string range overlapping the
// frame, r1 with an upper half (the frame's stwu / addi would drop it).
namespace pgr4crt {
template <int W, class S>
[[gnu::always_inline]] inline bool LwrInPlace(PPCContext& __restrict ctx, uint8_t* base, S& s, const FramePlan& plan,
                                              uint32_t str, uint32_t n) {
  const uint32_t r1 = ctx.r1.u32;
  if (!Straight(r1 - plan.size, plan.size) || !Straight(str, (n + 1u) * W)) [[unlikely]] return false;
  if (Overlap(str, uint64_t(n + 1u) * W, r1 - plan.size, plan.size)) [[unlikely]] return false;
  uint32_t first = ~0u, last = 0;
  for (uint32_t i = 0; i < n; ++i) {
    const uint32_t c = RC<W>(base, str + W * i);
    if (c >= 65u && c <= 90u) {
      if (first == ~0u) first = i;
      last = i;
    }
  }
  if (!FrameNote(plan, r1, s)) [[unlikely]] return true;
  if (first != ~0u && !s.Note(str + W * first, W * (last - first + 1u))) [[unlikely]] return true;
  FrameWrite(plan, base, ctx);
  if (first != ~0u) {
    ::banjo::hot::Card(base, str + W * first, W * (last - first + 1u));
    for (uint32_t i = first; i <= last; ++i) {
      const uint32_t c = RC<W>(base, str + W * i);
      if (c >= 65u && c <= 90u) {
        if constexpr (W == 1) *::banjo::hot::Raw(base, str + i) = uint8_t(c + 32u);
        else { uint8_t* d = ::banjo::hot::Raw(base, str + 2u * i); d[0] = 0; d[1] = uint8_t(c + 32u); }
      }
    }
  }
  return true;
}
template <int W, class S>
[[gnu::always_inline]] inline bool LwrS(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  const uint32_t str = ctx.r3.u32, size = ctx.r4.u32;
  if (str == 0 || size == 0 || size > kLimit || (ctx.r1.u64 >> 32)) [[unlikely]] return false;
  const uint32_t n = Len<W>(base, str, size);  // terminator index (< size) or size + 1
  if (n >= size) [[unlikely]] return false;
  const auto plan = PlanFrame<true, 2, 112>();
  if (!LwrInPlace<W>(ctx, base, s, plan, str, n)) [[unlikely]] return false;
  ctx.r3.u64 = 0;
  return true;
}
}  // namespace pgr4crt
namespace n_828E2C90 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kLwr)) [[unlikely]] return false;
  return pgr4crt::LwrS<1>(ctx, base, s);
}
}  // namespace n_828E2C90
namespace n_828E3118 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kLwr)) [[unlikely]] return false;
  return pgr4crt::LwrS<2>(ctx, base, s);
}
}  // namespace n_828E3118
namespace n_828E2D60 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kLwr)) [[unlikely]] return false;
  const uint32_t str = ctx.r3.u32;
  if (str == 0 || (ctx.r1.u64 >> 32)) [[unlikely]] return false;
  uint32_t n = 0;
  while (pgr4crt::R8(base, str + n) != 0) {
    ++n;
    if (n > pgr4crt::kLimit) [[unlikely]] return false;
  }
  const auto plan = pgr4crt::PlanFrame<false>();
  if (!pgr4crt::LwrInPlace<1>(ctx, base, s, plan, str, n)) [[unlikely]] return false;
  ctx.r10.u64 = 0;  // the loop ends on the terminator it loaded
  return true;
}
}  // namespace n_828E2D60

// sub_828E0D80 - a byte compare with null checks (r3 = a, r4 = b; a frame of 96: the link register and the back chain stored):
// the walk ends at a's terminator or the first difference; r3 = a[i] - b[i] (zero-extended bytes, the 64-bit difference),
// r9 = a[i], r8 = b[i], r10 = r4 + the number of steps made. Null a or b is declined (the original calls its error
// handlers).
namespace n_828E0D80 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kStrcmp)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32, b = ctx.r4.u32;
  if (a == 0 || b == 0 || (ctx.r1.u64 >> 32)) [[unlikely]] return false;
  const uint32_t r1 = ctx.r1.u32;
  if (!pgr4crt::Straight(r1 - 96u, 96)) [[unlikely]] return false;
  const auto plan = pgr4crt::PlanFrame<false>();
  uint32_t i = 0;
  uint64_t ca, cb, d;
  for (;; ++i) {
    ca = pgr4crt::R8(base, a + i);
    cb = pgr4crt::R8(base, b + i);
    d = ca - cb;
    if (ca == 0 || uint32_t(d) != 0) break;
  }
  const uint64_t steps = ca == 0 ? i : i + 1u;
  if (!pgr4crt::FrameNote(plan, r1, s)) [[unlikely]] return true;
  pgr4crt::FrameWrite(plan, base, ctx);
  ctx.r3.u64 = d;
  ctx.r9.u64 = ca;
  ctx.r8.u64 = cb;
  ctx.r10.u64 = ctx.r4.u64 + steps;
  return true;
}
}  // namespace n_828E0D80


// sub_828F2EA8 - the decimal digit value of a 16-bit character (r3 & 0xFFFF): the value 0..9 inside one of the ten-character
// digit blocks of Unicode (0x30, 0x660, 0x6F0, 0x966, 0x9E6, 0xA66, 0xAE6, 0xB66, 0xC66, 0xCE6, 0xD66, 0xE50, 0xED0, 0xF20, 0x1040,
// 0x17E0, 0x1810, 0xFF10), else -1 (the 64-bit register). Pure.
namespace n_828F2EA8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR4_CRT_ON(pgr4crt::kWdigit)) [[unlikely]] return false;
  static constexpr uint16_t kLo[16] = {1632, 1776, 2406, 2534, 2662, 2790, 2918, 3174, 3302, 3430, 3664, 3792, 3872, 4160, 6112, 6160};
  const uint32_t c = ctx.r3.u32 & 0xFFFFu;
  if (c < 48u) {
    ctx.r3.s64 = -1;
  } else if (c < 58u) {
    ctx.r3.s64 = int64_t(c) - 48;
  } else if (c >= 65296u) {
    ctx.r3.s64 = c < 65306u ? int64_t(c) - 65296 : -1;
  } else {
    int64_t r = -1;
    for (uint32_t k = 0; k < 16; ++k) {
      if (c < kLo[k]) break;
      if (c < uint32_t(kLo[k]) + 10u) {
        r = int64_t(c) - kLo[k];
        break;
      }
    }
    ctx.r3.s64 = r;
  }
  return true;
}
}  // namespace n_828F2EA8

}  // namespace banjo::hand
