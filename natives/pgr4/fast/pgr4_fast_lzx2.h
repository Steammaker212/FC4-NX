// Project Gotham Racing 4: the rest of the LZX decoder's natives (826BD9D0's tree): the symbol loops of block type 1 (826C00A8,
// 826BFDE0), the code-length reader 826C0D78, the aligned-offset table builder 826C3208 and the bit readers 826BDD78 / 826BDCA8.
// Same form and rules as pgr4_fast_d3d.h (which this includes and does not change). See notes_lzx2.md.
// Bits: 826C0D78 44, 826C00A8 45, 826BFDE0 46, 826C3208 47, 826BDD78 48, 826BDCA8 49. Counters PGR4_FAST_STAT(100 * bit + k).
#pragma once
#include "pgr4_fast_d3d.h"

namespace banjo::hand {
namespace pgr4_fast_d3d {
using namespace lzx;
// Block type 1 (no aligned offsets): Mirror false = 826C00A8 (from 257 on), true = 826BFDE0 (the first 257 bytes).
template <bool Mirror, class S>
[[gnu::always_inline]] inline bool LzxLoop2(PPCContext& __restrict ctx, u8* base, S& s) {
  using namespace lzx;
  constexpr unsigned kBit = Mirror ? 46 : 45;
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
        if (slot > 0) [[likely]] {
          off = slot == 1 ? R1 : R2;
          if (slot == 1) R1 = R0; else R2 = R0;
          R0 = off;
          wr |= (1u << slot) | 1u;
        } else if (slot == 0) {
          off = R0;  // nothing is stored
        } else [[unlikely]] {
          const u32 ea = obj + 12u + (u32(slot) << 2);
          const u32 r6 = R0;
          off = Ld32(base, ea);
          if (!s.Note(ea, 4)) [[unlikely]] return true;
          Sc32(base, ea, r6);
          R0 = off;
          wr |= 1u;
        }
      } else {
        if (slot == 3) {
          off = Mirror ? 1u : rd32(Tm + 12068);
        } else {
          const u32 eb = Tm[12004 + slot];
          const u32 v = srw(acc, 32u - eb);
          cnt = int(int8_t(cnt - int(eb)));
          acc = slw(acc, eb);
          if (cnt <= 0) {
            refill();
            if (cnt <= 0) refill();
          }
          off = rd32(Tm + 12056 + 4u * u32(slot)) + v;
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

// ------------------------------------------------------------------------------------------------------------------------
// The bit reader of the decoder: 826BDCA8 (consume r4 bits, refill 16 bits when the count is not above zero, the error flag
// object + 11959 when the input is exhausted) and 826BDD78 (the top r4 bits, then 826BDCA8). Every store of the original is made, in
// its order, with its card; nothing is cached (the object is read and written in place).
// ------------------------------------------------------------------------------------------------------------------------
template <class S>
[[gnu::always_inline]] inline bool Dca8Body(u8* base, S& s, u32 obj, u32 n) {
  u8* const T = ::banjo::hot::Raw(base, obj);
  const u32 acc0 = rd32(T + 11952);
  const int cnt1 = int(int8_t(int(T[11956]) - int(n & 0xFFu)));
  const u32 acc1 = slw(acc0, n);
  if (!s.Note(obj + 11952, 4)) return false;
  Sc32(base, obj + 11952, acc1);
  if (!s.Note(obj + 11956, 1)) return false;
  Sc8(base, obj + 11956, u32(cnt1));
  if (cnt1 > 0) return true;
  const u32 ptr = rd32(T + 11012), end = rd32(T + 11016);
  if (ptr < end) {
    const u8* in = ::banjo::hot::Raw(base, ptr);
    const u32 w = u32(in[0]) | (u32(in[1]) << 8);
    const u32 ptr2 = ptr + 2;
    const int cnt2 = int(int8_t(cnt1 + 16));
    const u32 acc2 = slw(w, u32(-cnt1)) | acc1;
    if (!s.Note(obj + 11012, 4)) return false;
    Sc32(base, obj + 11012, ptr2);
    if (!s.Note(obj + 11956, 1)) return false;
    Sc8(base, obj + 11956, u32(cnt2));
    if (!s.Note(obj + 11952, 4)) return false;
    Sc32(base, obj + 11952, acc2);
    if (cnt2 > 0) return true;
    if (ptr2 < end) {
      const u8* in2 = ::banjo::hot::Raw(base, ptr2);
      const u32 w2 = u32(in2[0]) | (u32(in2[1]) << 8);
      const u32 acc3 = slw(w2, u32(-cnt2)) | acc2;
      if (!s.Note(obj + 11012, 4)) return false;
      Sc32(base, obj + 11012, ptr2 + 2);
      if (!s.Note(obj + 11956, 1)) return false;
      Sc8(base, obj + 11956, u32(int(int8_t(cnt2 + 16))));
      if (!s.Note(obj + 11952, 4)) return false;
      Sc32(base, obj + 11952, acc3);
      return true;
    }
  }
  if (!s.Note(obj + 11959, 1)) return false;
  Sc8(base, obj + 11959, 1);
  return true;
}
// The checks before anything is written: the object, and the input bytes a refill would read.
[[gnu::always_inline]] inline bool Dca8Ok(u8* base, u32 obj, u32 n, unsigned kBit) {
  if (!Straight(obj, 11960)) [[unlikely]] {
    PGR4_FAST_STAT(kBit * 100 + 1);
    return false;
  }
  u8* const T = ::banjo::hot::Raw(base, obj);
  const int cnt1 = int(int8_t(int(T[11956]) - int(n & 0xFFu)));
  const u32 ptr = rd32(T + 11012), end = rd32(T + 11016);
  if (cnt1 <= 0 && ptr < end && !Straight(ptr, 4)) [[unlikely]] {
    PGR4_FAST_STAT(kBit * 100 + 2);
    return false;
  }
  return true;
}

}  // namespace pgr4_fast_d3d

namespace n_826BDCA8 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr4_fast_d3d;
  if (!PGR4_FAST_ON(49)) [[unlikely]] return false;
  if (!Dca8Ok(base, ctx.r3.u32, ctx.r4.u32, 49)) return false;
  PGR4_FAST_STAT(4900);
  (void)Dca8Body(base, s, ctx.r3.u32, ctx.r4.u32);
  return true;
}
}  // namespace n_826BDCA8

namespace n_826BDD78 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr4_fast_d3d;
  if (!PGR4_FAST_ON(48)) [[unlikely]] return false;
  const u32 obj = ctx.r3.u32, n = ctx.r4.u32;
  if (!Dca8Ok(base, obj, n, 48)) return false;
  PGR4_FAST_STAT(4800);
  const u32 rv = lzx::srw(lzx::rd32(::banjo::hot::Raw(base, obj) + 11952), 32u - n);
  if (!Dca8Body(base, s, obj, n)) return true;
  ctx.r3.u64 = rv;
  return true;
}
}  // namespace n_826BDD78

namespace n_826C00A8 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_FAST_ON(45)) [[unlikely]] return false;
  return pgr4_fast_d3d::LzxLoop2<false>(ctx, base, s);
}
}  // namespace n_826C00A8
namespace n_826BFDE0 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR4_FAST_ON(46)) [[unlikely]] return false;
  return pgr4_fast_d3d::LzxLoop2<true>(ctx, base, s);
}
}  // namespace n_826BFDE0

// ------------------------------------------------------------------------------------------------------------------------
// 826C3208: the aligned-offset table builder (r4 = 8 code lengths, r5 = 128-byte table; 0 if the code does not fit, else 1).
// ------------------------------------------------------------------------------------------------------------------------
namespace n_826C3208 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr4_fast_d3d;
  constexpr unsigned kBit = 47;
  if (!PGR4_FAST_ON(47)) [[unlikely]] return false;
  const u32 lensA = ctx.r4.u32, tabA = ctx.r5.u32;
  if (!Straight(lensA, 8) || !Straight(tabA, 128) || Overlap(lensA, 8, tabA, 128)) [[unlikely]] {
    PGR4_FAST_STAT(kBit * 100 + 1);
    return false;
  }
  const u8* const lens = ::banjo::hot::Raw(base, lensA);
  u32 cnt[18] = {};
  u32 start[18] = {};
  for (int k = 0; k < 8; k++) {
    if (lens[k] > 16) [[unlikely]] {
      PGR4_FAST_STAT(kBit * 100 + 2);
      return false;
    }
    cnt[lens[k]] = (cnt[lens[k]] + 1) & 0xFFFFu;
  }
  start[1] = 0;
  for (u32 i = 1; i <= 16; i++) start[i + 1] = ((cnt[i] << (16 - i)) + start[i]) & 0xFFFFu;
  PGR4_FAST_STAT(kBit * 100);
  if (start[17] != 0) {
    ctx.r3.u64 = 0;
    return true;
  }
  for (u32 i = 1; i <= 7; i++) {
    cnt[i] = 1u << (7 - i);
    start[i] = start[i] >> 9;
  }
  for (u32 i = 8; i <= 16; i++) cnt[i] = 1u << (16 - i);
  u8 tab[128] = {};
  u32 ret = 1;
  for (u32 k = 0; k < 8; k++) {
    const u32 len = lens[k];
    if (len == 0) continue;
    const u32 e = (cnt[len] + start[len]) & 0xFFFFu;
    if (e > 128u) {
      ret = 0;
      break;
    }
    u32 i = start[len];
    do {
      if (i >= 128u) [[unlikely]] {  // a store outside the table: not reproduced
        PGR4_FAST_STAT(kBit * 100 + 3);
        return false;
      }
      tab[i] = u8(k);
      i = (i + 1) & 0xFFFFu;
    } while (i < e);
    start[len] = e;
  }
  if (!s.Note(tabA, 128)) return true;
  std::memcpy(::banjo::hot::Raw(base, tabA), tab, 128);
  CardRun(base, tabA, 128);
  ctx.r3.u64 = ret;
  return true;
}
}  // namespace n_826C3208

// ------------------------------------------------------------------------------------------------------------------------
// 826C0D78: reads the 20 pre-tree lengths (826BDD78 x 20), builds the pre-tree table (826C2F40, 8 bits) and decodes N code lengths
// into r6 from the previous ones at r5 (runs of zeros 17 / 18, a repeated delta 19, single deltas): all in host locals, the callees
// 826BDD78 / 826BDCA8 / 826C2F40 (with its memset) done by transcription, the pre-tree table and tree in host arrays (the original's are
// its own dead stack frame). Returns 1 when the input did not run out, 0 otherwise.
// ------------------------------------------------------------------------------------------------------------------------
namespace n_826C0D78 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace pgr4_fast_d3d;
  using namespace pgr4_fast_d3d::lzx;
  constexpr unsigned kBit = 44;
  if (!PGR4_FAST_ON(44)) [[unlikely]] return false;
  const u32 obj = ctx.r3.u32;
  const s32 N = s32(ctx.r4.u32);
  const u32 prevA = ctx.r5.u32, outA = ctx.r6.u32;
  if (!Straight(obj, 11960) || N > 0x2000) [[unlikely]] {
    PGR4_FAST_STAT(kBit * 100 + 1);
    return false;
  }
  if (N > 0 && (!Straight(prevA, u32(N)) || !Straight(outA, u32(N)))) [[unlikely]] {
    PGR4_FAST_STAT(kBit * 100 + 2);
    return false;
  }
  u8* const T = ::banjo::hot::Raw(base, obj);
  u32 acc = rd32(T + 11952);
  int cnt = int(int8_t(T[11956]));
  const u32 ptr0 = rd32(T + 11012), end = rd32(T + 11016);
  u32 flag = T[11959];
  if (end > ptr0 && (end - ptr0 > 0x08000000u || !Straight(ptr0, u64(end - ptr0) + 16u))) [[unlikely]] {
    PGR4_FAST_STAT(kBit * 100 + 3);
    return false;
  }
  const u8* const in = ::banjo::hot::Raw(base, ptr0);
  u32 ptr = ptr0;
  bool ptrw = false, flagw = false;
  auto rd16in = [&](u32 p) { return u32(in[p - ptr0]) | (u32(in[p - ptr0 + 1]) << 8); };
  // the 20 calls of 826BDD78 (4 bits each): the value, then 826BDCA8
  u8 lens[24] = {};
  for (int i = 0; i < 20; i++) {
    lens[i] = u8(acc >> 28);
    cnt = int(int8_t(cnt - 4));
    acc = slw(acc, 4);
    if (cnt > 0) continue;
    if (ptr < end) {
      const u32 w = rd16in(ptr);
      ptr += 2;
      ptrw = true;
      acc |= slw(w, u32(-cnt));
      cnt = int(int8_t(cnt + 16));
      if (cnt > 0) continue;
      if (ptr < end) {
        const u32 w2 = rd16in(ptr);
        ptr += 2;
        acc |= slw(w2, u32(-cnt));
        cnt = int(int8_t(cnt + 16));
        continue;
      }
    }
    flag = 1;
    flagw = true;
  }
  auto commitState = [&](bool all) -> bool {
    if (all || ptrw) { if (!s.Note(obj + 11012, 4)) return false; Sc32(base, obj + 11012, ptr); }
    if (all || flagw) { if (!s.Note(obj + 11959, 1)) return false; Sc8(base, obj + 11959, flag); }
    if (!s.Note(obj + 11952, 4)) return false;
    Sc32(base, obj + 11952, acc);
    if (!s.Note(obj + 11956, 1)) return false;
    Sc8(base, obj + 11956, u32(cnt));
    return true;
  };
  if (flag & 0xFFu) {  // the input ran out while reading the pre-tree: the stores of the 20 calls, result 0
    PGR4_FAST_STAT(kBit * 100 + 5);
    if (!commitState(false)) return true;
    ctx.r3.u64 = 0;
    return true;
  }
  // the pre-tree table: 826C2F40(20 symbols, lens, 8 bits)
  u32 pc[17] = {}, start[17];
  for (int i = 0; i < 20; i++) pc[lens[i]]++;
  start[0] = 0;
  for (u32 i = 1; i <= 16; i++) start[i] = start[i - 1] + (pc[i] << (16 - i));
  const u32 total = start[16];
  if (total != 0x10000u && total != 0u) [[unlikely]] {  // the original leaves its (dead-frame) table unbuilt: stale stack contents
    PGR4_FAST_STAT(kBit * 100 + 4);
    return false;
  }
  int16_t tab[256] = {};
  int16_t tree[128] = {};
  if (total != 0u) {
    u32 next[17], weight[17];
    for (u32 len = 1; len <= 16; len++) {
      next[len] = len <= 8 ? (start[len - 1] >> 8) : start[len - 1];
      weight[len] = len <= 8 ? (1u << (8 - len)) : (1u << (16 - len));
    }
    const u32 firstFree = start[8] >> 8;
    for (u32 k = firstFree; k < 256; k++) tab[k] = 0;
    int node = 20;
    for (u32 sym = 0; sym < 20; sym++) {
      const u32 len = lens[sym];
      if (len == 0) continue;
      const u32 code = next[len];
      const u32 nxt = code + weight[len];
      if (len <= 8) {
        if (nxt > 256u) [[unlikely]] return false;
        for (u32 k = code; k < nxt; k++) tab[k] = int16_t(sym);
        next[len] = nxt;
      } else {
        next[len] = nxt;
        u32 c16 = code << 8;
        int16_t* slot = &tab[code >> 8];
        u32 depth = len - 8;
        for (;;) {
          if (*slot == 0) {
            *slot = int16_t(-node);
            tree[2 * node] = 0;
            tree[2 * node + 1] = 0;
            node++;
          }
          int16_t* rec = &tree[2 * int(-int(*slot))];
          if (int16_t(c16) < 0) rec++;
          slot = rec;
          c16 <<= 1;
          if (--depth == 0) break;
        }
        *slot = int16_t(sym);
      }
    }
  }
  PGR4_FAST_STAT(kBit * 100);
  // the code lengths
  u8* const pv = N > 0 ? ::banjo::hot::Raw(base, prevA) : nullptr;
  u8* const ov = N > 0 ? ::banjo::hot::Raw(base, outA) : nullptr;
  s32 i = 0;
  // consume with the refill chain that sets the flag when the input is out
  auto take = [&](u32 len) __attribute__((always_inline)) {
    cnt = int(int8_t(cnt - int(len)));
    acc = slw(acc, len);
    if (cnt > 0) return;
    if (ptr >= end) { flag = 1; flagw = true; return; }
    { const u32 w = rd16in(ptr); ptr += 2; ptrw = true; acc |= slw(w, u32(-cnt)); cnt = int(int8_t(cnt + 16)); }
    if (cnt > 0) return;
    if (ptr >= end) { flag = 1; flagw = true; return; }
    { const u32 w = rd16in(ptr); ptr += 2; acc |= slw(w, u32(-cnt)); cnt = int(int8_t(cnt + 16)); }
  };
  auto decode = [&]() __attribute__((always_inline)) -> u32 {
    int e = tab[acc >> 24];
    if (e < 0) {
      u32 m = 0x800000u;
      do {
        const u32 bit = (acc & m) ? 1u : 0u;
        e = tree[bit + 2u * u32(int(int16_t(-e)))];
        m >>= 1;
      } while (e < 0);
    }
    return u32(e);
  };
  u32 written = 0;
  while (i < N) {
    const u32 sym = decode();
    take(lens[sym]);
    if (flag & 0xFFu) break;
    s32 run = 0;
    u8 fill = 0;
    if (sym == 17) {
      const u32 n = acc >> 28;
      take(4);
      run = s32(n + 4);
    } else if (sym == 18) {
      const u32 n = acc >> 27;
      take(5);
      run = s32(n + 20);
    } else if (sym == 19) {
      const u32 n = acc >> 31;
      take(1);
      run = s32(n + 4);
      if (run + i >= N) run = N - i;
      const u32 t = decode();
      take(lens[t]);
      int v = int(pv[i]) - int(t) + 17;
      if (v >= 17) v -= 17;
      fill = u8(v);
    }
    if (sym >= 17 && sym <= 19) {
      if (sym != 19 && run + i >= N) run = N - i;
      if (run > 0) {
        if (!s.Note(outA + u32(i), u32(run))) return true;
        std::memset(ov + i, sym == 19 ? fill : 0, size_t(run));
        i += run;
        written = u32(i);
      }
    } else {
      int v = int(pv[i]) - int(sym) + 17;
      if (v >= 17) v -= 17;
      if (!s.Note(outA + u32(i), 1)) return true;
      ov[i] = u8(v);
      i++;
      written = u32(i);
    }
  }
  if (written) CardRun(base, outA, written);
  if (!commitState(true)) return true;
  ctx.r3.u64 = (flag & 0xFFu) == 0 ? 1u : 0u;
  return true;
}
}  // namespace n_826C0D78

}  // namespace banjo::hand
