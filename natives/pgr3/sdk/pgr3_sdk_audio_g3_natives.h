// Project Gotham Racing 3 (XDK 2.0.2099, title 4D5307D1): hand-written natives of the XAudio library's glue code (slice G3, 0x8241F000
// to 0x82432000: accessors and setters, the COM-style object constructors,
// destructors, adjustor thunks and interface dispatchers, and the lock-taking wrappers). Sample loops are not here.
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
// Kill switches, all default on: -DPGR3_SDK_AUDIO_G3_OFF=1 (every native here) or -DPGR3_SDK_AUDIO_G3_OFF_<ADDRESS>=1.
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

#define G3_ST(call) do { if (!(call)) [[unlikely]] return true; } while (0)


// ---------------------------------------------------------------------------------------------------------------------
#define G3_ENTER(N) \
  const u32 sp0 = ctx.r1.u32, sp1 = sp0 - (N); \
  { bool ok_ = true; REX_CHAIN_STORE(ok_ = StWs(s, base, sp1, sp0)); if (!ok_) [[unlikely]] return true; } \
  ctx.r1.u32 = sp1
#define G3_LEAVE() ctx.r1.u32 = sp0
#define G3_CALL(x) do { x; if (s.Stopped()) [[unlikely]] return true; } while (0)
#define G3_VCALL(t) do { if (s.Open()) [[unlikely]] return true; G3_CALL_VIRTUAL(t); } while (0)

constexpr u64 kEFail = 0xFFFFFFFF80004005ull;      // lis r3,-32768; ori r3,r3,16389
constexpr u64 kENotImpl = 0xFFFFFFFF80004001ull;   // ... 16385
constexpr u64 kEAbort = 0xFFFFFFFF80004004ull;     // ... 16388
constexpr u64 kEInvalidArg = 0xFFFFFFFF80070057ull;  // lis r3,-32761; ori r3,r3,87 (sign-extended)
constexpr u64 kEOutOfMemory = 0xFFFFFFFF8007000Eull; // ... 14

#define G3_CALL_B(x) do { x; if (s.Stopped()) [[unlikely]] return false; } while (0)
constexpr u32 kCs = 0x8252A360u;
constexpr u32 kLock = 0x82949C80u;
// the recursive spin lock (0x82949C80: +4 depth, +8 owner, +12 saved IRQL)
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

// `lis rD,hi ; addi/ori rD,rD,lo` as the 32-bit value (the register holds it sign-extended: SX(LA(hi, lo)))
[[gnu::always_inline]] constexpr u32 LA(int hi, int lo) { return (u32(hi) << 16) + u32(lo); }
#define G3_RET() do { G3_LEAVE(); return true; } while (0)
// An adjustor thunk: r3 += DELTA, then a tail call.
#define G3_TAIL_ADD(DELTA, CALLEE) \
  template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { \
    if (kOff) return false; \
    ctx.r3.s64 = ctx.r3.s64 + (DELTA); \
    C::CALLEE(ctx, base, s); \
    return true; \
  }

// ---------------------------------------------------------------------------------------------------------------------
// The functions with console samples. The object here is the XAudio "submix voice" family of 0x8242C300..0x8242E000: an object
// with a byte count at +68 / +69 and an array of 12-byte entries (+72) whose words point at sub-objects with vtables.
// ---------------------------------------------------------------------------------------------------------------------

// sub_8242D818 (13 console samples, Audio Worker): for each of the entries of the array at this+72 (byte count at this+69, entries of
// 12 bytes), after sub_8242EAB8(this, r4) returned a result >= 0 (the loop stops at the first negative result): the sub-object at
// entry+4, vtable slot 6 (offset 24), called as (sub, *(r4), *(entry[0] + 32)); its result is the next test.
namespace n_8242D818 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242D818)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, a4 = ctx.r4.u32;
  G3_ENTER(128);
  G3_CALL(C::__imp__sub_8242EAB8(ctx, base, s));
  u32 i = 0, off = 0;
  if (LdB(base, self + 69u) != 0) {
    for (;;) {
      if (ctx.r3.s32 < 0) break;
      const u32 e = LdW(base, self + 72u) + off;
      ctx.r4.u64 = LdW(base, a4);
      ctx.r3.u64 = LdW(base, e + 4u);
      const u32 r10 = LdW(base, e);
      const u32 vt = LdW(base, ctx.r3.u32);
      ctx.r5.u64 = LdW(base, r10 + 32u);
      const u32 fn = LdW(base, vt + 24u);
      G3_VCALL(fn);
      ++i; off += 12u;
      if (!(i < LdB(base, self + 69u))) break;
    }
  }
  G3_LEAVE();
  return true;
}
}

// sub_8242C668 (1 sample, Audio Worker): r = sub_8242EAB8(this, r4); if r >= 0: the sub-object at this+68, vtable slot 6 (offset 24)
// called as (obj, *(r4), 0); returns that result, else r.
namespace n_8242C668 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242C668)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, a4 = ctx.r4.u32;
  G3_ENTER(112);
  G3_CALL(C::__imp__sub_8242EAB8(ctx, base, s));
  if (ctx.r3.s32 >= 0) {
    ctx.r3.u64 = LdW(base, self + 68u);
    ctx.r5.s64 = 0;
    ctx.r4.u64 = LdW(base, a4);
    const u32 vt = LdW(base, ctx.r3.u32);
    const u32 fn = LdW(base, vt + 24u);
    G3_VCALL(fn);
  }
  G3_LEAVE();
  return true;
}
}

// sub_8242CE10 (1 sample): a bump allocation out of a buffer: n = (r4 + 3) & ~3; if n > this->vtable[4](this) (the free size) returns 0,
// else the cursor at this+20 advances by n and the result is the buffer at this+24 plus the old cursor (a 64-bit sum).
namespace n_8242CE10 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242CE10)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G3_ENTER(112);
  const u32 n = (ctx.r4.u32 + 3u) & ~3u;
  const u32 fn = LdW(base, LdW(base, self) + 16u);
  G3_VCALL(fn);
  if (n > ctx.r3.u32) {
    ctx.r3.s64 = 0;
  } else {
    const u64 cur = LdW(base, self + 20u), buf = LdW(base, self + 24u);
    const u32 next = u32(cur + n);
    ctx.r3.u64 = buf + cur;
    G3_ST(StW(s, base, self + 20u, next));
  }
  G3_LEAVE();
  return true;
}
}

// sub_8242D628 (2 samples): for each of the r4's byte count (+0) records of 8 bytes at *(r4+4) (byte index, word), stopping at the first
// negative result: the object at entry [index * 12 + 4] of the array at this+72, vtable slot 12 (offset 48), called as (obj, word).
namespace n_8242D628 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242D628)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, a4 = ctx.r4.u32;
  G3_ENTER(128);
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
      G3_VCALL(fn);
      ++i; off += 8u;
      if (!(i < LdB(base, a4))) break;
    }
  }
  G3_LEAVE();
  return true;
}
}

// sub_8242DEB0 (5 samples, thread XT@8228E150): SetEntry(this, index (byte of r4), r5, r6, r7): index must be below the byte count at this+60,
// else E_INVALIDARG; the object at the 8-byte entry [index * 8] of the array at this+36 gets vtable slot 4 (offset 16) called as
// (obj, r5, r6, r7).
namespace n_8242DEB0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242DEB0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const u32 idx = ctx.r4.u32 & 0xFFu;
  G3_ENTER(96);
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
    G3_VCALL(fn);
  }
  G3_LEAVE();
  return true;
}
}

// ---------------------------------------------------------------------------------------------------------------------
// The submix / voice object family at 0x8242C5F0..0x8242D5C8 (vtable at +0, second interface at +4, the allocator object at
// 0x82949C98 (r3 of sub_82414D00 / sub_82414D10), the library object at 0x82949CA0).
// ---------------------------------------------------------------------------------------------------------------------
constexpr u32 kAllocObj = 0x82949C98u;   // lis r11,-32107 ; addi r3,r11,-25448
constexpr u32 kLibObj = 0x82949CA0u;     // lis r11,-32107 ; lwz r11,-25440(r11)

// sub_8241F0C8: a source's per-block step (this = the source block of the library's sample sources: +4 frames, +8 position, +12 / +13
// format bytes, +16 / +32 rates, +24 / +28 output counters, +44 ratio (float), +76 the kernel chosen, +80 / +84 flags). When the position
// is below the frame count and the output counter below its limit: if flag word +80 is non-zero, a non-zero low-two-bits value re-chooses the
// kernel from the table 0x820F2008 (ratio float = rate16 / rate32 stored at +44; case 0..5 by the rate relation and flag bits, channel
// class and the byte at +12) and +80 is cleared; then the kernel at +76 is called with r3 = this; returns the position advance.
namespace n_8241F0C8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8241F0C8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G3_ENTER(128);
  const u32 r30 = LdW(base, self + 8u);
  if (!(r30 < LdW(base, self + 4u))) { ctx.r3.s64 = 0; G3_RET(); }
  if (!(LdW(base, self + 28u) < LdW(base, self + 24u))) { ctx.r3.s64 = 0; G3_RET(); }
  const u32 f = LdW(base, self + 80u);
  if (f != 0) {
    if ((f & 3u) != 0) {
      const u32 r11 = LdW(base, self + 32u), r6 = LdW(base, self + 16u), r9 = LdW(base, self + 84u);
      const bool b0 = (r9 & 1u) != 0;
      ctx.f13.f64 = double(int64_t(u64(r6)));
      ctx.f10.f64 = double(int64_t(u64(r11)));
      ctx.fpscr.disableFlushMode();
      ctx.f12.f64 = double(float(ctx.f13.f64));
      ctx.f9.f64 = double(float(ctx.f10.f64));
      ctx.f8.f64 = REX_FDIVS(ctx.f12.f64, ctx.f9.f64);
      G3_ST(StW(s, base, self + 44u, std::bit_cast<u32>(float(ctx.f8.f64))));
      const bool b7 = (r9 & 0x80u) != 0;
      u32 r7;
      if (b0 && r6 == r11) r7 = b7 ? 1u : 4u;
      else if (b0 && (r6 << 1) == r11) r7 = b7 ? 2u : 5u;
      else r7 = b7 ? 0u : 3u;
      const u32 chan = LdB(base, self + 13u), kind = LdB(base, self + 12u);
      const u32 k = chan - 1u;
      u32 r8 = 0;
      if (k <= 5u && (k == 0 || k == 1 || k == 3 || k == 5)) r8 = (chan >> 1) + 1u;
      u32 r11b = (r7 << 2) + kind;
      r11b = r11b + (r11b << 2);
      const u32 idx = (r11b + r8) << 2;
      G3_ST(StW(s, base, self + 76u, LdW(base, 0x820F2008u + idx)));
    }
    G3_ST(StW(s, base, self + 80u, 0));
  }
  const u32 fn = LdW(base, self + 76u);
  ctx.r3.u64 = self;
  G3_VCALL(fn);
  ctx.r3.u64 = u64(LdW(base, self + 8u)) - u64(r30);
  G3_LEAVE();
  return true;
}
}

// sub_8242C5F0: submix destructor body: vtable word = 0x820F2330, sub_8242E558(this, 1, 0), the interface object at +68 (if any) released
// through its vtable slot 0 with (iface = obj + 4, 1) and the field cleared, then sub_8242DCE0(this).
namespace n_8242C5F0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242C5F0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G3_ENTER(96);
  G3_ST(StW(s, base, self, LA(-32241, 9008)));
  ctx.r5.s64 = 0; ctx.r4.s64 = 1;
  G3_CALL(C::sub_8242E558(ctx, base, s));
  const u32 r11 = LdW(base, self + 68u);
  if (r11 != 0) {
    ctx.r3.u64 = u64(r11) + 4u;
    ctx.r4.s64 = 1;
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32));
    G3_VCALL(fn);
    G3_ST(StW(s, base, self + 68u, 0));
  }
  ctx.r3.u64 = self;
  G3_CALL(C::sub_8242DCE0(ctx, base, s));
  G3_LEAVE();
  return true;
}
}

// sub_8242C6C8: r3 = the library object (word at 0x82949CA0), tail call sub_8241B728.
namespace n_8242C6C8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242C6C8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.u64 = LdW(base, kLibObj);
  C::sub_8241B728(ctx, base, s);
  return true;
}
}

// sub_8242C6D8 (3 callers): the table of an object from a query: obj = r4; its vtable slot 13 (offset 52) fills a record at the
// stack; the record's first byte selects: 0 -> this + 40, 1 -> this->array(+64) + 24 * (byte at obj+76) , else 0.
namespace n_8242C6D8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242C6D8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 obj = ctx.r4.u32;
  G3_ENTER(112);
  ctx.r3.u64 = ctx.r4.u64;
  ctx.r4.s64 = int64_t(sp1) + 80;
  const u32 fn = LdW(base, LdW(base, obj) + 52u);
  G3_VCALL(fn);
  const u32 k = LdB(base, sp1 + 80u);
  if (k < 1u) {
    ctx.r3.u64 = self + 40u;
  } else if (k == 1u) {
    const u32 b = LdB(base, obj + 76u);
    const u32 arr = LdW(base, u32(self) + 64u);
    ctx.r3.u64 = u64(((b * 3u) << 3) & ~7u) + arr;
  } else {
    ctx.r3.s64 = 0;
  }
  G3_LEAVE();
  return true;
}
}

// sub_8242C760: sub_8242C5F0(this); returns this.
namespace n_8242C760 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242C760)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(96);
  G3_CALL(C::__imp__sub_8242C5F0(ctx, base, s));
  ctx.r3.u64 = self;
  G3_LEAVE();
  return true;
}
}

// A 24-byte format descriptor on the stack (guest sp + 96): zeros, byte 0 = 0, byte 1 = 6, word +4 = 48000, and when `src` is not null
// the three words of *src at +8 / +16 / +20. (Stores as the originals make them: the three doubleword zeros with cards, the rest
// r1-based without.)
template <class S>
[[gnu::always_inline]] inline bool StoreDesc(S& s, u8* base, u32 sp1, u32 src) {
  if (!StD(s, base, sp1 + 96u, 0)) return false;
  if (!StD(s, base, sp1 + 104u, 0)) return false;
  if (!StD(s, base, sp1 + 112u, 0)) return false;
  if (!StBs(s, base, sp1 + 96u, 0)) return false;
  if (!StWs(s, base, sp1 + 100u, 48000u)) return false;
  if (!StBs(s, base, sp1 + 97u, 6u)) return false;
  if (src != 0) {
    const u32 w0 = LdW(base, src), w1 = LdW(base, src + 4u), w2 = LdW(base, src + 8u);
    if (!StWs(s, base, sp1 + 104u, w0)) return false;
    if (!StWs(s, base, sp1 + 112u, w1)) return false;
    if (!StWs(s, base, sp1 + 116u, w2)) return false;
  }
  return true;
}

// sub_8242C790 (1 caller): Init(this, format*): sub_8242E980(this, descriptor), then allocates the 72-byte-class sub-object through
// the vtable slot 5 of the object at this+8 (20 bytes), constructs it (sub_82412810 with a record {2, this}), stores it at +68, calls its
// vtable slot 8 (offset 32) with (obj, record, this->+8) and finally this->vtable[14](this).
namespace n_8242C790 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242C790)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G3_ENTER(144);
  G3_ST(StoreDesc(s, base, sp1, ctx.r4.u32));
  ctx.r4.s64 = int64_t(sp1) + 96;
  ctx.r3.u64 = self;
  G3_CALL(C::sub_8242E980(ctx, base, s));
  if (ctx.r3.s32 >= 0) {
    ctx.r3.u64 = LdW(base, self + 8u);
    ctx.r5.s64 = 2; ctx.r4.s64 = 20;
    G3_ST(StD(s, base, sp1 + 80u, 0));
    G3_ST(StW(s, base, sp1 + 88u, 0));
    G3_ST(StBs(s, base, sp1 + 80u, 2));
    G3_ST(StWs(s, base, sp1 + 84u, self));
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 20u);
    G3_VCALL(fn);
    if (ctx.r3.u32 != 0) {
      ctx.r4.s64 = int64_t(sp1) + 80;
      ctx.r5.u64 = LdW(base, self + 8u);
      G3_CALL(C::__imp__sub_82412810(ctx, base, s));
    } else {
      ctx.r3.s64 = 0;
    }
    G3_ST(StW(s, base, self + 68u, ctx.r3.u32));
    if (ctx.r3.u32 == 0) {
      ctx.r3.u64 = kEOutOfMemory;
    } else {
      const u32 obj = ctx.r3.u32;
      ctx.r4.s64 = int64_t(sp1) + 80;
      ctx.r5.u64 = LdW(base, self + 8u);
      const u32 fn2 = LdW(base, LdW(base, obj) + 32u);
      G3_VCALL(fn2);
      if (ctx.r3.s32 >= 0) {
        ctx.r3.u64 = self;
        const u32 fn3 = LdW(base, LdW(base, self) + 56u);
        G3_VCALL(fn3);
      }
    }
  }
  G3_LEAVE();
  return true;
}
}

// sub_8242C8B8: r = sub_8242DF98(this); if r >= 0: sub_824148C0(this->+32, 0, 3); returns r.
namespace n_8242C8B8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242C8B8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G3_ENTER(112);
  G3_CALL(C::sub_8242DF98(ctx, base, s));
  const u64 r31 = ctx.r3.u64;
  if (ctx.r3.s32 >= 0) {
    ctx.r5.s64 = 3;
    ctx.r3.u64 = LdW(base, self + 32u);
    ctx.r4.s64 = 0;
    G3_CALL(C::__imp__sub_824148C0(ctx, base, s));
  }
  ctx.r3.u64 = r31;
  G3_LEAVE();
  return true;
}
}

// sub_8242C910: Pump(this): nothing when bit 0 of the byte at +61 is set (returns 0); else sub_824148C0(this->+32, 0, 3), then the object at +68
// is asked (vtable slot 2) for a record (a count byte at its +4) and its vtable slot 6 is called (obj, this->+32, 0) while the count
// byte (decremented each time) is non-zero and the results are non-negative; at a zero count with a non-negative result sub_8242E338(this).
namespace n_8242C910 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242C910)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G3_ENTER(112);
  if ((LdB(base, self + 61u) & 1u) != 0) { ctx.r3.s64 = 0; G3_RET(); }
  ctx.r5.s64 = 3;
  ctx.r3.u64 = LdW(base, self + 32u);
  ctx.r4.s64 = 0;
  G3_CALL(C::__imp__sub_824148C0(ctx, base, s));
  ctx.r3.u64 = LdW(base, self + 68u);
  ctx.r4.s64 = int64_t(sp1) + 80;
  {
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 8u);
    G3_VCALL(fn);
  }
  if (ctx.r3.s32 < 0) G3_RET();
  for (;;) {
    const u32 r11 = LdB(base, sp1 + 84u);
    G3_ST(StBs(s, base, sp1 + 84u, r11 + 255u));
    if (r11 == 0) break;
    ctx.r3.u64 = LdW(base, self + 68u);
    ctx.r5.s64 = 0;
    ctx.r4.u64 = LdW(base, self + 32u);
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 24u);
    G3_VCALL(fn);
    if (ctx.r3.s32 < 0) G3_RET();
  }
  if (ctx.r3.s32 < 0) G3_RET();
  ctx.r3.u64 = self;
  G3_CALL(C::__imp__sub_8242E338(ctx, base, s));
  G3_LEAVE();
  return true;
}
}

// sub_8242C9F0 / 8242CB88: take / put a node of an object under the spin lock 0x82949C80. obj = sub_8242C6D8(*0x82949CA0, r3); the list
// node is (obj+20 or +12 table) + r3.
namespace n_8242C9F0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242C9F0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G3_ENTER(128);
  ctx.r4.u64 = self;
  ctx.r3.u64 = LdW(base, kLibObj);
  G3_CALL(C::__imp__sub_8242C6D8(ctx, base, s));
  const u32 r27 = ctx.r3.u32;
  if (r27 != 0) {
    G3_ENTER_LOCK(depth, raised);
    (void)raised;
    u32 r10 = depth;
    const u32 node = LdW(base, r27 + 20u) + self;
    const u32 r9 = LdW(base, node);
    if (r9 != node) {
      const u32 n4 = LdW(base, node + 4u);
      G3_ST(StW(s, base, r9 + 4u, n4));
      const u32 r8 = LdW(base, node);
      const u32 r9b = LdW(base, node + 4u);
      G3_ST(StW(s, base, r9b, r8));
      G3_ST(StW(s, base, node + 4u, node));
      G3_ST(StW(s, base, node, node));
      r10 = LdW(base, kLock + 4u);
    }
    if (!LockLeaveWith<C>(ctx, base, s, r10) || s.Stopped()) [[unlikely]] return true;
  }
  ctx.r3.s64 = 0;
  G3_LEAVE();
  return true;
}
}
namespace n_8242CB88 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242CB88)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G3_ENTER(128);
  ctx.r4.u64 = self;
  ctx.r3.u64 = LdW(base, kLibObj);
  G3_CALL(C::__imp__sub_8242C6D8(ctx, base, s));
  const u32 r27 = ctx.r3.u32;
  if (r27 != 0) {
    G3_ENTER_LOCK(depth, raised);
    (void)depth; (void)raised;
    const u32 head = r27 + 12u;
    const u32 node = LdW(base, head + 8u) + self;
    G3_ST(StW(s, base, node, head));
    G3_ST(StW(s, base, node + 4u, LdW(base, head + 4u)));
    G3_ST(StW(s, base, head + 4u, node));
    G3_ST(StW(s, base, LdW(base, node + 4u), node));
    G3_LEAVE_LOCK();
  }
  ctx.r3.s64 = 0;
  G3_LEAVE();
  return true;
}
}

// sub_8242CAF0 (1 caller): GetSize(format*, out): sub_8242DBF8(descriptor, &local); on success *out = local + 20.
namespace n_8242CAF0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242CAF0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 out = ctx.r4.u32;
  G3_ENTER(144);
  G3_ST(StoreDesc(s, base, sp1, ctx.r3.u32));
  ctx.r4.s64 = int64_t(sp1) + 80;
  ctx.r3.s64 = int64_t(sp1) + 96;
  G3_CALL(C::sub_8242DBF8(ctx, base, s));
  if (ctx.r3.s32 >= 0) {
    ctx.r5.u64 = LdW(base, sp1 + 80u);
    ctx.r4.s64 = ctx.r5.s64 + 20;
    G3_ST(StW(s, base, out, ctx.r4.u32));
  }
  G3_LEAVE();
  return true;
}
}

// sub_8242CC78 (1 caller): Create(format*, out**): computes the size (sub_8242CAF0), obtains an allocator interface (sub_8242D1F8 with
// 0x60820006), allocates 72 bytes through its vtable slot 5, constructs (sub_8242E058 with 2, sets the vtable 0x820F2330, sub_8242C790), stores
// the object at *out on success (else releases it through vtable slot 3) and releases the interface (vtable slot 1).
namespace n_8242CC78 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242CC78)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 a3 = ctx.r3.u64;
  const u32 r28 = ctx.r4.u32;
  G3_ENTER(128);
  G3_ST(StWs(s, base, sp1 + 80u, 0));
  ctx.r4.s64 = int64_t(sp1) + 84;
  G3_CALL(C::__imp__sub_8242CAF0(ctx, base, s));
  if (ctx.r3.s32 >= 0) ctx.r4.u64 = u64(LdW(base, sp1 + 84u)) + 72u;
  else ctx.r4.u64 = LdW(base, sp1 + 84u);
  u64 r30 = ctx.r3.u64;
  if (ctx.r3.s32 >= 0) {
    ctx.r3.s64 = 1619132416;
    ctx.r5.s64 = int64_t(sp1) + 80;
    ctx.r3.u64 = ctx.r3.u64 | 6u;
    G3_CALL(C::__imp__sub_8242D1F8(ctx, base, s));
    r30 = ctx.r3.u64;
    if (ctx.r3.s32 >= 0) {
      ctx.r3.u64 = LdW(base, sp1 + 80u);
      ctx.r4.s64 = 72;
      const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 20u);
      G3_VCALL(fn);
      const u32 r31 = ctx.r3.u32;
      if (r31 == 0) {
        r30 = kEOutOfMemory;
      } else {
        ctx.r5.s64 = 2;
        ctx.r4.u64 = LdW(base, sp1 + 80u);
        G3_CALL(C::__imp__sub_8242E058(ctx, base, s));
        ctx.r4.u64 = a3;
        ctx.r3.u64 = r31;
        G3_ST(StW(s, base, r31, LA(-32241, 9008)));
        G3_CALL(C::__imp__sub_8242C790(ctx, base, s));
        r30 = ctx.r3.u64;
        if (ctx.r3.s32 >= 0) {
          G3_ST(StW(s, base, r28, r31));
        } else {
          ctx.r3.u64 = r31;
          const u32 fn2 = LdW(base, LdW(base, r31) + 12u);
          G3_VCALL(fn2);
        }
      }
    }
  }
  ctx.r3.u64 = LdW(base, sp1 + 80u);
  if (ctx.r3.u32 != 0) {
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 4u);
    G3_VCALL(fn);
  }
  ctx.r3.u64 = r30;
  G3_LEAVE();
  return true;
}
}

// sub_8242CD80: cursor (+16) += (r4 + 3) & ~3.
namespace n_8242CD80 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242CD80)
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

// sub_8242CD98: SetBuffer(this, size): zero when there is no source (+16 == 0); else +12 = r4 and the buffer at +24 is allocated
// (sub_82414D00 with the allocator object, +16, r4): 0 on success, E_OUTOFMEMORY otherwise.
namespace n_8242CD98 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242CD98)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G3_ENTER(96);
  ctx.r5.u64 = ctx.r4.u64;
  ctx.r4.u64 = LdW(base, self + 16u);
  if (ctx.r4.u32 == 0) { ctx.r3.s64 = 0; G3_RET(); }
  G3_ST(StW(s, base, self + 12u, ctx.r5.u32));
  ctx.r3.u64 = SX(kAllocObj);
  G3_CALL(C::__imp__sub_82414D00(ctx, base, s));
  G3_ST(StW(s, base, self + 24u, ctx.r3.u32));
  if (ctx.r3.u32 != 0) ctx.r3.s64 = 0; else ctx.r3.u64 = kEOutOfMemory;
  G3_LEAVE();
  return true;
}
}

// sub_8242CE80: buffer object destructor body: vtable words 0x820F2398 / 0x820F2384, frees the buffer at +24 (sub_82414D10: block, size
// = +12) and clears it, then the second vtable word = 0x820EF998.
namespace n_8242CE80 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242CE80)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G3_ENTER(96);
  ctx.r4.u64 = LdW(base, self + 24u);
  G3_ST(StW(s, base, self, LA(-32241, 9112)));
  G3_ST(StW(s, base, self + 4u, LA(-32241, 9092)));
  if (ctx.r4.u32 != 0) {
    ctx.r5.u64 = LdW(base, self + 12u);
    REX_DEAD_DEF(r3, ctx.r3.u64 = SX(kAllocObj));
    G3_CALL(C::__imp__sub_82414D10(ctx, base, s));
    G3_ST(StW(s, base, self + 24u, 0));
  }
  G3_ST(StW(s, base, self + 4u, LA(-32241, -1640)));
  G3_LEAVE();
  return true;
}
}

namespace n_8242CEF0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242CEF0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G3_TAIL_ADD(-4, __imp__sub_8242CF80)
}
// sub_8242CEF8: this->+16 - this->+20 (a 64-bit difference).
namespace n_8242CEF8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242CEF8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r11 = LdW(base, ctx.r3.u32 + 16u), r10 = LdW(base, ctx.r3.u32 + 20u);
  ctx.r3.u64 = r11 - r10;
  return true;
}
}
namespace n_8242CF08 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242CF08)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G3_TAIL_ADD(-4, __imp__sub_8242CFE0)
}
namespace n_8242CF10 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242CF10)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G3_TAIL_ADD(-4, __imp__sub_8242D058)
}

// sub_8242CF18: deleting thunk of the interface at +4 (this - 4 is the object): vtable[0](iface, 1), then the object block (this - 4,
// size = +8 of the interface) is freed (sub_82414D10) unless this - 4 is null.
namespace n_8242CF18 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242CF18)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G3_ENTER(112);
  const u32 vt = LdW(base, ctx.r3.u32);
  const u64 r31 = ctx.r3.u64 + u64(int64_t(-4));
  const u64 r30 = LdW(base, ctx.r3.u32 + 8u);
  ctx.r4.s64 = 1;
  const u32 fn = LdW(base, vt);
  G3_VCALL(fn);
  if (u32(r31) != 0) {
    ctx.r5.u64 = r30;
    ctx.r3.u64 = SX(kAllocObj);
    ctx.r4.u64 = r31;
    G3_CALL(C::__imp__sub_82414D10(ctx, base, s));
  }
  G3_LEAVE();
  return true;
}
}

// sub_8242CF80 / 8242CFE0: deleting destructors: 8242CE80 (after the vtable words 0x820F2398 / 0x820F23B0 for CFE0), then the block is freed
// (sub_82414D10 with size 0x60820000 / 1) when bit 0 of r4 is set; returns the object.
namespace n_8242CF80 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242CF80)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r31 = ctx.r3.u64, r30 = ctx.r4.u64;
  G3_ENTER(112);
  G3_CALL(C::__imp__sub_8242CE80(ctx, base, s));
  if ((u32(r30) & 1u) != 0) {
    ctx.r5.s64 = 1619132416;
    REX_DEAD_DEF(r3, ctx.r3.u64 = SX(kAllocObj));
    ctx.r4.u64 = r31;
    G3_CALL(C::__imp__sub_82414D10(ctx, base, s));
  }
  ctx.r3.u64 = r31;
  G3_LEAVE();
  return true;
}
}
namespace n_8242CFE0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242CFE0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r31 = ctx.r3.u64, r30 = ctx.r4.u64;
  G3_ENTER(112);
  G3_ST(StW(s, base, u32(r31), LA(-32241, 9112)));
  G3_ST(StW(s, base, u32(r31) + 4u, LA(-32241, 9136)));
  G3_CALL(C::__imp__sub_8242CE80(ctx, base, s));
  if ((u32(r30) & 1u) != 0) {
    ctx.r5.s64 = 1;
    REX_DEAD_DEF(r3, ctx.r3.u64 = SX(kAllocObj));
    ctx.r4.u64 = r31;
    G3_CALL(C::__imp__sub_82414D10(ctx, base, s));
  }
  ctx.r3.u64 = r31;
  G3_LEAVE();
  return true;
}
}
// sub_8242D058: constructor: vtable words 0x820F2398 / 0x820F23C4, +24 = 0, then 8242CE80's ... (sub_8242CE80(this)); returns this.
namespace n_8242D058 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242D058)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r31 = ctx.r3.u64;
  G3_ENTER(96);
  G3_ST(StW(s, base, u32(r31), LA(-32241, 9112)));
  G3_ST(StW(s, base, u32(r31) + 4u, LA(-32241, 9156)));
  G3_ST(StW(s, base, u32(r31) + 24u, 0));
  G3_CALL(C::__imp__sub_8242CE80(ctx, base, s));
  ctx.r3.u64 = r31;
  G3_LEAVE();
  return true;
}
}

// sub_8242D0A8: CreateBuffer(out): a 28-byte reference-counted object from the allocator (sub_82414D00 28, 1): count 1 at +8, vtable words
// 0x820F2398 / 0x820F23B0, fields +12..+24 zero; *out = it. E_OUTOFMEMORY when the allocation fails.
namespace n_8242D0A8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242D0A8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r31 = ctx.r3.u32;
  G3_ENTER(96);
  ctx.r3.u64 = SX(kAllocObj);
  ctx.r5.s64 = 1; ctx.r4.s64 = 28;
  G3_CALL(C::__imp__sub_82414D00(ctx, base, s));
  const u32 r11 = ctx.r3.u32;
  if (r11 == 0) {
    ctx.r3.u64 = kEOutOfMemory;
  } else {
    G3_ST(StW(s, base, r11 + 8u, 1));
    G3_ST(StW(s, base, r11 + 4u, LA(-32241, -1640)));
    G3_ST(StW(s, base, r11, LA(-32241, 9112)));
    G3_ST(StW(s, base, r11 + 4u, LA(-32241, 9136)));
    ctx.r3.s64 = 0;
    G3_ST(StW(s, base, r11 + 12u, 0));
    G3_ST(StW(s, base, r11 + 16u, 0));
    G3_ST(StW(s, base, r11 + 20u, 0));
    G3_ST(StW(s, base, r11 + 24u, 0));
    G3_ST(StW(s, base, r31, r11));
  }
  G3_LEAVE();
  return true;
}
}
// sub_8242D158: CreateBuffer(r3 = a, r4 = size, r5 = out): an object of 28 + size bytes (sub_82414D00 with r5 = a), count 1, vtables 0x820F2398 / 0x820F23C4,
// +12 = a, +16 = size, +20 = 0, +24 = the data (object + 28); *out = it.
namespace n_8242D158 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242D158)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r31 = ctx.r3.u64, r30 = ctx.r4.u64;
  const u32 r29 = ctx.r5.u32;
  G3_ENTER(112);
  ctx.r3.u64 = SX(kAllocObj);
  ctx.r5.u64 = r31;
  ctx.r4.s64 = int64_t(r30) + 28;
  G3_CALL(C::__imp__sub_82414D00(ctx, base, s));
  const u32 r11 = ctx.r3.u32;
  if (r11 == 0) {
    ctx.r3.u64 = kEOutOfMemory;
  } else {
    G3_ST(StW(s, base, r11 + 4u, LA(-32241, -1640)));
    G3_ST(StW(s, base, r11 + 8u, 1));
    ctx.r3.s64 = 0;
    G3_ST(StW(s, base, r11, LA(-32241, 9112)));
    G3_ST(StW(s, base, r11 + 4u, LA(-32241, 9156)));
    G3_ST(StW(s, base, r11 + 12u, u32(r31)));
    G3_ST(StW(s, base, r11 + 20u, 0));
    G3_ST(StW(s, base, r11 + 16u, u32(r30)));
    G3_ST(StW(s, base, r11 + 24u, r11 + 28u));
    G3_ST(StW(s, base, r29, r11));
  }
  G3_LEAVE();
  return true;
}
}

// sub_8242D1F8 (4 callers): GetOrCreateAllocator(r3 = tag, r4 = config*, r5 = out**): when *out is null the object is made (sub_8242D158 with
// config, else sub_8242D0A8) and stored; when it exists it gets vtable slot 0 (this), slot 2 (this, config) and slot 3 (this, tag).
namespace n_8242D1F8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242D1F8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r29 = ctx.r3.u64, r30 = ctx.r4.u64;
  const u32 r28 = ctx.r5.u32;
  G3_ENTER(128);
  const u32 r31 = LdW(base, r28);
  if (r31 == 0) {
    G3_ST(StWs(s, base, sp1 + 80u, 0));
    if (u32(r30) != 0) {
      ctx.r5.s64 = int64_t(sp1) + 80;
      G3_CALL(C::__imp__sub_8242D158(ctx, base, s));
    } else {
      ctx.r3.s64 = int64_t(sp1) + 80;
      G3_CALL(C::__imp__sub_8242D0A8(ctx, base, s));
    }
    if (ctx.r3.s32 >= 0) {
      G3_ST(StW(s, base, r28, LdW(base, sp1 + 80u)));
    }
    G3_LEAVE();
    return true;
  }
  ctx.r3.u64 = r31;
  { const u32 fn = LdW(base, LdW(base, r31)); G3_VCALL(fn); }
  ctx.r4.u64 = r30; ctx.r3.u64 = r31;
  { const u32 fn = LdW(base, LdW(base, r31) + 8u); G3_VCALL(fn); }
  ctx.r4.u64 = r29; ctx.r3.u64 = r31;
  { const u32 fn = LdW(base, LdW(base, r31) + 12u); G3_VCALL(fn); }
  G3_LEAVE();
  return true;
}
}

// sub_8242D2A8: constructor: sub_8242E058(this); vtable word = 0x820F23D8; returns this.
namespace n_8242D2A8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242D2A8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r31 = ctx.r3.u64;
  G3_ENTER(96);
  G3_CALL(C::__imp__sub_8242E058(ctx, base, s));
  ctx.r3.u64 = r31;
  G3_ST(StW(s, base, u32(r31), LA(-32241, 9176)));
  G3_LEAVE();
  return true;
}
}

// sub_8242D2E8: sub_8242DBE0(this); then this->vtable[9](this, r5).
namespace n_8242D2E8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242D2E8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r31 = ctx.r3.u64, r30 = ctx.r5.u64;
  G3_ENTER(112);
  G3_CALL(C::__imp__sub_8242DBE0(ctx, base, s));
  ctx.r4.u64 = r30;
  ctx.r3.u64 = r31;
  const u32 fn = LdW(base, LdW(base, u32(r31)) + 36u);
  G3_VCALL(fn);
  G3_LEAVE();
  return true;
}
}

// sub_8242D338: GetSize(this, out): sub_8242DBF8(this, &local84); then a query record {1, .., byte +25 of this, ..} goes to sub_8241C348(the
// object at (*0x82949CA0 + 20), record, &local80); on success *out = byte(+24) * local80 + local84 + 12 * byte(+24) .
namespace n_8242D338 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242D338)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r30 = ctx.r4.u32, r31 = ctx.r3.u32;
  G3_ENTER(144);
  ctx.r4.s64 = int64_t(sp1) + 84;
  G3_CALL(C::sub_8242DBF8(ctx, base, s));
  if (ctx.r3.s32 >= 0) {
    ctx.r5.s64 = int64_t(sp1) + 80;
    ctx.r4.s64 = int64_t(sp1) + 96;
    G3_ST(StD(s, base, sp1 + 96u, 0));
    G3_ST(StD(s, base, sp1 + 104u, 0));
    G3_ST(StWs(s, base, sp1 + 100u, 0));
    G3_ST(StBs(s, base, sp1 + 105u, 0));
    const u32 r10 = LdB(base, r31 + 25u);
    G3_ST(StBs(s, base, sp1 + 96u, 1));
    G3_ST(StBs(s, base, sp1 + 104u, r10));
    ctx.r3.u64 = LdW(base, LdW(base, kLibObj) + 20u);
    G3_CALL(C::sub_8241C348(ctx, base, s));
    if (ctx.r3.s32 >= 0) {
      const u32 r11 = LdB(base, r31 + 24u);
      const u32 r8 = LdW(base, sp1 + 80u), r6 = LdW(base, sp1 + 84u);
      const u64 prod = u64(int64_t(int32_t(r11)) * int64_t(int32_t(r8)));
      const u64 sum = prod + u64(r6);
      const u64 r7 = u64(r11) + u64(r11 << 1);
      const u64 res = u64(u32(u32(r7) << 2)) + sum;
      G3_ST(StW(s, base, r30, u32(res)));
    }
  }
  G3_LEAVE();
  return true;
}
}

// sub_8242D3F0 (2 callers): Init(this, config*): byte +68 = config byte +24; sub_8242E980(this, config); allocates 12 bytes per sub-entry
// (vtable slot 5 of the object at +8), stores the array at +72 (E_OUTOFMEMORY when null), builds a record {1, this, config byte +25}
// and calls sub_8242DDA8(this, entry + 4, record, 255) for each entry; then this->vtable[9](this, config word +28).
namespace n_8242D3F0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242D3F0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r28 = ctx.r4.u32, r31 = ctx.r3.u32;
  G3_ENTER(144);
  G3_ST(StB(s, base, r31 + 68u, LdB(base, r28 + 24u)));
  G3_CALL(C::sub_8242E980(ctx, base, s));
  if (ctx.r3.s32 < 0) G3_RET();
  const u32 cnt = LdB(base, r31 + 68u);
  if (cnt != 0) {
    ctx.r3.u64 = LdW(base, r31 + 8u);
    ctx.r4.u64 = u64(u32((cnt + cnt * 2u) << 2));
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 20u);
    G3_VCALL(fn);
    G3_ST(StW(s, base, r31 + 72u, ctx.r3.u32));
    if (ctx.r3.u32 == 0) { ctx.r3.u64 = kEOutOfMemory; G3_RET(); }
    ctx.r3.s64 = 0;
  }
  const u32 n2 = LdB(base, r31 + 68u);
  if (n2 != 0) {
    G3_ST(StD(s, base, sp1 + 80u, 0));
    G3_ST(StD(s, base, sp1 + 88u, 0));
    G3_ST(StBs(s, base, sp1 + 88u, LdB(base, r28 + 25u)));
    G3_ST(StBs(s, base, sp1 + 80u, 1));
    G3_ST(StWs(s, base, sp1 + 84u, r31));
    G3_ST(StBs(s, base, sp1 + 89u, 0));
    u32 i = 0, off = 0;
    for (;;) {
      if (ctx.r3.s32 < 0) G3_RET();
      ctx.r6.s64 = 255;
      ctx.r5.s64 = int64_t(sp1) + 80;
      ctx.r3.u64 = r31;
      ctx.r4.u64 = u64(LdW(base, r31 + 72u)) + off + 4u;
      G3_CALL(C::__imp__sub_8242DDA8(ctx, base, s));
      ++i; off += 12u;
      if (!(i < LdB(base, r31 + 68u))) break;
    }
  }
  if (ctx.r3.s32 < 0) G3_RET();
  ctx.r3.u64 = r31;
  ctx.r4.u64 = LdW(base, r28 + 28u);
  const u32 fn = LdW(base, LdW(base, r31) + 36u);
  G3_VCALL(fn);
  G3_LEAVE();
  return true;
}
}

// sub_8242D508 (2 callers): ResolveEntry(this, desc*, out*): desc (or the default descriptor 0x820E82D8 when null) names an interface
// (word 0, else the library object's word +24), stored at *out and AddRef'd (vtable slot 1); the argument for the set call is desc word +4, else
// computed: the interface's vtable slot 16 fills a record at the stack, then sub_824149C0(byte +53 of this, record byte 1, &local88);
// finally the object at out +4 gets vtable slot 10 (this, argument).
namespace n_8242D508 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242D508)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r29 = ctx.r3.u32, r31 = ctx.r5.u32;
  u32 r30 = ctx.r4.u32;
  G3_ENTER(128);
  if (r30 == 0) r30 = LA(-32241, -32040);
  u32 r11 = LdW(base, r30);
  if (r11 == 0) r11 = LdW(base, LdW(base, kLibObj) + 24u);
  ctx.r3.u64 = r11;
  G3_ST(StW(s, base, r31, r11));
  { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 4u); G3_VCALL(fn); }
  r11 = LdW(base, r30 + 4u);
  if (r11 != 0) {
    ctx.r4.u64 = r11;
  } else {
    ctx.r3.u64 = LdW(base, r31);
    ctx.r4.s64 = int64_t(sp1) + 80;
    { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 64u); G3_VCALL(fn); }
    if (ctx.r3.s32 < 0) G3_RET();
    ctx.r5.s64 = int64_t(sp1) + 88;
    ctx.r4.u64 = LdB(base, sp1 + 81u);
    ctx.r3.u64 = LdB(base, r29 + 53u);
    G3_CALL(C::__imp__sub_824149C0(ctx, base, s));
    ctx.r4.u64 = ctx.r3.u64;
  }
  r11 = LdW(base, r31 + 4u);
  ctx.r3.u64 = r11;
  { const u32 fn = LdW(base, LdW(base, r11) + 40u); G3_VCALL(fn); }
  G3_LEAVE();
  return true;
}
}

// sub_8242D5C8 (2 callers): every sub-entry's object (word 0 of each 12-byte entry at +72, count byte +69) is released through vtable slot 2;
// then the count byte is cleared.
namespace n_8242D5C8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242D5C8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r29 = ctx.r3.u32;
  G3_ENTER(128);
  if (LdB(base, r29 + 69u) != 0) {
    u32 i = 0, off = 0;
    for (;;) {
      ctx.r3.u64 = LdW(base, LdW(base, r29 + 72u) + off);
      const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 8u);
      G3_VCALL(fn);
      ++i; off += 12u;
      if (!(i < LdB(base, r29 + 69u))) break;
    }
  }
  G3_ST(StB(s, base, r29 + 69u, 0));
  G3_LEAVE();
  return true;
}
}

// sub_8242D6B0 (3 callers): destructor: vtable word 0x820F23D8, sub_8242E558(this, 1, 0), sub_8242D5C8(this), the objects at word +4 of each
// 12-byte entry (count byte +68) released (vtable slot 1) and cleared, then sub_8242DCE0(this).
namespace n_8242D6B0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242D6B0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r31 = ctx.r3.u32;
  G3_ENTER(128);
  G3_ST(StW(s, base, r31, LA(-32241, 9176)));
  ctx.r5.s64 = 0; ctx.r4.s64 = 1;
  G3_CALL(C::sub_8242E558(ctx, base, s));
  ctx.r3.u64 = r31;
  G3_CALL(C::__imp__sub_8242D5C8(ctx, base, s));
  if (LdB(base, r31 + 68u) != 0) {
    u32 i = 0, off = 0;
    for (;;) {
      const u32 e = LdW(base, r31 + 72u) + off;
      const u32 r10 = LdW(base, e + 4u);
      if (r10 != 0) {
        ctx.r3.u64 = r10;
        const u32 fn = LdW(base, LdW(base, r10) + 4u);
        G3_VCALL(fn);
        G3_ST(StW(s, base, LdW(base, r31 + 72u) + off + 4u, 0));
      }
      ++i; off += 12u;
      if (!(i < LdB(base, r31 + 68u))) break;
    }
  }
  ctx.r3.u64 = r31;
  G3_CALL(C::sub_8242DCE0(ctx, base, s));
  G3_LEAVE();
  return true;
}
}

// sub_8242D750 (1 caller): SetEntries(this, list*): releases the old (sub_8242D5C8); for each of the list's records (byte count at +0, 8-byte
// records at *(list+4)) sub_8242D508(this, record, entry) until a negative result, then the live count byte +69 = the list's count; with no
// list and a non-zero +68 the single default entry (sub_8242D508(this, 0, +72)) and +69 = 1.
namespace n_8242D750 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242D750)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r28 = ctx.r3.u32, r27 = ctx.r4.u32;
  G3_ENTER(144);
  u64 r26 = 0;
  G3_CALL(C::__imp__sub_8242D5C8(ctx, base, s));
  if (r27 != 0) {
    if (LdB(base, r27) != 0) {
      u32 i = 0, o30 = 0, o31 = 0;
      for (;;) {
        if (s32(r26) < 0) { ctx.r3.u64 = r26; G3_LEAVE(); return true; }
        ctx.r3.u64 = r28;
        ctx.r5.u64 = u64(LdW(base, r28 + 72u)) + o31;
        ctx.r4.u64 = u64(LdW(base, r27 + 4u)) + o30;
        G3_CALL(C::sub_8242D508(ctx, base, s));
        ++i; r26 = ctx.r3.u64; o31 += 12u; o30 += 8u;
        if (!(i < LdB(base, r27))) break;
      }
      if (s32(r26) < 0) { ctx.r3.u64 = r26; G3_LEAVE(); return true; }
    }
    G3_ST(StB(s, base, r28 + 69u, LdB(base, r27)));
    ctx.r3.u64 = r26;
    G3_LEAVE();
    return true;
  }
  if (LdB(base, r28 + 68u) == 0) { ctx.r3.u64 = r26; G3_LEAVE(); return true; }
  ctx.r4.s64 = 0;
  ctx.r5.u64 = LdW(base, r28 + 72u);
  ctx.r3.u64 = r28;
  G3_CALL(C::sub_8242D508(ctx, base, s));
  if (ctx.r3.s32 < 0) G3_RET();
  G3_ST(StB(s, base, r28 + 69u, 1));
  G3_LEAVE();
  return true;
}
}

// ---------------------------------------------------------------------------------------------------------------------
// The submix object family, continued (0x8242D890..0x8242E000).
// ---------------------------------------------------------------------------------------------------------------------

// sub_8242D890: Detach(this): obj = sub_8242C6D8(*0x82949CA0, this); when it exists the list node (obj+20) + this is unlinked under the
// spin lock (as 8242C9F0); then each sub-entry's object (word 0 of the 12-byte entries at +72, count byte +69) has its reference count at +40
// decremented and, at zero, vtable slot 15 (offset 60) called with (obj, 0, 0); stops at the first negative result of a call.
namespace n_8242D890 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242D890)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r27 = ctx.r3.u32;
  G3_ENTER(128);
  ctx.r4.u64 = r27;
  ctx.r3.u64 = LdW(base, kLibObj);
  G3_CALL(C::__imp__sub_8242C6D8(ctx, base, s));
  const u32 r28 = ctx.r3.u32;
  if (r28 != 0) {
    G3_ENTER_LOCK(depth, raised);
    (void)raised;
    u32 r10 = depth;
    const u32 node = LdW(base, r28 + 20u) + r27;
    const u32 r9 = LdW(base, node);
    if (r9 != node) {
      const u32 n4 = LdW(base, node + 4u);
      G3_ST(StW(s, base, r9 + 4u, n4));
      const u32 r8 = LdW(base, node);
      const u32 r9b = LdW(base, node + 4u);
      G3_ST(StW(s, base, r9b, r8));
      G3_ST(StW(s, base, node + 4u, node));
      G3_ST(StW(s, base, node, node));
      r10 = LdW(base, kLock + 4u);
    }
    if (!LockLeaveWith<C>(ctx, base, s, r10) || s.Stopped()) [[unlikely]] return true;
  }
  ctx.r3.s64 = 0;
  if (LdB(base, r27 + 69u) != 0) {
    u32 i = 0, off = 0;
    for (;;) {
      if (ctx.r3.s32 < 0) break;
      ctx.r3.u64 = LdW(base, LdW(base, r27 + 72u) + off);
      const u32 obj = ctx.r3.u32;
      const u32 cnt = LdW(base, obj + 40u) - 1u;
      G3_ST(StW(s, base, obj + 40u, cnt));
      if (cnt == 0) {
        ctx.r5.s64 = 0; ctx.r4.s64 = 0;
        const u32 fn = LdW(base, LdW(base, obj) + 60u);
        G3_VCALL(fn);
      } else {
        ctx.r3.s64 = 0;
      }
      ++i; off += 12u;
      if (!(i < LdB(base, r27 + 69u))) break;
    }
  }
  G3_LEAVE();
  return true;
}
}

// sub_8242D9F8: deleting destructor: sub_8242D6B0(this); when bit 0 of r4 is set the block is freed (sub_82414D10, size 0x60820000); returns this.
namespace n_8242D9F8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242D9F8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r31 = ctx.r3.u64, r30 = ctx.r4.u64;
  G3_ENTER(112);
  G3_CALL(C::__imp__sub_8242D6B0(ctx, base, s));
  if ((u32(r30) & 1u) != 0) {
    ctx.r5.s64 = 1619132416;
    REX_DEAD_DEF(r3, ctx.r3.u64 = SX(kAllocObj));
    ctx.r4.u64 = r31;
    G3_CALL(C::__imp__sub_82414D10(ctx, base, s));
  }
  ctx.r3.u64 = r31;
  G3_LEAVE();
  return true;
}
}

// sub_8242DA58: Start(this): every sub-entry's object (+72 array, count byte +69) has its count at +40 incremented and vtable slot 14 called;
// stops at a negative result. Then the object's vtable slot 13 fills a record (first byte selects the list head: 0 -> *0x82949CA0 + 40,
// 1 -> table(+64) + 24 * byte(+76)), and this entry is put on that list under the spin lock (as 8242CB88). Returns the last result (0 at the end).
namespace n_8242DA58 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242DA58)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r29 = ctx.r3.u32;
  G3_ENTER(144);
  ctx.r3.s64 = 0;
  if (LdB(base, r29 + 69u) != 0) {
    u32 i = 0, off = 0;
    for (;;) {
      if (ctx.r3.s32 < 0) G3_RET();
      ctx.r3.u64 = LdW(base, LdW(base, r29 + 72u) + off);
      const u32 obj = ctx.r3.u32;
      G3_ST(StW(s, base, obj + 40u, LdW(base, obj + 40u) + 1u));
      const u32 fn = LdW(base, LdW(base, obj) + 56u);
      G3_VCALL(fn);
      ++i; off += 12u;
      if (!(i < LdB(base, r29 + 69u))) break;
    }
    if (ctx.r3.s32 < 0) G3_RET();
  }
  const u32 lib = LdW(base, kLibObj);
  ctx.r4.s64 = int64_t(sp1) + 80;
  ctx.r3.u64 = r29;
  {
    const u32 fn = LdW(base, LdW(base, r29) + 52u);
    G3_VCALL(fn);
  }
  const u32 k = LdB(base, sp1 + 80u);
  u64 r28;
  if (k < 1u) {
    r28 = u64(lib) + 40u;
  } else if (k != 1u) {
    ctx.r3.s64 = 0; G3_RET();
  } else {
    const u32 b = LdB(base, r29 + 76u);
    r28 = u64(((b * 3u) << 3)) + LdW(base, lib + 64u);
  }
  if (u32(r28) != 0) {
    G3_ENTER_LOCK(depth, raised);
    (void)depth; (void)raised;
    const u32 head = u32(r28) + 12u;
    const u32 node = LdW(base, head + 8u) + r29;
    G3_ST(StW(s, base, node, head));
    G3_ST(StW(s, base, node + 4u, LdW(base, head + 4u)));
    G3_ST(StW(s, base, head + 4u, node));
    G3_ST(StW(s, base, LdW(base, node + 4u), node));
    G3_LEAVE_LOCK();
  }
  ctx.r3.s64 = 0;
  G3_LEAVE();
  return true;
}
}

// sub_8242DBE0: copy of two words: *(this + 52) = r4[0], *(this + 56) = r4[1].
namespace n_8242DBE0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242DBE0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 src = ctx.r4.u32, dst = u32(ctx.r3.s64 + 52);
  const u32 w0 = LdW(base, src);
  G3_ST(StW(s, base, dst, w0));
  const u32 w1 = LdW(base, src + 4u);
  G3_ST(StW(s, base, dst + 4u, w1));
  return true;
}
}

// sub_8242DBF8: GetByteSize(this, out*): the format descriptor of the object (+12 == 0: a 24-byte descriptor {0, byte +1, 48000} goes to
// sub_824148D8 which returns the size in a local) plus, for the list at +8 (byte count at its +0, word table at its +4), the size of each
// element (sub_8241C348 with the library's object at +20); *out = 8 * count + the sum.
namespace n_8242DBF8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242DBF8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r28 = ctx.r3.u32, r26 = ctx.r4.u32;
  G3_ENTER(176);
  u64 r29 = 0;
  u32 r30 = 0, r31 = 0;
  ctx.r3.s64 = 0;
  if (LdW(base, r28 + 12u) == 0) {
    const u32 b1 = LdB(base, r28 + 1u);
    ctx.r4.s64 = int64_t(sp1) + 80;
    ctx.r3.s64 = int64_t(sp1) + 96;
    G3_ST(StD(s, base, sp1 + 96u, 0));
    G3_ST(StD(s, base, sp1 + 104u, 0));
    G3_ST(StW(s, base, sp1 + 112u, 0));
    G3_ST(StBs(s, base, sp1 + 100u, 0));
    G3_ST(StBs(s, base, sp1 + 101u, b1));
    G3_ST(StWs(s, base, sp1 + 104u, 48000u));
    G3_ST(StBs(s, base, sp1 + 96u, 0));
    G3_CALL(C::__imp__sub_824148D8(ctx, base, s));
    if (ctx.r3.s32 < 0) G3_RET();
    r29 = LdW(base, sp1 + 80u);
  }
  u32 r11 = LdW(base, r28 + 8u);
  if (r11 != 0 && LdB(base, r11) != 0) {
    for (;;) {
      const u32 r6 = LdW(base, r11 + 4u);
      ctx.r5.s64 = int64_t(sp1) + 80;
      ctx.r4.u64 = LdW(base, r6 + r31);
      ctx.r3.u64 = LdW(base, LdW(base, kLibObj) + 20u);
      G3_CALL(C::sub_8241C348(ctx, base, s));
      if (ctx.r3.s32 < 0) G3_RET();
      r11 = LdW(base, r28 + 8u);
      ++r30;
      r29 = u64(LdW(base, sp1 + 80u)) + r29;
      r31 += 4u;
      if (!(r30 < LdB(base, r11))) break;
    }
  }
  G3_ST(StW(s, base, r26, u32(u64(r30 << 3) + r29)));
  G3_LEAVE();
  return true;
}
}

// sub_8242DCE0: destructor body of the entry table object: vtable word 0x820F2430, every non-null object of the 8-byte records at +36 (count byte +60)
// released through vtable slot 1 and the record cleared, the object at +32 released (sub_824145F0) and cleared, the object at +8 released (slot 1)
// and cleared, vtable word 0x820EF998.
namespace n_8242DCE0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242DCE0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r31 = ctx.r3.u32;
  G3_ENTER(128);
  G3_ST(StW(s, base, r31, LA(-32241, 9264)));
  if (LdB(base, r31 + 60u) != 0) {
    u32 r29 = 0;
    for (;;) {
      const u32 r30 = r29 << 3;
      const u32 r11 = LdW(base, r30 + LdW(base, r31 + 36u));
      if (r11 != 0) {
        ctx.r3.u64 = r11;
        const u32 fn = LdW(base, LdW(base, r11) + 4u);
        G3_VCALL(fn);
        G3_ST(StW(s, base, r30 + LdW(base, r31 + 36u), 0));
      }
      r29 = (r29 + 1u) & 0xFFu;
      if (!(r29 < LdB(base, r31 + 60u))) break;
    }
  }
  ctx.r3.u64 = LdW(base, r31 + 32u);
  if (ctx.r3.u32 != 0) {
    G3_CALL(C::sub_824145F0(ctx, base, s));
    G3_ST(StW(s, base, r31 + 32u, 0));
  }
  ctx.r3.u64 = LdW(base, r31 + 8u);
  G3_ST(StW(s, base, r31, LA(-32241, 3012)));
  if (ctx.r3.u32 != 0) {
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 4u);
    G3_VCALL(fn);
    G3_ST(StW(s, base, r31 + 8u, 0));
  }
  G3_ST(StW(s, base, r31, LA(-32241, -1640)));
  G3_LEAVE();
  return true;
}
}

// sub_8242DDA8: SetupEntry(this, entry*, record*, value): sub_8241C368(the library's object at +20, record, this->+8, entry); then the object at
// entry word 0 fills a record (vtable slot 2); entry bytes +4 = value, +5 = 1, +6 = record byte 0; the object's halfword +62 grows to the record's
// halfword at +2 when that is larger.
namespace n_8242DDA8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242DDA8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r30 = ctx.r3.u32, r31 = ctx.r4.u32;
  const u64 r29 = ctx.r6.u64;
  G3_ENTER(128);
  ctx.r4.u64 = ctx.r5.u64;
  ctx.r6.u64 = r31;
  ctx.r5.u64 = LdW(base, r30 + 8u);
  ctx.r3.u64 = LdW(base, LdW(base, kLibObj) + 20u);
  G3_CALL(C::sub_8241C368(ctx, base, s));
  if (ctx.r3.s32 >= 0) {
    ctx.r3.u64 = LdW(base, r31);
    ctx.r4.s64 = int64_t(sp1) + 80;
    { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 8u); G3_VCALL(fn); }
    if (ctx.r3.s32 >= 0) {
      const u32 r8 = LdB(base, sp1 + 80u), r11 = LdH(base, sp1 + 82u);
      G3_ST(StB(s, base, r31 + 4u, u32(r29)));
      G3_ST(StB(s, base, r31 + 5u, 1u));
      G3_ST(StB(s, base, r31 + 6u, r8));
      if (r11 > LdH(base, r30 + 62u)) { G3_ST(StH(s, base, r30 + 62u, r11)); }
    }
  }
  G3_LEAVE();
  return true;
}
}

// sub_8242DE38: SetEntryX(this, index (byte), r5, r6, r7): the DEB0 pattern through vtable slot 3 (offset 12): (obj, r5, r6, r7).
namespace n_8242DE38 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242DE38)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const u32 idx = ctx.r4.u32 & 0xFFu;
  G3_ENTER(96);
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
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 12u);
    G3_VCALL(fn);
  }
  G3_LEAVE();
  return true;
}
}

// sub_8242DF28: GetEntryByte5(this, index (byte), out*): *out = byte 5 of the 8-byte record [index] of the table at +36; returns 0. An index
// at or above the count byte (+60) makes the original fall through with r3 = E_INVALIDARG into a load through r3 + 36 (the original has no
// return there): declined.
namespace n_8242DF28 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242DF28)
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
// sub_8242DF60: SetEntryByte5(this, index (byte), value): byte 5 of the 8-byte record [index] = r5; returns 0 (declined for a bad index as DF28).
namespace n_8242DF60 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242DF60)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, idx = ctx.r4.u32 & 0xFFu;
  if (!(idx < LdB(base, self + 60u))) return false;
  const u32 e = (idx << 3) + LdW(base, self + 36u);
  G3_ST(StB(s, base, e + 5u, ctx.r5.u32));
  ctx.r3.s64 = 0;
  return true;
}
}

// sub_8242DF98: Tick(this): word +32 goes to [sp+84]; the callback at +44 (if any) is called with a record {+48} at [sp+80]; when bit 2 of the byte at
// +61 is set a halfword counter at +64 counts down: at zero vtable slot 15 (offset 60) is called with (this, 1, 1), else (and when the bit is
// clear) vtable slot 20 (offset 80) with (this, &[sp+84]).
namespace n_8242DF98 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242DF98)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r31 = ctx.r3.u32;
  G3_ENTER(112);
  const u32 r10 = LdW(base, r31 + 32u), r11 = LdW(base, r31 + 44u);
  G3_ST(StWs(s, base, sp1 + 84u, r10));
  if (r11 != 0) {
    const u32 r9 = LdW(base, r31 + 48u);
    ctx.r3.s64 = int64_t(sp1) + 80;
    G3_ST(StWs(s, base, sp1 + 80u, r9));
    G3_VCALL(r11);
  }
  if ((LdB(base, r31 + 61u) & 4u) != 0) {
    const u32 h = LdH(base, r31 + 64u);
    if (h == 0) {
      ctx.r5.s64 = 1; ctx.r4.s64 = 1; ctx.r3.u64 = r31;
      const u32 fn = LdW(base, LdW(base, r31) + 60u);
      G3_VCALL(fn);
      G3_LEAVE();
      return true;
    }
    G3_ST(StH(s, base, r31 + 64u, h - 1u));
  }
  ctx.r4.s64 = int64_t(sp1) + 84;
  ctx.r3.u64 = r31;
  const u32 fn = LdW(base, LdW(base, r31) + 80u);
  G3_VCALL(fn);
  G3_LEAVE();
  return true;
}
}

// sub_8242E058: constructor of the entry table object: +8 = r4 (an object, AddRef'd through its vtable slot 0 when not null), vtable word 0x820F2430,
// count 1 at +4, byte +12 = r5, the two empty list heads at +16 and +24 (each points at itself), +40 = 0.
namespace n_8242E058 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242E058)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r31 = ctx.r3.u32, r4 = ctx.r4.u32;
  const u64 r30 = ctx.r5.u64;
  G3_ENTER(112);
  G3_ST(StW(s, base, r31 + 8u, r4));
  G3_ST(StW(s, base, r31, LA(-32241, 3012)));
  G3_ST(StW(s, base, r31 + 4u, 1u));
  if (r4 != 0) {
    ctx.r3.u64 = r4;
    const u32 fn = LdW(base, LdW(base, r4));
    G3_VCALL(fn);
  }
  G3_ST(StB(s, base, r31 + 12u, u32(r30)));
  REX_DEAD_DEF(r3, ctx.r3.u64 = r31);
  G3_ST(StW(s, base, r31, LA(-32241, 9264)));
  G3_ST(StW(s, base, r31 + 16u, r31 + 16u));
  G3_ST(StW(s, base, r31 + 20u, r31 + 16u));
  G3_ST(StW(s, base, r31 + 24u, r31 + 24u));
  G3_ST(StW(s, base, r31 + 28u, r31 + 24u));
  G3_ST(StW(s, base, r31 + 40u, 0));
  G3_LEAVE();
  return true;
}
}

// sub_8242E0F8: deleting destructor: sub_8242DCE0(this); with bit 0 of r4 the block is freed (sub_82414D10, size 0x60820000); returns this.
namespace n_8242E0F8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242E0F8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r31 = ctx.r3.u64, r30 = ctx.r4.u64;
  G3_ENTER(112);
  G3_CALL(C::sub_8242DCE0(ctx, base, s));
  if ((u32(r30) & 1u) != 0) {
    ctx.r5.s64 = 1619132416;
    REX_DEAD_DEF(r3, ctx.r3.u64 = SX(kAllocObj));
    ctx.r4.u64 = r31;
    G3_CALL(C::__imp__sub_82414D10(ctx, base, s));
  }
  ctx.r3.u64 = r31;
  G3_LEAVE();
  return true;
}
}

// sub_8242E158: SetupEntries(this, list*): for each element (byte count at list +0, a word table at +4) the entry of the 8-byte table at +36 is set up
// (sub_8241C368(library object +20, element, this->+8, entry), then vtable slot 2 of the entry's object fills a record and the entry bytes
// +4 = index, +5 = 1, +6 = record byte 0; the halfword +62 grows to the record's halfword +2), stopping at a negative result.
namespace n_8242E158 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242E158)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r27 = ctx.r4.u32, r28 = ctx.r3.u32;
  G3_ENTER(160);
  ctx.r3.s64 = 0;
  u32 r29 = 0;
  if (LdB(base, r27) != 0) {
    for (;;) {
      if (ctx.r3.s32 < 0) break;
      const u32 r30 = r29 & 0xFFu;
      const u32 r10 = LdW(base, r28 + 36u), r9 = LdW(base, r27 + 4u);
      ctx.r5.u64 = LdW(base, r28 + 8u);
      ctx.r3.u64 = LdW(base, LdW(base, kLibObj) + 20u);
      const u32 r31 = (r30 << 3) + r10;
      ctx.r4.u64 = LdW(base, (r30 << 2) + r9);
      ctx.r6.u64 = r31;
      G3_CALL(C::sub_8241C368(ctx, base, s));
      if (ctx.r3.s32 >= 0) {
        ctx.r3.u64 = LdW(base, r31);
        ctx.r4.s64 = int64_t(sp1) + 80;
        { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 8u); G3_VCALL(fn); }
        if (ctx.r3.s32 >= 0) {
          const u32 r5 = LdB(base, sp1 + 80u), r11 = LdH(base, sp1 + 82u);
          G3_ST(StB(s, base, r31 + 4u, r29));
          G3_ST(StB(s, base, r31 + 5u, 1u));
          G3_ST(StB(s, base, r31 + 6u, r5));
          if (r11 > LdH(base, r28 + 62u)) { G3_ST(StH(s, base, r28 + 62u, r11)); }
        }
      }
      r29 = (u32(u64(r30) + 1u)) & 0xFFu;
      if (!(r29 < LdB(base, r27))) break;
    }
  }
  G3_LEAVE();
  return true;
}
}

// sub_8242E230: ApplyEntry(r3 = ?, r4 = record*, r5 = value*): record byte +5 bit 0 clear -> returns 0. Otherwise byte +6 selects the pair
// passed to the record's object (word +0) through its vtable slot 6 as (obj, a, b): both flag bits 1 and 2 set -> *value is looked up in the two words
// at (library object + 12) and rewritten with the other one; any of bits 0..1 -> (*value, 0); bit 2 -> (0, *value); else two stale words of the frame.
namespace n_8242E230 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242E230)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r4 = ctx.r4.u32, r5 = ctx.r5.u32;
  G3_ENTER(96);
  if ((LdB(base, r4 + 5u) & 1u) == 0) { ctx.r3.s64 = 0; G3_RET(); }
  const u32 f6 = LdB(base, r4 + 6u);
  u64 r9, r11;
  if ((f6 & 6u) == 6u) {
    const u32 r8 = LdW(base, kLibObj);
    r9 = LdW(base, r5);
    if (u32(r9) == 0) {
      r11 = LdW(base, r8 + 12u);
      G3_ST(StW(s, base, r5, u32(r11)));
    } else {
      u32 j = 0;
      u32 a = r8 + 12u;
      bool found = false;
      for (;;) {
        if (u32(r9) == LdW(base, a)) { found = true; break; }
        ++j; a += 4u;
        if (!(j < 2u)) break;
      }
      if (found) {
        const u32 r3v = ((j - 1u) & 1u) + 3u;
        r11 = LdW(base, (r3v << 2) + r8);
        ctx.r3.u64 = r3v;
      } else {
        r11 = LdW(base, r8 + 12u);
      }
      G3_ST(StW(s, base, r5, u32(r11)));
    }
  } else if ((f6 & 3u) != 0) {
    r9 = LdW(base, r5);
    r11 = 0;
  } else if ((f6 & 4u) != 0) {
    r11 = LdW(base, r5);
    r9 = 0;
  } else {
    r9 = LdW(base, sp1 + 80u);
    r11 = LdW(base, sp1 + 80u);
  }
  ctx.r3.u64 = LdW(base, r4);
  ctx.r5.u64 = r11;
  ctx.r4.u64 = r9;
  const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 24u);
  G3_VCALL(fn);
  G3_LEAVE();
  return true;
}
}

// sub_8242E338: SetFlags under nested takes of the spin lock 0x82949C80: the byte at +61: when bit 0 is set, bit 2 is cleared (under a second take
// of the lock); otherwise the byte becomes (byte & 0xBE) | 1 under a second take and then vtable slot 18 (offset 72) is called with this (after the
// inner release, before the outer one). Returns 0.
namespace n_8242E338 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242E338)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r28 = ctx.r3.u32;
  G3_ENTER(128);
  G3_ENTER_LOCK(d1, raised1);
  (void)d1; (void)raised1;
  if ((LdB(base, r28 + 61u) & 1u) != 0) {
    G3_ENTER_LOCK(d2, raised2);
    (void)d2; (void)raised2;
    G3_ST(StB(s, base, r28 + 61u, LdB(base, r28 + 61u) & 251u));
    G3_LEAVE_LOCK();
  } else {
    G3_ENTER_LOCK(d2, raised2);
    (void)d2; (void)raised2;
    G3_ST(StB(s, base, r28 + 61u, (LdB(base, r28 + 61u) & 190u) | 1u));
    G3_LEAVE_LOCK();
    ctx.r3.u64 = r28;
    const u32 fn = LdW(base, LdW(base, r28) + 72u);
    G3_VCALL(fn);
  }
  G3_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G3_LEAVE();
  return true;
}
}

// sub_8242E558: Stop(this, flags r4, wait r5): with bit 0 of r4: take the spin lock; when r5 == 0 spin (leave / re-take) while this is the library object's
// current object (word +84 or +88); when bit 0 of the byte at +61 is set clear bit 2 (under a second take of the lock) and call vtable slot 19 (offset 76);
// without bit 0 of r4: when bit 0 of the byte +61 is set, set bit 2 (under a second take) and copy the halfword +62 to +64. Returns 0.
namespace n_8242E558 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242E558)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r27 = ctx.r3.u32, r4 = ctx.r4.u32;
  const u32 r28 = ctx.r5.u32;
  G3_ENTER(128);
  if ((r4 & 1u) != 0) {
    G3_ENTER_LOCK(d1, rs1);
    (void)d1; (void)rs1;
    if (r28 == 0) {
      for (;;) {
        const u32 lib = LdW(base, kLibObj);
        if (r27 != LdW(base, lib + 84u) && r27 != LdW(base, lib + 88u)) break;
        G3_LEAVE_LOCK();
        G3_ENTER_LOCK(d2, rs2);
        (void)d2; (void)rs2;
      }
    }
    if ((LdB(base, r27 + 61u) & 1u) == 0) {
      G3_LEAVE_LOCK();
      ctx.r3.s64 = 0;
      G3_LEAVE();
      return true;
    }
    G3_ENTER_LOCK(d3, rs3);
    (void)d3; (void)rs3;
    G3_ST(StB(s, base, r27 + 61u, LdB(base, r27 + 61u) & 186u));
    G3_LEAVE_LOCK();
    ctx.r3.u64 = r27;
    const u32 fn = LdW(base, LdW(base, r27) + 76u);
    G3_VCALL(fn);
    G3_LEAVE_LOCK();
    ctx.r3.s64 = 0;
    G3_LEAVE();
    return true;
  }
  G3_ENTER_LOCK(d4, rs4);
  (void)d4; (void)rs4;
  if ((LdB(base, r27 + 61u) & 1u) == 0) {
    G3_LEAVE_LOCK();
    ctx.r3.s64 = 0;
    G3_LEAVE();
    return true;
  }
  G3_ENTER_LOCK(d5, rs5);
  (void)d5; (void)rs5;
  G3_ST(StB(s, base, r27 + 61u, LdB(base, r27 + 61u) | 4u));
  G3_LEAVE_LOCK();
  G3_LEAVE_LOCK();
  const u32 h = LdH(base, r27 + 62u);
  ctx.r3.u64 = h;
  G3_ST(StH(s, base, r27 + 64u, h));
  ctx.r3.s64 = 0;
  G3_LEAVE();
  return true;
}
}

// sub_8242E980: Configure(this, config*): copies config words +16 / +20 to +44 / +48 and the two words +0 / +4 to +52 / +56; the byte at +60 = the byte
// the config's pointer +8 points at (0 when null); when config word +12 is set it is stored at +32 and handed to sub_824145D0; otherwise a record
// {format byte 1 of the config, 48000} goes to sub_82414930(record, this->+8, this+32) (negative = the result). Then, for a non-zero count byte (+60),
// the 8-byte-record table at +36 is allocated (vtable slot 5 of the object at +8, E_OUTOFMEMORY when null) and sub_8242E158(this, config word +8) fills it.
namespace n_8242E980 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242E980)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r31 = ctx.r3.u32, r30 = ctx.r4.u32;
  G3_ENTER(144);
  u64 r28 = 0;
  G3_ST(StW(s, base, r31 + 44u, LdW(base, r30 + 16u)));
  G3_ST(StW(s, base, r31 + 48u, LdW(base, r30 + 20u)));
  G3_ST(StW(s, base, r31 + 52u, LdW(base, r30)));
  G3_ST(StW(s, base, r31 + 56u, LdW(base, r30 + 4u)));
  {
    const u32 p = LdW(base, r30 + 8u);
    const u32 b = (p != 0) ? LdB(base, p) : 0u;
    G3_ST(StB(s, base, r31 + 60u, b));
  }
  const u32 w12 = LdW(base, r30 + 12u);
  if (w12 != 0) {
    G3_ST(StW(s, base, r31 + 32u, w12));
    ctx.r3.u64 = LdW(base, r30 + 12u);
    if (ctx.r3.u32 != 0) { G3_CALL(C::__imp__sub_824145D0(ctx, base, s)); }
  } else {
    ctx.r4.u64 = LdW(base, r31 + 8u);
    ctx.r5.s64 = int64_t(r31) + 32;
    ctx.r3.s64 = int64_t(sp1) + 80;
    G3_ST(StD(s, base, sp1 + 80u, 0));
    G3_ST(StD(s, base, sp1 + 88u, 0));
    G3_ST(StW(s, base, sp1 + 96u, 0));
    const u32 b1 = LdB(base, r30 + 1u);
    G3_ST(StBs(s, base, sp1 + 84u, 0));
    G3_ST(StWs(s, base, sp1 + 88u, 48000u));
    G3_ST(StBs(s, base, sp1 + 80u, 0));
    G3_ST(StBs(s, base, sp1 + 85u, b1));
    G3_CALL(C::__imp__sub_82414930(ctx, base, s));
    r28 = ctx.r3.u64;
    if (ctx.r3.s32 < 0) { ctx.r3.u64 = r28; G3_LEAVE(); return true; }
  }
  const u32 cnt = LdB(base, r31 + 60u);
  if (cnt != 0) {
    ctx.r3.u64 = LdW(base, r31 + 8u);
    ctx.r4.u64 = u64(cnt << 3);
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 20u);
    G3_VCALL(fn);
    G3_ST(StW(s, base, r31 + 36u, ctx.r3.u32));
    if (ctx.r3.u32 == 0) { ctx.r3.u64 = kEOutOfMemory; G3_LEAVE(); return true; }
    r28 = 0;
  }
  if (LdB(base, r31 + 60u) == 0) { ctx.r3.u64 = r28; G3_LEAVE(); return true; }
  ctx.r3.u64 = r31;
  ctx.r4.u64 = LdW(base, r30 + 8u);
  G3_CALL(C::__imp__sub_8242E158(ctx, base, s));
  G3_LEAVE();
  return true;
}
}

// sub_8242EAB8: for each of the 8-byte records (count byte +60, table +36) sub_8242E230(this, record, r4) until a negative result; returns the last result.
namespace n_8242EAB8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242EAB8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r31 = ctx.r3.u32;
  const u64 r29 = ctx.r4.u64;
  G3_ENTER(112);
  u32 r11 = 0;
  ctx.r3.s64 = 0;
  if (LdB(base, r31 + 60u) != 0) {
    for (;;) {
      if (ctx.r3.s32 < 0) break;
      const u32 r30 = r11 & 0xFFu;
      ctx.r5.u64 = r29;
      ctx.r3.u64 = r31;
      ctx.r4.u64 = u64(r30 << 3) + LdW(base, r31 + 36u);
      G3_CALL(C::sub_8242E230(ctx, base, s));
      r11 = (r30 + 1u) & 0xFFu;
      if (!(r11 < LdB(base, r31 + 60u))) break;
    }
  }
  G3_LEAVE();
  return true;
}
}

// sub_8242EBB8: r = (this->vtable[1])(this); then sub_8242EB28(0x820F2484, r).
namespace n_8242EBB8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242EBB8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G3_ENTER(96);
  const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 4u);
  G3_VCALL(fn);
  ctx.r4.u64 = ctx.r3.u64;
  ctx.r3.u64 = SX(LA(-32241, 9348));
  G3_CALL(C::__imp__sub_8242EB28(ctx, base, s));
  G3_LEAVE();
  return true;
}
}
// sub_8242EBF8 (126 callers): tail jump to sub_8219A738.
namespace n_8242EBF8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242EBF8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  C::__imp__sub_8219A738(ctx, base, s);
  return true;
}
}

// ---------------------------------------------------------------------------------------------------------------------
// 0x8242EB28..0x8242FA7C: the C++ runtime the library is linked against (not XAudio): exception objects, the locale registry and its four
// critical sections at 0x82949CA8 (28 bytes each, indexed by the _Lockit argument), the atexit-style table at 0x82949DA8.
// ---------------------------------------------------------------------------------------------------------------------
constexpr u32 kLockitCs = 0x82949CA8u;   // lis r11,-32107 ; addi r3,r11,-25432
constexpr u32 kLocReg = 0x82949D1Cu;     // list head -25316
constexpr u32 kLocClassic = 0x82949D20u; // -25312
constexpr u32 kLocInit = 0x82949D44u;    // byte -25276

// sub_8242EB28: Throw(this = r3, text = r4): sub_824817D8(0), then three runs of sub_8247FF40 (the thread's CRT data) with sub_8247C790 copying the
// object / the text (or the default text 0x820008A4) / the format 0x82004F4C to that data + 64, then sub_8247E230 (never returns in practice).
namespace n_8242EB28 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242EB28)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r30 = ctx.r3.u64;
  u64 r31 = ctx.r4.u64;
  G3_ENTER(112);
  ctx.r3.s64 = 0;
  G3_CALL(C::__imp__sub_824817D8(ctx, base, s));
  G3_CALL(C::sub_8247FF40(ctx, base, s));
  ctx.r4.s64 = ctx.r3.s64 + 64;
  ctx.r3.u64 = r30;
  G3_CALL(C::__imp__sub_8247C790(ctx, base, s));
  G3_CALL(C::sub_8247FF40(ctx, base, s));
  if (u32(r31) == 0) r31 = SX(LA(-32256, 2212));
  ctx.r4.s64 = ctx.r3.s64 + 64;
  ctx.r3.u64 = r31;
  G3_CALL(C::__imp__sub_8247C790(ctx, base, s));
  G3_CALL(C::sub_8247FF40(ctx, base, s));
  ctx.r4.s64 = ctx.r3.s64 + 64;
  ctx.r3.u64 = SX(LA(-32256, 20300));
  G3_CALL(C::__imp__sub_8247C790(ctx, base, s));
  G3_CALL(C::__imp__sub_8247E230(ctx, base, s));
  G3_LEAVE();
  return true;
}
}

// sub_8242EC80: exception object constructor (this = r3, source = r4): vtable 0x82000854, +8 = source +8 (the "owns the text" flag), +4 = the text
// pointer, copied into a fresh block (sub_8247B600(len + 1), sub_824790F0(block, len + 1, text)) when the flag is set and the pointer is not null.
namespace n_8242EC80 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242EC80)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r30 = ctx.r3.u32, r29 = ctx.r4.u32;
  G3_ENTER(112);
  G3_ST(StW(s, base, r30, LA(-32256, 2132)));
  const u32 flag = LdW(base, r29 + 8u);
  G3_ST(StW(s, base, r30 + 8u, flag));
  u32 r11 = LdW(base, r29 + 4u);
  if (flag == 0) {
    G3_ST(StW(s, base, r30 + 4u, r11));
  } else if (r11 == 0) {
    G3_ST(StW(s, base, r30 + 4u, 0));
  } else {
    const u32 start = r11;
    u32 p = r11, c;
    do { c = LdB(base, p); p += 1u; } while (c != 0);
    const u64 n = u64(u32(p - start - 1u)) + 1u;
    ctx.r3.u64 = n;
    G3_CALL(C::__imp__sub_8247B600(ctx, base, s));
    G3_ST(StW(s, base, r30 + 4u, ctx.r3.u32));
    if (ctx.r3.u32 != 0) {
      ctx.r4.u64 = n;
      ctx.r5.u64 = LdW(base, r29 + 4u);
      G3_CALL(C::__imp__sub_824790F0(ctx, base, s));
    }
  }
  ctx.r3.u64 = r30;
  G3_LEAVE();
  return true;
}
}

// sub_8242ED20: exception copy constructor (this, source): the copy goes to [caller frame + 20] (sub_8242ED64's unwind slot), sub_8242EC80(this, source),
// vtable 0x820A5EBC, sub_82152278(this + 12, source + 12); returns this.
namespace n_8242ED20 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242ED20)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r30 = ctx.r3.u64, r29 = ctx.r4.u64;
  G3_ENTER(112);
  G3_ST(StW(s, base, sp1 + 132u, u32(r30)));
  G3_CALL(C::__imp__sub_8242EC80(ctx, base, s));
  ctx.r4.s64 = int64_t(r29) + 12;
  ctx.r3.s64 = int64_t(r30) + 12;
  G3_ST(StW(s, base, u32(r30), LA(-32246, 24252)));
  G3_CALL(C::__imp__sub_82152278(ctx, base, s));
  ctx.r3.u64 = r30;
  G3_LEAVE();
  return true;
}
}
namespace n_8242ED90 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242ED90)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r31 = ctx.r3.u64;
  G3_ENTER(96);
  G3_CALL(C::__imp__sub_8242ED20(ctx, base, s));
  ctx.r3.u64 = r31;
  G3_ST(StW(s, base, u32(r31), LA(-32246, 24312)));
  G3_LEAVE();
  return true;
}
}

// sub_8242EE50: IsClassBit0(c): the ctype table of the thread (sub_8247F4A0) halfword [2 * c]: bit 0 -> sub_82481F38(c) (to-upper / lower) is called.
namespace n_8242EE50 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242EE50)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r31 = ctx.r3.u64;
  G3_ENTER(96);
  G3_CALL(C::sub_8247F4A0(ctx, base, s));
  const u32 h = LdH(base, (u32(r31) << 1) + ctx.r3.u32);
  ctx.r3.u64 = r31;
  if ((h & 1u) != 0) { G3_CALL(C::sub_82481F38(ctx, base, s)); }
  G3_LEAVE();
  return true;
}
}
// sub_8242F988: the same for bit 1 -> sub_8247B9D0(c).
namespace n_8242F988 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F988)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r31 = ctx.r3.u64;
  G3_ENTER(96);
  G3_CALL(C::__imp__sub_8247F4A0(ctx, base, s));
  const u32 h = LdH(base, (u32(r31) << 1) + ctx.r3.u32);
  ctx.r3.u64 = r31;
  if ((h & 2u) != 0) { G3_CALL(C::sub_8247B9D0(ctx, base, s)); }
  G3_LEAVE();
  return true;
}
}

// sub_8242EEA0: locale data constructor (this): +0 = word 1 of sub_82481F60's block, +4 = sub_82481F50's result, +8 = a 512-byte block (sub_8247B600),
// filled from the thread's ctype table (sub_8247F4A0) by sub_824788D0 (+12 = 1) or just the table pointer (+12 = 0); the this pointer is also stored at
// [caller frame + 20]; calls the empty sub_8242EF48 and returns this.
namespace n_8242EEA0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242EEA0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r30 = ctx.r3.u32;
  G3_ENTER(112);
  G3_ST(StW(s, base, sp1 + 132u, r30));
  G3_CALL(C::sub_82481F60(ctx, base, s));
  G3_ST(StW(s, base, r30, LdW(base, ctx.r3.u32 + 4u)));
  G3_CALL(C::sub_82481F50(ctx, base, s));
  u32 r11 = ctx.r3.u32;
  ctx.r3.s64 = 512;
  G3_ST(StW(s, base, r30 + 4u, r11));
  G3_CALL(C::__imp__sub_8247B600(ctx, base, s));
  G3_ST(StW(s, base, r30 + 8u, ctx.r3.u32));
  if (ctx.r3.u32 != 0) {
    G3_CALL(C::sub_8247F4A0(ctx, base, s));
    r11 = LdW(base, r30 + 8u);
    ctx.r4.u64 = ctx.r3.u64;
    ctx.r5.s64 = 512;
    ctx.r3.u64 = r11;
    G3_CALL(C::sub_824788D0(ctx, base, s));
    r11 = 1;
  } else {
    G3_CALL(C::sub_8247F4A0(ctx, base, s));
    r11 = 0;
    G3_ST(StW(s, base, r30 + 8u, ctx.r3.u32));
  }
  G3_ST(StW(s, base, r30 + 12u, r11));
  G3_CALL(C::sub_8242EF48(ctx, base, s));
  ctx.r3.u64 = LdW(base, sp1 + 132u);
  G3_LEAVE();
  return true;
}
}
namespace n_8242EF48 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242EF48)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  return true;
}
}
namespace n_8242F3C8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F3C8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  return true;
}
}

// sub_8242EF50 / 8242EFC0: the runtime's init counter (word at 0x8253A400, starts at -1): EF50 increments it atomically (lwarx / stwcx loop) and
// when the result is 0 initialises the four critical sections (sub_8242F9D0 with 0x82949CA8 + 28 * k); EFC0 decrements it and, when the result
// is negative, deletes them (sub_8217E380). EF50 returns its argument (the dead result is left as the callee had it).
template <int DELTA, class C, class S>
[[gnu::always_inline]] inline bool InitCounter(PPCContext& __restrict ctx, u8* base, S& s, u64 arg) {
  const u32 addr = LA(-32173, -23552);
  u32 newv;
  for (;;) {
    const u32 raw = *reinterpret_cast<const u32*>(::banjo::hot::Raw(base, addr));
    const u32 v = __builtin_bswap32(raw) + u32(DELTA);
    if (!s.Note(addr, 4)) [[unlikely]] return false;
    PPCRegister reserved{}; reserved.u32 = raw;
    if (REX_GUEST_CAS_C(addr, reinterpret_cast<uint32_t*>(::banjo::hot::Raw(base, addr)), reserved.s32, __builtin_bswap32(v))) { newv = v; break; }
  }
  (void)arg;
  if constexpr (DELTA == 1) {
    if (s32(newv) == 0) {
      u32 r31 = kLockitCs;
      do {
        ctx.r3.u64 = SX(r31);
        G3_CALL_B(C::__imp__sub_8242F9D0(ctx, base, s));
        r31 += 28u;
      } while (s32(r31) < s32(kLockitCs + 112u));
    }
  } else {
    if (s32(newv) < 0) {
      u32 r31 = kLockitCs;
      do {
        ctx.r3.u64 = SX(r31);
        G3_CALL_B(C::sub_8217E380(ctx, base, s));
        r31 += 28u;
      } while (s32(r31) < s32(kLockitCs + 112u));
    }
  }
  return true;
}
namespace n_8242EF50 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242EF50)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r29 = ctx.r3.u64;
  G3_ENTER(112);
  if (!InitCounter<1, C>(ctx, base, s, r29)) return true;
  REX_DEAD_DEF(r3, ctx.r3.u64 = r29);
  G3_LEAVE();
  return true;
}
}
namespace n_8242EFC0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242EFC0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G3_ENTER(112);
  if (!InitCounter<-1, C>(ctx, base, s, 0)) return true;
  G3_LEAVE();
  return true;
}
}

// sub_8242F040 (13 callers): _Lockit::_Lockit(this, kind): [this] = kind & 3; RtlEnterCriticalSection (through 8242F9D8) of the section 0x82949CA8 + 28 * (kind & 3).
namespace n_8242F040 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F040)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r31 = ctx.r3.u64;
  G3_ENTER(96);
  const u64 r11 = ctx.r4.u32 & 3u;
  G3_ST(StW(s, base, u32(r31), u32(r11)));
  ctx.r3.u64 = r11 * 28u + SX(kLockitCs);
  G3_CALL(C::__imp__sub_8242F9D8(ctx, base, s));
  REX_DEAD_DEF(r3, ctx.r3.u64 = r31);
  G3_LEAVE();
  return true;
}
}
// sub_8242F088 (17 callers): _Lockit::~_Lockit: leaves the section [this] selects, as a tail call of sub_8242F9E0.
namespace n_8242F088 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F088)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r10 = u64(LdW(base, ctx.r3.u32)) * 28u;
  ctx.r3.u64 = r10 + SX(kLockitCs);
  C::__imp__sub_8242F9E0(ctx, base, s);
  return true;
}
}
namespace n_8242F978 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F978)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.u64 = LdW(base, ctx.r3.u32);
  C::__imp__sub_8242F9D8(ctx, base, s);
  return true;
}
}
namespace n_8242F980 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F980)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.u64 = LdW(base, ctx.r3.u32);
  C::__imp__sub_8242F9E0(ctx, base, s);
  return true;
}
}
namespace n_8242F9D0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F9D0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  C::__imp__RtlInitializeCriticalSection(ctx, base, s);
  return true;
}
}
namespace n_8242F9D8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F9D8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  C::__imp__RtlEnterCriticalSection(ctx, base, s);
  return true;
}
}
namespace n_8242F9E0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F9E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  C::__imp__RtlLeaveCriticalSection(ctx, base, s);
  return true;
}
}

// sub_8242F0A0 / 8242F110: release of a facet: the facet (sub_8221A130 of the pointer) gets vtable[0](facet, 1); F0A0 (this, flag) then frees this
// (sub_8219A118) when bit 0 of the flag is set and returns this.
namespace n_8242F0A0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F0A0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r31 = ctx.r3.u64, r30 = ctx.r4.u64;
  G3_ENTER(112);
  ctx.r3.u64 = LdW(base, u32(r31) + 4u);
  G3_CALL(C::__imp__sub_8221A130(ctx, base, s));
  if (ctx.r3.u32 != 0) {
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32));
    ctx.r4.s64 = 1;
    G3_VCALL(fn);
  }
  if ((u32(r30) & 1u) != 0) {
    ctx.r3.u64 = r31;
    G3_CALL(C::__imp__sub_8219A118(ctx, base, s));
  }
  REX_DEAD_DEF(r3, ctx.r3.u64 = r31);
  G3_LEAVE();
  return true;
}
}
namespace n_8242F110 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F110)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G3_ENTER(96);
  ctx.r3.u64 = LdW(base, ctx.r3.u32);
  if (ctx.r3.u32 != 0) {
    G3_CALL(C::__imp__sub_8221A130(ctx, base, s));
    if (ctx.r3.u32 != 0) {
      const u32 fn = LdW(base, LdW(base, ctx.r3.u32));
      ctx.r4.s64 = 1;
      G3_VCALL(fn);
    }
  }
  G3_LEAVE();
  return true;
}
}
// sub_8242F158: with a _Lockit(0) on the stack: sub_8242F110(0x82949D20), then unlock.
namespace n_8242F158 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F158)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G3_ENTER(96);
  ctx.r4.s64 = 0;
  ctx.r3.s64 = int64_t(sp1) + 80;
  G3_CALL(C::__imp__sub_8242F040(ctx, base, s));
  ctx.r3.u64 = SX(kLocClassic);
  G3_CALL(C::__imp__sub_8242F110(ctx, base, s));
  ctx.r3.s64 = int64_t(sp1) + 80;
  G3_CALL(C::__imp__sub_8242F088(ctx, base, s));
  G3_LEAVE();
  return true;
}
}
namespace n_8242F198 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F198)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.u64 = LdW(base, kLocClassic);
  return true;
}
}
// sub_8242F1A8: SetClassic(p): the first call registers sub_8242F158 as an exit handler (sub_8242F9E8) and sets the byte at 0x82949D44; *0x82949D20 = p.
namespace n_8242F1A8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F1A8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r31 = ctx.r3.u64;
  G3_ENTER(96);
  if (LdB(base, kLocInit) == 0) {
    G3_ST(StB(s, base, kLocInit, 1));
    ctx.r3.s64 = int64_t(int32_t(LA(-32189, -3752)));
    G3_CALL(C::__imp__sub_8242F9E8(ctx, base, s));
  }
  G3_ST(StW(s, base, kLocClassic, u32(r31)));
  G3_LEAVE();
  return true;
}
}

// sub_8242F208: locale registry destructor (this): _Lockit(0); every non-null entry of the pointer table at +8 (count +12), last to first, gets
// (sub_8221A130(entry) -> vtable[0](facet, 1)); the table is freed (sub_8247B6C8) and the lock left.
namespace n_8242F208 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F208)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r28 = ctx.r3.u32;
  G3_ENTER(128);
  ctx.r4.s64 = 0;
  ctx.r3.s64 = int64_t(sp1) + 80;
  G3_CALL(C::__imp__sub_8242F040(ctx, base, s));
  u32 r29 = LdW(base, r28 + 12u);
  if (r29 != 0) {
    u64 r30 = u64(r29 << 2);
    for (;;) {
      const u32 r11 = LdW(base, r28 + 8u);
      r30 = r30 + u64(int64_t(-4));
      r29 = r29 - 1u;
      const u32 r10 = LdW(base, r11 + u32(r30));
      ctx.r10.u64 = r10;
      if (r10 != 0) {
        ctx.r3.u64 = r10;
        G3_CALL(C::__imp__sub_8221A130(ctx, base, s));
        if (ctx.r3.u32 != 0) {
          const u32 fn = LdW(base, LdW(base, ctx.r3.u32));
          ctx.r4.s64 = 1;
          G3_VCALL(fn);
        }
      }
      if (r29 == 0) break;
    }
  }
  ctx.r3.u64 = LdW(base, r28 + 8u);
  G3_CALL(C::__imp__sub_8247B6C8(ctx, base, s));
  ctx.r3.s64 = int64_t(sp1) + 80;
  G3_CALL(C::__imp__sub_8242F088(ctx, base, s));
  G3_LEAVE();
  return true;
}
}
// sub_8242F2C0: with a _Lockit(0): every node of the list at 0x82949D1C is unlinked and deleted through sub_8242F0A0(node, 1); then unlock.
namespace n_8242F2C0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F2C0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G3_ENTER(112);
  ctx.r4.s64 = 0;
  ctx.r3.s64 = int64_t(sp1) + 80;
  G3_CALL(C::__imp__sub_8242F040(ctx, base, s));
  for (;;) {
    u64 r11 = LdW(base, kLocReg);
    if (u32(r11) == 0) break;
    ctx.r3.u64 = r11;
    r11 = LdW(base, u32(r11));
    ctx.r4.s64 = 1;
    G3_ST(StW(s, base, kLocReg, u32(r11)));
    G3_CALL(C::__imp__sub_8242F0A0(ctx, base, s));
  }
  ctx.r3.s64 = int64_t(sp1) + 80;
  G3_CALL(C::__imp__sub_8242F088(ctx, base, s));
  G3_LEAVE();
  return true;
}
}
// sub_8242F320: Register(p): the first time sub_8242F2C0 is registered as an exit handler (sub_8242F9E8); then an 8-byte node {next, p} (sub_8219A738)
// is pushed on the list at 0x82949D1C (null on allocation failure).
namespace n_8242F320 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F320)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r30 = ctx.r3.u64;
  G3_ENTER(112);
  if (LdW(base, kLocReg) == 0) {
    ctx.r3.s64 = int64_t(int32_t(LA(-32189, -3392)));
    G3_CALL(C::__imp__sub_8242F9E8(ctx, base, s));
  }
  ctx.r3.s64 = 8;
  G3_CALL(C::__imp__sub_8219A738(ctx, base, s));
  u32 r10 = 0;
  if (ctx.r3.u32 != 0) {
    const u32 r11 = LdW(base, kLocReg);
    r10 = ctx.r3.u32;
    G3_ST(StW(s, base, ctx.r3.u32 + 4u, u32(r30)));
    G3_ST(StW(s, base, ctx.r3.u32, r11));
  }
  G3_ST(StW(s, base, kLocReg, r10));
  G3_LEAVE();
  return true;
}
}
// sub_8242F398: when the count at +80 is above zero: sub_8247DC30(0, buffer) with the buffer = this + 64 (or its pointer at +64 when the capacity word at +84 is >= 16).
namespace n_8242F398 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F398)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  if (LdW(base, self + 80u) == 0) return true;
  const u64 r11 = ctx.r3.u64 + 60u;
  if (LdW(base, u32(r11) + 24u) < 16u) ctx.r4.u64 = r11 + 4u;
  else ctx.r4.u64 = LdW(base, u32(r11) + 4u);
  REX_DEAD_DEF(r3, ctx.r3.s64 = 0);
  C::__imp__sub_8247DC30(ctx, base, s);
  return true;
}
}
// sub_8242F3D8: locale data constructor (this, flag): count 1, vtable 0x820F25AC, flag byte at +20, fields +8 / +12 / +16 zero, sub_821525F8(this + 24, 0x820F25A8).
namespace n_8242F3D8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F3D8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r30 = ctx.r3.u64;
  const u32 r10 = ctx.r4.u32;
  G3_ENTER(112);
  G3_ST(StW(s, base, sp1 + 132u, u32(r30)));
  G3_ST(StW(s, base, u32(r30) + 4u, 1u));
  G3_ST(StB(s, base, u32(r30) + 20u, r10));
  ctx.r4.s64 = int64_t(int32_t(LA(-32241, 9640)));
  ctx.r3.s64 = int64_t(r30) + 24;
  G3_ST(StW(s, base, u32(r30), LA(-32241, 9644)));
  G3_ST(StW(s, base, u32(r30) + 8u, 0));
  G3_ST(StW(s, base, u32(r30) + 12u, 0));
  G3_ST(StW(s, base, u32(r30) + 16u, 0));
  G3_CALL(C::__imp__sub_821525F8(ctx, base, s));
  ctx.r3.u64 = r30;
  G3_LEAVE();
  return true;
}
}
// sub_8242F480: locale data destructor (this): vtable 0x820F25AC, sub_8242F208(this), sub_82150EC0(this + 24, 1, 0), vtable 0x820C6E84.
namespace n_8242F480 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F480)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r30 = ctx.r3.u64;
  G3_ENTER(112);
  G3_ST(StW(s, base, sp1 + 132u, u32(r30)));
  G3_ST(StW(s, base, u32(r30), LA(-32241, 9644)));
  G3_CALL(C::__imp__sub_8242F208(ctx, base, s));
  ctx.r5.s64 = 0; ctx.r4.s64 = 1;
  ctx.r3.s64 = int64_t(r30) + 24;
  G3_CALL(C::__imp__sub_82150EC0(ctx, base, s));
  G3_ST(StW(s, base, u32(r30), LA(-32244, 28292)));
  G3_LEAVE();
  return true;
}
}
// sub_8242F538: deleting destructor: sub_8242F480(this); frees it (sub_8219A118) with bit 0 of r4; returns this.
namespace n_8242F538 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F538)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r31 = ctx.r3.u64, r30 = ctx.r4.u64;
  G3_ENTER(112);
  G3_CALL(C::__imp__sub_8242F480(ctx, base, s));
  if ((u32(r30) & 1u) != 0) {
    ctx.r3.u64 = r31;
    G3_CALL(C::__imp__sub_8219A118(ctx, base, s));
  }
  ctx.r3.u64 = r31;
  G3_LEAVE();
  return true;
}
}
// sub_8242F590: locale::classic(): returns *0x82949D20; when null (under a _Lockit(0)) builds it (52 bytes, sub_8242F3D8, SetClassic, a 63-entry
// string table at +24 ...) and stores it at 0x82949D24 / 0x82949D3C.
namespace n_8242F590 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F590)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G3_ENTER(128);
  u64 r30 = LdW(base, kLocClassic);
  if (u32(r30) == 0) {
    ctx.r4.s64 = 0;
    ctx.r3.s64 = int64_t(sp1) + 80;
    G3_CALL(C::__imp__sub_8242F040(ctx, base, s));
    r30 = LdW(base, kLocClassic);
    if (u32(r30) == 0) {
      ctx.r3.s64 = 52;
      G3_CALL(C::__imp__sub_8219A738(ctx, base, s));
      G3_ST(StW(s, base, sp1 + 84u, ctx.r3.u32));
      if (ctx.r3.u32 != 0) {
        ctx.r4.s64 = 0;
        G3_CALL(C::__imp__sub_8242F3D8(ctx, base, s));
        r30 = ctx.r3.u64;
      } else {
        r30 = 0;
      }
      ctx.r3.u64 = r30;
      G3_CALL(C::__imp__sub_8242F1A8(ctx, base, s));
      ctx.r5.s64 = 1;
      ctx.r4.s64 = int64_t(int32_t(LA(-32246, 24264)));
      ctx.r3.s64 = int64_t(r30) + 24;
      G3_ST(StW(s, base, u32(r30) + 16u, 63u));
      G3_CALL(C::__imp__sub_821519F8(ctx, base, s));
      ctx.r3.u64 = r30;
      G3_ST(StW(s, base, kLocClassic + 4u, u32(r30)));
      G3_CALL(C::__imp__sub_8221A0D8(ctx, base, s));
      G3_ST(StW(s, base, 0x82949D3Cu, LdW(base, kLocClassic + 4u)));
    }
    ctx.r3.s64 = int64_t(sp1) + 80;
    G3_CALL(C::__imp__sub_8242F088(ctx, base, s));
  }
  ctx.r3.u64 = r30;
  G3_LEAVE();
  return true;
}
}
// sub_8242F698: SetNames(this, text): the two strings of this (at +60 / +88) are set (sub_821519F8 with the length) from the thread's locale name
// (sub_8247DC30(0, 0)) and from sub_8247DC30(0, r4) (the default "C" text 0x820F25A8 when null or empty).
namespace n_8242F698 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F698)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r30 = ctx.r3.u64, r31 = ctx.r4.u64;
  G3_ENTER(112);
  ctx.r4.s64 = 0;
  ctx.r3.s64 = 0;
  G3_CALL(C::__imp__sub_8247DC30(ctx, base, s));
  ctx.r4.u64 = ctx.r3.u64;
  u64 r11 = ctx.r4.u64;
  const u64 r10 = r11;
  u32 c;
  do { c = LdB(base, u32(r11)); r11 = r11 + 1u; } while (c != 0);
  r11 = r11 - r10;
  ctx.r3.s64 = int64_t(r30) + 60;
  r11 = r11 + u64(int64_t(-1));
  ctx.r5.u64 = u32(r11);
  G3_CALL(C::__imp__sub_821519F8(ctx, base, s));
  bool useDefault = true;
  if (u32(r31) != 0) {
    ctx.r4.u64 = r31;
    ctx.r3.s64 = 0;
    G3_CALL(C::__imp__sub_8247DC30(ctx, base, s));
    ctx.r4.u64 = ctx.r3.u64;
    if (ctx.r4.s32 != 0) useDefault = false;
  }
  if (useDefault) ctx.r4.s64 = int64_t(int32_t(LA(-32241, 9640)));
  r11 = ctx.r4.u64;
  const u64 r10b = r11;
  do { c = LdB(base, u32(r11)); r11 = r11 + 1u; } while (c != 0);
  r11 = r11 - r10b;
  ctx.r3.s64 = int64_t(r30) + 88;
  r11 = r11 + u64(int64_t(-1));
  ctx.r5.u64 = u32(r11);
  G3_CALL(C::__imp__sub_821519F8(ctx, base, s));
  G3_LEAVE();
  return true;
}
}
// sub_8242F758: facet-list destructor (this): each node of the list at +32 ({next, a, fn}) calls fn(0, this, a); then the nodes of the lists at +28 and +32
// are freed (sub_8219A118) and the heads cleared.
namespace n_8242F758 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F758)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r30 = ctx.r3.u32;
  G3_ENTER(112);
  u32 r31 = LdW(base, r30 + 32u);
  while (r31 != 0) {
    ctx.r5.u64 = LdW(base, r31 + 4u);
    ctx.r4.u64 = r30;
    const u32 fn = LdW(base, r31 + 8u);
    ctx.r3.s64 = 0;
    G3_VCALL(fn);
    r31 = LdW(base, r31);
  }
  ctx.r3.u64 = LdW(base, r30 + 28u);
  if (ctx.r3.u32 != 0) {
    for (;;) {
      r31 = LdW(base, ctx.r3.u32);
      G3_CALL(C::__imp__sub_8219A118(ctx, base, s));
      ctx.r3.u64 = r31;
      if (r31 == 0) break;
    }
  }
  ctx.r3.u64 = LdW(base, r30 + 32u);
  G3_ST(StW(s, base, r30 + 28u, 0));
  if (ctx.r3.u32 != 0) {
    for (;;) {
      r31 = LdW(base, ctx.r3.u32);
      G3_CALL(C::__imp__sub_8219A118(ctx, base, s));
      ctx.r3.u64 = r31;
      if (r31 == 0) break;
    }
  }
  G3_ST(StW(s, base, r30 + 32u, 0));
  G3_LEAVE();
  return true;
}
}

// sub_8242F7E8: Register this in the 8-slot table at 0x82949D54 (under a _Lockit(2)): [this+4] counts the slots from 1; the first empty slot or this's own slot
// ends the scan; slot[count] = this and the use-count byte at 0x82949D7C + count is incremented.
namespace n_8242F7E8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F7E8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r31 = ctx.r3.u32;
  G3_ENTER(112);
  ctx.r4.s64 = 2;
  ctx.r3.s64 = int64_t(sp1) + 80;
  G3_CALL(C::__imp__sub_8242F040(ctx, base, s));
  G3_ST(StW(s, base, r31 + 4u, 1u));
  const u32 r11 = 0x82949D7Cu;
  for (;;) {
    u32 r10 = LdW(base, r31 + 4u);
    r10 = LdW(base, (r10 << 2) + (r11 - 40u));
    if (r10 == 0) break;
    if (r10 == r31) break;
    r10 = LdW(base, r31 + 4u) + 1u;
    G3_ST(StW(s, base, r31 + 4u, r10));
    if (!(r10 < 8u)) break;
  }
  u32 r10 = LdW(base, r31 + 4u);
  ctx.r3.s64 = int64_t(sp1) + 80;
  G3_ST(StW(s, base, (r10 << 2) + (r11 - 40u), r31));
  r10 = LdW(base, r31 + 4u);
  const u32 r9 = LdB(base, r11 + r10) + 1u;
  G3_ST(StB(s, base, r11 + r10, r9));
  G3_CALL(C::__imp__sub_8242F088(ctx, base, s));
  G3_LEAVE();
  return true;
}
}
// sub_8242F888: Release(this): when the slot count at +4 is above zero the use-count byte (0x82949D7C + count) is decremented; unless it stays above zero
// (signed byte) the object's list is destroyed (sub_8242F758) and the block at +36 freed (sub_8221A3D0(block, 1)).
namespace n_8242F888 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F888)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r31 = ctx.r3.u32;
  G3_ENTER(96);
  bool done = false;
  if (LdW(base, r31 + 4u) > 0u) {
    const u32 r11 = 0x82949D7Cu;
    u32 r10 = LdW(base, r31 + 4u);
    const u32 r9 = LdB(base, r11 + r10) - 1u;
    G3_ST(StB(s, base, r11 + r10, r9));
    r10 = LdW(base, r31 + 4u);
    if (int32_t(int8_t(LdB(base, r11 + r10))) > 0) done = true;
  }
  if (!done) {
    ctx.r3.u64 = r31;
    G3_CALL(C::__imp__sub_8242F758(ctx, base, s));
    ctx.r3.u64 = LdW(base, r31 + 36u);
    if (ctx.r3.u32 != 0) {
      ctx.r4.s64 = 1;
      G3_CALL(C::__imp__sub_8221A3D0(ctx, base, s));
    }
  }
  G3_LEAVE();
  return true;
}
}
// sub_8242F900: *this = a new critical section (sub_8219A738(28), sub_8242F9D0 = RtlInitializeCriticalSection); returns this (dead definition otherwise).
namespace n_8242F900 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F900)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r31 = ctx.r3.u64;
  G3_ENTER(96);
  ctx.r3.s64 = 28;
  G3_CALL(C::__imp__sub_8219A738(ctx, base, s));
  G3_ST(StW(s, base, u32(r31), ctx.r3.u32));
  G3_CALL(C::__imp__sub_8242F9D0(ctx, base, s));
  REX_DEAD_DEF(r3, ctx.r3.u64 = r31);
  G3_LEAVE();
  return true;
}
}
// sub_8242F940: deletes the critical section *this (sub_8217E380) and frees it (sub_8219A118).
namespace n_8242F940 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F940)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r31 = ctx.r3.u32;
  G3_ENTER(96);
  REX_DEAD_DEF(r3, ctx.r3.u64 = LdW(base, r31));
  G3_CALL(C::sub_8217E380(ctx, base, s));
  ctx.r3.u64 = LdW(base, r31);
  G3_CALL(C::__imp__sub_8219A118(ctx, base, s));
  G3_LEAVE();
  return true;
}
}
// sub_8242F9E8: PushExit(fn = r3): when the counter at 0x8253A414 is zero sub_8247E230 is called first; counter - 1 is stored and the table 0x82949DA8[counter - 1] = fn
// (the table is stored through raw indexing).
namespace n_8242F9E8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F9E8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 ctr = LA(-32173, -23532);
  u32 r11 = LdW(base, ctr);
  const u32 arg = ctx.r3.u32;
  if (r11 == 0) { C::__imp__sub_8247E230(ctx, base, s); return true; }
  r11 = r11 - 1u;
  G3_ST(StW(s, base, ctr, r11));
  G3_ST(StW(s, base, (r11 << 2) + LA(-32107, -25176), arg));
  return true;
}
}
// sub_8242FA18: RunExits: while the counter at 0x8253A414 is below 10: the table entry (0x82949DA8 + 4 * counter) is read, the counter incremented and stored,
// and the previous entry called when the entry was not null; the loop repeats while the counter stays below 10.
namespace n_8242FA18 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242FA18)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G3_ENTER(112);
  const u32 ctr = LA(-32173, -23532), tbl = LA(-32107, -25176);
  u32 r11 = LdW(base, ctr);
  if (r11 < 10u) {
    for (;;) {
      u32 r10 = LdW(base, (r11 << 2) + tbl);
      r11 = r11 + 1u;
      G3_ST(StW(s, base, ctr, r11));
      if (r10 != 0) {
        const u32 fn = LdW(base, (r11 << 2) + tbl - 4u);
        G3_VCALL(fn);
        r11 = LdW(base, ctr);
      }
      if (!(r11 < 10u)) break;
    }
  }
  G3_LEAVE();
  return true;
}
}

// ---------------------------------------------------------------------------------------------------------------------
// Small functions of the D3D-side library (0x8242FA98..0x82432000) and the exception-unwind funclets of the C++ runtime.
// ---------------------------------------------------------------------------------------------------------------------

// sub_82430890: a mip-chain length: from the two sizes r3 / r4 and the flag word r5 (counts of leading zero bits), clamped at zero.
namespace n_82430890 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_82430890)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 a3 = ctx.r3.u64, a4 = ctx.r4.u64;
  auto clz = [](u32 v) -> u64 { return v == 0 ? 32u : u32(__builtin_clz(v)); };
  u64 r11 = clz(ctx.r5.u32);
  r11 = u32(u32(r11) >> 5);
  r11 = r11 ^ 1u;
  u64 r10 = u64(u32(u32(r11) << 1));
  u64 r9 = a3 - r10;
  r10 = a4 - r10;
  r9 = u64(int64_t(r9) - 1);
  const u64 r8 = u64(int64_t(r10) - 1);
  r10 = clz(u32(r9));
  r9 = clz(u32(r8));
  r10 = r11 - r10;
  r9 = r11 - r9;
  r11 = u64(int64_t(r10) + 32);
  r10 = u64(int64_t(r9) + 32);
  if (!(int32_t(u32(r11)) < int32_t(u32(r10)))) r11 = r10;
  r11 = u64(int64_t(r11) - 4);
  if (!(int32_t(u32(r11)) > 0)) r11 = 0;
  ctx.r3.u64 = r11;
  return true;
}
}
namespace n_82430A88 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_82430A88)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G3_ENTER(112);
  ctx.r10.s64 = int64_t(sp1) + 80;
  G3_CALL(C::__imp__sub_824308E8(ctx, base, s));
  G3_LEAVE();
  return true;
}
}
// sub_82430AB0: GetValues(r3, out1*, out2*): sub_823D1A10(r3, &a, &b); the two results are stored through the pointers that are not null.
namespace n_82430AB0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_82430AB0)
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
  G3_CALL(C::__imp__sub_823D1A10(ctx, base, s));
  if (r31 != 0) { G3_ST(StW(s, base, r31, LdW(base, sp1 + 80u))); }
  if (r30 != 0) { G3_ST(StW(s, base, r30, LdW(base, sp1 + 84u))); }
  G3_LEAVE();
  return true;
}
}
namespace n_82430628 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_82430628)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  C::sub_824302B8(ctx, base, s);
  return true;
}
}
namespace n_824311E8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_824311E8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  C::__imp__sub_82430E08(ctx, base, s);
  return true;
}
}
namespace n_824315D0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_824315D0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  C::sub_824311F0(ctx, base, s);
  return true;
}
}
// sub_82431A68 / 82431F28: the two stack words of the caller's argument area (+196 / +204) are copied into the callee's (+84 / +92) and the next
// level is called (sub_824315D8 / sub_82431A98); the result is returned.
template <class C, class S, int WHICH>
[[gnu::always_inline]] inline bool StackArgsGlue(PPCContext& __restrict ctx, u8* base, S& s) {
  G3_ENTER(112);
  G3_ST(StWs(s, base, sp1 + 92u, LdW(base, sp1 + 204u)));
  G3_ST(StWs(s, base, sp1 + 84u, LdW(base, sp1 + 196u)));
  if constexpr (WHICH == 0) { G3_CALL(C::__imp__sub_824315D8(ctx, base, s)); } else { G3_CALL(C::__imp__sub_82431A98(ctx, base, s)); }
  G3_LEAVE();
  return true;
}
namespace n_82431A68 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_82431A68)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return StackArgsGlue<C, S, 0>(ctx, base, s); }
}
namespace n_82431F28 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_82431F28)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return StackArgsGlue<C, S, 1>(ctx, base, s); }
}
// sub_8242FEC0: AddOffsets(this, a, b): the 4 KB-page fields at +20 (and +36 when sub_823D3148(this) > 1) get a / b added to their page part, the low 12 bits kept.
namespace n_8242FEC0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242FEC0)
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
  G3_CALL(C::sub_823D3148(ctx, base, s));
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
// sub_8242FF28: Adjust(this, delta): by the kind sub_823D4288(this): 3..5 and 8 -> sub_8242FEC0(this, delta, delta or 0); 6 -> the low two bits of +12 kept,
// the rest increased by delta; 7 -> +12 += delta; others nothing.
namespace n_8242FF28 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242FF28)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 r31 = ctx.r3.u32;
  const u64 r30 = ctx.r4.u64;
  G3_ENTER(112);
  G3_CALL(C::sub_823D4288(ctx, base, s));
  const int32_t k = ctx.r3.s32;
  if (k < 3) { G3_LEAVE(); return true; }
  if (k <= 5 || k == 8) {
    u32 r11 = LdW(base, r31 + 36u);
    ctx.r5.s64 = 0;
    r11 = r11 & 0xFFFFF000u;
    if (int32_t(r11) != 0) ctx.r5.u64 = r30;
    ctx.r4.u64 = r30;
    ctx.r3.u64 = r31;
    G3_CALL(C::__imp__sub_8242FEC0(ctx, base, s));
  } else if (k == 6) {
    const u32 r11 = LdW(base, r31 + 12u);
    u64 r10 = u64(r11 & 0xFFFFFFFCu) + r30;
    r10 = u64(r11 & 3u) | (r10 & 0xFFFFFFFFFFFFFFFCull);
    G3_ST(StW(s, base, r31 + 12u, u32(r10)));
  } else if (k == 7) {
    G3_ST(StW(s, base, r31 + 12u, u32(u64(LdW(base, r31 + 12u)) + r30)));
  }
  G3_LEAVE();
  return true;
}
}

// Exception-unwind funclets (entered by the unwinder with r12 = the parent's frame): r31 = r12 - K; r12 takes the link register; the
// destructor call named; on return r12 = the word at [r1 - 8] and the link register is written from it.
template <int K, int WHICH, class C, class S>
[[gnu::always_inline]] inline bool Funclet(PPCContext& __restrict ctx, u8* base, S& s) {
  ctx.r31.s64 = ctx.r12.s64 + (-K);
  REX_LR_READ(ctx.r12);
  REX_DEAD_LR_SAVE((void)StWs(s, base, ctx.r1.u32 - 8u, ctx.r12.u32));
  G3_ENTER(96);
  if constexpr (WHICH == 0) { ctx.r3.s64 = ctx.r31.s64 + 80; G3_CALL(C::__imp__sub_821517C8(ctx, base, s)); }
  else if constexpr (WHICH == 1) { ctx.r3.s64 = ctx.r31.s64 + 80; G3_CALL(C::__imp__sub_8242F088(ctx, base, s)); }
  else if constexpr (WHICH == 2) { ctx.r3.u64 = LdW(base, ctx.r31.u32 + 132u); G3_CALL(C::sub_82150120(ctx, base, s)); }
  else if constexpr (WHICH == 3) { ctx.r3.u64 = LdW(base, ctx.r31.u32 + 132u); G3_CALL(C::sub_8221A1A0(ctx, base, s)); }
  else if constexpr (WHICH == 4) { ctx.r3.s64 = int64_t(LdW(base, ctx.r31.u32 + 132u)) + 24; G3_CALL(C::__imp__sub_821517C8(ctx, base, s)); }
  else { ctx.r3.u64 = LdW(base, ctx.r31.u32 + 84u); G3_CALL(C::__imp__sub_8219A118(ctx, base, s)); }
  G3_LEAVE();
  ctx.r12.u64 = LdW(base, sp0 - 8u);
  REX_LR_WRITE(ctx.r12);
  return true;
}
namespace n_8242EC54 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242EC54)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return Funclet<176, 0, C>(ctx, base, s); }
}
namespace n_8242EE24 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242EE24)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return Funclet<176, 0, C>(ctx, base, s); }
}
namespace n_8242F294 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F294)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return Funclet<128, 1, C>(ctx, base, s); }
}
namespace n_8242F644 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F644)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return Funclet<128, 1, C>(ctx, base, s); }
}
namespace n_8242ED64 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242ED64)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return Funclet<112, 2, C>(ctx, base, s); }
}
namespace n_8242F450 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F450)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return Funclet<112, 3, C>(ctx, base, s); }
}
namespace n_8242F4E4 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F4E4)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return Funclet<112, 3, C>(ctx, base, s); }
}
namespace n_8242F50C {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F50C)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return Funclet<112, 4, C>(ctx, base, s); }
}
namespace n_8242F66C {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242F66C)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return Funclet<128, 5, C>(ctx, base, s); }
}

// sub_8242EC08 / 8242EDD8: Throw helpers (never return): r31 = the new frame; an exception object is made at r31 + 80 (sub_821525F8 from the text A), copied to
// r31 + 112 (sub_82152438), its vtable word set, and sub_82480868(r31 + 112, the throw info) is called with r11 / r12 spilled around the call. r1 is left in the new frame.
template <int TEXT, int INFO, class C, class S>
[[gnu::always_inline]] inline bool ThrowHelper(PPCContext& __restrict ctx, u8* base, S& s) {
  const u32 sp0 = ctx.r1.u32, sp1 = sp0 - 176u;
  { bool ok_ = true; REX_CHAIN_STORE(ok_ = StWs(s, base, sp1, sp0)); if (!ok_) [[unlikely]] return true; }
  ctx.r1.u32 = sp1;
  const u64 r31 = u64(int64_t(sp0) - 176);
  ctx.r3.s64 = int64_t(r31) + 80;
  ctx.r4.s64 = int64_t(int32_t(LA(-32241, TEXT)));
  G3_CALL(C::__imp__sub_821525F8(ctx, base, s));
  ctx.r4.s64 = int64_t(r31) + 80;
  ctx.r3.s64 = int64_t(r31) + 112;
  G3_CALL(C::__imp__sub_82152438(ctx, base, s));
  ctx.r3.s64 = int64_t(r31) + 112;
  ctx.r4.s64 = int64_t(int32_t(LA(-32238, INFO)));
  const u32 vt = LA(-32246, 24312);
  G3_ST(StW(s, base, u32(r31) + 112u, vt));
  const PPCRegister s_r11 = ctx.r11, s_r12 = ctx.r12;
  ctx.r11.u64 = SX(vt);
  ctx.r12.u64 = 0;
  C::__imp__sub_82480868(ctx, base, s);
  ctx.r11 = s_r11;
  ctx.r12 = s_r12;
  return true;
}
namespace n_8242EC08 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242EC08)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return ThrowHelper<9360, 32456, C>(ctx, base, s); }
}
namespace n_8242EDD8 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242EDD8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return ThrowHelper<9488, 32572, C>(ctx, base, s); }
}

// sub_8242FA98 / 8242FB00: Xenos fetch-constant builders (r3 = a word, r4 = flags, r6 / r7 = more words, r7 / r8 = the 5-word record): the record is zeroed, word 0 =
// type | 1 (0x40010001 with flag bit 2), word +8 = 0xFFFF0000, word +12 = r6 | 3, word +16 = (r3 & 0x3FFFFFC) | (old +16 & 0x8000000) | 2 (FA98).
namespace n_8242FA98 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242FA98)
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
namespace n_8242FB00 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242FB00)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 rec = ctx.r8.u32;
  ctx.r9.u64 = ctx.r4.u32 & 0x4u;
  G3_ST(StW(s, base, rec, 0)); G3_ST(StW(s, base, rec + 4u, 0)); G3_ST(StW(s, base, rec + 8u, 0));
  G3_ST(StW(s, base, rec + 12u, 0)); G3_ST(StW(s, base, rec + 16u, 0));
  G3_ST(StW(s, base, rec + 16u, ctx.r3.u32));
  G3_ST(StW(s, base, rec, 131073u));
  if ((ctx.r4.u32 & 4u) != 0) { G3_ST(StW(s, base, rec, 1073872897u)); }
  if (ctx.r5.s32 == 1) { G3_ST(StW(s, base, rec, LdW(base, rec) | 0x80000000u)); }
  G3_ST(StW(s, base, rec + 12u, ctx.r7.u32));
  G3_ST(StW(s, base, rec + 8u, 0xFFFF0000u));
  return true;
}
}

// sub_8242FD60 / 8242FDD0 / 8242FE48: argument shuffles into sub_8242FB60 (kinds 1 / 6 / 0): the stack words of the caller's argument area are copied into the callee's
// outgoing area and the register arguments are rotated.
template <class C, class S, int WHICH>
[[gnu::always_inline]] inline bool Shuffle(PPCContext& __restrict ctx, u8* base, S& s) {
  const u64 a3 = ctx.r3.u64, a4 = ctx.r4.u64, a5 = ctx.r5.u64, a6 = ctx.r6.u64, a7 = ctx.r7.u64, a8 = ctx.r8.u64, a9 = ctx.r9.u64, a10 = ctx.r10.u64;
  constexpr u32 kFrame = WHICH == 1 ? 160u : 176u;
  G3_ENTER(kFrame);
  if constexpr (WHICH == 0) {
    const u32 w260 = LdW(base, sp1 + 260u), w284 = LdW(base, sp1 + 284u), w268 = LdW(base, sp1 + 268u), w276 = LdW(base, sp1 + 276u);
    G3_ST(StWs(s, base, sp1 + 108u, w260)); G3_ST(StWs(s, base, sp1 + 140u, w284));
    G3_ST(StWs(s, base, sp1 + 100u, u32(a10)));
    G3_ST(StWs(s, base, sp1 + 124u, w268));
    G3_ST(StWs(s, base, sp1 + 116u, 3u)); G3_ST(StWs(s, base, sp1 + 92u, u32(a9))); G3_ST(StWs(s, base, sp1 + 132u, w276));
    G3_ST(StWs(s, base, sp1 + 84u, 0u));
    ctx.r8.u64 = a7; ctx.r7.u64 = a6; ctx.r6.u64 = a5; ctx.r9.s64 = 2; ctx.r5.s64 = 1; ctx.r10.s64 = 0;
    G3_CALL(C::sub_8242FB60(ctx, base, s));
  } else if constexpr (WHICH == 1) {
    const u32 w252 = LdW(base, sp1 + 252u), w244 = LdW(base, sp1 + 244u);
    G3_ST(StWs(s, base, sp1 + 92u, u32(a8))); G3_ST(StWs(s, base, sp1 + 124u, u32(a10))); G3_ST(StWs(s, base, sp1 + 100u, u32(a9)));
    G3_ST(StWs(s, base, sp1 + 140u, w252)); G3_ST(StWs(s, base, sp1 + 116u, 5u)); G3_ST(StWs(s, base, sp1 + 132u, w244));
    G3_ST(StWs(s, base, sp1 + 108u, 0u)); G3_ST(StWs(s, base, sp1 + 84u, 0u));
    ctx.r7.u64 = a5; ctx.r8.u64 = a6; ctx.r6.u64 = a4; ctx.r4.u64 = a3; ctx.r5.s64 = 6; ctx.r9.s64 = 2; ctx.r10.s64 = 0;
    G3_CALL(C::sub_8242FB60(ctx, base, s));
  } else {
    const u32 w284 = LdW(base, sp1 + 284u), w260 = LdW(base, sp1 + 260u), w276 = LdW(base, sp1 + 276u), w268 = LdW(base, sp1 + 268u);
    G3_ST(StWs(s, base, sp1 + 140u, w284)); G3_ST(StWs(s, base, sp1 + 100u, w260));
    G3_ST(StWs(s, base, sp1 + 92u, u32(a10))); G3_ST(StWs(s, base, sp1 + 116u, 4u)); G3_ST(StWs(s, base, sp1 + 108u, 0u));
    G3_ST(StWs(s, base, sp1 + 132u, w276)); G3_ST(StWs(s, base, sp1 + 84u, 0u)); G3_ST(StWs(s, base, sp1 + 124u, w268));
    ctx.r9.s64 = 2; ctx.r10.s64 = 0;
    G3_CALL(C::sub_8242FB60(ctx, base, s));
  }
  G3_LEAVE();
  return true;
}
namespace n_8242FD60 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242FD60)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return Shuffle<C, S, 0>(ctx, base, s); }
}
namespace n_8242FDD0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242FDD0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return Shuffle<C, S, 1>(ctx, base, s); }
}
namespace n_8242FE48 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242FE48)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return Shuffle<C, S, 2>(ctx, base, s); }
}
// sub_8242FFD0: copies 10 words from r3 to the frame (sp + 144), clears the high bits of the words at +164 / +180 (& 0xFFF), passes the frame addresses of the
// output words to sub_823D2800 and returns the word at +112.
namespace n_8242FFD0 {

#if PGR3_SDK_AUDIO_G3_OFF || defined(PGR3_SDK_AUDIO_G3_OFF_8242FFD0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 src = ctx.r3.u32;
  G3_ENTER(192);
  for (u32 i = 0; i < 10u; ++i) { G3_ST(StW(s, base, sp1 + 144u + 4u * i, LdW(base, src + 4u * i))); }
  ctx.r6.s64 = int64_t(sp1) + 116;
  ctx.r3.s64 = int64_t(sp1) + 120;
  ctx.r10.s64 = int64_t(sp1) + 124;
  ctx.r9.s64 = int64_t(sp1) + 128;
  G3_ST(StWs(s, base, sp1 + 100u, sp1 + 112u));
  ctx.r8.s64 = int64_t(sp1) + 132;
  ctx.r7.s64 = int64_t(sp1) + 136;
  G3_ST(StWs(s, base, sp1 + 92u, sp1 + 116u));
  ctx.r6.s64 = int64_t(sp1) + 140;
  G3_ST(StWs(s, base, sp1 + 84u, sp1 + 120u));
  ctx.r3.s64 = int64_t(sp1) + 144;
  G3_ST(StWs(s, base, sp1 + 164u, LdW(base, sp1 + 164u) & 0xFFFu));
  G3_ST(StWs(s, base, sp1 + 180u, LdW(base, sp1 + 180u) & 0xFFFu));
  G3_CALL(C::__imp__sub_823D2800(ctx, base, s));
  ctx.r3.u64 = LdW(base, sp1 + 112u);
  G3_LEAVE();
  return true;
}
}

}  // namespace pgr3_sdk_audio_g3

namespace n_8242D818 = pgr3_sdk_audio_g3::n_8242D818;
namespace n_8242C668 = pgr3_sdk_audio_g3::n_8242C668;
namespace n_8242CE10 = pgr3_sdk_audio_g3::n_8242CE10;
namespace n_8242D628 = pgr3_sdk_audio_g3::n_8242D628;
namespace n_8242DEB0 = pgr3_sdk_audio_g3::n_8242DEB0;
namespace n_8241F0C8 = pgr3_sdk_audio_g3::n_8241F0C8;
namespace n_8242C5F0 = pgr3_sdk_audio_g3::n_8242C5F0;
namespace n_8242C6C8 = pgr3_sdk_audio_g3::n_8242C6C8;
namespace n_8242C6D8 = pgr3_sdk_audio_g3::n_8242C6D8;
namespace n_8242C760 = pgr3_sdk_audio_g3::n_8242C760;
namespace n_8242C790 = pgr3_sdk_audio_g3::n_8242C790;
namespace n_8242C8B8 = pgr3_sdk_audio_g3::n_8242C8B8;
namespace n_8242C910 = pgr3_sdk_audio_g3::n_8242C910;
namespace n_8242C9F0 = pgr3_sdk_audio_g3::n_8242C9F0;
namespace n_8242CB88 = pgr3_sdk_audio_g3::n_8242CB88;
namespace n_8242CAF0 = pgr3_sdk_audio_g3::n_8242CAF0;
namespace n_8242CC78 = pgr3_sdk_audio_g3::n_8242CC78;
namespace n_8242CD80 = pgr3_sdk_audio_g3::n_8242CD80;
namespace n_8242CD98 = pgr3_sdk_audio_g3::n_8242CD98;
namespace n_8242CE80 = pgr3_sdk_audio_g3::n_8242CE80;
namespace n_8242CEF0 = pgr3_sdk_audio_g3::n_8242CEF0;
namespace n_8242CEF8 = pgr3_sdk_audio_g3::n_8242CEF8;
namespace n_8242CF08 = pgr3_sdk_audio_g3::n_8242CF08;
namespace n_8242CF10 = pgr3_sdk_audio_g3::n_8242CF10;
namespace n_8242CF18 = pgr3_sdk_audio_g3::n_8242CF18;
namespace n_8242CF80 = pgr3_sdk_audio_g3::n_8242CF80;
namespace n_8242CFE0 = pgr3_sdk_audio_g3::n_8242CFE0;
namespace n_8242D058 = pgr3_sdk_audio_g3::n_8242D058;
namespace n_8242D0A8 = pgr3_sdk_audio_g3::n_8242D0A8;
namespace n_8242D158 = pgr3_sdk_audio_g3::n_8242D158;
namespace n_8242D1F8 = pgr3_sdk_audio_g3::n_8242D1F8;
namespace n_8242D2A8 = pgr3_sdk_audio_g3::n_8242D2A8;
namespace n_8242D2E8 = pgr3_sdk_audio_g3::n_8242D2E8;
namespace n_8242D338 = pgr3_sdk_audio_g3::n_8242D338;
namespace n_8242D3F0 = pgr3_sdk_audio_g3::n_8242D3F0;
namespace n_8242D508 = pgr3_sdk_audio_g3::n_8242D508;
namespace n_8242D5C8 = pgr3_sdk_audio_g3::n_8242D5C8;
namespace n_8242D6B0 = pgr3_sdk_audio_g3::n_8242D6B0;
namespace n_8242D750 = pgr3_sdk_audio_g3::n_8242D750;
namespace n_8242D890 = pgr3_sdk_audio_g3::n_8242D890;
namespace n_8242D9F8 = pgr3_sdk_audio_g3::n_8242D9F8;
namespace n_8242DA58 = pgr3_sdk_audio_g3::n_8242DA58;
namespace n_8242DBE0 = pgr3_sdk_audio_g3::n_8242DBE0;
namespace n_8242DBF8 = pgr3_sdk_audio_g3::n_8242DBF8;
namespace n_8242DCE0 = pgr3_sdk_audio_g3::n_8242DCE0;
namespace n_8242DDA8 = pgr3_sdk_audio_g3::n_8242DDA8;
namespace n_8242DE38 = pgr3_sdk_audio_g3::n_8242DE38;
namespace n_8242DF28 = pgr3_sdk_audio_g3::n_8242DF28;
namespace n_8242DF60 = pgr3_sdk_audio_g3::n_8242DF60;
namespace n_8242DF98 = pgr3_sdk_audio_g3::n_8242DF98;
namespace n_8242E058 = pgr3_sdk_audio_g3::n_8242E058;
namespace n_8242E0F8 = pgr3_sdk_audio_g3::n_8242E0F8;
namespace n_8242E158 = pgr3_sdk_audio_g3::n_8242E158;
namespace n_8242E230 = pgr3_sdk_audio_g3::n_8242E230;
namespace n_8242E338 = pgr3_sdk_audio_g3::n_8242E338;
namespace n_8242E558 = pgr3_sdk_audio_g3::n_8242E558;
namespace n_8242E980 = pgr3_sdk_audio_g3::n_8242E980;
namespace n_8242EAB8 = pgr3_sdk_audio_g3::n_8242EAB8;
namespace n_8242EBB8 = pgr3_sdk_audio_g3::n_8242EBB8;
namespace n_8242EBF8 = pgr3_sdk_audio_g3::n_8242EBF8;
namespace n_8242EB28 = pgr3_sdk_audio_g3::n_8242EB28;
namespace n_8242EC80 = pgr3_sdk_audio_g3::n_8242EC80;
namespace n_8242ED20 = pgr3_sdk_audio_g3::n_8242ED20;
namespace n_8242ED90 = pgr3_sdk_audio_g3::n_8242ED90;
namespace n_8242EE50 = pgr3_sdk_audio_g3::n_8242EE50;
namespace n_8242F988 = pgr3_sdk_audio_g3::n_8242F988;
namespace n_8242EEA0 = pgr3_sdk_audio_g3::n_8242EEA0;
namespace n_8242EF48 = pgr3_sdk_audio_g3::n_8242EF48;
namespace n_8242F3C8 = pgr3_sdk_audio_g3::n_8242F3C8;
namespace n_8242EF50 = pgr3_sdk_audio_g3::n_8242EF50;
namespace n_8242EFC0 = pgr3_sdk_audio_g3::n_8242EFC0;
namespace n_8242F040 = pgr3_sdk_audio_g3::n_8242F040;
namespace n_8242F088 = pgr3_sdk_audio_g3::n_8242F088;
namespace n_8242F978 = pgr3_sdk_audio_g3::n_8242F978;
namespace n_8242F980 = pgr3_sdk_audio_g3::n_8242F980;
namespace n_8242F9D0 = pgr3_sdk_audio_g3::n_8242F9D0;
namespace n_8242F9D8 = pgr3_sdk_audio_g3::n_8242F9D8;
namespace n_8242F9E0 = pgr3_sdk_audio_g3::n_8242F9E0;
namespace n_8242F0A0 = pgr3_sdk_audio_g3::n_8242F0A0;
namespace n_8242F110 = pgr3_sdk_audio_g3::n_8242F110;
namespace n_8242F158 = pgr3_sdk_audio_g3::n_8242F158;
namespace n_8242F198 = pgr3_sdk_audio_g3::n_8242F198;
namespace n_8242F1A8 = pgr3_sdk_audio_g3::n_8242F1A8;
namespace n_8242F208 = pgr3_sdk_audio_g3::n_8242F208;
namespace n_8242F2C0 = pgr3_sdk_audio_g3::n_8242F2C0;
namespace n_8242F320 = pgr3_sdk_audio_g3::n_8242F320;
namespace n_8242F398 = pgr3_sdk_audio_g3::n_8242F398;
namespace n_8242F3D8 = pgr3_sdk_audio_g3::n_8242F3D8;
namespace n_8242F480 = pgr3_sdk_audio_g3::n_8242F480;
namespace n_8242F538 = pgr3_sdk_audio_g3::n_8242F538;
namespace n_8242F590 = pgr3_sdk_audio_g3::n_8242F590;
namespace n_8242F698 = pgr3_sdk_audio_g3::n_8242F698;
namespace n_8242F758 = pgr3_sdk_audio_g3::n_8242F758;
namespace n_8242F7E8 = pgr3_sdk_audio_g3::n_8242F7E8;
namespace n_8242F888 = pgr3_sdk_audio_g3::n_8242F888;
namespace n_8242F900 = pgr3_sdk_audio_g3::n_8242F900;
namespace n_8242F940 = pgr3_sdk_audio_g3::n_8242F940;
namespace n_8242F9E8 = pgr3_sdk_audio_g3::n_8242F9E8;
namespace n_8242FA18 = pgr3_sdk_audio_g3::n_8242FA18;
namespace n_82430890 = pgr3_sdk_audio_g3::n_82430890;
namespace n_82430A88 = pgr3_sdk_audio_g3::n_82430A88;
namespace n_82430AB0 = pgr3_sdk_audio_g3::n_82430AB0;
namespace n_82430628 = pgr3_sdk_audio_g3::n_82430628;
namespace n_824311E8 = pgr3_sdk_audio_g3::n_824311E8;
namespace n_824315D0 = pgr3_sdk_audio_g3::n_824315D0;
namespace n_82431A68 = pgr3_sdk_audio_g3::n_82431A68;
namespace n_82431F28 = pgr3_sdk_audio_g3::n_82431F28;
namespace n_8242FEC0 = pgr3_sdk_audio_g3::n_8242FEC0;
namespace n_8242FF28 = pgr3_sdk_audio_g3::n_8242FF28;
namespace n_8242EC54 = pgr3_sdk_audio_g3::n_8242EC54;
namespace n_8242EE24 = pgr3_sdk_audio_g3::n_8242EE24;
namespace n_8242F294 = pgr3_sdk_audio_g3::n_8242F294;
namespace n_8242F644 = pgr3_sdk_audio_g3::n_8242F644;
namespace n_8242ED64 = pgr3_sdk_audio_g3::n_8242ED64;
namespace n_8242F450 = pgr3_sdk_audio_g3::n_8242F450;
namespace n_8242F4E4 = pgr3_sdk_audio_g3::n_8242F4E4;
namespace n_8242F50C = pgr3_sdk_audio_g3::n_8242F50C;
namespace n_8242F66C = pgr3_sdk_audio_g3::n_8242F66C;
namespace n_8242EC08 = pgr3_sdk_audio_g3::n_8242EC08;
namespace n_8242EDD8 = pgr3_sdk_audio_g3::n_8242EDD8;
namespace n_8242FA98 = pgr3_sdk_audio_g3::n_8242FA98;
namespace n_8242FB00 = pgr3_sdk_audio_g3::n_8242FB00;
namespace n_8242FD60 = pgr3_sdk_audio_g3::n_8242FD60;
namespace n_8242FDD0 = pgr3_sdk_audio_g3::n_8242FDD0;
namespace n_8242FE48 = pgr3_sdk_audio_g3::n_8242FE48;
namespace n_8242FFD0 = pgr3_sdk_audio_g3::n_8242FFD0;

}  // namespace banjo::hand
