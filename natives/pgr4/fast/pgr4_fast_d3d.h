// Project Gotham Racing 4 (XDK 2.0.6132, title 4D5307F9): SPEED rewrites of system-layer / Direct3D-side library natives.
// See notes.md (per function: what it is, how often it runs, what was cut, the counters, the tests).
//
// Every native here is EXACT (same guest bytes, same store-card marks, the registers its hand_lines.txt line names) for every
// input it accepts; an input it does not reproduce makes it return false BEFORE anything is written or changed (the recompiled
// function then runs). Form: namespace banjo::hand::n_<ADDRESS>, template <class S> bool Native(PPCContext&, uint8_t*, S&),
// s.Note(addr, len) before each store, `if (!s.Note(..)) return true;`. Include after the generated pch.
//
// The switch of the A/B: PGR4_FAST_ON(bit) (default true); a native whose function has no native today returns false when its
// bit is off. Bits: 32 = the LZX-style decompressor of 826BD9D0's tree (826C0818, 826C04A0 and the helpers below), 33 = 826A4EA0 ...
// (see notes.md). Counters: PGR4_FAST_STAT(k), default ((void)0): k = 100 * bit + 0 calls taken, 100 * bit + n the n-th decline.
//
// What is NOT written, by design (as the 28 natives of pgr4_sdk_d3d_natives.h): the words the original keeps below the caller's
// r1 (millicode register saves, spills read back at once). The volatile scratch registers are not reproduced; hand_lines.txt
// names the registers a native sets (exact=).
#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <rex/ppc/diet_ops.h>

#include <rex/ppc/context.h>
#include <simde/x86/sse2.h>
#include <simde/x86/sse4.1.h>
#include "cpu/banjo_hot_common.h"

#ifndef PGR4_FAST_ON
#define PGR4_FAST_ON(bit) true
#endif
#ifndef PGR4_FAST_STAT
#define PGR4_FAST_STAT(k) ((void)0)
#endif

namespace banjo::hand {

namespace pgr4_fast_d3d {

using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
using s32 = int32_t;

[[gnu::always_inline]] inline u32 Ld32(u8* base, u32 a) {
  u32 v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline u32 Ld8(u8* base, u32 a) { return *::banjo::hot::Raw(base, a); }
[[gnu::always_inline]] inline void St32(u8* base, u32 a, u32 v) {
  v = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 4);
}
[[gnu::always_inline]] inline void St8(u8* base, u32 a, u32 v) { *::banjo::hot::Raw(base, a) = u8(v); }
// The store card of one store: the page of its FIRST byte only (the original's REX_CARD(ea)).
[[gnu::always_inline]] inline void Card1(u8* base, u32 a) { ::banjo::hot::Card(base, a, 1); }
// The cards of the pages a run of stores touches, one call of the single-store rule per page (what the original's per-store
// cards come to: every page of the run holds the first byte of some store). Not Card(a, n): for more than two pages that is the
// range marker, which also marks pages the single-store rule leaves alone.
[[gnu::always_inline]] inline void CardRun(u8* base, u32 a, u32 n) {
  if (!n) return;
  const u32 f = a >> 12, l = u32((u64(a) + n - 1) >> 12);
  Card1(base, a);
  for (u32 pg = f + 1; pg <= l; pg++) Card1(base, pg << 12);
}
[[gnu::always_inline]] inline void Sc32(u8* base, u32 a, u32 v) {
  St32(base, a, v);
  Card1(base, a);
}
[[gnu::always_inline]] inline void Sc8(u8* base, u32 a, u32 v) {
  St8(base, a, v);
  Card1(base, a);
}
// [a, a + n) is one stretch of host memory (no wrap round 4 GB, not across the physical-view boundary). n >= 1.
[[gnu::always_inline]] inline bool Straight(u32 a, u64 n) {
  if (u64(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(u32(a + n - 1u));
}
// [a, a + an) and [b, b + bn) share a byte (both Straight).
[[gnu::always_inline]] inline bool Overlap(u32 a, u64 an, u32 b, u64 bn) { return u64(a) < u64(b) + bn && u64(b) < u64(a) + an; }

// ------------------------------------------------------------------------------------------------------------------------
// 826C0818 / 826C04A0: the symbol loops of the LZX-style decompressor of XMemDecompress (826BD9D0's tree, the thread that loads
// the game's data). See notes.md. The state the original keeps in registers (bit buffer, bit count, input pointer, the three
// recent offsets) lives in host locals here and is written back where the original writes it.
// ------------------------------------------------------------------------------------------------------------------------
namespace lzx {
// The decoder object is 12304 bytes (826BCD70 puts the window right behind it: P = object + 12304); its tables are read in place.
constexpr u32 kObjSize = 12304;

// PowerPC slw / srw: the low six bits of the count, 32 or more gives zero.
[[gnu::always_inline]] inline u32 slw(u32 x, u32 n) { return (n & 0x20u) ? 0u : x << (n & 31u); }
[[gnu::always_inline]] inline u32 srw(u32 x, u32 n) { return (n & 0x20u) ? 0u : x >> (n & 31u); }
[[gnu::always_inline]] inline int rd16s(const u8* p) {
  u16 v;
  std::memcpy(&v, p, 2);
  return int(int16_t(__builtin_bswap16(v)));
}
[[gnu::always_inline]] inline u32 rd32(const u8* p) {
  u32 v;
  std::memcpy(&v, p, 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline void wr32(u8* p, u32 v) {
  v = __builtin_bswap32(v);
  std::memcpy(p, &v, 4);
}

// Forward byte copy dst[i] = src[i] (i = 0 .. n - 1) as the original's byte loop or its 16-byte chunks make it (the same bytes in
// every overlap case). n >= 1.
[[gnu::always_inline]] inline void FwdCopy(u8* d, const u8* sp, u32 n) {
  const std::ptrdiff_t dist = d - sp;
  if (dist >= std::ptrdiff_t(n) || dist <= -std::ptrdiff_t(n)) {  // disjoint
    if (n <= 16) {
      if (n >= 8) {
        u64 a, b;
        std::memcpy(&a, sp, 8);
        std::memcpy(&b, sp + n - 8, 8);
        std::memcpy(d, &a, 8);
        std::memcpy(d + n - 8, &b, 8);
      } else if (n >= 4) {
        u32 a, b;
        std::memcpy(&a, sp, 4);
        std::memcpy(&b, sp + n - 4, 4);
        std::memcpy(d, &a, 4);
        std::memcpy(d + n - 4, &b, 4);
      } else if (n >= 2) {
        u16 a, b;
        std::memcpy(&a, sp, 2);
        std::memcpy(&b, sp + n - 2, 2);
        std::memcpy(d, &a, 2);
        std::memcpy(d + n - 2, &b, 2);
      } else {
        *d = *sp;
      }
      return;
    }
    u8 t[16];
    u32 i = 0;
    for (; i + 16 < n; i += 16) {
      std::memcpy(t, sp + i, 16);
      std::memcpy(d + i, t, 16);
    }
    std::memcpy(t, sp + n - 16, 16);
    std::memcpy(d + n - 16, t, 16);
    return;
  }
  if (dist > 0 && dist < 16) {  // the source runs into the bytes being written: a repeating pattern of period dist
    if (n <= 16 || dist == 1) {
      if (dist == 1) {
        std::memset(d, *sp, n);
      } else {
        for (u32 i = 0; i < n; i++) d[i] = sp[i];
      }
      return;
    }
    u32 k = u32(dist);
    for (u32 i = 0; i < k; i++) d[i] = sp[i];
    while (k < n) {
      const u32 m = (n - k) < k ? (n - k) : k;
      std::memcpy(d + k, d, m);
      k += m;
    }
    return;
  }
  // overlapping with dist >= 16 (the source behind the destination) or dist < 0 (the source ahead of it): chunks of 16 read
  // before they are written give the byte loop's bytes.
  u8 t[16];
  u32 i = 0;
  for (; i + 16 <= n; i += 16) {
    std::memcpy(t, sp + i, 16);
    std::memcpy(d + i, t, 16);
  }
  if (dist >= 16 && i < n) {  // the last 16 bytes again: they read what the chunks already wrote, the same bytes
    std::memcpy(t, sp + n - 16, 16);
    std::memcpy(d + n - 16, t, 16);
    return;
  }
  for (; i < n; i++) d[i] = sp[i];
}

}  // namespace lzx

// Mirror: false = 826C0818 (the window is past its first 257 bytes), true = 826C04A0 (the first 257 bytes, mirrored behind the window).
template <bool Mirror, class S>
[[gnu::always_inline]] inline bool LzxLoop(PPCContext& __restrict ctx, u8* base, S& s) {
  using namespace lzx;
  constexpr unsigned kBit = Mirror ? 42 : 32;
  const u32 obj = ctx.r3.u32;
  const u32 pos0 = ctx.r4.u32;
  const u32 endv = pos0 + ctx.r5.u32;  // the low word of r28 / r26
  if (!Straight(obj, 12700)) [[unlikely]] {
    PGR4_FAST_STAT(kBit * 100 + 1);
    return false;
  }
  u8* const T = ::banjo::hot::Raw(base, obj);
  const u32 P = rd32(T + 0);                // r29 / r30: the window buffer
  const u32 M = Mirror ? rd32(T + 4) : 0u;  // the mirror displacement
  const u32 mask = rd32(T + 8);
  u32 acc = rd32(T + 11952);                   // r10
  int cnt = int(int8_t(T[11956]));             // r9 (low byte; only its low byte is ever used)
  const u32 ip0 = rd32(T + 11012);             // r30 / r31
  const u32 inend = rd32(T + 11016);
  u32 R0 = rd32(T + 12), R1 = rd32(T + 16), R2 = rd32(T + 20);
  const u32 room = inend > ip0 ? inend - ip0 : 0u;  // the pointer is below the end while io < room
  const bool run = s32(pos0) < s32(endv);
  u8* Pn = nullptr;
  u8* Mn = nullptr;
  const u8* in = nullptr;
  if (run) {
    // the output: [P, P + max(end, mask) + slack), the mirror [P + M, ...): host stretches, clear of the object
    if (s32(pos0) < 0 || s32(endv) > 0x01000000 || mask > 0x01000000u) [[unlikely]] {
      PGR4_FAST_STAT(kBit * 100 + 2);
      return false;
    }
    const u64 span = u64(u32(endv) > mask ? endv : mask) + 0x8200u;
    if (!Straight(P, span) || Overlap(P, span, obj, kObjSize)) [[unlikely]] {
      PGR4_FAST_STAT(kBit * 100 + 3);
      return false;
    }
    if (Mirror) {
      const u32 Ma = P + M;
      if (!Straight(Ma, span) || Overlap(Ma, span, obj, kObjSize)) [[unlikely]] {
        PGR4_FAST_STAT(kBit * 100 + 3);
        return false;
      }
      Mn = ::banjo::hot::Raw(base, Ma);
    }
    if (room != 0u && (room > 0x08000000u || !Straight(ip0, u64(room) + 64u))) [[unlikely]] {
      PGR4_FAST_STAT(kBit * 100 + 4);
      return false;
    }
    Pn = ::banjo::hot::Raw(base, P);
    in = ::banjo::hot::Raw(base, ip0);
  }
  PGR4_FAST_STAT(kBit * 100);
  const u8* const t24 = T + 24;      // the main decoding table (1,024 halfwords)
  const u8* const t2072 = T + 2072;  // the length decoding table (256 halfwords)
  const u8* const len1 = T + 2584;   // the main code lengths
  const u8* const len2 = T + 3256;   // the length codes' lengths
  const u8* const t3644 = T + 3644;  // the main tree
  const u8* const t9020 = T + 9020;  // the length tree
  const u8* const Tm = T;
  u32 pos = pos0;
  u32 io = 0;       // input bytes taken (the pointer is ip0 + io)
  u32 wr = 0;       // bit k: the recent-offset word k (at obj + 12 + 4k) was stored
  u32 hi = pos0;    // the highest byte address (relative to P) a store reached, plus one, for the store cards
  bool error = false;

  auto refill = [&]() __attribute__((always_inline)) {  // cnt <= 0: take 16 bits
    const u32 w = u32(in[io]) | (u32(in[io + 1]) << 8);
    io += 2;
    acc |= slw(w, u32(-cnt));
    cnt = int(int8_t(cnt + 16));
  };
  auto consume = [&](u32 len) __attribute__((always_inline)) {
    cnt = int(int8_t(cnt - int(len)));
    acc = slw(acc, len);
    if (cnt <= 0) refill();
  };

  if (run) {
    do {
      // the symbol of the main tree
      int e = lzx::rd16s(t24 + 2 * size_t(acc >> 22));
      if (e < 0) {
        u32 m = 0x200000u;
        do {
          const u32 bit = (acc & m) ? 1u : 0u;
          e = lzx::rd16s(t3644 + 2 * size_t(bit - 2u * u32(e)));
          m >>= 1;
        } while (e < 0);
      }
      if (io >= room) [[unlikely]] {
        error = true;
        break;
      }
      consume(len1[e]);
      if (e < 256) {  // a literal
        if (!s.Note(P + pos, 1)) [[unlikely]] return true;
        Pn[pos] = u8(e);
        if (Mirror) {
          if (!s.Note(P + M + pos, 1)) [[unlikely]] return true;
          Mn[pos] = u8(e);
          Card1(base, P + M + pos);
        }
        pos++;
        continue;
      }
      // a match: the length header, the position slot
      u32 hdr = u32(e - 256) & 7u;
      if (hdr == 7) {
        int e2 = lzx::rd16s(t2072 + 2 * size_t(acc >> 24));
        if (e2 < 0) {
          u32 m = 0x800000u;
          do {
            const u32 bit = (acc & m) ? 1u : 0u;
            e2 = lzx::rd16s(t9020 + 2 * size_t(bit - 2u * u32(e2)));
            m >>= 1;
          } while (e2 < 0);
        }
        consume(len2[e2]);
        hdr = u32(e2) + 7u;
      }
      const int slot = int(int8_t(u32(e - 256) >> 3));
      u32 off;
      if (slot <= 2) {
        if (slot >= 0) [[likely]] {
          const u32 r6 = R0;
          if (slot == 0) {
            off = R0;
          } else if (slot == 1) {
            off = R1;
            R1 = r6;
          } else {
            off = R2;
            R2 = r6;
          }
          wr |= (1u << slot) | 1u;
          R0 = off;
        } else [[unlikely]] {
          // a negative slot (no valid stream makes one): the original reads and writes the word at obj + 12 + 4 * slot
          const u32 ea = obj + 12u + (u32(slot) << 2);
          const u32 r6 = R0;
          off = Ld32(base, ea);
          if (!s.Note(ea, 4)) [[unlikely]] return true;
          Sc32(base, ea, r6);
          R0 = off;
          wr |= 1u;
        }
      } else {
        const u32 eb = Tm[12004 + slot];
        u32 base_slot;
        if (eb >= 3u) {
          u32 v;
          if (eb == 3u) {
            v = 0;
          } else {
            const int ebs = int(int8_t(eb));
            cnt = int(int8_t(cnt - ebs + 3));
            v = srw(acc, 35u - eb);
            acc = slw(acc, eb - 3u);
            if (cnt <= 0) refill();
          }
          const u32 t = acc >> 25;
          const int a = int(int8_t(Tm[3508 + t]));
          const u32 rbase = rd32(Tm + 12056 + 4u * u32(slot));
          const u32 r6 = rbase + (v << 3);
          const u32 alen = Tm[3636 + a];
          consume(alen);
          off = r6 + u32(a);
        } else {
          if (eb == 0u) {
            off = Mirror ? 1u : rd32(Tm + 12056 + 4u * u32(slot));
          } else {
            base_slot = rd32(Tm + 12056 + 4u * u32(slot));
            const u32 v = srw(acc, 32u - eb);
            cnt = int(int8_t(cnt - int(eb)));
            acc = slw(acc, eb);
            if (cnt <= 0) refill();
            off = base_slot + v;
          }
        }
        R2 = R1;
        R1 = R0;
        R0 = off;
        wr |= 7u;
      }
      // the copy: len = hdr + 2 bytes from window[(pos - off) & mask]
      const u32 len = hdr + 2u;
      if (!Mirror) {
        const u32 src = (pos - off) & rd32(T + 8);
        const u32 d = pos - src;
        if (!s.Note(P + pos, len)) [[unlikely]] return true;
        if (d >= len || d >= 16u) {
          // the original copies in 16-byte chunks and ends with a 16-byte blend that rewrites the bytes past the match with
          // their own values; its stores mark the pages of pos .. pos + 16 * chunks + 16
          const u32 chunks = len > 16u ? ((len - 17u) >> 4) + 1u : 0u;
          const u32 x = pos + 16u * chunks + 16u;
          if (x + 1u > hi) hi = x + 1u;
          FwdCopy(Pn + pos, Pn + src, len);
        } else {
          for (u32 i = 0; i < len; i++) Pn[pos + i] = Pn[src + i];
        }
        pos += len;
      } else {
        // byte by byte: the source index is masked each byte; the first 257 bytes are mirrored
        const u32 mk = rd32(T + 8);
        u32 r7 = pos - off;
        u32 k = len;
        if (!s.Note(P + pos, len)) [[unlikely]] return true;
        do {
          const u8 b = Pn[r7 & mk];
          Pn[pos] = b;
          if (s32(pos) < 257) {
            if (!s.Note(P + M + pos, 1)) [[unlikely]] return true;
            Mn[pos] = b;
            Card1(base, P + M + pos);
          }
          pos++;
          r7++;
        } while (--k != 0);
      }
    } while (s32(pos) < s32(endv));
  }
  // ---- what the original has written: the output pages, the recent offsets, the state
  if (pos != pos0) {
    u32 top = pos > hi ? pos : hi;  // one past the last byte address that a store reached
    CardRun(base, P + pos0, top - pos0);
  }
  if (wr & 1u) { if (!s.Note(obj + 12, 4)) return true; Sc32(base, obj + 12, R0); }
  if (wr & 2u) { if (!s.Note(obj + 16, 4)) return true; Sc32(base, obj + 16, R1); }
  if (wr & 4u) { if (!s.Note(obj + 20, 4)) return true; Sc32(base, obj + 20, R2); }
  if (error) {
    ctx.r3.s64 = -1;
    return true;
  }
  if (!s.Note(obj + 11956, 1)) return true;
  Sc8(base, obj + 11956, u32(cnt));
  if (!s.Note(obj + 11952, 4)) return true;
  Sc32(base, obj + 11952, acc);
  if (!s.Note(obj + 11012, 4)) return true;
  Sc32(base, obj + 11012, ip0 + io);
  if (!Mirror) {
    if (!s.Note(obj + 11960, 4)) return true;
    Sc32(base, obj + 11960, mask & pos);
    ctx.r3.u64 = u64(pos - pos0) - ctx.r5.u64;
  } else {
    ctx.r3.u64 = ctx.r4.u64 + u64(pos - pos0);
  }
  return true;
}

}  // namespace pgr4_fast_d3d

// 826C0818: the decoder's symbol loop for positions from 257 on (the hot one: 49 million symbols in the counted run).
namespace n_826C0818 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_FAST_ON(32)) [[unlikely]] return false;
  return pgr4_fast_d3d::LzxLoop<false>(ctx, base, s);
}
}  // namespace n_826C0818

// 826C04A0: the same for the first 257 bytes (mirrored behind the window).
namespace n_826C04A0 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_FAST_ON(42)) [[unlikely]] return false;
  return pgr4_fast_d3d::LzxLoop<true>(ctx, base, s);
}
}  // namespace n_826C04A0


// ------------------------------------------------------------------------------------------------------------------------
// 826C2F40: the Huffman decoding-table builder of the decompressor (r4 = symbol count, r5 = code lengths (bytes), r6 = table bits,
// r7 = table of 2^bits halfwords, r8 = overflow tree). 0 if the code is over- or under-subscribed, 1 otherwise. Its two
// calls of the memset 828D8CA0 are done here by transcription (a zero fill with one card pass; the call's length is 0 for a complete code).
// ------------------------------------------------------------------------------------------------------------------------
namespace n_826C2F40 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr4_fast_d3d;
  using namespace pgr4_fast_d3d::lzx;
  constexpr unsigned kBit = 43;
  if (!PGR4_FAST_ON(43)) [[unlikely]] return false;
  const u32 n = ctx.r4.u32;
  const u32 lensA = ctx.r5.u32;
  const u32 bits = ctx.r6.u32 & 0xFFu;
  const u32 tabA = ctx.r7.u32;
  const u32 treeA = ctx.r8.u32;
  if (n > 0x1000u || bits > 16u || ((tabA | treeA) & 1u)) [[unlikely]] {
    PGR4_FAST_STAT(kBit * 100 + 1);
    return false;
  }
  const u64 tabBytes = u64(2) << bits;
  const u64 treeBytes = u64(n) * 8u + 16u;
  if ((n && !Straight(lensA, n)) || !Straight(tabA, tabBytes) || !Straight(treeA, treeBytes)) [[unlikely]] {
    PGR4_FAST_STAT(kBit * 100 + 2);
    return false;
  }
  if ((n && (Overlap(lensA, n, tabA, tabBytes) || Overlap(lensA, n, treeA, treeBytes))) || Overlap(tabA, tabBytes, treeA, treeBytes)) [[unlikely]] {
    PGR4_FAST_STAT(kBit * 100 + 3);
    return false;
  }
  const u8* const lens = ::banjo::hot::Raw(base, lensA);
  u32 cnt[17] = {};
  for (u32 i = 0; i < n; i++) {
    const u32 l = lens[i];
    if (l > 16u) [[unlikely]] {  // the original counts into the caller's frame
      PGR4_FAST_STAT(kBit * 100 + 4);
      return false;
    }
    cnt[l]++;
  }
  // start[i] = code space (16-bit fractions) used by lengths below i + 1
  u32 start[17];  // start[k] for k = 0 .. 16: the value at 84 + 4k
  start[0] = 0;
  for (u32 i = 1; i <= 16; i++) start[i] = start[i - 1] + (cnt[i] << (16 - i));
  const u32 total = start[16];
  PGR4_FAST_STAT(kBit * 100);
  if (total != 0x10000u) {
    if (total != 0u) {
      ctx.r3.u64 = 0;
      return true;
    }
    // no codes: the table is zero filled (the original's memset(table, 0, 2 << bits))
    if (!s.Note(tabA, u32(tabBytes))) return true;
    std::memset(::banjo::hot::Raw(base, tabA), 0, size_t(tabBytes));
    CardRun(base, tabA, u32(tabBytes));
    ctx.r3.u64 = 1;
    return true;
  }
  const u32 shift = 16u - bits;
  u32 next[17];    // next[len]: the next code of this length, in table units (len <= bits) or 16-bit fractions
  u32 weight[17];  // weight[len]: table entries a code of this length covers (len <= bits) or its code-space step
  for (u32 len = 1; len <= 16; len++) {
    next[len] = len <= bits ? (start[len - 1] >> shift) : start[len - 1];
    weight[len] = len <= bits ? (1u << (bits - len)) : (1u << (16 - len));
  }
  // the entries after those the direct lengths cover are zero filled first (the original's second memset: the longer codes
  // find a zero entry where they have no tree node yet)
  const u32 firstFree = start[bits] >> shift;
  const u32 tsz = 1u << bits;
  if (!s.Note(tabA, u32(tabBytes))) return true;
  u8* const tab = ::banjo::hot::Raw(base, tabA);
  u8* const tree = ::banjo::hot::Raw(base, treeA);
  if (firstFree != 0x10000u && tsz > firstFree) std::memset(tab + 2u * firstFree, 0, 2u * (tsz - firstFree));
  u32 node = n;  // r4: the next tree node number
  for (u32 sym = 0; sym < n; sym++) {
    const u32 len = lens[sym];
    if (len == 0) continue;
    const u32 code = next[len];
    const u32 nxt = code + weight[len];
    if (len <= bits) {
      if (nxt > tsz) [[unlikely]] {  // over-subscribed: not possible for total == 0x10000; the original returns 0 here too
        CardRun(base, tabA, u32(tabBytes));
        ctx.r3.u64 = 0;
        return true;
      }
      const u16 v = __builtin_bswap16(u16(sym));
      u16* p = reinterpret_cast<u16*>(tab) + code;
      for (u32 k = code; k < nxt; k++) { std::memcpy(p, &v, 2); p++; }
      next[len] = nxt;
    } else {
      next[len] = nxt;
      u32 c16 = code << bits;               // r9
      u32 idx = code >> shift;              // r11
      u32 depth = (len - bits) & 0xFFu;     // r10
      u8* slot = tab + 2u * idx;
      for (;;) {
        u16 ent;
        std::memcpy(&ent, slot, 2);
        if (ent == 0) {
          const u16 id = __builtin_bswap16(u16(-int(node) & 0xFFFF));
          u8* const rec = tree + 4u * node;
          std::memset(rec, 0, 4);
          std::memcpy(slot, &id, 2);
          node++;
        }
        std::memcpy(&ent, slot, 2);
        const int e = int(int16_t(__builtin_bswap16(ent)));
        u8* rec = tree - 4 * int(e);  // tree + 4 * (-e)
        if (int16_t(c16) < 0) rec += 2;
        slot = rec;
        depth = (depth + 255u) & 0xFFu;
        c16 <<= 1;
        if (depth == 0) break;
      }
      const u16 v = __builtin_bswap16(u16(sym));
      std::memcpy(slot, &v, 2);
    }
  }
  CardRun(base, tabA, u32(tabBytes));
  if (node != n) CardRun(base, treeA + 4u * n, 4u * (node - n));
  ctx.r3.u64 = 1;
  return true;
}
}  // namespace n_826C2F40

// ------------------------------------------------------------------------------------------------------------------------
// 826A4EA0: the block copy of XMemCpy for 256 bytes and more (128-byte lines through 826B2310 / 826B2634, head and tail by the
// memcpy 828D7DB0). Below 256 bytes the original is a frame round the tail call of the memcpy; here that call alone. The long
// path is left to the original (it never ran in the counted run).
// ------------------------------------------------------------------------------------------------------------------------
namespace n_826A4EA0 {
template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  constexpr unsigned kBit = 33;
  if (!PGR4_FAST_ON(33)) [[unlikely]] return false;
  if (ctx.r5.u32 >= 256u) [[unlikely]] {
    PGR4_FAST_STAT(kBit * 100 + 1);
    return false;
  }
  PGR4_FAST_STAT(kBit * 100);
  C::sub_828D7DB0(ctx, base, s);
  return true;
}
}  // namespace n_826A4EA0

}  // namespace banjo::hand
