// Project Gotham Racing 4 (XDK 2.0.6132, title 4D5307F9): hand-written natives of the XAudio library's glue code (slice G3, 0x8291E000
// to 0x82932928: object methods of the engine, voices, submixes and their list handling, the COM-style object constructors,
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
// Kill switches, all default on: -DPGR4_SDK_AUDIO_G3_OFF=1 (every native here) or -DPGR4_SDK_AUDIO_G3_OFF_<ADDRESS>=1.
#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <rex/ppc/diet_ops.h>

#include <rex/ppc/context.h>
#include <simde/x86/sse2.h>
#include "cpu/banjo_hot_common.h"

#ifndef PGR4_SDK_AUDIO_G3_OFF
#define PGR4_SDK_AUDIO_G3_OFF 0
#endif

#ifdef PGR4_CALL_VIRTUAL
#define G3_CALL_VIRTUAL(fn) PGR4_CALL_VIRTUAL(fn)
#else
#define G3_CALL_VIRTUAL(fn) REX_CALL_INDIRECT_FUNC(fn)
#endif

namespace banjo::hand {

namespace pgr4_sdk_audio_g3 {

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;
using s32 = int32_t;
using i64 = int64_t;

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


// rlwinm-style helpers (IBM bit numbering: bit 0 is the most significant of 32)
[[gnu::always_inline]] constexpr u32 Rotl(u32 x, unsigned n) { n &= 31u; return n ? (x << n) | (x >> (32u - n)) : x; }
[[gnu::always_inline]] constexpr u32 MaskBits(unsigned mb, unsigned me) {  // mb <= me (no wrap)
  const u32 hi = 0xFFFFFFFFu >> mb;
  const u32 lo = 0xFFFFFFFFu << (31u - me);
  return hi & lo;
}
[[gnu::always_inline]] constexpr u32 Rlwinm(u32 x, unsigned sh, unsigned mb, unsigned me) { return Rotl(x, sh) & MaskBits(mb, me); }

// the 96-byte entry of the voice / context array: obj + 8 holds the array, the index is the low 32 bits of r4 (idx * 96 as
// the original's three shifts and adds make it)
[[gnu::always_inline]] inline u32 EntAddr(u8* base, u32 obj, u32 idx) { return idx * 96u + LdW(base, obj + 8u); }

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
constexpr u64 kEAccessDenied = 0xFFFFFFFF80070005ull; // lis r3,-32761; ori r3,r3,5

// A constant-size memcpy / memset call as the generated code makes it: REX_MEMCPY_CONST copies inline when it can (and writes the stack slot r1-8
// the original's memcpy saves r3 in), else makes the call. A guarded (Logged) run ends before it (the inline copy is not recorded).
#define G3_MEMCPY_CONST(n, call) do { if (s.Open()) [[unlikely]] return true; REX_MEMCPY_CONST(n, call); if (s.Stopped()) [[unlikely]] return true; } while (0)
// the library's critical section
constexpr u32 kCs = 0x82A7FEF4u;

// A virtual call under the critical section: CS enter; obj = r3 (or the word at r3 + 76); target = obj's vtable word SLOT;
// the arguments r4.. (NARGS of them, as they came in); CS leave; r3 = the call's result (LIVE: else a dead definition of the build).
// FRAME is the original's frame size.
template <u32 FRAME, bool VIA76, u32 SLOT, u32 NARGS, bool LIVE, class C, class S>
[[gnu::always_inline]] inline bool LockedVCall(PPCContext& __restrict ctx, u8* base, S& s) {
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64, a5 = ctx.r5.u64, a6 = ctx.r6.u64, a7 = ctx.r7.u64;
  G3_ENTER(FRAME);
  ctx.r3.u64 = SX(kCs);
  G3_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s));
  u64 obj = self;
  if constexpr (VIA76) obj = LdW(base, u32(self) + 76u);
  const u32 vt = LdW(base, u32(obj));
  ctx.r3.u64 = obj;
  if constexpr (NARGS >= 1) ctx.r4.u64 = a4;
  if constexpr (NARGS >= 2) ctx.r5.u64 = a5;
  if constexpr (NARGS >= 3) ctx.r6.u64 = a6;
  if constexpr (NARGS >= 4) ctx.r7.u64 = a7;
  const u32 fn = LdW(base, vt + SLOT);
  G3_VCALL(fn);
  const u64 res = ctx.r3.u64;
  ctx.r3.u64 = SX(kCs);
  G3_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  if constexpr (LIVE) ctx.r3.u64 = res; else { REX_DEAD_DEF(r3, ctx.r3.u64 = res); }
  G3_LEAVE();
  return true;
}
// ---------------------------------------------------------------------------------------------------------------------
constexpr u32 kLock = 0x82CAD214u;
#define G3_CALL_B(x) do { x; if (s.Stopped()) [[unlikely]] return false; } while (0)

// Enter: raise, acquire (unless already owned by this thread), owner / IRQL byte stored, depth + 1 stored. `depth` receives the depth
// the original keeps in its register; `raised` the raise's result. false: the guarded run ended.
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
// Leave: when the depth is not zero and this thread owns the lock: depth - 1 stored; at zero the owner and the IRQL byte are cleared, the
// spin lock released and the IRQL lowered to the saved byte.
template <class C, class S>
[[gnu::always_inline]] inline bool LockLeave(PPCContext& __restrict ctx, u8* base, S& s) {
  const u32 depth = LdW(base, kLock + 4u);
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
#define G3_ENTER_LOCK(depth, raised) \
  u32 depth = 0; u64 raised = 0; \
  if (!LockEnter<C>(ctx, base, s, depth, raised) || s.Stopped()) [[unlikely]] return true
#define G3_LEAVE_LOCK() if (!LockLeave<C>(ctx, base, s) || s.Stopped()) [[unlikely]] return true


// The spin lock enter / leave as the original inlines them: leaves the depth in `depth`. The lock's byte at +12 is read again at the release.
// ---------------------------------------------------------------------------------------------------------------------
// Leaves of the engine / voice objects (no guest calls): accessors, setters, small table walks, the counter array.
// ---------------------------------------------------------------------------------------------------------------------

// sub_8291E2B0: AddRef(this): the count at +4 is incremented; the stored word wraps, the returned register does not.
namespace n_8291E2B0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291E2B0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  const u64 n = u64(LdW(base, o + 4u)) + 1u;
  ctx.r3.u64 = n;
  G3_ST(StW(s, base, o + 4u, u32(n)));
  return true;
}
}

// sub_8291E2C8 / 8291E350: dispatch through a two-part table of 8-byte entries {fn0, fn1}: r4 = pointer to a key byte, key < 128 selects
// entry [this+12] + 8 * key (the count is the word at this+8), key >= 128 selects [this+20] + 8 * (key - 128) (the count at this+16).
// An entry whose two words are not both non-zero is no entry: E_NOTIMPL. Else a tail call: 8291E2C8 calls fn0 with (key pointer, r5),
// 8291E350 calls fn1 with (key pointer, r5 -> r4, r6 -> r5).
template <bool SECOND>
[[gnu::always_inline]] inline u32 TableEntry(u8* base, u32 self, u32 keyp) {
  const u32 key = LdB(base, keyp);
  u32 idx, tab;
  if (key > 127) {
    idx = key - 128u;
    if (!(idx < LdW(base, self + 16u))) return 0;
    tab = LdW(base, self + 20u);
  } else {
    idx = key;
    if (!(idx < LdW(base, self + 8u))) return 0;
    tab = LdW(base, self + 12u);
  }
  const u32 e = (idx << 3) + tab;
  if (LdW(base, e + 4u) == 0) return 0;
  if (LdW(base, e + 0u) == 0) return 0;
  return e;
}
namespace n_8291E2C8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291E2C8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 e = TableEntry<false>(base, ctx.r3.u32, ctx.r4.u32);
  ctx.r3.u64 = ctx.r4.u64;
  if (e == 0) { ctx.r3.u64 = kENotImpl; return true; }
  const u32 fn = LdW(base, e);
  ctx.r4.u64 = ctx.r5.u64;
  G3_VCALL(fn);
  return true;
}
}
namespace n_8291E350 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291E350)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 e = TableEntry<true>(base, ctx.r3.u32, ctx.r4.u32);
  ctx.r3.u64 = ctx.r4.u64;
  ctx.r4.u64 = ctx.r5.u64;
  if (e == 0) { ctx.r3.u64 = kENotImpl; return true; }
  const u32 fn = LdW(base, e + 4u);
  ctx.r5.u64 = ctx.r6.u64;
  G3_VCALL(fn);
  return true;
}
}

// sub_8291E250 / 8291E270 / 8291E290: from an interface pointer to its object (this - 8; null stays null) and a tail call of the
// object's vtable slot 2 / 5 / 6. A null this makes the original read the vtable at address 0: declined.
#define G3_ITF_TAIL(OFF) \
  template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { \
    if (kOff) return false; \
    if (ctx.r3.u32 == 0) [[unlikely]] return false; \
    ctx.r3.s64 = ctx.r3.s64 - 8; \
    const u32 vt = LdW(base, ctx.r3.u32); \
    const u32 fn = LdW(base, vt + (OFF)); \
    G3_VCALL(fn); \
    return true; \
  }
namespace n_8291E250 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291E250)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G3_ITF_TAIL(8)
}
namespace n_8291E270 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291E270)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G3_ITF_TAIL(20)
}
namespace n_8291E290 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291E290)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G3_ITF_TAIL(24)
}

// sub_8291E5E0: for the byte list {count at r4[0]; bytes at *(r4+4)}: each byte minus 128 indexes the 8-byte entry array at this+20 (count at
// this+16); an entry whose two words are both non-zero has both words cleared. The count and the list pointer are read again every pass.
namespace n_8291E5E0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291E5E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32, l = ctx.r4.u32;
  u32 i = 0;
  if (LdB(base, l) != 0) {
    do {
      const u32 idx = LdB(base, LdW(base, l + 4u) + i) - 128u;
      if (idx < LdW(base, o + 16u)) {
        const u32 e = (idx << 3) + LdW(base, o + 20u);
        if (LdW(base, e + 4u) != 0 && LdW(base, e) != 0) {
          G3_ST(StW(s, base, e, 0));
          G3_ST(StW(s, base, e + 4u, 0));
        }
      }
      i += 1u;
    } while (i < LdB(base, l));
  }
  ctx.r3.u64 = 0;
  return true;
}
}

// sub_8291E658: size of a format description: p = *this; 8 * max over its n records (n = byte at p[0], 12-byte records at p[4]) of
// (the record's first byte + 1); 0 for a null this / p or no records.
namespace n_8291E658 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291E658)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S&) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  ctx.r3.u64 = 0;
  if (self == 0) return true;
  const u32 p = LdW(base, self);
  if (p == 0) return true;
  u32 n = LdB(base, p), mx = 0;
  if (n != 0) {
    u32 rec = LdW(base, p + 4u);
    do {
      const u32 v = LdB(base, rec) + 1u;
      if (v > mx) mx = v;
      n -= 1u; rec += 12u;
    } while (n != 0);
  }
  ctx.r3.u64 = u32(mx << 3);
  return true;
}
}

// sub_8291E8F8: fills a 8-byte format record at r4 from the description r3: out[0] = 0, out[1] = (description byte 0 == 4: the sum of the
// bytes at 12 + 8 * i, i < count (byte at +4); else the byte at +4), out word 4 = 48000.
namespace n_8291E8F8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291E8F8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 d = ctx.r3.u32, out = ctx.r4.u32;
  u32 v;
  if (LdB(base, d) == 4u) {
    const u32 cnt = LdB(base, d + 4u);
    u64 sum = 0;
    if (cnt != 0) {
      u32 i = 0;
      do {
        sum += LdB(base, d + (i << 3) + 12u);
        i = (i + 1u) & 0xFFu;
      } while (i < cnt);
    }
    v = u32(sum);
  } else {
    v = LdB(base, d + 4u);
  }
  G3_ST(StB(s, base, out + 1u, v));
  G3_ST(StB(s, base, out, 0));
  G3_ST(StW(s, base, out + 4u, 48000));
  return true;
}
}

// sub_8291EAB0: the voice record of this thread: [engine at 0x82CAD284] + 8 * (byte at r13 + 268), its word at +12.
namespace n_8291EAB0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291EAB0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S&) {
  if (kOff) return false;
  const u32 eng = LdW(base, 0x82CAD284u);
  ctx.r3.u64 = LdW(base, ((LdB(base, ctx.r13.u32 + 268u) << 3) + eng) + 12u);
  return true;
}
}

// sub_8291EF08 / 8291EF18: GetWord48 / GetByte12: *out = this[48] (word) / this[12] (byte); returns 0.
namespace n_8291EF08 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291EF08)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 v = LdW(base, ctx.r3.u32 + 48u);
  ctx.r3.u64 = 0;
  G3_ST(StW(s, base, ctx.r4.u32, v));
  return true;
}
}
namespace n_8291EF18 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291EF18)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 v = LdB(base, ctx.r3.u32 + 12u);
  ctx.r3.u64 = 0;
  G3_ST(StB(s, base, ctx.r4.u32, v));
  return true;
}
}
// sub_8291EF28: *out = the two words at this+52, this+56 (the second read after the first store); returns 0.
namespace n_8291EF28 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291EF28)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 p = ctx.r3.u32 + 52u, out = ctx.r4.u32;
  ctx.r3.u64 = 0;
  G3_ST(StW(s, base, out, LdW(base, p)));
  G3_ST(StW(s, base, out + 4u, LdW(base, p + 4u)));
  return true;
}
}
// sub_8291EF48: returns E_FAIL.
namespace n_8291EF48 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291EF48)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8*, S&) {
  if (kOff) return false;
  ctx.r3.u64 = kEFail;
  return true;
}
}

// sub_8291F8C0: describes a source in the 32-byte format record at r4 (eight zero words first, then fields of the description r3: byte 1,
// 48000 at +4, words 12 / 20 / 24, bytes 8 / 9 (1 / 6 when zero), word 16). The record may overlap the description: same order as the original.
namespace n_8291F8C0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291F8C0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 d = ctx.r3.u32, o = ctx.r4.u32;
  for (u32 i = 0; i < 8; ++i) G3_ST(StWs(s, base, o + 4u * i, 0));
  G3_ST(StBs(s, base, o, 0));
  G3_ST(StBs(s, base, o + 1u, LdB(base, d + 1u)));
  G3_ST(StWs(s, base, o + 4u, 48000));
  G3_ST(StWs(s, base, o + 8u, LdW(base, d + 12u)));
  G3_ST(StWs(s, base, o + 16u, LdW(base, d + 20u)));
  G3_ST(StWs(s, base, o + 20u, LdW(base, d + 24u)));
  { u32 v = LdB(base, d + 8u); if (v == 0) v = 1; G3_ST(StBs(s, base, o + 24u, v)); }
  { u32 v = LdB(base, d + 9u); if (v == 0) v = 6; G3_ST(StBs(s, base, o + 25u, v)); }
  G3_ST(StWs(s, base, o + 28u, LdW(base, d + 16u)));
  return true;
}
}
// sub_8291FAC8: GetByte61: *out = this[61]; returns 0.
namespace n_8291FAC8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291FAC8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 v = LdB(base, ctx.r3.u32 + 61u);
  ctx.r3.u64 = 0;
  G3_ST(StB(s, base, ctx.r4.u32, v));
  return true;
}
}

// sub_8291FEF0: counter(r3) += r4 atomically: the word at 0x82CAD288 + 4 * r3 (a compare-and-swap loop); returns 0.
namespace n_8291FEF0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291FEF0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 ea = u32(ctx.r3.u32 << 2) + 0x82CAD288u;
  const u64 add = ctx.r4.u64;
  for (;;) {
    const u32 reserved = *reinterpret_cast<u32*>(REX_RAW_ADDR(ea));
    const u64 r9 = __builtin_bswap32(reserved);
    const u64 r8 = add + r9;
    if (!s.Note(ea, 4)) [[unlikely]] return true;
    if (REX_GUEST_CAS_C(ea, reinterpret_cast<uint32_t*>(REX_RAW_ADDR(ea)), s32(reserved), __builtin_bswap32(u32(r8)))) break;
  }
  ctx.r3.u64 = 0;
  return true;
}
}
// sub_8291FF28: for the seven counters at 0x82CAD288: the value is moved to the snapshot word 28 bytes after it and the counter cleared.
namespace n_8291FF28 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291FF28)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  for (u32 i = 0; i < 28u; i += 4u) {
    const u32 v = LdW(base, 0x82CAD288u + i);
    G3_ST(StW(s, base, 0x82CAD288u + i, 0));
    G3_ST(StW(s, base, 0x82CAD288u + i + 28u, v));
  }
  ctx.r3.u64 = 0;
  return true;
}
}

// sub_8291FF60: the nearest entry of the sorted table at 0x822466D8 (1230 words) for r3 clamped to [1, 9973]: a binary search that stops when
// the middle does not move; the table value found is returned.
namespace n_8291FF60 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291FF60)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S&) {
  if (kOff) return false;
  const u32 key = ctx.r3.u32;
  if (key <= 1u) { ctx.r3.u64 = 1; return true; }
  if (key >= 9973u) { ctx.r3.u64 = 9973; return true; }
  constexpr u32 tab = 0x822466D8u;
  u64 lo = 0, hi = 1229;
  u32 mid = 1;
  for (;;) {
    const u32 prev = mid;
    mid = u32(hi + lo) >> 1;
    const u32 v = LdW(base, tab + u32(mid << 2));
    if (v == key) break;
    if (v < key) lo = u64(mid) + 1u; else hi = u64(i64(mid) - 1);
    if (mid == prev) break;
  }
  ctx.r3.u64 = LdW(base, tab + u32(mid << 2));
  return true;
}
}

// sub_82920158: initialises two empty circular lists: this = {this, this, 0}, and the list head at this+12 = {this+12, this+12, 0 at +20}
// (word 8 and word 20 cleared).
namespace n_82920158 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82920158)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  G3_ST(StW(s, base, o, o));
  G3_ST(StW(s, base, o + 4u, o));
  G3_ST(StW(s, base, o + 8u, 0));
  G3_ST(StW(s, base, o + 20u, 0));
  G3_ST(StW(s, base, o + 12u, o + 12u));
  G3_ST(StW(s, base, o + 16u, o + 12u));
  return true;
}
}

// sub_82930CA0: advances the cursor at this+16 by r4 rounded up to a multiple of 4.
namespace n_82930CA0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930CA0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  const u32 add = (ctx.r4.u32 + 3u) & ~3u;
  G3_ST(StW(s, base, o + 16u, add + LdW(base, o + 16u)));
  return true;
}
}
// sub_82930E18: this[16] - this[20] (a size: the cursor minus the base).
namespace n_82930E18 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930E18)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S&) {
  if (kOff) return false;
  ctx.r3.s64 = i64(LdW(base, ctx.r3.u32 + 16u)) - i64(LdW(base, ctx.r3.u32 + 20u));
  return true;
}
}
// sub_82931BD0: this+52 (two words) = *r4 (two words).
namespace n_82931BD0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931BD0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32 + 52u, in = ctx.r4.u32;
  G3_ST(StW(s, base, o, LdW(base, in)));
  G3_ST(StW(s, base, o + 4u, LdW(base, in + 4u)));
  return true;
}
}
// sub_82931EC0 / 82931EF8: GetByte5 / SetByte5 of the 8-byte slot [byte r4] of the table at this+36 (count byte at this+60):
// an index at or above the count is E_INVALIDARG; else the byte at slot + 5 is stored through r5 / set from r5; returns 0.
namespace n_82931EC0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931EC0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32, i = ctx.r4.u32 & 0xFFu;
  if (!(i < LdB(base, o + 60u))) { ctx.r3.u64 = kEInvalidArg; return true; }
  const u32 v = LdB(base, (i << 3) + LdW(base, o + 36u) + 5u);
  ctx.r3.u64 = 0;
  G3_ST(StB(s, base, ctx.r5.u32, v));
  return true;
}
}
namespace n_82931EF8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931EF8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32, i = ctx.r4.u32 & 0xFFu;
  if (!(i < LdB(base, o + 60u))) { ctx.r3.u64 = kEInvalidArg; return true; }
  const u32 e = (i << 3) + LdW(base, o + 36u);
  ctx.r3.u64 = 0;
  G3_ST(StB(s, base, e + 5u, ctx.r5.u32));
  return true;
}
}
// sub_82931E30 / 82931E78: forwards to the object in slot [byte r4] of the table at this+36 (8-byte slots, the object pointer first; count byte
// at this+60): an index at or above the count is E_INVALIDARG; else a tail call of that object's vtable slot 3 / 4 with
// (object, r5 as r4... : r3 = object, r4 = the original r5, r5 = the original r6, r6 = the original r7).
#define G3_SLOT_FWD(OFF) \
  template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { \
    if (kOff) return false; \
    const u32 o = ctx.r3.u32, i = ctx.r4.u32 & 0xFFu; \
    if (!(i < LdB(base, o + 60u))) { ctx.r3.u64 = kEInvalidArg; return true; } \
    const u64 a5 = ctx.r5.u64; \
    ctx.r5.u64 = ctx.r6.u64; \
    ctx.r6.u64 = ctx.r7.u64; \
    ctx.r4.u64 = a5; \
    const u32 obj = LdW(base, (i << 3) + LdW(base, o + 36u)); \
    ctx.r3.u64 = obj; \
    const u32 fn = LdW(base, LdW(base, obj) + (OFF)); \
    G3_VCALL(fn); \
    return true; \
  }
namespace n_82931E30 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931E30)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G3_SLOT_FWD(12)
}
namespace n_82931E78 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931E78)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G3_SLOT_FWD(16)
}
// ---------------------------------------------------------------------------------------------------------------------
// Natives that make calls (no lock): tail glue, constructors / destructors, factories of the engine and voice objects.
// The allocator is the library's pool 0x82CAD22C: sub_82915AF0(pool, size, count) allocates, sub_82915B00(pool, ptr, size) frees.
// ---------------------------------------------------------------------------------------------------------------------
constexpr u32 kPool = 0x82CAD22Cu;      // lis r11,-32053; addi r3,r11,-11732
constexpr u32 kTag0 = 24962u << 16;     // lis r5,24962
constexpr u32 kTag4 = (24962u << 16) | 4u;

// sub_8291FAD8: a tail call of sub_82931680.
namespace n_8291FAD8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291FAD8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  C::sub_82931680(ctx, base, s);
  return true;
}
}
// sub_82930688: r3 = the engine pointer (word 0x82CAD284), tail call of sub_8291DB98.
namespace n_82930688 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930688)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.u64 = LdW(base, 0x82CAD284u);
  C::sub_8291DB98(ctx, base, s);
  return true;
}
}
// sub_82930E10 / 82930E28 / 82930E30: adjustor thunks: r3 -= 4, tail call of sub_82930EA0 / 82930F00 / 82930F78.
namespace n_82930E10 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930E10)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 - 4;
  C::__imp__sub_82930EA0(ctx, base, s);
  return true;
}
}
namespace n_82930E28 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930E28)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 - 4;
  C::__imp__sub_82930F00(ctx, base, s);
  return true;
}
}
namespace n_82930E30 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930E30)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.s64 - 4;
  C::__imp__sub_82930F78(ctx, base, s);
  return true;
}
}

// A method that calls one callee with this (the callee's own r4 / r5 are the caller's) and returns this: 8291F3B0 (sub_8291EDB8),
// 8291FC50 (sub_8291F9B8), 82930718 (sub_829305B8, spelled __imp__), 829311C8 (sub_82931F30, then vtable word 0x82247E80).
#define G3_CALL_THIS(FRAME, CALLEE) \
  template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { \
    if (kOff) return false; \
    const u64 self = ctx.r3.u64; \
    G3_ENTER(FRAME); \
    G3_CALL(C::CALLEE(ctx, base, s)); \
    ctx.r3.u64 = self; \
    G3_LEAVE(); \
    return true; \
  }
namespace n_8291F3B0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291F3B0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G3_CALL_THIS(96, sub_8291EDB8)
}
namespace n_8291FC50 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291FC50)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G3_CALL_THIS(96, sub_8291F9B8)
}
namespace n_82930718 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930718)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G3_CALL_THIS(96, __imp__sub_829305B8)
}
namespace n_829311C8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_829311C8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(96);
  G3_CALL(C::sub_82931F30(ctx, base, s));
  G3_ST(StW(s, base, u32(self), 0x82247E80u));
  ctx.r3.u64 = self;
  G3_LEAVE();
  return true;
}
}

// sub_82920060: calls sub_8291FFD8 (the list drain) for the list head at this+12, then for this; returns the second call's result.
namespace n_82920060 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82920060)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(96);
  ctx.r3.s64 = i64(self) + 12;
  G3_CALL(C::__imp__sub_8291FFD8(ctx, base, s));
  ctx.r3.u64 = self;
  G3_CALL(C::__imp__sub_8291FFD8(ctx, base, s));
  G3_LEAVE();
  return true;
}
}
// sub_8291FFD8: drains a circular list: while sub_82913490(this, 0, 1) returns a non-zero node offset, the node at [this+8] + offset is
// unlinked (its neighbours joined, itself made empty) unless it is already alone.
namespace n_8291FFD8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291FFD8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(96);
  ctx.r5.s64 = 1; ctx.r4.s64 = 0;
  G3_CALL(C::__imp__sub_82913490(ctx, base, s));
  while (ctx.r3.u32 != 0) {
    const u32 node = LdW(base, u32(self) + 8u) + ctx.r3.u32;
    const u32 next = LdW(base, node);
    if (next != node) {
      const u32 prev = LdW(base, node + 4u);
      G3_ST(StW(s, base, next + 4u, prev));
      const u32 n2 = LdW(base, node + 4u), p2 = LdW(base, node);
      G3_ST(StW(s, base, n2, p2));
      G3_ST(StW(s, base, node + 4u, node));
      G3_ST(StW(s, base, node, node));
    }
    ctx.r5.s64 = 1; ctx.r4.s64 = 0; ctx.r3.u64 = self;
    G3_CALL(C::__imp__sub_82913490(ctx, base, s));
  }
  G3_LEAVE();
  return true;
}
}

// sub_8291E7D0: destructor part: vtable word 0x822465F0, the buffer at this+20 (if any) freed (pool, ptr, tag 0x61820004) and cleared,
// vtable word 0x82245350; returns this.
namespace n_8291E7D0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291E7D0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(96);
  ctx.r4.u64 = LdW(base, u32(self) + 20u);
  G3_ST(StW(s, base, u32(self), 0x822465F0u));
  if (ctx.r4.u32 != 0) {
    ctx.r5.u64 = kTag4;
    REX_DEAD_DEF(r3, ctx.r3.u64 = SX(kPool));
    G3_CALL(C::__imp__sub_82915B00(ctx, base, s));
    G3_ST(StW(s, base, u32(self) + 20u, 0));
  }
  G3_ST(StW(s, base, u32(self), 0x82245350u));
  ctx.r3.u64 = self;
  G3_LEAVE();
  return true;
}
}
// sub_8291E840: *out(r4) = 24 + sub_8291E658(this) (the format size); returns 0.
namespace n_8291E840 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291E840)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 out = ctx.r4.u32;
  G3_ENTER(96);
  G3_CALL(C::__imp__sub_8291E658(ctx, base, s));
  const u64 r11 = ctx.r3.u64 + 24u;
  ctx.r3.u64 = 0;
  G3_ST(StWs(s, base, out, u32(r11)));
  G3_LEAVE();
  return true;
}
}
// sub_82930CB8: SetSize(this, size): nothing (0) for a null storage size at this+16; else this+12 = r4, the buffer (pool, this[16], r4)
// allocated into this+24; E_OUTOFMEMORY when it fails.
namespace n_82930CB8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930CB8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(96);
  ctx.r5.u64 = ctx.r4.u64;
  ctx.r4.u64 = LdW(base, u32(self) + 16u);
  if (ctx.r4.u32 == 0) { ctx.r3.u64 = 0; G3_LEAVE(); return true; }
  G3_ST(StW(s, base, u32(self) + 12u, ctx.r5.u32));
  ctx.r3.u64 = SX(kPool);
  G3_CALL(C::__imp__sub_82915AF0(ctx, base, s));
  G3_ST(StW(s, base, u32(self) + 24u, ctx.r3.u32));
  if (ctx.r3.u32 == 0) ctx.r3.u64 = kEOutOfMemory; else ctx.r3.u64 = 0;
  G3_LEAVE();
  return true;
}
}
// sub_82930DA0: destructor part of the buffer object: vtable words 0x82247E50 / 0x82247E28, the buffer at this+24 (if any) freed with the size
// at this+12 and cleared, vtable word 4 = 0x82245350.
namespace n_82930DA0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930DA0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(96);
  ctx.r4.u64 = LdW(base, u32(self) + 24u);
  G3_ST(StW(s, base, u32(self), 0x82247E50u));
  G3_ST(StW(s, base, u32(self) + 4u, 0x82247E28u));
  if (ctx.r4.u32 != 0) {
    ctx.r5.u64 = LdW(base, u32(self) + 12u);
    REX_DEAD_DEF(r3, ctx.r3.u64 = SX(kPool));
    G3_CALL(C::__imp__sub_82915B00(ctx, base, s));
    G3_ST(StW(s, base, u32(self) + 24u, 0));
  }
  G3_ST(StW(s, base, u32(self) + 4u, 0x82245350u));
  G3_LEAVE();
  return true;
}
}
// sub_82930E38: deleting destructor through an interface pointer: the object's vtable slot 0 is called with (this, 1) (the size word this[8] is
// read before), then the block at this - 4 is freed (pool, ptr, size).
namespace n_82930E38 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930E38)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(112);
  const u32 vt = LdW(base, u32(self));
  const u64 blk = u64(i64(self) - 4);
  const u64 sz = LdW(base, u32(self) + 8u);
  ctx.r4.s64 = 1;
  const u32 fn = LdW(base, vt);
  G3_VCALL(fn);
  if (u32(blk) != 0) {
    ctx.r5.u64 = sz;
    ctx.r3.u64 = SX(kPool);
    ctx.r4.u64 = blk;
    G3_CALL(C::__imp__sub_82915B00(ctx, base, s));
  }
  G3_LEAVE();
  return true;
}
}
// The three destructor wrappers of the buffer object: set vtable words, call sub_82930DA0, free the block when bit 0 of r4 is set; return this.
// 82930EA0: (no vtable words; frees with r5 = 0x61820000) 82930F00: (words 0x82247E50 / 0x82247E3C; r5 = 1) 82930F78: (words 0x82247E50 / 0x82247E68,
// this[24] = 0; no free).
namespace n_82930EA0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930EA0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, flags = ctx.r4.u64;
  G3_ENTER(112);
  G3_CALL(C::__imp__sub_82930DA0(ctx, base, s));
  if ((flags & 1u) != 0) {
    ctx.r5.u64 = kTag0;
    REX_DEAD_DEF(r3, ctx.r3.u64 = SX(kPool));
    ctx.r4.u64 = self;
    G3_CALL(C::__imp__sub_82915B00(ctx, base, s));
  }
  ctx.r3.u64 = self;
  G3_LEAVE();
  return true;
}
}
namespace n_82930F00 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930F00)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, flags = ctx.r4.u64;
  G3_ENTER(112);
  G3_ST(StW(s, base, u32(self), 0x82247E50u));
  G3_ST(StW(s, base, u32(self) + 4u, 0x82247E3Cu));
  G3_CALL(C::__imp__sub_82930DA0(ctx, base, s));
  if ((flags & 1u) != 0) {
    ctx.r5.s64 = 1;
    REX_DEAD_DEF(r3, ctx.r3.u64 = SX(kPool));
    ctx.r4.u64 = self;
    G3_CALL(C::__imp__sub_82915B00(ctx, base, s));
  }
  ctx.r3.u64 = self;
  G3_LEAVE();
  return true;
}
}
namespace n_82930F78 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930F78)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(96);
  G3_ST(StW(s, base, u32(self), 0x82247E50u));
  G3_ST(StW(s, base, u32(self) + 4u, 0x82247E68u));
  G3_ST(StW(s, base, u32(self) + 24u, 0));
  G3_CALL(C::__imp__sub_82930DA0(ctx, base, s));
  ctx.r3.u64 = self;
  G3_LEAVE();
  return true;
}
}
// sub_82930FC8: creates the 28-byte buffer object (pool, 28, 1): vtable words, count 1 at +8, fields +12..+24 zero; *r3 = the object; returns 0, or
// E_OUTOFMEMORY.
namespace n_82930FC8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930FC8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 outp = ctx.r3.u64;
  G3_ENTER(96);
  ctx.r5.s64 = 1; ctx.r4.s64 = 28;
  ctx.r3.u64 = SX(kPool);
  G3_CALL(C::__imp__sub_82915AF0(ctx, base, s));
  const u32 o = ctx.r3.u32;
  if (o == 0) { ctx.r3.u64 = kEOutOfMemory; G3_LEAVE(); return true; }
  G3_ST(StW(s, base, o + 8u, 1));
  G3_ST(StW(s, base, o + 4u, 0x82245350u));
  G3_ST(StW(s, base, o, 0x82247E50u));
  ctx.r3.u64 = 0;
  G3_ST(StW(s, base, o + 4u, 0x82247E3Cu));
  G3_ST(StW(s, base, o + 12u, 0));
  G3_ST(StW(s, base, o + 16u, 0));
  G3_ST(StW(s, base, o + 20u, 0));
  G3_ST(StW(s, base, o + 24u, 0));
  G3_ST(StW(s, base, u32(outp), o));
  G3_LEAVE();
  return true;
}
}
// sub_82931078: creates the 28-byte header + r4 byte object with a payload at +28 (pool, r4 + 28, this): fields +12 = this, +16 = r4, +20 = 0,
// +24 = payload pointer; *r5 = the object; returns 0, or E_OUTOFMEMORY.
namespace n_82931078 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931078)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64, outp = ctx.r5.u64;
  G3_ENTER(112);
  ctx.r5.u64 = self;
  ctx.r4.s64 = i64(a4) + 28;
  ctx.r3.u64 = SX(kPool);
  G3_CALL(C::__imp__sub_82915AF0(ctx, base, s));
  const u32 o = ctx.r3.u32;
  if (o == 0) { ctx.r3.u64 = kEOutOfMemory; G3_LEAVE(); return true; }
  G3_ST(StW(s, base, o + 4u, 0x82245350u));
  ctx.r3.u64 = 0;
  G3_ST(StW(s, base, o + 8u, 1));
  G3_ST(StW(s, base, o, 0x82247E50u));
  G3_ST(StW(s, base, o + 4u, 0x82247E68u));
  G3_ST(StW(s, base, o + 12u, u32(self)));
  G3_ST(StW(s, base, o + 20u, 0));
  G3_ST(StW(s, base, o + 16u, u32(a4)));
  G3_ST(StW(s, base, o + 24u, o + 28u));
  G3_ST(StW(s, base, u32(outp), o));
  G3_LEAVE();
  return true;
}
}
// sub_82931208: SetSomething(this, r4, r5): sub_82931BD0(this, r4) then this->vtable[9](this, r5).
namespace n_82931208 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931208)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a5 = ctx.r5.u64;
  G3_ENTER(112);
  G3_CALL(C::sub_82931BD0(ctx, base, s));
  const u32 vt = LdW(base, u32(self));
  ctx.r4.u64 = a5;
  ctx.r3.u64 = self;
  const u32 fn = LdW(base, vt + 36u);
  G3_VCALL(fn);
  G3_LEAVE();
  return true;
}
}
// The destructor wrappers with a deleting flag that free through the pool: 82931920 (sub_829315E0, tag 0x61820000, __imp__ free),
// 82931FD0 (sub_82931CD0); the object is freed when bit 0 of r4 is set; returns this.
#define G3_DELETING(CALLEE) \
  template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { \
    if (kOff) return false; \
    const u64 self = ctx.r3.u64, flags = ctx.r4.u64; \
    G3_ENTER(112); \
    G3_CALL(C::CALLEE(ctx, base, s)); \
    if ((flags & 1u) != 0) { \
      ctx.r5.u64 = kTag0; \
      REX_DEAD_DEF(r3, ctx.r3.u64 = SX(kPool)); \
      ctx.r4.u64 = self; \
      G3_CALL(C::__imp__sub_82915B00(ctx, base, s)); \
    } \
    ctx.r3.u64 = self; \
    G3_LEAVE(); \
    return true; \
  }
namespace n_82931920 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931920)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G3_DELETING(sub_829315E0)
}
namespace n_82931FD0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931FD0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G3_DELETING(sub_82931CD0)
}

// sub_82930870: r = sub_82931B00(this); when it is not negative: sub_829156B0(this[32], 0, 3); returns r.
namespace n_82930870 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930870)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(112);
  G3_CALL(C::sub_82931B00(ctx, base, s));
  const u64 r = ctx.r3.u64;
  if (ctx.r3.s32 >= 0) {
    ctx.r5.s64 = 3;
    ctx.r3.u64 = LdW(base, u32(self) + 32u);
    ctx.r4.s64 = 0;
    G3_CALL(C::__imp__sub_829156B0(ctx, base, s));
  }
  ctx.r3.u64 = r;
  G3_LEAVE();
  return true;
}
}
// sub_829308C8: nothing (0) when bit 0 of the byte at this+61 is set; else sub_829156B0(this[32], 0, 3) then sub_829321C8(this).
namespace n_829308C8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_829308C8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(96);
  if ((LdB(base, u32(self) + 61u) & 1u) != 0) { ctx.r3.u64 = 0; G3_LEAVE(); return true; }
  ctx.r5.s64 = 3;
  ctx.r3.u64 = LdW(base, u32(self) + 32u);
  ctx.r4.s64 = 0;
  G3_CALL(C::__imp__sub_829156B0(ctx, base, s));
  ctx.r3.u64 = self;
  G3_CALL(C::sub_829321C8(ctx, base, s));
  G3_LEAVE();
  return true;
}
}
// sub_8291F850: r = sub_82931B00(this); when it is not negative: sub_82915588(this[32] ? this[32] - 8 : 0, this + 52, 3) and the counter
// sub_8291FEF0(1, 1) (counter 1 += 1); returns r.
namespace n_8291F850 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291F850)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(112);
  G3_CALL(C::sub_82931B00(ctx, base, s));
  const u64 r = ctx.r3.u64;
  if (ctx.r3.s32 >= 0) {
    const u64 w = LdW(base, u32(self) + 32u);
    ctx.r3.s64 = i64(w) - 8;
    if (u32(w) == 0) ctx.r3.s64 = 0;
    ctx.r5.s64 = 3;
    ctx.r4.s64 = i64(self) + 52;
    G3_CALL(C::sub_82915588(ctx, base, s));
    ctx.r4.s64 = 1;
    ctx.r3.s64 = 1;
    G3_CALL(C::__imp__sub_8291FEF0(ctx, base, s));
  }
  ctx.r3.u64 = r;
  G3_LEAVE();
  return true;
}
}
// sub_8291F940: Open(this, r4 record): a 12-byte record {0, byte r4[1], 48000} is built on the stack; sub_82931208(this, record); when that
// is not negative: sub_829156B0(this[32], this + 52, 3); returns the first result.
namespace n_8291F940 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291F940)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 b1 = LdB(base, ctx.r4.u32 + 1u);
  G3_ENTER(112);
  G3_ST(StBs(s, base, sp1 + 81u, b1));
  G3_ST(StBs(s, base, sp1 + 80u, 0));
  G3_ST(StWs(s, base, sp1 + 84u, 48000));
  ctx.r4.s64 = i64(sp1) + 80;
  G3_CALL(C::__imp__sub_82931208(ctx, base, s));
  const u64 r = ctx.r3.u64;
  if (ctx.r3.s32 >= 0) {
    ctx.r5.s64 = 3;
    ctx.r3.u64 = LdW(base, u32(self) + 32u);
    ctx.r4.s64 = i64(self) + 52;
    G3_CALL(C::__imp__sub_829156B0(ctx, base, s));
  }
  ctx.r3.u64 = r;
  G3_LEAVE();
  return true;
}
}
// sub_8291FAE0: Open2(this, r4 description): the format record at the stack (sub_8291F8C0(desc, record)); r = sub_82931310(this, record);
// when it is not negative: sub_829156B0(this[32], 0, 3); returns r.
namespace n_8291FAE0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291FAE0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(144);
  ctx.r3.u64 = ctx.r4.u64;
  ctx.r4.s64 = i64(sp1) + 80;
  G3_CALL(C::__imp__sub_8291F8C0(ctx, base, s));
  ctx.r4.s64 = i64(sp1) + 80;
  ctx.r3.u64 = self;
  G3_CALL(C::sub_82931310(ctx, base, s));
  const u64 r = ctx.r3.u64;
  if (ctx.r3.s32 >= 0) {
    ctx.r5.s64 = 3;
    ctx.r3.u64 = LdW(base, u32(self) + 32u);
    ctx.r4.s64 = 0;
    G3_CALL(C::__imp__sub_829156B0(ctx, base, s));
  }
  ctx.r3.u64 = r;
  G3_LEAVE();
  return true;
}
}
// sub_82930628: r = sub_829328B8(this, r4, ...); when it is not negative: the object at this+68, vtable slot 6 (offset 24) with (obj, *r4, 0).
namespace n_82930628 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930628)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64;
  G3_ENTER(112);
  G3_CALL(C::__imp__sub_829328B8(ctx, base, s));
  if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
  ctx.r3.u64 = LdW(base, u32(self) + 68u);
  ctx.r5.s64 = 0;
  ctx.r4.u64 = LdW(base, u32(a4));
  const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 24u);
  G3_VCALL(fn);
  G3_LEAVE();
  return true;
}
}
// sub_82930698: the voice table of an object: obj = r4; its vtable slot 13 (offset 52) fills a record at the stack; the record's first byte selects:
// 0 -> this + 80, 1 -> this[124] + 44 * (byte at obj+76), else 0.
namespace n_82930698 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930698)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, obj = ctx.r4.u64;
  G3_ENTER(112);
  ctx.r4.s64 = i64(sp1) + 80;
  ctx.r3.u64 = obj;
  const u32 fn = LdW(base, LdW(base, u32(obj)) + 52u);
  G3_VCALL(fn);
  const u32 kind = LdB(base, sp1 + 80u);
  if (kind < 1u) ctx.r3.s64 = i64(self) + 80;
  else if (kind == 1u) ctx.r3.u64 = u64(u32(LdB(base, u32(obj) + 76u) * 44u)) + LdW(base, u32(self) + 124u);
  else ctx.r3.u64 = 0;
  G3_LEAVE();
  return true;
}
}
// sub_82930A10: SizeOf(desc r3, out r4): the format record {0, 6, 48000, desc words 0 / 4 / 8 at +8 / +16 / +20} is built at the stack, sub_82931BE8(record,
// &size); when that is not negative *out = size + 28; returns its result.
namespace n_82930A10 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930A10)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 desc = ctx.r3.u32, out = ctx.r4.u32;
  G3_ENTER(144);
  G3_ST(StDs(s, base, sp1 + 96u, 0));
  G3_ST(StDs(s, base, sp1 + 104u, 0));
  G3_ST(StDs(s, base, sp1 + 112u, 0));
  G3_ST(StBs(s, base, sp1 + 96u, 0));
  G3_ST(StBs(s, base, sp1 + 97u, 6));
  G3_ST(StWs(s, base, sp1 + 100u, 48000));
  if (desc != 0) {
    G3_ST(StWs(s, base, sp1 + 104u, LdW(base, desc)));
    G3_ST(StWs(s, base, sp1 + 112u, LdW(base, desc + 4u)));
    G3_ST(StWs(s, base, sp1 + 116u, LdW(base, desc + 8u)));
  }
  ctx.r4.s64 = i64(sp1) + 80;
  ctx.r3.s64 = i64(sp1) + 96;
  G3_CALL(C::sub_82931BE8(ctx, base, s));
  if (ctx.r3.s32 >= 0) {
    G3_ST(StWs(s, base, out, LdW(base, sp1 + 80u) + 28u));
  }
  G3_LEAVE();
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// Natives that make calls (no lock of their own): factories, constructors, list walks, virtual dispatch over the object arrays.
// Stores through r1 / the zeroing of stack records are not carded (REX_STORE_D_U32 / REX_SD); stores through other pointers are (_C).
// ---------------------------------------------------------------------------------------------------------------------

// sub_8291E150: CreateVoice(this, r4 = allocator interface, r5 = out): sub_8291D0A0(this, &size) gives the extra size; sub_82931118 (tag 0x61820005,
// size + 372) gets the allocator object into the stack word 156(r1) (the caller's frame); the allocator (vtable slot 5) allocates 372 bytes, sub_8291DCB0
// builds the object, sub_8291DDB0 initialises it; on success *out = object; the failure releases the object (vtable slot 3); the allocator reference is
// released (vtable slot 1) at the end.
namespace n_8291E150 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291E150)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, outp = ctx.r5.u64;
  G3_ENTER(128);
  G3_ST(StWs(s, base, sp1 + 156u, ctx.r4.u32));
  ctx.r4.s64 = i64(sp1) + 80;
  G3_CALL(C::sub_8291D0A0(ctx, base, s));
  u64 r31 = ctx.r3.u64;
  if (ctx.r3.s32 < 0) ctx.r4.u64 = LdW(base, sp1 + 80u);
  else ctx.r4.s64 = i64(LdW(base, sp1 + 80u)) + 372;
  if (s32(r31) >= 0) {
    ctx.r5.s64 = i64(sp1) + 156;
    ctx.r3.u64 = (24962u << 16) | 5u;
    G3_CALL(C::sub_82931118(ctx, base, s));
    r31 = ctx.r3.u64;
    if (s32(r31) >= 0) {
      ctx.r3.u64 = LdW(base, sp1 + 156u);
      ctx.r4.s64 = 372;
      { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 20u); G3_VCALL(fn); }
      if (ctx.r3.u32 == 0) {
        r31 = kEOutOfMemory;
      } else {
        ctx.r4.u64 = LdW(base, sp1 + 156u);
        G3_CALL(C::sub_8291DCB0(ctx, base, s));
        const u64 obj = ctx.r3.u64;
        if (obj == 0 || u32(obj) == 0) {
          r31 = kEOutOfMemory;
        } else {
          ctx.r4.u64 = self;
          ctx.r3.u64 = obj;
          G3_CALL(C::sub_8291DDB0(ctx, base, s));
          r31 = ctx.r3.u64;
          if (s32(r31) >= 0) {
            G3_ST(StW(s, base, u32(outp), u32(obj)));
          } else {
            const u32 fn = LdW(base, LdW(base, u32(obj)) + 12u);
            ctx.r3.u64 = obj;
            G3_VCALL(fn);
          }
        }
      }
    }
  }
  ctx.r3.u64 = LdW(base, sp1 + 156u);
  if (ctx.r3.u32 != 0) {
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 4u);
    G3_VCALL(fn);
  }
  ctx.r3.u64 = r31;
  G3_LEAVE();
  return true;
}
}

// sub_8291F6B0: the same factory for the 148-byte object: sub_8291ECD8 (size), tag 0x61820006, constructor sub_8291F2B8(obj, allocator, 0),
// initialiser sub_8291EF58(obj, this).
namespace n_8291F6B0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291F6B0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, outp = ctx.r5.u64;
  G3_ENTER(128);
  G3_ST(StWs(s, base, sp1 + 156u, ctx.r4.u32));
  ctx.r4.s64 = i64(sp1) + 80;
  G3_CALL(C::sub_8291ECD8(ctx, base, s));
  u64 r31 = ctx.r3.u64;
  if (ctx.r3.s32 < 0) ctx.r4.u64 = LdW(base, sp1 + 80u);
  else ctx.r4.s64 = i64(LdW(base, sp1 + 80u)) + 148;
  if (s32(r31) >= 0) {
    ctx.r5.s64 = i64(sp1) + 156;
    ctx.r3.u64 = (24962u << 16) | 6u;
    G3_CALL(C::sub_82931118(ctx, base, s));
    r31 = ctx.r3.u64;
    if (s32(r31) >= 0) {
      ctx.r3.u64 = LdW(base, sp1 + 156u);
      ctx.r4.s64 = 148;
      { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 20u); G3_VCALL(fn); }
      if (ctx.r3.u32 == 0) {
        r31 = kEOutOfMemory;
      } else {
        ctx.r5.s64 = 0;
        ctx.r4.u64 = LdW(base, sp1 + 156u);
        G3_CALL(C::sub_8291F2B8(ctx, base, s));
        const u64 obj = ctx.r3.u64;
        if (u32(obj) == 0) {
          r31 = kEOutOfMemory;
        } else {
          ctx.r4.u64 = self;
          ctx.r3.u64 = obj;
          G3_CALL(C::sub_8291EF58(ctx, base, s));
          r31 = ctx.r3.u64;
          if (s32(r31) >= 0) {
            G3_ST(StW(s, base, u32(outp), u32(obj)));
          } else {
            const u32 fn = LdW(base, LdW(base, u32(obj)) + 12u);
            ctx.r3.u64 = obj;
            G3_VCALL(fn);
          }
        }
      }
    }
  }
  ctx.r3.u64 = LdW(base, sp1 + 156u);
  if (ctx.r3.u32 != 0) {
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 4u);
    G3_VCALL(fn);
  }
  ctx.r3.u64 = r31;
  G3_LEAVE();
  return true;
}
}

// sub_8291FC80: the factory for the 80-byte object: the format record at the stack (sub_8291F8C0(r3, record)), sub_82931258(record, &size) with
// size += 80, tag 0x61820006, constructor sub_8291FB48(obj, this, allocator), initialiser sub_8291FAE0(obj, this).
namespace n_8291FC80 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291FC80)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, outp = ctx.r5.u64;
  G3_ENTER(176);
  G3_ST(StWs(s, base, sp1 + 204u, ctx.r4.u32));
  ctx.r4.s64 = i64(sp1) + 96;
  G3_CALL(C::__imp__sub_8291F8C0(ctx, base, s));
  ctx.r4.s64 = i64(sp1) + 80;
  ctx.r3.s64 = i64(sp1) + 96;
  G3_CALL(C::sub_82931258(ctx, base, s));
  if (ctx.r3.s32 >= 0) G3_ST(StWs(s, base, sp1 + 80u, LdW(base, sp1 + 80u) + 80u));
  u64 r30 = ctx.r3.u64;
  if (s32(r30) >= 0) {
    ctx.r4.u64 = LdW(base, sp1 + 80u);
    ctx.r5.s64 = i64(sp1) + 204;
    ctx.r3.u64 = (24962u << 16) | 6u;
    G3_CALL(C::sub_82931118(ctx, base, s));
    r30 = ctx.r3.u64;
    if (s32(r30) >= 0) {
      ctx.r3.u64 = LdW(base, sp1 + 204u);
      ctx.r4.s64 = 80;
      { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 20u); G3_VCALL(fn); }
      if (ctx.r3.u32 == 0) {
        r30 = kEOutOfMemory;
      } else {
        ctx.r4.u64 = self;
        ctx.r5.u64 = LdW(base, sp1 + 204u);
        G3_CALL(C::sub_8291FB48(ctx, base, s));
        const u64 obj = ctx.r3.u64;
        if (u32(obj) == 0) {
          r30 = kEOutOfMemory;
        } else {
          ctx.r4.u64 = self;
          ctx.r3.u64 = obj;
          G3_CALL(C::__imp__sub_8291FAE0(ctx, base, s));
          r30 = ctx.r3.u64;
          if (s32(r30) >= 0) {
            G3_ST(StW(s, base, u32(outp), u32(obj)));
          } else {
            const u32 fn = LdW(base, LdW(base, u32(obj)) + 12u);
            ctx.r3.u64 = obj;
            G3_VCALL(fn);
          }
        }
      }
    }
  }
  ctx.r3.u64 = LdW(base, sp1 + 204u);
  if (ctx.r3.u32 != 0) {
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 4u);
    G3_VCALL(fn);
  }
  ctx.r3.u64 = r30;
  G3_LEAVE();
  return true;
}
}

// sub_82930B98: the factory for the 72-byte object: sub_82930A10(this, &size) (size + 72), tag 0x61820006, sub_82931F30(obj, allocator, 2), vtable word
// 0x82247DD0, initialiser sub_82930748(obj, this).
namespace n_82930B98 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930B98)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, outp = ctx.r4.u64;
  G3_ENTER(128);
  ctx.r4.s64 = i64(sp1) + 84;
  G3_ST(StWs(s, base, sp1 + 80u, 0));
  G3_CALL(C::__imp__sub_82930A10(ctx, base, s));
  u64 r30 = ctx.r3.u64;
  if (ctx.r3.s32 < 0) ctx.r4.u64 = LdW(base, sp1 + 84u);
  else ctx.r4.s64 = i64(LdW(base, sp1 + 84u)) + 72;
  if (s32(r30) >= 0) {
    ctx.r5.s64 = i64(sp1) + 80;
    ctx.r3.u64 = (24962u << 16) | 6u;
    G3_CALL(C::sub_82931118(ctx, base, s));
    r30 = ctx.r3.u64;
    if (s32(r30) >= 0) {
      ctx.r3.u64 = LdW(base, sp1 + 80u);
      ctx.r4.s64 = 72;
      { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 20u); G3_VCALL(fn); }
      const u64 obj = ctx.r3.u64;
      if (u32(obj) == 0) {
        r30 = kEOutOfMemory;
      } else {
        ctx.r5.s64 = 2;
        ctx.r4.u64 = LdW(base, sp1 + 80u);
        G3_CALL(C::sub_82931F30(ctx, base, s));
        G3_ST(StW(s, base, u32(obj), 0x82247DD0u));
        ctx.r4.u64 = self;
        ctx.r3.u64 = obj;
        G3_CALL(C::sub_82930748(ctx, base, s));
        r30 = ctx.r3.u64;
        if (s32(r30) >= 0) {
          G3_ST(StW(s, base, u32(outp), u32(obj)));
        } else {
          const u32 fn = LdW(base, LdW(base, u32(obj)) + 12u);
          ctx.r3.u64 = obj;
          G3_VCALL(fn);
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

// sub_8291E6B8: constructor of the lookup table object: vtable word 0x822465F0, count 1, max over the records of the description *r4 (12-byte records:
// the first byte + 1) in this+8, the table of 8-byte entries allocated by the allocator r5 (vtable slot 5) into this+12, then each record's word 4
// goes to entry [byte] word 0 and its word 8 to word 4; returns this.
namespace n_8291E6B8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291E6B8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, desc = ctx.r4.u64, alloc = ctx.r5.u64;
  G3_ENTER(112);
  const u32 o = u32(self);
  G3_ST(StW(s, base, o, 0x822465F0u));
  G3_ST(StW(s, base, o + 4u, 1));
  u32 mx = 0;
  {
    const u32 p = LdW(base, u32(desc));
    u32 n = LdB(base, p);
    if (n != 0) {
      u32 rec = LdW(base, p + 4u);
      do {
        const u32 v = LdB(base, rec) + 1u;
        if (!(v <= mx)) mx = v;
        n -= 1u; rec += 12u;
      } while (n != 0);
    }
  }
  G3_ST(StW(s, base, o + 8u, mx));
  if (mx != 0) {
    ctx.r4.u64 = u32(mx << 3);
    ctx.r3.u64 = alloc;
    const u32 fn = LdW(base, LdW(base, u32(alloc)) + 20u);
    G3_VCALL(fn);
    G3_ST(StW(s, base, o + 12u, ctx.r3.u32));
  }
  {
    u32 r10 = LdW(base, u32(desc));
    u32 i = 0, off = 0;
    if (LdB(base, r10) != 0) {
      for (;;) {
        r10 = LdW(base, r10 + 4u);
        i += 1u;
        const u32 r7 = LdW(base, o + 12u);
        r10 += off;
        const u32 idx8 = LdB(base, r10) << 3;
        const u32 w = LdW(base, r10 + 4u);
        G3_ST(StW(s, base, r7 + idx8, w));
        const u32 d7 = LdW(base, u32(desc));
        const u32 dst = LdW(base, o + 12u) + idx8;
        r10 = LdW(base, d7 + 4u) + off;
        off += 12u;
        r10 = LdW(base, r10 + 8u);
        G3_ST(StW(s, base, dst + 4u, r10));
        r10 = LdW(base, u32(desc));
        if (!(i < LdB(base, r10))) break;
      }
    }
  }
  ctx.r3.u64 = self;
  G3_LEAVE();
  return true;
}
}
// sub_8291E880: CreateLookup(this, r4 = allocator, r5 = out): the allocator (vtable slot 5) gives 24 bytes, sub_8291E6B8(obj, this, allocator)
// builds the table in them; *out = obj + 8; returns 0, or E_OUTOFMEMORY.
namespace n_8291E880 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291E880)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, alloc = ctx.r4.u64, outp = ctx.r5.u64;
  G3_ENTER(112);
  ctx.r4.s64 = 24;
  ctx.r3.u64 = alloc;
  { const u32 fn = LdW(base, LdW(base, u32(alloc)) + 20u); G3_VCALL(fn); }
  if (ctx.r3.u32 != 0) {
    ctx.r5.u64 = alloc;
    ctx.r4.u64 = self;
    G3_CALL(C::sub_8291E6B8(ctx, base, s));
    const u64 r11 = ctx.r3.u64;
    if (u32(r11) != 0) {
      ctx.r3.u64 = 0;
      G3_ST(StW(s, base, u32(outp), u32(r11) + 8u));
      G3_LEAVE();
      return true;
    }
  }
  ctx.r3.u64 = kEOutOfMemory;
  G3_LEAVE();
  return true;
}
}
// sub_8291E960: r = this->vtable[15](this, 1); when it is not negative and the object at this+76 exists: its vtable slot 8 with (obj); returns the
// last result.
namespace n_8291E960 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291E960)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(96);
  ctx.r4.s64 = 1;
  { const u32 fn = LdW(base, LdW(base, u32(self)) + 60u); G3_VCALL(fn); }
  if (ctx.r3.s32 >= 0) {
    const u32 obj = LdW(base, u32(self) + 76u);
    if (obj != 0) {
      ctx.r3.u64 = obj;
      const u32 fn = LdW(base, LdW(base, obj) + 32u);
      G3_VCALL(fn);
    }
  }
  G3_LEAVE();
  return true;
}
}
// sub_8291EAD0: Start(this, r4): when bit (byte this[144]) of the engine word [140] is set, this->vtable[23](this) first; sub_829320A8(this, this+76, r4),
// sub_82931748(this, r4); the object at this+76 (vtable slot 11) fills a record at the stack; counter 2 is incremented; when neither bit 0 of the
// record's first byte nor bit 2 of this[61] is set: sub_829323E0(this, 0); returns the last result (or the negative one that stopped it).
namespace n_8291EAD0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291EAD0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64;
  G3_ENTER(128);
  {
    const u32 sh = LdB(base, u32(self) + 144u);
    const u32 mask = LdW(base, LdW(base, 0x82CAD284u) + 140u);
    const u32 bit = (sh & 32u) ? 0u : (1u << (sh & 31u));
    if ((bit & mask) != 0) {
      const u32 fn = LdW(base, LdW(base, u32(self)) + 92u);
      G3_VCALL(fn);
      if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
    }
  }
  ctx.r5.u64 = a4;
  ctx.r3.u64 = self;
  ctx.r4.s64 = i64(self) + 76;
  G3_CALL(C::sub_829320A8(ctx, base, s));
  if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
  ctx.r4.u64 = a4;
  ctx.r3.u64 = self;
  G3_CALL(C::__imp__sub_82931748(ctx, base, s));
  if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
  ctx.r3.u64 = LdW(base, u32(self) + 76u);
  ctx.r4.s64 = i64(sp1) + 80;
  { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 44u); G3_VCALL(fn); }
  const u64 r30 = ctx.r3.u64;
  if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
  ctx.r4.s64 = 1;
  ctx.r3.s64 = 2;
  G3_CALL(C::__imp__sub_8291FEF0(ctx, base, s));
  if ((LdB(base, sp1 + 80u) & 1u) != 0 || (LdB(base, u32(self) + 61u) & 4u) != 0) {
    ctx.r3.u64 = r30;
    G3_LEAVE();
    return true;
  }
  ctx.r4.s64 = 0;
  ctx.r3.u64 = self;
  G3_CALL(C::sub_829323E0(ctx, base, s));
  G3_LEAVE();
  return true;
}
}
// sub_8291EC10: fills the 32-byte record at r4: eight zero words, then sub_8291E8F8(this, record) (the first two bytes and the rate), word 8 =
// this[68], word 12 = the first of the six 8-byte entries at engine+12 that is not zero (else 0), words 16 / 20 = this[76] / this[88], bytes 24 / 25 =
// this[57] / this[58] (1 / 6 when zero), word 28 = this[72].
namespace n_8291EC10 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291EC10)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 out = ctx.r4.u32;
  G3_ENTER(96);
  for (u32 i = 0; i < 8; ++i) G3_ST(StW(s, base, out + 4u * i, 0));
  G3_CALL(C::__imp__sub_8291E8F8(ctx, base, s));
  const u32 o = ctx.r3.u32;
  G3_ST(StW(s, base, out + 8u, LdW(base, o + 68u)));
  const u32 eng = LdW(base, 0x82CAD284u);
  u32 v = 0;
  {
    u32 a = eng + 12u;
    for (u32 i = 0; i < 6; ++i, a += 8u) {
      if (LdW(base, a) != 0) { v = LdW(base, (i << 3) + eng + 12u); break; }
    }
  }
  G3_ST(StW(s, base, out + 12u, v));
  G3_ST(StW(s, base, out + 16u, LdW(base, o + 76u)));
  G3_ST(StW(s, base, out + 20u, LdW(base, o + 88u)));
  { u32 b = LdB(base, o + 57u); if (b == 0) b = 1; G3_ST(StB(s, base, out + 24u, b)); }
  { u32 b = LdB(base, o + 58u); if (b == 0) b = 6; G3_ST(StB(s, base, out + 25u, b)); }
  G3_ST(StW(s, base, out + 28u, LdW(base, o + 72u)));
  G3_LEAVE();
  return true;
}
}
// sub_8291F600: r = sub_8291F038(this); when it is E_ABORT the object at this+76 (if any) is asked (vtable slot 13, r4) and a record (slot 11) read;
// sub_829323E0(this, r4') follows with r4' = r4 unchanged or ((r4 & 0xFF) | 1) when neither the argument bit 0 nor the record's bit 0 is set; any other
// result of sub_8291F038 is returned.
namespace n_8291F600 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291F600)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64;
  G3_ENTER(128);
  G3_CALL(C::sub_8291F038(ctx, base, s));
  if (ctx.r3.s32 != s32(0x80004004u)) { G3_LEAVE(); return true; }
  u64 r31 = a4;
  bool call = true;
  ctx.r3.u64 = LdW(base, u32(self) + 76u);
  if (ctx.r3.u32 != 0) {
    ctx.r4.u64 = a4;
    { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 52u); G3_VCALL(fn); }
    if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
    const u32 b = u32(a4) & 0xFFu;
    if ((b & 1u) == 0) {
      ctx.r3.u64 = LdW(base, u32(self) + 76u);
      ctx.r4.s64 = i64(sp1) + 80;
      { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 44u); G3_VCALL(fn); }
      if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
      if ((LdB(base, sp1 + 80u) & 1u) == 0) r31 = b | 1u;
    }
  }
  (void)call;
  ctx.r4.u64 = r31;
  ctx.r3.u64 = self;
  G3_CALL(C::sub_829323E0(ctx, base, s));
  G3_LEAVE();
  return true;
}
}
// sub_8291F7B0: Stop(this, r4): bit 0 set: sub_8291F3E0(this); else r = sub_8291F038(this); a negative result other than E_ABORT is returned; else
// this->vtable[23](this), the object at this+76 (vtable slot 12) and, when that is not negative, sub_829321C8(this); returns the last result.
namespace n_8291F7B0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291F7B0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64;
  G3_ENTER(96);
  if ((a4 & 1u) != 0) {
    G3_CALL(C::sub_8291F3E0(ctx, base, s));
    G3_LEAVE();
    return true;
  }
  G3_CALL(C::sub_8291F038(ctx, base, s));
  if (ctx.r3.s32 != s32(0x80004004u) && ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
  { const u32 fn = LdW(base, LdW(base, u32(self)) + 92u); ctx.r3.u64 = self; G3_VCALL(fn); }
  ctx.r3.u64 = LdW(base, u32(self) + 76u);
  { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 48u); G3_VCALL(fn); }
  if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
  ctx.r3.u64 = self;
  G3_CALL(C::sub_829321C8(ctx, base, s));
  G3_LEAVE();
  return true;
}
}
// sub_8291FE38 / 8291FE98: calls the callback object's slot 6 ((47, &{4, word})) of the global at 0x820009C0 when it exists: the word is the function
// 0x8291FD90 / 0; returns 0 (the build does not write the result).
#define G3_NOTIFY(WORD) \
  template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { \
    if (kOff) return false; \
    G3_ENTER(96); \
    G3_ST(StWs(s, base, sp1 + 80u, 4)); \
    G3_ST(StWs(s, base, sp1 + 84u, (WORD))); \
    const u32 obj = LdW(base, LdW(base, 0x820009C0u)); \
    if (obj != 0) { \
      const u32 fn = LdW(base, obj + 24u); \
      ctx.r4.s64 = i64(sp1) + 80; \
      ctx.r3.s64 = 47; \
      G3_VCALL(fn); \
    } \
    REX_DEAD_DEF(r3, ctx.r3.s64 = 0); \
    G3_LEAVE(); \
    return true; \
  }
namespace n_8291FE38 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291FE38)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G3_NOTIFY(0x8291FD90u)
}
namespace n_8291FE98 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291FE98)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G3_NOTIFY(0u)
}

// sub_82920098: the entries array: r4 & 0xFF entries of 120 bytes allocated by r5 (vtable slot 5) into this+24; each entry's node at entry + this[20]
// is appended to the circular list headed at this+12; each entry's first two words point at itself.
namespace n_82920098 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82920098)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, alloc = ctx.r5.u64;
  const u32 cnt = ctx.r4.u32 & 0xFFu;
  G3_ENTER(112);
  const u32 o = u32(self);
  if (cnt != 0) {
    ctx.r4.u64 = u64(cnt) * 120u;
    ctx.r3.u64 = alloc;
    { const u32 fn = LdW(base, LdW(base, u32(alloc)) + 20u); G3_VCALL(fn); }
    G3_ST(StW(s, base, o + 24u, ctx.r3.u32));
    const u32 head = o + 12u;
    u32 off = 0, n = cnt;
    do {
      n -= 1u;
      u32 e = off + LdW(base, o + 24u);
      G3_ST(StW(s, base, e, e));
      e = off + LdW(base, o + 24u);
      G3_ST(StW(s, base, e + 4u, LdW(base, e)));
      const u32 node = (LdW(base, head + 8u) + off) + LdW(base, o + 24u);
      off += 120u;
      G3_ST(StW(s, base, node, head));
      G3_ST(StW(s, base, node + 4u, LdW(base, head + 4u)));
      G3_ST(StW(s, base, head + 4u, node));
      G3_ST(StW(s, base, LdW(base, node + 4u), node));
    } while (n != 0);
  }
  G3_LEAVE();
  return true;
}
}
// sub_829305B8: destructor of the buffer-owning object: vtable word 0x82247DD0, sub_829323E0(this, 1), the interface of the object at this+68 (if any)
// released (slot 0 with delete flag 1) and the field cleared, sub_82931CD0(this); returns this.
namespace n_829305B8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_829305B8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(96);
  G3_ST(StW(s, base, u32(self), 0x82247DD0u));
  ctx.r4.s64 = 1;
  G3_CALL(C::sub_829323E0(ctx, base, s));
  const u32 obj = LdW(base, u32(self) + 68u);
  if (obj != 0) {
    ctx.r3.s64 = i64(obj) + 4;
    const u32 fn = LdW(base, LdW(base, obj + 4u));
    ctx.r4.s64 = 1;
    G3_VCALL(fn);
    G3_ST(StW(s, base, u32(self) + 68u, 0));
  }
  ctx.r3.u64 = self;
  G3_CALL(C::sub_82931CD0(ctx, base, s));
  G3_LEAVE();
  return true;
}
}
// sub_82930748: init of the 72-byte object: the format record {0, 6, 48000, desc words 0 / 4 / 8 at +8 / +16 / +20} at the stack, sub_82932780(this, record);
// the 28-byte sub-object allocated through this[8] (vtable slot 5), built by sub_82911E78(obj, record2, this[8]), this[68] = it; its vtable slot 9 (obj,
// record2, this[8]); this->vtable[14](this); returns that result.
namespace n_82930748 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930748)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, desc = ctx.r4.u64;
  G3_ENTER(144);
  G3_ST(StDs(s, base, sp1 + 96u, 0));
  G3_ST(StDs(s, base, sp1 + 104u, 0));
  G3_ST(StDs(s, base, sp1 + 112u, 0));
  G3_ST(StBs(s, base, sp1 + 96u, 0));
  G3_ST(StBs(s, base, sp1 + 97u, 6));
  G3_ST(StWs(s, base, sp1 + 100u, 48000));
  if (u32(desc) != 0) {
    G3_ST(StWs(s, base, sp1 + 104u, LdW(base, u32(desc))));
    G3_ST(StWs(s, base, sp1 + 112u, LdW(base, u32(desc) + 4u)));
    G3_ST(StWs(s, base, sp1 + 116u, LdW(base, u32(desc) + 8u)));
  }
  ctx.r4.s64 = i64(sp1) + 96;
  ctx.r3.u64 = self;
  G3_CALL(C::sub_82932780(ctx, base, s));
  if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
  ctx.r3.u64 = LdW(base, u32(self) + 8u);
  G3_ST(StDs(s, base, sp1 + 80u, 0));
  G3_ST(StWs(s, base, sp1 + 88u, 0));
  ctx.r4.s64 = 28;
  G3_ST(StWs(s, base, sp1 + 84u, u32(self)));
  G3_ST(StBs(s, base, sp1 + 80u, 2));
  { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 20u); G3_VCALL(fn); }
  if (ctx.r3.u32 != 0) {
    ctx.r4.s64 = i64(sp1) + 80;
    ctx.r5.u64 = LdW(base, u32(self) + 8u);
    G3_CALL(C::__imp__sub_82911E78(ctx, base, s));
  } else {
    ctx.r3.u64 = 0;
  }
  G3_ST(StW(s, base, u32(self) + 68u, ctx.r3.u32));
  if (ctx.r3.u32 == 0) { ctx.r3.u64 = kEOutOfMemory; G3_LEAVE(); return true; }
  {
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 36u);
    ctx.r4.s64 = i64(sp1) + 80;
    ctx.r5.u64 = LdW(base, u32(self) + 8u);
    G3_VCALL(fn);
  }
  if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
  ctx.r3.u64 = self;
  { const u32 fn = LdW(base, LdW(base, u32(self)) + 56u); G3_VCALL(fn); }
  G3_LEAVE();
  return true;
}
}
// sub_82930D30: a bump allocation: n = (r4 + 3) & ~3; this->vtable[4](this) is the free size; larger than that: 0; else the cursor at this+20 advances by n
// and the result is the buffer at this+24 plus the old cursor (a 64-bit sum).
namespace n_82930D30 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930D30)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(112);
  const u32 n = u32(ctx.r4.u64 + 3u) & ~3u;
  { const u32 fn = LdW(base, LdW(base, u32(self)) + 16u); G3_VCALL(fn); }
  if (!(n <= ctx.r3.u32)) { ctx.r3.u64 = 0; G3_LEAVE(); return true; }
  const u32 cur = LdW(base, u32(self) + 20u), buf = LdW(base, u32(self) + 24u);
  ctx.r3.u64 = u64(buf) + cur;
  G3_ST(StW(s, base, u32(self) + 20u, cur + n));
  G3_LEAVE();
  return true;
}
}

// sub_82931118: obtains an object into *r5: when *r5 is null a new one is made: sub_82931078(r3, r4, &obj) (r4 != 0) or sub_82930FC8(&obj), and *r5
// = obj on success; else the existing object gets vtable slots 0 (this), 2 (r4), 3 (r3) called; returns the last result.
namespace n_82931118 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931118)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 a3 = ctx.r3.u64, a4 = ctx.r4.u64, outp = ctx.r5.u64;
  G3_ENTER(128);
  const u32 obj = LdW(base, u32(outp));
  if (obj == 0) {
    G3_ST(StWs(s, base, sp1 + 80u, 0));
    if (u32(a4) != 0) {
      ctx.r5.s64 = i64(sp1) + 80;
      G3_CALL(C::sub_82931078(ctx, base, s));
    } else {
      ctx.r3.s64 = i64(sp1) + 80;
      G3_CALL(C::sub_82930FC8(ctx, base, s));
    }
    if (ctx.r3.s32 >= 0) G3_ST(StW(s, base, u32(outp), LdW(base, sp1 + 80u)));
    G3_LEAVE();
    return true;
  }
  ctx.r3.u64 = obj;
  { const u32 fn = LdW(base, LdW(base, obj)); G3_VCALL(fn); }
  { const u32 fn = LdW(base, LdW(base, obj) + 8u); ctx.r4.u64 = a4; ctx.r3.u64 = obj; G3_VCALL(fn); }
  { const u32 fn = LdW(base, LdW(base, obj) + 12u); ctx.r4.u64 = a3; ctx.r3.u64 = obj; G3_VCALL(fn); }
  G3_LEAVE();
  return true;
}
}
// sub_82931258: SizeOf(format r3 -> r4 out): sub_82931BE8(this, &x) then the record {1, 0, this[25] at +8} is sized by sub_8291E270(engine[60], record,
// &y); *out = this[24] * y0 + y1 + 12 * this[24] (a negative result is returned as it is).
namespace n_82931258 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931258)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, outp = ctx.r4.u64;
  G3_ENTER(144);
  ctx.r4.s64 = i64(sp1) + 84;
  G3_CALL(C::sub_82931BE8(ctx, base, s));
  if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
  G3_ST(StDs(s, base, sp1 + 96u, 0));
  G3_ST(StDs(s, base, sp1 + 104u, 0));
  const u32 b25 = LdB(base, u32(self) + 25u);
  G3_ST(StWs(s, base, sp1 + 100u, 0));
  G3_ST(StBs(s, base, sp1 + 105u, 0));
  G3_ST(StBs(s, base, sp1 + 104u, b25));
  G3_ST(StBs(s, base, sp1 + 96u, 1));
  ctx.r3.u64 = LdW(base, LdW(base, 0x82CAD284u) + 60u);
  ctx.r4.s64 = i64(sp1) + 96;
  ctx.r5.s64 = i64(sp1) + 80;
  G3_CALL(C::sub_8291E270(ctx, base, s));
  if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
  const u32 n = LdB(base, u32(self) + 24u);
  const u32 prod = n * LdW(base, sp1 + 80u);
  const u32 r11 = prod + LdW(base, sp1 + 84u);
  G3_ST(StW(s, base, u32(outp), r11 + ((n + (n << 1)) << 2)));
  G3_LEAVE();
  return true;
}
}
// sub_82931310: init of an object with an array of 12-byte slots: this[68] = the count byte of the description r4+24; sub_82932780(this, desc); the slot
// array allocated through this[8] (vtable slot 5, count * 12) into this+72; each slot is set up by sub_82931D98(this, slot + 4, record, 255) with
// the record {1, byte desc[25], this} at the stack; at the end this->vtable[9](this, desc[28]); returns that result (or the first negative one).
namespace n_82931310 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931310)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, desc = ctx.r4.u64;
  G3_ENTER(144);
  const u32 o = u32(self), d = u32(desc);
  G3_ST(StB(s, base, o + 68u, LdB(base, d + 24u)));
  G3_CALL(C::sub_82932780(ctx, base, s));
  if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
  u32 r30 = 0;
  if (LdB(base, o + 68u) != 0) {
    const u32 n = LdB(base, o + 68u);
    ctx.r3.u64 = LdW(base, o + 8u);
    ctx.r4.u64 = u32((n + (n << 1)) << 2);
    { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 20u); G3_VCALL(fn); }
    G3_ST(StW(s, base, o + 72u, ctx.r3.u32));
    if (ctx.r3.u32 == 0) { ctx.r3.u64 = kEOutOfMemory; G3_LEAVE(); return true; }
    ctx.r3.u64 = r30;
  }
  {
    const u32 n2 = LdB(base, o + 68u);
    if (n2 != 0) {
      G3_ST(StDs(s, base, sp1 + 80u, 0));
      G3_ST(StDs(s, base, sp1 + 88u, 0));
      const u32 b25 = LdB(base, d + 25u);
      G3_ST(StWs(s, base, sp1 + 84u, o));
      G3_ST(StBs(s, base, sp1 + 89u, 0));
      G3_ST(StBs(s, base, sp1 + 88u, b25));
      G3_ST(StBs(s, base, sp1 + 80u, 1));
      u32 i = 0, off = 0;
      for (;;) {
        if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
        ctx.r4.u64 = u64(LdW(base, o + 72u) + off) + 4u;
        ctx.r5.s64 = i64(sp1) + 80;
        ctx.r6.s64 = 255;
        ctx.r3.u64 = self;
        G3_CALL(C::__imp__sub_82931D98(ctx, base, s));
        const u32 cnt = LdB(base, o + 68u);
        i += 1u; off += 12u;
        if (!(i < cnt)) break;
      }
    }
  }
  if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
  ctx.r4.u64 = LdW(base, d + 28u);
  ctx.r3.u64 = self;
  { const u32 fn = LdW(base, LdW(base, o) + 36u); G3_VCALL(fn); }
  G3_LEAVE();
  return true;
}
}
// sub_82931428: ResolveSlot(this, r4 record or null (the static record 0x82247EDC), r5 slot): the slot's first word = the record's object (word 0) or the
// engine's default object (engine[64]), AddRef (vtable slot 1); the second word of the record, or the layout from sub_829157B0 (the object's vtable
// slot 16 fills a record at the stack), picks r4; the object in slot word 1 gets vtable slot 10 with (obj, r4); returns that result.
namespace n_82931428 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931428)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  u32 rec = ctx.r4.u32;
  const u64 slot = ctx.r5.u64;
  G3_ENTER(128);
  if (rec == 0) rec = 0x82247EDCu;
  u32 obj = LdW(base, rec);
  if (obj == 0) obj = LdW(base, LdW(base, 0x82CAD284u) + 64u);
  G3_ST(StW(s, base, u32(slot), obj));
  ctx.r3.u64 = obj;
  { const u32 fn = LdW(base, LdW(base, obj) + 4u); G3_VCALL(fn); }
  const u32 r11 = LdW(base, rec + 4u);
  if (r11 != 0) {
    ctx.r4.u64 = r11;
  } else {
    ctx.r3.u64 = LdW(base, u32(slot));
    ctx.r4.s64 = i64(sp1) + 80;
    { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 64u); G3_VCALL(fn); }
    if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
    ctx.r5.s64 = i64(sp1) + 88;
    ctx.r4.u64 = LdB(base, sp1 + 81u);
    ctx.r3.u64 = LdB(base, u32(self) + 53u);
    G3_CALL(C::sub_829157B0(ctx, base, s));
    ctx.r4.u64 = ctx.r3.u64;
  }
  const u32 o2 = LdW(base, u32(slot) + 4u);
  ctx.r3.u64 = o2;
  { const u32 fn = LdW(base, LdW(base, o2) + 40u); G3_VCALL(fn); }
  G3_LEAVE();
  return true;
}
}
// sub_829314E8: Reset(this): for the byte count at this+69 of 12-byte slots at this[72]: each slot's object gets vtable slot 2; then this[69] = 0.
namespace n_829314E8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_829314E8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(128);
  const u32 o = u32(self);
  if (LdB(base, o + 69u) != 0) {
    u32 i = 0, off = 0;
    do {
      ctx.r3.u64 = LdW(base, LdW(base, o + 72u) + off);
      const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 8u);
      G3_VCALL(fn);
      i += 1u; off += 12u;
    } while (i < LdB(base, o + 69u));
  }
  G3_ST(StB(s, base, o + 69u, 0));
  G3_LEAVE();
  return true;
}
}
// sub_82931548: for the list r4 (count byte at +0, 8-byte records at *(r4+4): {slot byte, word}): slot k of the array at this[72] (12 bytes each) has its
// object at +4 called through vtable slot 14 with (record word, !(this[61] & 1)); stops at a negative result.
namespace n_82931548 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931548)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, list = ctx.r4.u64;
  G3_ENTER(128);
  const u32 flag = (~LdB(base, u32(self) + 61u)) & 1u;
  ctx.r3.u64 = 0;
  if (LdB(base, u32(list)) != 0) {
    u32 i = 0, off = 0;
    for (;;) {
      if (ctx.r3.s32 < 0) break;
      ctx.r5.u64 = flag;
      const u32 rec = LdW(base, u32(list) + 4u) + off;
      const u32 k = LdB(base, rec);
      ctx.r4.u64 = LdW(base, rec + 4u);
      const u32 slot = (k * 3u) * 4u + LdW(base, u32(self) + 72u);
      ctx.r3.u64 = LdW(base, slot + 4u);
      const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 56u);
      G3_VCALL(fn);
      const u32 cnt = LdB(base, u32(list));
      i += 1u; off += 8u;
      if (!(i < cnt)) break;
    }
  }
  G3_LEAVE();
  return true;
}
}
// sub_829315E0: destructor of the slot owner: vtable word 0x82247E80, sub_829323E0(this, 1), sub_829314E8(this), each slot's object (word 4, if any)
// released through vtable slot 1 and the word cleared, sub_82931CD0(this).
namespace n_829315E0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_829315E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(128);
  const u32 o = u32(self);
  G3_ST(StW(s, base, o, 0x82247E80u));
  ctx.r4.s64 = 1;
  G3_CALL(C::sub_829323E0(ctx, base, s));
  ctx.r3.u64 = self;
  G3_CALL(C::__imp__sub_829314E8(ctx, base, s));
  if (LdB(base, o + 68u) != 0) {
    u32 i = 0, off = 0;
    do {
      const u32 sl = LdW(base, o + 72u) + off;
      const u32 obj = LdW(base, sl + 4u);
      if (obj != 0) {
        ctx.r3.u64 = obj;
        const u32 fn = LdW(base, LdW(base, obj) + 4u);
        G3_VCALL(fn);
        G3_ST(StW(s, base, LdW(base, o + 72u) + off + 4u, 0));
      }
      i += 1u; off += 12u;
    } while (i < LdB(base, o + 68u));
  }
  ctx.r3.u64 = self;
  G3_CALL(C::sub_82931CD0(ctx, base, s));
  G3_LEAVE();
  return true;
}
}
// sub_82931680: SetSlots(this, r4 list or null): sub_829314E8(this); with a list: each record i is resolved into slot i by sub_82931428(this, record, slot)
// (stopping at a negative result), then this[69] = the list count; without: the existing slots (count at this+68) are resolved with no record and
// this[69] = 1.
namespace n_82931680 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931680)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, list = ctx.r4.u64;
  G3_ENTER(144);
  const u32 o = u32(self);
  u64 r26 = 0;
  G3_CALL(C::__imp__sub_829314E8(ctx, base, s));
  if (u32(list) != 0) {
    const u32 l = u32(list);
    u32 n = LdB(base, l);
    if (n != 0) {
      u32 i = 0, off12 = 0, off8 = 0;
      for (;;) {
        if (s32(r26) < 0) { ctx.r3.u64 = r26; G3_LEAVE(); return true; }
        ctx.r3.u64 = self;
        ctx.r5.u64 = u64(LdW(base, o + 72u) + off12);
        ctx.r4.u64 = u64(LdW(base, l + 4u) + off8);
        G3_CALL(C::sub_82931428(ctx, base, s));
        const u32 cnt = LdB(base, l);
        i += 1u;
        r26 = ctx.r3.u64;
        off12 += 12u; off8 += 8u;
        if (!(i < cnt)) break;
      }
      if (s32(r26) < 0) { ctx.r3.u64 = r26; G3_LEAVE(); return true; }
    }
    G3_ST(StB(s, base, o + 69u, LdB(base, l)));
    ctx.r3.u64 = r26;
    G3_LEAVE();
    return true;
  }
  if (LdB(base, o + 68u) == 0) { ctx.r3.u64 = r26; G3_LEAVE(); return true; }
  ctx.r4.s64 = 0;
  ctx.r5.u64 = LdW(base, o + 72u);
  ctx.r3.u64 = self;
  G3_CALL(C::sub_82931428(ctx, base, s));
  if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
  G3_ST(StB(s, base, o + 69u, 1));
  G3_LEAVE();
  return true;
}
}
// sub_82931748: for each of the byte count (this+69) slots at this[72]: the slot's first-word object's vtable slot 18 gives r5; the slot's object at word 4
// (vtable slot 6) is called with (*r4', r5); stops at a negative result (sub_829328B8 runs first).
namespace n_82931748 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931748)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64;
  G3_ENTER(128);
  const u32 o = u32(self);
  G3_CALL(C::__imp__sub_829328B8(ctx, base, s));
  if (LdB(base, o + 69u) != 0) {
    u32 i = 0, off = 0;
    for (;;) {
      if (ctx.r3.s32 < 0) break;
      const u32 obj = LdW(base, LdW(base, o + 72u) + off);
      ctx.r3.u64 = obj;
      { const u32 fn = LdW(base, LdW(base, obj) + 72u); G3_VCALL(fn); }
      const u32 slot = LdW(base, o + 72u) + off;
      ctx.r5.u64 = ctx.r3.u64;
      ctx.r4.u64 = LdW(base, u32(a4));
      const u32 o2 = LdW(base, slot + 4u);
      ctx.r3.u64 = o2;
      { const u32 fn = LdW(base, LdW(base, o2) + 24u); G3_VCALL(fn); }
      const u32 cnt = LdB(base, o + 69u);
      i += 1u; off += 12u;
      if (!(i < cnt)) break;
    }
  }
  G3_LEAVE();
  return true;
}
}
// sub_82931B00: Tick(this): sp1+84 = this->vtable[18](this); the callback pointer at this+44 (if any) is called with (&{this[48]}); when bit 2 of this[61]
// is set the halfword at this+64 counts down (at zero: this->vtable[15](this, 1) instead); this->vtable[21](this, &sp1+84) otherwise; sub_827C7BC8
// brackets the call (r3 = 3 live nowhere); returns the vtable[21] result.
namespace n_82931B00 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931B00)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(112);
  const u32 o = u32(self);
  { const u32 fn = LdW(base, LdW(base, o) + 72u); G3_VCALL(fn); }
  G3_ST(StWs(s, base, sp1 + 84u, ctx.r3.u32));
  REX_DEAD_DEF(r3, ctx.r3.s64 = 3);
  G3_CALL(C::sub_827C7BC8(ctx, base, s));
  const u32 cb = LdW(base, o + 44u);
  if (cb != 0) {
    const u32 w = LdW(base, o + 48u);
    ctx.r3.s64 = i64(sp1) + 80;
    G3_ST(StWs(s, base, sp1 + 80u, w));
    G3_VCALL(cb);
  }
  bool full = true;
  if ((LdB(base, o + 61u) & 4u) != 0) {
    const u32 h = LdH(base, o + 64u);
    if (h == 0) {
      full = false;
    } else {
      G3_ST(StH(s, base, o + 64u, h + 65535u));
    }
  }
  if (full) {
    ctx.r4.s64 = i64(sp1) + 84;
    ctx.r3.u64 = self;
    const u32 fn = LdW(base, LdW(base, o) + 84u);
    G3_VCALL(fn);
  } else {
    ctx.r4.s64 = 1;
    ctx.r3.u64 = self;
    const u32 fn = LdW(base, LdW(base, o) + 60u);
    G3_VCALL(fn);
  }
  const u64 r31 = ctx.r3.u64;
  REX_DEAD_DEF(r3, ctx.r3.s64 = 3);
  G3_CALL(C::sub_827C7BC8(ctx, base, s));
  ctx.r3.u64 = r31;
  G3_LEAVE();
  return true;
}
}
// sub_82931BE8: SizeOfFormat(this, r4 out): the output size in bytes: the format record at the stack {0,0,this[1],48000} sized by sub_829156C8 when this[12] is
// zero, plus the sizes of the entries of the list at this[8] (each by sub_8291E270(engine[60], entry, &x)); *out = 8 * count + total.
namespace n_82931BE8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931BE8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, outp = ctx.r4.u64;
  G3_ENTER(176);
  const u32 o = u32(self);
  u32 r30 = 0, r29 = 0, r31 = 0;
  ctx.r3.u64 = 0;
  if (LdW(base, o + 12u) == 0) {
    G3_ST(StDs(s, base, sp1 + 96u, 0));
    G3_ST(StDs(s, base, sp1 + 104u, 0));
    G3_ST(StWs(s, base, sp1 + 112u, 0));
    const u32 b1 = LdB(base, o + 1u);
    G3_ST(StBs(s, base, sp1 + 100u, 0));
    G3_ST(StBs(s, base, sp1 + 96u, 0));
    G3_ST(StBs(s, base, sp1 + 101u, b1));
    G3_ST(StWs(s, base, sp1 + 104u, 48000));
    ctx.r4.s64 = i64(sp1) + 80;
    ctx.r3.s64 = i64(sp1) + 96;
    G3_CALL(C::__imp__sub_829156C8(ctx, base, s));
    if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
    r29 = LdW(base, sp1 + 80u);
  }
  {
    const u32 lst = LdW(base, o + 8u);
    if (lst != 0 && LdB(base, lst) != 0) {
      for (;;) {
        ctx.r5.s64 = i64(sp1) + 80;
        ctx.r4.u64 = LdW(base, LdW(base, LdW(base, o + 8u) + 4u) + r31);
        ctx.r3.u64 = LdW(base, LdW(base, 0x82CAD284u) + 60u);
        G3_CALL(C::sub_8291E270(ctx, base, s));
        if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
        const u32 l2 = LdW(base, o + 8u);
        r30 += 1u;
        r29 = LdW(base, sp1 + 80u) + r29;
        r31 += 4u;
        if (!(r30 < LdB(base, l2))) break;
      }
    }
  }
  G3_ST(StW(s, base, u32(outp), (r30 << 3) + r29));
  G3_LEAVE();
  return true;
}
}
// sub_82931CD0: destructor body of the slot array object: vtable word 0x82247EE8; each of the count (byte at +60) 8-byte slots' object released (vtable
// slot 1) and cleared; the interface at this+32 released through sub_8291E250 and cleared; vtable word 0x822465C8; the allocator at this+8 released
// (slot 1) and cleared; vtable word 0x82245350.
namespace n_82931CD0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931CD0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(128);
  const u32 o = u32(self);
  const u32 cnt0 = LdB(base, o + 60u);
  G3_ST(StW(s, base, o, 0x82247EE8u));
  if (cnt0 != 0) {
    u32 i = 0;
    do {
      const u32 tab = LdW(base, o + 36u), off = (i << 3);
      const u32 obj = LdW(base, tab + off);
      if (obj != 0) {
        ctx.r3.u64 = LdW(base, tab + off);
        const u32 fn = LdW(base, LdW(base, obj) + 4u);
        G3_VCALL(fn);
        G3_ST(StW(s, base, off + LdW(base, o + 36u), 0));
      }
      i = (i + 1u) & 0xFFu;
    } while (i < LdB(base, o + 60u));
  }
  ctx.r3.u64 = LdW(base, o + 32u);
  if (ctx.r3.u32 != 0) {
    G3_CALL(C::sub_8291E250(ctx, base, s));
    G3_ST(StW(s, base, o + 32u, 0));
  }
  ctx.r3.u64 = LdW(base, o + 8u);
  G3_ST(StW(s, base, o, 0x822465C8u));
  if (ctx.r3.u32 != 0) {
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 4u);
    G3_VCALL(fn);
    G3_ST(StW(s, base, o + 8u, 0));
  }
  G3_ST(StW(s, base, o, 0x82245350u));
  G3_LEAVE();
  return true;
}
}
// sub_82931D98: SetupSlot(this, r4 slot, r5 key, r6 flag): *slot = 0; sub_8291E290(engine[60], key, this[8], slot) makes the object; its vtable slot 2
// fills a 4-byte record at the stack; the slot's bytes 4 / 5 / 6 = flag / 1 / record byte 0; this+62 = max(this+62, record halfword at +2).
namespace n_82931D98 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931D98)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, slot = ctx.r4.u64, a5 = ctx.r5.u64, a6 = ctx.r6.u64;
  G3_ENTER(128);
  const u32 o = u32(self);
  ctx.r4.u64 = a5;
  ctx.r6.u64 = slot;
  ctx.r3.u64 = LdW(base, LdW(base, 0x82CAD284u) + 60u);
  G3_ST(StW(s, base, u32(slot), 0));
  ctx.r5.u64 = LdW(base, o + 8u);
  G3_CALL(C::sub_8291E290(ctx, base, s));
  if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
  ctx.r3.u64 = LdW(base, u32(slot));
  ctx.r4.s64 = i64(sp1) + 80;
  { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 8u); G3_VCALL(fn); }
  if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
  const u32 r9 = LdB(base, sp1 + 80u);
  const u32 h = LdH(base, sp1 + 82u);
  G3_ST(StB(s, base, u32(slot) + 4u, u32(a6)));
  G3_ST(StB(s, base, u32(slot) + 5u, 1));
  G3_ST(StB(s, base, u32(slot) + 6u, r9));
  if (h > LdH(base, o + 62u)) G3_ST(StH(s, base, o + 62u, h));
  G3_LEAVE();
  return true;
}
}
// sub_82931F30: constructor: this[8] = the allocator r4, vtable word 0x822465C8, count 1, the allocator AddRef'd (slot 0) when given; byte this[12] = r5, vtable word
// 0x82247EE8, two empty circular lists at this+16 / this+24, this[40] = 0; returns this.
namespace n_82931F30 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931F30)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, alloc = ctx.r4.u64, a5 = ctx.r5.u64;
  G3_ENTER(112);
  const u32 o = u32(self);
  G3_ST(StW(s, base, o + 8u, u32(alloc)));
  G3_ST(StW(s, base, o, 0x822465C8u));
  G3_ST(StW(s, base, o + 4u, 1));
  if (u32(alloc) != 0) {
    ctx.r3.u64 = alloc;
    const u32 fn = LdW(base, LdW(base, u32(alloc)));
    G3_VCALL(fn);
  }
  G3_ST(StB(s, base, o + 12u, u32(a5)));
  G3_ST(StW(s, base, o, 0x82247EE8u));
  G3_ST(StW(s, base, o + 16u, o + 16u));
  G3_ST(StW(s, base, o + 20u, o + 16u));
  G3_ST(StW(s, base, o + 24u, o + 24u));
  G3_ST(StW(s, base, o + 28u, o + 24u));
  G3_ST(StW(s, base, o + 40u, 0));
  ctx.r3.u64 = self;
  G3_LEAVE();
  return true;
}
}
// sub_82932030: for each of the count (byte at r4+0) words at *(r4+4): sub_82931D98(this, slot i of the array at this+36 (8 bytes each), word i, flag i)
// with the flag counting up from 0; stops at a negative result.
namespace n_82932030 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82932030)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, list = ctx.r4.u64;
  G3_ENTER(112);
  ctx.r3.u64 = 0;
  ctx.r6.s64 = 0;
  const u32 l = u32(list), o = u32(self);
  if (LdB(base, l) != 0) {
    for (;;) {
      if (ctx.r3.s32 < 0) break;
      const u32 k = ctx.r6.u32 & 0xFFu;
      const u32 w = LdW(base, l + 4u), tab = LdW(base, o + 36u);
      ctx.r3.u64 = self;
      ctx.r4.u64 = u64((k << 3) + tab);
      ctx.r5.u64 = LdW(base, (k << 2) + w);
      G3_CALL(C::__imp__sub_82931D98(ctx, base, s));
      const u32 nx = (k + 1u) & 0xFFu;
      ctx.r6.u64 = nx;
      if (!(nx < LdB(base, l))) break;
    }
  }
  G3_LEAVE();
  return true;
}
}
// sub_829320A8: BindRecord(this, r4 record, r5 word pointer): nothing (0) unless bit 0 of the record byte +5; the arguments for the record's object
// (its vtable slot 6) are picked by record byte +6 (bits 1..2 == 3: one of the engine words by the thread's index and the current *r5, stored
// back; bits 0..1 not clear: (*r5, 0); else bit 2 set: (0, *r5); else the stack word); returns that call's result.
namespace n_829320A8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_829320A8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 rec = ctx.r4.u32, wp = ctx.r5.u32;
  G3_ENTER(96);
  if ((LdB(base, rec + 5u) & 1u) == 0) { ctx.r3.u64 = 0; G3_LEAVE(); return true; }
  const u32 b6 = LdB(base, rec + 6u);
  u64 r7, r11;
  if ((b6 & 6u) == 6u) {
    const u32 cur = LdW(base, wp);
    const u32 r9 = LdB(base, ctx.r13.u32 + 268u);
    const u32 eng = LdW(base, 0x82CAD284u);
    r7 = cur;
    const u32 w12 = LdW(base, (r9 << 3) + eng + 12u);
    u32 found = 2;
    if (cur != 0) {
      u32 a = (r9 << 3) + eng + 12u;
      for (u32 k = 0; k < 2; ++k, a += 4u) {
        if (cur == LdW(base, a)) { found = k; break; }
      }
    }
    if (found == 2) {
      G3_ST(StW(s, base, wp, w12));
      r11 = w12;
    } else {
      const u32 j = u32(found - 1u) & 1u;
      const u32 w = LdW(base, ((j + (r9 << 1) + 3u) << 2) + eng);
      G3_ST(StW(s, base, wp, w));
      r11 = w;
    }
  } else if ((b6 & 3u) != 0) {
    r7 = LdW(base, wp); r11 = 0;
  } else if ((b6 & 4u) != 0) {
    r11 = LdW(base, wp); r7 = 0;
  } else {
    r7 = r11 = LdW(base, sp1 + 80u);
  }
  ctx.r3.u64 = LdW(base, rec);
  ctx.r5.u64 = r11;
  ctx.r4.u64 = r7;
  const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 24u);
  G3_VCALL(fn);
  G3_LEAVE();
  return true;
}
}
// sub_82932780: init of the slot owner from the description r4: this+44 / +48 = desc words 16 / 20, this+52 / +56 = words 0 / 4, this[60] = the byte at *(desc+8) (0
// when null), this[32] = the word at desc+12 (an interface: sub_829153E0 asks it once), or the format record at the stack and sub_82915720(record, this[8],
// this+32); the slot table (count * 8 bytes, allocator slot 5) into this+36 and sub_82932030(this, desc[8]); returns the result.
namespace n_82932780 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82932780)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, desc = ctx.r4.u64;
  G3_ENTER(144);
  const u32 o = u32(self), d = u32(desc);
  u64 r28 = 0;
  G3_ST(StW(s, base, o + 44u, LdW(base, d + 16u)));
  G3_ST(StW(s, base, o + 48u, LdW(base, d + 20u)));
  G3_ST(StW(s, base, o + 52u, LdW(base, d)));
  G3_ST(StW(s, base, o + 56u, LdW(base, d + 4u)));
  {
    const u32 p = LdW(base, d + 8u);
    const u32 b = p == 0 ? 0u : LdB(base, p);
    G3_ST(StB(s, base, o + 60u, b));
  }
  const u32 w12 = LdW(base, d + 12u);
  if (w12 != 0) {
    G3_ST(StW(s, base, o + 32u, w12));
    ctx.r3.u64 = LdW(base, d + 12u);
    if (ctx.r3.u32 != 0) G3_CALL(C::sub_829153E0(ctx, base, s));
  } else {
    ctx.r4.u64 = LdW(base, o + 8u);
    ctx.r5.s64 = i64(o) + 32;
    ctx.r3.s64 = i64(sp1) + 80;
    G3_ST(StDs(s, base, sp1 + 80u, 0));
    G3_ST(StDs(s, base, sp1 + 88u, 0));
    G3_ST(StWs(s, base, sp1 + 96u, 0));
    const u32 b1 = LdB(base, d + 1u);
    G3_ST(StBs(s, base, sp1 + 84u, 0));
    G3_ST(StBs(s, base, sp1 + 80u, 0));
    G3_ST(StBs(s, base, sp1 + 85u, b1));
    G3_ST(StWs(s, base, sp1 + 88u, 48000));
    G3_CALL(C::__imp__sub_82915720(ctx, base, s));
    r28 = ctx.r3.u64;
    if (s32(r28) < 0) { ctx.r3.u64 = r28; G3_LEAVE(); return true; }
  }
  {
    const u32 n = LdB(base, o + 60u);
    if (n != 0) {
      ctx.r3.u64 = LdW(base, o + 8u);
      ctx.r4.u64 = u32(n << 3);
      { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 20u); G3_VCALL(fn); }
      G3_ST(StW(s, base, o + 36u, ctx.r3.u32));
      if (ctx.r3.u32 == 0) { ctx.r3.u64 = kEOutOfMemory; G3_LEAVE(); return true; }
      r28 = 0;
    }
  }
  if (LdB(base, o + 60u) == 0) { ctx.r3.u64 = r28; G3_LEAVE(); return true; }
  ctx.r3.u64 = self;
  ctx.r4.u64 = LdW(base, d + 8u);
  G3_CALL(C::__imp__sub_82932030(ctx, base, s));
  G3_LEAVE();
  return true;
}
}
// sub_829328B8: for each of the count (byte at +60) slots of the array at this[36]: sub_829320A8(this, slot, r4); stops at a negative result; returns r3.
namespace n_829328B8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_829328B8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64;
  G3_ENTER(112);
  const u32 o = u32(self);
  ctx.r3.u64 = 0;
  if (LdB(base, o + 60u) != 0) {
    u32 k = 0;
    for (;;) {
      if (ctx.r3.s32 < 0) break;
      const u32 kk = k & 0xFFu;
      ctx.r5.u64 = a4;
      ctx.r4.u64 = u64((kk << 3) + LdW(base, o + 36u));
      ctx.r3.u64 = self;
      G3_CALL(C::sub_829320A8(ctx, base, s));
      k = (kk + 1u) & 0xFFu;
      if (!(k < LdB(base, o + 60u))) break;
    }
  }
  G3_LEAVE();
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// Natives that take the library's recursive spin lock (0x82CAD214): the engine's circular lists (each node is {next, prev}) are changed under it.
// The lock is taken and released as the original inlines it (KeRaiseIrqlToDpcLevel, KeAcquireSpinLockAtRaisedIrql when the lock is free or owned by
// another thread, depth + 1 ... depth - 1, at zero KeReleaseSpinLockFromRaisedIrql and KfLowerIrql with the saved level): see LockEnter / LockLeave.
// ---------------------------------------------------------------------------------------------------------------------

// Unlinks `node` from its circular list unless it is already alone (the original's order of loads and stores).
template <class S>
[[gnu::always_inline]] inline bool ListUnlink(S& s, u8* base, u32 node) {
  u32 r9 = LdW(base, node);
  if (r9 == node) return true;
  u32 r10 = LdW(base, node + 4u);
  if (!StW(s, base, r9 + 4u, r10)) return false;
  r10 = LdW(base, node + 4u);
  r9 = LdW(base, node);
  if (!StW(s, base, r10, r9)) return false;
  if (!StW(s, base, node + 4u, node)) return false;
  if (!StW(s, base, node, node)) return false;
  return true;
}
// Appends `node` before the list head `head` (the head's prev link).
template <class S>
[[gnu::always_inline]] inline bool ListAdd(S& s, u8* base, u32 head, u32 node) {
  if (!StW(s, base, node, head)) return false;
  u32 r9 = LdW(base, head + 4u);
  if (!StW(s, base, node + 4u, r9)) return false;
  if (!StW(s, base, head + 4u, node)) return false;
  r9 = LdW(base, node + 4u);
  if (!StW(s, base, r9, node)) return false;
  return true;
}
#define G3_LST(call) do { if (!(call)) [[unlikely]] return true; } while (0)

// sub_8291E9C8: GetFlags(this, r4 out): under the lock: r = this[76]'s vtable slot 11 (obj, &record); when it is not negative *out = this[61] | the
// record's first byte; returns r.
namespace n_8291E9C8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291E9C8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, outp = ctx.r4.u64;
  G3_ENTER(144);
  G3_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  ctx.r4.s64 = i64(sp1) + 80;
  ctx.r3.u64 = LdW(base, u32(self) + 76u);
  { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 44u); G3_VCALL(fn); }
  const u64 r29 = ctx.r3.u64;
  if (s32(r29) >= 0) {
    const u32 v = LdB(base, u32(self) + 61u) | LdB(base, sp1 + 80u);
    G3_ST(StB(s, base, u32(outp), v));
  }
  G3_LEAVE_LOCK();
  ctx.r3.u64 = r29;
  G3_LEAVE();
  return true;
}
}
// sub_8291EDB8: destructor of the voice: vtable word 0x82246618; its own slot 15 (this, 1); the object at this+76 (vtable slot 8); under the lock the voice's
// node in the engine's list (engine[88] + this) is unlinked; the object at this+76 released (slot 1) and cleared; sub_829315E0(this).
namespace n_8291EDB8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291EDB8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(128);
  const u32 o = u32(self);
  G3_ST(StW(s, base, o, 0x82246618u));
  ctx.r4.s64 = 1;
  { const u32 fn = LdW(base, 0x82246618u + 60u); G3_VCALL(fn); }
  if (ctx.r3.s32 >= 0) {
    ctx.r3.u64 = LdW(base, o + 76u);
    if (ctx.r3.u32 != 0) {
      const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 32u);
      G3_VCALL(fn);
    }
  }
  const u32 eng = LdW(base, 0x82CAD284u);
  G3_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  G3_LST(ListUnlink(s, base, LdW(base, eng + 88u) + o));
  G3_LEAVE_LOCK();
  ctx.r3.u64 = LdW(base, o + 76u);
  if (ctx.r3.u32 != 0) {
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 4u);
    G3_VCALL(fn);
    G3_ST(StW(s, base, o + 76u, 0));
  }
  ctx.r3.u64 = self;
  G3_CALL(C::sub_829315E0(ctx, base, s));
  G3_LEAVE();
  return true;
}
}
// sub_8291F2B8: constructor of the voice: sub_829311C8(this), vtable word 0x82246618, the float at this+140 = 1.0f (the constant at 0x82258A24); under the lock
// this's node (this + head[8]) is appended to the engine's list at engine+80; returns this.
namespace n_8291F2B8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291F2B8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(128);
  const u32 o = u32(self);
  G3_CALL(C::__imp__sub_829311C8(ctx, base, s));
  const u32 fb0 = LdW(base, 0x82258A24u);
  G3_ST(StW(s, base, o, 0x82246618u));
  G3_ST(StW(s, base, o + 140u, QuietBits(fb0)));
  const u32 head = LdW(base, 0x82CAD284u) + 80u;
  G3_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  G3_LST(ListAdd(s, base, head, LdW(base, head + 8u) + o));
  G3_LEAVE_LOCK();
  ctx.r3.u64 = self;
  G3_LEAVE();
  return true;
}
}
// sub_8291F9B8: destructor of the effect voice: vtable word 0x82246678, sub_829323E0(this, 1); under the lock this's node in the engine's list of the
// record engine[124] + 44 * this[76] is unlinked; sub_829315E0(this).
namespace n_8291F9B8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291F9B8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(128);
  const u32 o = u32(self);
  G3_ST(StW(s, base, o, 0x82246678u));
  ctx.r4.s64 = 1;
  G3_CALL(C::sub_829323E0(ctx, base, s));
  const u32 rec = LdB(base, o + 76u) * 44u + LdW(base, LdW(base, 0x82CAD284u) + 124u);
  G3_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  G3_LST(ListUnlink(s, base, LdW(base, rec + 8u) + o));
  G3_LEAVE_LOCK();
  ctx.r3.u64 = self;
  G3_CALL(C::sub_829315E0(ctx, base, s));
  G3_LEAVE();
  return true;
}
}
// sub_8291FB48: constructor of the effect voice: sub_829311C8(this, r5, 1), vtable word 0x82246678, this[76] = the byte at r4+10; under the lock this's node
// is appended to the list of the record engine[124] + 44 * that byte; returns this.
namespace n_8291FB48 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291FB48)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, desc = ctx.r4.u64, a5 = ctx.r5.u64;
  G3_ENTER(128);
  const u32 o = u32(self);
  ctx.r4.u64 = a5;
  ctx.r5.s64 = 1;
  G3_CALL(C::__imp__sub_829311C8(ctx, base, s));
  G3_ST(StW(s, base, o, 0x82246678u));
  const u32 b = LdB(base, u32(desc) + 10u);
  G3_ST(StB(s, base, o + 76u, b));
  const u32 head = b * 44u + LdW(base, LdW(base, 0x82CAD284u) + 124u);
  G3_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  G3_LST(ListAdd(s, base, head, LdW(base, head + 8u) + o));
  G3_LEAVE_LOCK();
  ctx.r3.u64 = self;
  G3_LEAVE();
  return true;
}
}
// sub_82930930: under the lock the node at this+24 is unlinked; returns 0.
namespace n_82930930 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930930)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(128);
  G3_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  G3_LST(ListUnlink(s, base, u32(self) + 24u));
  G3_LEAVE_LOCK();
  ctx.r3.u64 = 0;
  G3_LEAVE();
  return true;
}
}
// sub_82930AA8: r = sub_82930698(engine, this) (the record for this voice's class); when it is not null, under the lock this's node (this + head[8]) is
// appended to the list at r[40]; returns 0.
namespace n_82930AA8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82930AA8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(128);
  const u32 o = u32(self);
  ctx.r4.u64 = self;
  ctx.r3.u64 = LdW(base, 0x82CAD284u);
  G3_CALL(C::__imp__sub_82930698(ctx, base, s));
  const u32 r27 = ctx.r3.u32;
  if (r27 != 0) {
    G3_ENTER_LOCK(depth, raised);
    (void)depth; (void)raised;
    const u32 head = LdW(base, r27 + 40u);
    G3_LST(ListAdd(s, base, head, LdW(base, head + 8u) + o));
    G3_LEAVE_LOCK();
  }
  ctx.r3.u64 = 0;
  G3_LEAVE();
  return true;
}
}
// sub_829317E0: under the lock the node at this+24 is unlinked; then for each of the count (byte at +69) slots of the array at this[72]: the slot's object's
// reference word at +40 is decremented and when it reaches zero vtable slot 15 (obj, 0) is called; stops at a negative result.
namespace n_829317E0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_829317E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(128);
  const u32 o = u32(self);
  G3_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  G3_LST(ListUnlink(s, base, o + 24u));
  G3_LEAVE_LOCK();
  ctx.r3.u64 = 0;
  if (LdB(base, o + 69u) != 0) {
    u32 i = 0, off = 0;
    for (;;) {
      if (ctx.r3.s32 < 0) break;
      const u32 obj = LdW(base, LdW(base, o + 72u) + off);
      ctx.r3.u64 = obj;
      const u32 r11 = LdW(base, obj + 40u) - 1u;
      G3_ST(StW(s, base, obj + 40u, r11));
      if (r11 == 0) {
        ctx.r4.s64 = 0;
        const u32 fn = LdW(base, LdW(base, obj) + 60u);
        G3_VCALL(fn);
      } else {
        ctx.r3.s64 = 0;
      }
      i += 1u; off += 12u;
      if (!(i < LdB(base, o + 69u))) break;
    }
  }
  G3_LEAVE();
  return true;
}
}
// sub_82931980: for each of the count (byte at +69) slots of the array at this[72]: the slot's object's word +40 is incremented and its vtable slot 14 called
// (stops at a negative result, which is returned); then r = this->vtable[13](this, &record): record byte 0 = 0: the list of engine+80, 1: the one of
// engine[124] + 44 * this[76], else none; under the lock this's node (this + head[8]) is appended to the list at that record's [40]; returns 0.
namespace n_82931980 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82931980)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G3_ENTER(144);
  const u32 o = u32(self);
  ctx.r3.u64 = 0;
  if (LdB(base, o + 69u) != 0) {
    u32 i = 0, off = 0;
    for (;;) {
      if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
      const u32 obj = LdW(base, LdW(base, o + 72u) + off);
      ctx.r3.u64 = obj;
      G3_ST(StW(s, base, obj + 40u, LdW(base, obj + 40u) + 1u));
      const u32 fn = LdW(base, LdW(base, obj) + 56u);
      G3_VCALL(fn);
      i += 1u; off += 12u;
      if (!(i < LdB(base, o + 69u))) break;
    }
  }
  if (ctx.r3.s32 < 0) { G3_LEAVE(); return true; }
  const u32 eng = LdW(base, 0x82CAD284u);
  ctx.r4.s64 = i64(sp1) + 80;
  ctx.r3.u64 = self;
  { const u32 fn = LdW(base, LdW(base, o) + 52u); G3_VCALL(fn); }
  const u32 kind = LdB(base, sp1 + 80u);
  u32 r27;
  if (kind < 1u) r27 = eng + 80u;
  else if (kind == 1u) r27 = LdB(base, o + 76u) * 44u + LdW(base, eng + 124u);
  else { ctx.r3.u64 = 0; G3_LEAVE(); return true; }
  if (r27 != 0) {
    G3_ENTER_LOCK(depth, raised);
    (void)depth; (void)raised;
    const u32 head = LdW(base, r27 + 40u);
    G3_LST(ListAdd(s, base, head, LdW(base, head + 8u) + o));
    G3_LEAVE_LOCK();
  }
  ctx.r3.u64 = 0;
  G3_LEAVE();
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// The longer methods: the entry table's growth, the voice record builders, the source's step, the trace callback, and the
// state changes made under the library's spin lock. Each is written from what the function does (2026-12-17): the fields
// it reads, the calls it makes and the order of its loads and stores. A load is repeated where the original reads a word
// again after a store or a call, because a callee or another thread may have changed it.
// ---------------------------------------------------------------------------------------------------------------------
constexpr u32 kEngine = 0x82CAD284u;    // the word that holds the engine object
// stfs of a computed single to a heap object: recorded, stored big-endian, the card marked (the generated code's REX_STORE_D_F32BE_C)
#define G3_STF(a, v) do { const u32 a_ = u32(a); if (!s.Note(a_, 4)) [[unlikely]] return true; REX_STORE_D_F32BE(a_, 0, v); ::banjo::hot::Card(base, a_, 1); } while (0)

// The spin lock at kLock: +4 the nesting depth, +8 the owning thread (r13), +12 the IRQL to go back to.
// SpinEnter: KeRaiseIrqlToDpcLevel; unless this thread owns the lock already: KeAcquireSpinLockAtRaisedIrql, the owner and the IRQL byte
// stored, the depth read again; then depth + 1 stored. `depth` is the stored depth. `irql` is the level a release that follows at once
// lowers to without reading the byte again: the raise's result when the lock was taken here, else the stored byte.
// These helpers return false when the guard's logged run has ended (the native then returns true at once).
template <class C, class S>
[[gnu::always_inline]] inline bool SpinEnter(PPCContext& __restrict ctx, u8* base, S& s, u32& depth, u64& irql) {
  G3_CALL_B(C::__imp__KeRaiseIrqlToDpcLevel(ctx, base, s));
  const u64 raised = ctx.r3.u64;
  const u32 me = ctx.r13.u32;
  u32 d = LdW(base, kLock + 4u);
  if (d != 0 && me == LdW(base, kLock + 8u)) {
    irql = LdB(base, kLock + 12u);
  } else {
    ctx.r3.u64 = SX(kLock);
    G3_CALL_B(C::__imp__KeAcquireSpinLockAtRaisedIrql(ctx, base, s));
    if (!StW(s, base, kLock + 8u, me)) return false;
    if (!StB(s, base, kLock + 12u, u32(raised))) return false;
    d = LdW(base, kLock + 4u);
    irql = raised;
  }
  d += 1u;
  if (!StW(s, base, kLock + 4u, d)) return false;
  depth = d;
  return true;
}
// The release at depth zero: the IRQL byte and the owner cleared, KeReleaseSpinLockFromRaisedIrql, KfLowerIrql(irql).
template <class C, class S>
[[gnu::always_inline]] inline bool SpinRelease(PPCContext& __restrict ctx, u8* base, S& s, u64 irql) {
  ctx.r3.u64 = SX(kLock);
  if (!StB(s, base, kLock + 12u, 0)) return false;
  if (!StW(s, base, kLock + 8u, 0)) return false;
  G3_CALL_B(C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s));
  ctx.r3.u64 = irql;
  G3_CALL_B(C::__imp__KfLowerIrql(ctx, base, s));
  return true;
}
// Leave with the depth and the owner the original has in hand at that point (`depth` becomes what its register holds afterwards): nothing
// at depth zero or when another thread owns the lock; else depth - 1 stored and, at zero, the release with the IRQL byte read now.
// `reread`: the original reads the depth word again after a release.
template <class C, class S>
[[gnu::always_inline]] inline bool SpinLeaveWith(PPCContext& __restrict ctx, u8* base, S& s, u32& depth, u32 owner, bool reread) {
  if (depth == 0 || ctx.r13.u32 != owner) return true;
  depth -= 1u;
  if (!StW(s, base, kLock + 4u, depth)) return false;
  if (depth != 0) return true;
  const u64 irql = LdB(base, kLock + 12u);
  if (!SpinRelease<C>(ctx, base, s, irql)) return false;
  if (reread) depth = LdW(base, kLock + 4u);
  return true;
}
// The usual leave: the owner word is read now.
template <class C, class S>
[[gnu::always_inline]] inline bool SpinLeave(PPCContext& __restrict ctx, u8* base, S& s, u32& depth, bool reread) {
  return SpinLeaveWith<C>(ctx, base, s, depth, LdW(base, kLock + 8u), reread);
}
// The leave right after an enter, nothing in between: the depth, the owner (this thread) and the IRQL are still in registers.
template <class C, class S>
[[gnu::always_inline]] inline bool SpinLeaveHeld(PPCContext& __restrict ctx, u8* base, S& s, u32 depth, u64 irql) {
  if (depth == 0) return true;
  depth -= 1u;
  if (!StW(s, base, kLock + 4u, depth)) return false;
  if (depth != 0) return true;
  return SpinRelease<C>(ctx, base, s, irql);
}

// sub_8291E3D8: AddEntries(this, list r4). The table at this+20 has this[16] slots of two words; a slot with both words zero is free.
// The list (count byte at +0, 12-byte records at the pointer +4) is put into free slots in table order: the record's words 4 and 8 go
// into the slot and the record's first byte becomes the slot's index + 128. Records that found no free slot make the table grow by their
// number (128 slots at most, else out of memory): a new block from sub_82915AF0 (pool 0x82CAD22C, tag 0x61820004), the old slots copied,
// the old block freed by sub_82915B00, and the rest of the records placed in the new slots at the end. Returns 0.
namespace n_8291E3D8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291E3D8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, list = ctx.r4.u32;
  G3_ENTER(144);
  u32 placed = 0;
  if (LdB(base, list) != 0) {
    u32 slot = 0, record_offset = 0;
    for (;;) {
      slot = slot == 0 ? LdW(base, self + 20u) : slot + 8u;     // the first search starts at the table, a later one behind the slot just filled
      const u32 count = LdW(base, self + 16u);
      const u32 table = LdW(base, self + 20u);
      bool free_slot = false;
      for (u32 end = (count << 3) + table; slot < end; end = (LdW(base, self + 16u) << 3) + LdW(base, self + 20u)) {
        if (LdW(base, slot + 4u) == 0 && LdW(base, slot) == 0) { free_slot = true; break; }
        slot += 8u;
      }
      if (!free_slot) break;
      const u32 record = LdW(base, list + 4u) + record_offset;
      placed += 1u;
      record_offset += 12u;
      const u32 first = LdW(base, record + 4u);
      G3_ST(StB(s, base, record, u32(s32(slot - table) >> 3) + 128u));
      G3_ST(StW(s, base, slot, first));
      G3_ST(StW(s, base, slot + 4u, LdW(base, record + 8u)));
      if (!(placed < LdB(base, list))) break;
    }
  }
  const u32 extra = LdB(base, list) - placed;
  if (extra == 0) { ctx.r3.u64 = 0; G3_LEAVE(); return true; }
  const u32 total = LdW(base, self + 16u) + extra;
  if (total > 128u) { ctx.r3.u64 = kEOutOfMemory; G3_LEAVE(); return true; }
  ctx.r5.u64 = kTag4;
  ctx.r4.u64 = u32(total << 3);
  ctx.r3.u64 = SX(kPool);
  G3_CALL(C::__imp__sub_82915AF0(ctx, base, s));
  const u64 grown = ctx.r3.u64;
  if (u32(grown) == 0) { ctx.r3.u64 = kEOutOfMemory; G3_LEAVE(); return true; }
  const u32 old_count = LdW(base, self + 16u);
  if (old_count != 0) {
    ctx.r5.u64 = u32(old_count << 3);
    ctx.r4.u64 = LdW(base, self + 20u);
    ctx.r3.u64 = grown;
    G3_CALL(C::sub_828D7DB0(ctx, base, s));
    ctx.r4.u64 = LdW(base, self + 20u);
    if (ctx.r4.u32 != 0) {
      ctx.r5.u64 = kTag4;
      REX_DEAD_DEF(r3, ctx.r3.u64 = SX(kPool));
      G3_CALL(C::__imp__sub_82915B00(ctx, base, s));
      G3_ST(StW(s, base, self + 20u, 0));
    }
  }
  const u32 count = LdW(base, self + 16u);
  G3_ST(StW(s, base, self + 20u, u32(grown)));
  G3_ST(StW(s, base, self + 16u, count + extra));
  u32 record_offset = placed * 12u;
  u32 i = 0;
  do {
    const u32 slot = ((LdW(base, self + 16u) - extra + i) << 3) + u32(grown);
    const u32 table = LdW(base, self + 20u);
    const u32 record = LdW(base, list + 4u) + record_offset;
    i += 1u;
    record_offset += 12u;
    const u32 first = LdW(base, record + 4u);
    G3_ST(StB(s, base, record, u32(s32(slot - table) >> 3) + 128u));
    G3_ST(StW(s, base, slot, first));
    G3_ST(StW(s, base, slot + 4u, LdW(base, record + 8u)));
  } while (i < extra);
  ctx.r3.u64 = 0;
  G3_LEAVE();
  return true;
}
}

// sub_8291EBC0: SetGain(this): f1 = the float at this+140 times a scale: for a kind byte this[144] below 2 the float word 33 + kind of the
// engine, else the constant 1.0 at 0x82258A24. Ends in a jump to slot 22 (offset 88) of the object at this+76, which gets the product.
namespace n_8291EBC0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291EBC0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const u32 kind = LdB(base, self + 144u);
  ctx.fpscr.disableFlushMode();
  double scale;
  if (kind < 2u) {
    scale = double(REX_LOAD_F32(((kind + 33u) << 2) + LdW(base, kEngine)));
  } else {
    scale = double(std::bit_cast<float>(u32(REX_RO_U32(0x82258A24, 0x3F800000))));
  }
  const u32 target = LdW(base, self + 76u);
  ctx.f1.f64 = REX_FMULS(double(REX_LOAD_D_F32(self, 140)), scale);
  ctx.r3.u64 = target;
  const u32 fn = LdW(base, LdW(base, target) + 88u);
  G3_VCALL(fn);
  return true;
}
}

// sub_8291ECD8: SizeOf(this, out r4): the format record of this voice (sub_8291EC10 into the frame) gives two sizes (sub_82931258); a
// second record of ten doublewords is filled from this (word 88, the first 56 bytes, the float at +60, bytes 59 and 64, words 80 and 84)
// and given to sub_8291E270 with the object at engine[60]; *out = the sum of the two sizes. Returns 0, also when a callee fails (then
// *out is not written).
namespace n_8291ECD8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291ECD8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self64 = ctx.r3.u64;
  const u32 self = u32(self64), out = ctx.r4.u32;
  G3_ENTER(240);
  const u32 format = sp1 + 96u, sizes = sp1 + 80u, record = sp1 + 128u;
  const u32 owner = LdW(base, LdW(base, kEngine) + 60u);
  ctx.r4.s64 = i64(format);
  G3_CALL(C::sub_8291EC10(ctx, base, s));
  ctx.r4.s64 = i64(sizes);
  ctx.r3.s64 = i64(format);
  G3_CALL(C::sub_82931258(ctx, base, s));
  if (ctx.r3.s32 < 0) { ctx.r3.u64 = 0; G3_LEAVE(); return true; }
  for (u32 i = 0; i < 10; ++i) G3_ST(StDs(s, base, record + 8u * i, 0));
  const u32 word88 = LdW(base, self + 88u);
  G3_ST(StBs(s, base, record, 0));
  G3_ST(StWs(s, base, record + 4u, word88));
  ctx.r3.s64 = i64(record) + 8;
  ctx.r5.s64 = 56;
  ctx.r4.u64 = self64;
  G3_MEMCPY_CONST(56, C::sub_828D7DB0(ctx, base, s));
  const u32 byte59 = LdB(base, self + 59u);
  ctx.r5.s64 = i64(sizes) + 4;
  ctx.r4.s64 = i64(record);
  const u32 gain_bits = LdW(base, self + 60u);
  ctx.r3.u64 = owner;
  G3_ST(StWs(s, base, record + 64u, QuietBits(gain_bits)));
  G3_ST(StBs(s, base, record + 68u, byte59));
  G3_ST(StBs(s, base, record + 69u, LdB(base, self + 64u)));
  G3_ST(StWs(s, base, record + 72u, LdW(base, self + 80u)));
  G3_ST(StWs(s, base, record + 76u, LdW(base, self + 84u)));
  G3_CALL(C::sub_8291E270(ctx, base, s));
  const bool failed = ctx.r3.s32 < 0;
  ctx.r3.u64 = 0;
  if (!failed) G3_ST(StW(s, base, out, LdW(base, sizes + 4u) + LdW(base, sizes)));
  G3_LEAVE();
  return true;
}
}

// sub_8291EF58: Init(this, description r4): this+84 takes a 56-byte copy of the description and this[144] its byte 56; the description's
// format record (sub_8291EC10 into the frame) is handed to sub_82931310(this, record); when that does not fail, the same ten-doubleword
// record as in SizeOf is filled from the description and given to sub_82931D98(this, this+76, record, 255), whose result is returned.
namespace n_8291EF58 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291EF58)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self64 = ctx.r3.u64, desc64 = ctx.r4.u64;
  const u32 self = u32(self64), desc = u32(desc64);
  G3_ENTER(224);
  const u32 format = sp1 + 80u, record = sp1 + 112u;
  ctx.r5.s64 = 56;
  ctx.r3.u64 = self64 + 84u;
  G3_MEMCPY_CONST(56, C::sub_828D7DB0(ctx, base, s));
  const u32 byte56 = LdB(base, desc + 56u);
  ctx.r4.s64 = i64(format);
  ctx.r3.u64 = desc64;
  G3_ST(StB(s, base, self + 144u, byte56));
  G3_CALL(C::sub_8291EC10(ctx, base, s));
  ctx.r4.s64 = i64(format);
  ctx.r3.u64 = self64;
  G3_CALL(C::sub_82931310(ctx, base, s));
  if (ctx.r3.s32 >= 0) {
    for (u32 i = 0; i < 10; ++i) G3_ST(StDs(s, base, record + 8u * i, 0));
    const u32 word88 = LdW(base, desc + 88u);
    G3_ST(StBs(s, base, record, 0));
    G3_ST(StWs(s, base, record + 4u, word88));
    ctx.r3.s64 = i64(record) + 8;
    ctx.r5.s64 = 56;
    ctx.r4.u64 = desc64;
    G3_MEMCPY_CONST(56, C::sub_828D7DB0(ctx, base, s));
    const u32 byte59 = LdB(base, desc + 59u);
    ctx.r6.s64 = 255;
    ctx.r5.s64 = i64(record);
    const u32 gain_bits = LdW(base, desc + 60u);
    ctx.r4.u64 = self64 + 76u;
    G3_ST(StWs(s, base, record + 64u, QuietBits(gain_bits)));
    ctx.r3.u64 = self64;
    G3_ST(StBs(s, base, record + 68u, byte59));
    G3_ST(StBs(s, base, record + 69u, LdB(base, desc + 64u)));
    G3_ST(StWs(s, base, record + 72u, LdW(base, desc + 80u)));
    G3_ST(StWs(s, base, record + 76u, LdW(base, desc + 84u)));
    G3_CALL(C::__imp__sub_82931D98(ctx, base, s));
  }
  G3_LEAVE();
  return true;
}
}

// sub_8291FD90: the trace callback (id r3, index r4). Seven counters sit at 0x82CAD2A4 with an enable byte each at +28. Id 16 / 17 clears /
// sets the enable byte `index`; id 255 reports every enabled counter: sub_8290D860(0x40000 | number, the counter as a single). Other ids
// do nothing.
namespace n_8291FD90 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291FD90)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  constexpr u32 kCounters = 0x82CAD2A4u, kEnabled = kCounters + 28u;
  const u32 id = ctx.r3.u32;
  G3_ENTER(128);
  if (id == 16u || id == 17u) {
    G3_ST(StB(s, base, kEnabled + ctx.r4.u32, id == 17u ? 1u : 0u));
  } else if (id == 255u) {
    for (u32 i = 0; i < 7u; ++i) {
      if (LdB(base, kEnabled + i) == 0) continue;
      const s32 count = s32(LdW(base, kCounters + 4u * i));
      ctx.r3.u64 = i | 0x40000u;
      ctx.f1.f64 = rex::ppc::RoundToSingleAnyMode(double(i64(count)));
      G3_CALL(C::__imp__sub_8290D860(ctx, base, s));
    }
  }
  G3_LEAVE();
  return true;
}
}

// sub_82920F50: the source's step (this). Nothing to do (returns 0) when the position this[8] has reached the frame count this[4] or the
// output count this[28] its limit this[24]. A pending change (this[80] not zero) with either of its low two bits set works out the rate
// ratio this[44] = this[16] / this[32] as singles and picks the conversion routine this[76] from the table at 0x82247A10, indexed by
// [routine][channels this[12]][sample width]: routine 3 for any ratio, 4 for equal rates and 5 for an output rate of twice the input
// (the last two only with bit 0 of this[84]; bit 7 of this[84] selects routines 0 to 2 in their place); width 1, 2, 3, 4 for the
// format bytes 1, 2, 4, 6 at this[13], else 0. The pending word is cleared, the routine called, and the frames consumed returned.
namespace n_82920F50 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_82920F50)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  constexpr u32 kRoutines = 0x82247A10u;
  const u64 self64 = ctx.r3.u64;
  const u32 self = u32(self64);
  G3_ENTER(128);
  const u32 position = LdW(base, self + 8u);
  if (!(position < LdW(base, self + 4u)) || !(LdW(base, self + 28u) < LdW(base, self + 24u))) {
    ctx.r3.u64 = 0;
    G3_LEAVE();
    return true;
  }
  const u32 pending = LdW(base, self + 80u);
  if (pending != 0) {
    if ((pending & 3u) != 0) {
      const u32 out_rate = LdW(base, self + 32u);
      const u32 in_rate = LdW(base, self + 16u);
      const u32 flags = LdW(base, self + 84u);
      ctx.fpscr.disableFlushMode();
      const double in_single = double(float(double(i64(in_rate))));
      const double out_single = double(float(double(i64(out_rate))));
      const double ratio = REX_FDIVS(in_single, out_single);
      G3_STF(self + 44u, ratio);
      u32 routine = 3u;
      if ((flags & 1u) != 0) {
        if (LdW(base, self + 16u) == out_rate) routine = 4u;
        else if (u32(LdW(base, self + 16u) << 1) == out_rate) routine = 5u;
      }
      if ((flags & 0x80u) != 0) routine -= 3u;
      const u32 format = LdB(base, self + 13u), channels = LdB(base, self + 12u);
      const u32 width = (format == 1u || format == 2u || format == 4u || format == 6u) ? (format >> 1) + 1u : 0u;
      const u32 entry = ((routine * 5u + channels) * 5u + width) << 2;
      G3_ST(StW(s, base, self + 76u, LdW(base, kRoutines + entry)));
    }
    G3_ST(StW(s, base, self + 80u, 0));
  }
  ctx.r3.u64 = self64;
  { const u32 fn = LdW(base, self + 76u); G3_VCALL(fn); }
  ctx.r3.u64 = u64(LdW(base, self + 8u)) - u64(position);
  G3_LEAVE();
  return true;
}
}

// sub_8291F038: Stop(this), all of it under the spin lock. A voice that is not started (bit 6 of this[61] clear) returns E_ABORT. Else
// sub_8291CDC8(engine, this), then the voice's list node (at this + engine[76]) is taken out of its list, then bit 6 is cleared; each of
// the two steps takes the lock again on its own. Returns 0.
namespace n_8291F038 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291F038)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self64 = ctx.r3.u64;
  const u32 self = u32(self64);
  G3_ENTER(128);
  u32 outer = 0;
  u64 irql = 0, unused = 0;
  G3_ST(SpinEnter<C>(ctx, base, s, outer, irql));
  if ((LdB(base, self + 61u) & 0x40u) == 0) {
    G3_ST(SpinLeaveHeld<C>(ctx, base, s, outer, irql));
    ctx.r3.u64 = kEAbort;
    G3_LEAVE();
    return true;
  }
  ctx.r4.u64 = self64;
  ctx.r3.u64 = LdW(base, kEngine);
  G3_CALL(C::sub_8291CDC8(ctx, base, s));
  const u32 engine = LdW(base, kEngine);
  {
    u32 depth = 0;
    G3_ST(SpinEnter<C>(ctx, base, s, depth, unused));
    const u32 node = LdW(base, engine + 76u) + self;
    u32 owner = ctx.r13.u32;
    if (LdW(base, node) != node) {
      G3_ST(ListUnlink(s, base, node));
      owner = LdW(base, kLock + 8u);
      depth = LdW(base, kLock + 4u);
    }
    G3_ST(SpinLeaveWith<C>(ctx, base, s, depth, owner, false));
  }
  {
    u32 depth = 0;
    G3_ST(SpinEnter<C>(ctx, base, s, depth, unused));
    G3_ST(StB(s, base, self + 61u, LdB(base, self + 61u) & 191u));
    depth = LdW(base, kLock + 4u);
    G3_ST(SpinLeave<C>(ctx, base, s, depth, true));
    outer = depth;
  }
  G3_ST(SpinLeave<C>(ctx, base, s, outer, false));
  ctx.r3.u64 = 0;
  G3_LEAVE();
  return true;
}
}

// sub_8291F3E0: Start(this), under the spin lock. Bit 0 of this[61] set: returns E_UNEXPECTED (0x8000FFFF). Already started (bit 6):
// returns 0. Else bit 6 is set and the voice's list node (at this + engine[76]) is put at the end of the engine's list at engine+68, each
// step taking the lock again on its own. Returns 0.
namespace n_8291F3E0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_8291F3E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  constexpr u64 kEUnexpected = 0xFFFFFFFF8000FFFFull;
  const u32 self = ctx.r3.u32;
  G3_ENTER(144);
  u64 result = 0, unused = 0;
  u32 outer = 0;
  G3_ST(SpinEnter<C>(ctx, base, s, outer, unused));
  const u32 state = LdB(base, self + 61u);
  if ((state & 1u) != 0) {
    result = kEUnexpected;
  } else if ((state & 0x40u) == 0) {
    {
      u32 depth = 0;
      G3_ST(SpinEnter<C>(ctx, base, s, depth, unused));
      G3_ST(StB(s, base, self + 61u, LdB(base, self + 61u) | 0x40u));
      depth = LdW(base, kLock + 4u);
      G3_ST(SpinLeave<C>(ctx, base, s, depth, false));
    }
    const u32 head = LdW(base, kEngine) + 68u;
    {
      u32 depth = 0;
      G3_ST(SpinEnter<C>(ctx, base, s, depth, unused));
      G3_ST(ListAdd(s, base, head, LdW(base, head + 8u) + self));
      depth = LdW(base, kLock + 4u);
      G3_ST(SpinLeave<C>(ctx, base, s, depth, true));
      outer = depth;
    }
  }
  G3_ST(SpinLeave<C>(ctx, base, s, outer, false));
  ctx.r3.u64 = result;
  G3_LEAVE();
  return true;
}
}

// sub_829321C8: StopSource(this), between sub_827C7BC8(1) calls and under the spin lock. With bit 0 of this[61] set, bit 2 is cleared. Else
// bits 0 and 6 are replaced by bit 0 set and the object's slot 19 (offset 76) is called. Each change takes the lock again. Returns 0.
namespace n_829321C8 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_829321C8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self64 = ctx.r3.u64;
  const u32 self = u32(self64);
  G3_ENTER(128);
  ctx.r3.s64 = 1;
  G3_CALL(C::sub_827C7BC8(ctx, base, s));
  u32 outer = 0, depth = 0;
  u64 unused = 0;
  G3_ST(SpinEnter<C>(ctx, base, s, outer, unused));
  if ((LdB(base, self + 61u) & 1u) != 0) {
    G3_ST(SpinEnter<C>(ctx, base, s, depth, unused));
    G3_ST(StB(s, base, self + 61u, LdB(base, self + 61u) & 251u));
    depth = LdW(base, kLock + 4u);
    G3_ST(SpinLeave<C>(ctx, base, s, depth, true));
    outer = depth;
  } else {
    G3_ST(SpinEnter<C>(ctx, base, s, depth, unused));
    G3_ST(StB(s, base, self + 61u, (LdB(base, self + 61u) & 190u) | 1u));
    depth = LdW(base, kLock + 4u);
    G3_ST(SpinLeave<C>(ctx, base, s, depth, false));
    ctx.r3.u64 = self64;
    { const u32 fn = LdW(base, LdW(base, self) + 76u); G3_VCALL(fn); }
    outer = LdW(base, kLock + 4u);
  }
  G3_ST(SpinLeave<C>(ctx, base, s, outer, false));
  REX_DEAD_DEF(r3, ctx.r3.s64 = 1);
  G3_CALL(C::sub_827C7BC8(ctx, base, s));
  ctx.r3.u64 = 0;
  G3_LEAVE();
  return true;
}
}

// sub_829323E0: SetState(this, r4), between sub_827C7BC8(2) calls and under the spin lock.
//   r4 bit 0 set: sub_8291CDC8(engine, this); then, with bit 0 of this[61] set, bits 0, 2 and 6 are cleared and the object's slot 20
//   (offset 80) is called.
//   r4 bit 0 clear: with bit 0 of this[61] set, bit 2 is set and the half word this[62] is copied to this[64].
// Each change of this[61] takes the lock again on its own. Returns 0.
namespace n_829323E0 {

#if PGR4_SDK_AUDIO_G3_OFF || defined(PGR4_SDK_AUDIO_G3_OFF_829323E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self64 = ctx.r3.u64;
  const u32 self = u32(self64);
  const bool with_engine = (ctx.r4.u32 & 1u) != 0;
  G3_ENTER(128);
  ctx.r3.s64 = 2;
  G3_CALL(C::sub_827C7BC8(ctx, base, s));
  u32 outer = 0, depth = 0;
  u64 irql = 0, unused = 0;
  G3_ST(SpinEnter<C>(ctx, base, s, outer, irql));
  if (with_engine) {
    ctx.r4.u64 = self64;
    ctx.r3.u64 = LdW(base, kEngine);
    G3_CALL(C::sub_8291CDC8(ctx, base, s));
    if ((LdB(base, self + 61u) & 1u) != 0) {
      G3_ST(SpinEnter<C>(ctx, base, s, depth, unused));
      G3_ST(StB(s, base, self + 61u, LdB(base, self + 61u) & 186u));
      depth = LdW(base, kLock + 4u);
      G3_ST(SpinLeave<C>(ctx, base, s, depth, false));
      ctx.r3.u64 = self64;
      { const u32 fn = LdW(base, LdW(base, self) + 80u); G3_VCALL(fn); }
    }
    outer = LdW(base, kLock + 4u);
    G3_ST(SpinLeave<C>(ctx, base, s, outer, false));
  } else if ((LdB(base, self + 61u) & 1u) == 0) {
    G3_ST(SpinLeaveHeld<C>(ctx, base, s, outer, irql));
  } else {
    G3_ST(SpinEnter<C>(ctx, base, s, depth, unused));
    G3_ST(StB(s, base, self + 61u, LdB(base, self + 61u) | 4u));
    depth = LdW(base, kLock + 4u);
    G3_ST(SpinLeave<C>(ctx, base, s, depth, true));
    G3_ST(SpinLeave<C>(ctx, base, s, depth, false));
    G3_ST(StH(s, base, self + 64u, LdH(base, self + 62u)));
  }
  REX_DEAD_DEF(r3, ctx.r3.s64 = 2);
  G3_CALL(C::sub_827C7BC8(ctx, base, s));
  ctx.r3.u64 = 0;
  G3_LEAVE();
  return true;
}
}

}  // namespace pgr4_sdk_audio_g3

namespace n_8291E2B0 = pgr4_sdk_audio_g3::n_8291E2B0;
namespace n_8291E2C8 = pgr4_sdk_audio_g3::n_8291E2C8;
namespace n_8291E350 = pgr4_sdk_audio_g3::n_8291E350;
namespace n_8291E250 = pgr4_sdk_audio_g3::n_8291E250;
namespace n_8291E270 = pgr4_sdk_audio_g3::n_8291E270;
namespace n_8291E290 = pgr4_sdk_audio_g3::n_8291E290;
namespace n_8291E5E0 = pgr4_sdk_audio_g3::n_8291E5E0;
namespace n_8291E658 = pgr4_sdk_audio_g3::n_8291E658;
namespace n_8291E8F8 = pgr4_sdk_audio_g3::n_8291E8F8;
namespace n_8291EAB0 = pgr4_sdk_audio_g3::n_8291EAB0;
namespace n_8291EF08 = pgr4_sdk_audio_g3::n_8291EF08;
namespace n_8291EF18 = pgr4_sdk_audio_g3::n_8291EF18;
namespace n_8291EF28 = pgr4_sdk_audio_g3::n_8291EF28;
namespace n_8291EF48 = pgr4_sdk_audio_g3::n_8291EF48;
namespace n_8291F8C0 = pgr4_sdk_audio_g3::n_8291F8C0;
namespace n_8291FAC8 = pgr4_sdk_audio_g3::n_8291FAC8;
namespace n_8291FEF0 = pgr4_sdk_audio_g3::n_8291FEF0;
namespace n_8291FF28 = pgr4_sdk_audio_g3::n_8291FF28;
namespace n_8291FF60 = pgr4_sdk_audio_g3::n_8291FF60;
namespace n_82920158 = pgr4_sdk_audio_g3::n_82920158;
namespace n_82930CA0 = pgr4_sdk_audio_g3::n_82930CA0;
namespace n_82930E18 = pgr4_sdk_audio_g3::n_82930E18;
namespace n_82931BD0 = pgr4_sdk_audio_g3::n_82931BD0;
namespace n_82931EC0 = pgr4_sdk_audio_g3::n_82931EC0;
namespace n_82931EF8 = pgr4_sdk_audio_g3::n_82931EF8;
namespace n_82931E30 = pgr4_sdk_audio_g3::n_82931E30;
namespace n_82931E78 = pgr4_sdk_audio_g3::n_82931E78;
namespace n_8291FAD8 = pgr4_sdk_audio_g3::n_8291FAD8;
namespace n_82930688 = pgr4_sdk_audio_g3::n_82930688;
namespace n_82930E10 = pgr4_sdk_audio_g3::n_82930E10;
namespace n_82930E28 = pgr4_sdk_audio_g3::n_82930E28;
namespace n_82930E30 = pgr4_sdk_audio_g3::n_82930E30;
namespace n_8291F3B0 = pgr4_sdk_audio_g3::n_8291F3B0;
namespace n_8291FC50 = pgr4_sdk_audio_g3::n_8291FC50;
namespace n_82930718 = pgr4_sdk_audio_g3::n_82930718;
namespace n_829311C8 = pgr4_sdk_audio_g3::n_829311C8;
namespace n_82920060 = pgr4_sdk_audio_g3::n_82920060;
namespace n_8291FFD8 = pgr4_sdk_audio_g3::n_8291FFD8;
namespace n_8291E7D0 = pgr4_sdk_audio_g3::n_8291E7D0;
namespace n_8291E840 = pgr4_sdk_audio_g3::n_8291E840;
namespace n_82930CB8 = pgr4_sdk_audio_g3::n_82930CB8;
namespace n_82930DA0 = pgr4_sdk_audio_g3::n_82930DA0;
namespace n_82930E38 = pgr4_sdk_audio_g3::n_82930E38;
namespace n_82930EA0 = pgr4_sdk_audio_g3::n_82930EA0;
namespace n_82930F00 = pgr4_sdk_audio_g3::n_82930F00;
namespace n_82930F78 = pgr4_sdk_audio_g3::n_82930F78;
namespace n_82930FC8 = pgr4_sdk_audio_g3::n_82930FC8;
namespace n_82931078 = pgr4_sdk_audio_g3::n_82931078;
namespace n_82931208 = pgr4_sdk_audio_g3::n_82931208;
namespace n_82931920 = pgr4_sdk_audio_g3::n_82931920;
namespace n_82931FD0 = pgr4_sdk_audio_g3::n_82931FD0;
namespace n_82930870 = pgr4_sdk_audio_g3::n_82930870;
namespace n_829308C8 = pgr4_sdk_audio_g3::n_829308C8;
namespace n_8291F850 = pgr4_sdk_audio_g3::n_8291F850;
namespace n_8291F940 = pgr4_sdk_audio_g3::n_8291F940;
namespace n_8291FAE0 = pgr4_sdk_audio_g3::n_8291FAE0;
namespace n_82930628 = pgr4_sdk_audio_g3::n_82930628;
namespace n_82930698 = pgr4_sdk_audio_g3::n_82930698;
namespace n_82930A10 = pgr4_sdk_audio_g3::n_82930A10;
namespace n_8291E150 = pgr4_sdk_audio_g3::n_8291E150;
namespace n_8291F6B0 = pgr4_sdk_audio_g3::n_8291F6B0;
namespace n_8291FC80 = pgr4_sdk_audio_g3::n_8291FC80;
namespace n_82930B98 = pgr4_sdk_audio_g3::n_82930B98;
namespace n_8291E6B8 = pgr4_sdk_audio_g3::n_8291E6B8;
namespace n_8291E880 = pgr4_sdk_audio_g3::n_8291E880;
namespace n_8291E960 = pgr4_sdk_audio_g3::n_8291E960;
namespace n_8291EAD0 = pgr4_sdk_audio_g3::n_8291EAD0;
namespace n_8291EC10 = pgr4_sdk_audio_g3::n_8291EC10;
namespace n_8291F600 = pgr4_sdk_audio_g3::n_8291F600;
namespace n_8291F7B0 = pgr4_sdk_audio_g3::n_8291F7B0;
namespace n_8291FE38 = pgr4_sdk_audio_g3::n_8291FE38;
namespace n_8291FE98 = pgr4_sdk_audio_g3::n_8291FE98;
namespace n_82920098 = pgr4_sdk_audio_g3::n_82920098;
namespace n_829305B8 = pgr4_sdk_audio_g3::n_829305B8;
namespace n_82930748 = pgr4_sdk_audio_g3::n_82930748;
namespace n_82930D30 = pgr4_sdk_audio_g3::n_82930D30;
namespace n_82931118 = pgr4_sdk_audio_g3::n_82931118;
namespace n_82931258 = pgr4_sdk_audio_g3::n_82931258;
namespace n_82931310 = pgr4_sdk_audio_g3::n_82931310;
namespace n_82931428 = pgr4_sdk_audio_g3::n_82931428;
namespace n_829314E8 = pgr4_sdk_audio_g3::n_829314E8;
namespace n_82931548 = pgr4_sdk_audio_g3::n_82931548;
namespace n_829315E0 = pgr4_sdk_audio_g3::n_829315E0;
namespace n_82931680 = pgr4_sdk_audio_g3::n_82931680;
namespace n_82931748 = pgr4_sdk_audio_g3::n_82931748;
namespace n_82931B00 = pgr4_sdk_audio_g3::n_82931B00;
namespace n_82931BE8 = pgr4_sdk_audio_g3::n_82931BE8;
namespace n_82931CD0 = pgr4_sdk_audio_g3::n_82931CD0;
namespace n_82931D98 = pgr4_sdk_audio_g3::n_82931D98;
namespace n_82931F30 = pgr4_sdk_audio_g3::n_82931F30;
namespace n_82932030 = pgr4_sdk_audio_g3::n_82932030;
namespace n_829320A8 = pgr4_sdk_audio_g3::n_829320A8;
namespace n_82932780 = pgr4_sdk_audio_g3::n_82932780;
namespace n_829328B8 = pgr4_sdk_audio_g3::n_829328B8;
namespace n_8291E9C8 = pgr4_sdk_audio_g3::n_8291E9C8;
namespace n_8291EDB8 = pgr4_sdk_audio_g3::n_8291EDB8;
namespace n_8291F2B8 = pgr4_sdk_audio_g3::n_8291F2B8;
namespace n_8291F9B8 = pgr4_sdk_audio_g3::n_8291F9B8;
namespace n_8291FB48 = pgr4_sdk_audio_g3::n_8291FB48;
namespace n_82930930 = pgr4_sdk_audio_g3::n_82930930;
namespace n_82930AA8 = pgr4_sdk_audio_g3::n_82930AA8;
namespace n_829317E0 = pgr4_sdk_audio_g3::n_829317E0;
namespace n_82931980 = pgr4_sdk_audio_g3::n_82931980;
namespace n_8291E3D8 = pgr4_sdk_audio_g3::n_8291E3D8;
namespace n_8291EBC0 = pgr4_sdk_audio_g3::n_8291EBC0;
namespace n_8291ECD8 = pgr4_sdk_audio_g3::n_8291ECD8;
namespace n_8291EF58 = pgr4_sdk_audio_g3::n_8291EF58;
namespace n_8291FD90 = pgr4_sdk_audio_g3::n_8291FD90;
namespace n_82920F50 = pgr4_sdk_audio_g3::n_82920F50;
namespace n_8291F038 = pgr4_sdk_audio_g3::n_8291F038;
namespace n_8291F3E0 = pgr4_sdk_audio_g3::n_8291F3E0;
namespace n_829321C8 = pgr4_sdk_audio_g3::n_829321C8;
namespace n_829323E0 = pgr4_sdk_audio_g3::n_829323E0;

}  // namespace banjo::hand
