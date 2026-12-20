// Beautiful Katamari: SDK library natives ported from Project Gotham Racing 4 (pgr3_sdk_audio_g2_natives.h) by tools/port_natives.py.
// Written by that tool: do not edit. Only the natives whose function is the same instruction sequence in both
// games are here, with every guest address replaced by Katamari's; helpers come along when all their addresses map.
#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <rex/ppc/diet_ops.h>

#include <rex/ppc/context.h>
#include <simde/x86/sse2.h>
#include "cpu/banjo_hot_common.h"

#ifndef PGR3_SDK_AUDIO_G2_OFF
#define PGR3_SDK_AUDIO_G2_OFF 0
#endif

#ifdef PGR3_CALL_VIRTUAL
#define G2_CALL_VIRTUAL(fn) PGR3_CALL_VIRTUAL(fn)
#else
#define G2_CALL_VIRTUAL(fn) REX_CALL_INDIRECT_FUNC(fn)
#endif

namespace banjo::hand {

namespace pgr3_sdk_audio_g2 {

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;
using s64 = int64_t;

[[gnu::always_inline]] inline u32 LdW(u8* base, u32 a) { u32 v; std::memcpy(&v, ::banjo::hot::Raw(base, a), 4); return __builtin_bswap32(v); }
[[gnu::always_inline]] inline u32 LdH(u8* base, u32 a) { uint16_t v; std::memcpy(&v, ::banjo::hot::Raw(base, a), 2); return __builtin_bswap16(v); }
[[gnu::always_inline]] inline u32 LdB(u8* base, u32 a) { return *::banjo::hot::Raw(base, a); }
// A guest store: recorded first (false = the guard's run is over: the native returns true at once), then made, then the
// page's store card marked (the generated code's REX_STORE_*_C). The S forms are the stack's: no card (REX_STORE_D_U32).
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
template <class S> [[gnu::always_inline]] inline bool StWs(S& s, u8* base, u32 a, u32 v) {
  if (!s.Note(a, 4)) [[unlikely]] return false;
  v = __builtin_bswap32(v); std::memcpy(::banjo::hot::Raw(base, a), &v, 4); return true;
}
// stfs of a loaded single's bits (lfs then stfs: a signalling NaN is quieted), and the float load as the generated code makes it
[[gnu::always_inline]] inline u32 QuietBits(u32 w) { return rex::ppc::QuietSingleBits(w); }

// a `lis` constant in a register: sign-extended to 64 bits as the generated code has it
[[gnu::always_inline]] constexpr u64 SX(u32 v) { return u64(int64_t(int32_t(v))); }

#define G2_ST(call) do { if (!(call)) [[unlikely]] return true; } while (0)


#define G2_CALL_B(x) do { x; if (s.Stopped()) [[unlikely]] return false; } while (0)
#define G2_ENTER(N) \
  const u32 sp0 = ctx.r1.u32, sp1 = sp0 - (N); \
  { bool ok_ = true; REX_CHAIN_STORE(ok_ = StWs(s, base, sp1, sp0)); if (!ok_) [[unlikely]] return true; } \
  ctx.r1.u32 = sp1
#define G2_LEAVE() ctx.r1.u32 = sp0
#define G2_CALL(x) do { x; if (s.Stopped()) [[unlikely]] return true; } while (0)
#define G2_VCALL(t) do { if (s.Open()) [[unlikely]] return true; G2_CALL_VIRTUAL(t); } while (0)
constexpr u64 kEInvalidArg = 0xFFFFFFFF80070057ull;  // lis r3,-32761; ori r3,r3,87 (sign-extended)

// ---- the library's critical section and XAudio's recursive spin lock object at 0x825F7C50 (+4 depth, +8 owner thread (r13),
// +12 the saved IRQL byte): taken with KeRaiseIrqlToDpcLevel + KeAcquireSpinLockAtRaisedIrql, released with
// KeReleaseSpinLockFromRaisedIrql + KfLowerIrql, in the original's order (lock order is behaviour). ----
constexpr u32 kCs = 0x825C2344u;
constexpr u32 kLock = 0x825F7C50u;
template <class C, class S>
[[gnu::always_inline]] inline bool LockEnter(PPCContext& __restrict ctx, u8* base, S& s, u32& depth, u64& raised) {
  G2_CALL_B(C::__imp__KeRaiseIrqlToDpcLevel(ctx, base, s));
  raised = ctx.r3.u64;
  const u32 me = ctx.r13.u32;
  u32 d = LdW(base, kLock + 4u);
  if (d == 0 || me != LdW(base, kLock + 8u)) {
    ctx.r3.u64 = SX(kLock);
    G2_CALL_B(C::__imp__KeAcquireSpinLockAtRaisedIrql(ctx, base, s));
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
  G2_CALL_B(C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s));
  ctx.r3.u64 = saved;
  G2_CALL_B(C::__imp__KfLowerIrql(ctx, base, s));
  return true;
}
template <class C, class S>
[[gnu::always_inline]] inline bool LockLeave(PPCContext& __restrict ctx, u8* base, S& s) {
  return LockLeaveWith<C>(ctx, base, s, LdW(base, kLock + 4u));
}
#define G2_ENTER_LOCK(depth, raised) \
  u32 depth = 0; u64 raised = 0; \
  if (!LockEnter<C>(ctx, base, s, depth, raised) || s.Stopped()) [[unlikely]] return true
#define G2_LEAVE_LOCK() if (!LockLeave<C>(ctx, base, s) || s.Stopped()) [[unlikely]] return true

// sub_8246AB18: GetByte168(this, out): *out = byte at this+168; returns 0.
// Ported by tools/port_natives.py from PGR4 native 8241A4C0 (same instructions, addresses remapped).
namespace n_8246AB18 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8246AB18)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 v = LdB(base, ctx.r3.u32 + 168u);
  G2_ST(StB(s, base, ctx.r4.u32, v));
  ctx.r3.s64 = 0;
  return true;
}
}

// sub_8246CB88: FillDescriptor(out): out.b0 = 4, out.h2 = the halfword at 0x82005A70, out.b4 = 0; returns 0.
// Ported by tools/port_natives.py from PGR4 native 824183A0 (same instructions, addresses remapped).
namespace n_8246CB88 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8246CB88)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 d = ctx.r4.u32;
  G2_ST(StB(s, base, d, 4u));
  const u32 h = LdH(base, 0x82005A70u);
  G2_ST(StB(s, base, d + 4u, 0u));
  G2_ST(StH(s, base, d + 2u, h));
  ctx.r3.s64 = 0;
  return true;
}
}

// sub_8246AB28: GetFloat108(this, out): the float at this+108 copied to *out (a signalling NaN quieted); returns 0.
// Ported by tools/port_natives.py from PGR4 native 8241A4D0 (same instructions, addresses remapped).
namespace n_8246AB28 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8246AB28)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 w = LdW(base, ctx.r3.u32 + 108u);
  ctx.r3.s64 = 0;
  G2_ST(StW(s, base, ctx.r4.u32, QuietBits(w)));
  return true;
}
}

// sub_8246CBC0: GetFrames(this, out): *out = halfword(this+104) * word(this+116) (low 32 bits); returns 0.
// Ported by tools/port_natives.py from PGR4 native 8241A4F0 (same instructions, addresses remapped).
namespace n_8246CBC0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8246CBC0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const u32 h = LdH(base, self + 104u), w = LdW(base, self + 116u);
  G2_ST(StW(s, base, ctx.r4.u32, h * w));
  ctx.r3.s64 = 0;
  return true;
}
}

// sub_8246CBE0: SetFrames(this, *in): word(this+116) = *in / halfword(this+104) (unsigned); a zero divisor traps in the original: declined; returns 0.
// Ported by tools/port_natives.py from PGR4 native 8241A510 (same instructions, addresses remapped).
namespace n_8246CBE0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8246CBE0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const u32 n = LdW(base, ctx.r4.u32);
  const u32 d = LdH(base, self + 104u);
  if (d == 0) [[unlikely]] return false;
  G2_ST(StW(s, base, self + 116u, n / d));
  ctx.r3.s64 = 0;
  return true;
}
}

// sub_8246ABF8: GetWord164(this, out): *out = word at this+164; returns 0.
// Ported by tools/port_natives.py from PGR4 native 8241A530 (same instructions, addresses remapped).
namespace n_8246ABF8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8246ABF8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 v = LdW(base, ctx.r3.u32 + 164u);
  G2_ST(StW(s, base, ctx.r4.u32, v));
  ctx.r3.s64 = 0;
  return true;
}
}

// sub_82470AE0: GetWords52(this, out): the two words at this+52 copied to out (word by word); returns 0.
// Ported by tools/port_natives.py from PGR4 native 8241CFF8 (same instructions, addresses remapped).
namespace n_82470AE0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82470AE0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 src = ctx.r3.u32 + 52u, dst = ctx.r4.u32;
  const u32 a = LdW(base, src);
  G2_ST(StW(s, base, dst, a));
  const u32 b = LdW(base, src + 4u);
  G2_ST(StW(s, base, dst + 4u, b));
  ctx.r3.s64 = 0;
  return true;
}
}

// sub_8246FDA8: calls vtable[5] of the object at this - 8 (the original reads the vtable at address 0 for a null this: declined); tail.
// Ported by tools/port_natives.py from PGR4 native 8241C348 (same instructions, addresses remapped).
namespace n_8246FDA8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8246FDA8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  if (ctx.r3.u32 == 0) [[unlikely]] return false;
  ctx.r3.s64 = ctx.r3.s64 - 8;
  const u32 vt = LdW(base, ctx.r3.u32);
  const u32 fn = LdW(base, vt + 20u);
  G2_VCALL(fn);
  return true;
}
}

// sub_8246FDC8: calls vtable[6] of the object at this - 8 (the original reads the vtable at address 0 for a null this: declined); tail.
// Ported by tools/port_natives.py from PGR4 native 8241C368 (same instructions, addresses remapped).
namespace n_8246FDC8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8246FDC8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  if (ctx.r3.u32 == 0) [[unlikely]] return false;
  ctx.r3.s64 = ctx.r3.s64 - 8;
  const u32 vt = LdW(base, ctx.r3.u32);
  const u32 fn = LdW(base, vt + 24u);
  G2_VCALL(fn);
  return true;
}
}

// sub_8246AC08: GetInfo(this, out, outByte): when out is not null the 14 words at (this+16)+32 are copied to it (word by word); when outByte is not null the
// byte at (this+16)+153 goes to it; returns 0.
// Ported by tools/port_natives.py from PGR4 native 824184C8 (same instructions, addresses remapped).
namespace n_8246AC08 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8246AC08)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 sub = ctx.r3.u32 + 16u, out = ctx.r4.u32, outByte = ctx.r5.u32;
  if (out != 0) {
    for (u32 k = 0; k < 14; k++) G2_ST(StW(s, base, out + 4u * k, LdW(base, sub + 32u + 4u * k)));
  }
  ctx.r3.s64 = 0;
  if (outByte != 0) G2_ST(StB(s, base, outByte, LdB(base, sub + 153u)));
  return true;
}
}

// sub_8246FE08: LookupEntry(this, id): entries of 8 bytes: ids 0..127 in the table this->12 (count this+8), ids 128..255 in the table this->20 (count
// this+16, index id-128); the entry's pointer when both of its words are non-zero and the id is below the count, else 0.
// Ported by tools/port_natives.py from PGR4 native 8241C388 (same instructions, addresses remapped).
namespace n_8246FE08 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8246FE08)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, id = ctx.r4.u32 & 0xFFu;
  u64 e = 0;
  u32 idx, cnt, tbl;
  if (id > 127) { idx = id - 128u; cnt = LdW(base, self + 16u); } else { idx = id; cnt = LdW(base, self + 8u); }
  if (idx < cnt) {
    tbl = LdW(base, id > 127 ? self + 20u : self + 12u);
    const u64 p = u64(idx << 3) + u64(tbl);
    if (LdW(base, u32(p) + 4u) != 0 && LdW(base, u32(p)) != 0) e = p;
  }
  ctx.r3.u64 = e;
  return true;
}
}

// sub_82470158: ClearEntries(this, list): for each of the n = byte(list+0) ids (bytes at list->4, an id is 128 and above) below the count this+16 whose entry in the table
// this->20 (8 bytes) has both words non-zero, the two words are cleared. Returns 0.
// Ported by tools/port_natives.py from PGR4 native 8241C6F0 (same instructions, addresses remapped).
namespace n_82470158 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82470158)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, list = ctx.r4.u32;
  if (LdB(base, list) != 0) {
    u32 i = 0;
    do {
      const u32 ids = LdW(base, list + 4u);
      const u32 cnt = LdW(base, self + 16u);
      const u32 j = LdB(base, ids + i) - 128u;
      if (j < cnt) {
        const u32 tbl = LdW(base, self + 20u);
        const u64 p = u64(j << 3) + u64(tbl);
        if (LdW(base, u32(p) + 4u) != 0 && LdW(base, u32(p)) != 0 && u32(p) != 0) {
          G2_ST(StW(s, base, u32(p), 0u));
          G2_ST(StW(s, base, u32(p) + 4u, 0u));
        }
      }
      i += 1u;
    } while (i < LdB(base, list));
  }
  ctx.r3.s64 = 0;
  return true;
}
}

// sub_82470470: DescribeFormat(src, out): out.b1 = (src.b0 == 3 ? the sum of the bytes at src+12+8*i over the n = byte(src+4) entries : byte(src+4)), out.b0 = 0,
// out.w4 = 48000. r3 is the byte(src+4) in the second case and unchanged in the first.
// Ported by tools/port_natives.py from PGR4 native 8241CA08 (same instructions, addresses remapped).
namespace n_82470470 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82470470)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 src = ctx.r3.u32, out = ctx.r4.u32;
  if (LdB(base, src) == 3) {
    const u32 n = LdB(base, src + 4u);
    u32 sum = 0;
    if (n != 0) { u32 i = 0; do { sum += LdB(base, src + 8u * i + 12u); i = (i + 1u) & 0xFFu; } while (i < n); }
    G2_ST(StB(s, base, out + 1u, sum));
  } else {
    const u32 b = LdB(base, src + 4u);
    ctx.r3.u64 = b;
    G2_ST(StB(s, base, out + 1u, b));
  }
  G2_ST(StB(s, base, out, 0u));
  G2_ST(StW(s, base, out + 4u, 48000u));
  return true;
}
}

// sub_82471560: GetFormatRecord(this, out): a 32-byte record: zeroed, out.b1 = byte(this+1), out.w4 = 48000, out.w8 = this+12, out.w16 = this+20, out.w20 = this+24,
// out.b24 = byte(this+8) (1 for 0), out.b25 = byte(this+9) (6 for 0), out.w28 = this+16.
// Ported by tools/port_natives.py from PGR4 native 8241DA88 (same instructions, addresses remapped).
namespace n_82471560 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82471560)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, out = ctx.r4.u32;
  for (u32 k = 0; k < 8; k++) G2_ST(StW(s, base, out + 4u * k, 0u));
  G2_ST(StB(s, base, out, 0u));
  const u32 b1 = LdB(base, self + 1u);
  G2_ST(StB(s, base, out + 1u, b1));
  G2_ST(StW(s, base, out + 4u, 48000u));
  const u32 w12 = LdW(base, self + 12u);
  G2_ST(StW(s, base, out + 8u, w12));
  const u32 w20 = LdW(base, self + 20u);
  G2_ST(StW(s, base, out + 16u, w20));
  const u32 w24 = LdW(base, self + 24u);
  G2_ST(StW(s, base, out + 20u, w24));
  u32 b8 = LdB(base, self + 8u);
  if (b8 == 0) b8 = 1;
  G2_ST(StB(s, base, out + 24u, b8));
  u32 b9 = LdB(base, self + 9u);
  if (b9 == 0) b9 = 6;
  G2_ST(StB(s, base, out + 25u, b9));
  const u32 w16 = LdW(base, self + 16u);
  G2_ST(StW(s, base, out + 28u, w16));
  return true;
}
}

// sub_82484938: NextPrime(n): 1 for n <= 1, 9973 for n >= 9973, else the entry of the table of 1230 primes at 0x82006FB0 found by the original's binary
// search (the table entry equal to n, else the one where the search settles). 23 callers.
// Ported by tools/port_natives.py from PGR4 native 8241DF70 (same instructions, addresses remapped).
namespace n_82484938 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82484938)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S&) {
  if (kOff) return false;
  const u32 n = ctx.r3.u32;
  if (n <= 1u) { ctx.r3.s64 = 1; return true; }
  if (n >= 9973u) { ctx.r3.s64 = 9973; return true; }
  constexpr u32 tbl = 0x82006FB0u;
  u32 lo = 0, hi = 1229, mid = 1;
  for (;;) {
    const u32 old = mid;
    mid = (hi + lo) >> 1;
    const u32 v = LdW(base, tbl + 4u * mid);
    if (v == n) break;
    if (v > n) hi = mid - 1u; else lo = mid + 1u;
    if (mid == old) break;
  }
  ctx.r3.u64 = LdW(base, tbl + 4u * mid);
  return true;
}
}

// The object list of the engine object (the word at 0x825F7C6C): objects with a state byte at +61 (bit 0 = failed, bit 6 = queued) are chained by a node at
// object + the offset word at engine+36 into the circular list headed at engine+28 (+0 next, +4 previous).
constexpr u32 kEngine = 0x825F7C6Cu;

// sub_8246A310: constructor: the vtable word of this = 0x82005A78, sub_82473F78(this+4) (two list heads); returns (the result register is dead in the build).
// Ported by tools/port_natives.py from PGR4 native 824178E0 (same instructions, addresses remapped).
namespace n_8246A310 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8246A310)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  ctx.r3.s64 = int64_t(self) + 4;
  G2_ST(StW(s, base, u32(self), 0x82005A78u));
  G2_CALL(C::__imp__sub_82473F78(ctx, base, s));
  REX_DEAD_DEF(r3, ctx.r3.u64 = self);
  G2_LEAVE();
  return true;
}
}

// sub_8246A368: Init(this, src, a, b): the 14 words at src are copied to this+32; this+92 = the float at 0x82003DAC (1.0), this+88 = 1 (halfword),
// this+152 = 32 (byte), this+90 = 1 (halfword), this+96 = the float at 0x82003DA8 (0.0), this+148 = 0; then a tail call of sub_82473EB8(this+4, a, b).
// Ported by tools/port_natives.py from PGR4 native 82417938 (same instructions, addresses remapped).
namespace n_8246A368 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8246A368)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a5 = ctx.r5.u64, a7 = ctx.r7.u64;
  const u32 src = ctx.r4.u32, me = u32(self);
  for (u32 k = 0; k < 14; k++) G2_ST(StW(s, base, me + 32u + 4u * k, LdW(base, src + 4u * k)));
  const u32 f1 = REX_RO_CFG_U32(0x82003DAC, 0x3F800000u, LdW(base, 0x82003DACu));
  G2_ST(StW(s, base, me + 92u, QuietBits(f1)));
  G2_ST(StH(s, base, me + 88u, 1u));
  G2_ST(StB(s, base, me + 152u, 32u));
  G2_ST(StH(s, base, me + 90u, 1u));
  const u32 f0 = REX_RO_CFG_U32(0x82003DA8, 0x0u, LdW(base, 0x82003DA8u));
  G2_ST(StW(s, base, me + 96u, QuietBits(f0)));
  G2_ST(StW(s, base, me + 148u, 0u));
  ctx.r4.u64 = a5;
  ctx.r5.u64 = a7;
  ctx.r3.s64 = int64_t(self) + 4;
  C::sub_82473EB8(ctx, base, s);
  return true;
}
}

// sub_82473E80: destructor body: sub_8246E608(this+12), sub_8246E608(this); returns the last result.
// Ported by tools/port_natives.py from PGR4 native 8241E070 (same instructions, addresses remapped).
namespace n_82473E80 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82473E80)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  ctx.r3.s64 = int64_t(self) + 12;
  G2_CALL(C::__imp__sub_8246E608(ctx, base, s));
  ctx.r3.u64 = self;
  G2_CALL(C::__imp__sub_8246E608(ctx, base, s));
  G2_LEAVE();
  return true;
}
}

// sub_8246CC70: destructor body of the sink object: the vtable words of this (0x82005C28), this+4 (0x82005C00) and this+16 (0x82005BB0) are set, then
// sub_82464318(this+4); returns this.
// Ported by tools/port_natives.py from PGR4 native 8241A558 (same instructions, addresses remapped).
namespace n_8246CC70 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8246CC70)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  ctx.r3.s64 = int64_t(self) + 4;
  G2_ST(StW(s, base, u32(self), 0x82005C28u));
  G2_ST(StW(s, base, u32(self) + 4u, 0x82005C00u));
  G2_ST(StW(s, base, u32(self) + 16u, 0x82005BB0u));
  G2_CALL(C::__imp__sub_82464318(ctx, base, s));
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}

// The free glue of the deleting destructors: when bit 0 of the flags argument is set the object is freed: sub_8246A9C8(<dead>, this, 0x60820000).
#define G2_FREE_THIS(self) do { \
    ctx.r5.u64 = 0x60820000ull; ctx.r4.u64 = (self); \
    REX_DEAD_DEF(r3, ctx.r3.s64 = int64_t(0xFFFFFFFF82950000ll) - 25448); \
    G2_CALL(C::__imp__sub_8246A9C8(ctx, base, s)); } while (0)

// sub_8246A4F0: SetFormat(this, src, flag): E_UNEXPECTED (0x8000FFFF) when bit 0 of the byte this+152 is set or the list at this+4 has an element; otherwise the 14 words at src are
// copied to this+32, byte(this+153) = flag, and vtable[16](this, <fn>, f1 = the float at 0x82003DA8 (0.0)) is tail called.
// Ported by tools/port_natives.py from PGR4 native 82417AC0 (same instructions, addresses remapped).
namespace n_8246A4F0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8246A4F0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, src = ctx.r4.u32;
  const u32 flag = ctx.r5.u32;
  bool bad = (LdB(base, self + 152u) & 1u) != 0;
  if (!bad) {
    const u32 head = self + 4u;
    const u32 nx = LdW(base, head);
    if (head != nx) bad = (nx - LdW(base, head + 8u)) != 0;
  }
  if (bad) { ctx.r3.u64 = 0xFFFFFFFF8000FFFFull; return true; }
  for (u32 k = 0; k < 14; k++) G2_ST(StW(s, base, self + 32u + 4u * k, LdW(base, src + 4u * k)));
  const u32 vt = LdW(base, self);
  G2_ST(StB(s, base, self + 153u, flag));
  { const u32 w = REX_RO_U32(0x82003DA8, 0x00000000); ctx.f1.f64 = rex::ppc::SingleToDoubleAnyMode(w); }
  const u32 fn = LdW(base, vt + 64u);
  ctx.r6.u64 = vt;
  ctx.r4.u64 = fn;
  G2_VCALL(fn);
  return true;
}
}

// sub_82470788: SetEffective(this): the object at this+76 gets vtable[20](obj, f1 = gain(this+140) * scale), scale = the float at engine+4*(b+18) for the index byte
// b = this+144 below 2 (the engine object = the word at 0x825F7C6C), else 1.0 (the word at 0x82003DAC); tail call.
// Ported by tools/port_natives.py from PGR4 native 8241CC98 (same instructions, addresses remapped).
namespace n_82470788 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82470788)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const u32 b = LdB(base, self + 144u);
  double f0;
  ctx.fpscr.disableFlushMode();
  if (b < 2u) {
    const u32 eng = LdW(base, kEngine);
    f0 = double(REX_LOAD_F32((b + 18u) * 4u + eng));
  } else {
    const u32 w = REX_RO_U32(0x82003DAC, 0x3F800000); float fl; std::memcpy(&fl, &w, 4);
    f0 = double(fl);
  }
  const u32 obj = LdW(base, self + 76u);
  REX_FLUSH_KNOWN_OFF();
  const double f13 = double(REX_LOAD_D_F32(self, 140));
  ctx.f1.f64 = REX_FMULS(f13, f0);
  ctx.r3.u64 = obj;
  const u32 vt = LdW(base, obj);
  const u32 fn = LdW(base, vt + 80u);
  G2_VCALL(fn);
  return true;
}
}

// sub_8246E608: DrainList(this): sub_8246DFF8(this, 0, 1) returns the next list node's offset (0: none); while one is returned its node (this->8 + that) is unlinked from its circular
// list (when linked) and re-initialised to point to itself, and the call is repeated. Returns the last result (0).
// Ported by tools/port_natives.py from PGR4 native 8241DFE8 (same instructions, addresses remapped).
namespace n_8246E608 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8246E608)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  ctx.r5.s64 = 1; ctx.r4.s64 = 0;
  G2_CALL(C::__imp__sub_8246DFF8(ctx, base, s));
  while (ctx.r3.u32 != 0) {
    const u32 node = LdW(base, u32(self) + 8u) + ctx.r3.u32;
    const u32 next = LdW(base, node);
    if (next != node) {
      const u32 prev = LdW(base, node + 4u);
      G2_ST(StW(s, base, next + 4u, prev));
      const u32 prev2 = LdW(base, node + 4u);
      const u32 next2 = LdW(base, node);
      G2_ST(StW(s, base, prev2, next2));
      G2_ST(StW(s, base, node + 4u, node));
      G2_ST(StW(s, base, node, node));
    }
    ctx.r5.s64 = 1; ctx.r4.s64 = 0; ctx.r3.u64 = self;
    G2_CALL(C::__imp__sub_8246DFF8(ctx, base, s));
  }
  G2_LEAVE();
  return true;
}
}
}  // namespace pgr3_sdk_audio_g2
// Ported by tools/port_natives.py from PGR4 native 8241A4C0 (same instructions, addresses remapped).
namespace n_8246AB18 = pgr3_sdk_audio_g2::n_8246AB18;
// Ported by tools/port_natives.py from PGR4 native 824183A0 (same instructions, addresses remapped).
namespace n_8246CB88 = pgr3_sdk_audio_g2::n_8246CB88;
// Ported by tools/port_natives.py from PGR4 native 8241A4D0 (same instructions, addresses remapped).
namespace n_8246AB28 = pgr3_sdk_audio_g2::n_8246AB28;
// Ported by tools/port_natives.py from PGR4 native 8241A4F0 (same instructions, addresses remapped).
namespace n_8246CBC0 = pgr3_sdk_audio_g2::n_8246CBC0;
// Ported by tools/port_natives.py from PGR4 native 8241A510 (same instructions, addresses remapped).
namespace n_8246CBE0 = pgr3_sdk_audio_g2::n_8246CBE0;
// Ported by tools/port_natives.py from PGR4 native 8241A530 (same instructions, addresses remapped).
namespace n_8246ABF8 = pgr3_sdk_audio_g2::n_8246ABF8;
// Ported by tools/port_natives.py from PGR4 native 8241CFF8 (same instructions, addresses remapped).
namespace n_82470AE0 = pgr3_sdk_audio_g2::n_82470AE0;
// Ported by tools/port_natives.py from PGR4 native 8241C348 (same instructions, addresses remapped).
namespace n_8246FDA8 = pgr3_sdk_audio_g2::n_8246FDA8;
// Ported by tools/port_natives.py from PGR4 native 8241C368 (same instructions, addresses remapped).
namespace n_8246FDC8 = pgr3_sdk_audio_g2::n_8246FDC8;
// Ported by tools/port_natives.py from PGR4 native 824184C8 (same instructions, addresses remapped).
namespace n_8246AC08 = pgr3_sdk_audio_g2::n_8246AC08;
// Ported by tools/port_natives.py from PGR4 native 8241C388 (same instructions, addresses remapped).
namespace n_8246FE08 = pgr3_sdk_audio_g2::n_8246FE08;
// Ported by tools/port_natives.py from PGR4 native 8241C6F0 (same instructions, addresses remapped).
namespace n_82470158 = pgr3_sdk_audio_g2::n_82470158;
// Ported by tools/port_natives.py from PGR4 native 8241CA08 (same instructions, addresses remapped).
namespace n_82470470 = pgr3_sdk_audio_g2::n_82470470;
// Ported by tools/port_natives.py from PGR4 native 8241DA88 (same instructions, addresses remapped).
namespace n_82471560 = pgr3_sdk_audio_g2::n_82471560;
// Ported by tools/port_natives.py from PGR4 native 8241DF70 (same instructions, addresses remapped).
namespace n_82484938 = pgr3_sdk_audio_g2::n_82484938;
// Ported by tools/port_natives.py from PGR4 native 824178E0 (same instructions, addresses remapped).
namespace n_8246A310 = pgr3_sdk_audio_g2::n_8246A310;
// Ported by tools/port_natives.py from PGR4 native 82417938 (same instructions, addresses remapped).
namespace n_8246A368 = pgr3_sdk_audio_g2::n_8246A368;
// Ported by tools/port_natives.py from PGR4 native 8241E070 (same instructions, addresses remapped).
namespace n_82473E80 = pgr3_sdk_audio_g2::n_82473E80;
// Ported by tools/port_natives.py from PGR4 native 8241A558 (same instructions, addresses remapped).
namespace n_8246CC70 = pgr3_sdk_audio_g2::n_8246CC70;
// Ported by tools/port_natives.py from PGR4 native 82417AC0 (same instructions, addresses remapped).
namespace n_8246A4F0 = pgr3_sdk_audio_g2::n_8246A4F0;
// Ported by tools/port_natives.py from PGR4 native 8241CC98 (same instructions, addresses remapped).
namespace n_82470788 = pgr3_sdk_audio_g2::n_82470788;
// Ported by tools/port_natives.py from PGR4 native 8241DFE8 (same instructions, addresses remapped).
namespace n_8246E608 = pgr3_sdk_audio_g2::n_8246E608;
}  // namespace banjo::hand