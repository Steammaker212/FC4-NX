// Project Gotham Racing 3 (XDK 2.0.2099, title 4D5307D1): hand-written natives of the XAudio library's glue code, slice G2
// (0x82416000 to 0x8241F000: voice / source / sink objects, the voice list and state machines, the engine's queue and
// lock-taking entry points). Sample loops are not here.
//
// EXACT natives: the same guest bytes written (stores recorded first with s.Note, store cards marked), the same result
// registers (hand_lines.txt: exact=), the same calls: guest callees through C::sub_X / C::__imp__sub_X / C::__imp__<kernel
// import>, in the original's order and with its arguments (r1 is moved to the original's frame while a callee runs, the
// words the callee reads from that frame are written), indirect calls (bctr / bctrl) at the original's point with the
// target read at that moment. A native for a function that makes calls is `template <class C, class S> Native(ctx, base, s)`,
// the others `template <class S>`. A native returns false (declines, nothing written, nothing called) only where it says so;
// returning true with s.Stopped() means the guard's logged run was ended at a call (the tree's convention).
//
// Not reproduced (dead after the return): the scratch registers the original leaves behind (hand_lines.txt lists the registers
// a caller can read), the original's own frame below the caller's r1 (saved registers, the link register word, scratch).
//
// Kill switches, all default on: -DPGR3_SDK_AUDIO_G2_OFF=1 (every native here) or -DPGR3_SDK_AUDIO_G2_OFF_<ADDRESS>=1.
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
template <class S> [[gnu::always_inline]] inline bool StD(S& s, u8* base, u32 a, u64 v) {
  if (!s.Note(a, 8)) [[unlikely]] return false;
  v = __builtin_bswap64(v); std::memcpy(::banjo::hot::Raw(base, a), &v, 8); ::banjo::hot::Card(base, a, 1); return true;
}
template <class S> [[gnu::always_inline]] inline bool StWs(S& s, u8* base, u32 a, u32 v) {
  if (!s.Note(a, 4)) [[unlikely]] return false;
  v = __builtin_bswap32(v); std::memcpy(::banjo::hot::Raw(base, a), &v, 4); return true;
}
template <class S> [[gnu::always_inline]] inline bool StBs(S& s, u8* base, u32 a, u32 v) {
  if (!s.Note(a, 1)) [[unlikely]] return false;
  *::banjo::hot::Raw(base, a) = u8(v); return true;
}
template <class S> [[gnu::always_inline]] inline bool StDs(S& s, u8* base, u32 a, u64 v) {
  if (!s.Note(a, 8)) [[unlikely]] return false;
  v = __builtin_bswap64(v); std::memcpy(::banjo::hot::Raw(base, a), &v, 8); return true;
}
[[gnu::always_inline]] inline u64 LdD(u8* base, u32 a) { u64 v; std::memcpy(&v, ::banjo::hot::Raw(base, a), 8); return __builtin_bswap64(v); }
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

constexpr u64 kEFail = 0xFFFFFFFF80004005ull;      // lis r3,-32768; ori r3,r3,16389
constexpr u64 kENotImpl = 0xFFFFFFFF80004001ull;   // ... 16385
constexpr u64 kEAbort = 0xFFFFFFFF80004004ull;     // ... 16388
constexpr u64 kEInvalidArg = 0xFFFFFFFF80070057ull;  // lis r3,-32761; ori r3,r3,87 (sign-extended)
constexpr u64 kEOutOfMemory = 0xFFFFFFFF8007000Eull; // ... 14

// ---- the library's critical section and XAudio's recursive spin lock object at 0x82949C80 (+4 depth, +8 owner thread (r13),
// +12 the saved IRQL byte): taken with KeRaiseIrqlToDpcLevel + KeAcquireSpinLockAtRaisedIrql, released with
// KeReleaseSpinLockFromRaisedIrql + KfLowerIrql, in the original's order (lock order is behaviour). ----
constexpr u32 kCs = 0x8252A360u;
constexpr u32 kLock = 0x82949C80u;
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

// The original's cached form of the spin lock (a few functions keep the depth, the owner and the saved IRQL in registers across calls): enter returns the depth after the increment and the
// IRQL to restore (the raise result when the lock was acquired, else the byte at +12); leave takes them: no owner check (the cached owner is this thread by construction), the stores and
// the release as the original makes them, KfLowerIrql with the cached IRQL.
template <class C, class S>
[[gnu::always_inline]] inline bool LockEnterC(PPCContext& __restrict ctx, u8* base, S& s, u32& depth, u64& saved) {
  G2_CALL_B(C::__imp__KeRaiseIrqlToDpcLevel(ctx, base, s));
  const u64 raised = ctx.r3.u64;
  const u32 me = ctx.r13.u32;
  u32 d = LdW(base, kLock + 4u);
  if (d == 0 || me != LdW(base, kLock + 8u)) {
    ctx.r3.u64 = SX(kLock);
    G2_CALL_B(C::__imp__KeAcquireSpinLockAtRaisedIrql(ctx, base, s));
    if (!StW(s, base, kLock + 8u, me)) return false;
    if (!StB(s, base, kLock + 12u, u32(raised))) return false;
    d = LdW(base, kLock + 4u);
    saved = raised;
  } else {
    saved = LdB(base, kLock + 12u);
  }
  d += 1u;
  if (!StW(s, base, kLock + 4u, d)) return false;
  depth = d;
  return true;
}
template <class C, class S>
[[gnu::always_inline]] inline bool LockLeaveC(PPCContext& __restrict ctx, u8* base, S& s, u32 depth, u64 saved) {
  if (depth == 0) return true;
  const u32 d = depth - 1u;
  if (!StW(s, base, kLock + 4u, d)) return false;
  if (d != 0) return true;
  ctx.r3.u64 = SX(kLock);
  if (!StB(s, base, kLock + 12u, 0u)) return false;
  if (!StW(s, base, kLock + 8u, 0u)) return false;
  G2_CALL_B(C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s));
  ctx.r3.u64 = saved;
  G2_CALL_B(C::__imp__KfLowerIrql(ctx, base, s));
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// The glue that shows in the console profile (Audio Worker): the voice list walk 8241B728, ...
// ---------------------------------------------------------------------------------------------------------------------

// The walk the original has three times in 8241B728 (once for the list at this+52, once per entry of the array at this->64):
// under the spin lock (taken by the caller), the elements of the intrusive list at `head` (a node is element + the offset word at
// head+8; the head is its own end): for each element the current and the next element are stored at this+84 / this+88, the lock is
// left, vtable[68](element) is called, the lock is taken again; at the end this+84 = 0 and the lock is left once more.
template <bool V1, class C, class S>
[[gnu::always_inline]] inline bool WalkVoiceList(PPCContext& __restrict ctx, u8* base, S& s, u32 self, u32 head) {
  u32 node = LdW(base, head);
  u32 cur = node == head ? 0u : node - LdW(base, head + 8u);
  while (cur != 0) {
    const u32 off = LdW(base, head + 8u);
    const u32 nn = LdW(base, off + cur);
    const u32 next = head == nn ? 0u : nn - LdW(base, head + 8u);
    if (!StW(s, base, self + 84u, cur)) return false;
    if (!StW(s, base, self + 88u, next)) return false;
    if (!LockLeave<C>(ctx, base, s) || s.Stopped()) return false;
    const u32 vt = LdW(base, cur);
    ctx.r3.u64 = cur;
    const u32 fn = LdW(base, vt + 68u);
    if constexpr (V1) ctx.r4.u64 = vt; else { ctx.r7.u64 = vt; ctx.r6.u64 = fn; }
    if (s.Open()) return false;
    G2_CALL_VIRTUAL(fn);
    u32 depth; u64 raised;
    if (!LockEnter<C>(ctx, base, s, depth, raised) || s.Stopped()) return false;
    cur = next;
  }
  if (!StW(s, base, self + 84u, 0)) return false;
  if (!LockLeave<C>(ctx, base, s) || s.Stopped()) return false;
  return true;
}

// sub_8241B728: the engine's per-pass work of a voice-list owner (this = r3; the critical section at 0x8252A340 held throughout): the
// owner thread (r13) is stored at this+224, sub_8241B3E8(this, 0) runs, the category volume change mask of the engine object's
// category is read into this+80 (XAudioGetVoiceCategoryVolumeChangeMask), for each of the two categories whose mask bit is set (while
// the result is not negative) the category volume goes to this+72+4*i; then, under the spin lock, every element of the list at this+52
// and of each of the this->68 (byte) lists at this->64 + 24*i + 12 is visited by vtable[68]; finally vtable[68] of the object at
// this+24, this+80 = 0, sub_8241B3E8(this, 1), this+224 = 0, the critical section is left. Returns 0.
namespace n_8241B728 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241B728)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  constexpr u64 kCs2 = 0xFFFFFFFF8252A340ull;
  G2_ENTER(176);
  ctx.r3.u64 = kCs2;
  G2_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s));
  ctx.r4.s64 = 0;
  ctx.r3.u64 = self;
  G2_ST(StW(s, base, self + 224u, ctx.r13.u32));
  G2_CALL(C::sub_8241B3E8(ctx, base, s));
  {
    const u32 r11 = LdW(base, self + 24u);
    ctx.r10.u64 = LdW(base, r11 + 68u);
    ctx.r3.u64 = LdW(base, ctx.r10.u32 + 16u);
    ctx.r4.u64 = self + 80u;
    G2_CALL(C::__imp__XAudioGetVoiceCategoryVolumeChangeMask(ctx, base, s));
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
      G2_CALL(C::__imp__XAudioGetVoiceCategoryVolume(ctx, base, s));
    }
  }
  G2_ENTER_LOCK(depth0, raised0);
  (void)depth0; (void)raised0;
  if (!WalkVoiceList<true, C>(ctx, base, s, self, self + 52u)) return true;
  if (LdB(base, self + 68u) != 0) {
    u32 i = 0;
    do {
      const u32 head = LdW(base, self + 64u) + 24u * i + 12u;
      u32 depth; u64 raised;
      if (!LockEnter<C>(ctx, base, s, depth, raised) || s.Stopped()) return true;
      if (!WalkVoiceList<false, C>(ctx, base, s, self, head)) return true;
      i++;
    } while (i < LdB(base, self + 68u));
  }
  {
    ctx.r3.u64 = LdW(base, self + 24u);
    const u32 vt = LdW(base, ctx.r3.u32);
    ctx.r4.u64 = vt;
    const u32 fn = LdW(base, vt + 68u);
    G2_VCALL(fn);
  }
  ctx.r4.s64 = 1;
  ctx.r3.u64 = self;
  G2_ST(StW(s, base, self + 80u, 0));
  G2_CALL(C::sub_8241B3E8(ctx, base, s));
  ctx.r3.u64 = kCs2;
  G2_ST(StW(s, base, self + 224u, 0));
  G2_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// sub_8241CBC0: a voice's Start step (this = r3, r4 passed through): when the engine object's (the word at 0x82949CA0) bit mask at +80
// has the bit of this voice's index byte (this+144; indexes of 32 and above never match), vtable[22](this) must succeed; then
// sub_8242E230(this, this+76, r4), sub_8242D818(this, r4), vtable[9] of the object at this+76 (r4 = a stack record at r1+80, its first
// byte tested), and, unless that byte has bit 0 set or the flags byte at this+61 has bit 2 set, sub_8242E558(this, 0, 1). Every
// negative result ends the function and is returned; otherwise the result of the last call is returned.
namespace n_8241CBC0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241CBC0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const u64 a4 = ctx.r4.u64;
  G2_ENTER(128);
  const u32 b = LdB(base, self + 144u);
  const u32 eng = LdW(base, 0x82949CA0u);
  const u32 m = LdW(base, eng + 80u);
  const u32 bit = (b & 0x20u) ? 0u : (1u << (b & 0x1Fu));
  if ((bit & m) != 0) {
    const u32 vt = LdW(base, self);
    const u32 fn = LdW(base, vt + 88u);
    ctx.r5.u64 = vt; ctx.r4.u64 = fn;
    G2_VCALL(fn);
    if (ctx.r3.s32 < 0) { G2_LEAVE(); return true; }
  }
  const u32 slot = self + 76u;
  ctx.r5.u64 = a4; ctx.r3.u64 = self; ctx.r4.u64 = slot;
  G2_CALL(C::sub_8242E230(ctx, base, s));
  if (ctx.r3.s32 < 0) { G2_LEAVE(); return true; }
  ctx.r4.u64 = a4; ctx.r3.u64 = self;
  G2_CALL(C::sub_8242D818(ctx, base, s));
  if (ctx.r3.s32 < 0) { G2_LEAVE(); return true; }
  {
    const u32 o = LdW(base, slot);
    ctx.r3.u64 = o;
    ctx.r4.u64 = sp1 + 80u;
    const u32 vt = LdW(base, o);
    const u32 fn = LdW(base, vt + 36u);
    G2_VCALL(fn);
  }
  if (ctx.r3.s32 < 0) { G2_LEAVE(); return true; }
  if ((LdB(base, sp1 + 80u) & 1u) != 0) { G2_LEAVE(); return true; }
  if ((LdB(base, self + 61u) & 4u) != 0) { G2_LEAVE(); return true; }
  ctx.r5.s64 = 1; ctx.r4.s64 = 0; ctx.r3.u64 = self;
  G2_CALL(C::sub_8242E558(ctx, base, s));
  G2_LEAVE();
  return true;
}
}

// sub_8241DA20: r30 = sub_8242DF98(this); when it is not negative, sub_82414798(this's sink at this+32 - 8 (0 when null), this+52, 3)
// runs (its result is dropped); returns r30.
namespace n_8241DA20 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241DA20)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G2_ENTER(112);
  G2_CALL(C::sub_8242DF98(ctx, base, s));
  const u64 r30 = ctx.r3.u64;
  if (int32_t(r30) >= 0) {
    const u32 o = LdW(base, self + 32u);
    ctx.r3.u64 = o == 0 ? 0ull : u64(o) - 8ull;
    ctx.r5.s64 = 3;
    ctx.r4.u64 = self + 52u;
    G2_CALL(C::sub_82414798(ctx, base, s));
  }
  ctx.r3.u64 = r30;
  G2_LEAVE();
  return true;
}
}

// sub_8241A4C0: GetByte168(this, out): *out = byte at this+168; returns 0.
namespace n_8241A4C0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A4C0)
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

// memset(plane, 0, len) over `planes` planes of 1024 bytes (the buffers of the voice record at rec = V_i + 4: the word at rec+20 is the
// first plane, re-read for each call): sub_82478FF0(ptr + start + 1024 * k, 0, len).
template <class C, class S>
[[gnu::always_inline]] inline bool ClearPlanes(PPCContext& __restrict ctx, u8* base, S& s, u32 rec, u32 planes, u64 len, u64 start) {
  u64 off = start;
  do {
    ctx.r5.u64 = len;
    ctx.r4.s64 = 0;
    ctx.r3.u64 = off + u64(LdW(base, rec + 20u));
    C::sub_82478FF0(ctx, base, s);
    if (s.Stopped()) [[unlikely]] return false;
    planes -= 1u;
    off += 1024u;
  } while (planes != 0);
  return true;
}

// sub_82419730: the per-frame update of a decoder stream object (this = r3, r5 = the interface of the buffer object whose format record is
// used; the XMA contexts of its voices are the records of 112 bytes at the array this+180, N = the byte at this+52 of them, the byte
// at this+60+8*i the sample size of voice i). Everything runs under the XAudio spin lock (0x82949C80). Steps: the buffer object's format
// (sub_82414638) is read to the stack record at r1+80 and, with the byte sum of this+60+8*i stored at r1+81, set back
// (sub_824148C0); a failure unlocks and returns the failing HRESULT. The voices' sizes are laid out over the record's word at r1+88.
// With this+168 bit 0 clear or bit 4 set the voices' sample buffers are cleared (sub_82478FF0), the lock is left, and 1 is returned.
// Otherwise (bit 1: the voices' gain floats at +44 are reset, vtable[17](this+16, 2, 0); bit 2: the countdown halfword at this+170 and the
// gain ramp) the lock is left and the XMA buffer state of each voice is advanced (XMAGetOutputBuffer{Write,Read}Offset, XMAIsOutputBufferValid,
// the ring cursors at +92 / +104 / +108, sub_8241F0C8 to consume the input, the output buffers cleared, this+164 counting the frames),
// sub_82417F88 per voice, sub_82418BD8(this), and, under the lock again, the gains are latched (+44 -> +40) and the owner object at
// this+16 is told (vtable[17], vtable[11], vtable[19]) before the final unlock. Returns 0.
namespace n_82419730 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82419730)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 T = ctx.r3.u32;
  const u64 a3 = ctx.r5.u64;
  G2_ENTER(288);
  u32 r18 = 0, r19 = 0, r22 = 0;
  G2_ENTER_LOCK(dep0, raised0);
  (void)dep0; (void)raised0;
  ctx.r4.u64 = sp1 + 80u;
  ctx.r3.u64 = a3;
  G2_CALL(C::__imp__sub_82414638(ctx, base, s));
  u64 r29 = ctx.r3.u64;
  bool fail = int32_t(r29) < 0;
  if (!fail) {
    const u32 n = LdB(base, T + 52u);
    u32 sum = 0;
    if (n != 0) { u32 i = 0; do { sum += LdB(base, T + 8u * i + 60u); i = (i + 1u) & 0xFFu; } while (i < n); }
    G2_ST(StBs(s, base, sp1 + 81u, sum));
    ctx.r5.s64 = 1;
    ctx.r4.u64 = sp1 + 80u;
    ctx.r3.u64 = a3;
    G2_CALL(C::__imp__sub_824148C0(ctx, base, s));
    r29 = ctx.r3.u64;
    fail = int32_t(r29) < 0;
  }
  if (fail) {
    G2_LEAVE_LOCK();
    ctx.r3.u64 = r29;
    G2_LEAVE();
    return true;
  }
  if (LdB(base, T + 52u) != 0) {
    u32 r8 = LdW(base, sp1 + 88u);
    u32 i = 0;
    do {
      const u32 V = LdW(base, T + 180u) + 112u * i;
      G2_ST(StW(s, base, V + 24u, r8));
      G2_ST(StW(s, base, V + 28u, 256u));
      G2_ST(StW(s, base, V + 32u, 0u));
      const u32 sz = LdB(base, T + 8u * i + 60u);
      const u32 cur = LdW(base, sp1 + 88u);
      r8 = (sz << 10) + cur;
      G2_ST(StWs(s, base, sp1 + 88u, r8));
      i = (i + 1u) & 0xFFu;
    } while (i < LdB(base, T + 52u));
  }
  u32 f2 = LdB(base, T + 168u);
  if ((f2 & 1u) == 0 || (f2 & 0x10u) != 0) {
    // the voices' sample buffers are cleared and the call is over
    if (LdB(base, T + 52u) != 0) {
      u32 i = 0;
      do {
        const u32 rec = LdW(base, T + 180u) + 112u * i + 4u;
        const u32 len = LdW(base, rec + 24u);
        const u32 planes = LdB(base, rec + 13u);
        if (len != 0 && planes != 0) {
          if (!ClearPlanes<C>(ctx, base, s, rec, planes, u64(len << 2), 0)) return true;
        }
        i = (i + 1u) & 0xFFu;
      } while (i < LdB(base, T + 52u));
    }
    G2_LEAVE_LOCK();
    ctx.r3.s64 = 1;
    G2_LEAVE();
    return true;
  }
  ctx.fpscr.disableFlushMode();
  double f31;
  { const u32 w = REX_RO_U32(0x82000850, 0x00000000); float fl; std::memcpy(&fl, &w, 4); f31 = double(fl); }
  if ((f2 & 2u) != 0) {
    if (LdB(base, T + 52u) != 0) {
      u32 i = 0;
      do {
        u32 V = LdW(base, T + 180u) + 112u * i;
        G2_ST(StW(s, base, V + 44u, QuietBits(LdW(base, T + 108u))));
        V = LdW(base, T + 180u) + 112u * i;
        G2_ST(StW(s, base, V + 40u, QuietBits(LdW(base, V + 44u))));
        V = LdW(base, T + 180u) + 112u * i;
        for (u32 k = 0; k < 6; k++) G2_ST(StW(s, base, V + 4u + 52u + 4u * k, 0u));
        REX_FLUSH_KNOWN_OFF();
        { const float fl = float(f31); u32 w; std::memcpy(&w, &fl, 4); G2_ST(StW(s, base, V + 4u + 48u, w)); }
        i = (i + 1u) & 0xFFu;
      } while (i < LdB(base, T + 52u));
    }
    const u32 o = T + 16u;
    ctx.r3.u64 = o;
    ctx.r5.s64 = 0;
    ctx.r4.s64 = 2;
    const u32 vt = LdW(base, o);
    const u32 fn = LdW(base, vt + 68u);
    G2_VCALL(fn);
  }
  if ((LdB(base, T + 168u) & 4u) != 0) {
    const u32 V0 = LdW(base, T + 180u);
    const u32 h = LdH(base, T + 170u);
    ctx.fpscr.disableFlushMode();
    const double f13 = double(REX_LOAD_D_F32(V0, 44));
    const u32 nh = (h - 1u) & 0xFFFFu;
    G2_ST(StH(s, base, T + 170u, nh));
    double f0;
    if (nh != 0) {
      const u32 w = REX_RO_U32(0x820F099C, 0x3F000000); float fl; std::memcpy(&fl, &w, 4);
      f0 = REX_FMULS(f13, double(fl));
    } else {
      f0 = f31;
    }
    if (LdB(base, T + 52u) != 0) {
      u32 i = 0;
      do {
        const u32 V = LdW(base, T + 180u) + 112u * i;
        REX_FLUSH_KNOWN_OFF();
        const float fl = float(f0); u32 w; std::memcpy(&w, &fl, 4);
        G2_ST(StW(s, base, V + 44u, w));
        i = (i + 1u) & 0xFFu;
      } while (i < LdB(base, T + 52u));
    }
  }
  G2_LEAVE_LOCK();

  // ---- the main pass ----
  if ((LdW(base, T + 200u) & 1u) == 0) {
    if (LdB(base, T + 52u) != 0) {
      u32 i = 0;
      do {
        const u32 rec = LdW(base, T + 180u) + 112u * i + 4u;
        const u32 len = LdW(base, rec + 24u);
        const u32 planes = LdB(base, rec + 13u);
        if (len != 0 && planes != 0) {
          if (!ClearPlanes<C>(ctx, base, s, rec, planes, u64(len << 2), 0)) return true;
        }
        i = (i + 1u) & 0xFFu;
      } while (i < LdB(base, T + 52u));
    }
  } else {
    if (LdB(base, T + 52u) != 0) {
      u32 i = 0;
      do {
        const u32 V8 = LdW(base, T + 180u);
        G2_ST(StWs(s, base, sp1 + 128u + 4u * i, 0u));
        ctx.r3.u64 = LdW(base, V8 + 112u * i);
        G2_CALL(C::__imp__XMAGetOutputBufferWriteOffset(ctx, base, s));
        u32 wr = ctx.r3.u32 << 7;
        ctx.r3.u64 = LdW(base, LdW(base, T + 180u) + 112u * i);
        G2_CALL(C::__imp__XMAGetOutputBufferReadOffset(ctx, base, s));
        const u32 rd = ctx.r3.u32 << 7;
        u32 avail;
        if (wr != rd) {
          const u32 V = LdW(base, T + 180u) + 112u * i;
          const u32 R = LdW(base, V + 92u);
          if (wr <= R) {
            avail = LdW(base, V + 104u) - R;
          } else {
            avail = wr - R;
            wr = 0;
          }
        } else {
          ctx.r3.u64 = LdW(base, LdW(base, T + 180u) + 112u * i);
          G2_CALL(C::__imp__XMAIsOutputBufferValid(ctx, base, s));
          if (ctx.r3.s32 == 0) {
            const u32 V = LdW(base, T + 180u) + 112u * i;
            G2_ST(StWs(s, base, sp1 + 128u + 4u * i, 1u));
            avail = LdW(base, V + 104u) - LdW(base, V + 92u);
          } else {
            avail = 0;
            wr = 0;
          }
        }
        u32 r26 = 0;
        if (wr + avail != 0) {
          auto Vi = [&]() { return LdW(base, T + 180u) + 112u * i; };
          // consume `amt` of the ring's pending count at +108, advancing the read cursor at +92 (wrapping at +104)
          for (int pass = 0; pass < 2; pass++) {
            u32& amt = pass == 0 ? avail : wr;
            u32 V = Vi();
            const u32 D = LdW(base, V + 108u);
            if (D != 0 && amt != 0) {
              r19 = 1;
              if (amt > D) {
                G2_ST(StW(s, base, V + 92u, LdW(base, V + 92u) + D));
                amt -= D;
                V = Vi();
                G2_ST(StW(s, base, V + 108u, 0u));
              } else {
                G2_ST(StW(s, base, V + 92u, LdW(base, V + 92u) + amt));
                V = Vi();
                const u32 D2 = LdW(base, V + 108u);
                const u32 used = amt;
                amt = 0;
                G2_ST(StW(s, base, V + 108u, D2 - used));
              }
              V = Vi();
              if (!(LdW(base, V + 92u) < LdW(base, V + 104u))) G2_ST(StW(s, base, V + 92u, 0u));
              if (pass == 1) {
                V = Vi();
                G2_ST(StWs(s, base, sp1 + 96u + 4u * i, LdW(base, V + 92u)));
              }
            } else if (pass == 1 && r19 != 0) {
              V = Vi();
              G2_ST(StWs(s, base, sp1 + 96u + 4u * i, LdW(base, V + 92u)));
            }
            if (pass == 0) { /* the first pass leaves its result for the halving below only */ }
          }
          const u32 rec8 = T + 8u * i;
          if (LdB(base, rec8 + 60u) == 2) { avail >>= 1; wr >>= 1; }
          if (avail != 0) {
            u32 V = Vi();
            const u32 R = LdW(base, V + 92u);
            const u32 B = LdW(base, V + 96u);
            G2_ST(StW(s, base, V + 8u, avail));
            G2_ST(StW(s, base, V + 4u, (R << 1) + B));
            G2_ST(StW(s, base, V + 12u, 0u));
            V = Vi();
            ctx.r3.u64 = V + 4u;
            G2_CALL(C::sub_8241F0C8(ctx, base, s));
            r26 = ctx.r3.u32;
            V = Vi();
            const u32 prod = u32(int64_t(LdB(base, rec8 + 60u)) * int64_t(ctx.r3.s32));
            G2_ST(StW(s, base, V + 92u, prod + LdW(base, V + 92u)));
            V = Vi();
            if (!(LdW(base, V + 92u) < LdW(base, V + 104u))) G2_ST(StW(s, base, V + 92u, 0u));
          }
          {
            u32 V = Vi();
            if ((LdW(base, V + 28u) - LdW(base, V + 32u)) != 0 && wr != 0) {
              const u32 R = LdW(base, V + 92u);
              const u32 B = LdW(base, V + 96u);
              G2_ST(StW(s, base, V + 8u, wr));
              G2_ST(StW(s, base, V + 4u, (R << 1) + B));
              G2_ST(StW(s, base, V + 12u, 0u));
              V = Vi();
              ctx.r3.u64 = V + 4u;
              G2_CALL(C::sub_8241F0C8(ctx, base, s));
              const u32 got = ctx.r3.u32;
              r26 = got + r26;
              V = Vi();
              const u32 prod = u32(int64_t(LdB(base, rec8 + 60u)) * int64_t(ctx.r3.s32));
              G2_ST(StW(s, base, V + 92u, prod + LdW(base, V + 92u)));
              V = Vi();
              if (!(LdW(base, V + 92u) < LdW(base, V + 104u))) G2_ST(StW(s, base, V + 92u, 0u));
            }
          }
        }
        // 9E94: clear what was consumed and count the frames
        {
          const u32 rec = LdW(base, T + 180u) + 112u * i + 4u;
          const u32 e = LdW(base, rec + 28u);
          const u32 b = LdW(base, rec + 24u);
          const u32 planes = LdB(base, rec + 13u);
          const u32 cnt = b - e;
          if (cnt != 0) {
            if (planes != 0) {
              if (!ClearPlanes<C>(ctx, base, s, rec, planes, u64(cnt << 2), u64(e << 2))) return true;
            }
            r18 = 1;
            if (r19 == 0 && i == 0) G2_ST(StW(s, base, T + 164u, LdW(base, T + 164u) + r26));
          } else if (i == 0) {
            G2_ST(StW(s, base, T + 164u, LdW(base, T + 164u) + r26));
          }
        }
        i = (i + 1u) & 0xFFu;
      } while (i < LdB(base, T + 52u));
    }
    if (LdB(base, T + 52u) != 0) {
      u32 i = 0;
      do {
        if (r18 != 0 && r19 != 0) {
          const u32 rec = LdW(base, T + 180u) + 112u * i + 4u;
          const u32 len = LdW(base, rec + 24u);
          const u32 planes = LdB(base, rec + 13u);
          if (len != 0 && planes != 0) {
            if (!ClearPlanes<C>(ctx, base, s, rec, planes, u64(len << 2), 0)) return true;
          }
          const u32 V = LdW(base, T + 180u) + 112u * i;
          G2_ST(StW(s, base, V + 92u, LdW(base, sp1 + 96u + 4u * i)));
        }
        ctx.r5.u64 = LdW(base, sp1 + 128u + 4u * i);
        ctx.r4.u64 = i;
        ctx.r3.u64 = T;
        G2_CALL(C::sub_82417F88(ctx, base, s));
        if (ctx.r3.s32 != 0) r22 = 1;
        i = (i + 1u) & 0xFFu;
      } while (i < LdB(base, T + 52u));
    }
  }
  ctx.r3.u64 = T;
  G2_CALL(C::sub_82418BD8(ctx, base, s));
  if (ctx.r3.s32 != 0) r22 = 1;
  const u32 r28 = (r18 != 0 && r19 == 0) ? 1u : 0u;
  u32 depth7; u64 raised7;
  if (!LockEnter<C>(ctx, base, s, depth7, raised7) || s.Stopped()) return true;
  if (LdB(base, T + 52u) != 0) {
    u32 i = 0;
    do {
      const u32 V = LdW(base, T + 180u) + 112u * i;
      G2_ST(StW(s, base, V + 40u, QuietBits(LdW(base, V + 44u))));
      i = (i + 1u) & 0xFFu;
    } while (i < LdB(base, T + 52u));
    depth7 = LdW(base, kLock + 4u);
  }
  if (r28 != 0) {
    const u32 f = LdB(base, T + 168u);
    if ((f & 8u) == 0) {
      u32 cur = 0, hit = 0;
      const u32 head = T + 20u;
      for (;;) {
        const u32 node = cur != 0 ? LdW(base, head + 8u) + cur : head;
        const u32 nx = LdW(base, node);
        cur = head == nx ? 0u : nx - LdW(base, head + 8u);
        if (cur == 0) break;
        hit = (hit | (LdB(base, cur + 96u) != 4 ? 1u : 0u)) & 0xFFu;
      }
      if (hit != 0) {
        const u32 o = T + 16u;
        ctx.r3.u64 = o; ctx.r5.s64 = 16; ctx.r4.s64 = 16;
        const u32 vt = LdW(base, o);
        const u32 fn = LdW(base, vt + 68u);
        G2_VCALL(fn);
        depth7 = LdW(base, kLock + 4u);
      }
    } else if (r22 == 0 && (f & 0x10u) == 0) {
      const u32 vt = LdW(base, T);
      ctx.r5.u64 = vt; ctx.r4.s64 = 1; ctx.r3.u64 = T;
      const u32 fn = LdW(base, vt + 44u);
      G2_VCALL(fn);
      depth7 = LdW(base, kLock + 4u);
    }
  }
  {
    const u32 f = LdB(base, T + 168u);
    if ((f & 4u) != 0 && (LdH(base, T + 170u) == 0 || (f & 0x10u) != 0)) {
      const u32 vt = LdW(base, T);
      ctx.r4.s64 = 1; ctx.r3.u64 = T;
      const u32 fn = LdW(base, vt + 44u);
      G2_VCALL(fn);
      depth7 = LdW(base, kLock + 4u);
    }
  }
  {
    const u32 f = LdB(base, T + 168u);
    if ((f & 1u) == 0 || (f & 0x10u) != 0) {
      const u32 head = T + 20u;
      u32 nx = LdW(base, head);
      u32 cur = head == nx ? 0u : nx - LdW(base, head + 8u);
      while (cur != 0) {
        const u32 r29v = cur;
        const u32 node = LdW(base, head + 8u) + cur;
        nx = LdW(base, node);
        cur = head == nx ? 0u : nx - LdW(base, head + 8u);
        if (LdB(base, r29v + 96u) == 4) {
          if (!LockLeaveWith<C>(ctx, base, s, depth7) || s.Stopped()) return true;
          const u32 o = T + 16u;
          ctx.r3.u64 = o; ctx.r5.s64 = 0; ctx.r4.u64 = r29v;
          const u32 vt = LdW(base, o);
          const u32 fn = LdW(base, vt + 76u);
          G2_VCALL(fn);
          u64 rz;
          if (!LockEnter<C>(ctx, base, s, depth7, rz) || s.Stopped()) return true;
        }
      }
    }
  }
  if (!LockLeaveWith<C>(ctx, base, s, depth7) || s.Stopped()) return true;
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// sub_82417770: SetValues(this, desc), under the spin lock: desc+0 = a count byte n, desc+4 = a table of n entries of 8 bytes (a byte
// index k, a float value at +4): for each entry the byte k must be below the limit byte this+4 (else the lock is left and E_INVALIDARG
// 0x80070057 returned), and the float (copied as a single, a signalling NaN quieted) goes to the table at this+8, 12 bytes per index, at +8.
// Returns 0. (Called through the adjustor 82412BE0.)
namespace n_82417770 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82417770)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, d = ctx.r4.u32;
  G2_ENTER(128);
  G2_ENTER_LOCK(dep, raised);
  (void)dep; (void)raised;
  if (LdB(base, d) != 0) {
    u32 i = 0;
    do {
      const u32 tbl = LdW(base, d + 4u);
      const u32 off = 8u * i;
      if (LdB(base, tbl + off) >= LdB(base, self + 4u)) {
        G2_LEAVE_LOCK();
        ctx.r3.u64 = kEInvalidArg;
        G2_LEAVE();
        return true;
      }
      const u32 dst = LdW(base, self + 8u);
      const u32 e = tbl + off;
      const u32 k = LdB(base, e);
      const u32 bits = QuietBits(LdW(base, e + 4u));
      G2_ST(StW(s, base, dst + 12u * k + 8u, bits));
      i = (i + 1u) & 0xFFu;
    } while (i < LdB(base, d));
  }
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// sub_8241AC98: the single-voice form of the stream update (this = r3, r5 = the interface of the buffer object; the voice record is the
// 112-byte structure at this+180; a queue of items is the intrusive list headed at this+20, element = node - the offset word at head+8).
// Under the XAudio spin lock: the buffer object's format is read to the stack record at r1+80 (sub_82414610), the byte at this+52 stored
// at r1+81 and the record set back (sub_82414798, r5 = 1); a failure unlocks and returns the failing HRESULT. The record's word at +88 goes
// to this+200, 256 to this+204, 0 to this+208. With this+168 bit 0 clear or bit 4 set the voice's sample buffers are cleared
// (sub_82478FF0) and 1 is returned. Otherwise (bit 1: the gain latch at this+216 / 220, the six words at this+232 cleared, the float at
// this+228, vtable[17](this+16, 2, 0); bit 2: the countdown halfword at this+170 and the gain ramp) the lock is left and the queue is worked off:
// the current item (when the voice has no pending frames at this+204 / 208) is finished (its count at +16 decremented, the item's word at +20 to
// this+116, the callback at this+176 called with a stack record) or released (vtable[19]); the next item is taken from the list under the lock;
// sub_8241F0C8(voice) feeds it, the counters at this+116 / 164 advance. When the queue is empty the gains are latched, the buffers cleared and the
// owner object notified (vtable[17], vtable[11]) under the lock. Returns 0.
namespace n_8241AC98 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241AC98)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const u64 a5 = ctx.r5.u64;
  G2_ENTER(176);
  const u64 itf = ctx.r5.u32 != 0 ? a5 - 8ull : 0ull;
  G2_ENTER_LOCK(dep0, raised0);
  (void)dep0; (void)raised0;
  ctx.r4.u64 = sp1 + 80u;
  ctx.r3.u64 = itf;
  G2_CALL(C::sub_82414610(ctx, base, s));
  u64 r29 = ctx.r3.u64;
  bool fail = int32_t(r29) < 0;
  if (!fail) {
    G2_ST(StBs(s, base, sp1 + 81u, LdB(base, self + 52u)));
    ctx.r5.s64 = 1;
    ctx.r4.u64 = sp1 + 80u;
    ctx.r3.u64 = itf;
    G2_CALL(C::sub_82414798(ctx, base, s));
    r29 = ctx.r3.u64;
    fail = int32_t(r29) < 0;
  }
  if (fail) {
    G2_LEAVE_LOCK();
    ctx.r3.u64 = r29;
    G2_LEAVE();
    return true;
  }
  const u32 V = self + 180u;
  G2_ST(StW(s, base, V + 20u, LdW(base, sp1 + 88u)));
  G2_ST(StW(s, base, V + 24u, 256u));
  G2_ST(StW(s, base, V + 28u, 0u));
  const u32 f2 = LdB(base, self + 168u);
  if ((f2 & 1u) == 0 || (f2 & 0x10u) != 0) {
    const u32 e = LdW(base, V + 28u);
    const u32 b = LdW(base, V + 24u);
    const u32 planes = LdB(base, V + 13u);
    const u32 cnt = b - e;
    if (cnt != 0 && planes != 0) {
      if (!ClearPlanes<C>(ctx, base, s, V, planes, u64(cnt << 2), u64(e << 2))) return true;
    }
    G2_LEAVE_LOCK();
    ctx.r3.s64 = 1;
    G2_LEAVE();
    return true;
  }
  ctx.fpscr.disableFlushMode();
  double f31;
  { const u32 w = REX_RO_U32(0x82000850, 0x00000000); float fl; std::memcpy(&fl, &w, 4); f31 = double(fl); }
  if ((f2 & 2u) != 0) {
    G2_ST(StW(s, base, self + 220u, QuietBits(LdW(base, self + 108u))));
    G2_ST(StW(s, base, V + 36u, QuietBits(LdW(base, V + 40u))));
    for (u32 k = 0; k < 6; k++) G2_ST(StW(s, base, V + 52u + 4u * k, 0u));
    REX_FLUSH_KNOWN_OFF();
    { const float fl = float(f31); u32 w; std::memcpy(&w, &fl, 4); G2_ST(StW(s, base, V + 48u, w)); }
    const u32 o = self + 16u;
    ctx.r3.u64 = o; ctx.r5.s64 = 0; ctx.r4.s64 = 2;
    const u32 vt = LdW(base, o);
    const u32 fn = LdW(base, vt + 68u);
    G2_VCALL(fn);
  }
  if ((LdB(base, self + 168u) & 4u) != 0) {
    ctx.fpscr.disableFlushMode();
    const double f13 = double(REX_LOAD_D_F32(self, 220));
    const u32 h = LdH(base, self + 170u);
    const u32 nh = (h - 1u) & 0xFFFFu;
    G2_ST(StH(s, base, self + 170u, nh));
    double f0;
    if (nh != 0) {
      const u32 w = REX_RO_U32(0x820F099C, 0x3F000000); float fl; std::memcpy(&fl, &w, 4);
      f0 = REX_FMULS(f13, double(fl));
    } else {
      f0 = f31;
    }
    REX_FLUSH_KNOWN_OFF();
    const float fl = float(f0); u32 w; std::memcpy(&w, &fl, 4);
    G2_ST(StW(s, base, self + 220u, w));
  }
  G2_LEAVE_LOCK();

  u32 item = 0;
  for (;;) {
    u32 cur = item;
    if (item != 0 && LdW(base, self + 184u) - LdW(base, self + 188u) == 0) {
      const u32 cnt = LdW(base, item + 16u);
      if (cnt == 0) {
        const u32 o = self + 16u;
        ctx.r3.u64 = o; ctx.r5.s64 = 0; ctx.r4.u64 = item;
        const u32 vt = LdW(base, o);
        const u32 fn = LdW(base, vt + 76u);
        G2_VCALL(fn);
        cur = 0;
      } else {
        if (cnt != 0xFFFFFFFFu) G2_ST(StW(s, base, item + 16u, cnt - 1u));
        G2_ST(StW(s, base, self + 116u, LdW(base, item + 20u)));
        const u32 cb = LdW(base, self + 176u);
        if (cb != 0) {
          const u32 w12 = LdW(base, self + 12u);
          const u32 w92 = LdW(base, item + 92u);
          G2_ST(StWs(s, base, sp1 + 88u, 0u));
          G2_ST(StWs(s, base, sp1 + 80u, w12));
          G2_ST(StWs(s, base, sp1 + 84u, w92));
          ctx.r3.u64 = sp1 + 80u;
          G2_VCALL(cb);
        }
      }
    }
    u32 next;
    if (LdW(base, V + 24u) - LdW(base, V + 28u) == 0) {
      next = 0;
    } else if (cur != 0) {
      next = cur;
    } else {
      u32 d9; u64 rz;
      if (!LockEnter<C>(ctx, base, s, d9, rz) || s.Stopped()) return true;
      const u32 head = self + 20u;
      const u32 nx = LdW(base, head);
      next = head == nx ? 0u : nx - LdW(base, head + 8u);
      if (!LockLeaveWith<C>(ctx, base, s, d9) || s.Stopped()) return true;
    }
    item = next;
    if (next == 0) break;
    {
      const u32 r5 = LdW(base, next + 16u);
      ctx.r5.u64 = r5;
      const u32 r10 = r5 != 0 ? LdW(base, next + 24u) + LdW(base, next + 20u) : LdW(base, next + 12u);
      const u32 r4 = LdW(base, next + 8u);
      u32 r11 = LdW(base, self + 116u);
      G2_ST(StW(s, base, V + 4u, r10));
      G2_ST(StW(s, base, V + 0u, r4));
      if (!(r11 < r10)) r11 = r10;
      G2_ST(StW(s, base, V + 8u, r11));
      ctx.r3.u64 = V;
      G2_CALL(C::sub_8241F0C8(ctx, base, s));
      const u32 got = ctx.r3.u32;
      const u32 w116 = LdW(base, self + 116u) + got;
      const u32 w164 = LdW(base, self + 164u);
      G2_ST(StW(s, base, self + 116u, w116));
      G2_ST(StW(s, base, self + 164u, w164 + got));
    }
  }
  // the queue is empty
  G2_ENTER_LOCK(dep1, raised1);
  (void)dep1; (void)raised1;
  G2_ST(StW(s, base, V + 36u, QuietBits(LdW(base, V + 40u))));
  {
    const u32 e = LdW(base, V + 28u);
    const u32 b = LdW(base, V + 24u);
    const u32 planes = LdB(base, V + 13u);
    const u32 cnt = b - e;
    if (cnt != 0) {
      if (planes != 0) {
        if (!ClearPlanes<C>(ctx, base, s, V, planes, u64(cnt << 2), u64(e << 2))) return true;
      }
      const u32 f = LdB(base, self + 168u);
      if ((f & 8u) != 0) {
        const u32 vt = LdW(base, self);
        ctx.r4.s64 = 1; ctx.r3.u64 = self;
        const u32 fn = LdW(base, vt + 44u);
        G2_VCALL(fn);
      } else {
        const u32 head = self + 20u;
        const u32 nx = LdW(base, head);
        bool call = true;
        if (head != nx) call = (nx - LdW(base, head + 8u)) == 0;
        if (call) {
          const u32 o = self + 16u;
          ctx.r3.u64 = o; ctx.r5.s64 = 16; ctx.r4.s64 = 16;
          const u32 vt = LdW(base, o);
          const u32 fn = LdW(base, vt + 68u);
          G2_VCALL(fn);
        }
      }
    }
  }
  {
    const u32 f = LdB(base, self + 168u);
    if ((f & 4u) != 0 && (LdH(base, self + 170u) == 0 || (f & 0x10u) != 0)) {
      const u32 vt = LdW(base, self);
      ctx.r4.s64 = 1; ctx.r3.u64 = self;
      const u32 fn = LdW(base, vt + 44u);
      G2_VCALL(fn);
    }
  }
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// One voice's input-buffer setup for the queue item `it` (the record of 8241-: +8 data pointer, +12 size word (bits 11..31 = the size),
// +16 loop count, +20 / +24 / +28 / +29 loop parameters per voice at 12 bytes each). BUF1 = false: buffer 0 (when `both` is set the whole
// context is (re)initialised from a record built at r1+96: XMAInitializeContext, flags word at this+200, the owner callback vtable[14],
// XMASetOutputBufferValid; else only XMASetInputBuffer0); BUF1 = true: XMASetInputBuffer1. Then the buffer's valid flag and, with a loop
// count, XMASetLoopData with a record at r1+80.
template <bool BUF1, class C, class S>
[[gnu::always_inline]] inline bool SetupVoiceBuffer(PPCContext& __restrict ctx, u8* base, S& s, u32 sp1, u32 T, u32 it, u32 i, bool both) {
  u32 vOff = 112u * i;
  const auto vctx = [&]() { return LdW(base, LdW(base, T + 180u) + vOff); };
  if constexpr (!BUF1) {
    if (both) {
      for (u32 k = 0; k < 7; k++) if (!StDs(s, base, sp1 + 96u + 8u * k, 0)) return false;
      const u32 V = LdW(base, T + 180u) + vOff;
      const u32 szb = LdB(base, T + 8u * i + 60u);
      const u32 rate = LdW(base, T + 8u * (i + 7u));
      if (!StWs(s, base, sp1 + 112u, (i << 14) + 32u)) return false;
      if (!StWs(s, base, sp1 + 116u, LdW(base, V + 96u))) return false;
      const u32 w104 = LdW(base, V + 104u);
      const u32 w184 = LdW(base, T + 184u);
      if (!StWs(s, base, sp1 + 120u, w104 >> 7)) return false;
      if (!StWs(s, base, sp1 + 128u, w184)) return false;
      if (!StWs(s, base, sp1 + 132u, szb - 1u)) return false;
      if (!StWs(s, base, sp1 + 124u, LdW(base, V + 100u))) return false;
      if (!StWs(s, base, sp1 + 96u, LdW(base, it + 8u))) return false;
      if (!StWs(s, base, sp1 + 100u, LdW(base, it + 12u) >> 11)) return false;
      const u32 cls = rate > 24000u ? (rate > 32000u ? (rate > 44100u ? 3u : 2u) : 1u) : 0u;
      if (!StWs(s, base, sp1 + 136u, cls)) return false;
      ctx.r4.u64 = sp1 + 96u;
      ctx.r3.u64 = LdW(base, V);
      C::__imp__XMAInitializeContext(ctx, base, s);
      if (s.Stopped()) return false;
      const u32 fl = LdW(base, T + 200u) | 1u;
      if (!StW(s, base, T + 200u, fl)) return false;
      if ((fl & 2u) != 0) {
        const u32 vt = LdW(base, T);
        ctx.r4.u64 = T + 116u;
        ctx.r3.u64 = T;
        const u32 fn = LdW(base, vt + 56u);
        ctx.r6.u64 = vt; ctx.r5.u64 = fn;
        if (s.Open()) return false;
        G2_CALL_VIRTUAL(fn);
        if (!StW(s, base, T + 200u, LdW(base, T + 200u) & ~2u)) return false;
      }
      ctx.r3.u64 = vctx();
      C::__imp__XMASetOutputBufferValid(ctx, base, s);
      if (s.Stopped()) return false;
    } else {
      const u32 w12 = LdW(base, it + 12u);
      const u32 w8 = LdW(base, it + 8u);
      ctx.r5.u64 = w12 >> 11;
      ctx.r4.u64 = w8;
      ctx.r3.u64 = vctx();
      C::__imp__XMASetInputBuffer0(ctx, base, s);
      if (s.Stopped()) return false;
    }
    ctx.r3.u64 = vctx();
    C::__imp__XMASetInputBuffer0Valid(ctx, base, s);
    if (s.Stopped()) return false;
  } else {
    const u32 w12 = LdW(base, it + 12u);
    const u32 w8 = LdW(base, it + 8u);
    ctx.r5.u64 = w12 >> 11;
    ctx.r4.u64 = w8;
    ctx.r3.u64 = vctx();
    C::__imp__XMASetInputBuffer1(ctx, base, s);
    if (s.Stopped()) return false;
    ctx.r3.u64 = vctx();
    C::__imp__XMASetInputBuffer1Valid(ctx, base, s);
    if (s.Stopped()) return false;
  }
  const u32 loops = LdW(base, it + 16u);
  if (loops != 0) {
    const u32 recb = it + 12u * i;
    const u32 vctxp = LdW(base, T + 180u);
    const u32 p0 = LdW(base, recb + 20u);
    if (!StWs(s, base, sp1 + 80u, p0)) return false;
    if (!StWs(s, base, sp1 + 84u, LdW(base, it + 12u * (i + 2u)))) return false;
    if (!StBs(s, base, sp1 + 88u, LdW(base, it + 16u))) return false;
    if (!StBs(s, base, sp1 + 89u, LdB(base, recb + 28u))) return false;
    if (!StBs(s, base, sp1 + 90u, LdB(base, recb + 29u))) return false;
    ctx.r4.u64 = sp1 + 80u;
    ctx.r3.u64 = LdW(base, vctxp + vOff);
    C::__imp__XMASetLoopData(ctx, base, s);
    if (s.Stopped()) return false;
  }
  return true;
}

// sub_82418BD8: the input-buffer manager of a decoder stream object (this = r3; voices as in 82419730). Phase 1: while a buffer is
// still empty (flags r19 buffer 0, r20 buffer 1, both start set) every voice's XMAIsInputBuffer0Valid / 1Valid clears the flags of the buffers
// that are valid. When a buffer is empty, under the spin lock the queue (intrusive list at this+20, element = node - the offset word at
// head+8, state byte at +96) is walked: elements waiting for the empty buffer (state 1 for buffer 0, state 2 for buffer 1) are set to
// state 4 and, outside the lock, vtable[19](this+16, element) is called (not for the last element when the object's flag byte this+168
// has bit 0 set and bit 4 clear); state 0 elements are noted (r24). Phase 3 (some element is in state 0): every voice's context is
// disabled and waited for (XMADisableContext, XMABlockWhileInUse), then under the lock the first free element of the queue goes into
// the empty buffer 0 (state 1; each voice's context rebuilt: record at r1+96, XMAInitializeContext, ...; XMASetInputBuffer0 / Valid, loop
// data) or buffer 1 (state 2), and the contexts are enabled again (XMAEnableContext). Returns 0 when both buffers were empty, else 1.
namespace n_82418BD8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418BD8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 T = ctx.r3.u32;
  G2_ENTER(272);
  u32 r19 = 1, r20 = 1, r24 = 0;
  {
    u32 i = 0;
    for (;;) {
      if ((r19 & 0xFFu) == 0 && (r20 & 0xFFu) == 0) break;
      const u32 idx = i & 0xFFu;
      if (!(idx < LdB(base, T + 52u))) break;
      const u32 off = 112u * idx;
      ctx.r3.u64 = LdW(base, LdW(base, T + 180u) + off);
      G2_CALL(C::__imp__XMAIsInputBuffer0Valid(ctx, base, s));
      if (ctx.r3.s32 != 0) r19 = 0;
      ctx.r3.u64 = LdW(base, LdW(base, T + 180u) + off);
      G2_CALL(C::__imp__XMAIsInputBuffer1Valid(ctx, base, s));
      if (ctx.r3.s32 != 0) r20 = 0;
      i = (idx + 1u) & 0xFFu;
    }
  }
  const u32 snap = r19 & 0xFFu;
  if (snap == 0 && (r20 & 0xFFu) == 0) goto finish;
  {
    u32 d; u64 rz;
    if (!LockEnter<C>(ctx, base, s, d, rz) || s.Stopped()) return true;
    const u32 head = T + 20u;
    u32 nx = LdW(base, head);
    u32 r30 = head == nx ? 0u : nx - LdW(base, head + 8u);
    if (r30 != 0) {
      for (;;) {
        if (LdW(base, r30) == r30) break;
        const u32 off = LdW(base, head + 8u);
        const u32 nn = LdW(base, off + r30);
        const u32 r28 = head == nn ? 0u : nn - off;
        bool claim = false;
        if (snap != 0 && LdB(base, r30 + 96u) == 1) claim = true;
        else if ((r20 & 0xFFu) != 0 && LdB(base, r30 + 96u) == 2) claim = true;
        if (claim) {
          G2_ST(StB(s, base, r30 + 96u, 4u));
          d = LdW(base, kLock + 4u);
        } else if (LdB(base, r30 + 96u) == 0) {
          r24 = 1;
        }
        if (LdB(base, r30 + 96u) == 4) {
          bool skip = false;
          if (r28 == 0) {
            const u32 f2 = LdB(base, T + 168u);
            if ((f2 & 1u) != 0 && (f2 & 0x10u) == 0) skip = true;
          }
          if (!skip) {
            if (!LockLeaveWith<C>(ctx, base, s, d) || s.Stopped()) return true;
            const u32 o = T + 16u;
            ctx.r3.u64 = o; ctx.r5.s64 = 0; ctx.r4.u64 = r30;
            const u32 vt = LdW(base, o);
            const u32 fn = LdW(base, vt + 76u);
            G2_VCALL(fn);
            if (!LockEnter<C>(ctx, base, s, d, rz) || s.Stopped()) return true;
          }
        }
        r30 = r28;
        if (r30 == 0) break;
      }
    }
    if (!LockLeaveWith<C>(ctx, base, s, d) || s.Stopped()) return true;
  }
  if ((r24 & 0xFFu) == 0) goto finish;
  {
    const u32 n0 = LdB(base, T + 52u);
    if (n0 != 0) {
      u32 i = 0;
      do {
        ctx.r4.s64 = 0;
        ctx.r3.u64 = LdW(base, LdW(base, T + 180u) + 112u * i);
        G2_CALL(C::__imp__XMADisableContext(ctx, base, s));
        i = (i + 1u) & 0xFFu;
      } while (i < LdB(base, T + 52u));
    }
    if (LdB(base, T + 52u) != 0) {
      u32 i = 0;
      do {
        ctx.r3.u64 = LdW(base, LdW(base, T + 180u) + 112u * i);
        G2_CALL(C::__imp__XMABlockWhileInUse(ctx, base, s));
        i = (i + 1u) & 0xFFu;
      } while (i < LdB(base, T + 52u));
    }
  }
  {
    u32 d; u64 rz;
    if (!LockEnter<C>(ctx, base, s, d, rz) || s.Stopped()) return true;
    const u32 head = T + 20u;
    u32 nx = LdW(base, head);
    u32 r31 = head == nx ? 0u : nx - LdW(base, head + 8u);
    if (r31 != 0) {
      for (;;) {
        if (LdW(base, r31) == r31) break;
        const u32 off = LdW(base, head + 8u);
        const u32 nn = LdW(base, off + r31);
        const u32 r26 = head == nn ? 0u : nn - off;
        if (LdB(base, r31 + 96u) == 0) {
          if ((r19 & 0xFFu) != 0) {
            G2_ST(StB(s, base, r31 + 96u, 1u));
            r19 = 0;
            if (LdB(base, T + 52u) != 0) {
              const bool both = (r20 & 0xFFu) != 0;
              u32 i = 0;
              do {
                if (!SetupVoiceBuffer<false, C>(ctx, base, s, sp1, T, r31, i, both)) return true;
                i = (i + 1u) & 0xFFu;
              } while (i < LdB(base, T + 52u));
            }
          } else if ((r20 & 0xFFu) == 0) {
            break;
          } else {
            G2_ST(StB(s, base, r31 + 96u, 2u));
            r20 = 0;
            if (LdB(base, T + 52u) != 0) {
              u32 i = 0;
              do {
                if (!SetupVoiceBuffer<true, C>(ctx, base, s, sp1, T, r31, i, false)) return true;
                i = (i + 1u) & 0xFFu;
              } while (i < LdB(base, T + 52u));
            }
          }
        }
        r31 = r26;
        if (r26 == 0) break;
      }
    }
    if (!LockLeave<C>(ctx, base, s) || s.Stopped()) return true;
    (void)d;
  }
  if (LdB(base, T + 52u) != 0) {
    u32 i = 0;
    do {
      ctx.r3.u64 = LdW(base, LdW(base, T + 180u) + 112u * i);
      G2_CALL(C::__imp__XMAEnableContext(ctx, base, s));
      i = (i + 1u) & 0xFFu;
    } while (i < LdB(base, T + 52u));
  }
finish:
  ctx.r3.s64 = ((r19 & 0xFFu) != 0 && (r20 & 0xFFu) != 0) ? 0 : 1;
  G2_LEAVE();
  return true;
}
}
// sub_824171D0: sets the vtable word of this (0x820F0980).
namespace n_824171D0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_824171D0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G2_ST(StW(s, base, ctx.r3.u32, 0x820F0980u));
  return true;
}
}

// sub_824180E8: GetRecord48(this, out): the 12 words at this+116 are copied to out (in order, word by word); returns 0.
namespace n_824180E8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_824180E8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 src = ctx.r3.u32 + 116u, dst = ctx.r4.u32;
  for (u32 k = 0; k < 12; k++) G2_ST(StW(s, base, dst + 4u * k, LdW(base, src + 4u * k)));
  ctx.r3.s64 = 0;
  return true;
}
}

// sub_824183A0: FillDescriptor(out): out.b0 = 4, out.h2 = the halfword at 0x820F0998, out.b4 = 0; returns 0.
namespace n_824183A0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_824183A0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 d = ctx.r4.u32;
  G2_ST(StB(s, base, d, 4u));
  const u32 h = LdH(base, 0x820F0998u);
  G2_ST(StB(s, base, d + 4u, 0u));
  G2_ST(StH(s, base, d + 2u, h));
  ctx.r3.s64 = 0;
  return true;
}
}

// sub_82418B80: GetSize(this, out): *out = 260 + 100 * byte(this+64) + 112 * byte(this+12); returns 0.
namespace n_82418B80 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418B80)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const u32 a = LdB(base, self + 64u), b = LdB(base, self + 12u);
  G2_ST(StW(s, base, ctx.r4.u32, a * 100u + b * 112u + 260u));
  ctx.r3.s64 = 0;
  return true;
}
}

// sub_8241A4A0: GetWord12(this, out): *out = word at this+12; returns 0.
namespace n_8241A4A0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A4A0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 v = LdW(base, ctx.r3.u32 + 12u);
  G2_ST(StW(s, base, ctx.r4.u32, v));
  ctx.r3.s64 = 0;
  return true;
}
}

// sub_8241A4D0: GetFloat108(this, out): the float at this+108 copied to *out (a signalling NaN quieted); returns 0.
namespace n_8241A4D0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A4D0)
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

// sub_8241A4E0: GetFloat112(this, out): the float at this+112 copied to *out (a signalling NaN quieted); returns 0.
namespace n_8241A4E0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A4E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 w = LdW(base, ctx.r3.u32 + 112u);
  ctx.r3.s64 = 0;
  G2_ST(StW(s, base, ctx.r4.u32, QuietBits(w)));
  return true;
}
}

// sub_8241A4F0: GetFrames(this, out): *out = halfword(this+104) * word(this+116) (low 32 bits); returns 0.
namespace n_8241A4F0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A4F0)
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

// sub_8241A510: SetFrames(this, *in): word(this+116) = *in / halfword(this+104) (unsigned); a zero divisor traps in the original: declined; returns 0.
namespace n_8241A510 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A510)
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

// sub_8241A530: GetWord164(this, out): *out = word at this+164; returns 0.
namespace n_8241A530 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A530)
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

// sub_8241A540: GetSelf(this, out): *out = this; r3 unchanged.
namespace n_8241A540 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A540)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G2_ST(StW(s, base, ctx.r4.u32, ctx.r3.u32));
  return true;
}
}

// sub_8241AB50: GetSize268(this, out): *out = 268 + 100 * byte(this+64); returns 0.
namespace n_8241AB50 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241AB50)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 a = LdB(base, ctx.r3.u32 + 64u);
  G2_ST(StW(s, base, ctx.r4.u32, a * 100u + 268u));
  ctx.r3.s64 = 0;
  return true;
}
}

// sub_8241C408: AddRef: the count word at this+4 incremented; returns the new count.
namespace n_8241C408 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241C408)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const u64 n = u64(LdW(base, self + 4u)) + 1ull;
  ctx.r3.u64 = n;
  G2_ST(StW(s, base, self + 4u, u32(n)));
  return true;
}
}

// sub_8241CFD8: GetWord48(this, out): *out = word at this+48; returns 0.
namespace n_8241CFD8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241CFD8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 v = LdW(base, ctx.r3.u32 + 48u);
  G2_ST(StW(s, base, ctx.r4.u32, v));
  ctx.r3.s64 = 0;
  return true;
}
}

// sub_8241CFE8: GetByte12(this, out): *out = byte at this+12; returns 0.
namespace n_8241CFE8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241CFE8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 v = LdB(base, ctx.r3.u32 + 12u);
  G2_ST(StB(s, base, ctx.r4.u32, v));
  ctx.r3.s64 = 0;
  return true;
}
}

// sub_8241CFF8: GetWords52(this, out): the two words at this+52 copied to out (word by word); returns 0.
namespace n_8241CFF8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241CFF8)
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

// sub_8241D018: returns E_FAIL (0x80004005).
namespace n_8241D018 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241D018)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.u64 = kEFail;
  return true;
}
}

// sub_8241DCA0: GetByte61(this, out): *out = byte at this+61; returns 0.
namespace n_8241DCA0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241DCA0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 v = LdB(base, ctx.r3.u32 + 61u);
  G2_ST(StB(s, base, ctx.r4.u32, v));
  ctx.r3.s64 = 0;
  return true;
}
}

// sub_8241E168: initialises two circular list heads: this (links to itself, +8 = 0) and this+12 (links to itself, +8 = 0).
namespace n_8241E168 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241E168)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 a = ctx.r3.u32, b = a + 12u;
  G2_ST(StW(s, base, a, a));
  G2_ST(StW(s, base, a + 4u, a));
  G2_ST(StW(s, base, a + 8u, 0u));
  G2_ST(StW(s, base, b + 8u, 0u));
  G2_ST(StW(s, base, b, b));
  G2_ST(StW(s, base, b + 4u, b));
  return true;
}
}

// sub_82417920: sets the vtable word of this (0x820F09A0), then tail call sub_8241E070(this+4).
namespace n_82417920 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82417920)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ST(StW(s, base, u32(self), 0x820F09A0u));
  ctx.r3.s64 = int64_t(self) + 4;
  C::__imp__sub_8241E070(ctx, base, s);
  return true;
}
}

// sub_8241DCB0: tail call of sub_8242D750 (arguments untouched).
namespace n_8241DCB0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241DCB0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  C::sub_8242D750(ctx, base, s);
  return true;
}
}

// sub_82418BA8: calls sub_824182B8(this) and returns this (a frame of 96).
namespace n_82418BA8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418BA8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  G2_CALL(C::sub_824182B8(ctx, base, s));
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}

// sub_8241C218: calls sub_8241BB70(this) and returns this (a frame of 96).
namespace n_8241C218 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241C218)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  G2_CALL(C::__imp__sub_8241BB70(ctx, base, s));
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}

// sub_8241D568: calls sub_8241CE80(this) and returns this (a frame of 96).
namespace n_8241D568 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241D568)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  G2_CALL(C::sub_8241CE80(ctx, base, s));
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}

// sub_8241DE30: calls sub_8241DB80(this) and returns this (a frame of 96).
namespace n_8241DE30 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241DE30)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  G2_CALL(C::__imp__sub_8241DB80(ctx, base, s));
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}

// sub_8241C348: calls vtable[5] of the object at this - 8 (the original reads the vtable at address 0 for a null this: declined); tail.
namespace n_8241C348 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241C348)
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

// sub_8241C368: calls vtable[6] of the object at this - 8 (the original reads the vtable at address 0 for a null this: declined); tail.
namespace n_8241C368 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241C368)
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

// sub_82418388: adjustor r3-4, tail call of sub_82418BA8.
namespace n_82418388 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418388)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-4);
  C::__imp__sub_82418BA8(ctx, base, s);
  return true;
}
}

// sub_82418390: adjustor r3-16, tail call of sub_82418BA8.
namespace n_82418390 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418390)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::__imp__sub_82418BA8(ctx, base, s);
  return true;
}
}

// sub_82418398: adjustor r3-16, tail call of sub_82418080.
namespace n_82418398 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418398)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::__imp__sub_82418080(ctx, base, s);
  return true;
}
}

// sub_82418B28: adjustor r3-16, tail call of sub_82418A68.
namespace n_82418B28 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418B28)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::__imp__sub_82418A68(ctx, base, s);
  return true;
}
}

// sub_82418B30: adjustor r3-16, tail call of sub_824183C8.
namespace n_82418B30 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418B30)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::__imp__sub_824183C8(ctx, base, s);
  return true;
}
}

// sub_82418B38: adjustor r3-16, tail call of sub_82418420.
namespace n_82418B38 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418B38)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::__imp__sub_82418420(ctx, base, s);
  return true;
}
}

// sub_82418B40: adjustor r3-16, tail call of sub_82418470.
namespace n_82418B40 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418B40)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::__imp__sub_82418470(ctx, base, s);
  return true;
}
}

// sub_82418B50: adjustor r3-16, tail call of sub_824184C8.
namespace n_82418B50 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418B50)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::__imp__sub_824184C8(ctx, base, s);
  return true;
}
}

// sub_82418B58: adjustor r3-16, tail call of sub_82418510.
namespace n_82418B58 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418B58)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::__imp__sub_82418510(ctx, base, s);
  return true;
}
}

// sub_82418B68: adjustor r3-16, tail call of sub_82418558.
namespace n_82418B68 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418B68)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::sub_82418558(ctx, base, s);
  return true;
}
}

// sub_82418B78: adjustor r3-16, tail call of sub_82418650.
namespace n_82418B78 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418B78)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::sub_82418650(ctx, base, s);
  return true;
}
}

// sub_82419608: adjustor r3-16, tail call of sub_82419308.
namespace n_82419608 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82419608)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::__imp__sub_82419308(ctx, base, s);
  return true;
}
}

// sub_82419610: adjustor r3-16, tail call of sub_82419468.
namespace n_82419610 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82419610)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::sub_82419468(ctx, base, s);
  return true;
}
}

// sub_82419618: adjustor r3-16, tail call of sub_8241AA60.
namespace n_82419618 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82419618)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::__imp__sub_8241AA60(ctx, base, s);
  return true;
}
}

// sub_8241A490: adjustor r3-4, tail call of sub_8241A558.
namespace n_8241A490 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A490)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-4);
  C::__imp__sub_8241A558(ctx, base, s);
  return true;
}
}

// sub_8241A498: adjustor r3-16, tail call of sub_8241A558.
namespace n_8241A498 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A498)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::__imp__sub_8241A558(ctx, base, s);
  return true;
}
}

// sub_8241A4B0: adjustor r3+16, tail call of sub_82417B40.
namespace n_8241A4B0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A4B0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (16);
  C::sub_82417B40(ctx, base, s);
  return true;
}
}

// sub_8241A4B8: adjustor r3+16, tail call of sub_824179A8.
namespace n_8241A4B8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A4B8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (16);
  C::sub_824179A8(ctx, base, s);
  return true;
}
}

// sub_8241A548: adjustor r3+4, tail call of sub_824131F0.
namespace n_8241A548 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A548)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (4);
  C::__imp__sub_824131F0(ctx, base, s);
  return true;
}
}

// sub_8241A550: adjustor r3+4, tail call of sub_824132B8.
namespace n_8241A550 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A550)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (4);
  C::__imp__sub_824132B8(ctx, base, s);
  return true;
}
}

// sub_8241A7E8: adjustor r3-4, tail call of sub_82412B40.
namespace n_8241A7E8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A7E8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-4);
  C::__imp__sub_82412B40(ctx, base, s);
  return true;
}
}

// sub_8241A7F8: adjustor r3-4, tail call of sub_8241A548.
namespace n_8241A7F8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A7F8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-4);
  C::__imp__sub_8241A548(ctx, base, s);
  return true;
}
}

// sub_8241A800: adjustor r3-4, tail call of sub_8241A550.
namespace n_8241A800 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A800)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-4);
  C::__imp__sub_8241A550(ctx, base, s);
  return true;
}
}

// sub_8241A808: adjustor r3-16, tail call of sub_8241A4B0.
namespace n_8241A808 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A808)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::__imp__sub_8241A4B0(ctx, base, s);
  return true;
}
}

// sub_8241A810: adjustor r3-16, tail call of sub_8241A4B8.
namespace n_8241A810 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A810)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::__imp__sub_8241A4B8(ctx, base, s);
  return true;
}
}

// sub_8241A818: adjustor r3-16, tail call of sub_8241A5B0.
namespace n_8241A818 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A818)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::__imp__sub_8241A5B0(ctx, base, s);
  return true;
}
}

// sub_8241A820: adjustor r3-16, tail call of sub_8241A610.
namespace n_8241A820 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A820)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::sub_8241A610(ctx, base, s);
  return true;
}
}

// sub_8241A828: adjustor r3-16, tail call of sub_8241A6D0.
namespace n_8241A828 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A828)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::sub_8241A6D0(ctx, base, s);
  return true;
}
}

// sub_8241AB68: adjustor r3-16, tail call of sub_8241A830.
namespace n_8241AB68 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241AB68)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::__imp__sub_8241A830(ctx, base, s);
  return true;
}
}

// sub_8241AB70: adjustor r3-16, tail call of sub_8241A930.
namespace n_8241AB70 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241AB70)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  C::__imp__sub_8241A930(ctx, base, s);
  return true;
}
}

// sub_82418B48: adjustor r3-16, then the body of sub_8241A4C0 (inlined): *out = byte at (this-16)+168; returns 0.
namespace n_82418B48 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418B48)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  return n_8241A4C0::Native(ctx, base, s);
}
}

// sub_82418B60: adjustor r3-16, then the body of sub_8241A4D0 (inlined): the float at (this-16)+108 copied to *out; returns 0.
namespace n_82418B60 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418B60)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  return n_8241A4D0::Native(ctx, base, s);
}
}

// sub_82418B70: adjustor r3-16, then the body of sub_8241A4E0 (inlined): the float at (this-16)+112 copied to *out; returns 0.
namespace n_82418B70 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418B70)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-16);
  return n_8241A4E0::Native(ctx, base, s);
}
}

// sub_8241A7F0: adjustor r3-4, then the body of sub_824183A0 (inlined): FillDescriptor-4.
namespace n_8241A7F0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A7F0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 + (-4);
  return n_824183A0::Native(ctx, base, s);
}
}

// sub_8241A7E0: adjustor r3-4, then the body of sub_82412B28 (inlined): AddRef of the interface at +4: the word at (this-4)+8 incremented and returned.
namespace n_8241A7E0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A7E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 t = u64(ctx.r3.s64 + (-4));
  const u32 p = u32(t) + 4u;
  const u64 n = u64(LdW(base, p + 4u)) + 1ull;
  ctx.r3.u64 = n;
  G2_ST(StW(s, base, p + 4u, u32(n)));
  return true;
}
}

// ---------------------------------------------------------------------------------------------------------------------
// Parameter-table accessors and XMA voice helpers (the XAudio spin lock 0x82949C80 around the table work).
// ---------------------------------------------------------------------------------------------------------------------

// sub_824172D8: GetValues(this, buf, fill, sizeOut): under the spin lock, with n = byte(this+4): when fill (r5) is zero the byte count
// (n + 1) * 8 goes to *sizeOut (r6); otherwise buf.b0 = n, buf.p4 = buf + 8 and the n entries of 12 bytes at the table this->8 (two bytes
// and a float at +8) are copied to the 8-byte entries at buf+8 (bytes 0 and 1, the float at +4 quieted). Returns 0.
namespace n_824172D8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_824172D8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, buf = ctx.r4.u32, fill = ctx.r5.u32, sizeOut = ctx.r6.u32;
  G2_ENTER(144);
  G2_ENTER_LOCK(dep, raised);
  (void)dep; (void)raised;
  const u32 n = LdB(base, self + 4u);
  if (fill != 0) {
    G2_ST(StB(s, base, buf, n));
    G2_ST(StW(s, base, buf + 4u, buf + 8u));
    if (LdB(base, self + 4u) != 0) {
      u32 i = 0, src = 0, dst = 0;
      do {
        { const u32 t = LdW(base, self + 8u), p = LdW(base, buf + 4u); G2_ST(StB(s, base, p + dst, LdB(base, t + src))); }
        { const u32 t = LdW(base, self + 8u), p = LdW(base, buf + 4u); G2_ST(StB(s, base, p + dst + 1u, LdB(base, t + src + 1u))); }
        { const u32 t = LdW(base, self + 8u), p = LdW(base, buf + 4u); G2_ST(StW(s, base, p + dst + 4u, QuietBits(LdW(base, t + src + 8u)))); }
        i += 1u; src += 12u; dst += 8u;
      } while (i < LdB(base, self + 4u));
    }
  } else {
    G2_ST(StW(s, base, sizeOut, (n + 1u) << 3));
  }
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// sub_82417430: SetValues2(this, desc): under the spin lock; desc == null: byte(this+4) = 0, byte(this+13) = 0. Otherwise n = byte(desc+0)
// must not exceed the capacity byte this+12 (else the lock is left and E_INVALIDARG returned); byte(this+4) = n and the n 8-byte entries at
// the table desc->4 (two bytes, a float at +4) are copied to the 12-byte entries at this->8 (the float goes to +4 and +8); byte(this+13) =
// the largest byte-1 field + 1 of the entries. Returns 0.
namespace n_82417430 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82417430)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, desc = ctx.r4.u32;
  G2_ENTER(128);
  G2_ENTER_LOCK(dep, raised);
  if (desc == 0) {
    G2_ST(StB(s, base, self + 4u, 0u));
    G2_ST(StB(s, base, self + 13u, 0u));
  } else {
    const u32 n = LdB(base, desc);
    if (n > LdB(base, self + 12u)) {
      if (!LockLeaveWith<C>(ctx, base, s, dep) || s.Stopped()) return true;
      ctx.r3.u64 = kEInvalidArg;
      G2_LEAVE();
      return true;
    }
    G2_ST(StB(s, base, self + 4u, n));
    if (n != 0) {
      u32 i = 0, src = 0, dst = 0;
      do {
        { const u32 a = LdW(base, desc + 4u), b = LdW(base, self + 8u); G2_ST(StB(s, base, b + dst, LdB(base, a + src))); }
        { const u32 a = LdW(base, desc + 4u), b = LdW(base, self + 8u); G2_ST(StB(s, base, b + dst + 1u, LdB(base, a + src + 1u))); }
        { const u32 a = LdW(base, desc + 4u), b = LdW(base, self + 8u); G2_ST(StW(s, base, b + dst + 4u, QuietBits(LdW(base, a + src + 4u)))); }
        { const u32 a = LdW(base, desc + 4u), b = LdW(base, self + 8u); G2_ST(StW(s, base, b + dst + 8u, QuietBits(LdW(base, a + src + 4u)))); }
        i += 1u; src += 8u; dst += 12u;
      } while (i < LdB(base, self + 4u));
    }
    const u32 n2 = LdB(base, self + 4u);
    u32 mx = 0;
    if (n2 != 0) {
      u32 p = LdW(base, self + 8u) + 1u, cnt = n2;
      do {
        const u32 v = LdB(base, p) + 1u;
        if (!(v <= mx)) mx = v;
        cnt -= 1u; p += 12u;
      } while (cnt != 0);
    }
    G2_ST(StB(s, base, self + 13u, mx));
  }
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// sub_82417640: GetValues3(this, desc): under the spin lock, for each of the n = byte(desc+0) entries of 8 bytes at the table desc->4 (a byte index k
// at +0): the float at +4 is set to the float at index k of the table this->8 (12 bytes per index, at +8; copied as a single, a signalling
// NaN quieted) when k is below the limit byte this+4, else to the constant 1.0 (the word at 0x8200084C). Returns 0.
namespace n_82417640 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82417640)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, desc = ctx.r4.u32;
  G2_ENTER(128);
  G2_ENTER_LOCK(dep, raised);
  (void)dep; (void)raised;
  if (LdB(base, desc) != 0) {
    const u32 kw = REX_RO_U32(0x8200084C, 0x3F800000);
    const double f0 = rex::ppc::SingleToDoubleAnyMode(kw);
    u32 i = 0, off = 0;
    do {
      u32 e = LdW(base, desc + 4u) + off;
      if (LdB(base, e) < LdB(base, self + 4u)) {
        e = LdW(base, desc + 4u);
        const u32 t = LdW(base, self + 8u);
        e += off;
        const u32 k = LdB(base, e);
        G2_ST(StW(s, base, e + 4u, QuietBits(LdW(base, t + 12u * k + 8u))));
      } else {
        if (!s.Note(e + 4u, 4)) [[unlikely]] return true;
        REX_STORE_D_F32ANY(e, 4, f0);
        ::banjo::hot::Card(base, e + 4u, 1);
      }
      i += 1u; off += 8u;
    } while (i < LdB(base, desc));
  }
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// sub_82417F88: UpdateVoice(this, index, flush): the XMA context of voice `index` (record of 112 bytes at this->180): its read offset is compared with
// the one the record keeps (word at +92, >> 7). With flush set, or when they differ, the context is disabled and, when they differ, the read offset
// is set to the record's; when they are equal the write offset is compared with the read offset (a difference counts as an update). With flush
// set and different offsets the output buffer is marked valid. When an input buffer is valid the context is enabled and 1 is returned; else the
// update flag (0 / 1).
namespace n_82417F88 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82417F88)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, off = 112u * (ctx.r4.u32 & 0xFFu), flush = ctx.r5.u32;
  G2_ENTER(144);
  const u32 V = LdW(base, self + 180u) + off;
  u32 upd = 0;
  const u32 want = LdW(base, V + 92u) >> 7;
  ctx.r3.u64 = LdW(base, V);
  G2_CALL(C::__imp__XMAGetOutputBufferReadOffset(ctx, base, s));
  const u32 have = ctx.r3.u32;
  bool toCheck = true;
  if (flush != 0 || want != have) {
    ctx.r4.s64 = 1;
    ctx.r3.u64 = LdW(base, LdW(base, self + 180u) + off);
    G2_CALL(C::__imp__XMADisableContext(ctx, base, s));
    if (want != have) {
      ctx.r4.u64 = want;
      ctx.r3.u64 = LdW(base, LdW(base, self + 180u) + off);
      G2_CALL(C::__imp__XMASetOutputBufferReadOffset(ctx, base, s));
      upd = 1;
      toCheck = false;
    }
  }
  if (toCheck) {
    ctx.r3.u64 = LdW(base, LdW(base, self + 180u) + off);
    G2_CALL(C::__imp__XMAGetOutputBufferWriteOffset(ctx, base, s));
    if (have != ctx.r3.u32) upd = 1;
  }
  if (flush != 0 && want != have) {
    ctx.r3.u64 = LdW(base, LdW(base, self + 180u) + off);
    G2_CALL(C::__imp__XMASetOutputBufferValid(ctx, base, s));
  }
  ctx.r3.u64 = LdW(base, LdW(base, self + 180u) + off);
  G2_CALL(C::__imp__XMAIsInputBuffer0Valid(ctx, base, s));
  bool en = ctx.r3.s32 != 0;
  if (!en) {
    ctx.r3.u64 = LdW(base, LdW(base, self + 180u) + off);
    G2_CALL(C::__imp__XMAIsInputBuffer1Valid(ctx, base, s));
    en = ctx.r3.s32 != 0;
  }
  if (en) {
    ctx.r3.u64 = LdW(base, LdW(base, self + 180u) + off);
    G2_CALL(C::__imp__XMAEnableContext(ctx, base, s));
    ctx.r3.s64 = 1;
  } else {
    ctx.r3.u64 = upd;
  }
  G2_LEAVE();
  return true;
}
}

// sub_82418118: SetPosition(this, record): the 12 words of the record are copied to this+116; when the stream is running (flags word this+200 bit 0 set
// and the first voice has an XMA context) and bit 1 is clear, every voice's context is disabled and waited for; then each voice's input read offset is set
// to its word of the record (this+116+8i), and the pending count at +108 of its record to max(halfword(this+120+8i) * sample size byte(this+60+8i), 384);
// when bit 1 is clear every context is enabled again. Otherwise bit 1 of the flags word is set. Returns 0.
namespace n_82418118 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418118)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, src = ctx.r4.u32;
  G2_ENTER(128);
  for (u32 k = 0; k < 12; k++) G2_ST(StW(s, base, self + 116u + 4u * k, LdW(base, src + 4u * k)));
  const u32 f = LdW(base, self + 200u);
  if ((f & 1u) == 0 || LdW(base, LdW(base, self + 180u)) == 0) {
    G2_ST(StW(s, base, self + 200u, f | 2u));
    ctx.r3.s64 = 0;
    G2_LEAVE();
    return true;
  }
  if ((f & 2u) == 0) {
    if (LdB(base, self + 52u) != 0) {
      u32 i = 0;
      do {
        ctx.r4.s64 = 0;
        ctx.r3.u64 = LdW(base, LdW(base, self + 180u) + 112u * i);
        G2_CALL(C::__imp__XMADisableContext(ctx, base, s));
        i = (i + 1u) & 0xFFu;
      } while (i < LdB(base, self + 52u));
    }
    if (LdB(base, self + 52u) != 0) {
      u32 i = 0;
      do {
        ctx.r3.u64 = LdW(base, LdW(base, self + 180u) + 112u * i);
        G2_CALL(C::__imp__XMABlockWhileInUse(ctx, base, s));
        i = (i + 1u) & 0xFFu;
      } while (i < LdB(base, self + 52u));
    }
  }
  if (LdB(base, self + 52u) != 0) {
    u32 i = 0;
    do {
      const u32 o = 112u * i;
      const u32 rec = self + 8u * i;
      ctx.r3.u64 = LdW(base, o + LdW(base, self + 180u));
      ctx.r4.u64 = LdW(base, rec + 116u);
      G2_CALL(C::__imp__XMASetInputBufferReadOffset(ctx, base, s));
      u32 v = u32(int64_t(LdH(base, self + 8u * (i + 15u))) * int64_t(LdB(base, rec + 60u)));
      if (v <= 384u) v = 384u;
      G2_ST(StW(s, base, LdW(base, self + 180u) + o + 108u, v));
      i = (i + 1u) & 0xFFu;
    } while (i < LdB(base, self + 52u));
  }
  if ((LdW(base, self + 200u) & 2u) == 0 && LdB(base, self + 52u) != 0) {
    u32 i = 0;
    do {
      ctx.r3.u64 = LdW(base, LdW(base, self + 180u) + 112u * i);
      G2_CALL(C::__imp__XMAEnableContext(ctx, base, s));
      i = (i + 1u) & 0xFFu;
    } while (i < LdB(base, self + 52u));
  }
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// sub_824184C8: GetInfo(this, out, outByte): when out is not null the 14 words at (this+16)+32 are copied to it (word by word); when outByte is not null the
// byte at (this+16)+153 goes to it; returns 0.
namespace n_824184C8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_824184C8)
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

// sub_82418558 / sub_8241A610: SetGain(this, f1) under the spin lock: the float f1 is stored (as a single) at this+108 (8241A610 also at this+220); 82418558 then
// copies the float at this+108 (a signalling NaN quieted) to +44 of each voice record (112 bytes at this->180, the count is the byte at this+52). Returns 0.
namespace n_82418558 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418558)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const double f31 = ctx.f1.f64;
  G2_ENTER(128);
  G2_ENTER_LOCK(dep, raised);
  (void)dep; (void)raised;
  if (!s.Note(self + 108u, 4)) [[unlikely]] return true;
  REX_STORE_D_F32ANY(self, 108, f31);
  ::banjo::hot::Card(base, self + 108u, 1);
  if (LdB(base, self + 52u) != 0) {
    u32 i = 0;
    do {
      const u32 V = LdW(base, self + 180u) + 112u * i;
      G2_ST(StW(s, base, V + 44u, QuietBits(LdW(base, self + 108u))));
      i = (i + 1u) & 0xFFu;
    } while (i < LdB(base, self + 52u));
  }
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}
namespace n_8241A610 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A610)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const double f31 = ctx.f1.f64;
  G2_ENTER(128);
  G2_ENTER_LOCK(dep, raised);
  (void)dep; (void)raised;
  if (!s.Note(self + 108u, 4)) [[unlikely]] return true;
  REX_STORE_D_F32ANY(self, 108, f31);
  ::banjo::hot::Card(base, self + 108u, 1);
  if (!s.Note(self + 220u, 4)) [[unlikely]] return true;
  REX_STORE_D_F32ANY(self, 220, f31);
  ::banjo::hot::Card(base, self + 220u, 1);
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// sub_8241C388: LookupEntry(this, id): entries of 8 bytes: ids 0..127 in the table this->12 (count this+8), ids 128..255 in the table this->20 (count
// this+16, index id-128); the entry's pointer when both of its words are non-zero and the id is below the count, else 0.
namespace n_8241C388 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241C388)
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

// sub_8241C6F0: ClearEntries(this, list): for each of the n = byte(list+0) ids (bytes at list->4, an id is 128 and above) below the count this+16 whose entry in the table
// this->20 (8 bytes) has both words non-zero, the two words are cleared. Returns 0.
namespace n_8241C6F0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241C6F0)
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

// sub_8241C768: DescriptorBytes(p): 0 for null; with d = *p (0 stays 0) the largest (byte-1 field + 1) over the d.n entries of 12 bytes at d->4 times 8.
namespace n_8241C768 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241C768)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S&) {
  if (kOff) return false;
  const u32 p = ctx.r3.u32;
  ctx.r3.s64 = 0;
  if (p == 0) return true;
  const u32 d = LdW(base, p);
  if (d == 0) return true;
  u32 n = LdB(base, d), mx = 0;
  if (n != 0) {
    u32 e = LdW(base, d + 4u);
    do {
      const u32 v = LdB(base, e) + 1u;
      if (!(v <= mx)) mx = v;
      n -= 1u; e += 12u;
    } while (n != 0);
  }
  ctx.r3.u64 = u64(mx << 3);
  return true;
}
}

// sub_8241CA08: DescribeFormat(src, out): out.b1 = (src.b0 == 3 ? the sum of the bytes at src+12+8*i over the n = byte(src+4) entries : byte(src+4)), out.b0 = 0,
// out.w4 = 48000. r3 is the byte(src+4) in the second case and unchanged in the first.
namespace n_8241CA08 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241CA08)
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

// sub_8241DA88: GetFormatRecord(this, out): a 32-byte record: zeroed, out.b1 = byte(this+1), out.w4 = 48000, out.w8 = this+12, out.w16 = this+20, out.w20 = this+24,
// out.b24 = byte(this+8) (1 for 0), out.b25 = byte(this+9) (6 for 0), out.w28 = this+16.
namespace n_8241DA88 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241DA88)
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

// sub_8241DF70: NextPrime(n): 1 for n <= 1, 9973 for n >= 9973, else the entry of the table of 1230 primes at 0x820F0CD0 found by the original's binary
// search (the table entry equal to n, else the one where the search settles). 23 callers.
namespace n_8241DF70 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241DF70)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S&) {
  if (kOff) return false;
  const u32 n = ctx.r3.u32;
  if (n <= 1u) { ctx.r3.s64 = 1; return true; }
  if (n >= 9973u) { ctx.r3.s64 = 9973; return true; }
  constexpr u32 tbl = 0x820F0CD0u;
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

// The object list of the engine object (the word at 0x82949CA0): objects with a state byte at +61 (bit 0 = failed, bit 6 = queued) are chained by a node at
// object + the offset word at engine+36 into the circular list headed at engine+28 (+0 next, +4 previous).
constexpr u32 kEngine = 0x82949CA0u;

// sub_8241D138: Dequeue(this, now): under the spin lock. A not queued object (bit 6 clear) gives E_ABORT (0x80004004). With now == 0, while the object is the
// engine's current one (the words at engine+84 / +88) the lock is released and taken again until bit 6 clears (E_ABORT then). Otherwise, under a second
// hold of the lock, the object's node is unlinked from the engine's list (when it is linked) and bit 6 of the state byte cleared. Returns 0.
namespace n_8241D138 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241D138)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, now = ctx.r4.u32;
  G2_ENTER(128);
  G2_ENTER_LOCK(d0, rz0);
  (void)d0; (void)rz0;
  u32 engine = 0;
  bool abort_ = false;
  if ((LdB(base, self + 61u) & 0x40u) == 0) {
    abort_ = true;
  } else if (now != 0) {
    engine = LdW(base, kEngine);
  } else {
    for (;;) {
      engine = LdW(base, kEngine);
      if (self == LdW(base, engine + 84u) || self == LdW(base, engine + 88u)) {
        if (!LockLeave<C>(ctx, base, s) || s.Stopped()) return true;
        u32 d; u64 rz;
        if (!LockEnter<C>(ctx, base, s, d, rz) || s.Stopped()) return true;
        if ((LdB(base, self + 61u) & 0x40u) != 0) continue;
        abort_ = true;
      }
      break;
    }
  }
  if (abort_) {
    G2_LEAVE_LOCK();
    ctx.r3.u64 = kEAbort;
    G2_LEAVE();
    return true;
  }
  {
    G2_ENTER_LOCK(d1, rz1);
    (void)d1; (void)rz1;
    const u32 node = LdW(base, engine + 36u) + self;
    const u32 next = LdW(base, node);
    if (next != node) {
      const u32 prev0 = LdW(base, node + 4u);
      G2_ST(StW(s, base, next + 4u, prev0));
      const u32 prev = LdW(base, node + 4u);
      const u32 next2 = LdW(base, node);
      G2_ST(StW(s, base, prev, next2));
      G2_ST(StW(s, base, node + 4u, node));
      G2_ST(StW(s, base, node, node));
    }
    G2_LEAVE_LOCK();
  }
  {
    G2_ENTER_LOCK(d2, rz2);
    (void)d2; (void)rz2;
    G2_ST(StB(s, base, self + 61u, LdB(base, self + 61u) & 0xBFu));
    G2_LEAVE_LOCK();
  }
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// sub_8241D598: Enqueue(this): under the spin lock: a failed object (bit 0 of +61) returns 0x8000FFFF; a not yet queued one (bit 6 clear) gets bit 6 set and its node
// appended at the tail of the engine's list; returns 0.
namespace n_8241D598 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241D598)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G2_ENTER(144);
  G2_ENTER_LOCK(d0, rz0);
  (void)d0; (void)rz0;
  u64 res = 0;
  const u32 f = LdB(base, self + 61u);
  if ((f & 1u) != 0) {
    res = 0xFFFFFFFF8000FFFFull;
  } else if ((f & 0x40u) == 0) {
    {
      G2_ENTER_LOCK(d1, rz1);
      (void)d1; (void)rz1;
      G2_ST(StB(s, base, self + 61u, LdB(base, self + 61u) | 0x40u));
      G2_LEAVE_LOCK();
    }
    const u32 engine = LdW(base, kEngine);
    G2_ENTER_LOCK(d2, rz2);
    (void)d2; (void)rz2;
    const u32 head = engine + 28u;
    const u32 node = LdW(base, head + 8u) + self;
    G2_ST(StW(s, base, node, head));
    const u32 tail = LdW(base, head + 4u);
    G2_ST(StW(s, base, node + 4u, tail));
    G2_ST(StW(s, base, head + 4u, node));
    const u32 prev = LdW(base, node + 4u);
    G2_ST(StW(s, base, prev, node));
    G2_LEAVE_LOCK();
  }
  G2_LEAVE_LOCK();
  ctx.r3.u64 = res;
  G2_LEAVE();
  return true;
}
}

// ---------------------------------------------------------------------------------------------------------------------
// Constructors, destructors and glue that call other library functions (each in the original's order; r1 moved to the original's frame).
// ---------------------------------------------------------------------------------------------------------------------

// sub_82418080: tail-like glue: when the word at desc+8 is not a plain index (above 254 and not 0xFFFFFFFF) the 22-word descriptor is copied to the
// stack record at r1+80 with that word replaced by 0xFFFFFFFF and used instead; then sub_82417B40(this+16, desc) is called and its result returned.
namespace n_82418080 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418080)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  u64 desc = ctx.r4.u64;
  G2_ENTER(176);
  const u32 w = LdW(base, u32(desc) + 8u);
  if (!(w <= 254u || w == 0xFFFFFFFFu)) {
    for (u32 k = 0; k < 22; k++) G2_ST(StWs(s, base, sp1 + 80u + 4u * k, LdW(base, u32(desc) + 4u * k)));
    desc = sp1 + 80u;
    G2_ST(StWs(s, base, sp1 + 88u, 0xFFFFFFFFu));
  }
  ctx.r4.u64 = desc;
  ctx.r3.s64 = int64_t(self) + 16;
  G2_CALL(C::sub_82417B40(ctx, base, s));
  G2_LEAVE();
  return true;
}
}

// sub_82418510: Init(this): sub_82417AC0(this+16); when it succeeds (not negative) the halfwords at this+104 and +106 are set to 1; returns its result.
namespace n_82418510 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418510)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G2_ENTER(96);
  ctx.r3.s64 = int64_t(ctx.r3.s64) + 16;
  G2_CALL(C::__imp__sub_82417AC0(ctx, base, s));
  if (ctx.r3.s32 >= 0) {
    G2_ST(StH(s, base, self + 104u, 1u));
    G2_ST(StH(s, base, self + 106u, 1u));
  }
  G2_LEAVE();
  return true;
}
}

// sub_8241A5B0: Init(this): sub_82417AC0(this+16); when it succeeds this+106 = 1 and this+104 = table[byte(this+192)] * byte(this+193) (the table of words at
// 0x820F0BB8); returns its result.
namespace n_8241A5B0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A5B0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G2_ENTER(96);
  ctx.r3.s64 = int64_t(ctx.r3.s64) + 16;
  G2_CALL(C::__imp__sub_82417AC0(ctx, base, s));
  if (ctx.r3.s32 >= 0) {
    const u32 b192 = LdB(base, self + 192u), b193 = LdB(base, self + 193u);
    const u32 e = LdW(base, 0x820F0BB8u + (b192 << 2));
    G2_ST(StH(s, base, self + 106u, 1u));
    G2_ST(StH(s, base, self + 104u, u32(int64_t(int32_t(e)) * int64_t(b193))));
  }
  G2_LEAVE();
  return true;
}
}

// sub_824178E0: constructor: the vtable word of this = 0x820F09A0, sub_8241E168(this+4) (two list heads); returns (the result register is dead in the build).
namespace n_824178E0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_824178E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  ctx.r3.s64 = int64_t(self) + 4;
  G2_ST(StW(s, base, u32(self), 0x820F09A0u));
  G2_CALL(C::__imp__sub_8241E168(ctx, base, s));
  REX_DEAD_DEF(r3, ctx.r3.u64 = self);
  G2_LEAVE();
  return true;
}
}

// sub_82417938: Init(this, src, a, b): the 14 words at src are copied to this+32; this+92 = the float at 0x8200084C (1.0), this+88 = 1 (halfword),
// this+152 = 32 (byte), this+90 = 1 (halfword), this+96 = the float at 0x82000850 (0.0), this+148 = 0; then a tail call of sub_8241E0A8(this+4, a, b).
namespace n_82417938 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82417938)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a5 = ctx.r5.u64, a7 = ctx.r7.u64;
  const u32 src = ctx.r4.u32, me = u32(self);
  for (u32 k = 0; k < 14; k++) G2_ST(StW(s, base, me + 32u + 4u * k, LdW(base, src + 4u * k)));
  const u32 f1 = REX_RO_CFG_U32(0x8200084C, 0x3F800000u, LdW(base, 0x8200084Cu));
  G2_ST(StW(s, base, me + 92u, QuietBits(f1)));
  G2_ST(StH(s, base, me + 88u, 1u));
  G2_ST(StB(s, base, me + 152u, 32u));
  G2_ST(StH(s, base, me + 90u, 1u));
  const u32 f0 = REX_RO_CFG_U32(0x82000850, 0x0u, LdW(base, 0x82000850u));
  G2_ST(StW(s, base, me + 96u, QuietBits(f0)));
  G2_ST(StW(s, base, me + 148u, 0u));
  ctx.r4.u64 = a5;
  ctx.r5.u64 = a7;
  ctx.r3.s64 = int64_t(self) + 4;
  C::sub_8241E0A8(ctx, base, s);
  return true;
}
}

// sub_8241E070: destructor body: sub_8241DFE8(this+12), sub_8241DFE8(this); returns the last result.
namespace n_8241E070 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241E070)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  ctx.r3.s64 = int64_t(self) + 12;
  G2_CALL(C::__imp__sub_8241DFE8(ctx, base, s));
  ctx.r3.u64 = self;
  G2_CALL(C::__imp__sub_8241DFE8(ctx, base, s));
  G2_LEAVE();
  return true;
}
}

// sub_8241A558: destructor body of the sink object: the vtable words of this (0x820F0B50), this+4 (0x820F0B28) and this+16 (0x820F0AD8) are set, then
// sub_82413620(this+4); returns this.
namespace n_8241A558 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A558)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  ctx.r3.s64 = int64_t(self) + 4;
  G2_ST(StW(s, base, u32(self), 0x820F0B50u));
  G2_ST(StW(s, base, u32(self) + 4u, 0x820F0B28u));
  G2_ST(StW(s, base, u32(self) + 16u, 0x820F0AD8u));
  G2_CALL(C::__imp__sub_82413620(ctx, base, s));
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}

// sub_8241C8E0: destructor body: the vtable word = 0x820F0BEC; when the word at this+20 is not null it is freed (sub_82414D10(, ptr, 0x60820004): the first
// argument register is dead in the build) and cleared; the vtable word = 0x820EF998; returns this.
namespace n_8241C8E0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241C8E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  const u32 p = LdW(base, u32(self) + 20u);
  ctx.r4.u64 = p;
  G2_ST(StW(s, base, u32(self), 0x820F0BECu));
  if (p != 0) {
    REX_DEAD_DEF(r3, ctx.r3.s64 = int64_t(0xFFFFFFFF82950000ll) - 25448);
    ctx.r5.u64 = 0x60820004ull;
    G2_CALL(C::__imp__sub_82414D10(ctx, base, s));
    G2_ST(StW(s, base, u32(self) + 20u, 0u));
  }
  G2_ST(StW(s, base, u32(self), 0x820EF998u));
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}

// sub_8241C950: GetSize(this, out): *out = sub_8241C768(this) + 24; returns 0.
namespace n_8241C950 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241C950)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 out = ctx.r4.u32;
  G2_ENTER(96);
  G2_CALL(C::__imp__sub_8241C768(ctx, base, s));
  const u64 r11 = ctx.r3.u64 + 24ull;
  ctx.r3.s64 = 0;
  G2_ST(StW(s, base, out, u32(r11)));
  G2_LEAVE();
  return true;
}
}

// The free glue of the deleting destructors: when bit 0 of the flags argument is set the object is freed: sub_82414D10(<dead>, this, 0x60820000).
#define G2_FREE_THIS(self) do { \
    ctx.r5.u64 = 0x60820000ull; ctx.r4.u64 = (self); \
    REX_DEAD_DEF(r3, ctx.r3.s64 = int64_t(0xFFFFFFFF82950000ll) - 25448); \
    G2_CALL(C::__imp__sub_82414D10(ctx, base, s)); } while (0)

// sub_824171E0 / 82417A50 / 8241B5A8: deleting destructors (r4 bit 0: free the object). 824171E0: vtable word = 0x820F0980. 82417A50: vtable word = 0x820F09A0,
// sub_8241E070(this+4). 8241B5A8: vtable word = 0x820F0BC4, the object at this+8 (when not null) is released (vtable[1]) and cleared, vtable word = 0x820EF998. Return this.
namespace n_824171E0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_824171E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 flags = ctx.r4.u32;
  G2_ENTER(96);
  G2_ST(StW(s, base, u32(self), 0x820F0980u));
  if ((flags & 1u) != 0) G2_FREE_THIS(self);
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}
namespace n_82417A50 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82417A50)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 flags = ctx.r4.u32;
  G2_ENTER(112);
  ctx.r3.s64 = int64_t(self) + 4;
  G2_ST(StW(s, base, u32(self), 0x820F09A0u));
  G2_CALL(C::__imp__sub_8241E070(ctx, base, s));
  if ((flags & 1u) != 0) G2_FREE_THIS(self);
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}
namespace n_8241B5A8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241B5A8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 flags = ctx.r4.u32;
  G2_ENTER(112);
  const u32 obj = LdW(base, u32(self) + 8u);
  ctx.r3.u64 = obj;
  G2_ST(StW(s, base, u32(self), 0x820F0BC4u));
  if (obj != 0) {
    const u32 vt = LdW(base, obj);
    const u32 fn = LdW(base, vt + 4u);
    G2_VCALL(fn);
    G2_ST(StW(s, base, u32(self) + 8u, 0u));
  }
  G2_ST(StW(s, base, u32(self), 0x820EF998u));
  if ((flags & 1u) != 0) G2_FREE_THIS(self);
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}

// sub_82417AC0: SetFormat(this, src, flag): E_UNEXPECTED (0x8000FFFF) when bit 0 of the byte this+152 is set or the list at this+4 has an element; otherwise the 14 words at src are
// copied to this+32, byte(this+153) = flag, and vtable[16](this, <fn>, f1 = the float at 0x82000850 (0.0)) is tail called.
namespace n_82417AC0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82417AC0)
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
  { const u32 w = REX_RO_U32(0x82000850, 0x00000000); ctx.f1.f64 = rex::ppc::SingleToDoubleAnyMode(w); }
  const u32 fn = LdW(base, vt + 64u);
  ctx.r6.u64 = vt;
  ctx.r4.u64 = fn;
  G2_VCALL(fn);
  return true;
}
}

// sub_8241C420 / 8241C488: Dispatch(this, record, a [, b]): the entry for the id byte at record+0 (sub_8241C388); none: E_NOTIMPL (0x80004001); else its first word
// (8241C488: the second word) is called as fn(record, a [, b]); returns its result.
namespace n_8241C420 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241C420)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 rec = ctx.r4.u64, a = ctx.r5.u64;
  G2_ENTER(112);
  ctx.r4.u64 = LdB(base, u32(rec));
  G2_CALL(C::__imp__sub_8241C388(ctx, base, s));
  if (ctx.r3.u32 == 0) {
    ctx.r3.u64 = kENotImpl;
  } else {
    const u32 fn = LdW(base, ctx.r3.u32);
    ctx.r4.u64 = a;
    ctx.r3.u64 = rec;
    G2_VCALL(fn);
  }
  G2_LEAVE();
  return true;
}
}
namespace n_8241C488 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241C488)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 rec = ctx.r4.u64, a = ctx.r5.u64, b = ctx.r6.u64;
  G2_ENTER(112);
  ctx.r4.u64 = LdB(base, u32(rec));
  G2_CALL(C::__imp__sub_8241C388(ctx, base, s));
  if (ctx.r3.u32 == 0) {
    ctx.r3.u64 = kENotImpl;
  } else {
    const u32 fn = LdW(base, ctx.r3.u32 + 4u);
    ctx.r5.u64 = b;
    ctx.r4.u64 = a;
    ctx.r3.u64 = rec;
    G2_VCALL(fn);
  }
  G2_LEAVE();
  return true;
}
}

// sub_8241CC98: SetEffective(this): the object at this+76 gets vtable[20](obj, f1 = gain(this+140) * scale), scale = the float at engine+4*(b+18) for the index byte
// b = this+144 below 2 (the engine object = the word at 0x82949CA0), else 1.0 (the word at 0x8200084C); tail call.
namespace n_8241CC98 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241CC98)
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
    const u32 w = REX_RO_U32(0x8200084C, 0x3F800000); float fl; std::memcpy(&fl, &w, 4);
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

// sub_8241B2F0 / sub_8241C990: CreateObject(this, allocator, out): the allocator's vtable[5](allocator, size) (268 / 24 bytes) must return a block, which is built by
// sub_8241AB78(block, this, allocator) / sub_8241C7C8(block, this, allocator) (must return the object); *out = the object (8241C990: + 8); returns 0, else E_OUTOFMEMORY.
template <class C, class S, u32 SIZE, bool B2F0>
[[gnu::always_inline]] inline bool CreateObject(PPCContext& __restrict ctx, u8* base, S& s) {
  const u64 self = ctx.r3.u64, alloc = ctx.r4.u64;
  const u32 out = ctx.r5.u32;
  G2_ENTER(112);
  ctx.r4.s64 = SIZE;
  ctx.r3.u64 = alloc;
  const u32 vt = LdW(base, u32(alloc));
  const u32 fn = LdW(base, vt + 20u);
  G2_VCALL(fn);
  if (ctx.r3.u32 != 0) {
    ctx.r5.u64 = alloc;
    ctx.r4.u64 = self;
    if constexpr (B2F0) { G2_CALL(C::sub_8241AB78(ctx, base, s)); } else { G2_CALL(C::__imp__sub_8241C7C8(ctx, base, s)); }
    const u32 obj = ctx.r3.u32;
    if (obj != 0) {
      ctx.r3.s64 = 0;
      G2_ST(StW(s, base, out, B2F0 ? obj : obj + 8u));
      G2_LEAVE();
      return true;
    }
  }
  ctx.r3.u64 = kEOutOfMemory;
  G2_LEAVE();
  return true;
}
namespace n_8241B2F0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241B2F0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return CreateObject<C, S, 268u, true>(ctx, base, s); }
}
namespace n_8241C990 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241C990)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return CreateObject<C, S, 24u, false>(ctx, base, s); }
}

// sub_82417238: Init(this, n, desc, allocator): the byte this+12 = max(n & 0xFF, byte(desc+0)) (desc may be null: n); when it is not zero the table this+8 = allocator
// vtable[5](allocator, 12 * count); then this->vtable[3](this, desc) is called and its result returned.
namespace n_82417238 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82417238)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64, desc = ctx.r5.u64, alloc = ctx.r6.u64;
  G2_ENTER(112);
  u64 r10 = a4;
  if (u32(desc) != 0) {
    const u64 b = LdB(base, u32(desc));
    if (!((a4 & 0xFFu) <= b)) r10 = a4; else r10 = b;
  }
  const u32 cnt = u32(r10) & 0xFFu;
  G2_ST(StB(s, base, u32(self) + 12u, u32(r10)));
  if (cnt != 0) {
    const u32 vt = LdW(base, u32(alloc));
    ctx.r3.u64 = alloc;
    ctx.r4.u64 = u64(((cnt + cnt * 2u) << 2) & 0xFFFFFFFCu);
    const u32 fn = LdW(base, vt + 20u);
    ctx.r6.u64 = fn;
    G2_VCALL(fn);
    G2_ST(StW(s, base, u32(self) + 8u, ctx.r3.u32));
  }
  const u32 vt2 = LdW(base, u32(self));
  ctx.r4.u64 = desc;
  ctx.r3.u64 = self;
  const u32 fn2 = LdW(base, vt2 + 12u);
  G2_VCALL(fn2);
  G2_LEAVE();
  return true;
}
}

// sub_824179A8: Reset(this): E_UNEXPECTED (0x8000FFFF) when bit 0 of the byte this+152 is set; else vtable[19](this, 0, E_ABORT) is repeated while it returns non-zero, then
// vtable[17](this, 24, 0) and this+148 = 0; returns 0.
namespace n_824179A8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_824179A8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  if ((LdB(base, u32(self) + 152u) & 1u) != 0) {
    ctx.r3.u64 = 0xFFFFFFFF8000FFFFull;
    G2_LEAVE();
    return true;
  }
  do {
    const u32 vt = LdW(base, u32(self));
    ctx.r5.u64 = kEAbort; ctx.r4.s64 = 0; ctx.r3.u64 = self;
    const u32 fn = LdW(base, vt + 76u);
    G2_VCALL(fn);
  } while (ctx.r3.u32 != 0);
  {
    const u32 vt = LdW(base, u32(self));
    ctx.r5.s64 = 0; ctx.r4.s64 = 24; ctx.r3.u64 = self;
    const u32 fn = LdW(base, vt + 68u);
    G2_VCALL(fn);
  }
  ctx.r5.s64 = 0;
  ctx.r3.s64 = 0;
  G2_ST(StW(s, base, u32(self) + 148u, 0u));
  G2_LEAVE();
  return true;
}
}

// sub_824183C8 / 82418420 / 82418470: through the object at this+16's vtable[18](obj, &record) (the record at r1+80 receives an object pointer p): on success
// 824183C8: *out = word(p+16); 82418420: word(p+16) = r4; 82418470: *out = word(p+92). Returns the call's result.
template <int KIND, class C, class S>
[[gnu::always_inline]] inline bool ViaObject18(PPCContext& __restrict ctx, u8* base, S& s) {
  const u32 outv = ctx.r4.u32;
  G2_ENTER(112);
  const u32 o = ctx.r3.u32 + 16u;
  ctx.r3.u64 = u64(int64_t(ctx.r3.s64) + 16);
  ctx.r4.u64 = sp1 + 80u;
  const u32 vt = LdW(base, o);
  const u32 fn = LdW(base, vt + 72u);
  G2_VCALL(fn);
  if (ctx.r3.s32 >= 0) {
    const u32 p = LdW(base, sp1 + 80u);
    if constexpr (KIND == 0) { const u32 v = LdW(base, p + 16u); G2_ST(StW(s, base, outv, v)); }
    else if constexpr (KIND == 1) { G2_ST(StW(s, base, p + 16u, outv)); }
    else { const u32 v = LdW(base, p + 92u); G2_ST(StW(s, base, outv, v)); }
  }
  G2_LEAVE();
  return true;
}
namespace n_824183C8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_824183C8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return ViaObject18<0, C>(ctx, base, s); }
}
namespace n_82418420 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418420)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return ViaObject18<1, C>(ctx, base, s); }
}
namespace n_82418470 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418470)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return ViaObject18<2, C>(ctx, base, s); }
}

// sub_82418650: SetRate(this, f1) under the spin lock: the float f1 (a single) at this+112; for each voice record (112 bytes at this->180, count byte this+52) the record's
// flags: byte(rec+16) = 1 (record = voice+4), byte(rec+17) = byte(this+60+8i); the float at this+112 and 2.0 (the double at 0x8200C0A0) go to sub_8247A498 (a power
// function: f1 = result); the word at rec+84 gets bit 0 set and the word at rec+20 = trunc(double(word(this+8*(i+7))) * result) (stfiwx: the low 32 bits). Returns 0.
namespace n_82418650 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418650)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const double arg = ctx.f1.f64;
  G2_ENTER(160);
  G2_ENTER_LOCK(dep, raised);
  (void)dep; (void)raised;
  ctx.fpscr.disableFlushMode();
  if (!s.Note(self + 112u, 4)) [[unlikely]] return true;
  { const float fl = float(arg); u32 w; std::memcpy(&w, &fl, 4); G2_ST(StW(s, base, self + 112u, w)); }
  if (LdB(base, self + 52u) != 0) {
    const u64 two = REX_RO_U64(0x8200C0A0, 0x4000000000000000ull);
    u32 i = 0;
    do {
      const u32 rec = LdW(base, self + 180u) + 112u * i + 4u;
      REX_FLUSH_KNOWN_OFF();
      ctx.f2.f64 = double(REX_LOAD_D_F32(self, 112));
      { double d2; std::memcpy(&d2, &two, 8); ctx.f1.f64 = d2; }
      const u32 rate = LdW(base, self + 8u * (i + 7u));
      const u32 sz = LdB(base, self + 8u * i + 60u);
      G2_ST(StB(s, base, rec + 12u, 1u));
      G2_ST(StB(s, base, rec + 13u, sz));
      G2_CALL(C::sub_8247A498(ctx, base, s));
      const u32 w80 = LdW(base, rec + 80u);
      ctx.fpscr.disableFlushMode();
      G2_ST(StW(s, base, rec + 80u, w80 | 1u));
      const double prod = double(int64_t(rate)) * ctx.f1.f64;
      const int64_t t = rex::ppc::fctidz(prod);
      G2_ST(StW(s, base, rec + 16u, u32(t)));
      i = (i + 1u) & 0xFFu;
    } while (i < LdB(base, self + 52u));
  }
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// sub_82418A68: Teardown(this): when bit 0 of the flags word this+200 is set it is cleared; every voice's XMA context (the word at the start of the 112-byte records at this->180)
// is released and cleared (XMAReleaseContext), bit 0 is cleared again and the contexts are created again (XMACreateContext(&slot), until one fails); then
// sub_824179A8(this+16) runs; its result is returned.
namespace n_82418A68 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82418A68)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 me = u32(self);
  G2_ENTER(128);
  const u32 f = LdW(base, me + 200u);
  if ((f & 1u) != 0) {
    G2_ST(StW(s, base, me + 200u, f & 0xFFFFFFFEu));
    if (LdB(base, me + 52u) != 0) {
      u32 i = 0;
      do {
        const u32 off = 112u * i;
        const u32 c = LdW(base, LdW(base, me + 180u) + off);
        ctx.r3.u64 = c;
        if (c != 0) {
          G2_CALL(C::__imp__XMAReleaseContext(ctx, base, s));
          G2_ST(StW(s, base, LdW(base, me + 180u) + off, 0u));
        }
        i = (i + 1u) & 0xFFu;
      } while (i < LdB(base, me + 52u));
    }
    G2_ST(StW(s, base, me + 200u, LdW(base, me + 200u) & 0xFFFFFFFEu));
    u32 i = 0;
    for (;;) {
      const u32 idx = i & 0xFFu;
      if (idx >= LdB(base, me + 52u)) break;
      ctx.r3.u64 = u64(112u * idx) + u64(LdW(base, me + 180u));
      G2_CALL(C::__imp__XMACreateContext(ctx, base, s));
      i = (idx + 1u) & 0xFFu;
      if (!(ctx.r3.s32 >= 0)) break;
    }
  }
  ctx.r3.s64 = int64_t(self) + 16;
  G2_CALL(C::sub_824179A8(ctx, base, s));
  G2_LEAVE();
  return true;
}
}

// sub_8241A3E0: CreateObject(this, allocator, out): block = allocator vtable[5](allocator, 260) (none: E_OUTOFMEMORY); obj = sub_82419620(block, this, allocator) (none: E_OUTOFMEMORY);
// vtable[26](obj) must not fail (else the sub-object at obj+4 is released through its vtable[3] and the failure returned); *out = obj; returns the result.
namespace n_8241A3E0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A3E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, alloc = ctx.r4.u64;
  const u32 out = ctx.r5.u32;
  G2_ENTER(112);
  ctx.r4.s64 = 260;
  ctx.r3.u64 = alloc;
  const u32 vt = LdW(base, u32(alloc));
  const u32 fn = LdW(base, vt + 20u);
  G2_VCALL(fn);
  u32 obj = 0;
  if (ctx.r3.u32 != 0) {
    ctx.r5.u64 = alloc;
    ctx.r4.u64 = self;
    G2_CALL(C::sub_82419620(ctx, base, s));
    obj = ctx.r3.u32;
  }
  if (obj == 0) {
    ctx.r3.u64 = kEOutOfMemory;
    G2_LEAVE();
    return true;
  }
  {
    const u32 vt2 = LdW(base, obj);
    ctx.r3.u64 = obj;
    const u32 fn2 = LdW(base, vt2 + 104u);
    G2_VCALL(fn2);
  }
  const u64 r30 = ctx.r3.u64;
  if (int32_t(r30) >= 0) {
    G2_ST(StW(s, base, out, obj));
    ctx.r3.u64 = r30;
    G2_LEAVE();
    return true;
  }
  ctx.r3.u64 = u64(obj) + 4u;
  const u32 sub = LdW(base, obj + 4u);
  const u32 fn3 = LdW(base, sub + 12u);
  G2_VCALL(fn3);
  ctx.r3.u64 = r30;
  G2_LEAVE();
  return true;
}
}

// sub_8241AA60: Flush(this) under the spin lock: when the list at (this+16)+4 holds an element, vtable[17](this+16, 8, 8) of the sub-object is called; returns 0.
namespace n_8241AA60 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241AA60)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 sub = ctx.r3.u32 + 16u;
  G2_ENTER(128);
  G2_ENTER_LOCK(dep, raised);
  (void)dep; (void)raised;
  const u32 head = sub + 4u;
  const u32 nx = LdW(base, head);
  if (head != nx && (nx - LdW(base, head + 8u)) != 0) {
    const u32 vt = LdW(base, sub);
    ctx.r5.s64 = 8; ctx.r4.s64 = 8; ctx.r3.u64 = sub;
    const u32 fn = LdW(base, vt + 68u);
    G2_VCALL(fn);
  }
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// sub_8241B360: deleting-release glue: o = the word at this+8; (o: vtable[0](o)); this->vtable[0](this, 1); (o: vtable[1](o)); returns the last result.
namespace n_8241B360 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241B360)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(112);
  const u32 o = LdW(base, u32(self) + 8u);
  if (o != 0) {
    ctx.r3.u64 = o;
    const u32 vt = LdW(base, o);
    const u32 fn = LdW(base, vt);
    G2_VCALL(fn);
  }
  {
    const u32 vt = LdW(base, u32(self));
    ctx.r4.s64 = 1; ctx.r3.u64 = self;
    const u32 fn = LdW(base, vt);
    G2_VCALL(fn);
  }
  if (o != 0) {
    const u32 vt = LdW(base, o);
    ctx.r3.u64 = o;
    const u32 fn = LdW(base, vt + 4u);
    G2_VCALL(fn);
  }
  G2_LEAVE();
  return true;
}
}

// sub_8241B640: GetBufferSize(this, out): a record {word(this+4) or 0x820EFB88} at r1+80 goes to sub_8241C950 (size at r1+88); a format record at r1+96 (channel byte
// max(byte(this+0), 6), rate 48000) to sub_824148D8 (frame size at r1+84); *out = 2 * frames + size + (byte(this+1) ? 24 * byte(this+1) + 4 : 0). A failing call's result is returned.
namespace n_8241B640 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241B640)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, out = ctx.r4.u32;
  G2_ENTER(144);
  u32 r11 = LdW(base, self + 4u);
  if (r11 == 0) r11 = 0x820EFB88u;
  ctx.r4.u64 = sp1 + 88u;
  G2_ST(StWs(s, base, sp1 + 80u, r11));
  ctx.r3.u64 = sp1 + 80u;
  G2_CALL(C::__imp__sub_8241C950(ctx, base, s));
  if (ctx.r3.s32 < 0) { G2_LEAVE(); return true; }
  const u32 b0 = LdB(base, self);
  G2_ST(StDs(s, base, sp1 + 96u, 0));
  G2_ST(StDs(s, base, sp1 + 104u, 0));
  G2_ST(StWs(s, base, sp1 + 112u, 0u));
  G2_ST(StBs(s, base, sp1 + 96u, 0u));
  G2_ST(StBs(s, base, sp1 + 100u, 0u));
  const u32 ch = b0 > 6u ? b0 : 6u;
  G2_ST(StBs(s, base, sp1 + 101u, ch));
  ctx.r4.u64 = sp1 + 84u;
  G2_ST(StWs(s, base, sp1 + 104u, 48000u));
  ctx.r3.u64 = sp1 + 96u;
  G2_CALL(C::__imp__sub_824148D8(ctx, base, s));
  if (ctx.r3.s32 < 0) { G2_LEAVE(); return true; }
  const u32 frames = LdW(base, sp1 + 84u);
  const u32 b1 = LdB(base, self + 1u);
  const u32 size = LdW(base, sp1 + 88u);
  u32 r10 = (frames << 1) + size;
  if (b1 != 0) r10 = ((b1 + (b1 << 1)) << 3) + r10 + 4u;
  G2_ST(StW(s, base, out, r10));
  G2_LEAVE();
  return true;
}
}

// sub_8241C160: constructor of the engine object (this = r3, r4 = an optional interface it keeps at this+8 and references through vtable[0]): the vtable words,
// reference count 1, three circular list heads at this+28 / +40 / +52 (the third offset words 24 / 16 / 24), the floats this+72 / +76 = 1.0 and the engine
// pointer (the word at 0x82949CA0) = this. Returns this.
namespace n_8241C160 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241C160)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 selfFull = ctx.r3.u64;
  const u32 self = ctx.r3.u32, itf = ctx.r4.u32;
  G2_ENTER(96);
  G2_ST(StW(s, base, self + 8u, itf));
  G2_ST(StW(s, base, self, 0x820F0BC4u));
  G2_ST(StW(s, base, self + 4u, 1u));
  if (itf != 0) {
    const u32 vt = LdW(base, itf);
    ctx.r3.u64 = itf;
    const u32 fn = LdW(base, vt);
    G2_VCALL(fn);
  }
  const u32 a = self + 28u, b = self + 40u, c = self + 52u;
  G2_ST(StW(s, base, self, 0x820F0BD8u));
  G2_ST(StW(s, base, a + 8u, 24u));
  G2_ST(StW(s, base, a, a));
  G2_ST(StW(s, base, a + 4u, a));
  G2_ST(StW(s, base, b + 8u, 16u));
  G2_ST(StW(s, base, b, b));
  G2_ST(StW(s, base, b + 4u, b));
  G2_ST(StW(s, base, c + 8u, 24u));
  G2_ST(StW(s, base, c, c));
  G2_ST(StW(s, base, c + 4u, c));
  G2_ST(StW(s, base, self + 72u, 0x3F800000u));
  G2_ST(StW(s, base, kEngine, self));
  G2_ST(StW(s, base, self + 76u, 0x3F800000u));
  ctx.r3.u64 = selfFull;
  G2_LEAVE();
  return true;
}
}

// sub_8241C7C8: constructor from a descriptor record: vtable word 0x820F0BEC, count 1; the descriptor d = *r4 (n = byte(d+0) entries of 12 bytes at d->4, a byte index k at +0, a
// word at +4 and one at +8): this+8 = the largest k + 1, the table this+12 = allocator vtable[5](allocator, 8 * that) when it is not zero; for each entry table[k].w0 = entry.w4 and
// table[k].w1 = entry.w8. Returns this.
namespace n_8241C7C8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241C7C8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 me = u32(self), holder = ctx.r4.u32;
  const u64 alloc = ctx.r5.u64;
  G2_ENTER(112);
  G2_ST(StW(s, base, me, 0x820F0BECu));
  G2_ST(StW(s, base, me + 4u, 1u));
  {
    const u32 d = LdW(base, holder);
    u32 n = LdB(base, d), mx = 0;
    if (n != 0) {
      u32 p = LdW(base, d + 4u);
      do {
        const u32 v = LdB(base, p) + 1u;
        if (!(v <= mx)) mx = v;
        n -= 1u; p += 12u;
      } while (n != 0);
    }
    G2_ST(StW(s, base, me + 8u, mx));
    if (mx != 0) {
      const u32 vt = LdW(base, u32(alloc));
      ctx.r4.u64 = u64(mx << 3);
      ctx.r3.u64 = alloc;
      const u32 fn = LdW(base, vt + 20u);
      ctx.r7.u64 = fn;
      G2_VCALL(fn);
      G2_ST(StW(s, base, me + 12u, ctx.r3.u32));
    }
  }
  {
    const u32 d = LdW(base, holder);
    if (LdB(base, d) != 0) {
      u32 i = 0, off = 0;
      do {
        const u32 ent = LdW(base, d + 4u) + off;
        const u32 tbl = LdW(base, me + 12u);
        const u32 k8 = LdB(base, ent) << 3;
        G2_ST(StW(s, base, tbl + k8, LdW(base, ent + 4u)));
        const u32 d2 = LdW(base, holder);
        const u32 tbl2 = LdW(base, me + 12u);
        const u32 w8 = LdW(base, LdW(base, d2 + 4u) + off + 8u);
        G2_ST(StW(s, base, tbl2 + k8 + 4u, w8));
        off += 12u;
        i += 1u;
      } while (i < LdB(base, LdW(base, holder)));
    }
  }
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}

// sub_8241CA70: Release2(this): vtable[15](this, 1, 0); when it does not fail and the word at this+76 is set, that object's vtable[8] is called; returns the last result.
namespace n_8241CA70 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241CA70)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  const u32 vt = LdW(base, u32(self));
  ctx.r5.s64 = 0; ctx.r4.s64 = 1;
  const u32 fn = LdW(base, vt + 60u);
  G2_VCALL(fn);
  if (ctx.r3.s32 >= 0) {
    const u32 o = LdW(base, u32(self) + 76u);
    if (o != 0) {
      const u32 vt2 = LdW(base, o);
      ctx.r3.u64 = o;
      const u32 fn2 = LdW(base, vt2 + 32u);
      G2_VCALL(fn2);
    }
  }
  G2_LEAVE();
  return true;
}
}

// sub_8241CAD8: GetFlags(this, out) under the spin lock: the object at this+76 gets vtable[9](obj, &record at r1+80); on success *out = byte(this+61) | byte(record).
// Returns the call's result.
namespace n_8241CAD8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241CAD8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, out = ctx.r4.u32;
  G2_ENTER(144);
  G2_ENTER_LOCK(dep, raised);
  (void)dep; (void)raised;
  ctx.r4.u64 = sp1 + 80u;
  const u32 o = LdW(base, self + 76u);
  ctx.r3.u64 = o;
  const u32 vt = LdW(base, o);
  const u32 fn = LdW(base, vt + 36u);
  G2_VCALL(fn);
  const u64 r29 = ctx.r3.u64;
  if (int32_t(r29) >= 0) {
    const u32 a = LdB(base, self + 61u), b = LdB(base, sp1 + 80u);
    G2_ST(StB(s, base, out, a | b));
  }
  G2_LEAVE_LOCK();
  ctx.r3.u64 = r29;
  G2_LEAVE();
  return true;
}
}

// sub_8241CCE8: GetFormat(this, out): the 32-byte record out is zeroed, sub_8241CA08(this, out) fills its first fields; out.w8 = this+64, out.w12 = engine+12, out.w16 = this+72,
// out.w20 = this+84, out.b24 = byte(this+57) (1 for 0), out.b25 = byte(this+58) (6 for 0), out.w28 = this+68. Returns the first call's r3.
namespace n_8241CCE8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241CCE8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, out = ctx.r4.u32;
  G2_ENTER(96);
  for (u32 k = 0; k < 8; k++) G2_ST(StW(s, base, out + 4u * k, 0u));
  G2_CALL(C::__imp__sub_8241CA08(ctx, base, s));
  const u32 w64 = LdW(base, self + 64u);
  G2_ST(StW(s, base, out + 8u, w64));
  const u32 engine = LdW(base, kEngine);
  const u32 e12 = LdW(base, engine + 12u);
  G2_ST(StW(s, base, out + 12u, e12));
  const u32 w72 = LdW(base, self + 72u);
  G2_ST(StW(s, base, out + 16u, w72));
  const u32 w84 = LdW(base, self + 84u);
  G2_ST(StW(s, base, out + 20u, w84));
  u32 b57 = LdB(base, self + 57u);
  if (b57 == 0) b57 = 1;
  G2_ST(StB(s, base, out + 24u, b57));
  u32 b58 = LdB(base, self + 58u);
  if (b58 == 0) b58 = 6;
  G2_ST(StB(s, base, out + 25u, b58));
  const u32 w68 = LdW(base, self + 68u);
  G2_ST(StW(s, base, out + 28u, w68));
  G2_LEAVE();
  return true;
}
}

// sub_8241DFE8: DrainList(this): sub_824135D8(this, 0, 1) returns the next list node's offset (0: none); while one is returned its node (this->8 + that) is unlinked from its circular
// list (when linked) and re-initialised to point to itself, and the call is repeated. Returns the last result (0).
namespace n_8241DFE8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241DFE8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  ctx.r5.s64 = 1; ctx.r4.s64 = 0;
  G2_CALL(C::__imp__sub_824135D8(ctx, base, s));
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
    G2_CALL(C::__imp__sub_824135D8(ctx, base, s));
  }
  G2_LEAVE();
  return true;
}
}

// sub_8241E0A8: InitPool(this, n, allocator): n = r4 & 0xFF; when it is not zero this+24 = allocator vtable[5](allocator, 100 * n), and each of the n blocks of 100 bytes gets
// word0 = its own address, word1 = word0, and its node (block + the offset word at this+20) is linked at the tail of the circular list headed at this+12.
namespace n_8241E0A8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241E0A8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const u32 n = ctx.r4.u32 & 0xFFu;
  const u64 alloc = ctx.r5.u64;
  G2_ENTER(112);
  if (n != 0) {
    const u32 vt = LdW(base, u32(alloc));
    ctx.r4.u64 = u64(n) * 100ull;
    ctx.r3.u64 = alloc;
    const u32 fn = LdW(base, vt + 20u);
    G2_VCALL(fn);
    G2_ST(StW(s, base, self + 24u, ctx.r3.u32));
    const u32 head = self + 12u;
    u32 off = 0, left = n;
    do {
      u32 blk = LdW(base, self + 24u) + off;
      left -= 1u;
      G2_ST(StW(s, base, blk, blk));
      blk = LdW(base, self + 24u) + off;
      G2_ST(StW(s, base, blk + 4u, LdW(base, blk)));
      const u32 offw = LdW(base, head + 8u);
      const u32 x = offw + off + LdW(base, self + 24u);
      off += 100u;
      G2_ST(StW(s, base, x, head));
      const u32 tail = LdW(base, head + 4u);
      G2_ST(StW(s, base, x + 4u, tail));
      G2_ST(StW(s, base, head + 4u, x));
      const u32 prev = LdW(base, x + 4u);
      G2_ST(StW(s, base, prev, x));
    } while (left != 0);
  }
  G2_LEAVE();
  return true;
}
}

// sub_8241DB08: Refresh(this, rec): a record at r1+80 (byte 0 = 0, byte 1 = byte(rec+1), word 4 = 48000) goes to sub_8242D2E8(this, record); when that does not fail
// sub_824148C0(word(this+32), this+52, 3) runs; returns the first result.
namespace n_8241DB08 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241DB08)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, rec = ctx.r4.u32;
  G2_ENTER(112);
  const u32 b1 = LdB(base, rec + 1u);
  ctx.r4.u64 = sp1 + 80u;
  G2_ST(StBs(s, base, sp1 + 81u, b1));
  G2_ST(StBs(s, base, sp1 + 80u, 0u));
  G2_ST(StWs(s, base, sp1 + 84u, 48000u));
  G2_CALL(C::__imp__sub_8242D2E8(ctx, base, s));
  const u64 r30 = ctx.r3.u64;
  if (int32_t(r30) >= 0) {
    ctx.r5.s64 = 3;
    ctx.r3.u64 = LdW(base, self + 32u);
    ctx.r4.u64 = self + 52u;
    G2_CALL(C::__imp__sub_824148C0(ctx, base, s));
  }
  ctx.r3.u64 = r30;
  G2_LEAVE();
  return true;
}
}

// sub_8241DCB8: Refresh2(this, src): the format record of sub_8241DA88(src) at r1+80 goes to sub_8242D3F0(this, record); when that does not fail
// sub_824148C0(word(this+32), 0, 3) runs; returns the first result.
namespace n_8241DCB8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241DCB8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(144);
  ctx.r3.u64 = ctx.r4.u64;
  ctx.r4.u64 = sp1 + 80u;
  G2_CALL(C::__imp__sub_8241DA88(ctx, base, s));
  ctx.r4.u64 = sp1 + 80u;
  ctx.r3.u64 = self;
  G2_CALL(C::sub_8242D3F0(ctx, base, s));
  const u64 r31 = ctx.r3.u64;
  if (int32_t(r31) >= 0) {
    ctx.r5.s64 = 3;
    ctx.r3.u64 = LdW(base, u32(self) + 32u);
    ctx.r4.s64 = 0;
    G2_CALL(C::__imp__sub_824148C0(ctx, base, s));
  }
  ctx.r3.u64 = r31;
  G2_LEAVE();
  return true;
}
}

// sub_82416F90: SetEffectParameter(this, kind, data): kind 0..12 copies a part of the parameter block `data` into this+4..: 0: 12 words to this+4; 1: word(data+0) to
// this+4; 2: word(data+4) to this+8; 3, 4, 5: floats data+8 / +12 / +16 to this+12 / +16 / +20; 6: word(data+20) to this+24; 7: float data+24 to this+28; 8: word(data+28) to
// this+32; 9..12: floats data+32 / +36 / +40 / +44 to this+36 / +40 / +44 / +48 (the jump table at 0x82416FC4 is the natural order). Then the default effect record at r1+80
// (sub_82414D20), sub_82416CC0(this->vtable word, this+4, record, f1 = float at (this + adjustment from the vtable) + 88) and sub_82415200(adjusted this, record).
namespace n_82416F90 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82416F90)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, kind = ctx.r4.u32, data = ctx.r5.u32;
  G2_ENTER(192);
  if (kind <= 12u) {
    switch (kind) {
      case 0: for (u32 k = 0; k < 12; k++) G2_ST(StW(s, base, self + 4u + 4u * k, LdW(base, data + 4u * k))); break;
      case 1: G2_ST(StW(s, base, self + 4u, LdW(base, data))); break;
      case 2: G2_ST(StW(s, base, self + 8u, LdW(base, data + 4u))); break;
      case 3: G2_ST(StW(s, base, self + 12u, QuietBits(LdW(base, data + 8u)))); break;
      case 4: G2_ST(StW(s, base, self + 16u, QuietBits(LdW(base, data + 12u)))); break;
      case 5: G2_ST(StW(s, base, self + 20u, QuietBits(LdW(base, data + 16u)))); break;
      case 6: G2_ST(StW(s, base, self + 24u, LdW(base, data + 20u))); break;
      case 7: G2_ST(StW(s, base, self + 28u, QuietBits(LdW(base, data + 24u)))); break;
      case 8: G2_ST(StW(s, base, self + 32u, LdW(base, data + 28u))); break;
      case 9: G2_ST(StW(s, base, self + 36u, QuietBits(LdW(base, data + 32u)))); break;
      case 10: G2_ST(StW(s, base, self + 40u, QuietBits(LdW(base, data + 36u)))); break;
      case 11: G2_ST(StW(s, base, self + 44u, QuietBits(LdW(base, data + 40u)))); break;
      default: G2_ST(StW(s, base, self + 48u, QuietBits(LdW(base, data + 44u)))); break;
    }
  }
  ctx.r3.u64 = sp1 + 80u;
  G2_CALL(C::__imp__sub_82414D20(ctx, base, s));
  const u32 vt = LdW(base, self);
  ctx.r3.u64 = vt;
  ctx.r5.u64 = sp1 + 80u;
  ctx.r4.u64 = u64(self) + 4u;
  const u32 adj = LdW(base, vt + 4u) + self;
  ctx.fpscr.disableFlushMode();
  ctx.f1.f64 = double(REX_LOAD_D_F32(adj, 88));
  G2_CALL(C::sub_82416CC0(ctx, base, s));
  const u32 vt2 = LdW(base, self);
  ctx.r4.u64 = sp1 + 80u;
  ctx.r3.u64 = u64(LdW(base, vt2 + 4u)) + self;
  G2_CALL(C::sub_82415200(ctx, base, s));
  G2_LEAVE();
  return true;
}
}

// sub_824170F8: constructor of the effect parameter block: when r4 is set the vtable word = 0x820F0978 and sub_82416098(this+52) runs; then the vtable-adjusted word
// (this + the displacement at vtable+4) = 0x820EF9D4, the defaults (floats from the image constants at 0x82000850, 0x8200084C, 0x82001090, 0x82001214, 0x82001288,
// 0x82001180, 0x82042BB0 and the word -10000) are stored into this+4..+48. Returns this (the result register is dead in the build).
namespace n_824170F8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_824170F8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 me = u32(self);
  const u32 flag = ctx.r4.u32;
  G2_ENTER(112);
  G2_ST(StWs(s, base, sp1 + 80u, 0u));
  if (flag != 0) {
    ctx.r3.s64 = int64_t(self) + 52;
    G2_ST(StW(s, base, me, 0x820F0978u));
    G2_CALL(C::__imp__sub_82416098(ctx, base, s));
  }
  REX_DEAD_DEF(r3, ctx.r3.u64 = self);
  const u32 vt = LdW(base, me);
  const u32 f13 = REX_RO_CFG_U32(0x82000850, 0x0u, LdW(base, 0x82000850u));
  const u32 f12 = REX_RO_CFG_U32(0x8200084C, 0x3F800000u, LdW(base, 0x8200084Cu));
  const u32 disp = LdW(base, vt + 4u);
  G2_ST(StW(s, base, disp + me, 0x820EF9D4u));
  G2_ST(StW(s, base, me + 12u, QuietBits(f13)));
  G2_ST(StW(s, base, me + 16u, QuietBits(f12)));
  G2_ST(StW(s, base, me + 4u, 0xFFFFD8F0u));
  G2_ST(StW(s, base, me + 8u, 0u));
  G2_ST(StW(s, base, me + 24u, 0xFFFFD8F0u));
  const u32 f11 = REX_RO_CFG_U32(0x82001090, 0x3F000000u, LdW(base, 0x82001090u));
  G2_ST(StW(s, base, me + 20u, QuietBits(f11)));
  G2_ST(StW(s, base, me + 32u, 0xFFFFD8F0u));
  const u32 f10 = REX_RO_CFG_U32(0x82001214, 0x3CA3D70Au, LdW(base, 0x82001214u));
  G2_ST(StW(s, base, me + 28u, QuietBits(f10)));
  const u32 f9 = REX_RO_CFG_U32(0x82001288, 0x3D23D70Au, LdW(base, 0x82001288u));
  G2_ST(StW(s, base, me + 36u, QuietBits(f9)));
  const u32 f0 = REX_RO_CFG_U32(0x82001180, 0x42C80000u, LdW(base, 0x82001180u));
  G2_ST(StW(s, base, me + 40u, QuietBits(f0)));
  G2_ST(StW(s, base, me + 44u, QuietBits(f0)));
  const u32 f8 = REX_RO_CFG_U32(0x82042BB0, 0x459C4000u, LdW(base, 0x82042BB0u));
  G2_ST(StW(s, base, me + 48u, QuietBits(f8)));
  G2_LEAVE();
  return true;
}
}

// sub_824182B8: destructor body of the stream object: the vtable words of this (0x820F0A68), this+4 (0x820F0A40) and this+16 (0x820F09F0) are set; when the voice array this+180
// exists bit 0 of the flags word this+200 is cleared and every voice's XMA context is released and cleared; the buffer at this+196 is freed (sub_82414D10, tag 0xA0820007)
// and cleared; sub_82413620(this+4) runs; returns its result.
namespace n_824182B8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_824182B8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G2_ENTER(128);
  const u32 voices = LdW(base, self + 180u);
  G2_ST(StW(s, base, self, 0x820F0A68u));
  G2_ST(StW(s, base, self + 4u, 0x820F0A40u));
  G2_ST(StW(s, base, self + 16u, 0x820F09F0u));
  if (voices != 0) {
    const u32 f = LdW(base, self + 200u);
    const u32 n = LdB(base, self + 52u);
    G2_ST(StW(s, base, self + 200u, f & 0xFFFFFFFEu));
    if (n != 0) {
      u32 i = 0;
      do {
        const u32 off = 112u * i;
        const u32 c = LdW(base, LdW(base, self + 180u) + off);
        ctx.r3.u64 = c;
        if (c != 0) {
          G2_CALL(C::__imp__XMAReleaseContext(ctx, base, s));
          G2_ST(StW(s, base, LdW(base, self + 180u) + off, 0u));
        }
        i = (i + 1u) & 0xFFu;
      } while (i < LdB(base, self + 52u));
    }
  }
  const u32 buf = LdW(base, self + 196u);
  ctx.r4.u64 = buf;
  if (buf != 0) {
    REX_DEAD_DEF(r3, ctx.r3.s64 = int64_t(0xFFFFFFFF82950000ll) - 25448);
    ctx.r5.u64 = 0xFFFFFFFFA0820007ull;
    G2_CALL(C::__imp__sub_82414D10(ctx, base, s));
    G2_ST(StW(s, base, self + 196u, 0u));
  }
  ctx.r3.u64 = u64(self) + 4u;
  G2_CALL(C::__imp__sub_82413620(ctx, base, s));
  G2_LEAVE();
  return true;
}
}

// sub_8241D470: constructor body of a voice object: sub_8242D2A8(this), vtable word = 0x820F0C18, the float at this+140 = the constant at 0x8200084C (1.0), and under the spin
// lock the object's node (this + the offset word at engine+48) is appended at the tail of the engine's circular list at engine+40. Returns this.
namespace n_8241D470 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241D470)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 me = u32(self);
  G2_ENTER(128);
  G2_CALL(C::__imp__sub_8242D2A8(ctx, base, s));
  const u32 f0 = REX_RO_CFG_U32(0x8200084C, 0x3F800000u, LdW(base, 0x8200084Cu));
  G2_ST(StW(s, base, me, 0x820F0C18u));
  G2_ST(StW(s, base, me + 140u, QuietBits(f0)));
  const u32 head = LdW(base, kEngine) + 40u;
  G2_ENTER_LOCK(dep, raised);
  (void)dep; (void)raised;
  const u32 node = LdW(base, head + 8u) + me;
  G2_ST(StW(s, base, node, head));
  const u32 tail = LdW(base, head + 4u);
  G2_ST(StW(s, base, node + 4u, tail));
  G2_ST(StW(s, base, head + 4u, node));
  const u32 prev = LdW(base, node + 4u);
  G2_ST(StW(s, base, prev, node));
  G2_LEAVE_LOCK();
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}

// sub_8241D7B8: Stop(this, flags, now): sub_8241D138(this, now) must return E_ABORT (0x80004004); then, when the object at this+76 exists, its vtable[11](obj, flags) must
// not fail; when bit 0 of the flags byte is clear its vtable[9](obj, &record at r1+80) must not fail either, and the record's bit 0 clear sets bit 0 of flags; finally
// sub_8242E558(this, flags, now) runs and its result is returned (any other ending returns the last result).
namespace n_8241D7B8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241D7B8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a5 = ctx.r5.u64;
  u64 flags = ctx.r4.u64;
  G2_ENTER(128);
  ctx.r4.u64 = a5;
  G2_CALL(C::sub_8241D138(ctx, base, s));
  if (int32_t(ctx.r3.u32) != int32_t(0x80004004)) { G2_LEAVE(); return true; }
  const u32 o = LdW(base, u32(self) + 76u);
  if (o == 0) { G2_LEAVE(); return true; }
  {
    const u32 vt = LdW(base, o);
    ctx.r4.u64 = flags;
    ctx.r3.u64 = o;
    const u32 fn = LdW(base, vt + 44u);
    G2_VCALL(fn);
  }
  if (ctx.r3.s32 < 0) { G2_LEAVE(); return true; }
  const u32 f8 = u32(flags) & 0xFFu;
  if ((f8 & 1u) == 0) {
    const u32 o2 = LdW(base, u32(self) + 76u);
    ctx.r3.u64 = o2;
    ctx.r4.u64 = sp1 + 80u;
    const u32 vt = LdW(base, o2);
    const u32 fn = LdW(base, vt + 36u);
    G2_VCALL(fn);
    if (ctx.r3.s32 < 0) { G2_LEAVE(); return true; }
    if ((LdB(base, sp1 + 80u) & 1u) == 0) flags = u64(f8) | 1u;
  }
  ctx.r5.u64 = a5;
  ctx.r4.u64 = flags;
  ctx.r3.u64 = self;
  G2_CALL(C::sub_8242E558(ctx, base, s));
  G2_LEAVE();
  return true;
}
}

// sub_8241D978: Close(this, flags, arg): bit 0 of flags: sub_8241D598(this, arg) and return its result. Otherwise sub_8241D138(this, arg) must return E_ABORT or succeed; then
// this->vtable[22](this), the object at this+76's vtable[10](obj) must not fail, and sub_8242E338(this) runs; returns the last result.
namespace n_8241D978 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241D978)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 flags = ctx.r4.u32;
  G2_ENTER(96);
  ctx.r4.u64 = ctx.r5.u64;
  if ((flags & 1u) != 0) {
    G2_CALL(C::__imp__sub_8241D598(ctx, base, s));
    G2_LEAVE();
    return true;
  }
  G2_CALL(C::sub_8241D138(ctx, base, s));
  if (!(int32_t(ctx.r3.u32) == int32_t(0x80004004) || ctx.r3.s32 >= 0)) { G2_LEAVE(); return true; }
  {
    const u32 vt = LdW(base, u32(self));
    ctx.r3.u64 = self;
    const u32 fn = LdW(base, vt + 88u);
    G2_VCALL(fn);
  }
  {
    const u32 o = LdW(base, u32(self) + 76u);
    ctx.r3.u64 = o;
    const u32 vt = LdW(base, o);
    const u32 fn = LdW(base, vt + 40u);
    G2_VCALL(fn);
  }
  if (ctx.r3.s32 >= 0) {
    ctx.r3.u64 = self;
    G2_CALL(C::__imp__sub_8242E338(ctx, base, s));
  }
  G2_LEAVE();
  return true;
}
}

// sub_8241D878: CreateVoice(this, arg, out): sub_8241CD88(this, &record at r1+80, out) fills a record whose word is the base of the new object's creation parameters (+148 when the
// call succeeded); sub_8242D1F8(0x60820006, params, &r1+156) returns the allocator in r1+156; vtable[5](allocator, 148) gives the block, sub_8241D470(block, allocator, 0) builds the object
// (none: E_OUTOFMEMORY), sub_8241D028(object, this) initialises it: on success *out = object, else its vtable[3] is called; the allocator's vtable[1] is called last. Returns the result.
namespace n_8241D878 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241D878)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 out = ctx.r5.u32;
  const u32 arg = ctx.r4.u32;
  G2_ENTER(128);
  G2_ST(StWs(s, base, sp1 + 156u, arg));
  ctx.r4.u64 = sp1 + 80u;
  G2_CALL(C::sub_8241CD88(ctx, base, s));
  u64 r31 = ctx.r3.u64;
  if (ctx.r3.s32 >= 0) {
    ctx.r4.u64 = u64(LdW(base, sp1 + 80u)) + 148u;
  } else {
    ctx.r4.u64 = LdW(base, sp1 + 80u);
  }
  if (ctx.r3.s32 >= 0) {
    ctx.r3.u64 = 0x60820006ull;
    ctx.r5.u64 = sp1 + 156u;
    G2_CALL(C::__imp__sub_8242D1F8(ctx, base, s));
    r31 = ctx.r3.u64;
    if (ctx.r3.s32 >= 0) {
      const u32 alloc = LdW(base, sp1 + 156u);
      ctx.r3.u64 = alloc;
      ctx.r4.s64 = 148;
      const u32 vt = LdW(base, alloc);
      const u32 fn = LdW(base, vt + 20u);
      G2_VCALL(fn);
      u32 obj = 0;
      if (ctx.r3.u32 != 0) {
        ctx.r5.s64 = 0;
        ctx.r4.u64 = LdW(base, sp1 + 156u);
        G2_CALL(C::sub_8241D470(ctx, base, s));
        obj = ctx.r3.u32;
      }
      if (obj == 0) {
        r31 = kEOutOfMemory;
      } else {
        ctx.r4.u64 = self;
        ctx.r3.u64 = ctx.r3.u32;
        G2_CALL(C::sub_8241D028(ctx, base, s));
        r31 = ctx.r3.u64;
        if (ctx.r3.s32 >= 0) {
          G2_ST(StW(s, base, out, obj));
        } else {
          const u32 vt2 = LdW(base, obj);
          ctx.r3.u64 = obj;
          const u32 fn2 = LdW(base, vt2 + 12u);
          G2_VCALL(fn2);
        }
      }
    }
  }
  {
    const u32 alloc = LdW(base, sp1 + 156u);
    ctx.r3.u64 = alloc;
    if (alloc != 0) {
      const u32 vt = LdW(base, alloc);
      const u32 fn = LdW(base, vt + 4u);
      G2_VCALL(fn);
    }
  }
  ctx.r3.u64 = r31;
  G2_LEAVE();
  return true;
}
}

// sub_8241D028: Init(this, src): the 14 words at src are copied to this+84, byte(this+144) = byte(src+56); the format record of sub_8241CCE8(src) (r1+80, 32 bytes) goes
// to sub_8242D3F0(this, record); a failure is returned. Otherwise a creation record of 76 bytes at r1+112 (zeroed, word(src+84) at +4, the 14 words of src at +8, the bytes src+59 / +60 /
// +61 at +64 / +65 / +66, the words src+76 / src+80 at +68 / +72) is passed to sub_8242DDA8(this, this+76, record, 255), whose result is returned.
namespace n_8241D028 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241D028)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, src64 = ctx.r4.u64;
  const u32 me = u32(self), src = u32(src64);
  G2_ENTER(224);
  for (u32 k = 0; k < 14; k++) G2_ST(StW(s, base, me + 84u + 4u * k, LdW(base, src + 4u * k)));
  const u32 b56 = LdB(base, src + 56u);
  ctx.r4.u64 = sp1 + 80u;
  ctx.r3.u64 = src64;
  G2_ST(StB(s, base, me + 144u, b56));
  G2_CALL(C::__imp__sub_8241CCE8(ctx, base, s));
  ctx.r4.u64 = sp1 + 80u;
  ctx.r3.u64 = self;
  G2_CALL(C::sub_8242D3F0(ctx, base, s));
  if (ctx.r3.s32 < 0) { G2_LEAVE(); return true; }
  for (u32 k = 0; k < 9; k++) G2_ST(StDs(s, base, sp1 + 112u + 8u * k, 0));
  G2_ST(StWs(s, base, sp1 + 184u, 0u));
  G2_ST(StBs(s, base, sp1 + 112u, 0u));
  const u32 w84 = LdW(base, src + 84u);
  G2_ST(StWs(s, base, sp1 + 116u, w84));
  for (u32 k = 0; k < 14; k++) G2_ST(StWs(s, base, sp1 + 120u + 4u * k, LdW(base, src + 4u * k)));
  const u32 b59 = LdB(base, src + 59u), b60 = LdB(base, src + 60u), b61 = LdB(base, src + 61u);
  const u32 w76 = LdW(base, src + 76u), w80 = LdW(base, src + 80u);
  G2_ST(StBs(s, base, sp1 + 176u, b59));
  G2_ST(StBs(s, base, sp1 + 177u, b60));
  G2_ST(StBs(s, base, sp1 + 178u, b61));
  G2_ST(StWs(s, base, sp1 + 180u, w76));
  G2_ST(StWs(s, base, sp1 + 184u, w80));
  ctx.r6.s64 = 255;
  ctx.r5.u64 = sp1 + 112u;
  ctx.r4.u64 = u64(me) + 76u;
  ctx.r3.u64 = self;
  G2_CALL(C::__imp__sub_8242DDA8(ctx, base, s));
  G2_LEAVE();
  return true;
}
}

// sub_8241CD88: SumSize(this, out): the engine's object e = word(engine+20); the format record of sub_8241CCE8(this) (r1+96) goes to sub_8242D338(record, r1+80); a failure returns 0.
// A creation record of 76 bytes at r1+128 (as in 8241D028) goes to e's vtable[5] (the body of sub_8241C348 inlined: e - 8, slot 5) with r5 = r1+84; when that does not fail
// *out = word(r1+80) + word(r1+84). Returns 0.
namespace n_8241CD88 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241CD88)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 me = u32(self), out = ctx.r4.u32;
  const u32 e = LdW(base, LdW(base, kEngine) + 20u);
  if (e == 0) [[unlikely]] return false;   // the original would read the vtable at address 0
  G2_ENTER(240);
  ctx.r4.u64 = sp1 + 96u;
  G2_CALL(C::__imp__sub_8241CCE8(ctx, base, s));
  ctx.r4.u64 = sp1 + 80u;
  ctx.r3.u64 = sp1 + 96u;
  G2_CALL(C::sub_8242D338(ctx, base, s));
  if (ctx.r3.s32 < 0) { ctx.r3.s64 = 0; G2_LEAVE(); return true; }
  for (u32 k = 0; k < 9; k++) G2_ST(StDs(s, base, sp1 + 128u + 8u * k, 0));
  G2_ST(StWs(s, base, sp1 + 200u, 0u));
  const u32 w84 = LdW(base, me + 84u);
  G2_ST(StBs(s, base, sp1 + 128u, 0u));
  G2_ST(StWs(s, base, sp1 + 132u, w84));
  for (u32 k = 0; k < 14; k++) G2_ST(StWs(s, base, sp1 + 136u + 4u * k, LdW(base, me + 4u * k)));
  const u32 b59 = LdB(base, me + 59u), b60 = LdB(base, me + 60u), b61 = LdB(base, me + 61u);
  const u32 w76 = LdW(base, me + 76u), w80 = LdW(base, me + 80u);
  ctx.r5.u64 = sp1 + 84u;
  ctx.r4.u64 = sp1 + 128u;
  G2_ST(StBs(s, base, sp1 + 192u, b59));
  G2_ST(StBs(s, base, sp1 + 193u, b60));
  G2_ST(StBs(s, base, sp1 + 194u, b61));
  G2_ST(StWs(s, base, sp1 + 196u, w76));
  G2_ST(StWs(s, base, sp1 + 200u, w80));
  ctx.r3.s64 = int64_t(e) - 8;
  {
    const u32 o = u32(ctx.r3.u64);
    const u32 vt = LdW(base, o);
    const u32 fn = LdW(base, vt + 20u);
    G2_VCALL(fn);
  }
  const bool ok = ctx.r3.s32 >= 0;
  ctx.r3.s64 = 0;
  if (ok) {
    const u32 a = LdW(base, sp1 + 80u), b = LdW(base, sp1 + 84u);
    G2_ST(StW(s, base, out, a + b));
  }
  G2_LEAVE();
  return true;
}
}

// Unlink a node from its circular doubly linked list (+0 next, +4 previous) when it is linked (next != node), leaving it pointing to itself.
template <class S>
[[gnu::always_inline]] inline bool UnlinkNode(u8* base, S& s, u32 node) {
  const u32 next = LdW(base, node);
  if (next != node) {
    const u32 prev0 = LdW(base, node + 4u);
    if (!StW(s, base, next + 4u, prev0)) return false;
    const u32 prev = LdW(base, node + 4u);
    const u32 next2 = LdW(base, node);
    if (!StW(s, base, prev, next2)) return false;
    if (!StW(s, base, node + 4u, node)) return false;
    if (!StW(s, base, node, node)) return false;
  }
  return true;
}

// sub_8241CE80: destructor body of the voice object: vtable word 0x820F0C18; the static vtable's slot 15 (the word at 0x820F0C54) is called as fn(this, 1, 0); when it does not fail
// the object at this+76 gets vtable[8](obj); under the spin lock the node (this + the offset word at engine+48) is unlinked; the object at this+76 is released (vtable[1]) and cleared;
// sub_8242D6B0(this) runs and its result is returned.
namespace n_8241CE80 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241CE80)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 me = u32(self);
  G2_ENTER(128);
  G2_ST(StW(s, base, me, 0x820F0C18u));
  {
    const u32 fn = LdW(base, 0x820F0C18u + 60u);
    ctx.r5.s64 = 0; ctx.r4.s64 = 1;
    G2_VCALL(fn);
  }
  if (ctx.r3.s32 >= 0) {
    const u32 o = LdW(base, me + 76u);
    if (o != 0) {
      ctx.r3.u64 = o;
      const u32 vt = LdW(base, o);
      const u32 fn = LdW(base, vt + 32u);
      G2_VCALL(fn);
    }
  }
  const u32 engine = LdW(base, kEngine);
  {
    G2_ENTER_LOCK(dep, raised);
    (void)dep; (void)raised;
    const u32 node = LdW(base, engine + 48u) + me;
    if (!UnlinkNode(base, s, node)) return true;
    G2_LEAVE_LOCK();
  }
  {
    const u32 o = LdW(base, me + 76u);
    ctx.r3.u64 = o;
    if (o != 0) {
      const u32 vt = LdW(base, o);
      const u32 fn = LdW(base, vt + 4u);
      G2_VCALL(fn);
      ctx.r3.s64 = 0;
      G2_ST(StW(s, base, me + 76u, 0u));
    }
  }
  ctx.r3.u64 = self;
  G2_CALL(C::__imp__sub_8242D6B0(ctx, base, s));
  G2_LEAVE();
  return true;
}
}

// sub_8241DB80: destructor body of the source object: vtable word 0x820F0C78; sub_8242E558(this, 1, 0); under the spin lock the node (this + the offset word at entry+8) of
// the entry 24 * byte(this+76) of the table at word(engine+64) is unlinked; sub_8242D6B0(this) and its result.
namespace n_8241DB80 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241DB80)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 me = u32(self);
  G2_ENTER(128);
  G2_ST(StW(s, base, me, 0x820F0C78u));
  ctx.r5.s64 = 0; ctx.r4.s64 = 1;
  G2_CALL(C::sub_8242E558(ctx, base, s));
  const u32 b = LdB(base, me + 76u);
  const u32 entry = ((b + (b << 1)) << 3) + LdW(base, LdW(base, kEngine) + 64u);
  {
    G2_ENTER_LOCK(dep, raised);
    (void)dep; (void)raised;
    const u32 node = LdW(base, entry + 8u) + me;
    if (!UnlinkNode(base, s, node)) return true;
    G2_LEAVE_LOCK();
  }
  ctx.r3.u64 = self;
  G2_CALL(C::__imp__sub_8242D6B0(ctx, base, s));
  G2_LEAVE();
  return true;
}
}

// sub_8241DD20: constructor body of the source object: sub_8242D2A8(this, a, 1), vtable word 0x820F0C78, byte(this+76) = byte(desc+10); under the spin lock the node of
// this (this + the offset word at entry+8) is appended at the tail of the circular list at the entry 24 * byte of the table word(engine+64). Returns this.
namespace n_8241DD20 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241DD20)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, desc64 = ctx.r4.u64, a5 = ctx.r5.u64;
  const u32 me = u32(self), desc = u32(desc64);
  G2_ENTER(128);
  ctx.r4.u64 = a5;
  ctx.r5.s64 = 1;
  G2_CALL(C::__imp__sub_8242D2A8(ctx, base, s));
  G2_ST(StW(s, base, me, 0x820F0C78u));
  const u32 b = LdB(base, desc + 10u);
  G2_ST(StB(s, base, me + 76u, b));
  const u32 entry = ((b + (b << 1)) << 3) + LdW(base, LdW(base, kEngine) + 64u);
  G2_ENTER_LOCK(dep, raised);
  (void)dep; (void)raised;
  const u32 node = LdW(base, entry + 8u) + me;
  G2_ST(StW(s, base, node, entry));
  const u32 tail = LdW(base, entry + 4u);
  G2_ST(StW(s, base, node + 4u, tail));
  G2_ST(StW(s, base, entry + 4u, node));
  const u32 prev = LdW(base, node + 4u);
  G2_ST(StW(s, base, prev, node));
  G2_LEAVE_LOCK();
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}

// sub_8241DE60: CreateSource(this, arg, out): the same sequence as 8241D878 with the format record of sub_8241DA88(this) (r1+96), sub_8242D338(record, r1+80) (+80 added to its
// word), the allocator from sub_8242D1F8(0x60820006, size, &r1+204), vtable[5](allocator, 80), sub_8241DD20(block, this, allocator) and sub_8241DCB8(object, this).
namespace n_8241DE60 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241DE60)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 out = ctx.r5.u32, arg = ctx.r4.u32;
  G2_ENTER(176);
  G2_ST(StWs(s, base, sp1 + 204u, arg));
  ctx.r4.u64 = sp1 + 96u;
  G2_CALL(C::__imp__sub_8241DA88(ctx, base, s));
  ctx.r4.u64 = sp1 + 80u;
  ctx.r3.u64 = sp1 + 96u;
  G2_CALL(C::sub_8242D338(ctx, base, s));
  u64 r30 = ctx.r3.u64;
  if (ctx.r3.s32 >= 0) {
    const u32 w = LdW(base, sp1 + 80u);
    G2_ST(StWs(s, base, sp1 + 80u, w + 80u));
  }
  if (int32_t(r30) >= 0) {
    ctx.r3.u64 = 0x60820006ull;
    ctx.r4.u64 = LdW(base, sp1 + 80u);
    ctx.r5.u64 = sp1 + 204u;
    G2_CALL(C::__imp__sub_8242D1F8(ctx, base, s));
    r30 = ctx.r3.u64;
    if (ctx.r3.s32 >= 0) {
      const u32 alloc = LdW(base, sp1 + 204u);
      ctx.r3.u64 = alloc;
      ctx.r4.s64 = 80;
      const u32 vt = LdW(base, alloc);
      const u32 fn = LdW(base, vt + 20u);
      G2_VCALL(fn);
      u32 obj = 0;
      if (ctx.r3.u32 != 0) {
        ctx.r4.u64 = self;
        ctx.r5.u64 = LdW(base, sp1 + 204u);
        G2_CALL(C::__imp__sub_8241DD20(ctx, base, s));
        obj = ctx.r3.u32;
      }
      if (obj == 0) {
        r30 = kEOutOfMemory;
      } else {
        ctx.r4.u64 = self;
        ctx.r3.u64 = obj;
        G2_CALL(C::__imp__sub_8241DCB8(ctx, base, s));
        r30 = ctx.r3.u64;
        if (ctx.r3.s32 >= 0) {
          G2_ST(StW(s, base, out, obj));
        } else {
          const u32 vt2 = LdW(base, obj);
          ctx.r3.u64 = obj;
          const u32 fn2 = LdW(base, vt2 + 12u);
          G2_VCALL(fn2);
        }
      }
    }
  }
  {
    const u32 alloc = LdW(base, sp1 + 204u);
    ctx.r3.u64 = alloc;
    if (alloc != 0) {
      const u32 vt = LdW(base, alloc);
      const u32 fn = LdW(base, vt + 4u);
      G2_VCALL(fn);
    }
  }
  ctx.r3.u64 = r30;
  G2_LEAVE();
  return true;
}
}

// sub_8241B3E8: RunCallbacks(this, sel): the eight (function, argument) pairs at this + 92 + 64 * (sel & 0xFF): for each, under the spin lock the slot's address is published
// at this+220, then (the lock left again) a non-null function is called as fn(argument); at the end this+220 = 0 under the lock.
namespace n_8241B3E8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241B3E8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G2_ENTER(144);
  u32 slot = self + ((ctx.r4.u32 & 0xFFu) << 6) + 92u;
  for (u32 left = 8; left != 0; left--) {
    G2_ENTER_LOCK(dep, raised);
    (void)dep; (void)raised;
    G2_ST(StW(s, base, self + 220u, slot));
    const u32 fn0 = LdW(base, slot);
    G2_LEAVE_LOCK();
    if (fn0 != 0) {
      ctx.r3.u64 = LdW(base, slot + 4u);
      const u32 fn = LdW(base, slot);
      G2_VCALL(fn);
    }
    slot += 8u;
  }
  {
    G2_ENTER_LOCK(dep, raised);
    (void)dep; (void)raised;
    G2_ST(StW(s, base, self + 220u, 0u));
    G2_LEAVE_LOCK();
  }
  G2_LEAVE();
  return true;
}
}

// sub_82417B40: Queue(this, desc, flag): under the spin lock the first free element (the list at this+16, element = node - the offset word at +24) is taken (none: E_OUTOFMEMORY),
// unlinked and appended to the list at this+4; the 22 words of desc are copied to element+8; the counts at element+12 / +20 / +24 are divided by the halfword this+88 (a
// zero divisor traps in the original: declined up front; a zero quotient at +24 becomes (+12) - (+20)); this->vtable[17](this, 24, flag & 1 ? 8 : 0); when the free list is then
// empty vtable[17](this, 32, 0). Returns 0.
namespace n_82417B40 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82417B40)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, desc = ctx.r4.u32, flag = ctx.r5.u32;
  if (LdH(base, self + 88u) == 0) [[unlikely]] return false;   // twllei: a trap in the original
  G2_ENTER(144);
  G2_ENTER_LOCK(dep, raised);
  const u32 used = self + 4u, freeh = self + 16u;
  const u32 nx = LdW(base, freeh);
  u32 elem = 0;
  if (nx != freeh) elem = nx - LdW(base, freeh + 8u);
  if (nx == freeh || elem == 0) {
    if (!LockLeaveWith<C>(ctx, base, s, dep) || s.Stopped()) return true;
    ctx.r3.u64 = kEOutOfMemory;
    G2_LEAVE();
    return true;
  }
  const u32 node = LdW(base, freeh + 8u) + elem;
  if (!UnlinkNode(base, s, node)) return true;
  const u32 node2 = LdW(base, used + 8u) + elem;
  G2_ST(StW(s, base, node2, used));
  G2_ST(StW(s, base, node2 + 4u, LdW(base, used + 4u)));
  G2_ST(StW(s, base, used + 4u, node2));
  G2_ST(StW(s, base, LdW(base, node2 + 4u), node2));
  for (u32 k = 0; k < 22; k++) G2_ST(StW(s, base, elem + 8u + 4u * k, LdW(base, desc + 4u * k)));
  {
    const u32 d = LdH(base, self + 88u);
    const u32 a12 = LdW(base, elem + 12u), a20 = LdW(base, elem + 20u);
    const u32 a24 = LdW(base, elem + 24u);
    const u32 q12 = a12 / d;
    G2_ST(StW(s, base, elem + 12u, q12));
    const u32 q20 = a20 / LdH(base, self + 88u);
    G2_ST(StW(s, base, elem + 20u, q20));
    const u32 q24 = a24 / LdH(base, self + 88u);
    G2_ST(StW(s, base, elem + 24u, q24));
    if (q24 == 0) G2_ST(StW(s, base, elem + 24u, q12 - q20));
  }
  {
    const u32 vt = LdW(base, self);
    ctx.r5.u64 = (flag & 1u) != 0 ? 8u : 0u;
    ctx.r4.s64 = 24;
    ctx.r3.u64 = self;
    const u32 fn = LdW(base, vt + 68u);
    G2_VCALL(fn);
  }
  {
    const u32 nx2 = LdW(base, freeh);
    bool empty = nx2 == freeh;
    if (!empty) empty = (nx2 - LdW(base, freeh + 8u)) == 0;
    if (empty) {
      const u32 vt = LdW(base, self);
      ctx.r5.s64 = 0; ctx.r4.s64 = 32; ctx.r3.u64 = self;
      const u32 fn = LdW(base, vt + 68u);
      G2_VCALL(fn);
    }
  }
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// sub_82417DB0: Release(this, elem) under the spin lock: elem == 0 means the first element of the list at this+4 (none: 0 is returned); the element's node is unlinked from that
// list and appended to the free list at this+16; the 12 words at this+100 are cleared, byte(elem+96) = 0, this->vtable[17](this, 32, 32); returns the element.
namespace n_82417DB0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82417DB0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  u32 elem = ctx.r4.u32;
  G2_ENTER(128);
  G2_ENTER_LOCK(dep, raised);
  (void)dep; (void)raised;
  const u32 used = self + 4u, freeh = self + 16u;
  if (elem == 0) {
    const u32 nx = LdW(base, used);
    if (nx != used) elem = nx - LdW(base, used + 8u);
    if (elem == 0) {
      G2_LEAVE_LOCK();
      ctx.r3.s64 = 0;
      G2_LEAVE();
      return true;
    }
  }
  const u32 node = LdW(base, used + 8u) + elem;
  if (!UnlinkNode(base, s, node)) return true;
  const u32 node2 = LdW(base, freeh + 8u) + elem;
  G2_ST(StW(s, base, node2, freeh));
  G2_ST(StW(s, base, node2 + 4u, LdW(base, freeh + 4u)));
  G2_ST(StW(s, base, freeh + 4u, node2));
  G2_ST(StW(s, base, LdW(base, node2 + 4u), node2));
  for (u32 k = 0; k < 12; k++) G2_ST(StW(s, base, self + 100u + 4u * k, 0u));
  G2_ST(StB(s, base, elem + 96u, 0u));
  {
    const u32 vt = LdW(base, self);
    ctx.r5.s64 = 32; ctx.r4.s64 = 32; ctx.r3.u64 = self;
    const u32 fn = LdW(base, vt + 68u);
    G2_VCALL(fn);
  }
  G2_LEAVE_LOCK();
  ctx.r3.u64 = elem;
  G2_LEAVE();
  return true;
}
}

// sub_82419308: Start(this): when bit 1 of the byte this+192 is set bit 0 of the flags word this+200 is cleared and the XMA contexts of the voices (112-byte records at this->180,
// count byte this+52) are created (XMACreateContext(&slot)) until one fails (its result is returned). Then, under the spin lock, the sub-object this+16 is asked
// vtable[17](sub, 3, 3) when bit 0 of its byte (sub+152) is clear, else vtable[17](sub, 6, 2) when bit 2 is set. Returns 0.
namespace n_82419308 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82419308)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G2_ENTER(128);
  if ((LdB(base, self + 192u) & 2u) != 0) {
    const u32 w = LdW(base, self + 200u);
    ctx.r3.s64 = 0;
    G2_ST(StW(s, base, self + 200u, w & 0xFFFFFFFEu));
    u32 i = 0;
    for (;;) {
      const u32 idx = i & 0xFFu;
      if (idx >= LdB(base, self + 52u)) break;
      ctx.r3.u64 = u64(112u * idx) + u64(LdW(base, self + 180u));
      G2_CALL(C::__imp__XMACreateContext(ctx, base, s));
      i = (idx + 1u) & 0xFFu;
      if (!(ctx.r3.s32 >= 0)) break;
    }
    if (ctx.r3.s32 < 0) { G2_LEAVE(); return true; }
  }
  const u32 sub = self + 16u;
  G2_ENTER_LOCK(dep, raised);
  (void)dep; (void)raised;
  const u32 f = LdB(base, sub + 152u);
  if ((f & 1u) == 0) {
    const u32 vt = LdW(base, sub);
    ctx.r5.s64 = 3; ctx.r4.s64 = 3; ctx.r3.u64 = sub;
    const u32 fn = LdW(base, vt + 68u);
    G2_VCALL(fn);
  } else if ((f & 4u) != 0) {
    const u32 vt = LdW(base, sub);
    ctx.r5.s64 = 2; ctx.r4.s64 = 6; ctx.r3.u64 = sub;
    const u32 fn = LdW(base, vt + 68u);
    G2_VCALL(fn);
  }
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// sub_82419468: Command(this, flags): with bit 0 of flags set and bit 1 of the byte this+192 set, bit 0 of the flags word this+200 is cleared and every voice's XMA context
// (112-byte records at this->180, count byte this+52) is released and cleared. Then, under the spin lock, the sub-object this+16 (byte sub+152 = f): f bit 0 set and
// (flags bit 0 or f & 0x12): vtable[17](sub, 87, 0); f bit 0 set, bit 2 clear: vtable[17](sub, 4, 4) and the halfword at 0x820F0998 copied to sub+154. Returns 0.
namespace n_82419468 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82419468)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const u32 fl = ctx.r4.u32 & 1u;
  G2_ENTER(144);
  if (fl != 0 && (LdB(base, self + 192u) & 2u) != 0) {
    const u32 w = LdW(base, self + 200u);
    const u32 n = LdB(base, self + 52u);
    G2_ST(StW(s, base, self + 200u, w & 0xFFFFFFFEu));
    if (n != 0) {
      u32 i = 0;
      do {
        const u32 off = 112u * i;
        const u32 c = LdW(base, LdW(base, self + 180u) + off);
        ctx.r3.u64 = c;
        if (c != 0) {
          G2_CALL(C::__imp__XMAReleaseContext(ctx, base, s));
          G2_ST(StW(s, base, LdW(base, self + 180u) + off, 0u));
        }
        i = (i + 1u) & 0xFFu;
      } while (i < LdB(base, self + 52u));
    }
  }
  const u32 sub = self + 16u;
  u32 depth = 0; u64 raised = 0;
  if (!LockEnter<C>(ctx, base, s, depth, raised) || s.Stopped()) return true;
  const u32 f = LdB(base, sub + 152u);
  if ((f & 1u) != 0) {
    if (fl != 0 || (f & 18u) != 0) {
      const u32 vt = LdW(base, sub);
      ctx.r5.s64 = 0; ctx.r4.s64 = 87; ctx.r3.u64 = sub;
      const u32 fn = LdW(base, vt + 68u);
      G2_VCALL(fn);
      depth = LdW(base, kLock + 4u);
    } else if ((f & 4u) == 0) {
      const u32 vt = LdW(base, sub);
      ctx.r5.s64 = 4; ctx.r4.s64 = 4; ctx.r3.u64 = sub;
      const u32 fn = LdW(base, vt + 68u);
      G2_VCALL(fn);
      const u32 h = LdH(base, 0x820F0998u);
      G2_ST(StH(s, base, sub + 154u, h));
      depth = LdW(base, kLock + 4u);
    }
  }
  if (!LockLeaveWith<C>(ctx, base, s, depth) || s.Stopped()) return true;
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// sub_82419620: constructor of the stream object (this, desc, allocator): sub_824133D0(this+4); the vtable words this = 0x820F0A68, this+4 = 0x820F0A40, this+16 = 0x820F09F0,
// this+184 = 2, byte(this+192) = byte(desc+66); sub_824131C0(this+4, desc, allocator); then the voice records (112 bytes each, count byte this+52, at most 0x2492492) are allocated
// with the allocator's vtable[5] and cleared (80 bytes each); this+180 = the block (or 0), this+188 = byte(desc+65) (1 for 0). Returns this.
namespace n_82419620 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_82419620)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, desc = ctx.r4.u64, alloc = ctx.r5.u64;
  const u32 me = u32(self);
  G2_ENTER(128);
  ctx.r3.s64 = int64_t(self) + 4;
  G2_CALL(C::__imp__sub_824133D0(ctx, base, s));
  G2_ST(StW(s, base, me, 0x820F0A68u));
  G2_ST(StW(s, base, me + 4u, 0x820F0A40u));
  G2_ST(StW(s, base, me + 16u, 0x820F09F0u));
  G2_ST(StW(s, base, me + 184u, 2u));
  const u32 b66 = LdB(base, u32(desc) + 66u);
  G2_ST(StB(s, base, me + 192u, b66));
  ctx.r5.u64 = alloc;
  ctx.r4.u64 = desc;
  ctx.r3.s64 = int64_t(self) + 4;
  G2_CALL(C::__imp__sub_824131C0(ctx, base, s));
  const u32 n = LdB(base, me + 52u);
  ctx.r5.u64 = 0x02492492ull;
  ctx.r4.u64 = u64(n) * 112ull;
  if (!(n <= 0x02492492u)) ctx.r4.s64 = -1;
  ctx.r3.u64 = alloc;
  const u32 vt = LdW(base, u32(alloc));
  const u32 fn = LdW(base, vt + 20u);
  G2_VCALL(fn);
  u32 blk = 0;
  if (ctx.r3.u32 != 0) {
    blk = ctx.r3.u32;
    int32_t left = int32_t(n) - 1;
    if (left >= 0) {
      u32 rec = blk + 4u;
      do {
        for (u32 k = 0; k < 19; k++) G2_ST(StW(s, base, rec + 4u * k, 0u));
        left -= 1;
        G2_ST(StW(s, base, rec + 76u, 0u));
        rec += 112u;
      } while (left >= 0);
    }
  }
  G2_ST(StW(s, base, me + 180u, blk));
  u32 b65 = LdB(base, u32(desc) + 65u);
  if (b65 == 0) b65 = 1;
  G2_ST(StW(s, base, me + 188u, b65));
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}

// sub_8241A6D0: SetRate(this, f1) under the spin lock (the single-voice form of 82418650): the float f1 (a single) at this+112; the voice record V = this+180: byte(V+13) =
// byte(this+52), byte(V+12) = byte(this+48); 2.0 (the double at 0x8200C0A0) and f1 go to sub_8247A498 (a power function, f1 = result); the word at V+80 gets bit 0 set and
// the word at V+16 = trunc(double(word(this+56)) * result) (stfiwx: the low 32 bits). Returns 0.
namespace n_8241A6D0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A6D0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const double arg = ctx.f1.f64;
  G2_ENTER(144);
  G2_ENTER_LOCK(dep, raised);
  (void)dep; (void)raised;
  ctx.f2.f64 = arg;
  const u32 V = self + 180u;
  ctx.fpscr.disableFlushMode();
  { const float fl = float(arg); u32 w; std::memcpy(&w, &fl, 4); G2_ST(StW(s, base, self + 112u, w)); }
  const u32 b52 = LdB(base, self + 52u), b48 = LdB(base, self + 48u);
  { const u64 two = REX_RO_U64(0x8200C0A0, 0x4000000000000000ull); std::memcpy(&ctx.f1.u64, &two, 8); }
  const u32 w56 = LdW(base, self + 56u);
  G2_ST(StB(s, base, V + 13u, b52));
  G2_ST(StB(s, base, V + 12u, b48));
  G2_CALL(C::sub_8247A498(ctx, base, s));
  const u32 w80 = LdW(base, V + 80u);
  G2_ST(StW(s, base, V + 80u, w80 | 1u));
  ctx.fpscr.disableFlushMode();
  const double prod = double(int64_t(w56)) * ctx.f1.f64;
  const int64_t t = rex::ppc::fctidz(prod);
  G2_ST(StW(s, base, V + 16u, u32(t)));
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// sub_8241A830: Update(this) under the spin lock: the sub-object this+16 is asked vtable[17](sub, 3, 3) when bit 0 of its byte (sub+152) is clear, else vtable[17](sub, 6, 2)
// when bit 2 is set. Returns 0.
namespace n_8241A830 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A830)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 sub = ctx.r3.u32 + 16u;
  G2_ENTER(128);
  G2_ENTER_LOCK(dep, raised);
  (void)dep; (void)raised;
  const u32 f = LdB(base, sub + 152u);
  if ((f & 1u) == 0) {
    const u32 vt = LdW(base, sub);
    ctx.r5.s64 = 3; ctx.r4.s64 = 3; ctx.r3.u64 = sub;
    const u32 fn = LdW(base, vt + 68u);
    G2_VCALL(fn);
  } else if ((f & 4u) != 0) {
    const u32 vt = LdW(base, sub);
    ctx.r5.s64 = 2; ctx.r4.s64 = 6; ctx.r3.u64 = sub;
    const u32 fn = LdW(base, vt + 68u);
    G2_VCALL(fn);
  }
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// sub_8241A930: Command(this, flags) under the spin lock, the single-voice form of 82419468's second half: the sub-object this+16 (byte sub+152 = f): f bit 0 set and (flags bit 0
// or f & 0x12): vtable[17](sub, 87, 0); f bit 0 set, bit 2 clear: vtable[17](sub, 4, 4) and the halfword at 0x820F0998 copied to sub+154. Returns 0.
namespace n_8241A930 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241A930)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 sub = ctx.r3.u32 + 16u;
  const u32 fl = ctx.r4.u32 & 1u;
  G2_ENTER(128);
  u32 depth = 0; u64 raised = 0;
  if (!LockEnter<C>(ctx, base, s, depth, raised) || s.Stopped()) return true;
  const u32 f = LdB(base, sub + 152u);
  if ((f & 1u) != 0) {
    if (fl != 0 || (f & 18u) != 0) {
      const u32 vt = LdW(base, sub);
      ctx.r5.s64 = 0; ctx.r4.s64 = 87; ctx.r3.u64 = sub;
      const u32 fn = LdW(base, vt + 68u);
      G2_VCALL(fn);
      depth = LdW(base, kLock + 4u);
    } else if ((f & 4u) == 0) {
      const u32 vt = LdW(base, sub);
      ctx.r5.s64 = 4; ctx.r4.s64 = 4; ctx.r3.u64 = sub;
      const u32 fn = LdW(base, vt + 68u);
      G2_VCALL(fn);
      const u32 h = LdH(base, 0x820F0998u);
      G2_ST(StH(s, base, sub + 154u, h));
      depth = LdW(base, kLock + 4u);
    }
  }
  if (!LockLeaveWith<C>(ctx, base, s, depth) || s.Stopped()) return true;
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// sub_8241AB78: constructor of the single-voice stream object (this, desc, allocator): sub_824133D0(this+4); the vtable words this = 0x820F0B50, this+4 = 0x820F0B28, this+16 = 0x820F0AD8;
// the 19 words at this+180 and the word at this+256 cleared; sub_824131C0(this+4, desc, allocator); this+264 = byte(desc+66); the voice record V = this+180: byte(V+13) = byte(this+52),
// byte(V+12) = byte(this+48); sub_8247A498(2.0, float at this+112); word(V+16) = trunc(double(word(this+56)) * result); word(V+80) |= 1 then |= 2, word(V+32) = 48000,
// halfword(this+106) = 1, halfword(this+104) = table[byte(V+12)] * byte(V+13) (words at 0x820F0BB8). Returns this.
namespace n_8241AB78 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241AB78)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, desc = ctx.r4.u64, alloc = ctx.r5.u64;
  const u32 me = u32(self);
  G2_ENTER(144);
  ctx.r3.s64 = int64_t(self) + 4;
  G2_CALL(C::__imp__sub_824133D0(ctx, base, s));
  const u32 V = me + 180u;
  G2_ST(StW(s, base, me, 0x820F0B50u));
  G2_ST(StW(s, base, me + 4u, 0x820F0B28u));
  G2_ST(StW(s, base, me + 16u, 0x820F0AD8u));
  for (u32 k = 0; k < 19; k++) G2_ST(StW(s, base, V + 4u * k, 0u));
  G2_ST(StW(s, base, V + 76u, 0u));
  ctx.r5.u64 = alloc;
  ctx.r4.u64 = desc;
  ctx.r3.s64 = int64_t(self) + 4;
  G2_CALL(C::__imp__sub_824131C0(ctx, base, s));
  const u32 b66 = LdB(base, u32(desc) + 66u), b52 = LdB(base, me + 52u), b48 = LdB(base, me + 48u);
  ctx.fpscr.disableFlushMode();
  ctx.f2.f64 = double(REX_LOAD_D_F32(me, 112));
  const u32 w56 = LdW(base, me + 56u);
  G2_ST(StW(s, base, me + 264u, b66));
  { const u64 two = REX_RO_U64(0x8200C0A0, 0x4000000000000000ull); std::memcpy(&ctx.f1.u64, &two, 8); }
  G2_ST(StB(s, base, V + 13u, b52));
  G2_ST(StB(s, base, V + 12u, b48));
  G2_CALL(C::sub_8247A498(ctx, base, s));
  const u32 w80 = LdW(base, V + 80u);
  G2_ST(StW(s, base, V + 80u, w80 | 1u));
  ctx.fpscr.disableFlushMode();
  const double prod = double(int64_t(w56)) * ctx.f1.f64;
  const int64_t t = rex::ppc::fctidz(prod);
  G2_ST(StW(s, base, V + 16u, u32(t)));
  const u32 w80b = LdW(base, V + 80u);
  G2_ST(StW(s, base, V + 32u, 48000u));
  G2_ST(StW(s, base, V + 80u, w80b | 2u));
  const u32 c12 = LdB(base, V + 12u), c13 = LdB(base, V + 13u);
  const u32 e = LdW(base, 0x820F0BB8u + (c12 << 2));
  G2_ST(StH(s, base, me + 106u, 1u));
  G2_ST(StH(s, base, me + 104u, u32(int64_t(int32_t(e)) * int64_t(c13))));
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}

// sub_8241C248: CreateEngine(this, arg, out): the same sequence as 8241D878 with sub_8241B640(this, &r1+80) (size record), sub_8242D1F8(0x60820005, size + 228, &r1+156) (the
// allocator), vtable[5](allocator, 228), the engine constructor sub_8241C160(block, allocator) (none: E_OUTOFMEMORY), sub_8241BF80(object, this); *out = object on success,
// else its vtable[3]; the allocator's vtable[1] is called last. Returns the result.
namespace n_8241C248 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241C248)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 out = ctx.r5.u32;
  const u32 arg = ctx.r4.u32;
  G2_ENTER(128);
  G2_ST(StWs(s, base, sp1 + 156u, arg));
  ctx.r4.u64 = sp1 + 80u;
  G2_CALL(C::__imp__sub_8241B640(ctx, base, s));
  u64 r31 = ctx.r3.u64;
  const bool ok1 = ctx.r3.s32 >= 0;
  ctx.r4.u64 = ok1 ? u64(LdW(base, sp1 + 80u)) + 228u : u64(LdW(base, sp1 + 80u));
  if (ok1) {
    ctx.r3.u64 = 0x60820005ull;
    ctx.r5.u64 = sp1 + 156u;
    G2_CALL(C::__imp__sub_8242D1F8(ctx, base, s));
    r31 = ctx.r3.u64;
    if (ctx.r3.s32 >= 0) {
      const u32 alloc = LdW(base, sp1 + 156u);
      ctx.r3.u64 = alloc;
      ctx.r4.s64 = 228;
      const u32 vt = LdW(base, alloc);
      const u32 fn = LdW(base, vt + 20u);
      G2_VCALL(fn);
      u32 obj = 0;
      if (ctx.r3.u32 != 0) {
        ctx.r4.u64 = LdW(base, sp1 + 156u);
        G2_CALL(C::__imp__sub_8241C160(ctx, base, s));
        obj = ctx.r3.u32;
      }
      if (obj == 0) {
        r31 = kEOutOfMemory;
      } else {
        ctx.r4.u64 = self;
        ctx.r3.u64 = obj;
        G2_CALL(C::__imp__sub_8241BF80(ctx, base, s));
        r31 = ctx.r3.u64;
        if (ctx.r3.s32 >= 0) {
          G2_ST(StW(s, base, out, obj));
        } else {
          const u32 vt2 = LdW(base, obj);
          ctx.r3.u64 = obj;
          const u32 fn2 = LdW(base, vt2 + 12u);
          G2_VCALL(fn2);
        }
      }
    }
  }
  {
    const u32 alloc = LdW(base, sp1 + 156u);
    ctx.r3.u64 = alloc;
    if (alloc != 0) {
      const u32 vt = LdW(base, alloc);
      const u32 fn = LdW(base, vt + 4u);
      G2_VCALL(fn);
    }
  }
  ctx.r3.u64 = r31;
  G2_LEAVE();
  return true;
}
}

// sub_8241C4E0: AddEntries(this, desc): a table of up to 128 entries of 8 bytes (this+20 = the table, this+16 = its size; an entry is free when both of its words are zero) gets the
// n = byte(desc+0) entries of 12 bytes at desc->4 (+4 and +8 are the two words; the id byte at +0 is set to 128 + the entry's index): first the free slots of the table are used (scanning on from
// the last one); the entries without a free slot enlarge the table (size + rest at most 128, else E_OUTOFMEMORY): a new block (sub_82414D00(0x82949C98, 8 * size, 0x60820004);
// none: E_OUTOFMEMORY), the old table copied to it (sub_824788D0) and freed (sub_82414D10), the rest appended. Returns 0.
namespace n_8241C4E0 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241C4E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, desc = ctx.r4.u32;
  G2_ENTER(144);
  u32 assigned = 0;
  u32 cur = 0;
  if (LdB(base, desc) != 0) {
    u32 off = 0;
    do {
      cur = cur == 0 ? LdW(base, self + 20u) : cur + 8u;
      const u32 P = LdW(base, self + 20u);
      u32 bound = P + (LdW(base, self + 16u) << 3);
      if (cur >= bound) {
        cur = 0;
      } else {
        for (;;) {
          if (LdW(base, cur + 4u) == 0 && LdW(base, cur) == 0) break;
          cur += 8u;
          bound = LdW(base, self + 20u) + (LdW(base, self + 16u) << 3);
          if (!(cur < bound)) { cur = 0; break; }
        }
      }
      if (cur == 0) break;
      const u32 ent = LdW(base, desc + 4u) + off;
      const u32 id = u32(int32_t(cur - P) >> 3) + 128u;
      assigned += 1u;
      off += 12u;
      const u32 w4 = LdW(base, ent + 4u);
      G2_ST(StB(s, base, ent, id));
      G2_ST(StW(s, base, cur, w4));
      const u32 w8 = LdW(base, ent + 8u);
      G2_ST(StW(s, base, cur + 4u, w8));
    } while (assigned < LdB(base, desc));
  }
  const u32 rest = LdB(base, desc) - assigned;
  if (rest == 0) { ctx.r3.s64 = 0; G2_LEAVE(); return true; }
  u32 total = LdW(base, self + 16u) + rest;
  if (total > 128u) { ctx.r3.u64 = kEOutOfMemory; G2_LEAVE(); return true; }
  constexpr u64 kPool = 0xFFFFFFFF82949C98ull;
  ctx.r5.u64 = 0x60820004ull;
  ctx.r4.u64 = u64(total << 3);
  ctx.r3.u64 = kPool;
  G2_CALL(C::__imp__sub_82414D00(ctx, base, s));
  const u32 nt = ctx.r3.u32;
  if (nt == 0) { ctx.r3.u64 = kEOutOfMemory; G2_LEAVE(); return true; }
  const u32 oldCount = LdW(base, self + 16u);
  if (oldCount != 0) {
    ctx.r5.u64 = u64(oldCount << 3);
    ctx.r4.u64 = LdW(base, self + 20u);
    ctx.r3.u64 = ctx.r3.u32;
    G2_CALL(C::sub_824788D0(ctx, base, s));
    const u32 op = LdW(base, self + 20u);
    ctx.r4.u64 = op;
    if (op != 0) {
      ctx.r5.u64 = 0x60820004ull;
      REX_DEAD_DEF(r3, ctx.r3.u64 = kPool);
      G2_CALL(C::__imp__sub_82414D10(ctx, base, s));
      G2_ST(StW(s, base, self + 20u, 0u));
    }
  }
  {
    const u32 cnt = LdW(base, self + 16u);
    G2_ST(StW(s, base, self + 20u, nt));
    G2_ST(StW(s, base, self + 16u, cnt + rest));
    u32 k = 0, off = assigned * 12u;
    do {
      const u32 c2 = LdW(base, self + 16u), p2 = LdW(base, self + 20u);
      const u32 ent = LdW(base, desc + 4u) + off;
      const u32 slot = (((c2 - rest) + k) << 3) + nt;
      k += 1u; off += 12u;
      const u32 w4 = LdW(base, ent + 4u);
      const u32 id = u32(int32_t(slot - p2) >> 3) + 128u;
      G2_ST(StB(s, base, ent, id));
      G2_ST(StW(s, base, slot, w4));
      const u32 w8 = LdW(base, ent + 8u);
      G2_ST(StW(s, base, slot + 4u, w8));
    } while (k < rest);
  }
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// sub_8241BF80: Init(this, desc): byte(this+68) = n = byte(desc+1); when n is not zero a table of n records of 24 bytes (+ a count word) is allocated through the allocator word(this+8)
// (vtable[5], size 24 * n + 4; none: E_OUTOFMEMORY) and each record initialised as two circular list heads (b: self, self, offset 16; b+12: self, self, offset 24); this+64 = the table.
// A format record at r1+96 (channels max(byte(desc+0), 6), rate 48000) creates the two buffers this+12 / +16 (sub_82414930(record, allocator, &slot), stopping at a failure);
// sub_8241C990(&{word(desc+4) or 0x820EFB88}, allocator, this+20) creates the object at this+20; sub_8242CC78(word(desc+8), this+24) fills this+24 and
// word(this+24)'s word at +68 gets vtable[7](obj, 0x8242C6C8); returns that result (or the failure).
namespace n_8241BF80 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241BF80)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, desc = ctx.r4.u32;
  G2_ENTER(160);
  const u32 n = LdB(base, desc + 1u);
  G2_ST(StB(s, base, self + 68u, n));
  ctx.r3.s64 = 0;
  if (n != 0) {
    u64 size = u64(n) * 24ull + 4ull;
    if (n > 0x0AAAAAAAu) size = ~0ull;
    ctx.r4.u64 = size;
    const u32 alloc0 = LdW(base, self + 8u);
    ctx.r3.u64 = alloc0;
    const u32 vt = LdW(base, alloc0);
    const u32 fn = LdW(base, vt + 20u);
    G2_VCALL(fn);
    u32 table = 0;
    if (ctx.r3.u32 != 0) {
      const u32 blk = ctx.r3.u32;
      table = blk + 4u;
      G2_ST(StW(s, base, blk, n));
      int32_t left = int32_t(n) - 1;
      u32 b = table;
      while (left >= 0) {
        G2_ST(StW(s, base, b, b));
        G2_ST(StW(s, base, b + 8u, 16u));
        left -= 1;
        G2_ST(StW(s, base, b + 4u, b));
        G2_ST(StW(s, base, b + 20u, 24u));
        G2_ST(StW(s, base, b + 16u, b + 12u));
        G2_ST(StW(s, base, b + 12u, b + 12u));
        b += 24u;
      }
    }
    G2_ST(StW(s, base, self + 64u, table));
    if (table == 0) { ctx.r3.u64 = kEOutOfMemory; G2_LEAVE(); return true; }
    ctx.r3.s64 = 0;
  }
  const u32 b0 = LdB(base, desc);
  G2_ST(StDs(s, base, sp1 + 96u, 0));
  G2_ST(StDs(s, base, sp1 + 104u, 0));
  G2_ST(StWs(s, base, sp1 + 112u, 0u));
  G2_ST(StBs(s, base, sp1 + 96u, 0u));
  G2_ST(StBs(s, base, sp1 + 100u, 0u));
  G2_ST(StBs(s, base, sp1 + 101u, b0 > 6u ? b0 : 6u));
  G2_ST(StWs(s, base, sp1 + 104u, 48000u));
  u32 slot = self + 12u;
  for (u32 k = 0; k < 2; k++) {
    if (ctx.r3.s32 < 0) { G2_LEAVE(); return true; }
    ctx.r5.u64 = slot;
    ctx.r4.u64 = LdW(base, self + 8u);
    ctx.r3.u64 = sp1 + 96u;
    G2_CALL(C::__imp__sub_82414930(ctx, base, s));
    slot += 4u;
  }
  if (ctx.r3.s32 < 0) { G2_LEAVE(); return true; }
  u32 w = LdW(base, desc + 4u);
  if (w == 0) w = 0x820EFB88u;
  ctx.r5.u64 = u64(self) + 20u;
  ctx.r4.u64 = LdW(base, self + 8u);
  ctx.r3.u64 = sp1 + 80u;
  G2_ST(StWs(s, base, sp1 + 80u, w));
  G2_CALL(C::__imp__sub_8241C990(ctx, base, s));
  if (ctx.r3.s32 < 0) { G2_LEAVE(); return true; }
  const u32 s24 = self + 24u;
  ctx.r3.u64 = LdW(base, desc + 8u);
  ctx.r4.u64 = s24;
  G2_CALL(C::__imp__sub_8242CC78(ctx, base, s));
  if (ctx.r3.s32 < 0) { G2_LEAVE(); return true; }
  {
    const u32 o = LdW(base, s24);
    const u32 f68 = LdW(base, o + 68u);
    ctx.r4.u64 = 0xFFFFFFFF8242C6C8ull;
    ctx.r3.u64 = f68;
    const u32 vt = LdW(base, f68);
    const u32 fn = LdW(base, vt + 28u);
    G2_VCALL(fn);
  }
  G2_LEAVE();
  return true;
}
}

// sub_824187A8: AllocateBuffers(this): for each of the n = byte(this+52) voice records (112 bytes at this->180) the ring size in 128-byte blocks is
// ceil(2 * (rate word(this+8*(i+7)) * sample bytes(this+60+8*i) * 256 / 48000 (the multiply-high form) * word(this+188)) / 128) limited to 6..31; word(rec+104) = 128 * blocks, and
// the total (sample bytes + blocks) << 8 summed over the voices is allocated (sub_82414D00(0x82949C98, total, 0xA0820007) into this+196; none: E_OUTOFMEMORY, the
// rest skipped). With the block: per voice word(rec+108) = 384, rec+96 / +100 = the block + running offsets, rec+88 = byte(this+192); the record V+4: bytes 12 = 1 and 13 = sample
// bytes, sub_8247A498(2.0, float at this+112), word(V+84) |= 1, word(V+20) = trunc(rate * result), word(V+36) = 48000, word(V+84) |= 2; then halfwords this+104 / +106 = 1 and the
// 14 words at this+48 copied to this+204; with this+192 bit 1 clear bit 0 of the flags word this+200 is cleared and the contexts are created (XMACreateContext(&slot)) until
// one fails. Returns the failure, the last result or 0.
namespace n_824187A8 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_824187A8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G2_ENTER(192);
  ctx.r4.s64 = 0;
  u32 total = 0;
  u32 running = 0;
  if (LdB(base, self + 52u) != 0) {
    u32 i = 0;
    do {
      const u32 scale = LdW(base, self + 188u);
      const u32 szb = LdB(base, self + 8u * i + 60u);
      const u32 rate = LdW(base, self + 8u * (i + 7u));
      const u32 pr = rate * szb;
      const u32 hi = u32((u64(pr << 8) * 0x057619F1ull) >> 32);
      const u32 q = hi >> 10;
      const u32 prod = u32(int64_t(int32_t(q)) * int64_t(int32_t(scale)));
      const u32 twice = prod << 1;
      u32 blocks = twice >> 7;
      if ((twice & 0x7Fu) != 0) blocks += 1u;
      if (blocks <= 6u) blocks = 6u;
      else if (blocks > 31u) blocks = 31u;
      const u32 V = LdW(base, self + 180u) + 112u * i;
      G2_ST(StW(s, base, V + 104u, blocks << 7));
      const u32 szb2 = LdB(base, self + 8u * i + 60u);
      const u32 nn = LdB(base, self + 52u);
      i = (i + 1u) & 0xFFu;
      total += (szb2 + blocks) << 8;
      if (!(i < nn)) break;
    } while (true);
  }
  ctx.r4.u64 = total;
  ctx.r5.u64 = 0xFFFFFFFFA0820007ull;
  ctx.r3.u64 = 0xFFFFFFFF82949C98ull;
  G2_CALL(C::__imp__sub_82414D00(ctx, base, s));
  const u32 buf = ctx.r3.u32;
  G2_ST(StW(s, base, self + 196u, buf));
  s64 r22 = 0;
  if (buf == 0) {
    r22 = s64(kEOutOfMemory);
  } else if (LdB(base, self + 52u) != 0) {
    const u64 two = REX_RO_U64(0x8200C0A0, 0x4000000000000000ull);
    u32 i = 0;
    do {
      const u32 off = 112u * i;
      std::memcpy(&ctx.f1.u64, &two, 8);
      G2_ST(StW(s, base, LdW(base, self + 180u) + off + 108u, 384u));
      {
        const u32 V = LdW(base, self + 180u) + off;
        G2_ST(StW(s, base, V + 96u, LdW(base, self + 196u) + running));
      }
      u32 r9;
      {
        const u32 V = LdW(base, self + 180u) + off;
        const u32 b0 = LdW(base, self + 196u);
        const u32 ringsz = LdW(base, V + 104u);
        r9 = (ringsz << 1) + running;
        G2_ST(StW(s, base, V + 100u, r9 + b0));
      }
      const u32 sz = LdB(base, self + 8u * i + 60u);
      {
        const u32 V = LdW(base, self + 180u) + off;
        const u32 b192 = LdB(base, self + 192u);
        running = (sz << 8) + r9;
        G2_ST(StW(s, base, V + 88u, b192));
      }
      ctx.fpscr.disableFlushMode();
      ctx.f2.f64 = double(REX_LOAD_D_F32(self, 112));
      const u32 sz2 = LdB(base, self + 8u * i + 60u);
      const u32 rate = LdW(base, self + 8u * (i + 7u));
      const u32 rec = LdW(base, self + 180u) + off + 4u;
      G2_ST(StB(s, base, rec + 12u, 1u));
      G2_ST(StB(s, base, rec + 13u, sz2));
      G2_CALL(C::sub_8247A498(ctx, base, s));
      const u32 w80 = LdW(base, rec + 80u);
      i = (i + 1u) & 0xFFu;
      G2_ST(StW(s, base, rec + 80u, w80 | 1u));
      ctx.fpscr.disableFlushMode();
      const double prod = double(int64_t(rate)) * ctx.f1.f64;
      const int64_t t = rex::ppc::fctidz(prod);
      G2_ST(StW(s, base, rec + 16u, u32(t)));
      {
        const u32 rec2 = LdW(base, self + 180u) + off + 4u;
        const u32 w = LdW(base, rec2 + 80u);
        G2_ST(StW(s, base, rec2 + 32u, 48000u));
        G2_ST(StW(s, base, rec2 + 80u, w | 2u));
      }
    } while (i < LdB(base, self + 52u));
  }
  G2_ST(StH(s, base, self + 104u, 1u));
  G2_ST(StH(s, base, self + 106u, 1u));
  for (u32 k = 0; k < 14; k++) G2_ST(StW(s, base, self + 204u + 4u * k, LdW(base, self + 48u + 4u * k)));
  if (r22 < 0 || (LdB(base, self + 192u) & 2u) != 0) {
    ctx.r3.s64 = r22;
    G2_LEAVE();
    return true;
  }
  {
    const u32 w = LdW(base, self + 200u);
    ctx.r3.s64 = 0;
    G2_ST(StW(s, base, self + 200u, w & 0xFFFFFFFEu));
    u32 i = 0;
    for (;;) {
      const u32 idx = i & 0xFFu;
      if (idx >= LdB(base, self + 52u)) break;
      ctx.r3.u64 = u64(112u * idx) + u64(LdW(base, self + 180u));
      G2_CALL(C::__imp__XMACreateContext(ctx, base, s));
      i = (idx + 1u) & 0xFFu;
      if (!(ctx.r3.s32 >= 0)) break;
    }
  }
  G2_LEAVE();
  return true;
}
}

// sub_8241BB70: destructor body of the engine object: vtable word 0x820F0BD8; the object chain at this+24 -> +68 gets vtable[7](obj, 0); then, each time under the spin lock (the
// original keeps depth, owner and saved IRQL in registers: the cached form), the list heads at this+40 and at the byte(this+68) 24-byte entries of the table word(this+64) are
// drained: sub_824135D8(head, 0, 1) returns the next object, the lock is left, its vtable[3](obj) called, the lock taken again; then the object at this+24 gets vtable[3] and is
// cleared; the engine pointer (the word at 0x82949CA0) = 0; the interface pointers at this+20, +12 and +16 are released (vtable[2] of the object 8 bytes below each) and cleared; the three
// lists at this+52 / +40 / +28 are drained (sub_8241DFE8); vtable word 0x820F0BC4; the object at this+8 is released (vtable[1]) and cleared; vtable word 0x820EF998.
namespace n_8241BB70 {

#if PGR3_SDK_AUDIO_G2_OFF || defined(PGR3_SDK_AUDIO_G2_OFF_8241BB70)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G2_ENTER(176);
  G2_ST(StW(s, base, self, 0x820F0BD8u));
  {
    const u32 o = LdW(base, self + 24u);
    if (o != 0) {
      const u32 f68 = LdW(base, o + 68u);
      ctx.r3.u64 = f68; ctx.r4.s64 = 0;
      const u32 vt = LdW(base, f68);
      const u32 fn = LdW(base, vt + 28u);
      G2_VCALL(fn);
    }
  }
  // drain one list under the lock
  auto drain = [&](u32 head) -> bool {
    u32 d; u64 saved;
    if (!LockEnterC<C>(ctx, base, s, d, saved) || s.Stopped()) return false;
    ctx.r5.s64 = 1; ctx.r4.s64 = 0; ctx.r3.u64 = head;
    C::__imp__sub_824135D8(ctx, base, s);
    if (s.Stopped()) return false;
    u32 obj = ctx.r3.u32;
    while (obj != 0) {
      if (!LockLeaveC<C>(ctx, base, s, d, saved) || s.Stopped()) return false;
      const u32 vt = LdW(base, obj);
      ctx.r3.u64 = obj;
      const u32 fn = LdW(base, vt + 12u);
      if (s.Open()) return false;
      G2_CALL_VIRTUAL(fn);
      if (!LockEnterC<C>(ctx, base, s, d, saved) || s.Stopped()) return false;
      ctx.r5.s64 = 1; ctx.r4.s64 = 0; ctx.r3.u64 = head;
      C::__imp__sub_824135D8(ctx, base, s);
      if (s.Stopped()) return false;
      obj = ctx.r3.u32;
    }
    return LockLeaveC<C>(ctx, base, s, d, saved) && !s.Stopped();
  };
  const u32 h40 = self + 40u;
  if (!drain(h40)) return true;
  if (LdB(base, self + 68u) != 0) {
    u32 i = 0, off = 0;
    do {
      const u32 head = LdW(base, self + 64u) + off;
      if (!drain(head)) return true;
      i += 1u; off += 24u;
    } while (i < LdB(base, self + 68u));
  }
  {
    const u32 o = LdW(base, self + 24u);
    ctx.r3.u64 = o;
    if (o != 0) {
      const u32 vt = LdW(base, o);
      const u32 fn = LdW(base, vt + 12u);
      G2_VCALL(fn);
      G2_ST(StW(s, base, self + 24u, 0u));
    }
  }
  G2_ST(StW(s, base, kEngine, 0u));
  auto relIface = [&](u32 slot) -> bool {
    const u32 p = LdW(base, slot);
    ctx.r3.u64 = p;
    if (p != 0) {
      ctx.r3.s64 = int64_t(ctx.r3.s64) - 8;
      const u32 o = u32(ctx.r3.u64);
      const u32 vt = LdW(base, o);
      const u32 fn = LdW(base, vt + 8u);
      if (s.Open()) return false;
      G2_CALL_VIRTUAL(fn);
      if (!StW(s, base, slot, 0u)) return false;
    }
    return true;
  };
  if (!relIface(self + 20u)) return true;
  for (u32 k = 0; k < 2; k++) if (!relIface(self + 12u + 4u * k)) return true;
  ctx.r3.u64 = u64(h40) + 12u;
  G2_CALL(C::__imp__sub_8241DFE8(ctx, base, s));
  ctx.r3.u64 = h40;
  G2_CALL(C::__imp__sub_8241DFE8(ctx, base, s));
  ctx.r3.u64 = u64(self) + 28u;
  G2_CALL(C::__imp__sub_8241DFE8(ctx, base, s));
  {
    const u32 o = LdW(base, self + 8u);
    ctx.r3.u64 = o;
    G2_ST(StW(s, base, self, 0x820F0BC4u));
    if (o != 0) {
      const u32 vt = LdW(base, o);
      const u32 fn = LdW(base, vt + 4u);
      G2_VCALL(fn);
      G2_ST(StW(s, base, self + 8u, 0u));
    }
  }
  G2_ST(StW(s, base, self, 0x820EF998u));
  G2_LEAVE();
  return true;
}
}

}  // namespace pgr3_sdk_audio_g2

namespace n_8241B728 = pgr3_sdk_audio_g2::n_8241B728;
namespace n_8241CBC0 = pgr3_sdk_audio_g2::n_8241CBC0;
namespace n_8241DA20 = pgr3_sdk_audio_g2::n_8241DA20;
namespace n_8241A4C0 = pgr3_sdk_audio_g2::n_8241A4C0;
namespace n_82419730 = pgr3_sdk_audio_g2::n_82419730;
namespace n_82417770 = pgr3_sdk_audio_g2::n_82417770;
namespace n_8241AC98 = pgr3_sdk_audio_g2::n_8241AC98;
namespace n_82418BD8 = pgr3_sdk_audio_g2::n_82418BD8;
namespace n_824171D0 = pgr3_sdk_audio_g2::n_824171D0;
namespace n_824180E8 = pgr3_sdk_audio_g2::n_824180E8;
namespace n_824183A0 = pgr3_sdk_audio_g2::n_824183A0;
namespace n_82418B80 = pgr3_sdk_audio_g2::n_82418B80;
namespace n_8241A4A0 = pgr3_sdk_audio_g2::n_8241A4A0;
namespace n_8241A4D0 = pgr3_sdk_audio_g2::n_8241A4D0;
namespace n_8241A4E0 = pgr3_sdk_audio_g2::n_8241A4E0;
namespace n_8241A4F0 = pgr3_sdk_audio_g2::n_8241A4F0;
namespace n_8241A510 = pgr3_sdk_audio_g2::n_8241A510;
namespace n_8241A530 = pgr3_sdk_audio_g2::n_8241A530;
namespace n_8241A540 = pgr3_sdk_audio_g2::n_8241A540;
namespace n_8241AB50 = pgr3_sdk_audio_g2::n_8241AB50;
namespace n_8241C408 = pgr3_sdk_audio_g2::n_8241C408;
namespace n_8241CFD8 = pgr3_sdk_audio_g2::n_8241CFD8;
namespace n_8241CFE8 = pgr3_sdk_audio_g2::n_8241CFE8;
namespace n_8241CFF8 = pgr3_sdk_audio_g2::n_8241CFF8;
namespace n_8241D018 = pgr3_sdk_audio_g2::n_8241D018;
namespace n_8241DCA0 = pgr3_sdk_audio_g2::n_8241DCA0;
namespace n_8241E168 = pgr3_sdk_audio_g2::n_8241E168;
namespace n_82417920 = pgr3_sdk_audio_g2::n_82417920;
namespace n_8241DCB0 = pgr3_sdk_audio_g2::n_8241DCB0;
namespace n_82418BA8 = pgr3_sdk_audio_g2::n_82418BA8;
namespace n_8241C218 = pgr3_sdk_audio_g2::n_8241C218;
namespace n_8241D568 = pgr3_sdk_audio_g2::n_8241D568;
namespace n_8241DE30 = pgr3_sdk_audio_g2::n_8241DE30;
namespace n_8241C348 = pgr3_sdk_audio_g2::n_8241C348;
namespace n_8241C368 = pgr3_sdk_audio_g2::n_8241C368;
namespace n_82418388 = pgr3_sdk_audio_g2::n_82418388;
namespace n_82418390 = pgr3_sdk_audio_g2::n_82418390;
namespace n_82418398 = pgr3_sdk_audio_g2::n_82418398;
namespace n_82418B28 = pgr3_sdk_audio_g2::n_82418B28;
namespace n_82418B30 = pgr3_sdk_audio_g2::n_82418B30;
namespace n_82418B38 = pgr3_sdk_audio_g2::n_82418B38;
namespace n_82418B40 = pgr3_sdk_audio_g2::n_82418B40;
namespace n_82418B50 = pgr3_sdk_audio_g2::n_82418B50;
namespace n_82418B58 = pgr3_sdk_audio_g2::n_82418B58;
namespace n_82418B68 = pgr3_sdk_audio_g2::n_82418B68;
namespace n_82418B78 = pgr3_sdk_audio_g2::n_82418B78;
namespace n_82419608 = pgr3_sdk_audio_g2::n_82419608;
namespace n_82419610 = pgr3_sdk_audio_g2::n_82419610;
namespace n_82419618 = pgr3_sdk_audio_g2::n_82419618;
namespace n_8241A490 = pgr3_sdk_audio_g2::n_8241A490;
namespace n_8241A498 = pgr3_sdk_audio_g2::n_8241A498;
namespace n_8241A4B0 = pgr3_sdk_audio_g2::n_8241A4B0;
namespace n_8241A4B8 = pgr3_sdk_audio_g2::n_8241A4B8;
namespace n_8241A548 = pgr3_sdk_audio_g2::n_8241A548;
namespace n_8241A550 = pgr3_sdk_audio_g2::n_8241A550;
namespace n_8241A7E8 = pgr3_sdk_audio_g2::n_8241A7E8;
namespace n_8241A7F8 = pgr3_sdk_audio_g2::n_8241A7F8;
namespace n_8241A800 = pgr3_sdk_audio_g2::n_8241A800;
namespace n_8241A808 = pgr3_sdk_audio_g2::n_8241A808;
namespace n_8241A810 = pgr3_sdk_audio_g2::n_8241A810;
namespace n_8241A818 = pgr3_sdk_audio_g2::n_8241A818;
namespace n_8241A820 = pgr3_sdk_audio_g2::n_8241A820;
namespace n_8241A828 = pgr3_sdk_audio_g2::n_8241A828;
namespace n_8241AB68 = pgr3_sdk_audio_g2::n_8241AB68;
namespace n_8241AB70 = pgr3_sdk_audio_g2::n_8241AB70;
namespace n_82418B48 = pgr3_sdk_audio_g2::n_82418B48;
namespace n_82418B60 = pgr3_sdk_audio_g2::n_82418B60;
namespace n_82418B70 = pgr3_sdk_audio_g2::n_82418B70;
namespace n_8241A7F0 = pgr3_sdk_audio_g2::n_8241A7F0;
namespace n_8241A7E0 = pgr3_sdk_audio_g2::n_8241A7E0;
namespace n_824172D8 = pgr3_sdk_audio_g2::n_824172D8;
namespace n_82417430 = pgr3_sdk_audio_g2::n_82417430;
namespace n_82417640 = pgr3_sdk_audio_g2::n_82417640;
namespace n_82417F88 = pgr3_sdk_audio_g2::n_82417F88;
namespace n_82418118 = pgr3_sdk_audio_g2::n_82418118;
namespace n_824184C8 = pgr3_sdk_audio_g2::n_824184C8;
namespace n_82418558 = pgr3_sdk_audio_g2::n_82418558;
namespace n_8241A610 = pgr3_sdk_audio_g2::n_8241A610;
namespace n_8241C388 = pgr3_sdk_audio_g2::n_8241C388;
namespace n_8241C6F0 = pgr3_sdk_audio_g2::n_8241C6F0;
namespace n_8241C768 = pgr3_sdk_audio_g2::n_8241C768;
namespace n_8241CA08 = pgr3_sdk_audio_g2::n_8241CA08;
namespace n_8241DA88 = pgr3_sdk_audio_g2::n_8241DA88;
namespace n_8241DF70 = pgr3_sdk_audio_g2::n_8241DF70;
namespace n_8241D138 = pgr3_sdk_audio_g2::n_8241D138;
namespace n_8241D598 = pgr3_sdk_audio_g2::n_8241D598;
namespace n_82418080 = pgr3_sdk_audio_g2::n_82418080;
namespace n_82418510 = pgr3_sdk_audio_g2::n_82418510;
namespace n_8241A5B0 = pgr3_sdk_audio_g2::n_8241A5B0;
namespace n_824178E0 = pgr3_sdk_audio_g2::n_824178E0;
namespace n_82417938 = pgr3_sdk_audio_g2::n_82417938;
namespace n_8241E070 = pgr3_sdk_audio_g2::n_8241E070;
namespace n_8241A558 = pgr3_sdk_audio_g2::n_8241A558;
namespace n_8241C8E0 = pgr3_sdk_audio_g2::n_8241C8E0;
namespace n_8241C950 = pgr3_sdk_audio_g2::n_8241C950;
namespace n_824171E0 = pgr3_sdk_audio_g2::n_824171E0;
namespace n_82417A50 = pgr3_sdk_audio_g2::n_82417A50;
namespace n_8241B5A8 = pgr3_sdk_audio_g2::n_8241B5A8;
namespace n_82417AC0 = pgr3_sdk_audio_g2::n_82417AC0;
namespace n_8241C420 = pgr3_sdk_audio_g2::n_8241C420;
namespace n_8241C488 = pgr3_sdk_audio_g2::n_8241C488;
namespace n_8241CC98 = pgr3_sdk_audio_g2::n_8241CC98;
namespace n_8241B2F0 = pgr3_sdk_audio_g2::n_8241B2F0;
namespace n_8241C990 = pgr3_sdk_audio_g2::n_8241C990;
namespace n_82417238 = pgr3_sdk_audio_g2::n_82417238;
namespace n_824179A8 = pgr3_sdk_audio_g2::n_824179A8;
namespace n_824183C8 = pgr3_sdk_audio_g2::n_824183C8;
namespace n_82418420 = pgr3_sdk_audio_g2::n_82418420;
namespace n_82418470 = pgr3_sdk_audio_g2::n_82418470;
namespace n_82418650 = pgr3_sdk_audio_g2::n_82418650;
namespace n_82418A68 = pgr3_sdk_audio_g2::n_82418A68;
namespace n_8241A3E0 = pgr3_sdk_audio_g2::n_8241A3E0;
namespace n_8241AA60 = pgr3_sdk_audio_g2::n_8241AA60;
namespace n_8241B360 = pgr3_sdk_audio_g2::n_8241B360;
namespace n_8241B640 = pgr3_sdk_audio_g2::n_8241B640;
namespace n_8241C160 = pgr3_sdk_audio_g2::n_8241C160;
namespace n_8241C7C8 = pgr3_sdk_audio_g2::n_8241C7C8;
namespace n_8241CA70 = pgr3_sdk_audio_g2::n_8241CA70;
namespace n_8241CAD8 = pgr3_sdk_audio_g2::n_8241CAD8;
namespace n_8241CCE8 = pgr3_sdk_audio_g2::n_8241CCE8;
namespace n_8241DFE8 = pgr3_sdk_audio_g2::n_8241DFE8;
namespace n_8241E0A8 = pgr3_sdk_audio_g2::n_8241E0A8;
namespace n_8241DB08 = pgr3_sdk_audio_g2::n_8241DB08;
namespace n_8241DCB8 = pgr3_sdk_audio_g2::n_8241DCB8;
namespace n_82416F90 = pgr3_sdk_audio_g2::n_82416F90;
namespace n_824170F8 = pgr3_sdk_audio_g2::n_824170F8;
namespace n_824182B8 = pgr3_sdk_audio_g2::n_824182B8;
namespace n_8241D470 = pgr3_sdk_audio_g2::n_8241D470;
namespace n_8241D7B8 = pgr3_sdk_audio_g2::n_8241D7B8;
namespace n_8241D978 = pgr3_sdk_audio_g2::n_8241D978;
namespace n_8241D878 = pgr3_sdk_audio_g2::n_8241D878;
namespace n_8241D028 = pgr3_sdk_audio_g2::n_8241D028;
namespace n_8241CD88 = pgr3_sdk_audio_g2::n_8241CD88;
namespace n_8241CE80 = pgr3_sdk_audio_g2::n_8241CE80;
namespace n_8241DB80 = pgr3_sdk_audio_g2::n_8241DB80;
namespace n_8241DD20 = pgr3_sdk_audio_g2::n_8241DD20;
namespace n_8241DE60 = pgr3_sdk_audio_g2::n_8241DE60;
namespace n_8241B3E8 = pgr3_sdk_audio_g2::n_8241B3E8;
namespace n_82417B40 = pgr3_sdk_audio_g2::n_82417B40;
namespace n_82417DB0 = pgr3_sdk_audio_g2::n_82417DB0;
namespace n_82419308 = pgr3_sdk_audio_g2::n_82419308;
namespace n_82419468 = pgr3_sdk_audio_g2::n_82419468;
namespace n_82419620 = pgr3_sdk_audio_g2::n_82419620;
namespace n_8241A6D0 = pgr3_sdk_audio_g2::n_8241A6D0;
namespace n_8241A830 = pgr3_sdk_audio_g2::n_8241A830;
namespace n_8241A930 = pgr3_sdk_audio_g2::n_8241A930;
namespace n_8241AB78 = pgr3_sdk_audio_g2::n_8241AB78;
namespace n_8241C248 = pgr3_sdk_audio_g2::n_8241C248;
namespace n_8241C4E0 = pgr3_sdk_audio_g2::n_8241C4E0;
namespace n_8241BF80 = pgr3_sdk_audio_g2::n_8241BF80;
namespace n_824187A8 = pgr3_sdk_audio_g2::n_824187A8;
namespace n_8241BB70 = pgr3_sdk_audio_g2::n_8241BB70;

}  // namespace banjo::hand
