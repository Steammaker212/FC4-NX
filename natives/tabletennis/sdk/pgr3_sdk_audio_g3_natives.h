// Beautiful Katamari: SDK library natives ported from Project Gotham Racing 4 (pgr3_sdk_audio_g3_natives.h) by tools/port_natives.py.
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

#ifndef PGR3_SDK_AUDIO_G3_OFF
#define PGR3_SDK_AUDIO_G3_OFF 0
#endif

#ifdef PGR3_CALL_VIRTUAL
#define G3_CALL_VIRTUAL(fn) PGR3_CALL_VIRTUAL(fn)
#else
#define G3_CALL_VIRTUAL(fn) REX_CALL_INDIRECT_FUNC(fn)
#endif

namespace banjo::hand {

namespace pgr3_sdk_audio_g3 {

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;
using s32 = int32_t;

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

#define G3_ST(call) do { if (!(call)) [[unlikely]] return true; } while (0)


// ---------------------------------------------------------------------------------------------------------------------
#define G3_ENTER(N) \
  const u32 sp0 = ctx.r1.u32, sp1 = sp0 - (N); \
  { bool ok_ = true; REX_CHAIN_STORE(ok_ = StWs(s, base, sp1, sp0)); if (!ok_) [[unlikely]] return true; } \
  ctx.r1.u32 = sp1
#define G3_LEAVE() ctx.r1.u32 = sp0
#define G3_CALL(x) do { x; if (s.Stopped()) [[unlikely]] return true; } while (0)
#define G3_VCALL(t) do { if (s.Open()) [[unlikely]] return true; G3_CALL_VIRTUAL(t); } while (0)
constexpr u64 kEInvalidArg = 0xFFFFFFFF80070057ull;  // lis r3,-32761; ori r3,r3,87 (sign-extended)

#define G3_CALL_B(x) do { x; if (s.Stopped()) [[unlikely]] return false; } while (0)
constexpr u32 kCs = 0x825C2344u;
constexpr u32 kLock = 0x825F7C50u;
// the recursive spin lock (0x825F7C50: +4 depth, +8 owner, +12 saved IRQL)
// Enter: raise, acquire (unless already owned by this thread), owner / IRQL byte stored, depth + 1 stored. `depth` receives the
// register the original keeps (the depth read before the acquire in the recursive case, after it otherwise, plus one);
// `saved` the IRQL the original's r30 / r28 hold (the raise's result register).
template <class C, class S>
[[gnu::always_inline]] inline bool LockEnter(PPCContext& __restrict ctx, u8* base, S& s, u32& depth, u64& raised) {
  G3_CALL_B(C::__imp__KeRaiseIrqlToDpcLevel(ctx, base, s));
  raised = ctx.r3.u64;
  const u32 me = ctx.r13.u32;
  u32 d = LdW(base, kLock + 4u);
  if (d == 0 || me != LdW(base, kLock + 8u)) {
    ctx.r3.u64 = SX(kLock);
    G3_CALL_B(C::__imp__KeAcquireSpinLockAtRaisedIrql(ctx, base, s));
    if (!StW(s, base, kLock + 8u, me)) return false;
    if (!StB(s, base, kLock + 12u, u32(raised))) return false;
    d = LdW(base, kLock + 4u);
  }
  d += 1u;
  if (!StW(s, base, kLock + 4u, d)) return false;
  depth = d;
  return true;
}
// Leave, with the depth the original keeps in a register (a signed compare with 0).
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
  G3_CALL_B(C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s));
  ctx.r3.u64 = saved;
  G3_CALL_B(C::__imp__KfLowerIrql(ctx, base, s));
  return true;
}
// Leave, reading the depth again from the lock (the original's re-read).
template <class C, class S>
[[gnu::always_inline]] inline bool LockLeave(PPCContext& __restrict ctx, u8* base, S& s) {
  return LockLeaveWith<C>(ctx, base, s, LdW(base, kLock + 4u));
}
#define G3_ENTER_LOCK(depth, raised) \
  u32 depth = 0; u64 raised = 0; \
  if (!LockEnter<C>(ctx, base, s, depth, raised) || s.Stopped()) [[unlikely]] return true
#define G3_LEAVE_LOCK() if (!LockLeave<C>(ctx, base, s) || s.Stopped()) [[unlikely]] return true
#define G3_RET() do { G3_LEAVE(); return true; } while (0)
// An adjustor thunk: r3 += DELTA, then a tail call.
#define G3_TAIL_ADD(DELTA, CALLEE) \
  template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { \
    if (kOff) return false; \
    ctx.r3.s64 = ctx.r3.s64 + (DELTA); \
    C::CALLEE(ctx, base, s); \
    return true; \
  }

// sub_82482B90: cursor (+16) += (r4 + 3) & ~3.
// Ported by tools/port_natives.py from PGR4 native 8242CD80 (same instructions, addresses remapped).
namespace n_82482B90 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_82482B90)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r11 = u64(u32(ctx.r4.u32 + 3u) & ~3u);
  const u64 r10 = r11 + u64(LdW(base, ctx.r3.u32 + 16u));
  G3_ST(StW(s, base, ctx.r3.u32 + 16u, u32(r10)));
  return true;
}
}

// sub_82483D38: GetEntryByte5(this, index (byte), out*): *out = byte 5 of the 8-byte record [index] of the table at +36; returns 0. An index
// at or above the count byte (+60) makes the original fall through with r3 = E_INVALIDARG into a load through r3 + 36 (the original has no
// return there): declined.
// Ported by tools/port_natives.py from PGR4 native 8242DF28 (same instructions, addresses remapped).
namespace n_82483D38 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_82483D38)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, idx = ctx.r4.u32 & 0xFFu;
  if (!(idx < LdB(base, self + 60u))) return false;
  const u32 e = (idx << 3) + LdW(base, self + 36u);
  const u32 b = LdB(base, e + 5u);
  G3_ST(StB(s, base, ctx.r5.u32, b));
  ctx.r3.s64 = 0;
  return true;
}
}
// sub_82444108: GetValues(r3, out1*, out2*): sub_823592B0(r3, &a, &b); the two results are stored through the pointers that are not null.
// Ported by tools/port_natives.py from PGR4 native 82430AB0 (same instructions, addresses remapped).
namespace n_82444108 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_82444108)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r31 = ctx.r4.u32, r30 = ctx.r5.u32;
  G3_ENTER(112);
  ctx.r5.s64 = int64_t(sp1) + 84;
  ctx.r4.s64 = int64_t(sp1) + 80;
  G3_CALL(C::__imp__sub_823592B0(ctx, base, s));
  if (r31 != 0) { G3_ST(StW(s, base, r31, LdW(base, sp1 + 80u))); }
  if (r30 != 0) { G3_ST(StW(s, base, r30, LdW(base, sp1 + 84u))); }
  G3_LEAVE();
  return true;
}
}
// sub_82443868: AddOffsets(this, a, b): the 4 KB-page fields at +20 (and +36 when sub_8235A7C8(this) > 1) get a / b added to their page part, the low 12 bits kept.
// Ported by tools/port_natives.py from PGR4 native 8242FEC0 (same instructions, addresses remapped).
namespace n_82443868 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_82443868)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r31 = ctx.r3.u32;
  const u64 r4 = ctx.r4.u64, r30 = ctx.r5.u64;
  G3_ENTER(112);
  u32 r11 = LdW(base, r31 + 20u);
  u64 r10 = u64(r11 & 0xFFFFF000u) + r4;
  r10 = u64(r11 & 0xFFFu) | (r10 & 0xFFFFFFFFFFFFF000ull);
  G3_ST(StW(s, base, r31 + 20u, u32(r10)));
  G3_CALL(C::sub_8235A7C8(ctx, base, s));
  if (!(ctx.r3.u32 <= 1u)) {
    r11 = LdW(base, r31 + 36u);
    r10 = u64(r11 & 0xFFFFF000u) + r30;
    r10 = u64(r11 & 0xFFFu) | (r10 & 0xFFFFFFFFFFFFF000ull);
    G3_ST(StW(s, base, r31 + 36u, u32(r10)));
  }
  G3_LEAVE();
  return true;
}
}

// sub_824434A0 / 8242....: Xenos fetch-constant builders (r3 = a word, r4 = flags, r6 / r7 = more words, r7 / r8 = the 5-word record): the record is zeroed, word 0 =
// type | 1 (0x40010001 with flag bit 2), word +8 = 0xFFFF0000, word +12 = r6 | 3, word +16 = (r3 & 0x3FFFFFC) | (old +16 & 0x8000000) | 2 (FA98).
// Ported by tools/port_natives.py from PGR4 native 8242FA98 (same instructions, addresses remapped).
namespace n_824434A0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_824434A0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 rec = ctx.r7.u32;
  REX_DEAD_DEF(r9, ctx.r9.u64 = (ctx.r4.u32 & 0x4u));
  G3_ST(StW(s, base, rec, 0)); G3_ST(StW(s, base, rec + 4u, 0)); G3_ST(StW(s, base, rec + 8u, 0));
  G3_ST(StW(s, base, rec + 12u, 0)); G3_ST(StW(s, base, rec + 16u, 0));
  G3_ST(StW(s, base, rec, 65537u));
  if ((ctx.r4.u32 & 4u) != 0) { G3_ST(StW(s, base, rec, 1073807361u)); }
  const u64 r9 = ctx.r6.u64 | 3u;
  G3_ST(StW(s, base, rec + 8u, 0xFFFF0000u));
  const u32 r10 = LdW(base, rec + 16u);
  G3_ST(StW(s, base, rec + 12u, u32(r9)));
  G3_ST(StW(s, base, rec + 16u, (ctx.r3.u32 & 0x3FFFFFCu) | (r10 & 0x8000000u) | 2u));
  return true;
}
}
}  // namespace pgr3_sdk_audio_g3
// Ported by tools/port_natives.py from PGR4 native 8242CD80 (same instructions, addresses remapped).
namespace n_82482B90 = pgr3_sdk_audio_g3::n_82482B90;
// Ported by tools/port_natives.py from PGR4 native 8242DF28 (same instructions, addresses remapped).
namespace n_82483D38 = pgr3_sdk_audio_g3::n_82483D38;
// Ported by tools/port_natives.py from PGR4 native 82430AB0 (same instructions, addresses remapped).
namespace n_82444108 = pgr3_sdk_audio_g3::n_82444108;
// Ported by tools/port_natives.py from PGR4 native 8242FEC0 (same instructions, addresses remapped).
namespace n_82443868 = pgr3_sdk_audio_g3::n_82443868;
// Ported by tools/port_natives.py from PGR4 native 8242FA98 (same instructions, addresses remapped).
namespace n_824434A0 = pgr3_sdk_audio_g3::n_824434A0;
}  // namespace banjo::hand