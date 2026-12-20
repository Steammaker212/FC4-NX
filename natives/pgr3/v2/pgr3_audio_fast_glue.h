// Project Gotham Racing 3 (XDK 2.0.2099, title 4D5307D1): faster EXACT versions of the XAudio library's busiest glue natives
// (the "v2" natives). Same guest bytes, same registers (hand_lines.txt: exact=r1,r3), same calls in the same order with the same
// arguments, same locks as the natives they replace (pgr3/audio_g1, audio_g2, audio_g3 and fence/pgr3_audio), but:
//   * a callee that the original calls and whose work is short is done INLINE (8242EAB8 and 8242E230 inside 8242D818; 8242E230,
//     8242D818 and 8241A4C0 inside 8241CBC0; 8242DF98 and 8242D818 inside 8241DA20; 8241B728 inside 8242C6C8);
//   * a virtual call whose loaded target is, in practice, always the same function (indirect call census,
//     pgr3-nx/out/indirect_boot4.txt and indirect_boot5.txt) is made as a DIRECT call through the callee struct (C::sub_X), the
//     indirect form (a lookup in the 8 MB function table, a cache miss of its own) stays as the fallback for every other target;
//   * the cold per-voice objects the loop is about to visit are asked for with a prefetch (never a load that can change anything).
// Every native here keeps the old one beside it: `if (!PGR3_AUDIO_V2_ON(<bit>)) return <old native>`. Bits (A/B in the run):
//   16 8242D818   17 8241CBC0   18 8241DA20   19 8242C6C8   20 82425F60 (NEON)   21 8242DF98   22 8242EAB8   23 8241B728
//   24 82413DD8   25 8242DEB0   (26 unused)   27 8242D628   28 8241CAD8
// The natives that do their callees' work themselves cannot be compared with the original by the in-game guard (its logged form
// stops at the call): the integrator lists them in inlining_pgr3.txt (hand.txt `inexact`, they decline while the guard runs); their
// proof is the differential test in ./test (README there).
//
// Include AFTER the g1, g2, g3 headers of pgr3/audio_g* and fence/pgr3_audio/pgr3_sdk_audio_natives.h (the old natives are named here).
#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <rex/ppc/diet_ops.h>

#include <rex/ppc/context.h>
#include <simde/x86/sse2.h>
#include "cpu/banjo_hot_common.h"

// NEON: the compiler's intrinsics on AArch64; on the PC simde's emulation (its simde_-prefixed names, so that no other header's include state matters).
#if defined(__aarch64__)
#include <arm_neon.h>
#define FG_V(f) f
#define FG_T(x) x
#else
#include <simde/arm/neon.h>
#define FG_V(f) simde_##f
#define FG_T(x) simde_##x
#endif

#ifndef PGR3_AUDIO_V2_ON
#define PGR3_AUDIO_V2_ON(bit) true
#endif

#ifdef PGR3_CALL_VIRTUAL
#define FG_CALL_VIRTUAL(fn) PGR3_CALL_VIRTUAL(fn)
#else
#define FG_CALL_VIRTUAL(fn) REX_CALL_INDIRECT_FUNC(fn)
#endif

namespace banjo::hand {

namespace pgr3_audio_fast_glue {

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;
using s32 = int32_t;

[[gnu::always_inline]] inline u32 LdW(u8* base, u32 a) { u32 v; std::memcpy(&v, ::banjo::hot::Raw(base, a), 4); return __builtin_bswap32(v); }
[[gnu::always_inline]] inline u32 LdH(u8* base, u32 a) { uint16_t v; std::memcpy(&v, ::banjo::hot::Raw(base, a), 2); return __builtin_bswap16(v); }
[[gnu::always_inline]] inline u32 LdB(u8* base, u32 a) { return *::banjo::hot::Raw(base, a); }
// A prefetch of the line holding guest address a (a hint: no fault, no effect on any state, whatever the address).
[[gnu::always_inline]] inline void Pf(u8* base, u32 a) { __builtin_prefetch(::banjo::hot::Raw(base, a), 0, 3); }
template <class S> [[gnu::always_inline]] inline bool StW(S& s, u8* base, u32 a, u32 v) {
  if (!s.Note(a, 4)) [[unlikely]] return false;
  v = __builtin_bswap32(v); std::memcpy(::banjo::hot::Raw(base, a), &v, 4); ::banjo::hot::Card(base, a, 1); return true;
}
template <class S> [[gnu::always_inline]] inline bool StH(S& s, u8* base, u32 a, u32 v) {
  if (!s.Note(a, 2)) [[unlikely]] return false;
  const uint16_t h = __builtin_bswap16(uint16_t(v)); std::memcpy(::banjo::hot::Raw(base, a), &h, 2); ::banjo::hot::Card(base, a, 1); return true;
}
template <class S> [[gnu::always_inline]] inline bool StB(S& s, u8* base, u32 a, u32 v) {
  if (!s.Note(a, 1)) [[unlikely]] return false;
  *::banjo::hot::Raw(base, a) = u8(v); ::banjo::hot::Card(base, a, 1); return true;
}
template <class S> [[gnu::always_inline]] inline bool StWs(S& s, u8* base, u32 a, u32 v) {   // the stack's form: no card
  if (!s.Note(a, 4)) [[unlikely]] return false;
  v = __builtin_bswap32(v); std::memcpy(::banjo::hot::Raw(base, a), &v, 4); return true;
}
[[gnu::always_inline]] constexpr u64 SX(u32 v) { return u64(int64_t(int32_t(v))); }

// A frame as the original's prologue makes it (back chain word stored, r1 moved); bodies return false when the guard's logged run
// ended (the native then returns true at once), true otherwise.
#define FG_ENTER(N) \
  const u32 sp0 = ctx.r1.u32, sp1 = sp0 - (N); \
  { bool ok_ = true; REX_CHAIN_STORE(ok_ = StWs(s, base, sp1, sp0)); if (!ok_) [[unlikely]] return false; } \
  ctx.r1.u32 = sp1
#define FG_LEAVE() ctx.r1.u32 = sp0
#define FG_ST(call) do { if (!(call)) [[unlikely]] return false; } while (0)
#define FG_CALL(x) do { x; if (s.Stopped()) [[unlikely]] return false; } while (0)
#define FG_VCALL(t) do { if (s.Open()) [[unlikely]] return false; FG_CALL_VIRTUAL(t); } while (0)
// A virtual call whose target (just loaded) may be one of the functions named: direct then, indirect otherwise.
#define FG_DIRECT(ADDR) if (fn == 0x##ADDR##u) { C::sub_##ADDR(ctx, base, s); return !s.Stopped(); }

constexpr u32 kLibObj = 0x82949CA0u;   // the library object (a word there)
constexpr u32 kCs2 = 0x8252A340u;

// ---------------------------------------------------------------------------------------------------------------------
// The recursive spin lock 0x82949C80 (+4 depth, +8 owner, +12 saved IRQL), exactly as the g2 natives take and leave it.
// ---------------------------------------------------------------------------------------------------------------------
constexpr u32 kLock = 0x82949C80u;
#define FG_CALL_B(x) do { x; if (s.Stopped()) [[unlikely]] return false; } while (0)
template <class C, class S>
[[gnu::always_inline]] inline bool LockEnter(PPCContext& __restrict ctx, u8* base, S& s, u32& depth, u64& raised) {
  FG_CALL_B(C::__imp__KeRaiseIrqlToDpcLevel(ctx, base, s));
  raised = ctx.r3.u64;
  const u32 me = ctx.r13.u32;
  u32 d = LdW(base, kLock + 4u);
  if (d == 0 || me != LdW(base, kLock + 8u)) {
    ctx.r3.u64 = SX(kLock);
    FG_CALL_B(C::__imp__KeAcquireSpinLockAtRaisedIrql(ctx, base, s));
    if (!StW(s, base, kLock + 8u, me)) return false;
    if (!StB(s, base, kLock + 12u, u32(raised))) return false;
    d = LdW(base, kLock + 4u);
  }
  d += 1u;
  if (!StW(s, base, kLock + 4u, d)) return false;
  depth = d;
  return true;
}
template <class C, class S>
[[gnu::always_inline]] inline bool LockLeaveWith(PPCContext& __restrict ctx, u8* base, S& s, u32 depth) {
  if (depth == 0) return true;
  if (ctx.r13.u32 != LdW(base, kLock + 8u)) return true;
  const u32 d = depth - 1u;
  if (!StW(s, base, kLock + 4u, d)) return false;
  if (d != 0) return true;
  const u64 saved = LdB(base, kLock + 12u);
  ctx.r3.u64 = SX(kLock);
  if (!StB(s, base, kLock + 12u, d)) return false;
  if (!StW(s, base, kLock + 8u, d)) return false;
  FG_CALL_B(C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s));
  ctx.r3.u64 = saved;
  FG_CALL_B(C::__imp__KfLowerIrql(ctx, base, s));
  return true;
}
template <class C, class S>
[[gnu::always_inline]] inline bool LockLeave(PPCContext& __restrict ctx, u8* base, S& s) {
  return LockLeaveWith<C>(ctx, base, s, LdW(base, kLock + 4u));
}

// ---------------------------------------------------------------------------------------------------------------------
// sub_8242E230 ApplyEntry(r4 = record*, r5 = value*): record byte +5 bit 0 clear -> r3 = 0. Else byte +6 selects the pair passed through the
// record's object (word +0), vtable slot 6, as (obj, a, b) (see audio_g3 notes). The target is, by census, 8241AC98 (35 %), 8243B6F8,
// 8239DBF8, 8239E4D0 (8 % each) and 41 % others: the four are direct calls. Result r3.
// ---------------------------------------------------------------------------------------------------------------------
template <class C, class S>
[[gnu::always_inline]] inline bool VcallE230(PPCContext& __restrict ctx, u8* base, S& s, u32 fn) {
  FG_DIRECT(8241AC98)
  FG_DIRECT(8243B6F8)
  FG_DIRECT(8239DBF8)
  FG_DIRECT(8239E4D0)
  if (s.Open()) [[unlikely]] return false;
  FG_CALL_VIRTUAL(fn);
  return true;
}
template <class C, class S>
[[gnu::always_inline]] inline bool E230Body(PPCContext& __restrict ctx, u8* base, S& s, u32 rec, u32 val) {
  FG_ENTER(96);
  if ((LdB(base, rec + 5u) & 1u) == 0) { ctx.r3.s64 = 0; FG_LEAVE(); return true; }
  const u32 f6 = LdB(base, rec + 6u);
  u32 r9, r11;
  if ((f6 & 6u) == 6u) {
    const u32 r8 = LdW(base, kLibObj);
    r9 = LdW(base, val);
    if (r9 == 0) {
      r11 = LdW(base, r8 + 12u);
    } else {
      u32 j = 0;
      u32 a = r8 + 12u;
      bool found = false;
      for (;;) {
        if (r9 == LdW(base, a)) { found = true; break; }
        ++j; a += 4u;
        if (!(j < 2u)) break;
      }
      if (found) {
        const u32 r3v = ((j - 1u) & 1u) + 3u;
        r11 = LdW(base, (r3v << 2) + r8);
      } else {
        r11 = LdW(base, r8 + 12u);
      }
    }
    FG_ST(StW(s, base, val, r11));
  } else if ((f6 & 3u) != 0) {
    r9 = LdW(base, val);
    r11 = 0;
  } else if ((f6 & 4u) != 0) {
    r11 = LdW(base, val);
    r9 = 0;
  } else {
    r9 = LdW(base, sp1 + 80u);
    r11 = r9;
  }
  const u32 obj = LdW(base, rec);
  ctx.r3.u64 = obj;
  ctx.r5.u64 = r11;
  ctx.r4.u64 = r9;
  const u32 fn = LdW(base, LdW(base, obj) + 24u);
  if (!VcallE230<C>(ctx, base, s, fn)) return false;
  FG_LEAVE();
  return true;
}

// sub_8242EAB8 ApplyAll(self, a4): sub_8242E230(self, record, a4) for each 8-byte record (count byte +60, table +36) until a result is negative.
// r3 = the last result (0 for no record). Pre = ask for the records' objects first (the caller may have done that already).
template <bool Pre, class C, class S>
[[gnu::always_inline]] inline bool EAB8Body(PPCContext& __restrict ctx, u8* base, S& s, u32 self, u32 a4) {
  FG_ENTER(112);
  if constexpr (Pre) {
    const u32 n = LdB(base, self + 60u), tbl = LdW(base, self + 36u);
    Pf(base, tbl);
#pragma GCC unroll 4
    for (u32 k = 0; k < 4; ++k) if (k < n) Pf(base, LdW(base, tbl + 8u * k));
  }
  u32 i = 0;
  ctx.r3.s64 = 0;
  if (LdB(base, self + 60u) != 0) {
    for (;;) {
      if (ctx.r3.s32 < 0) break;
      const u32 rec = (i << 3) + LdW(base, self + 36u);
      if (!E230Body<C>(ctx, base, s, rec, a4)) return false;
      i = (i + 1u) & 0xFFu;
      if (!(i < LdB(base, self + 60u))) break;
    }
  }
  FG_LEAVE();
  return true;
}

// The objects D818 and its EAB8 will visit, asked for before the first of them is touched: the entries' two objects (the sub-object whose
// vtable is read, the other whose word +32 is read) and the record table's objects. Reads only (n and the tables), writes nothing.
[[gnu::always_inline]] inline void PrefetchD818(u8* base, u32 self) {
  const u32 n1 = LdB(base, self + 69u), n0 = LdB(base, self + 60u);
  const u32 arr = LdW(base, self + 72u), tbl = LdW(base, self + 36u);
  Pf(base, arr); Pf(base, tbl);
#pragma GCC unroll 4
  for (u32 k = 0; k < 4; ++k) {
    if (k < n1) { Pf(base, LdW(base, arr + 12u * k + 4u)); Pf(base, LdW(base, arr + 12u * k) + 32u); }
    if (k < n0) Pf(base, LdW(base, tbl + 8u * k));
  }
}

// sub_8242D818 (self, a4): EAB8(self, a4), then for each of the entries (count byte +69, 12 bytes, array at +72) while the result is not
// negative: vtable slot 6 of the sub-object at entry+4 as (sub, *(a4), *(entry[0] + 32)); the target is, by census, always 82412BF8.
template <bool Pre, class C, class S>
[[gnu::always_inline]] inline bool D818Body(PPCContext& __restrict ctx, u8* base, S& s, u32 self, u32 a4) {
  FG_ENTER(128);
  if constexpr (Pre) PrefetchD818(base, self);
  if (!EAB8Body<false, C>(ctx, base, s, self, a4)) return false;
  u32 i = 0, off = 0;
  if (LdB(base, self + 69u) != 0) {
    for (;;) {
      if (ctx.r3.s32 < 0) break;
      const u32 e = LdW(base, self + 72u) + off;
      const u32 sub = LdW(base, e + 4u);
      const u32 a = LdW(base, e);
      ctx.r4.u64 = LdW(base, a4);
      ctx.r3.u64 = sub;
      ctx.r5.u64 = LdW(base, a + 32u);
      const u32 fn = LdW(base, LdW(base, sub) + 24u);
      if (fn == 0x82412BF8u) { C::sub_82412BF8(ctx, base, s); if (s.Stopped()) [[unlikely]] return false; }
      else { if (s.Open()) [[unlikely]] return false; FG_CALL_VIRTUAL(fn); }
      ++i; off += 12u;
      if (!(i < LdB(base, self + 69u))) break;
    }
  }
  FG_LEAVE();
  return true;
}

// sub_8242DF98 Tick(self): see audio_g3 (n_8242DF98). The slot-20 call (this, &[sp+84]) reaches, by census, 8242D818 (52 %: done inline),
// 8241CBC0 (36 %) and 8242C668 (11 %): the last two as direct calls.
template <class C, class S>
[[gnu::always_inline]] inline bool TickBody(PPCContext& __restrict ctx, u8* base, S& s, u32 r31) {
  FG_ENTER(112);
  const u32 r10 = LdW(base, r31 + 32u), r11 = LdW(base, r31 + 44u);
  FG_ST(StWs(s, base, sp1 + 84u, r10));
  if (r11 != 0) {
    const u32 r9 = LdW(base, r31 + 48u);
    ctx.r3.s64 = int64_t(sp1) + 80;
    FG_ST(StWs(s, base, sp1 + 80u, r9));
    FG_VCALL(r11);
  }
  if ((LdB(base, r31 + 61u) & 4u) != 0) {
    const u32 h = LdH(base, r31 + 64u);
    if (h == 0) {
      ctx.r5.s64 = 1; ctx.r4.s64 = 1; ctx.r3.u64 = r31;
      const u32 fn = LdW(base, LdW(base, r31) + 60u);
      FG_VCALL(fn);
      FG_LEAVE();
      return true;
    }
    FG_ST(StH(s, base, r31 + 64u, h - 1u));
  }
  ctx.r4.s64 = int64_t(sp1) + 84;
  ctx.r3.u64 = r31;
  const u32 fn = LdW(base, LdW(base, r31) + 80u);
  if (fn == 0x8242D818u) {
    if (!D818Body<true, C>(ctx, base, s, r31, sp1 + 84u)) return false;
  } else if (fn == 0x8241CBC0u) {
    C::sub_8241CBC0(ctx, base, s); if (s.Stopped()) [[unlikely]] return false;
  } else if (fn == 0x8242C668u) {
    C::sub_8242C668(ctx, base, s); if (s.Stopped()) [[unlikely]] return false;
  } else {
    if (s.Open()) [[unlikely]] return false;
    FG_CALL_VIRTUAL(fn);
  }
  FG_LEAVE();
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// The natives.
// ---------------------------------------------------------------------------------------------------------------------
// sub_8242D818 (bit 16)
namespace n_8242D818_v2 {
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR3_AUDIO_V2_ON(16)) [[unlikely]] return ::banjo::hand::n_8242D818::Native<C>(ctx, base, s);
  const u32 self = ctx.r3.u32, a4 = ctx.r4.u32;
  D818Body<true, C>(ctx, base, s, self, a4);
  return true;
}
}

// sub_8242EAB8 (bit 22)
namespace n_8242EAB8_v2 {
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR3_AUDIO_V2_ON(22)) [[unlikely]] return ::banjo::hand::n_8242EAB8::Native<C>(ctx, base, s);
  const u32 self = ctx.r3.u32, a4 = ctx.r4.u32;
  EAB8Body<true, C>(ctx, base, s, self, a4);
  return true;
}
}

// sub_8242DF98 (bit 21)
namespace n_8242DF98_v2 {
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR3_AUDIO_V2_ON(21)) [[unlikely]] return ::banjo::hand::n_8242DF98::Native<C>(ctx, base, s);
  TickBody<C>(ctx, base, s, ctx.r3.u32);
  return true;
}
}

// sub_8241CBC0 (bit 17): a voice's Start step (see audio_g2 n_8241CBC0). The object at this+76 answers vtable[9] with 8241A4C0 (census 100 %):
// its work (the byte at obj+168 stored to the record at r1+80, r3 = 0) is done inline.
template <class C, class S>
[[gnu::always_inline]] inline bool CBC0Body(PPCContext& __restrict ctx, u8* base, S& s, u32 self, u64 a4) {
  FG_ENTER(128);
  PrefetchD818(base, self);
  Pf(base, LdW(base, self + 76u));
  const u32 b = LdB(base, self + 144u);
  const u32 eng = LdW(base, kLibObj);
  const u32 m = LdW(base, eng + 80u);
  const u32 bit = (b & 0x20u) ? 0u : (1u << (b & 0x1Fu));
  if ((bit & m) != 0) {
    const u32 vt = LdW(base, self);
    const u32 fn = LdW(base, vt + 88u);
    ctx.r5.u64 = vt; ctx.r4.u64 = fn;
    FG_VCALL(fn);
    if (ctx.r3.s32 < 0) { FG_LEAVE(); return true; }
  }
  const u32 slot = self + 76u;
  if (!E230Body<C>(ctx, base, s, slot, u32(a4))) return false;
  if (ctx.r3.s32 < 0) { FG_LEAVE(); return true; }
  if (!D818Body<false, C>(ctx, base, s, self, u32(a4))) return false;
  if (ctx.r3.s32 < 0) { FG_LEAVE(); return true; }
  {
    const u32 o = LdW(base, slot);
    ctx.r3.u64 = o;
    ctx.r4.u64 = sp1 + 80u;
    const u32 vt = LdW(base, o);
    const u32 fn = LdW(base, vt + 36u);
    if (fn == 0x8241A4C0u) {
      FG_ST(StB(s, base, sp1 + 80u, LdB(base, o + 168u)));
      ctx.r3.s64 = 0;
    } else {
      FG_VCALL(fn);
    }
  }
  if (ctx.r3.s32 < 0) { FG_LEAVE(); return true; }
  if ((LdB(base, sp1 + 80u) & 1u) != 0) { FG_LEAVE(); return true; }
  if ((LdB(base, self + 61u) & 4u) != 0) { FG_LEAVE(); return true; }
  ctx.r5.s64 = 1; ctx.r4.s64 = 0; ctx.r3.u64 = self;
  FG_CALL(C::sub_8242E558(ctx, base, s));
  FG_LEAVE();
  return true;
}
namespace n_8241CBC0_v2 {
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR3_AUDIO_V2_ON(17)) [[unlikely]] return ::banjo::hand::n_8241CBC0::Native<C>(ctx, base, s);
  CBC0Body<C>(ctx, base, s, ctx.r3.u32, ctx.r4.u64);
  return true;
}
}

// sub_8241DA20 (bit 18): r30 = Tick(this); when not negative, sub_82414798(sink at this+32 minus 8 (0 for null), this+52, 3); returns r30.
template <class C, class S>
[[gnu::always_inline]] inline bool DA20Body(PPCContext& __restrict ctx, u8* base, S& s, u32 self) {
  FG_ENTER(112);
  if (!TickBody<C>(ctx, base, s, self)) return false;
  const u64 r30 = ctx.r3.u64;
  if (int32_t(r30) >= 0) {
    const u32 o = LdW(base, self + 32u);
    ctx.r3.u64 = o == 0 ? 0ull : u64(o) - 8ull;
    ctx.r5.s64 = 3;
    ctx.r4.u64 = self + 52u;
    FG_CALL(C::sub_82414798(ctx, base, s));
  }
  ctx.r3.u64 = r30;
  FG_LEAVE();
  return true;
}
namespace n_8241DA20_v2 {
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR3_AUDIO_V2_ON(18)) [[unlikely]] return ::banjo::hand::n_8241DA20::Native<C>(ctx, base, s);
  DA20Body<C>(ctx, base, s, ctx.r3.u32);
  return true;
}
}

// ---------------------------------------------------------------------------------------------------------------------
// sub_8241B728 (bit 23) / sub_8242C6C8 (bit 19): the voice-list pass of the engine (see audio_g2 n_8241B728). The vtable[17] call of each list
// element reaches, by census, only 8241DA20 (43 K), 8242DF98 (30 K) and 8242C8B8 (9 K): direct calls. While an element is visited the lines
// of the next one (its words +0, +64 and the list link) are asked for, and before the lists are walked the first elements are.
// ---------------------------------------------------------------------------------------------------------------------
template <bool V1, class C, class S>
[[gnu::always_inline]] inline bool WalkList(PPCContext& __restrict ctx, u8* base, S& s, u32 self, u32 head) {
  u32 node = LdW(base, head);
  u32 cur = node == head ? 0u : node - LdW(base, head + 8u);
  while (cur != 0) {
    const u32 off = LdW(base, head + 8u);
    const u32 nn = LdW(base, off + cur);
    const u32 next = head == nn ? 0u : nn - LdW(base, head + 8u);
    Pf(base, next); Pf(base, next + 64u); Pf(base, next + off);
    if (!StW(s, base, self + 84u, cur)) return false;
    if (!StW(s, base, self + 88u, next)) return false;
    if (!LockLeave<C>(ctx, base, s) || s.Stopped()) return false;
    const u32 vt = LdW(base, cur);
    ctx.r3.u64 = cur;
    const u32 fn = LdW(base, vt + 68u);
    if constexpr (V1) ctx.r4.u64 = vt; else { ctx.r7.u64 = vt; ctx.r6.u64 = fn; }
    if (fn == 0x8241DA20u) { C::sub_8241DA20(ctx, base, s); if (s.Stopped()) [[unlikely]] return false; }
    else if (fn == 0x8242DF98u) { C::sub_8242DF98(ctx, base, s); if (s.Stopped()) [[unlikely]] return false; }
    else if (fn == 0x8242C8B8u) { C::sub_8242C8B8(ctx, base, s); if (s.Stopped()) [[unlikely]] return false; }
    else { if (s.Open()) return false; FG_CALL_VIRTUAL(fn); }
    u32 depth; u64 raised;
    if (!LockEnter<C>(ctx, base, s, depth, raised) || s.Stopped()) return false;
    cur = next;
  }
  if (!StW(s, base, self + 84u, 0)) return false;
  if (!LockLeave<C>(ctx, base, s) || s.Stopped()) return false;
  return true;
}
// The first element of the list at `head` (a node is element + the offset word at head+8).
[[gnu::always_inline]] inline void PrefetchFirst(u8* base, u32 head) {
  const u32 node = LdW(base, head);
  if (node != head) { const u32 cur = node - LdW(base, head + 8u); Pf(base, cur); Pf(base, cur + 64u); Pf(base, node); }
}
template <class C, class S>
[[gnu::always_inline]] inline bool B728Body(PPCContext& __restrict ctx, u8* base, S& s, u32 self) {
  FG_ENTER(176);
  PrefetchFirst(base, self + 52u);
  {
    const u32 n = LdB(base, self + 68u), arr = LdW(base, self + 64u);
#pragma GCC unroll 4
    for (u32 k = 0; k < 4; ++k) if (k < n) PrefetchFirst(base, arr + 24u * k + 12u);
  }
  ctx.r3.u64 = SX(kCs2);
  FG_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s));
  ctx.r4.s64 = 0;
  ctx.r3.u64 = self;
  FG_ST(StW(s, base, self + 224u, ctx.r13.u32));
  FG_CALL(C::sub_8241B3E8(ctx, base, s));
  {
    const u32 r11 = LdW(base, self + 24u);
    ctx.r10.u64 = LdW(base, r11 + 68u);
    ctx.r3.u64 = LdW(base, ctx.r10.u32 + 16u);
    ctx.r4.u64 = self + 80u;
    FG_CALL(C::__imp__XAudioGetVoiceCategoryVolumeChangeMask(ctx, base, s));
  }
  for (u32 i = 0; i < 2; i++) {
    if (ctx.r3.s32 < 0) break;
    const u32 mask = LdW(base, self + 80u);
    ctx.r9.u64 = mask;
    ctx.r8.u64 = 1u << i;
    ctx.r7.u64 = ctx.r8.u32 & mask;
    if (ctx.r7.u32 != 0) {
      ctx.r4.u64 = self + 72u + 4u * i;
      ctx.r3.u64 = i;
      FG_CALL(C::__imp__XAudioGetVoiceCategoryVolume(ctx, base, s));
    }
  }
  u32 depth0 = 0; u64 raised0 = 0;
  if (!LockEnter<C>(ctx, base, s, depth0, raised0) || s.Stopped()) [[unlikely]] return false;
  if (!WalkList<true, C>(ctx, base, s, self, self + 52u)) return false;
  if (LdB(base, self + 68u) != 0) {
    u32 i = 0;
    do {
      const u32 head = LdW(base, self + 64u) + 24u * i + 12u;
      u32 depth; u64 raised;
      if (!LockEnter<C>(ctx, base, s, depth, raised) || s.Stopped()) return false;
      if (!WalkList<false, C>(ctx, base, s, self, head)) return false;
      i++;
    } while (i < LdB(base, self + 68u));
  }
  {
    ctx.r3.u64 = LdW(base, self + 24u);
    const u32 vt = LdW(base, ctx.r3.u32);
    ctx.r4.u64 = vt;
    const u32 fn = LdW(base, vt + 68u);
    FG_VCALL(fn);
  }
  ctx.r4.s64 = 1;
  ctx.r3.u64 = self;
  FG_ST(StW(s, base, self + 80u, 0));
  FG_CALL(C::sub_8241B3E8(ctx, base, s));
  ctx.r3.u64 = SX(kCs2);
  FG_ST(StW(s, base, self + 224u, 0));
  FG_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  ctx.r3.s64 = 0;
  FG_LEAVE();
  return true;
}
namespace n_8241B728_v2 {
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR3_AUDIO_V2_ON(23)) [[unlikely]] return ::banjo::hand::n_8241B728::Native<C>(ctx, base, s);
  B728Body<C>(ctx, base, s, ctx.r3.u32);
  return true;
}
}
namespace n_8242C6C8_v2 {
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR3_AUDIO_V2_ON(19)) [[unlikely]] return ::banjo::hand::n_8242C6C8::Native<C>(ctx, base, s);
  ctx.r3.u64 = LdW(base, kLibObj);
  B728Body<C>(ctx, base, s, ctx.r3.u32);
  return true;
}
}



// ---------------------------------------------------------------------------------------------------------------------
// The sound control thread's table entry functions (a few cache-missing loads each: the chain this -> table -> entry object -> vtable -> slot).
// ---------------------------------------------------------------------------------------------------------------------
constexpr u64 kEInvalidArg = 0xFFFFFFFF80070057ull;
#define FG_ENTER_LOCK(depth, raised) \
  u32 depth = 0; u64 raised = 0; \
  if (!LockEnter<C>(ctx, base, s, depth, raised) || s.Stopped()) [[unlikely]] return false
#define FG_LEAVE_LOCK() if (!LockLeave<C>(ctx, base, s) || s.Stopped()) [[unlikely]] return false

// sub_8242DEB0 SetEntry(this, index (byte of r4), r5, r6, r7): the entry object's vtable slot 4 as (obj, r5, r6, r7). Targets, by census: 82398428 (72 %),
// 8239CF20 (21 %), 8239A408 (7 %): direct calls.
template <class C, class S>
[[gnu::always_inline]] inline bool DEB0Body(PPCContext& __restrict ctx, u8* base, S& s) {
  const u32 self = ctx.r3.u32;
  const u32 idx = ctx.r4.u32 & 0xFFu;
  FG_ENTER(96);
  ctx.r4.u64 = ctx.r5.u64;
  ctx.r5.u64 = ctx.r6.u64;
  u32 e = 0;
  if (idx < LdB(base, self + 60u)) {
    e = (idx << 3) + LdW(base, self + 36u);
    ctx.r3.s64 = 0;
  } else {
    ctx.r3.u64 = kEInvalidArg;
  }
  if (ctx.r3.s32 >= 0) {
    ctx.r3.u64 = LdW(base, e);
    ctx.r6.u64 = ctx.r7.u64;
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 16u);
    if (fn == 0x82398428u) { C::sub_82398428(ctx, base, s); if (s.Stopped()) [[unlikely]] return false; }
    else if (fn == 0x8239CF20u) { C::sub_8239CF20(ctx, base, s); if (s.Stopped()) [[unlikely]] return false; }
    else if (fn == 0x8239A408u) { C::sub_8239A408(ctx, base, s); if (s.Stopped()) [[unlikely]] return false; }
    else FG_VCALL(fn);
  }
  FG_LEAVE();
  return true;
}
namespace n_8242DEB0_v2 {
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR3_AUDIO_V2_ON(25)) [[unlikely]] return ::banjo::hand::n_8242DEB0::Native<C>(ctx, base, s);
  DEB0Body<C>(ctx, base, s);
  return true;
}
}
// sub_82413DD8: under the critical section 0x8252A360, vtable slot 8 of this (r4..r7 passed on): by census always 8242DEB0, done inline.
namespace n_82413DD8_v2 {
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR3_AUDIO_V2_ON(24)) [[unlikely]] return ::banjo::hand::n_82413DD8::Native<C>(ctx, base, s);
  constexpr u32 kCs = 0x8252A360u;
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64, a5 = ctx.r5.u64, a6 = ctx.r6.u64, a7 = ctx.r7.u64;
  FG_ENTER(144);
  ctx.r3.u64 = SX(kCs);
  FG_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s));
  const u32 obj = u32(self);
  const u32 vt = LdW(base, obj);
  ctx.r3.u64 = obj;
  ctx.r4.u64 = a4; ctx.r5.u64 = a5; ctx.r6.u64 = a6; ctx.r7.u64 = a7;
  const u32 fn = LdW(base, vt + 32u);
  if (fn == 0x8242DEB0u) { if (!DEB0Body<C>(ctx, base, s)) return true; }
  else { FG_VCALL(fn); }
  const u64 res = ctx.r3.u64;
  ctx.r3.u64 = SX(kCs);
  FG_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  ctx.r3.u64 = res;
  FG_LEAVE();
  return true;
}
}

// sub_8242D628 (this, list): for each record (index byte, word) the entry's object, vtable slot 12 as (obj, word). By census the target is always 82412BE0
// (the adjustor: r3 += 16 and a tail call of 82417770): done as that. The objects of the first records are asked for before the first call.
namespace n_8242D628_v2 {
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR3_AUDIO_V2_ON(27)) [[unlikely]] return ::banjo::hand::n_8242D628::Native<C>(ctx, base, s);
  const u32 self = ctx.r3.u32, a4 = ctx.r4.u32;
  {
    const u32 n = LdB(base, a4), recs = LdW(base, a4 + 4u), arr = LdW(base, self + 72u);
    Pf(base, arr);
#pragma GCC unroll 4
    for (u32 k = 0; k < 4; ++k) if (k < n) Pf(base, LdW(base, arr + LdB(base, recs + 8u * k) * 12u + 4u));
  }
  FG_ENTER(128);
  u32 i = 0, off = 0;
  ctx.r3.s64 = 0;
  if (LdB(base, a4) != 0) {
    for (;;) {
      if (ctx.r3.s32 < 0) break;
      const u32 rec = LdW(base, a4 + 4u) + off;
      const u32 idx = LdB(base, rec);
      ctx.r4.u64 = LdW(base, rec + 4u);
      const u32 e = (idx * 12u) + LdW(base, self + 72u);
      ctx.r3.u64 = LdW(base, e + 4u);
      const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 48u);
      if (fn == 0x82412BE0u) {
        ctx.r3.s64 = ctx.r3.s64 + 16;
        C::sub_82417770(ctx, base, s); if (s.Stopped()) [[unlikely]] return true;
      } else {
        if (s.Open()) [[unlikely]] return true;
        FG_CALL_VIRTUAL(fn);
      }
      ++i; off += 8u;
      if (!(i < LdB(base, a4))) break;
    }
  }
  FG_LEAVE();
  return true;
}
}

// sub_8241CAD8 GetFlags(this, out): see audio_g2. The object at this+76 is asked for before the spin lock is taken; its vtable[9] is, by census,
// always 8241A4C0 (the byte at obj+168 to the record at r1+80, result 0): done inline.
namespace n_8241CAD8_v2 {
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR3_AUDIO_V2_ON(28)) [[unlikely]] return ::banjo::hand::n_8241CAD8::Native<C>(ctx, base, s);
  const u32 self = ctx.r3.u32, out = ctx.r4.u32;
  Pf(base, LdW(base, self + 76u));
  FG_ENTER(144);
  FG_ENTER_LOCK(dep, raised);
  (void)dep; (void)raised;
  ctx.r4.u64 = sp1 + 80u;
  const u32 o = LdW(base, self + 76u);
  ctx.r3.u64 = o;
  const u32 vt = LdW(base, o);
  const u32 fn = LdW(base, vt + 36u);
  if (fn == 0x8241A4C0u) {
    if (!StB(s, base, sp1 + 80u, LdB(base, o + 168u))) return true;
    ctx.r3.s64 = 0;
  } else {
    FG_VCALL(fn);
  }
  const u64 r29 = ctx.r3.u64;
  if (int32_t(r29) >= 0) {
    const u32 a = LdB(base, self + 61u), b = LdB(base, sp1 + 80u);
    if (!StB(s, base, out, a | b)) return true;
  }
  FG_LEAVE_LOCK();
  ctx.r3.u64 = r29;
  FG_LEAVE();
  return true;
}
}

// ---------------------------------------------------------------------------------------------------------------------
// sub_82425F60 (bit 20): the unity-rate float source for 4 channels (fence/pgr3_audio: Unity<FmtFloat, 4>), NEON.
//   out[c][i] = in[4 i + c] * g_i  (fmuls, i.e. the float product), g_0 = the state's gain, g_{i+1} = g_i + d (fadds, the float sum), d = (target - g) / float(room)
// as the scalar native, with the same declines (n <= 0 or > 256, no channels, ranges that are not one stretch of memory or overlap, a NaN in any
// output or in the final gain), the same state words and the same flush-mode state. The only change is how the products are made: four frames at a
// time. ld4 deinterleaves the four frames to four channel rows, rev32 turns the big-endian words round, the four rows are multiplied by the vector
// of the four frames' gains, the products are checked for NaN (a compare of each with itself), turned round again and put in a 4 KB buffer
// (the output is written only when no NaN was found: a decline writes nothing). The gains are the same float sums in the same order: when d is
// zero, g_i = fl(g_0 + d) for every i >= 1 (a fixed point), so the chain of adds (5 cycles each on an A57) is not run at all.
// ---------------------------------------------------------------------------------------------------------------------
namespace fa = ::banjo::hand::pgr3_sdk_audio;
[[gnu::always_inline]] inline FG_T(float32x4_t) BeRev(FG_T(uint32x4_t) v) { return FG_V(vreinterpretq_f32_u8)(FG_V(vrev32q_u8)(FG_V(vreinterpretq_u8_u32)(v))); }
[[gnu::always_inline]] inline FG_T(uint8x16_t) BeOut(FG_T(float32x4_t) v) { return FG_V(vrev32q_u8)(FG_V(vreinterpretq_u8_f32)(v)); }
namespace n_82425F60_v2 {
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR3_AUDIO_V2_ON(20)) [[unlikely]] return ::banjo::hand::n_82425F60::Native(ctx, base, s);
  constexpr u32 chans = 4;
  const u32 st = ctx.r3.u32;
  if (!fa::Straight(st, fa::kStateBytes)) [[unlikely]] return false;
  const u32 pos = fa::GetW(base, st + 8);
  const u32 ch = fa::GetB(base, st + 13);
  const u32 outpos = fa::GetW(base, st + 28);
  const u32 cap = fa::GetW(base, st + 24);
  const u32 frames = fa::GetW(base, st + 4);
  const u32 outbuf = fa::GetW(base, st + 20);
  const u32 inbuf = fa::GetW(base, st + 0);
  const int32_t avail = int32_t(frames - pos), room = int32_t(cap - outpos);
  const int32_t n = avail < room ? avail : room;
  if (n <= 0 || n > int32_t(fa::kMaxFrames) || ch == 0) [[unlikely]] return false;
  const u32 inptr = u32(u32(int32_t(ch) * int32_t(pos)) << 2) + inbuf;
  const u32 outptr = (outpos << 2) + outbuf;
  const u64 in_bytes = (u64(n) * chans) << 2;
  const u64 out_bytes = u64(chans - 1) * 1024 + u64(n) * 4;
  if (!fa::Straight(inptr, in_bytes) || !fa::Straight(outptr, out_bytes)) [[unlikely]] return false;
  if (fa::Overlap(outptr, out_bytes, inptr, in_bytes) || fa::Overlap(outptr, out_bytes, st, fa::kStateBytes)) [[unlikely]] return false;
  const u8* ip = ::banjo::hot::Raw(base, inptr);
  const u32 csr0 = ctx.fpscr.csr;
  ctx.fpscr.disableFlushMode();
  ip = fa::FenceP(ip);
  double g = fa::GetFdF(base, st + 36);
  const double target = fa::GetFdF(base, st + 40);
  const double d = REX_FDIVS(REX_FSUBS(target, g), fa::IntToSingle(int64_t(room)));
  const float df = float(d);
  float gc = float(g);
  alignas(16) u8 tmp[4 * 1024];
  const u32 nb = u32(n) >> 2;
  FG_T(uint32x4_t) okacc = FG_V(vdupq_n_u32)(0xFFFFFFFFu);
  if (df == 0.0f) {
    // d is zero: g_0 = the gain, g_i = fl(g_0 + d) for every i >= 1.
    const float g1 = gc + df;
    FG_T(float32x4_t) gv = FG_V(vsetq_lane_f32)(gc, FG_V(vdupq_n_f32)(g1), 0);
    for (u32 b = 0; b < nb; ++b) {
      const FG_T(uint32x4x4_t) r = FG_V(vld4q_u32)(reinterpret_cast<const uint32_t*>(ip + 64u * b));
      const FG_T(float32x4_t) p0 = FG_V(vmulq_f32)(BeRev(r.val[0]), gv), p1 = FG_V(vmulq_f32)(BeRev(r.val[1]), gv);
      const FG_T(float32x4_t) p2 = FG_V(vmulq_f32)(BeRev(r.val[2]), gv), p3 = FG_V(vmulq_f32)(BeRev(r.val[3]), gv);
      okacc = FG_V(vandq_u32)(okacc, FG_V(vandq_u32)(FG_V(vandq_u32)(FG_V(vceqq_f32)(p0, p0), FG_V(vceqq_f32)(p1, p1)), FG_V(vandq_u32)(FG_V(vceqq_f32)(p2, p2), FG_V(vceqq_f32)(p3, p3))));
      FG_V(vst1q_u8)(tmp + 16u * b, BeOut(p0)); FG_V(vst1q_u8)(tmp + 1024u + 16u * b, BeOut(p1));
      FG_V(vst1q_u8)(tmp + 2048u + 16u * b, BeOut(p2)); FG_V(vst1q_u8)(tmp + 3072u + 16u * b, BeOut(p3));
      gv = FG_V(vdupq_n_f32)(g1);
    }
    if (nb) gc = g1;
    // frames of the tail: g_i for i >= 1 is g1; g_0 only if there was no block
    for (u32 i = nb * 4u; i < u32(n); ++i) {
      const float gi = (i == 0) ? gc : g1;
      for (u32 c = 0; c < chans; ++c) {
        uint32_t w; std::memcpy(&w, ip + 16u * i + 4u * c, 4);
        const float p = std::bit_cast<float>(__builtin_bswap32(w)) * gi;
        if (p != p) okacc = FG_V(vdupq_n_u32)(0);
        const u32 pw = __builtin_bswap32(std::bit_cast<u32>(p));
        std::memcpy(tmp + 1024u * c + 4u * i, &pw, 4);
      }
    }
    if (n > 0) gc = g1;   // g_n: at least one add was made (n >= 1)
  } else {
    for (u32 b = 0; b < nb; ++b) {
      const float g1 = gc + df, g2 = g1 + df, g3 = g2 + df;
      FG_T(float32x4_t) gv = FG_V(vsetq_lane_f32)(g3, FG_V(vsetq_lane_f32)(g2, FG_V(vsetq_lane_f32)(g1, FG_V(vdupq_n_f32)(gc), 1), 2), 3);
      const FG_T(uint32x4x4_t) r = FG_V(vld4q_u32)(reinterpret_cast<const uint32_t*>(ip + 64u * b));
      const FG_T(float32x4_t) p0 = FG_V(vmulq_f32)(BeRev(r.val[0]), gv), p1 = FG_V(vmulq_f32)(BeRev(r.val[1]), gv);
      const FG_T(float32x4_t) p2 = FG_V(vmulq_f32)(BeRev(r.val[2]), gv), p3 = FG_V(vmulq_f32)(BeRev(r.val[3]), gv);
      okacc = FG_V(vandq_u32)(okacc, FG_V(vandq_u32)(FG_V(vandq_u32)(FG_V(vceqq_f32)(p0, p0), FG_V(vceqq_f32)(p1, p1)), FG_V(vandq_u32)(FG_V(vceqq_f32)(p2, p2), FG_V(vceqq_f32)(p3, p3))));
      FG_V(vst1q_u8)(tmp + 16u * b, BeOut(p0)); FG_V(vst1q_u8)(tmp + 1024u + 16u * b, BeOut(p1));
      FG_V(vst1q_u8)(tmp + 2048u + 16u * b, BeOut(p2)); FG_V(vst1q_u8)(tmp + 3072u + 16u * b, BeOut(p3));
      gc = g3 + df;
    }
    for (u32 i = nb * 4u; i < u32(n); ++i) {
      for (u32 c = 0; c < chans; ++c) {
        uint32_t w; std::memcpy(&w, ip + 16u * i + 4u * c, 4);
        const float p = std::bit_cast<float>(__builtin_bswap32(w)) * gc;
        if (p != p) okacc = FG_V(vdupq_n_u32)(0);
        const u32 pw = __builtin_bswap32(std::bit_cast<u32>(p));
        std::memcpy(tmp + 1024u * c + 4u * i, &pw, 4);
      }
      gc = gc + df;
    }
  }
  const u32 gw = std::bit_cast<u32>(gc);
  const bool nan = (FG_V(vgetq_lane_u64)(FG_V(vreinterpretq_u64_u32)(okacc), 0) & FG_V(vgetq_lane_u64)(FG_V(vreinterpretq_u64_u32)(okacc), 1)) != ~0ull || ((gw << 1) > 0xFF000000u);
  if (nan) [[unlikely]] return fa::DeclineFlush(ctx, csr0);
  for (u32 c = 0; c < chans; ++c)
    if (!s.Note(outptr + c * 1024u, u32(n) * 4u)) [[unlikely]] return true;
  if (!s.Note(st + 8, 4) || !s.Note(st + 28, 4) || !s.Note(st + 36, 4)) [[unlikely]] return true;
  u8* op = ::banjo::hot::Raw(base, outptr);
  for (u32 c = 0; c < chans; ++c) {
    u8* d8 = op + c * 1024u; const u8* t8 = tmp + c * 1024u;
    u32 i = 0;
    for (; i + 16u <= u32(n); i += 16u) {   // 64 bytes a time (the compiler pairs the four 16-byte moves into two ldp / stp)
      const FG_T(uint8x16_t) c0 = FG_V(vld1q_u8)(t8 + 4u * i), c1 = FG_V(vld1q_u8)(t8 + 4u * i + 16u), c2 = FG_V(vld1q_u8)(t8 + 4u * i + 32u), c3 = FG_V(vld1q_u8)(t8 + 4u * i + 48u);
      FG_V(vst1q_u8)(d8 + 4u * i, c0); FG_V(vst1q_u8)(d8 + 4u * i + 16u, c1); FG_V(vst1q_u8)(d8 + 4u * i + 32u, c2); FG_V(vst1q_u8)(d8 + 4u * i + 48u, c3);
    }
    for (; i + 4u <= u32(n); i += 4u) FG_V(vst1q_u8)(d8 + 4u * i, FG_V(vld1q_u8)(t8 + 4u * i));
    for (; i < u32(n); ++i) std::memcpy(d8 + 4u * i, t8 + 4u * i, 4);
    fa::CardStores(base, outptr + c * 1024u, u32(n), 4);
  }
  const u32 in_end = inptr + u32(in_bytes);
  const u32 out_end = outptr + u32(n) * 4u;
  const u32 q = (in_end - inbuf) / (ch << 2);
  const u32 newpos = q < frames ? q : frames;
  const u32 o = (out_end - outbuf) >> 2;
  const u32 newout = o < cap ? o : cap;
  fa::St32(::banjo::hot::Raw(base, st + 8), newpos);
  ::banjo::hot::Card(base, st + 8, 4);
  fa::St32(::banjo::hot::Raw(base, st + 36), gw);
  ::banjo::hot::Card(base, st + 36, 4);
  fa::St32(::banjo::hot::Raw(base, st + 28), newout);
  ::banjo::hot::Card(base, st + 28, 4);
  return true;
}
}

}  // namespace pgr3_audio_fast_glue

namespace n_8242D818_v2 = pgr3_audio_fast_glue::n_8242D818_v2;
namespace n_8242EAB8_v2 = pgr3_audio_fast_glue::n_8242EAB8_v2;
namespace n_8242DF98_v2 = pgr3_audio_fast_glue::n_8242DF98_v2;
namespace n_8241CBC0_v2 = pgr3_audio_fast_glue::n_8241CBC0_v2;
namespace n_8241DA20_v2 = pgr3_audio_fast_glue::n_8241DA20_v2;
namespace n_8241B728_v2 = pgr3_audio_fast_glue::n_8241B728_v2;
namespace n_8242C6C8_v2 = pgr3_audio_fast_glue::n_8242C6C8_v2;
namespace n_82425F60_v2 = pgr3_audio_fast_glue::n_82425F60_v2;
namespace n_8242DEB0_v2 = pgr3_audio_fast_glue::n_8242DEB0_v2;
namespace n_82413DD8_v2 = pgr3_audio_fast_glue::n_82413DD8_v2;
namespace n_8242D628_v2 = pgr3_audio_fast_glue::n_8242D628_v2;
namespace n_8241CAD8_v2 = pgr3_audio_fast_glue::n_8241CAD8_v2;

}  // namespace banjo::hand
