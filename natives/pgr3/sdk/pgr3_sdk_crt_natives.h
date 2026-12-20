// Project Gotham Racing 3 (XDK 2.0.2099, title 4D5307D1) - hand-written natives of the statically linked C runtime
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
// switch PGR3_CRT_ON(key) defaults to "on"; the integrator may define it before the include, e.g.
//     #define PGR3_CRT_ON(k) ::banjo::hand::pgr3::KOn(<the key of the same name>)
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

// ---------------------------------------------------------------------------------------------------------------------
// Strings (byte).

// sub_8247C0B0 - strchr: r3 = string, r4 = character (compared as a 32-bit int with the zero-extended byte).
// r4 == 0 gives the terminator's address; a byte equal to r4 returns its address; the terminator (r4 != 0) returns 0.
// r3 = the address in its low half (the original's lbz-update writes the u32 only: the upper half stays), or 0 (li).
// r6 = the last byte loaded. Reads only.
namespace n_8247C0B0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kStrchr)) [[unlikely]] return false;
  uint32_t p = ctx.r3.u32;
  const int32_t c = ctx.r4.s32;
  if (c == 0) {
    uint32_t b;
    while ((b = pgr3crt::R8(base, p)) != 0) ++p;
    ctx.r3.u32 = p;
    ctx.r6.u64 = 0;
    return true;
  }
  for (;;) {
    const uint32_t b = pgr3crt::R8(base, p);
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
}  // namespace n_8247C0B0

// sub_8247C0F0 - strrchr: the LAST occurrence (the original keeps overwriting r3 while the byte matches and goes on to
// the terminator). r4 == 0: the terminator's address. Not found: r3 = 0. Reads only.
namespace n_8247C0F0 {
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
}  // namespace n_8247C0F0

// sub_8247AE80 - strncmp: r3, r4 = strings, r5 = n (as a signed 32-bit int: n <= 0 gives 0). r3 = a[i] - b[i]
// (zero-extended bytes, 64-bit difference) of the last pair looked at: the first with a difference, a[i] == 0, or the
// n-th. Reads only.
namespace n_8247AE80 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kStrncmp)) [[unlikely]] return false;
  if (ctx.r5.s32 <= 0) {
    ctx.r3.s64 = 0;
    return true;
  }
  const uint32_t n = ctx.r5.u32, a = ctx.r3.u32, b = ctx.r4.u32;
  for (uint32_t i = 0;; ++i) {
    const int64_t ca = pgr3crt::R8(base, a + i), cb = pgr3crt::R8(base, b + i), d = ca - cb;
    if (i + 1u == n || ca == 0 || d != 0) {
      ctx.r3.s64 = d;
      return true;
    }
  }
}
}  // namespace n_8247AE80

// sub_82479090 - strncpy: r3 = dst, r4 = src, r5 = n. n bytes at dst: the source up to and including its terminator (at
// most n), then zero padding. r3 is not written (the original keeps it). Declined: anything in r5's upper half, source
// bytes that overlap the destination (the original reads while it writes) unless dst == src, ranges that wrap 4 GB or
// straddle the PC's physical split.
namespace n_82479090 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kStrncpy)) [[unlikely]] return false;
  if (ctx.r5.u64 >> 32) [[unlikely]] return false;
  const uint32_t n = ctx.r5.u32, dst = ctx.r3.u32, src = ctx.r4.u32;
  if (n == 0) return true;
  uint32_t k = 0;  // source bytes read (the terminator included)
  while (k < n) {
    const uint32_t c = pgr3crt::R8(base, src + k);
    ++k;
    if (c == 0) break;
  }
  if (!pgr3crt::Straight(dst, n) || !pgr3crt::Straight(src, k)) [[unlikely]] return false;
  if (dst != src && pgr3crt::Overlap(src, k, dst, n)) [[unlikely]] return false;
  if (!s.Note(dst, n)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, n);
  uint8_t* d = ::banjo::hot::Raw(base, dst);
  if (dst != src) std::memcpy(d, ::banjo::hot::Raw(base, src), k);
  if (k < n) std::memset(d + k, 0, n - k);
  return true;
}
}  // namespace n_82479090

// sub_8247C1D8 - wcsncpy: the same with 16-bit characters (n characters = 2 n bytes, copied as they lie).
namespace n_8247C1D8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kWcsncpy)) [[unlikely]] return false;
  if (ctx.r5.u64 >> 32) [[unlikely]] return false;
  const uint32_t n = ctx.r5.u32, dst = ctx.r3.u32, src = ctx.r4.u32;
  if (n == 0) return true;
  if (n > 0x7FFFFFFFu) [[unlikely]] return false;
  uint32_t k = 0;  // characters read (the terminator included)
  while (k < n) {
    const uint32_t c = pgr3crt::R16(base, src + 2u * k);
    ++k;
    if (c == 0) break;
  }
  const uint32_t nb = n * 2u, kb = k * 2u;
  if (!pgr3crt::Straight(dst, nb) || !pgr3crt::Straight(src, kb)) [[unlikely]] return false;
  if (dst != src && pgr3crt::Overlap(src, kb, dst, nb)) [[unlikely]] return false;
  if (!s.Note(dst, nb)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, nb);
  uint8_t* d = ::banjo::hot::Raw(base, dst);
  if (dst != src) std::memcpy(d, ::banjo::hot::Raw(base, src), kb);
  if (k < n) std::memset(d + kb, 0, nb - kb);
  return true;
}
}  // namespace n_8247C1D8

// sub_8247D510 - strncat: r3 = dst string, r4 = src, r5 = n. Appends t = min(n, strlen(src)) bytes at the destination's
// terminator and then a terminator (t + 1 bytes written in all). r3 is not written. Declined: the bytes written
// overlapping the bytes read from the source, ranges that wrap 4 GB or straddle the PC's physical split.
namespace n_8247D510 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kStrncat)) [[unlikely]] return false;
  const uint32_t n = ctx.r5.u32, dst = ctx.r3.u32, src = ctx.r4.u32;
  uint32_t e = dst;
  while (pgr3crt::R8(base, e) != 0) ++e;
  uint32_t t = 0;
  while (t < n && pgr3crt::R8(base, src + t) != 0) ++t;
  const uint32_t w = t + 1u;  // bytes written; also an upper bound of the bytes read from the source (t + 1)
  if (t == 0xFFFFFFFFu) [[unlikely]] return false;
  if (!pgr3crt::Straight(e, w) || !pgr3crt::Straight(src, w)) [[unlikely]] return false;
  if (pgr3crt::Overlap(src, w, e, w)) [[unlikely]] return false;
  if (!s.Note(e, w)) [[unlikely]] return true;
  ::banjo::hot::Card(base, e, w);
  uint8_t* d = ::banjo::hot::Raw(base, e);
  if (t) std::memcpy(d, ::banjo::hot::Raw(base, src), t);
  d[t] = 0;
  return true;
}
}  // namespace n_8247D510

// sub_82482510 - _strnicmp: r3, r4 = strings, r5 = n (its 32-bit part; 0 gives 0). Both bytes are lower-cased
// ('A'..'Z' + 32), n counts down; the loop ends at n == 0, a[i] == 0 (after lowering) or a difference; r3 = the lowered
// a - the lowered b as the 64-bit difference.
namespace n_82482510 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kStrnicmp)) [[unlikely]] return false;
  uint32_t n = ctx.r5.u32, a = ctx.r3.u32, b = ctx.r4.u32;
  if (n == 0) {
    ctx.r3.s64 = 0;
    return true;
  }
  for (;;) {
    uint64_t c1 = pgr3crt::R8(base, a++), c2 = pgr3crt::R8(base, b++);
    if (uint32_t(c1 - 65u) <= 25u) c1 += 32;
    if (uint32_t(c2 - 65u) <= 25u) c2 += 32;
    if (--n == 0 || c1 == 0 || c1 != c2) {
      ctx.r3.u64 = c1 - c2;
      return true;
    }
  }
}
}  // namespace n_82482510

// sub_8247BDF0 - _stricmp: r3 = a - b of the zero-extended bytes at the first position; b == 0 returns that (NOT
// lower-cased); equal bytes go on; otherwise both are lowered ('A'..'Z' | 32) and their difference returned when it is
// not 0.
namespace n_8247BDF0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kStricmp)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32, b = ctx.r4.u32;
  for (uint32_t i = 0;; ++i) {
    uint64_t cb = pgr3crt::R8(base, b + i), ca = pgr3crt::R8(base, a + i);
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
}  // namespace n_8247BDF0

// sub_82481F38 - tolower: 'A'..'Z' (the unsigned 32-bit test of r3 - 65) gets r3 + 32 (64-bit addi); anything else
// returns r3 as it came. sub_8247B9D0 - toupper: 'a'..'z' gets r3 - 32.
namespace n_82481F38 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kCaseMap)) [[unlikely]] return false;
  if (uint32_t(ctx.r3.u64 - 65u) <= 25u) ctx.r3.s64 = ctx.r3.s64 + 32;
  return true;
}
}  // namespace n_82481F38
namespace n_8247B9D0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kCaseMap)) [[unlikely]] return false;
  if (uint32_t(ctx.r3.u64 - 97u) <= 25u) ctx.r3.s64 = ctx.r3.s64 - 32;
  return true;
}
}  // namespace n_8247B9D0

// sub_8247B9F0 - memchr(r3 = buffer, r4 = character, r5 = count): the count as a signed 32-bit int (0 gives 0); the
// bytes compare as zero-extended values with r4 as a signed 32-bit int (a character above 255 or negative never
// matches); a match returns its address (the low half; the upper half of r3 stays), none returns 0. The count is
// consumed modulo 2^32 (the original's ctr tests its low word): counts above 0x7FFFFFFF are declined. r5 = count - 1
// (64-bit) after the first compare and r6 = the last byte read are reproduced. Reads only.
namespace n_8247B9F0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kMemchr)) [[unlikely]] return false;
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
    b = pgr3crt::R8(base, p0 + i);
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
}  // namespace n_8247B9F0

// sub_824820B0 - strlen: r3 = the byte count before the first 0 (the original reads aligned words and finds the zero
// byte with the 0x7F7F7F7F trick; exact per byte). Reads only; the bytes it reads are within the words of the bytes
// this reads. r8 (scratch) is not reproduced.
namespace n_824820B0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kStrlen)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32;
  uint32_t len = 0;
  while (pgr3crt::R8(base, a + len) != 0) ++len;
  ctx.r3.u64 = len;
  return true;
}
}  // namespace n_824820B0

// sub_8247D398 - wcsstr(r3 = haystack, r4 = needle), 16-bit characters: an empty needle returns r3 unchanged; an empty
// haystack 0; otherwise the first position (before the haystack's terminator) where the whole needle matches, as
// r3 + 2 * offset in 64 bits, else 0. Reads only. r8, r9, r10 (scratch) are not reproduced.
namespace n_8247D398 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kWcsstr)) [[unlikely]] return false;
  const uint32_t nd = ctx.r4.u32, hs = ctx.r3.u32;
  if (pgr3crt::R16(base, nd) == 0) return true;
  for (uint32_t off = 0;; ++off) {
    if (pgr3crt::R16(base, hs + 2u * off) == 0) {
      ctx.r3.s64 = 0;
      return true;
    }
    for (uint32_t i = 0;; ++i) {
      const uint32_t n = pgr3crt::R16(base, nd + 2u * i);
      if (n == 0) {
        ctx.r3.u64 += 2ull * off;
        return true;
      }
      if (pgr3crt::R16(base, hs + 2u * (off + i)) != n) break;
    }
  }
}
}  // namespace n_8247D398

// sub_8247BC98 - wcscmp(r3, r4): the sign of the first difference of the 16-bit characters (-1, 0, 1 as the full 64-bit
// register); the scan ends at the first difference or when b's character is 0. Reads only. r4, r10 (scratch) not
// reproduced.
namespace n_8247BC98 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kWcscmp)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32, b = ctx.r4.u32;
  for (uint32_t i = 0;; ++i) {
    const int32_t ca = int32_t(pgr3crt::R16(base, a + 2u * i)), cb = int32_t(pgr3crt::R16(base, b + 2u * i));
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
}  // namespace n_8247BC98

// sub_8247D478 - strcspn(r3 = string, r4 = set) and sub_8247EEA8 - strspn: the original builds a 256-bit set in the 32
// bytes below r1 (zeroed, then one bit per character of r4, the terminator's bit added in strcspn only) and walks r3;
// r3 = the index of the first character in the set (strcspn; the terminator is in the set) or not in it (strspn). The
// 32 guest bytes at r1 - 32 (the final set) are stored and noted. Declined: the set string or the walked string
// overlapping the stack bytes (the original reads while it writes them). r6-r10, r11 (scratch) are not reproduced.
namespace pgr3crt {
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
  ::banjo::hot::Card(base, sp, 32);
  std::memcpy(::banjo::hot::Raw(base, sp), bits, 32);
  ctx.r3.u64 = i;
  return true;
}
}  // namespace pgr3crt
namespace n_8247D478 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kStrcspn)) [[unlikely]] return false;
  return pgr3crt::SpanSet<true>(ctx, base, s);
}
}  // namespace n_8247D478
namespace n_8247EEA8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kStrspn)) [[unlikely]] return false;
  return pgr3crt::SpanSet<false>(ctx, base, s);
}
}  // namespace n_8247EEA8

// ---------------------------------------------------------------------------------------------------------------------
// Strings (wide) and the ctype table.

// sub_8247BDC8 - wcslen: r3 = the number of 16-bit characters before the first 0 (the original's byte difference
// 2 (len + 1), shifted right by one as a signed 32-bit value, minus 1). r10 = the last character read (0).
namespace n_8247BDC8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kWcslen)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32;
  uint32_t len = 0;
  while (pgr3crt::R16(base, a + 2u * len) != 0) {
    ++len;
    if (len > 0x3FFFFFF0u) [[unlikely]] return false;
  }
  const uint64_t diff = 2ull * (uint64_t(len) + 1u);
  ctx.r3.s64 = int64_t(int32_t(uint32_t(diff)) >> 1) - 1;
  ctx.r10.u64 = 0;
  return true;
}
}  // namespace n_8247BDC8

// sub_8247E650 - wcsncmp: r3, r4 = 16-bit strings, r5 = n (0 gives 0). r3 = a[i] - b[i] (guest-order characters,
// 64-bit difference) at the first position with a[i] == 0 or a difference, else at the n-th. Reads only.
namespace n_8247E650 {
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
}  // namespace n_8247E650

// sub_8247DC10 - wcscpy(r3 = dst, r4 = src): the characters up to and including the terminator are copied one by one
// (r3 is not written). sub_8247DBD8 - wcscat: the same at the end of the destination string. sub_8247EF58 - wcsncat
// (r3 = dst, r4 = src, r5 = n): up to n characters of src and then a terminator (the copied terminator counts as it).
// r10 = the last character loaded / 0 (wcscpy, wcscat, wcsncat), r4 and r5 as the original leaves them are not
// reproduced except r5 of wcsncat. Declined: the written range overlapping the range read (the original reads while it
// writes), ranges that wrap 4 GB or straddle the PC's physical split.
namespace n_8247DC10 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kWcscpy)) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, src = ctx.r4.u32;
  uint32_t k = 0;  // characters including the terminator
  for (;;) {
    ++k;
    if (pgr3crt::R16(base, src + 2u * (k - 1u)) == 0) break;
    if (k > 0x3FFFFFF0u) [[unlikely]] return false;
  }
  const uint32_t kb = 2u * k;
  if (!pgr3crt::Straight(dst, kb) || !pgr3crt::Straight(src, kb)) [[unlikely]] return false;
  if (dst != src && pgr3crt::Overlap(src, kb, dst, kb)) [[unlikely]] return false;
  if (!s.Note(dst, kb)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, kb);
  if (dst != src) std::memcpy(::banjo::hot::Raw(base, dst), ::banjo::hot::Raw(base, src), kb);
  ctx.r10.u64 = 0;
  return true;
}
}  // namespace n_8247DC10
namespace n_8247DBD8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kWcscat)) [[unlikely]] return false;
  uint32_t e = ctx.r3.u32;
  const uint32_t src = ctx.r4.u32;
  uint32_t guard = 0;
  while (pgr3crt::R16(base, e) != 0) {
    e += 2u;
    if (++guard > 0x3FFFFFF0u) [[unlikely]] return false;
  }
  uint32_t k = 0;
  for (;;) {
    ++k;
    if (pgr3crt::R16(base, src + 2u * (k - 1u)) == 0) break;
    if (k > 0x3FFFFFF0u) [[unlikely]] return false;
  }
  const uint32_t kb = 2u * k;
  if (!pgr3crt::Straight(e, kb) || !pgr3crt::Straight(src, kb)) [[unlikely]] return false;
  if (pgr3crt::Overlap(src, kb, e, kb)) [[unlikely]] return false;
  if (!s.Note(e, kb)) [[unlikely]] return true;
  ::banjo::hot::Card(base, e, kb);
  std::memcpy(::banjo::hot::Raw(base, e), ::banjo::hot::Raw(base, src), kb);
  ctx.r10.u64 = 0;
  return true;
}
}  // namespace n_8247DBD8
namespace n_8247EF58 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kWcsncat)) [[unlikely]] return false;
  uint32_t e = ctx.r3.u32;
  const uint32_t src = ctx.r4.u32, n = ctx.r5.u32;
  uint32_t guard = 0;
  while (pgr3crt::R16(base, e) != 0) {
    e += 2u;
    if (++guard > 0x3FFFFFF0u) [[unlikely]] return false;
  }
  uint32_t t = 0;  // characters copied before the source's terminator or n
  while (t < n && pgr3crt::R16(base, src + 2u * t) != 0) {
    ++t;
    if (t > 0x3FFFFFF0u) [[unlikely]] return false;
  }
  const uint32_t w = 2u * (t + 1u);
  if (!pgr3crt::Straight(e, w) || !pgr3crt::Straight(src, w)) [[unlikely]] return false;
  if (pgr3crt::Overlap(src, w, e, w)) [[unlikely]] return false;
  if (!s.Note(e, w)) [[unlikely]] return true;
  ::banjo::hot::Card(base, e, w);
  uint8_t* d = ::banjo::hot::Raw(base, e);
  if (t) std::memcpy(d, ::banjo::hot::Raw(base, src), 2u * t);
  d[2u * t] = 0;
  d[2u * t + 1u] = 0;
  ctx.r10.u64 = 0;
  // the original decrements r5 once for each character it copied; the terminator stored last does not count
  const bool hit_zero = t < n;  // the loop ended on a copied terminator (it copied t + 1 characters, t + 1 decrements)
  ctx.r5.s64 = ctx.r5.s64 - int64_t(hit_zero ? t + 1u : t);
  return true;
}
}  // namespace n_8247EF58

// The ctype table lookups (MSVC's flags: 1 upper, 2 lower, 4 digit, 8 space, 0x80 hex, 0x100 alpha): the table is the
// pointer at 0x82543120 (0x82543058 + 200), indexed by the 32-bit r3 shifted left once; r3 = the halfword & mask; r10 =
// the shifted index.
//   82481058 mask 0x4 (isdigit)  82481078 mask 0x80 (isxdigit)  82481098 mask 0x8 (isspace)
namespace pgr3crt {
template <uint32_t Mask>
[[gnu::always_inline]] inline bool Ctype(PPCContext& __restrict ctx, uint8_t* base) {
  const uint32_t tbl = R32(base, 0x82543058u + 200u);
  const uint32_t idx = ctx.r3.u32 << 1;
  ctx.r10.u64 = idx;
  ctx.r3.u64 = R16(base, idx + tbl) & Mask;
  return true;
}
}  // namespace pgr3crt
#define PGR3_CRT_CTYPE_NATIVE(ADDR, MASK)                                                                                 \
  namespace n_##ADDR {                                                                                                   \
  template <class S>                                                                                                      \
  [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {          \
    if (!PGR3_CRT_ON(pgr3crt::kCtype)) [[unlikely]] return false;                                                         \
    return pgr3crt::Ctype<MASK>(ctx, base);                                                                               \
  }                                                                                                                       \
  }
PGR3_CRT_CTYPE_NATIVE(82481058, 0x4u)
PGR3_CRT_CTYPE_NATIVE(82481078, 0x80u)
PGR3_CRT_CTYPE_NATIVE(82481098, 0x8u)
#undef PGR3_CRT_CTYPE_NATIVE

// sub_82485190 - _chvalidator(c, mask): c + 1 above 256 (unsigned) gives 0; else the locale's ctype table (the pointer at
// [[0x82543138] + 200]) halfword at c << 1, and r4 (r10 = c << 1). sub_8248ED50 - the lead-byte test: the same table at
// (c << 1) & 0x1FE, & 0x8000 (r10 = that index; the original sign-extends the mask: r3 = (halfword & 0xFFFF8000) as a
// u32).
namespace n_82485190 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kCtype)) [[unlikely]] return false;
  if (uint32_t(ctx.r3.u64 + 1u) > 256u) {
    ctx.r3.s64 = 0;
    return true;
  }
  const uint32_t t1 = pgr3crt::R32(base, 0x82540000u + 12600u), t2 = pgr3crt::R32(base, t1 + 200u);
  const uint32_t idx = ctx.r3.u32 << 1;
  ctx.r10.u64 = idx;
  ctx.r3.u64 = uint64_t(pgr3crt::R16(base, t2 + idx)) & ctx.r4.u64;
  return true;
}
}  // namespace n_82485190
namespace n_8248ED50 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kCtype)) [[unlikely]] return false;
  const uint32_t t1 = pgr3crt::R32(base, 0x82540000u + 12600u), t2 = pgr3crt::R32(base, t1 + 200u);
  const uint32_t idx = (ctx.r3.u32 << 1) & 0x1FEu;
  ctx.r10.u64 = idx;
  ctx.r3.u64 = pgr3crt::R16(base, idx + t2) & 0xFFFF8000u;
  return true;
}
}  // namespace n_8248ED50

// sub_8247F258 - the wide-character lower-case map: the character is r3 & 0xFFFF; 0xFFFF returns r3 as it came;
// 'A'..'Z' gets + 32; r3 = the character (16 bits, zero-extended).
namespace n_8247F258 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kTowlower)) [[unlikely]] return false;
  uint32_t c = ctx.r3.u32 & 0xFFFFu;
  if (c == 0xFFFFu) return true;
  if (c >= 65u && c <= 90u) c += 32u;
  ctx.r3.u64 = c & 0xFFFFu;
  return true;
}
}  // namespace n_8247F258

// sub_8248FF18 - the "C" locale's mbtowc(r3 = wchar_t* out (may be 0), r4 = char* (0 gives 0), r5 = byte count (0 gives
// 0)): a 0 byte stores a 0 character (if r3 != 0) and returns 0; any other byte stores it zero-extended as a 16-bit
// character (if r3 != 0) and returns 1. One halfword stored, noted and carded.
namespace n_8248FF18 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kMbtowc)) [[unlikely]] return false;
  if (ctx.r4.u32 == 0 || ctx.r5.u32 == 0) {
    ctx.r3.s64 = 0;
    return true;
  }
  const uint32_t b = pgr3crt::R8(base, ctx.r4.u32);
  const uint32_t dst = ctx.r3.u32;
  if (dst != 0) {
    if (!pgr3crt::Straight(dst, 2)) [[unlikely]] return false;
    if (!s.Note(dst, 2)) [[unlikely]] return true;
    ::banjo::hot::Card(base, dst, 2);
    uint8_t* d = ::banjo::hot::Raw(base, dst);
    d[0] = 0;
    d[1] = uint8_t(b);
  }
  ctx.r3.s64 = b != 0 ? 1 : 0;
  return true;
}
}  // namespace n_8248FF18

// ---------------------------------------------------------------------------------------------------------------------
// Floating point helpers (their stack words are real guest stores).

// sub_82479D68 - _finite(x): stores x at r1 + 16; r3 = 0 when the exponent field is all ones, else 1.
namespace n_82479D68 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kFloatBits)) [[unlikely]] return false;
  const uint32_t slot = ctx.r1.u32 + 16u;
  if (!pgr3crt::Straight(slot, 8)) [[unlikely]] return false;
  const uint64_t x = pgr3crt::B(ctx.f1.f64);
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  pgr3crt::W64(base, slot, x);
  ctx.r3.u64 = ((x >> 48) & 0x7FF0u) != 0x7FF0u ? 1u : 0u;
  return true;
}
}  // namespace n_82479D68

// sub_82479D30 - _copysign(f1, f2): stores f1 at r1 + 16, f2 at r1 + 24, and the result at r1 - 16 (the original first
// stores 0.0 there, then the low word and the high word: the final bytes are the result's). f1 = the bits of f1 with the
// sign of f2; r9 = f1's low word, r10 = the result's high word.
namespace n_82479D30 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kFloatBits)) [[unlikely]] return false;
  const uint32_t a = ctx.r1.u32 + 16u, r = ctx.r1.u32 - 16u;
  if (!pgr3crt::Straight(a, 16) || !pgr3crt::Straight(r, 8)) [[unlikely]] return false;
  const uint64_t x = pgr3crt::B(ctx.f1.f64), y = pgr3crt::B(ctx.f2.f64);
  const uint64_t res = (x & ~pgr3crt::kSign) | (y & pgr3crt::kSign);
  if (!s.Note(a, 16) || !s.Note(r, 8)) [[unlikely]] return true;
  pgr3crt::W64(base, a, x);
  pgr3crt::W64(base, a + 8u, y);
  pgr3crt::W64(base, r, res);
  ctx.r9.u64 = uint32_t(x);
  ctx.r10.u64 = uint32_t(res >> 32);
  ctx.f1.u64 = res;
  return true;
}
}  // namespace n_82479D30

// sub_82480E90 - unsigned 64-bit integer r3 to double by truncation (no rounding: the 53 leading bits): r5 = the count
// of leading zeros (64 for 0) or the biased exponent 1086 - that count, r3 = the double's bits, f1 = the double; the bits
// are stored at r1 - 8 (and read back). 0 gives +0.0.
namespace n_82480E90 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kU64ToDouble)) [[unlikely]] return false;
  const uint32_t slot = ctx.r1.u32 - 8u;
  if (!pgr3crt::Straight(slot, 8)) [[unlikely]] return false;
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
  pgr3crt::W64(base, slot, r3);
  ctx.r5.u64 = r5;
  ctx.r3.u64 = r3;
  ctx.f1.u64 = r3;
  return true;
}
}  // namespace n_82480E90

// sub_82486E80 - round to nearest integer (ties to even) by the 2^52 trick: f4 = 0.0, f5 = 2^52 (both read-only
// constants of the image, 0x821215F0 and 0x821215F8), flush mode off; x == 0 or |x| not below 2^52 (NaN included):
// unchanged; else f6 = |x| and f1 = (x + 2^52) - 2^52 (x > 0) or (x - 2^52) + 2^52 (x < 0), f4 the intermediate.
namespace n_82486E80 {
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
}  // namespace n_82486E80

// The exponent helpers (stack words as stored by the original; hi = the top 16 bits of f1's bits):
//  82484E40 "set exponent": f1 = f1 with its top halfword replaced by (((r4 + 1022) << 4) | (hi & 0x800F)); stores f1 at
//    r1 + 16 and the result at r1 - 16; r10 = hi & 0x800F.
//  82484E68 r3 = (int16)(((hi >> 4) & 0x7FF) - 1022) (frexp's exponent); stores f1 at r1 + 16.
//  82484E80 "add to exponent": top halfword = ((((hi >> 4) & 0x7FF) + r4) << 4 | (hi & 0x800F)) & 0xFFFF; stores f1 at
//    r1 - 8, r1 + 16 and the result at r1 - 16 (r1 - 8 keeps f1); r10 = hi & 0x800F.
//  82484EB8 _fpclass-like: 1 +inf, 2 -inf, 3 quiet NaN, 4 signalling NaN, else 0; stores f1 at r1 + 16; r9 = the low
//    word, r10 = the high word.
namespace n_82484E40 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kFrexpLdexp)) [[unlikely]] return false;
  const uint32_t a = ctx.r1.u32 + 16u, r = ctx.r1.u32 - 16u;
  if (!pgr3crt::Straight(a, 8) || !pgr3crt::Straight(r, 8)) [[unlikely]] return false;
  const uint64_t x = pgr3crt::B(ctx.f1.f64);
  const uint32_t hi = uint32_t(x >> 48);
  const uint32_t nh = ((uint32_t(ctx.r4.u32 + 1022u) << 4) | (hi & 0x800Fu)) & 0xFFFFu;
  const uint64_t res = (uint64_t(nh) << 48) | (x & 0x0000FFFFFFFFFFFFull);
  if (!s.Note(a, 8) || !s.Note(r, 8)) [[unlikely]] return true;
  pgr3crt::W64(base, a, x);
  pgr3crt::W64(base, r, res);
  ctx.r10.u64 = hi & 0x800Fu;
  ctx.f1.u64 = res;
  return true;
}
}  // namespace n_82484E40
namespace n_82484E68 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kFrexpLdexp)) [[unlikely]] return false;
  const uint32_t a = ctx.r1.u32 + 16u;
  if (!pgr3crt::Straight(a, 8)) [[unlikely]] return false;
  const uint64_t x = pgr3crt::B(ctx.f1.f64);
  if (!s.Note(a, 8)) [[unlikely]] return true;
  pgr3crt::W64(base, a, x);
  ctx.r3.s64 = int16_t(int64_t((x >> 52) & 0x7FFu) - 1022);
  return true;
}
}  // namespace n_82484E68
namespace n_82484E80 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kFrexpLdexp)) [[unlikely]] return false;
  const uint32_t a = ctx.r1.u32 + 16u, r = ctx.r1.u32 - 16u;
  if (!pgr3crt::Straight(a, 8) || !pgr3crt::Straight(r, 16)) [[unlikely]] return false;
  const uint64_t x = pgr3crt::B(ctx.f1.f64);
  const uint32_t hi = uint32_t(x >> 48);
  const uint32_t e = (hi >> 4) & 0x7FFu;
  const uint32_t nh = ((uint32_t(e + ctx.r4.u32) << 4) | (hi & 0x800Fu)) & 0xFFFFu;
  const uint64_t res = (uint64_t(nh) << 48) | (x & 0x0000FFFFFFFFFFFFull);
  if (!s.Note(a, 8) || !s.Note(r, 16)) [[unlikely]] return true;
  pgr3crt::W64(base, a, x);
  pgr3crt::W64(base, r, res);
  pgr3crt::W64(base, r + 8u, x);
  ctx.r10.u64 = hi & 0x800Fu;
  ctx.f1.u64 = res;
  return true;
}
}  // namespace n_82484E80
namespace n_82484EB8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kFpClass)) [[unlikely]] return false;
  const uint32_t a = ctx.r1.u32 + 16u;
  if (!pgr3crt::Straight(a, 8)) [[unlikely]] return false;
  const uint64_t x = pgr3crt::B(ctx.f1.f64);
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
  pgr3crt::W64(base, a, x);
  ctx.r9.u64 = lo;
  ctx.r10.u64 = hi;
  ctx.r3.s64 = r;
  return true;
}
}  // namespace n_82484EB8

// sub_82484A28 - an exception-flag word to a status code: bit 0x20 -> 5, else 0x08 -> 1, else 0x04 -> 2, else 0x01 -> 3,
// else (r3 << 1) & 4 (that is: bit 0x02 -> 4, else 0).
namespace n_82484A28 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kStatus)) [[unlikely]] return false;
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
}  // namespace n_82484A28

// sub_82484F40 - frexp(f1, int* r4): stores f1 at r1 + 16, the exponent as a 32-bit word at *r4 and returns the mantissa
// in [0.5, 1) as f1 (zero: exponent 0 and f1 unchanged; a denormal is normalised by shifting its 64-bit mantissa
// left until the lowest exponent bit sets, the exponent counting down from -1021). The stack words at r1 + 16, r1 - 8 and
// r1 - 16 are written as the original leaves them; r9 = the exponent. Declined: *r4 overlapping the stack words
// [r1 - 16, r1 + 24), ranges that wrap or straddle the PC's physical split. r5-r8, r10 (scratch) are not reproduced.
namespace n_82484F40 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kFrexp)) [[unlikely]] return false;
  const uint32_t sp = ctx.r1.u32, out = ctx.r4.u32;
  if (!pgr3crt::Straight(sp - 16u, 40) || !pgr3crt::Straight(out, 4)) [[unlikely]] return false;
  if (pgr3crt::Overlap(out, 4, sp - 16u, 40)) [[unlikely]] return false;
  const uint64_t x = pgr3crt::B(ctx.f1.f64);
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
  pgr3crt::W64(base, sp + 16u, s16);
  if (w8) {
    pgr3crt::W64(base, sp - 8u, m8);
    pgr3crt::W64(base, sp - 16u, m16);
  }
  pgr3crt::W32(base, out, uint32_t(r9));
  ctx.r9.s64 = r9;
  ctx.f1.u64 = f1;
  return true;
}
}  // namespace n_82484F40

// sub_82482778 - r3 = (the double at *r3 >= 0.0) as 1 / 0 (a NaN gives 0); f13 = that double. Reads only.
namespace n_82482778 {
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
}  // namespace n_82482778

// The floating-point status/control word helpers (the original reads the host's rounding mode with
// ctx.fpscr.loadFromHost() and writes it with ctx.fpscr.storeFromGuest(), through a stack word at r1 - 8; the natives
// call the same two and store the same words).
//  82485060 and 824850C4: r3 = the rounding word (0 nearest, 1 zero, 2 up, 3 down); r1 - 8 = it as a 64-bit word.
//  82485030 (r3 = new bits, r4 = mask): the word becomes (old & ~r4) | ((r3 ^ 248) & r4); r3 = old ^ 248; r5, r6 as the
//    original leaves them; r1 - 8 = the new word.
//  82485070: the word becomes old & 4 (r3 = 4); f1 = that.  82485094: old | r3 (r5 = r3 | old); f1 = that.
//  824850B4: the word becomes r3 (its rounding bits); f1 = the word at r1 - 8 with its low half replaced.
namespace n_82485060 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kFpCtl)) [[unlikely]] return false;
  const uint32_t slot = ctx.r1.u32 - 8u;
  if (!pgr3crt::Straight(slot, 8)) [[unlikely]] return false;
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  const uint64_t m = ctx.fpscr.loadFromHost();
  pgr3crt::W64(base, slot, m);
  ctx.r3.u64 = uint32_t(m);
  return true;
}
}  // namespace n_82485060
namespace n_824850C4 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kFpCtl)) [[unlikely]] return false;
  return n_82485060::Native(ctx, base, s);
}
}  // namespace n_824850C4
namespace n_82485030 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kFpCtl)) [[unlikely]] return false;
  const uint32_t slot = ctx.r1.u32 - 8u;
  if (!pgr3crt::Straight(slot, 8)) [[unlikely]] return false;
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  const uint64_t m = uint32_t(ctx.fpscr.loadFromHost());
  const uint64_t r5 = (ctx.r3.u64 ^ 248u) & ctx.r4.u64;
  const uint64_t r6 = (m & ~ctx.r4.u64) | r5;
  pgr3crt::W64(base, slot, uint32_t(r6));
  ctx.r5.u64 = r5;
  ctx.r6.u64 = r6;
  ctx.r3.u64 = m ^ 248u;
  ctx.fpscr.storeFromGuest(uint32_t(r6));
  return true;
}
}  // namespace n_82485030
namespace n_82485070 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kFpCtl)) [[unlikely]] return false;
  const uint32_t slot = ctx.r1.u32 - 8u;
  if (!pgr3crt::Straight(slot, 8)) [[unlikely]] return false;
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  const uint64_t m = uint32_t(ctx.fpscr.loadFromHost());
  const uint64_t r5 = 4u & m;
  pgr3crt::W64(base, slot, uint32_t(r5));
  ctx.r3.u64 = 4;
  ctx.r5.u64 = r5;
  ctx.f1.u64 = uint32_t(r5);
  ctx.fpscr.storeFromGuest(uint32_t(r5));
  return true;
}
}  // namespace n_82485070
namespace n_82485094 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kFpCtl)) [[unlikely]] return false;
  const uint32_t slot = ctx.r1.u32 - 8u;
  if (!pgr3crt::Straight(slot, 8)) [[unlikely]] return false;
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  const uint64_t m = uint32_t(ctx.fpscr.loadFromHost());
  const uint64_t r5 = ctx.r3.u64 | m;
  pgr3crt::W64(base, slot, uint32_t(r5));
  ctx.r5.u64 = r5;
  ctx.f1.u64 = uint32_t(r5);
  ctx.fpscr.storeFromGuest(uint32_t(r5));
  return true;
}
}  // namespace n_82485094
namespace n_824850B4 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kFpCtl)) [[unlikely]] return false;
  const uint32_t slot = ctx.r1.u32 - 8u;
  if (!pgr3crt::Straight(slot, 8)) [[unlikely]] return false;
  if (!s.Note(slot + 4u, 4)) [[unlikely]] return true;
  const uint64_t hi = pgr3crt::R32(base, slot);
  pgr3crt::W32(base, slot + 4u, ctx.r3.u32);
  ctx.f1.u64 = (hi << 32) | ctx.r3.u32;
  ctx.fpscr.storeFromGuest(ctx.r3.u32);
  return true;
}
}  // namespace n_824850B4

// ---------------------------------------------------------------------------------------------------------------------
// Number routines.

// sub_8247D2C8 - the C runtime's integer-to-text core (_itoa / _ultoa): r3 = value (32-bit part), r4 = buffer, r5 = radix,
// r6 = negative flag (r6 as a signed 32-bit int != 0: '-' is stored first and the value negated). The digits (a
// remainder above 9 is 'a' + remainder - 10) are made least significant first, a terminator stored, then the digits
// reversed in place. Final bytes: ['-'] digits(most significant first) 0. Result r3 = 0 (the last quotient). Declined:
// radix below 2 (radix 0 traps, 1 never ends), ranges that wrap or straddle the PC's physical split.
namespace n_8247D2C8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kXtoa)) [[unlikely]] return false;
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
  if (!pgr3crt::Straight(dst, total)) [[unlikely]] return false;
  if (!s.Note(dst, total)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, total);
  uint8_t* d = ::banjo::hot::Raw(base, dst);
  if (neg) *d++ = '-';
  for (uint32_t i = 0; i < nd; ++i) d[i] = digits[nd - 1u - i];
  d[nd] = 0;
  ctx.r3.u64 = 0;
  return true;
}
}  // namespace n_8247D2C8

// sub_8247DA60 - div(r3 = numerator, r4 = denominator) (32-bit signed): r3 = the 64-bit word (quotient << 32) | remainder
// (the original builds the pair at r1 - 16 and loads it back); quotient truncated, remainder = n - q d, and for a negative
// numerator with a positive remainder one more and the denominator less (never happens with truncation: kept as the
// original's code). Stores both words at r1 - 16 and r1 - 12. Declined: the denominator 0 and INT_MIN / -1 (the original
// traps there), and a stack word range that wraps or straddles the PC's physical split. r8-r10 as the original leaves them.
namespace n_8247DA60 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kDiv)) [[unlikely]] return false;
  const int32_t n = ctx.r3.s32, d = ctx.r4.s32;
  if (d == 0 || (ctx.r3.u32 == 0x80000000u && d == -1)) [[unlikely]] return false;
  const uint32_t slot = ctx.r1.u32 - 16u;
  if (!pgr3crt::Straight(slot, 8)) [[unlikely]] return false;
  const uint32_t q0 = uint32_t(n / d);
  const uint64_t prod = uint64_t(int64_t(int32_t(q0)) * int64_t(d));
  uint64_t r10 = q0;
  uint64_t r11 = ctx.r3.u64 - prod;
  const uint64_t r8 = ctx.r4.u64 & ~uint64_t(int64_t(__builtin_rotateleft32(ctx.r3.u32, 1)) - 1);
  if (n < 0 && int32_t(uint32_t(r11)) > 0) {
    r10 = r10 + 1;
    r11 = r11 - ctx.r4.u64;
  }
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  pgr3crt::W64(base, slot, (uint64_t(uint32_t(r10)) << 32) | uint32_t(r11));
  ctx.r3.u64 = (uint64_t(uint32_t(r10)) << 32) | uint32_t(r11);
  ctx.r8.u64 = r8;
  ctx.r9.u64 = prod;
  ctx.r10.u64 = r10;
  return true;
}
}  // namespace n_8247DA60

// ---------------------------------------------------------------------------------------------------------------------
// Small tables and words.

// sub_8247F8D8 - the operating-system error number to errno map: the 45 (key, value) word pairs at 0x82542A48 are
// searched for r3 (32-bit); a hit gives the value; else 19..36 give 13, 188..202 give 8, anything else 22. Reads only.
namespace n_8247F8D8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kMisc)) [[unlikely]] return false;
  constexpr uint32_t kTable = 0x82540000u + 10824u;
  const uint32_t key = ctx.r3.u32;
  for (uint32_t i = 0; i < 45; ++i) {
    if (pgr3crt::R32(base, kTable + 8u * i) == key) {
      ctx.r3.u64 = pgr3crt::R32(base, kTable + 8u * i + 4u);
      return true;
    }
  }
  if (uint32_t(ctx.r3.u64 - 19u) <= 17u)
    ctx.r3.s64 = 13;
  else
    ctx.r3.s64 = (uint32_t(ctx.r3.u64 - 188u) <= 14u) ? 8 : 22;
  return true;
}
}  // namespace n_8247F8D8

// sub_8247E2E0 - the word at 0x825429F4 is replaced by (old & ~r4) | (r3 & r4) and the old word returned in r3 (r8, r9,
// r10 as the original leaves them). One 32-bit word stored, noted and carded.
namespace n_8247E2E0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kMisc)) [[unlikely]] return false;
  constexpr uint32_t kWord = 0x82540000u + 10740u;
  if (!pgr3crt::Straight(kWord, 4)) [[unlikely]] return false;
  const uint64_t old = pgr3crt::R32(base, kWord);
  const uint64_t r9 = ctx.r3.u64 & ctx.r4.u64, r8 = old & ~ctx.r4.u64;
  if (!s.Note(kWord, 4)) [[unlikely]] return true;
  ::banjo::hot::Card(base, kWord, 4);
  pgr3crt::W32(base, kWord, uint32_t(r8 | r9));
  ctx.r10.s64 = int64_t(int32_t(0x82540000u));  // lis r10,-32172
  ctx.r9.u64 = r9;
  ctx.r8.u64 = r8;
  ctx.r3.u64 = old;
  return true;
}
}  // namespace n_8247E2E0

// sub_8247DC30 - r3 = the address 0x825429F0 (a "C" locale name) when r4 is 0, or points to "" or to "C"; else 0. Reads
// only.
namespace n_8247DC30 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kMisc)) [[unlikely]] return false;
  const uint32_t p = ctx.r4.u32;
  bool c_locale = (p == 0);
  if (!c_locale) {
    const uint32_t b = pgr3crt::R8(base, p);
    if (b == 0)
      c_locale = true;
    else if (b == 67u && pgr3crt::R8(base, p + 1u) == 0)
      c_locale = true;
  }
  ctx.r3.s64 = c_locale ? int64_t(int32_t(0x82540000u + 10736u)) : 0;
  return true;
}
}  // namespace n_8247DC30

// ---------------------------------------------------------------------------------------------------------------------
// The "secure" string routines (strcat_s, wcscpy_s, wcscat_s, strncpy_s, wcsncpy_s, wcsncat_s, a null-checked _wcsicmp
// and _strnicmp). Each of them has a stack frame of its own: before anything else it stores the link register at r1 - 8,
// a never-written local r31 (0) at r1 - 16 and the back chain (r1) at r1 - 96, then checks its arguments and, on any
// invalid argument or a destination that is too small, calls the errno / invalid-parameter functions. The natives take
// the success paths only (and the truncation result 80 of the _TRUNCATE forms): where the original would call (null
// pointers, size 0, no room) they decline before writing anything. The three frame stores are made exactly as the
// generated code makes them (through REX_DEAD_LR_SAVE / REX_DEAD_SAVE / REX_CHAIN_STORE where the build defines them,
// so a build that leaves them out leaves them out here too).
namespace pgr3crt {
struct FramePlan {
  bool lr = false, nv = false, chain = false;
};
template <bool Nv>
[[gnu::always_inline]] inline FramePlan PlanFrame() {
  FramePlan p;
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
  return (!p.lr || s.Note(r1 - 8u, 4)) && (!p.nv || s.Note(r1 - 16u, 8)) && (!p.chain || s.Note(r1 - 96u, 4));
}
[[gnu::always_inline]] inline void FrameWrite(const FramePlan& p, uint8_t* base, const PPCContext& ctx) {
  const uint32_t r1 = ctx.r1.u32;
  if (p.lr) W32(base, r1 - 8u, uint32_t(ctx.lr));
  if (p.nv) W64(base, r1 - 16u, 0);
  if (p.chain) W32(base, r1 - 96u, r1);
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
}  // namespace pgr3crt

// wcscpy_s(r3 = dst, r4 = size in characters, r5 = src) 8247BCE0: success (r3 = 0) when dst, src and size are valid and the
// source with its terminator fits; the characters up to and including the terminator are copied.
namespace n_8247BCE0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kSecure)) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, size = ctx.r4.u32, src = ctx.r5.u32;
  if (dst == 0 || size == 0 || src == 0 || size > pgr3crt::kLimit) [[unlikely]] return false;
  const uint32_t t = pgr3crt::Len<2>(base, src, size);  // terminator index (< size) or size + 1
  if (t >= size) [[unlikely]] return false;
  const auto plan = pgr3crt::PlanFrame<true>();
  if (!pgr3crt::SecureWrite<2>(ctx, base, s, plan, dst, src, t + 1u, 0)) [[unlikely]] return false;
  PGR3_DEAD_DEF(r3, ctx.r3.u64 = 0);  // (dead in the original: its callers do not read it)
  return true;
}
}  // namespace n_8247BCE0

// wcscat_s(r3 = dst, r4 = size, r5 = src) 8247F140 and strcat_s 8247E538 (bytes): the destination's terminator is looked for
// inside size; the source with its terminator is appended when it fits (e + t + 1 <= size); r3 = 0.
namespace pgr3crt {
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
}  // namespace pgr3crt
namespace n_8247F140 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kSecure)) [[unlikely]] return false;
  return pgr3crt::CatS<2>(ctx, base, s);
}
}  // namespace n_8247F140
namespace n_8247E538 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kSecure)) [[unlikely]] return false;
  return pgr3crt::CatS<1>(ctx, base, s);
}
}  // namespace n_8247E538

// wcsncpy_s(r3 = dst, r4 = size, r5 = src, r6 = count) 8247E6A0 and strncpy_s 8247C368 (bytes). count 0: a terminator is stored
// at dst (r3 = 0; dst 0 with size 0 and count 0 does nothing); count -1 (_TRUNCATE): the source is copied with its
// terminator when it fits, else size - 1 characters and a terminator (r3 = 80); otherwise n = min(strlen(src), count)
// characters and a terminator when size > n (r3 = 0). Everything else (null dst or src, size 0, no room) is declined.
namespace pgr3crt {
template <int W, class S>
[[gnu::always_inline]] inline bool NcpyS(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  const uint32_t dst = ctx.r3.u32, size = ctx.r4.u32, src = ctx.r5.u32, count = ctx.r6.u32;
  if (size > kLimit) [[unlikely]] return false;
  const auto plan = PlanFrame<true>();
  if (dst == 0) {
    if (count != 0 || size != 0) [[unlikely]] return false;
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
}  // namespace pgr3crt
namespace n_8247E6A0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kSecure)) [[unlikely]] return false;
  return pgr3crt::NcpyS<2>(ctx, base, s);
}
}  // namespace n_8247E6A0
namespace n_8247C368 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kSecure)) [[unlikely]] return false;
  return pgr3crt::NcpyS<1>(ctx, base, s);
}
}  // namespace n_8247C368

// wcsncat_s(r3 = dst, r4 = size, r5 = src, r6 = count) 8247EFA8: the destination's terminator is looked for inside size
// (e, room = size - e); count 0: a terminator at dst + e; count -1: the source with its terminator when it fits in the
// room, else room - 1 characters and a terminator at dst[size - 1] (r3 = 80); otherwise n = min(strlen(src), count)
// characters and a terminator when room > n. Everything else is declined.
namespace n_8247EFA8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kSecure)) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, size = ctx.r4.u32, src = ctx.r5.u32, count = ctx.r6.u32;
  if (dst == 0 || size == 0 || size > pgr3crt::kLimit) [[unlikely]] return false;
  if (count != 0 && src == 0) [[unlikely]] return false;
  const uint32_t e = pgr3crt::Len<2>(base, dst, size);
  if (e >= size) [[unlikely]] return false;
  const uint32_t room = size - e;
  uint32_t units, zeros = 1, reads = 0;
  uint64_t result = 0;
  if (count == 0) {
    units = 0;
  } else if (ctx.r6.s32 == -1) {
    const uint32_t t = pgr3crt::Len<2>(base, src, room);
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
    const uint32_t t = pgr3crt::Len<2>(base, src, lim);
    const uint32_t n = t < lim ? t : lim;
    if (n >= room) [[unlikely]] return false;
    units = n;
    reads = t < lim ? t + 1u : n;
  }
  const auto plan = pgr3crt::PlanFrame<true>();
  if (!pgr3crt::SecureWrite<2>(ctx, base, s, plan, dst + 2u * e, src, units, zeros, reads)) [[unlikely]] return false;
  PGR3_DEAD_DEF(r3, ctx.r3.u64 = result);  // (dead in the original: its callers do not read it)
  return true;
}
}  // namespace n_8247EFA8

// _wcsicmp(r3 = a, r4 = b) 82482350 with its null checks: both strings walked in step with 'A'..'Z' lowered; the walk ends at
// a's lowered character 0 or a difference; r3 = lowered a - lowered b (64-bit). Null pointers are declined. Reads
// only (and the frame stores: the link register and the back chain).
namespace n_82482350 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kSecure)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32, b = ctx.r4.u32;
  if (a == 0 || b == 0) [[unlikely]] return false;
  uint32_t la, lb;
  for (uint32_t i = 0;; ++i) {
    uint32_t ca = pgr3crt::R16(base, a + 2u * i), cb = pgr3crt::R16(base, b + 2u * i);
    la = (ca >= 65u && ca <= 90u) ? ca + 32u : ca;
    lb = (cb >= 65u && cb <= 90u) ? cb + 32u : cb;
    if (la == 0 || la != lb) break;
  }
  const auto plan = pgr3crt::PlanFrame<false>();
  const uint32_t r1 = ctx.r1.u32;
  if (!pgr3crt::Straight(r1 - 96u, 96)) [[unlikely]] return false;
  if (!pgr3crt::FrameNote(plan, r1, s)) [[unlikely]] return true;
  pgr3crt::FrameWrite(plan, base, ctx);
  ctx.r3.u64 = uint64_t(la) - uint64_t(lb);
  return true;
}
}  // namespace n_82482350

// _strnicmp(r3 = a, r4 = b, r5 = n) with null checks, 82482570: null a or b, n 0 aside (0 gives 0 as in 82482510) and n above
// 0x7FFFFFFF are declined; otherwise the compare of 82482510 (see n_82482510); the frame stores as above.
namespace n_82482570 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kSecure)) [[unlikely]] return false;
  if (ctx.r3.u32 == 0 || ctx.r4.u32 == 0 || ctx.r5.u32 > 0x7FFFFFFFu) [[unlikely]] return false;
  const auto plan = pgr3crt::PlanFrame<true>();
  const uint32_t r1 = ctx.r1.u32;
  if (!pgr3crt::Straight(r1 - 96u, 96)) [[unlikely]] return false;
  if (!pgr3crt::FrameNote(plan, r1, s)) [[unlikely]] return true;
  pgr3crt::FrameWrite(plan, base, ctx);
  uint32_t n = ctx.r5.u32, a = ctx.r3.u32, b = ctx.r4.u32;
  if (n == 0) {
    ctx.r3.s64 = 0;
    return true;
  }
  for (;;) {
    uint64_t c1 = pgr3crt::R8(base, a++), c2 = pgr3crt::R8(base, b++);
    if (uint32_t(c1 - 65u) <= 25u) c1 += 32;
    if (uint32_t(c2 - 65u) <= 25u) c2 += 32;
    if (--n == 0 || c1 == 0 || c1 != c2) {
      ctx.r3.u64 = c1 - c2;
      return true;
    }
  }
}
}  // namespace n_82482570

// ---------------------------------------------------------------------------------------------------------------------
// The rounding wrappers (the two console-sampled functions of the area): a stack frame, the floating-point rounding
// word changed with 82485030, 82486E80 (round to nearest even), the word put back. 8247E430 (the global word at
// 0x825429FC, a result that is 0 when the rounded value is a zero other than x) and 82480158 (the word at 0x82542E38).
// Both call error handlers for an infinite or NaN argument: declined. For a finite argument the paths with calls cannot
// be reached (the old word's bit 3 is always set after the first 82485030: its result is (rounding word 0..3) ^ 248), so
// the natives run the rest exactly by calling the natives of 82485030 and 82486E80 with the frame's r1; the frame
// stores (lr, the unwritten locals r30 (8247E430), r31 and f31 as zeros, the back chain) are made as the generated code
// makes them (see the secure routines above) and f1 is stored at r1 + 16.
namespace pgr3crt {
template <bool Wrap430, class S>
[[gnu::always_inline]] inline bool RintWrap(PPCContext& __restrict ctx, uint8_t* base, S& s, uint32_t word_addr) {
  const uint32_t r1 = ctx.r1.u32;
  const uint64_t x = B(ctx.f1.f64);
  if (((x >> 48) & 0x7FF0u) == 0x7FF0u) [[unlikely]] return false;
  if (!Straight(r1 - 120u, 144) || !Straight(word_addr, 4)) [[unlikely]] return false;
  bool lr = false, nv = false, chain = false;
#ifdef REX_DEAD_LR_SAVE
  REX_DEAD_LR_SAVE(lr = true);
#else
  lr = true;
#endif
#ifdef REX_DEAD_SAVE
  REX_DEAD_SAVE(nv = true);
#else
  nv = true;
#endif
#ifdef REX_CHAIN_STORE
  REX_CHAIN_STORE(chain = true);
#else
  chain = true;
#endif
  // 8247E430: r30 at -24, r31 at -16, f31 at -32 (one block of 24 bytes from -32 .. -9 minus nothing: three words);
  // 82480158: r31 at -16, f31 at -24 (two words).
  const uint32_t nv_lo = Wrap430 ? r1 - 32u : r1 - 24u;
  const uint32_t nv_n = Wrap430 ? 24u : 16u;
  if ((lr && !s.Note(r1 - 8u, 4)) || (nv && !s.Note(nv_lo, nv_n)) || (chain && !s.Note(r1 - 112u, 4)) || !s.Note(r1 + 16u, 8))
    [[unlikely]] return true;
  if (lr) W32(base, r1 - 8u, uint32_t(ctx.lr));
  if (nv) for (uint32_t o = 0; o < nv_n; o += 8) W64(base, nv_lo + o, 0);
  if (chain) W32(base, r1 - 112u, r1);
  W64(base, r1 + 16u, x);
  // the mask word of 82485030 and the new rounding bits
  const uint64_t mask = uint64_t(int64_t(int32_t(0xC007FEFFu)));  // lis r11,-16377; ori r11,r11,65279 (sign-extended)
  ctx.r1.u32 = r1 - 112u;
  ctx.r3.u64 = R32(base, word_addr);
  ctx.r4.u64 = mask;
  n_82485030::Native(ctx, base, s);
  if (s.Stopped()) { ctx.r1.u32 = r1; return true; }
  const uint64_t r31 = ctx.r3.u64;
  double f31 = ctx.f1.f64;  // f1 as it came (the original's fmr f1,f31 changes nothing)
  n_82486E80::Native(ctx, base, s);
  ctx.f2.f64 = ctx.f1.f64;
  PPCCRRegister cr6{};
  cr6.compare(ctx.f2.f64, f31);
  if (!cr6.eq) {
    if (Wrap430) {
      cr6.compare(ctx.f2.f64, 0.0);
      if (cr6.eq) ctx.f2.f64 = 0.0;
    }
    f31 = ctx.f2.f64;  // (r31 & 8 is always set here)
  }
  ctx.r4.u64 = mask;
  ctx.r3.u64 = r31;
  n_82485030::Native(ctx, base, s);
  ctx.r1.u32 = r1;
  if (s.Stopped()) return true;
  ctx.f1.f64 = f31;
  return true;
}
}  // namespace pgr3crt

namespace n_8247E430 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kRintWrap)) [[unlikely]] return false;
  return pgr3crt::RintWrap<true>(ctx, base, s, 0x82540000u + 10748u);
}
}  // namespace n_8247E430
namespace n_82480158 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kRintWrap)) [[unlikely]] return false;
  return pgr3crt::RintWrap<false>(ctx, base, s, 0x82540000u + 11832u);
}
}  // namespace n_82480158

// sub_82479D88 - _fpclass(f1) (the x86 class bits): a frame of 96 bytes (lr at r1 - 8 and the back chain at r1 - 96 stored),
// f1 stored at r1 + 16; an exponent of all ones calls 82484EB8, which stores f1 once more (at r1 - 80) and gives +inf 0x200,
// -inf 4, quiet NaN 2, signalling NaN 1; a zero gives 64 (positive) or 0x100000000 (negative; the original's 64-bit
// arithmetic on 0xFFFFFFE0); a denormal 128 or 0xFFFFFFF100000010; a normal number 256 or 0xFFFFFFF900000008. The negative
// results keep the original's odd upper halves. r3 only is reproduced (r9, r10 hold the callee's words).
namespace n_82479D88 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_CRT_ON(pgr3crt::kFpClass)) [[unlikely]] return false;
  const uint32_t r1 = ctx.r1.u32;
  if (!pgr3crt::Straight(r1 - 96u, 120)) [[unlikely]] return false;
  const uint64_t x = pgr3crt::B(ctx.f1.f64);
  const uint32_t hi16 = uint32_t(x >> 48), hi = uint32_t(x >> 32), lo = uint32_t(x);
  const uint32_t ex = hi16 & 0x7FF0u;
  const uint64_t sgn = (hi16 & 0x8000u) ? ~0ull : 0ull;  // subfic r11,r11,0 / subfe r11,r11,r11
  uint64_t r3;
  bool callee = false;
  if (ex == 0x7FF0u) {
    callee = true;
    if (hi == 0x7FF00000u && lo == 0)
      r3 = 512;
    else if (hi == 0xFFF00000u && lo == 0)
      r3 = 4;
    else
      r3 = ((((hi >> 16) & 0x7FF8u) == 0x7FF8u)) ? 2 : 1;  // 82484EB8 gives 3 (quiet) or 4 (signalling)
  } else if (ex == 0 && ((hi & 0xFFFFFu) != 0 || lo != 0)) {  // a denormal
    uint64_t r11 = sgn & 0xFFFFFFF0u;
    r11 = __builtin_rotateleft64(uint32_t(r11) | (r11 << 32), 0) & 0xFFFFFFFFFFFFFF9Full;
    r3 = r11 + 128;
  } else {
    PPCCRRegister cr6{};
    rex::ppc::CompareAnyMode(cr6, ctx.f1.f64, 0.0);
    if (cr6.eq) {  // +0 or -0
      r3 = (sgn & 0xFFFFFFE0u) + 64;
    } else {
      uint64_t r11 = sgn & 0xFFFFFFF8u;
      r11 = __builtin_rotateleft64(uint32_t(r11) | (r11 << 32), 0) & 0xFFFFFFFFFFFFFF0Full;
      r3 = r11 + 256;
    }
  }
  const auto plan = pgr3crt::PlanFrame<false>();
  if (!pgr3crt::FrameNote(plan, r1, s) || !s.Note(r1 + 16u, 8) || (callee && !s.Note(r1 - 80u, 8))) [[unlikely]] return true;
  pgr3crt::FrameWrite(plan, base, ctx);
  pgr3crt::W64(base, r1 + 16u, x);
  if (callee) pgr3crt::W64(base, r1 - 80u, x);
  ctx.r3.u64 = r3;
  return true;
}
}  // namespace n_82479D88

}  // namespace banjo::hand
