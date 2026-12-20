// Project Gotham Racing 4 (XDK 2.0.6132, title 4D5307F9): hand-written natives of the XAudio library's glue code (slice G2, 0x82916000
// to 0x8291E000: accessors and setters, adjustor thunks, the effect parameter code, the voice / context lock wrappers, the worker
// thread's helpers and the voice category volume entry). Sample loops are not here.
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
// Kill switches, all default on: -DPGR4_SDK_AUDIO_G2_OFF=1 (every native here) or -DPGR4_SDK_AUDIO_G2_OFF_<ADDRESS>=1.
#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <rex/ppc/diet_ops.h>

#include <rex/ppc/context.h>
#include <simde/x86/sse2.h>
#include "cpu/banjo_hot_common.h"

#ifndef PGR4_SDK_AUDIO_G2_OFF
#define PGR4_SDK_AUDIO_G2_OFF 0
#endif

#ifdef PGR4_CALL_VIRTUAL
#define G2_CALL_VIRTUAL(fn) PGR4_CALL_VIRTUAL(fn)
#else
#define G2_CALL_VIRTUAL(fn) REX_CALL_INDIRECT_FUNC(fn)
#endif

namespace banjo::hand {

namespace pgr4_sdk_audio_g2 {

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

#define G2_ST(call) do { if (!(call)) [[unlikely]] return true; } while (0)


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
constexpr u64 kEAccessDenied = 0xFFFFFFFF80070005ull; // lis r3,-32761; ori r3,r3,5

#define G2_MEMSET_CONST(n, call) do { if (s.Open()) [[unlikely]] return true; REX_MEMSET_CONST(n, call); if (s.Stopped()) [[unlikely]] return true; } while (0)
// A constant-size memcpy / memset call as the generated code makes it: REX_MEMCPY_CONST copies inline when it can (and writes the stack slot r1-8
// the original's memcpy saves r3 in), else makes the call. A guarded (Logged) run ends before it (the inline copy is not recorded).
#define G2_MEMCPY_CONST(n, call) do { if (s.Open()) [[unlikely]] return true; REX_MEMCPY_CONST(n, call); if (s.Stopped()) [[unlikely]] return true; } while (0)
// ---------------------------------------------------------------------------------------------------------------------
// Adjustor thunks: r3 += DELTA (the adjustment from a secondary interface to the object, or the other way), then a tail call (or a
// REX_INL call of a leaf followed by the return). The callee is called as the original spells it; its result is the thunk's.
// ---------------------------------------------------------------------------------------------------------------------
#define G2_TAIL_ADD(DELTA, CALLEE) \
  template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { \
    if (kOff) return false; \
    ctx.r3.s64 = ctx.r3.s64 + (DELTA); \
    C::CALLEE(ctx, base, s); \
    return true; \
  }
#define G2_TAIL(CALLEE) \
  template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { \
    if (kOff) return false; \
    C::CALLEE(ctx, base, s); \
    return true; \
  }

namespace n_82918FD0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82918FD0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, __imp__sub_82918DD8)
}
namespace n_82918FD8 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82918FD8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-4, __imp__sub_829191D8)
}
namespace n_82918FE0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82918FE0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, __imp__sub_829191D8)
}
namespace n_82918FE8 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82918FE8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, sub_82918E68)
}
namespace n_829191C8 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_829191C8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(4, sub_82912FA8)
}
namespace n_829191D0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_829191D0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(4, sub_829130A0)
}
namespace n_82919B08 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919B08)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, __imp__sub_82919208)
}
namespace n_82919B10 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919B10)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-4, sub_82919008)
}
namespace n_82919B18 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919B18)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, sub_82919250)
}
namespace n_82919B20 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919B20)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-4, __imp__sub_829191D0)
}
namespace n_82919B28 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919B28)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, sub_829197E0)
}
namespace n_82919B30 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919B30)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, __imp__sub_82919160)
}
namespace n_82919B38 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919B38)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, __imp__sub_82919080)
}
namespace n_82919B40 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919B40)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, sub_82919348)
}
namespace n_82919B48 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919B48)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, sub_829194A8)
}
namespace n_82919B50 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919B50)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, __imp__sub_82919028)
}
namespace n_82919B58 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919B58)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL(sub_829197E0)
}
namespace n_8291AB80 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291AB80)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, sub_82919B60)
}
namespace n_8291AB88 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291AB88)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, sub_8291A9A0)
}
namespace n_8291AB90 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291AB90)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, sub_8291A7E8)
}
namespace n_8291AB98 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291AB98)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, __imp__sub_82919B58)
}
namespace n_8291B840 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291B840)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-4, __imp__sub_8291B960)
}
namespace n_8291B848 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291B848)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, __imp__sub_8291B960)
}
namespace n_8291B850 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291B850)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(16, sub_829184D0)
}
namespace n_8291B858 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291B858)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(16, sub_82918798)
}
namespace n_8291B860 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291B860)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(16, sub_82917FB8)
}
namespace n_8291BCF0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BCF0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, sub_8291B868)
}
namespace n_8291BCF8 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BCF8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, sub_8291BA18)
}
namespace n_8291BD00 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BD00)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, __imp__sub_8291B900)
}
namespace n_8291BD08 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BD08)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-4, __imp__sub_82912138)
}
namespace n_8291BD10 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BD10)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, sub_8291BAD8)
}
namespace n_8291BD18 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BD18)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, sub_8291B878)
}
namespace n_8291BD20 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BD20)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-4, __imp__sub_829191C8)
}
namespace n_8291BD28 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BD28)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, __imp__sub_8291B858)
}
namespace n_8291BD30 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BD30)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, sub_8291BBF0)
}
namespace n_8291BD38 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BD38)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, __imp__sub_8291B9B8)
}
namespace n_8291BD40 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BD40)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-4, sub_82918FF0)
}
namespace n_8291BD48 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BD48)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, __imp__sub_8291B888)
}
namespace n_8291BD50 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BD50)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-4, sub_82912198)
}
namespace n_8291BD58 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BD58)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, __imp__sub_8291B860)
}
namespace n_8291BD60 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BD60)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, __imp__sub_829190F8)
}
namespace n_8291BD68 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BD68)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, __imp__sub_8291B850)
}
namespace n_8291BD70 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BD70)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, sub_8291B8D0)
}
namespace n_8291C080 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291C080)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, sub_8291BF38)
}
namespace n_8291C088 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291C088)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G2_TAIL_ADD(-16, sub_8291BE48)
}
// ---------------------------------------------------------------------------------------------------------------------
// Helpers shared by the natives below: the float store forms of the generated code (guard note first, the card mark where the
// original's store has one), and XAudio's recursive spin lock at 0x82CAD214 (+4 depth, +8 owner thread (r13), +12 the saved IRQL
// byte), taken with KeRaiseIrqlToDpcLevel + KeAcquireSpinLockAtRaisedIrql and released with KeReleaseSpinLockFromRaisedIrql +
// KfLowerIrql in the original's order (lock order is behaviour: nothing here reorders, merges or drops a kernel call).
// ---------------------------------------------------------------------------------------------------------------------
#define G2_STORE_D_F32ANYC(r, d, v) do { const u32 a_ = u32(r) + u32(d); if (!s.Note(a_, 4)) [[unlikely]] return true; REX_STORE_D_F32ANY(a_, 0, v); ::banjo::hot::Card(base, a_, 1); } while (0)
#define G2_STORE_D_F32ANYN(r, d, v) do { const u32 a_ = u32(r) + u32(d); if (!s.Note(a_, 4)) [[unlikely]] return true; REX_STORE_D_F32ANY(a_, 0, v); } while (0)
#define G2_STORE_D_F32BEC(r, d, v) do { const u32 a_ = u32(r) + u32(d); if (!s.Note(a_, 4)) [[unlikely]] return true; REX_STORE_D_F32BE(a_, 0, v); ::banjo::hot::Card(base, a_, 1); } while (0)
#define G2_STORE_F32ANYC(x, v) do { const u32 a_ = u32(x); if (!s.Note(a_, 4)) [[unlikely]] return true; REX_STORE_F32ANY(a_, v); ::banjo::hot::Card(base, a_, 1); } while (0)
constexpr u32 kLock = 0x82CAD214u;
#define G2_CALL_B(x) do { x; if (s.Stopped()) [[unlikely]] return false; } while (0)

// Enter: raise, acquire (unless already owned by this thread), owner / IRQL byte stored, depth + 1 stored. `depth` receives the depth
// the original keeps in its register; `raised` the raise's result. false: the guarded run ended.
template <class C, class S>
[[gnu::always_inline]] inline bool LockEnterAt(PPCContext& __restrict ctx, u8* base, S& s, u64 lk64, u32& depth, u64& raised) {
  const u32 lk = u32(lk64);
  G2_CALL_B(C::__imp__KeRaiseIrqlToDpcLevel(ctx, base, s));
  raised = ctx.r3.u64;
  const u32 me = ctx.r13.u32;
  u32 d = LdW(base, lk + 4u);
  if (d == 0 || me != LdW(base, lk + 8u)) {
    ctx.r3.u64 = lk64;
    G2_CALL_B(C::__imp__KeAcquireSpinLockAtRaisedIrql(ctx, base, s));
    if (!StW(s, base, lk + 8u, me)) return false;
    if (!StB(s, base, lk + 12u, u32(raised))) return false;
    d = LdW(base, lk + 4u);
  }
  d += 1u;
  if (!StW(s, base, lk + 4u, d)) return false;
  depth = d;
  return true;
}
// Leave: when the depth is not zero and this thread owns the lock: depth - 1 stored; at zero the owner and the IRQL byte are cleared, the
// spin lock released and the IRQL lowered to the saved byte.
template <class C, class S>
[[gnu::always_inline]] inline bool LockLeaveAt(PPCContext& __restrict ctx, u8* base, S& s, u64 lk64) {
  const u32 lk = u32(lk64);
  const u32 depth = LdW(base, lk + 4u);
  if (depth == 0) return true;
  if (ctx.r13.u32 != LdW(base, lk + 8u)) return true;
  const u32 d = depth - 1u;
  if (!StW(s, base, lk + 4u, d)) return false;
  if (d != 0) return true;
  const u64 saved = LdB(base, lk + 12u);
  ctx.r3.u64 = lk64;
  if (!StB(s, base, lk + 12u, d)) return false;
  if (!StW(s, base, lk + 8u, d)) return false;
  G2_CALL_B(C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s));
  ctx.r3.u64 = saved;
  G2_CALL_B(C::__imp__KfLowerIrql(ctx, base, s));
  return true;
}
template <class C, class S>
[[gnu::always_inline]] inline bool LockEnter(PPCContext& __restrict ctx, u8* base, S& s, u32& depth, u64& raised) { return LockEnterAt<C>(ctx, base, s, SX(kLock), depth, raised); }
template <class C, class S>
[[gnu::always_inline]] inline bool LockLeave(PPCContext& __restrict ctx, u8* base, S& s) { return LockLeaveAt<C>(ctx, base, s, SX(kLock)); }
#define G2_ENTER_LOCK(depth, raised) \
  u32 depth = 0; u64 raised = 0; \
  if (!LockEnter<C>(ctx, base, s, depth, raised) || s.Stopped()) [[unlikely]] return true
#define G2_LEAVE_LOCK() if (!LockLeave<C>(ctx, base, s) || s.Stopped()) [[unlikely]] return true


// The same on the lock object embedded in a voice (this + 296): `lk` is the object's address as the original computes it (a 64-bit sum: the callee argument is that).
#define G2_ENTER_LOCK_AT(lk, depth, raised) \
  u32 depth = 0; u64 raised = 0; \
  if (!LockEnterAt<C>(ctx, base, s, (lk), depth, raised) || s.Stopped()) [[unlikely]] return true
#define G2_LEAVE_LOCK_AT(lk) if (!LockLeaveAt<C>(ctx, base, s, (lk)) || s.Stopped()) [[unlikely]] return true
// ---------------------------------------------------------------------------------------------------------------------
// Accessors, setters and small leaves (no calls). Only r3 (the result), where the original writes it, is set: the original's other
// scratch registers are dead after the return.
// ---------------------------------------------------------------------------------------------------------------------

// sub_82918FF0: AddRef of the interface at +8: the count word at this+8 is incremented; returns the new count (the 64-bit sum of the
// zero-extended word).
namespace n_82918FF0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82918FF0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const u64 c = u64(LdW(base, self + 8u)) + 1u;
  ctx.r3.u64 = c;
  G2_ST(StW(s, base, self + 8u, u32(c)));
  return true;
}
}
// sub_82919008: a descriptor fill: out->b0 = 4, out->h2 = the halfword at 0x82246348; returns 0.
namespace n_82919008 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919008)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 d = ctx.r4.u32;
  ctx.r3.u64 = 0;
  G2_ST(StB(s, base, d, 4));
  G2_ST(StH(s, base, d + 2u, REX_RO_U16(0x82246348, 0xAu)));
  return true;
}
}
// sub_82919150: GetWord168: *out = the word at this+168; returns 0.
namespace n_82919150 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919150)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 v = LdW(base, ctx.r3.u32 + 168u);
  ctx.r3.u64 = 0;
  G2_ST(StW(s, base, ctx.r4.u32, v));
  return true;
}
}
// sub_82919C50: state size = 120 * (byte at +68) + 88 * (byte at +12) + 312 stored through r4; returns 0.
namespace n_82919C50 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919C50)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const u32 v = LdB(base, self + 68u) * 120u + LdB(base, self + 12u) * 88u + 312u;
  ctx.r3.u64 = 0;
  G2_ST(StW(s, base, ctx.r4.u32, v));
  return true;
}
}
// sub_8291C068: state size = 120 * (byte at +68) + 276 stored through r4; returns 0.
namespace n_8291C068 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291C068)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 v = LdB(base, ctx.r3.u32 + 68u) * 120u + 276u;
  ctx.r3.u64 = 0;
  G2_ST(StW(s, base, ctx.r4.u32, v));
  return true;
}
}
// sub_8291B868: GetByte172: *(u8*)out = the byte at this+172; returns 0.
namespace n_8291B868 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291B868)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 v = LdB(base, ctx.r3.u32 + 172u);
  ctx.r3.u64 = 0;
  G2_ST(StB(s, base, ctx.r4.u32, v));
  return true;
}
}
// sub_8291B878 / 8291B8D0: GetFloat112 / GetFloat116: the single at this+112 / +116 copied to *out (lfs then stfs: a signalling NaN is quieted); returns 0.
namespace n_8291B878 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291B878)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 w = LdW(base, ctx.r3.u32 + 112u);
  ctx.r3.u64 = 0;
  G2_ST(StW(s, base, ctx.r4.u32, QuietBits(w)));
  return true;
}
}
namespace n_8291B8D0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291B8D0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 w = LdW(base, ctx.r3.u32 + 116u);
  ctx.r3.u64 = 0;
  G2_ST(StW(s, base, ctx.r4.u32, QuietBits(w)));
  return true;
}
}
// sub_8291B8E0: *out = (halfword at this+108) * (word at this+120) (a 32-bit product); returns 0.
namespace n_8291B8E0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291B8E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const u32 v = LdH(base, self + 108u) * LdW(base, self + 120u);
  ctx.r3.u64 = 0;
  G2_ST(StW(s, base, ctx.r4.u32, v));
  return true;
}
}
// sub_8291B950: *out = this - 4 (the interface pointer to its object); r3 is not touched.
namespace n_8291B950 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291B950)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G2_ST(StW(s, base, ctx.r4.u32, u32(ctx.r3.u64 - 4u)));
  return true;
}
}

// sub_82918BD0: Seek(r3 = table base, r4 = its size, r5 = block index (2 KB blocks), r6 = a position, r7 = an out word or null): walks the XMA-style seek table from the block at base + (index << 11):
// each header word gives (bits 26..31) a count added to a running total t, (low byte + 1) 2 KB blocks to skip, and (bits 11..25) an offset; while the position (r6 >> 9) is not reached and the end (r4) not passed
// *r7 = 1 is stored per block; passing the end returns 0; else the bit-packed delta list of the block is summed (32 + the 15-bit field, stepping by 3-bit shifts of the following words, *r7 = 0 per step) and
// base-position r5 (the walked blocks' (size << 3)) is added: returns that sum. Only r3 is set.
namespace n_82918BD0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82918BD0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r3 = ctx.r3.u64;
  const u32 out = ctx.r7.u32;
  u64 r9 = u64(u32(ctx.r5.u32 << 11)) + r3;
  const u64 r4 = r3 + ctx.r4.u64;
  u64 r5 = u32(ctx.r5.u32 << 14);
  const u64 r6 = ctx.r6.u32 >> 9;
  u64 r11 = 0;
  u64 r10 = 0, r8 = 0;
  for (;;) {
    if (!(u32(r9) < u32(r4))) { ctx.r3.u64 = 0; return true; }
    if (out != 0u) G2_ST(StW(s, base, out, 1));
    r10 = LdW(base, u32(r9));
    r8 = u64(u32(r10) >> 26) + r11;
    if (u32(r6) < u32(r8)) break;
    r10 = r10 & 0xFFu;
    r11 = r8;
    r10 = r10 + 1u;
    r10 = u32(u32(r10) << 11);
    r8 = u32(u32(r10) << 3);
    r9 = r10 + r9;
    r5 = r8 + r5;
    if (!(u32(r11) <= u32(r6))) { ctx.r3.u64 = 0; return true; }
  }
  r10 = (u32(r10) >> 11) & 0x7FFFu;
  r10 = r10 + 32u;
  if (u32(r6) != u32(r11)) {
    r11 = r6 - r11;
    do {
      if (out != 0u) G2_ST(StW(s, base, out, 0));
      const u32 w = LdW(base, (u32(r10) >> 3) + u32(r9));
      const u32 sh = u32(r10) & 7u;
      r11 = r11 - 1u;
      r10 = u64(w << sh >> 17) + r10;
    } while (u32(r11) != 0u);
  }
  ctx.r3.u64 = r10 + r5;
  return true;
}
}
// sub_82918CA0: SeekBlock(r3 = table base, r4 = its size, r5 = block index): walks the 2 KB-block chain from the block at base + (index << 11) ((low byte + 1) blocks each) while it stays inside the table and keeps
// the last two blocks' offsets; takes the later one unless the header's top 6 bits are zero (then the earlier); sums 32 + the 15-bit field of its header with the packed deltas (count - 1 steps of the same 3-bit
// shifted-word scheme) and adds the block's (index << 14) offset: returns that sum in r3.
namespace n_82918CA0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82918CA0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r3 = ctx.r3.u64;
  u64 r6 = r3 + ctx.r4.u64;
  u64 r10 = u64(u32(ctx.r5.u32 << 11)) + r3;
  u64 r8 = u32(ctx.r5.u32 << 14);
  u64 r5 = r10, r4 = r8;
  u64 r7 = LdW(base, u32(r10));
  u64 r11 = (r7 & 0xFFu) + 1u;
  u64 r9 = u32(u32(r11) << 11);
  r11 = r9 + r10;
  if (u32(r11) < u32(r6)) {
    do {
      r9 = u32(u32(r9) << 3);
      r7 = LdW(base, u32(r11));
      r4 = r8;
      r8 = r9 + r8;
      r9 = (r7 & 0xFFu) + 1u;
      r5 = r10;
      r10 = r11;
      r9 = u32(u32(r9) << 11);
      r11 = r11 + r9;
    } while (u32(r11) < u32(r6));
  }
  if ((u32(r7) & 0xFC000000u) == 0u) { r10 = r5; r8 = r4; }
  r11 = LdW(base, u32(r10));
  r9 = u32(r11) >> 26;
  r11 = (u32(r11) >> 11) & 0x7FFFu;
  r11 = r11 + 32u;
  if (u32(r9) > 1u) {
    r9 = r9 - 1u;
    do {
      const u32 w = LdW(base, (u32(r11) >> 3) + u32(r10));
      const u32 sh = u32(r11) & 7u;
      r9 = r9 - 1u;
      r11 = u64(w << sh >> 17) + r11;
    } while (u32(r9) != 0u);
  }
  ctx.r3.u64 = r11 + r8;
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// Natives that make calls (small): constructors, destructors, glue. C = the tree's Calls struct (C::sub_X, C::__imp__sub_X,
// C::__imp__<kernel import>), spelled as the original's statements spell them.
// ---------------------------------------------------------------------------------------------------------------------

// sub_82917EF8: constructor body: vtable = 0x82246350; the part at this+4 is constructed by sub_82920158 (this+4); returns this
// (a dead definition: the callee's r3 stays when the build does not write it).
namespace n_82917EF8 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82917EF8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  ctx.r3.s64 = i64(self) + 4;
  G2_ST(StW(s, base, u32(self), 0x82246350u));
  G2_CALL(C::sub_82920158(ctx, base, s));
  REX_DEAD_DEF(r3, ctx.r3.u64 = self);
  G2_LEAVE();
  return true;
}
}
// sub_82917F38: destructor body: vtable = 0x82246350, then a tail call of sub_82920060 (this + 4).
namespace n_82917F38 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82917F38)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  ctx.r3.s64 = i64(self) + 4;
  G2_ST(StW(s, base, u32(self), 0x82246350u));
  C::__imp__sub_82920060(ctx, base, s);
  return true;
}
}
// sub_82918060: deleting destructor of the same object (this, r4 = the delete flag): vtable = 0x82246350, sub_82920060 (this + 4), and
// when the flag's bit 0 is set the object is freed with sub_82915B00(heap 0x82CAD22C, this, tag 0x61820000); returns this.
namespace n_82918060 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82918060)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, flag = ctx.r4.u64;
  G2_ENTER(112);
  ctx.r3.s64 = i64(self) + 4;
  G2_ST(StW(s, base, u32(self), 0x82246350u));
  G2_CALL(C::__imp__sub_82920060(ctx, base, s));
  if ((u32(flag) & 1u) != 0) {
    REX_DEAD_DEF(r3, ctx.r3.s64 = -2100625408 + -11732);
    ctx.r5.s64 = 1635909632;
    ctx.r4.u64 = self;
    G2_CALL(C::__imp__sub_82915B00(ctx, base, s));
  }
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}
// sub_8291B960: constructor: vtables 0x82246540 / 0x82246518 / 0x822464B8 at this +0 / +4 / +16, then sub_829134D8 (this + 4); returns this.
namespace n_8291B960 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291B960)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  ctx.r3.s64 = i64(self) + 4;
  G2_ST(StW(s, base, u32(self), 0x82246540u));
  G2_ST(StW(s, base, u32(self) + 4u, 0x82246518u));
  G2_ST(StW(s, base, u32(self) + 16u, 0x822464B8u));
  G2_CALL(C::__imp__sub_829134D8(ctx, base, s));
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}
// sub_8291B900: SetField16(this, value): the interface at this+16 gets vtable[22](that, &local) (a query for an object pointer written to the
// frame at r1+80); when it succeeds (r3 >= 0) the value goes to *(object + 16). The call's result is left in r3.
namespace n_8291B900 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291B900)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, value = ctx.r4.u64;
  G2_ENTER(112);
  ctx.r3.s64 = i64(self) + 16;
  ctx.r4.s64 = i64(sp1) + 80;
  const u32 vt = LdW(base, ctx.r3.u32);
  const u32 fn = LdW(base, vt + 88u);
  G2_VCALL(fn);
  if (ctx.r3.s32 >= 0) {
    const u32 obj = LdW(base, sp1 + 80u);
    G2_ST(StW(s, base, obj + 16u, u32(value)));
  }
  G2_LEAVE();
  return true;
}
}
// sub_8291B888: GetValue(this, out): *out = f(single at this+116) * 1.442695 (0x3FB8AA3B), f = the C runtime function sub_828DB7C8 of one float; returns 0.
namespace n_8291B888 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291B888)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 out = ctx.r4.u64;
  G2_ENTER(96);
  ctx.fpscr.disableFlushMode();
  ctx.f1.f64 = double(REX_LOAD_D_F32(ctx.r3.u32, 116));
  G2_CALL(C::sub_828DB7C8(ctx, base, s));
  PPCRegister f0{}, temp{};
  ctx.fpscr.disableFlushMode();
  ctx.f13.f64 = double(float(ctx.f1.f64));
  ctx.r3.s64 = 0;
  temp.u32 = REX_RO_U32(0x82245510, 0x3FB8AA3B);
  f0.f64 = double(temp.f32);
  f0.f64 = REX_FMULS(ctx.f13.f64, f0.f64);
  G2_STORE_D_F32BEC(u32(out), 0, f0.f64);
  G2_LEAVE();
  return true;
}
}
// sub_8291B9B8: after sub_82918430 (this + 16) succeeds (r3 >= 0): the halfword at this+110 = 1 and the halfword at this+108 =
// table[byte at this+196] * (byte at this+197), the table being the words at 0x822465B8. r3 is the callee's.
namespace n_8291B9B8 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291B9B8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  ctx.r3.s64 = i64(self) + 16;
  G2_CALL(C::sub_82918430(ctx, base, s));
  if (ctx.r3.s32 >= 0) {
    const u32 o = u32(self);
    const u32 k = LdB(base, o + 196u), n = LdB(base, o + 197u);
    const u32 t = LdW(base, (k << 2) + 0x822465B8u);
    G2_ST(StH(s, base, o + 110u, 1));
    G2_ST(StH(s, base, o + 108u, t * n));
  }
  G2_LEAVE();
  return true;
}
}
// sub_8291CB50: under the critical section 0x82A7FF10: when the word at 0x82CAD230 is set, ExRegisterTitleTerminateNotification(0x82CAD230, 0)
// (unregisters the title-terminate notification) and the word is cleared.
namespace n_8291CB50 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291CB50)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G2_ENTER(112);
  ctx.r3.s64 = -2102919168 + -240;
  G2_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s));
  const u32 w = 0x82CAD230u;
  if (LdW(base, w) != 0) {
    ctx.r4.s64 = 0;
    ctx.r3.s64 = -2100625408 + -11728;
    G2_CALL(C::__imp__ExRegisterTitleTerminateNotification(ctx, base, s));
    G2_ST(StW(s, base, w, 0));
  }
  ctx.r3.s64 = -2102919168 + -240;
  G2_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  G2_LEAVE();
  return true;
}
}
// sub_8291CF08: when r3 is the notification word 0x82CAD230: sub_8291CB50 (), then KeSetEvent(0x82CAD240, 1, 0).
namespace n_8291CF08 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291CF08)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G2_ENTER(96);
  if (ctx.r3.u32 == 0x82CAD230u) {
    G2_CALL(C::__imp__sub_8291CB50(ctx, base, s));
    ctx.r5.s64 = 0;
    ctx.r3.s64 = -2100625408 + -11712;
    ctx.r4.s64 = 1;
    G2_CALL(C::__imp__KeSetEvent(ctx, base, s));
  }
  G2_LEAVE();
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// Small bodies under XAudio's recursive spin lock (02_helpers.inc): enter, the body's stores, leave, r3 = 0.
// ---------------------------------------------------------------------------------------------------------------------

// sub_8291BA18: SetFloat(this, f1) under the lock: the single f1 is stored at this+112 and this+224; returns 0.
namespace n_8291BA18 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BA18)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const double f31 = ctx.f1.f64;
  G2_ENTER(128);
  G2_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  G2_STORE_D_F32ANYC(u32(self), 112, f31);
  G2_STORE_D_F32ANYC(u32(self), 224, f31);
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}
// sub_8291BBF0: SetValue(this, f1) under the lock: the single f1 stored at this+116 (flush mode off); bytes 52 / 56 copied to this+196 / +197;
// bit 0 of the word at this+264 set; the word at this+200 = trunc(float(word at this+60) * f1) (fctidz, low 32 bits); returns 0.
namespace n_8291BBF0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BBF0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const double f31 = ctx.f1.f64;
  G2_ENTER(144);
  G2_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  const u32 o = u32(self);
  const u64 w60 = LdW(base, o + 60u);
  ctx.fpscr.disableFlushMode();
  G2_STORE_D_F32BEC(o, 116, f31);
  const u32 b52 = LdB(base, o + 52u), b56 = LdB(base, o + 56u), w264 = LdW(base, o + 264u);
  G2_ST(StB(s, base, o + 196u, b52));
  G2_ST(StB(s, base, o + 197u, b56));
  G2_ST(StW(s, base, o + 264u, w264 | 1u));
  PPCRegister f0{};
  f0.u64 = w60;
  f0.f64 = double(f0.s64);
  f0.f64 = double(float(f0.f64));
  f0.f64 = REX_FMULS_L(f0.f64, f31);
  f0.s64 = rex::ppc::fctidz(f0.f64);
  G2_ST(StW(s, base, o + 200u, f0.u32));
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}
// sub_8291BD78: SetSamples(this, &count) under the lock: the word at this+272 = 1; the word at this+120 = *count / (halfword at this+108). A zero
// divisor traps in the original (twllei): declined before anything is done. Returns 0.
namespace n_8291BD78 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BD78)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  const u32 div = LdH(base, o + 108u);
  if (div == 0u || (o + 108u + 2u > kLock - 1u && o + 108u < kLock + 16u)) [[unlikely]] return false;
  const u64 cnt = ctx.r4.u64;
  G2_ENTER(128);
  G2_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  const u32 n = LdW(base, u32(cnt));
  G2_ST(StW(s, base, o + 272u, 1));
  G2_ST(StW(s, base, o + 120u, n / div));
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}
// sub_8291CFE8: under the lock the words at this+36 and this+40 are swapped. r3 is not set (left as the lock code leaves it).
namespace n_8291CFE8 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291CFE8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  G2_ENTER(128);
  G2_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  const u32 a = LdW(base, o + 36u), b = LdW(base, o + 40u);
  G2_ST(StW(s, base, o + 40u, a));
  G2_ST(StW(s, base, o + 36u, b));
  G2_LEAVE_LOCK();
  G2_LEAVE();
  return true;
}
}
// sub_82919250: SetFloat(this, f1) under the lock: the single f1 at this+112, then for each of the (byte at this+56) voices of the array at this+200 (88-byte
// entries) the single at entry+40 = the word now at this+112 (re-read each time, quieted as lfs / stfs do); returns 0.
namespace n_82919250 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919250)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const double f31 = ctx.f1.f64;
  G2_ENTER(128);
  G2_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  const u32 o = u32(self);
  G2_STORE_D_F32ANYC(o, 112, f31);
  if (LdB(base, o + 56u) != 0u) {
    u32 i = 0;
    do {
      const u64 ent = u64(i) * 88u + LdW(base, o + 200u);
      const u32 w = LdW(base, o + 112u);
      G2_ST(StW(s, base, u32(ent) + 40u, QuietBits(w)));
      i = (i + 1u) & 0xFFu;
    } while (i < LdB(base, o + 56u));
  }
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}

// The per-voice loop of SetValue (sub_82919348 / 829194A8): for each of the (byte at this+56) voices i (byte index, wrapping) of the array at this+200
// (88-byte entries E): byte E+12 = 1; byte E+13 = the byte at this+8*(i+8); word E+80 |= 1; the word E+16 = trunc(float(word at this+8*i+60) * the
// single at this+116, which is read again every pass).
template <class S>
[[gnu::always_inline]] inline bool VoiceGainLoop(PPCContext& __restrict ctx, u8* base, S& s, u32 self) {
  if (LdB(base, self + 56u) == 0u) return true;
  u32 i = 0;
  do {
    const u32 w200 = LdW(base, self + 200u);
    REX_FLUSH_KNOWN_OFF();
    PPCRegister f0{}, f13{};
    f0.f64 = double(REX_LOAD_D_F32(self, 116));
    const u32 w60 = LdW(base, (i << 3) + self + 60u);
    const u32 ent = u32(u64(i) * 88u + w200);
    const u32 next = (i + 1u) & 0xFFu;
    const u32 bt = LdB(base, ((i + 8u) << 3) + self);
    if (!StB(s, base, ent + 12u, 1)) return false;
    const u32 w80 = LdW(base, ent + 80u);
    if (!StB(s, base, ent + 13u, bt)) return false;
    if (!StW(s, base, ent + 80u, w80 | 1u)) return false;
    f13.u64 = w60;
    f13.f64 = double(f13.s64);
    f13.f64 = double(float(f13.f64));
    f0.f64 = REX_FMULS(f13.f64, f0.f64);
    f0.s64 = rex::ppc::fctidz(f0.f64);
    if (!StW(s, base, ent + 16u, f0.u32)) return false;
    i = next;
  } while (i < LdB(base, self + 56u));
  return true;
}
// sub_82919348: SetValue(this, f1) under the lock: the single at this+116 = float(sub_828D92F0 (2.0, f1)) (the C runtime's pow: f1 = 2.0, f2 = the argument; flush mode
// off), then the voice loop above; returns 0.
namespace n_82919348 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919348)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const double f31 = ctx.f1.f64;
  G2_ENTER(144);
  G2_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  ctx.f2.f64 = f31;
  ctx.f1.u64 = REX_RO_U64(0x820012B0, 0x4000000000000000ull);
  G2_CALL(C::sub_828D92F0(ctx, base, s));
  const u32 o = u32(self);
  PPCRegister f0{};
  ctx.fpscr.disableFlushMode();
  f0.f64 = double(float(ctx.f1.f64));
  G2_STORE_D_F32BEC(o, 116, f0.f64);
  if (!VoiceGainLoop(ctx, base, s, o)) [[unlikely]] return true;
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}
// sub_829194A8: SetValue(this, f1) under the lock: the single f1 at this+116 (flush mode off), then the voice loop above; returns 0.
namespace n_829194A8 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_829194A8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const double f31 = ctx.f1.f64;
  G2_ENTER(144);
  G2_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  const u32 o = u32(self);
  ctx.fpscr.disableFlushMode();
  G2_STORE_D_F32BEC(o, 116, f31);
  if (!VoiceGainLoop(ctx, base, s, o)) [[unlikely]] return true;
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// Natives that make calls (medium): initialisers, state-machine entry points, virtual-call loops.
// ---------------------------------------------------------------------------------------------------------------------

// sub_82917F50: constructor body (this, r4 = a 56-byte descriptor, r5, r7): 56 bytes copied from r4 to this+36 (memcpy sub_828D7DB0), the
// singles at this+96 / +100 = the constant 1.0 (word at 0x82258A24), byte this+156 = 32, halfwords this+92 / +94 = 1, word this+152 = 0;
// then sub_82920098 (this + 4, r5, r7). Its result is the function's.
namespace n_82917F50 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82917F50)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a5 = ctx.r5.u64, a7 = ctx.r7.u64;
  G2_ENTER(112);
  ctx.r3.s64 = i64(self) + 36;
  ctx.r5.s64 = 56;
  G2_MEMCPY_CONST(56, C::sub_828D7DB0(ctx, base, s));
  const u32 one = QuietBits(REX_RO_CFG_U32(0x82258A24, 0x3F800000u, LdW(base, 0x82258A24u)));
  const u32 o = u32(self);
  ctx.r5.u64 = a7;
  ctx.r4.u64 = a5;
  ctx.r3.s64 = i64(self) + 4;
  G2_ST(StW(s, base, o + 96u, one));
  G2_ST(StW(s, base, o + 100u, one));
  G2_ST(StB(s, base, o + 156u, 32));
  G2_ST(StH(s, base, o + 92u, 1));
  G2_ST(StH(s, base, o + 94u, 1));
  G2_ST(StW(s, base, o + 152u, 0));
  G2_CALL(C::sub_82920098(ctx, base, s));
  G2_LEAVE();
  return true;
}
}
// sub_82917FB8: Reset(this): when bit 0 of the byte at this+156 is set returns 0x8000FFFF; else vtable[23](this, 0, 0x80004004) is called until
// it returns zero (32-bit), then vtable[21](this, 24, 0); the word at this+152 = 0; returns 0.
namespace n_82917FB8 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82917FB8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  if ((LdB(base, u32(self) + 156u) & 1u) != 0) { ctx.r3.u64 = 0xFFFFFFFF8000FFFFull; G2_LEAVE(); return true; }
  do {
    const u32 vt = LdW(base, u32(self));
    ctx.r5.u64 = 0xFFFFFFFF80004004ull;
    ctx.r4.s64 = 0;
    ctx.r3.u64 = self;
    const u32 fn = LdW(base, vt + 92u);
    G2_VCALL(fn);
  } while (ctx.r3.u32 != 0u);
  {
    const u32 vt = LdW(base, u32(self));
    ctx.r5.s64 = 0;
    ctx.r4.s64 = 24;
    ctx.r3.u64 = self;
    const u32 fn = LdW(base, vt + 84u);
    G2_VCALL(fn);
  }
  ctx.r3.s64 = 0;
  G2_ST(StW(s, base, u32(self) + 152u, 0));
  G2_LEAVE();
  return true;
}
}
// sub_82918430: SetDescriptor(this, r4 = a 56-byte descriptor, r5 = a byte): fails with 0x8000FFFF when bit 0 of the byte at this+156 is set or the list
// node at this+4 is not empty (next != itself and next - word at node+8 != 0); else the 56 bytes are copied to this+36, byte this+157 = r5, and
// vtable[20](this, 1.0f) is called; its result is the function's.
namespace n_82918430 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82918430)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a5 = ctx.r5.u64;
  G2_ENTER(112);
  const u32 o = u32(self);
  bool ok = (LdB(base, o + 156u) & 1u) == 0;
  if (ok) {
    const u32 node = o + 4u;
    const u32 next = LdW(base, node);
    if (node != next) ok = (next - LdW(base, node + 8u)) == 0u;
  }
  if (!ok) { ctx.r3.u64 = 0xFFFFFFFF8000FFFFull; G2_LEAVE(); return true; }
  ctx.r3.s64 = i64(self) + 36;
  ctx.r5.s64 = 56;
  G2_MEMCPY_CONST(56, C::sub_828D7DB0(ctx, base, s));
  const u32 vt = LdW(base, o);
  ctx.r3.u64 = self;
  G2_ST(StB(s, base, o + 157u, u32(a5)));
  PPCRegister temp{};
  temp.u32 = REX_RO_U32(0x82258A24, 0x3F800000);
  ctx.f1.f64 = rex::ppc::SingleToDoubleAnyMode(temp.u32);
  const u32 fn = LdW(base, vt + 80u);
  G2_VCALL(fn);
  G2_LEAVE();
  return true;
}
}
// sub_82918D60: destructor body of the voice object: vtables 0x82246438 / 0x82246410 / 0x822463B0 at this +0 / +4 / +16; when the word at this+184
// is set it is released by sub_829145B0 (that word) and cleared; then sub_829134D8 (this + 4). Its result is the function's.
namespace n_82918D60 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82918D60)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  G2_ENTER(112);
  ctx.r3.u64 = LdW(base, o + 184u);
  const bool has = ctx.r3.u32 != 0u;
  G2_ST(StW(s, base, o, u32(-2111569920 + 25656)));
  G2_ST(StW(s, base, o + 4u, u32(-2111569920 + 25616)));
  G2_ST(StW(s, base, o + 16u, u32(-2111569920 + 25520)));
  if (has) {
    G2_CALL(C::__imp__sub_829145B0(ctx, base, s));
    G2_ST(StW(s, base, o + 184u, 0));
  }
  ctx.r3.s64 = i64(o) + 4;
  G2_CALL(C::__imp__sub_829134D8(ctx, base, s));
  G2_LEAVE();
  return true;
}
}
// sub_82918DD8: Start(this, r4 = a parameter block, r5 = a byte): when the state byte at this+292 is 2 returns E_NOTIMPL; else the state is 1 and, when the
// block's word at +8 is above 255 and not -1, the 88-byte block is copied to the frame (r1+80) with its +8 word set to -1 and used instead;
// then sub_829184D0 (this + 16, block, (byte) | 48). Its result is the function's.
namespace n_82918DD8 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82918DD8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a5 = ctx.r5.u64;
  G2_ENTER(192);
  const u32 o = u32(self);
  if (LdB(base, o + 292u) == 2u) { ctx.r3.u64 = kENotImpl; G2_LEAVE(); return true; }
  G2_ST(StB(s, base, o + 292u, 1));
  const u32 w = LdW(base, ctx.r4.u32 + 8u);
  if (w > 255u && s32(w) != -1) {
    ctx.r3.s64 = i64(sp1) + 80;
    ctx.r5.s64 = 88;
    G2_MEMCPY_CONST(88, C::sub_828D7DB0(ctx, base, s));
    ctx.r4.s64 = i64(sp1) + 80;
    G2_ST(StWs(s, base, sp1 + 88u, 0xFFFFFFFFu));
  }
  ctx.r3.s64 = i64(self) + 16;
  ctx.r5.u64 = (a5 & 0xFFu) | 48u;
  G2_CALL(C::sub_829184D0(ctx, base, s));
  G2_LEAVE();
  return true;
}
}
// sub_82918E68: Stop(this, r4 = a parameter block, r5 = a byte): when the state byte at this+292 is 1 returns E_NOTIMPL; else the state is 2 and, when the
// block's word at +8 is above 255 and not -1, its first 32 bytes are copied to the frame (r1+80) with the word at +8 set to -1 and used instead;
// a non-zero word at block+8 (-1 stays -1) goes to this+272 and the word at block+16 to this+268; then sub_82918798 (this + 16, block, (byte) | 16).
namespace n_82918E68 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82918E68)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a5 = ctx.r5.u64;
  G2_ENTER(128);
  const u32 o = u32(self);
  if (LdB(base, o + 292u) == 1u) { ctx.r3.u64 = kENotImpl; G2_LEAVE(); return true; }
  G2_ST(StB(s, base, o + 292u, 2));
  u32 blk = ctx.r4.u32;
  const u32 w = LdW(base, blk + 8u);
  if (w > 255u && s32(w) != -1) {
    for (u32 i = 0; i < 8u; ++i) { const u32 v = LdW(base, blk + 4u * i); G2_ST(StWs(s, base, sp1 + 80u + 4u * i, v)); }
    G2_ST(StWs(s, base, sp1 + 88u, 0xFFFFFFFFu));
    blk = sp1 + 80u;
    ctx.r4.s64 = i64(sp1) + 80;
  }
  u32 w2 = LdW(base, blk + 8u);
  if (w2 != 0u) {
    if (s32(w2) == -1) w2 = 0xFFFFFFFFu;
    G2_ST(StW(s, base, o + 272u, w2));
    const u32 v = LdW(base, blk + 16u);
    G2_ST(StW(s, base, o + 268u, v));
  }
  ctx.r3.s64 = i64(self) + 16;
  ctx.r5.u64 = (a5 & 0xFFu) | 16u;
  G2_CALL(C::sub_82918798(ctx, base, s));
  G2_LEAVE();
  return true;
}
}
// sub_82918F28: SetStatus(this, r4, r5): for each of the byte-count (at this+40) objects of the list at this+168: sub_82914D68 (list, i) non-zero sets the
// status r5 = 0x80040002; sub_82914D30 (list, i); bit 19 of the word at (list)+4 set: status 0x80040003 and that bit cleared. Then
// sub_82913AC8 (this, r4, status) (its result is the function's).
namespace n_82918F28 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82918F28)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64;
  u64 status = ctx.r5.u64;
  G2_ENTER(128);
  const u32 o = u32(self);
  if (LdB(base, o + 40u) != 0u) {
    u32 i = 0;
    do {
      ctx.r4.u64 = i;
      ctx.r3.u64 = LdW(base, o + 168u);
      G2_CALL(C::__imp__sub_82914D68(ctx, base, s));
      if (ctx.r3.u32 != 0u) status = 0xFFFFFFFF80040002ull;
      ctx.r4.u64 = i;
      ctx.r3.u64 = LdW(base, o + 168u);
      G2_CALL(C::__imp__sub_82914D30(ctx, base, s));
      const u32 list = LdW(base, o + 168u);
      if ((LdW(base, list + 4u) & 0x80000u) != 0u) {
        const u32 list2 = LdW(base, o + 168u);
        status = 0xFFFFFFFF80040003ull;
        const u32 v = LdW(base, list2 + 4u);
        G2_ST(StW(s, base, list2 + 4u, v & ~0x80000u));
      }
      i = (i + 1u) & 0xFFu;
    } while (i < LdB(base, o + 40u));
  }
  ctx.r5.u64 = status;
  ctx.r4.u64 = a4;
  ctx.r3.u64 = self;
  G2_CALL(C::__imp__sub_82913AC8(ctx, base, s));
  G2_LEAVE();
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// Interface forwarding: accessors that ask the inner object (the interface at this+16) through its vtable for an object pointer
// written to the frame, then read or write one of its fields. Indirect calls (bctrl) are made with G2_VCALL at the original's point,
// the target read at that moment.
// ---------------------------------------------------------------------------------------------------------------------

// The common head: r3 = this + 16, r4 = r1 + 80 (the out slot), vtable[22] of the inner object called. false: nothing more to do.
#define G2_QUERY_INNER() \
  ctx.r3.s64 = ctx.r3.s64 + 16; \
  ctx.r4.s64 = i64(sp1) + 80; \
  { const u32 vt_ = LdW(base, ctx.r3.u32); const u32 fn_ = LdW(base, vt_ + 88u); G2_VCALL(fn_); }

// sub_82919028: GetField16(this, out): *out = the word at +16 of the object the inner interface hands out.
namespace n_82919028 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919028)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 out = ctx.r4.u64;
  G2_ENTER(112);
  G2_QUERY_INNER();
  if (ctx.r3.s32 >= 0) {
    const u32 obj = LdW(base, sp1 + 80u);
    const u32 v = LdW(base, obj + 16u);
    G2_ST(StW(s, base, u32(out), v));
  }
  G2_LEAVE();
  return true;
}
}
// sub_829190F8: the same for the word at +36.
namespace n_829190F8 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_829190F8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 out = ctx.r4.u64;
  G2_ENTER(112);
  G2_QUERY_INNER();
  if (ctx.r3.s32 >= 0) {
    const u32 obj = LdW(base, sp1 + 80u);
    const u32 v = LdW(base, obj + 36u);
    G2_ST(StW(s, base, u32(out), v));
  }
  G2_LEAVE();
  return true;
}
}
// sub_82919080: SetField16(this, value): when the byte at this+198 differs from value, the word at this+288 = 1 and the byte = min(value, 255);
// then the inner interface is asked as above and the value (32 bits) is stored at +16 of its object.
namespace n_82919080 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919080)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, value = ctx.r4.u64;
  G2_ENTER(112);
  const u32 o = u32(self);
  if (LdB(base, o + 198u) != u32(value)) {
    G2_ST(StW(s, base, o + 288u, 1));
    u32 b = 255;
    if (u32(value) <= 255u) b = u32(value) & 0xFFu;
    G2_ST(StB(s, base, o + 198u, b));
  }
  G2_QUERY_INNER();
  if (ctx.r3.s32 >= 0) {
    const u32 obj = LdW(base, sp1 + 80u);
    G2_ST(StW(s, base, obj + 16u, u32(value)));
  }
  G2_LEAVE();
  return true;
}
}
// sub_82919160: GetInfo(this, r4 = a 56-byte buffer or null, r5 = a byte pointer or null): the 56 bytes at this+52 are copied to r4 (memcpy sub_828D7DB0),
// the byte at this+173 to *r5; returns 0.
namespace n_82919160 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919160)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, dst = ctx.r4.u64, outb = ctx.r5.u64;
  G2_ENTER(112);
  const u32 in = u32(self) + 16u;
  if (u32(dst) != 0u) {
    ctx.r4.s64 = i64(self) + 16 + 36;
    ctx.r5.s64 = 56;
    ctx.r3.u64 = dst;
    G2_MEMCPY_CONST(56, C::sub_828D7DB0(ctx, base, s));
  }
  ctx.r3.s64 = 0;
  if (u32(outb) != 0u) {
    const u32 b = LdB(base, in + 157u);
    G2_ST(StB(s, base, u32(outb), b));
  }
  G2_LEAVE();
  return true;
}
}
// sub_829191D8: destructor wrapper: sub_82918D60 (this); returns this.
namespace n_829191D8 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_829191D8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  G2_CALL(C::__imp__sub_82918D60(ctx, base, s));
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}
// sub_82919208: after sub_82918430 (this + 16) succeeds (r3 >= 0): the halfwords at this+108 and this+110 = 1. r3 is the callee's.
namespace n_82919208 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919208)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  ctx.r3.s64 = i64(self) + 16;
  G2_CALL(C::sub_82918430(ctx, base, s));
  if (ctx.r3.s32 >= 0) {
    G2_ST(StH(s, base, u32(self) + 108u, 1));
    G2_ST(StH(s, base, u32(self) + 110u, 1));
  }
  G2_LEAVE();
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// The voice-list entry points under XAudio's recursive spin lock: SubmitBuffer-like functions that take the lock, pop an element
// from the list at this+16 into the list at this+4, fill it and hand it to sub_829180D0, which gives the lock back in pieces.
// What differs from LockEnter / LockLeave (02_helpers.inc): the original keeps the lock's owner word, saved IRQL and depth in registers
// from the entry and uses them on its failure paths, so the helpers below keep them too.
// ---------------------------------------------------------------------------------------------------------------------
struct LockRegs { u64 saved; u32 owner; u32 depth; };

// Entry with the registers kept: saved = the raise's result when the lock was taken, else the byte at +12; owner = this thread's id when the
// lock was taken here, else the owner word; depth = the new depth (stored). false: the guarded run ended.
template <class C, class S>
[[gnu::always_inline]] inline bool EnterRegs(PPCContext& __restrict ctx, u8* base, S& s, LockRegs& lr) {
  G2_CALL_B(C::__imp__KeRaiseIrqlToDpcLevel(ctx, base, s));
  const u64 raised = ctx.r3.u64;
  const u32 me = ctx.r13.u32;
  u32 d = LdW(base, kLock + 4u);
  bool acquire = true;
  if (s32(d) != 0) { lr.owner = LdW(base, kLock + 8u); acquire = me != lr.owner; }
  if (acquire) {
    ctx.r3.u64 = SX(kLock);
    G2_CALL_B(C::__imp__KeAcquireSpinLockAtRaisedIrql(ctx, base, s));
    lr.owner = me; lr.saved = raised;
    if (!StW(s, base, kLock + 8u, me)) return false;
    if (!StB(s, base, kLock + 12u, u32(raised))) return false;
    d = LdW(base, kLock + 4u);
  } else {
    lr.saved = LdB(base, kLock + 12u);
  }
  lr.depth = d + 1u;
  return StW(s, base, kLock + 4u, lr.depth);
}
// One level of the original's register-driven leave (depth r, owner o, saved irql sv): when r != 0 and this thread is the owner,
// r - 1 is stored; at zero the IRQL byte and owner are cleared, the lock released and the IRQL lowered to `sv`. `reload`: the
// failure path of SubmitBuffer reloads the three registers after a release.
template <class C, class S>
[[gnu::always_inline]] inline bool LeaveRegs(PPCContext& __restrict ctx, u8* base, S& s, u32& r, u32& o, u64& sv, bool reload) {
  if (s32(r) == 0) return true;
  if (ctx.r13.u32 != o) return true;
  r = r - 1u;
  if (!StW(s, base, kLock + 4u, r)) return false;
  if (s32(r) != 0) return true;
  ctx.r3.u64 = SX(kLock);
  if (!StB(s, base, kLock + 12u, 0)) return false;
  if (!StW(s, base, kLock + 8u, 0)) return false;
  G2_CALL_B(C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s));
  ctx.r3.u64 = sv;
  G2_CALL_B(C::__imp__KfLowerIrql(ctx, base, s));
  if (reload) { sv = LdB(base, kLock + 12u); o = LdW(base, kLock + 8u); r = LdW(base, kLock + 4u); }
  return true;
}
// The list work of the two submit functions after the lock is held: the element behind the first link of the list at this+16 (link - the
// word at head+8 = the element, 0 = none) is unlinked from its list (when linked), linked at the tail of the list at this+4 and its
// counter word (this+32 incremented, 0 skipped) copied to element+112. ok = false: nothing to pop.
template <class S>
[[gnu::always_inline]] inline bool PopElement(u8* base, S& s, u32 self, u32& elem, bool& ok) {
  const u32 r11 = self + 4u, head = r11 + 12u;
  const u32 r8 = LdW(base, head);
  ok = false;
  if (head == r8) return true;
  const u32 off = LdW(base, head + 8u);
  const u32 e = r8 - off;
  if (e == 0u) return true;
  ok = true; elem = e;
  u32 n = off + e;
  const u32 nx = LdW(base, n);
  if (nx != n) {
    if (!StW(s, base, nx + 4u, LdW(base, n + 4u))) return false;
    const u32 pv = LdW(base, n + 4u);
    if (!StW(s, base, pv, LdW(base, n))) return false;
    if (!StW(s, base, n + 4u, n)) return false;
    if (!StW(s, base, n, n)) return false;
  }
  n = LdW(base, r11 + 8u) + e;
  if (!StW(s, base, n, r11)) return false;
  if (!StW(s, base, n + 4u, LdW(base, r11 + 4u))) return false;
  if (!StW(s, base, r11 + 4u, n)) return false;
  if (!StW(s, base, LdW(base, n + 4u), n)) return false;
  u32 c = LdW(base, r11 + 28u) + 1u;
  if (!StW(s, base, r11 + 28u, c)) return false;
  if (!StW(s, base, e + 112u, c)) return false;
  if (s32(c) == 0) {
    c = LdW(base, r11 + 28u) + 1u;
    if (!StW(s, base, r11 + 28u, c)) return false;
    if (!StW(s, base, e + 112u, c)) return false;
  }
  return true;
}
// The pop's pure part: would the original pop an element (list non-empty and the element offset non-zero)? Reads the same words.
[[gnu::always_inline]] inline bool WouldPop(u8* base, u32 self) {
  const u32 head = self + 16u;
  const u32 r8 = LdW(base, head);
  if (head == r8) return false;
  return (r8 - LdW(base, head + 8u)) != 0u;
}
// The submit functions divide by the halfword at this+92 (twllei traps on zero in the original): declined before anything is done when it is
// zero on a path that divides, or when a word read before the lock work lies on the lock object (the lock calls could change it).
[[gnu::always_inline]] inline bool OverlapsLock(u32 a, u32 n) { return a + n > kLock && a < kLock + 16u; }
// A blocked failure path: both lock levels, then E_OUTOFMEMORY.
template <class C, class S>
[[gnu::always_inline]] inline bool SubmitFail(PPCContext& __restrict ctx, u8* base, S& s, LockRegs& lr) {
  u32 r = lr.depth, o = lr.owner; u64 sv = lr.saved;
  if (!LeaveRegs<C>(ctx, base, s, r, o, sv, true) || s.Stopped()) return false;
  if (!LeaveRegs<C>(ctx, base, s, r, o, sv, false) || s.Stopped()) return false;
  ctx.r3.u64 = kEOutOfMemory;
  return true;
}
// One level of leave with the depth in a register that is reloaded after a release (sub_829180D0's pieces: `d` is the register).
template <class C, class S>
[[gnu::always_inline]] inline bool LeaveDepth(PPCContext& __restrict ctx, u8* base, S& s, u32& d) {
  if (s32(d) == 0) return true;
  if (ctx.r13.u32 != LdW(base, kLock + 8u)) return true;
  const u32 d1 = d - 1u;
  if (!StW(s, base, kLock + 4u, d1)) return false;
  if (s32(d1) != 0) { d = d1; return true; }
  const u64 saved = LdB(base, kLock + 12u);
  ctx.r3.u64 = SX(kLock);
  if (!StB(s, base, kLock + 12u, 0)) return false;
  if (!StW(s, base, kLock + 8u, 0)) return false;
  G2_CALL_B(C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s));
  ctx.r3.u64 = saved;
  G2_CALL_B(C::__imp__KfLowerIrql(ctx, base, s));
  d = LdW(base, kLock + 4u);
  return true;
}
#define G2_LEAVE_D(d) do { if (!LeaveDepth<C>(ctx, base, s, d) || s.Stopped()) [[unlikely]] return true; } while (0)

// sub_829180D0: the lock-release part of a submit: this (r3) holds the lock with some depth; r4 = the element (words +12 .. +32 are positions), r5 = flags.
// Without bit 4 of the flags, and for each pair of positions that has reached its limit (compared with the unsigned word at +12 / +20 / +24), one level of
// the lock is given back (the depth register is re-read after a release); then vtable[21](this, 24, bit0 ? 8 : 0), and when the list at this+16 is empty
// (or its last link equals the word at head+8) vtable[21](this, 32, 0). Returns 0.
namespace n_829180D0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_829180D0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 a29 = ctx.r4.u32;
  const u32 flags = ctx.r5.u32 & 0xFFu;
  G2_ENTER(128);
  u32 d;
  if ((flags & 0x10u) == 0) {
    if (LdW(base, a29 + 32u) == 0u) G2_ST(StW(s, base, a29 + 32u, LdW(base, a29 + 12u)));
    if (LdW(base, a29 + 16u) == 0u) {
      d = LdW(base, kLock + 4u);
    } else {
      const u32 x = LdW(base, a29 + 20u), y = LdW(base, a29 + 12u);
      d = LdW(base, kLock + 4u);
      if (!(x < y)) G2_LEAVE_D(d);
      if (LdW(base, a29 + 24u) > LdW(base, a29 + 12u)) G2_LEAVE_D(d);
    }
    if (!(LdW(base, a29 + 28u) < LdW(base, a29 + 12u))) G2_LEAVE_D(d);
    if (LdW(base, a29 + 32u) > LdW(base, a29 + 12u)) G2_LEAVE_D(d);
  } else {
    d = LdW(base, kLock + 4u);
  }
  if (LdW(base, a29 + 16u) != 0u && (flags & 0x20u) == 0u) {
    if (!(LdW(base, a29 + 24u) > LdW(base, a29 + 20u))) G2_LEAVE_D(d);
    if (!(LdW(base, a29 + 28u) < LdW(base, a29 + 24u))) G2_LEAVE_D(d);
  }
  {
    const u32 p = LdW(base, a29 + 32u);
    if (p != 0u) {
      const u32 q = LdW(base, a29 + 16u) != 0u ? LdW(base, a29 + 20u) : LdW(base, a29 + 28u);
      if (!(p > q)) G2_LEAVE_D(d);
    }
  }
  {
    const u32 vt = LdW(base, u32(self));
    ctx.r4.s64 = 24;
    ctx.r3.u64 = self;
    ctx.r5.s64 = (flags & 1u) != 0u ? 8 : 0;
    const u32 fn = LdW(base, vt + 84u);
    G2_VCALL(fn);
  }
  {
    const u32 head = u32(self) + 16u;
    const u32 nx = LdW(base, head);
    bool call = head == nx;
    if (!call) call = (nx - LdW(base, head + 8u)) == 0u;
    if (call) {
      const u32 vt = LdW(base, u32(self));
      ctx.r5.s64 = 0;
      ctx.r4.s64 = 32;
      ctx.r3.u64 = self;
      const u32 fn = LdW(base, vt + 84u);
      G2_VCALL(fn);
    }
  }
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}
// sub_829184D0: SubmitBuffer(this, r4 = a submit description, r5 = flags): under the lock an element is popped (above); without one the lock is given back twice and
// E_OUTOFMEMORY returned. Else the element is filled from the description (words at +0 / +4 / +8: position, position / (halfword at this+92), word; with bit 5 of the
// flags the 72 bytes at description+12 are copied to element+40 and the positions at +20 / +24 are zero, else +12 / +16 give two positions / the halfword), the element's
// words +28 / +32 = 0, +36 = the description's word at +84, and sub_829180D0 (this, element, flags) runs; the lock is left (the depth re-read); returns its result.
// Declined (before anything is done) when the divisor, the halfword at this+92, is zero on a dividing path.
namespace n_829184D0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_829184D0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, desc = ctx.r4.u32;
  const u64 flags = ctx.r5.u64;
  if (WouldPop(base, self) && (LdH(base, self + 92u) == 0u)) [[unlikely]] return false;
  if (OverlapsLock(self + 16u, 4) || OverlapsLock(self + 24u, 4) || OverlapsLock(self + 92u, 2)) [[unlikely]] return false;
  G2_ENTER(144);
  LockRegs lr{};
  if (!EnterRegs<C>(ctx, base, s, lr) || s.Stopped()) [[unlikely]] return true;
  u32 elem = 0; bool ok = false;
  if (!PopElement(base, s, self, elem, ok)) [[unlikely]] return true;
  if (!ok) {
    if (!SubmitFail<C>(ctx, base, s, lr)) [[unlikely]] return true;
    G2_LEAVE();
    return true;
  }
  G2_ST(StB(s, base, elem + 117u, 0));
  G2_ST(StB(s, base, elem + 118u, 0));
  G2_ST(StB(s, base, elem + 119u, 0));
  G2_ST(StW(s, base, elem + 8u, LdW(base, desc)));
  {
    const u32 h = LdH(base, self + 92u);
    const u32 v = LdW(base, desc + 4u);
    G2_ST(StW(s, base, elem + 12u, rex::ppc::divwu(v, h)));
  }
  G2_ST(StW(s, base, elem + 16u, LdW(base, desc + 8u)));
  if ((u32(flags) & 0x20u) != 0u) {
    ctx.r3.s64 = i64(elem) + 40;
    G2_ST(StW(s, base, elem + 20u, 0));
    ctx.r4.s64 = i64(desc) + 12;
    G2_ST(StW(s, base, elem + 24u, 0));
    ctx.r5.s64 = 72;
    G2_MEMCPY_CONST(72, C::sub_828D7DB0(ctx, base, s));
  } else {
    {
      const u32 h = LdH(base, self + 92u);
      const u32 v = LdW(base, desc + 12u);
      G2_ST(StW(s, base, elem + 20u, rex::ppc::divwu(v, h)));
    }
    const u32 r11 = LdW(base, desc + 16u);
    u32 w;
    if (r11 != 0u) {
      const u32 h = LdH(base, self + 92u);
      const u32 r10 = LdW(base, elem + 20u);
      w = rex::ppc::divwu(r11, h) + r10;
    } else {
      w = LdW(base, elem + 12u);
    }
    G2_ST(StW(s, base, elem + 24u, w));
  }
  G2_ST(StW(s, base, elem + 28u, 0));
  G2_ST(StW(s, base, elem + 32u, 0));
  ctx.r5.u64 = flags;
  ctx.r4.u64 = elem;
  const u32 w84 = LdW(base, desc + 84u);
  ctx.r3.u64 = self;
  G2_ST(StW(s, base, elem + 36u, w84));
  G2_CALL(C::sub_829180D0(ctx, base, s));
  const u64 res = ctx.r3.u64;
  G2_LEAVE_LOCK();
  ctx.r3.u64 = res;
  G2_LEAVE();
  return true;
}
}
// sub_82918798: SubmitBuffer variant (this, r4 = a description of eight words, r5 = flags): the same pop and failure paths; the element gets the description's words
// at +0 (to +8), +4 / (halfword at this+92) (to +12), and +8 .. +28 (to +16 .. +36), bytes +117 .. +119 = 0; then sub_829180D0 (this, element, flags); lock left;
// returns its result. Declined like sub_829184D0.
namespace n_82918798 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82918798)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, desc = ctx.r4.u32;
  const u64 flags = ctx.r5.u64;
  if (WouldPop(base, self) && (LdH(base, self + 92u) == 0u)) [[unlikely]] return false;
  if (OverlapsLock(self + 16u, 4) || OverlapsLock(self + 24u, 4) || OverlapsLock(self + 92u, 2)) [[unlikely]] return false;
  G2_ENTER(144);
  LockRegs lr{};
  if (!EnterRegs<C>(ctx, base, s, lr) || s.Stopped()) [[unlikely]] return true;
  u32 elem = 0; bool ok = false;
  if (!PopElement(base, s, self, elem, ok)) [[unlikely]] return true;
  if (!ok) {
    if (!SubmitFail<C>(ctx, base, s, lr)) [[unlikely]] return true;
    G2_LEAVE();
    return true;
  }
  ctx.r4.u64 = elem;
  G2_ST(StB(s, base, elem + 117u, 0));
  G2_ST(StB(s, base, elem + 118u, 0));
  G2_ST(StB(s, base, elem + 119u, 0));
  G2_ST(StW(s, base, elem + 8u, LdW(base, desc)));
  {
    const u32 h = LdH(base, self + 92u);
    const u32 v = LdW(base, desc + 4u);
    G2_ST(StW(s, base, elem + 12u, rex::ppc::divwu(v, h)));
  }
  for (u32 k = 0; k < 6u; ++k) G2_ST(StW(s, base, elem + 16u + 4u * k, LdW(base, desc + 8u + 4u * k)));
  ctx.r5.u64 = flags;
  ctx.r3.u64 = self;
  G2_CALL(C::sub_829180D0(ctx, base, s));
  const u64 res = ctx.r3.u64;
  G2_LEAVE_LOCK();
  ctx.r3.u64 = res;
  G2_LEAVE();
  return true;
}
}
// sub_82918A08: ReleaseBuffer(this, r4 = an element or null): under the lock, a null element is taken from the list at this+4 (link - the word at head+8; none:
// the lock is given back and 0 returned); the element is unlinked from its list (when linked), linked at the tail of the list at this+16, the 48 bytes at
// this+104 are cleared (memset sub_828D8CA0), the byte element+116 = 0 and vtable[21](this, 32, 32) is called; the lock is left (fresh reads); returns the element.
namespace n_82918A08 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82918A08)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  u32 elem = ctx.r4.u32;
  G2_ENTER(128);
  LockRegs lr{};
  if (!EnterRegs<C>(ctx, base, s, lr) || s.Stopped()) [[unlikely]] return true;
  if (elem == 0u) {
    const u32 head = self + 4u;
    const u32 nx = LdW(base, head);
    if (head == nx) elem = 0u; else elem = nx - LdW(base, head + 8u);
    if (elem == 0u) {
      u32 r = lr.depth, o = lr.owner; u64 sv = lr.saved;
      if (!LeaveRegs<C>(ctx, base, s, r, o, sv, false) || s.Stopped()) [[unlikely]] return true;
      ctx.r3.s64 = 0;
      G2_LEAVE();
      return true;
    }
  }
  {
    const u32 r10 = self + 4u;
    u32 n = LdW(base, r10 + 8u) + elem;
    const u32 nx = LdW(base, n);
    if (nx != n) {
      G2_ST(StW(s, base, nx + 4u, LdW(base, n + 4u)));
      const u32 pv = LdW(base, n + 4u);
      G2_ST(StW(s, base, pv, LdW(base, n)));
      G2_ST(StW(s, base, n + 4u, n));
      G2_ST(StW(s, base, n, n));
    }
    const u32 t = r10 + 12u;
    ctx.r5.s64 = 48;
    ctx.r4.s64 = 0;
    ctx.r3.s64 = i64(self) + 104;
    n = LdW(base, t + 8u) + elem;
    G2_ST(StW(s, base, n, t));
    G2_ST(StW(s, base, n + 4u, LdW(base, t + 4u)));
    G2_ST(StW(s, base, t + 4u, n));
    G2_ST(StW(s, base, LdW(base, n + 4u), n));
  }
  G2_MEMSET_CONST(48, C::sub_828D8CA0(ctx, base, s));
  ctx.r5.s64 = 32;
  ctx.r4.s64 = 32;
  ctx.r3.u64 = self;
  G2_ST(StB(s, base, elem + 116u, 0));
  {
    const u32 vt = LdW(base, self);
    const u32 fn = LdW(base, vt + 84u);
    G2_VCALL(fn);
  }
  G2_LEAVE_LOCK();
  ctx.r3.u64 = elem;
  G2_LEAVE();
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// Voice-level entry points that take the lock object embedded in the voice (this + 296; same layout as the global one: +4 depth,
// +8 owner, +12 saved IRQL byte).
// ---------------------------------------------------------------------------------------------------------------------

// sub_829197E0: Stop(this): under the voice lock, when the context table word at this+184 reports its flag (sub_829146D8: bit 13 of its word at +4):
// sub_82915028 (table), sub_829150A8 (table) and sub_82914C58 (table, i) for each of the (byte at this+56) contexts; the state byte at this+292 = 0; the lock is left;
// then sub_82917FB8 (this + 16) (its result is the function's).
namespace n_829197E0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_829197E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(128);
  const u64 lk = self + 296u;
  G2_ENTER_LOCK_AT(lk, depth, raised);
  (void)depth; (void)raised;
  const u32 o = u32(self);
  const u32 cf0 = LdW(base, o + 184u);
  ctx.r3.u64 = cf0;
  G2_CALL(C::sub_829146D8(ctx, base, s));
  if (ctx.r3.s32 != 0) {
    ctx.r3.u64 = REX_CALL_FWD_U32(cf0, o, 184);
    G2_CALL(C::__imp__sub_82915028(ctx, base, s));
    ctx.r3.u64 = LdW(base, o + 184u);
    G2_CALL(C::__imp__sub_829150A8(ctx, base, s));
    if (LdB(base, o + 56u) != 0u) {
      u32 i = 0;
      do {
        ctx.r4.u64 = i;
        ctx.r3.u64 = LdW(base, o + 184u);
        G2_CALL(C::sub_82914C58(ctx, base, s));
        i = (i + 1u) & 0xFFu;
      } while (i < LdB(base, o + 56u));
    }
  }
  G2_ST(StB(s, base, o + 292u, 0));
  G2_LEAVE_LOCK_AT(lk);
  ctx.r3.s64 = i64(self) + 16;
  G2_CALL(C::sub_82917FB8(ctx, base, s));
  G2_LEAVE();
  return true;
}
}
// sub_829198E0: GetPositions(this, r4 = an out array of 8-byte entries): under the voice lock the context table (word at this+184) is asked sub_82915170 (r3 = 0 = not
// already started) and, when it was not, started (sub_82915028, sub_829150A8); for each of the (byte at this+56) contexts sub_82914E78 (table, i, &frame) fills 12 bytes at
// r1+80 and the word at +4 goes to out[i].word0, (the word at +8) << 7 to the halfword out[i].+4; a failure ends the loop; a table that was not started is finished with
// sub_829152C0 (table) (its result replaces the status). Returns the last status.
namespace n_829198E0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_829198E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, out = ctx.r4.u64;
  G2_ENTER(160);
  u64 r26 = 0;
  const u64 lk = self + 296u;
  G2_ENTER_LOCK_AT(lk, depth, raised);
  (void)depth; (void)raised;
  const u32 o = u32(self);
  ctx.r3.u64 = LdW(base, o + 184u);
  G2_CALL(C::__imp__sub_82915170(ctx, base, s));
  const u64 r28 = ctx.r3.u64;
  bool leave = false;
  if (s32(u32(r28)) == 0) {
    ctx.r3.u64 = LdW(base, o + 184u);
    G2_CALL(C::__imp__sub_82915028(ctx, base, s));
    r26 = ctx.r3.u64;
    if (s32(u32(r26)) < 0) leave = true;
    else {
      ctx.r3.u64 = LdW(base, o + 184u);
      G2_CALL(C::__imp__sub_829150A8(ctx, base, s));
    }
  }
  if (!leave) {
    if (LdB(base, o + 56u) != 0u) {
      u32 i = 0;
      do {
        ctx.r5.s64 = i64(sp1) + 80;
        ctx.r3.u64 = LdW(base, o + 184u);
        ctx.r4.u64 = i;
        G2_CALL(C::__imp__sub_82914E78(ctx, base, s));
        r26 = ctx.r3.u64;
        if (s32(u32(r26)) < 0) break;
        const u32 w88 = LdW(base, sp1 + 88u), w84 = LdW(base, sp1 + 84u);
        const u32 e = (i << 3) + u32(out);
        i = (i + 1u) & 0xFFu;
        G2_ST(StW(s, base, e, w84));
        G2_ST(StH(s, base, e + 4u, w88 << 7));
      } while (i < LdB(base, o + 56u));
    }
    if (s32(u32(r28)) == 0) {
      ctx.r3.u64 = LdW(base, o + 184u);
      G2_CALL(C::__imp__sub_829152C0(ctx, base, s));
      r26 = ctx.r3.u64;
    }
  }
  G2_LEAVE_LOCK_AT(lk);
  ctx.r3.u64 = r26;
  G2_LEAVE();
  return true;
}
}
// sub_82919A30: SetParams(this, r4 = 48 bytes): E_NOTIMPL when the state byte at this+292 is 2; else under the voice lock the 48 bytes are copied to this+120
// (memcpy sub_828D7DB0); returns 0.
namespace n_82919A30 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919A30)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, src = ctx.r4.u64;
  G2_ENTER(128);
  if (LdB(base, u32(self) + 292u) == 2u) { ctx.r3.u64 = kENotImpl; G2_LEAVE(); return true; }
  const u64 lk = self + 296u;
  G2_ENTER_LOCK_AT(lk, depth, raised);
  (void)depth; (void)raised;
  ctx.r3.s64 = i64(self) + 120;
  ctx.r5.s64 = 48;
  ctx.r4.u64 = src;
  G2_MEMCPY_CONST(48, C::sub_828D7DB0(ctx, base, s));
  G2_LEAVE_LOCK_AT(lk);
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}
// sub_82919B60: Flush(this) on the interface at this+16: under the global lock, when the list node at this+20 is not empty (link != itself and link - the word at node+8
// != 0) vtable[21](this + 16, 8, 8) is called (the lock words are then re-read); the lock is left with the depth / owner the original holds in registers; returns 0.
namespace n_82919B60 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82919B60)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(128);
  LockRegs lr{};
  if (!EnterRegs<C>(ctx, base, s, lr) || s.Stopped()) [[unlikely]] return true;
  const u32 inner = u32(self) + 16u;
  const u32 node = inner + 4u;
  const u32 nx = LdW(base, node);
  bool call = false;
  if (node != nx) call = (nx - LdW(base, node + 8u)) != 0u;
  if (call) {
    const u32 vt = LdW(base, inner);
    ctx.r5.s64 = 8;
    ctx.r4.s64 = 8;
    ctx.r3.s64 = i64(self) + 16;
    const u32 fn = LdW(base, vt + 84u);
    G2_VCALL(fn);
    lr.owner = LdW(base, kLock + 8u);
    lr.depth = LdW(base, kLock + 4u);
  }
  {
    u32 r = lr.depth, o = lr.owner; u64 sv = 0;
    if (s32(r) != 0 && ctx.r13.u32 == o) {
      r = r - 1u;
      G2_ST(StW(s, base, kLock + 4u, r));
      if (s32(r) == 0) {
        const u64 saved = LdB(base, kLock + 12u);
        ctx.r3.u64 = SX(kLock);
        G2_ST(StB(s, base, kLock + 12u, r));
        G2_ST(StW(s, base, kLock + 8u, r));
        G2_CALL(C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s));
        ctx.r3.u64 = saved;
        G2_CALL(C::__imp__KfLowerIrql(ctx, base, s));
      }
    }
    (void)sv;
  }
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// Entry points of the voice object that act on its inner interface (this + 16) under the global lock, and the factories.
// ---------------------------------------------------------------------------------------------------------------------
// Leave with the depth in a register that is read fresh for the owner (the original's pattern after a body that may call out).
#define G2_VCALL_INNER(inner, a4, a5) do { \
    const u32 vt_ = LdW(base, (inner)); \
    ctx.r5.s64 = (a5); ctx.r4.s64 = (a4); ctx.r3.u64 = (inner); \
    const u32 fn_ = LdW(base, vt_ + 84u); \
    G2_VCALL(fn_); } while (0)

// sub_8291BE48: Update(this) on the inner interface I = this+16, under the global lock: flags byte at I+156: bit 0 clear: vtable[21](I, 3, 3); else bit 2 set:
// vtable[21](I, 6, 2); (the depth word is re-read after a call); returns 0.
namespace n_8291BE48 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BE48)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(128);
  LockRegs lr{};
  if (!EnterRegs<C>(ctx, base, s, lr) || s.Stopped()) [[unlikely]] return true;
  const u32 inner = u32(i64(self) + 16);
  const u32 b = LdB(base, inner + 156u);
  u32 d = lr.depth;
  bool call = false; i64 a4 = 0, a5 = 0;
  if ((b & 1u) == 0u) { call = true; a5 = 3; a4 = 3; }
  else if ((b & 4u) != 0u) { call = true; a5 = 2; a4 = 6; }
  if (call) {
    G2_VCALL_INNER(inner, a4, a5);
    d = LdW(base, kLock + 4u);
  }
  G2_LEAVE_D(d);
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}
// sub_8291BF38: Command(this, r4) on the inner interface I = this+16 under the global lock: when I's flags byte (+156) bit 0 is set: (r4 bit 0 clear and flags & 18 clear and
// flags bit 2 clear: vtable[21](I, 4, 4) then the halfword at 0x82246348 goes to I+158) or (r4 bit 0 set or flags & 18: vtable[21](I, 87, 0)); returns 0.
namespace n_8291BF38 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BF38)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a4in = ctx.r4.u64;
  G2_ENTER(128);
  LockRegs lr{};
  if (!EnterRegs<C>(ctx, base, s, lr) || s.Stopped()) [[unlikely]] return true;
  const u32 inner = u32(i64(self) + 16);
  const u32 b = LdB(base, inner + 156u);
  u32 d = lr.depth;
  if ((b & 1u) != 0u) {
    if ((u32(a4in) & 1u) != 0u || (b & 18u) != 0u) {
      G2_VCALL_INNER(inner, 87, 0);
      d = LdW(base, kLock + 4u);
    } else if ((b & 4u) == 0u) {
      G2_VCALL_INNER(inner, 4, 4);
      G2_ST(StH(s, base, inner + 158u, REX_RO_U16(0x82246348, 0xAu)));
      d = LdW(base, kLock + 4u);
    }
  }
  G2_LEAVE_D(d);
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}
// sub_8291C090: constructor of the voice object (this, r4 = a description, r5): sub_829131E8 (this + 4); vtables 0x82246540 / 0x82246518 / 0x822464B8 at this +0 / +4 / +16;
// the 76 bytes at this+184 cleared (memset sub_828D8CA0), words this+260 / +272 = 0; sub_82912F78 (this + 4, description, r5); then the first context entry (E = this+184) is set up:
// word this+268 = byte description+69, bytes E+12 / E+13 = bytes this+52 / this+56, word E+80 = (E+80 | 1) then | 3 (stored in two steps), word E+16 = trunc(float(word at this+60) * the single at
// this+116), word E+32 = 48000, halfword this+110 = 1, halfword this+108 = table[byte E+12] * byte E+13 (table at 0x822465B8); returns this.
namespace n_8291C090 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291C090)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, desc = ctx.r4.u64, a5 = ctx.r5.u64;
  G2_ENTER(144);
  const u32 o = u32(self), E = o + 184u;
  ctx.r3.s64 = i64(self) + 4;
  G2_CALL(C::__imp__sub_829131E8(ctx, base, s));
  ctx.r5.s64 = 76;
  ctx.r4.s64 = 0;
  ctx.r3.s64 = i64(self) + 184;
  G2_ST(StW(s, base, o, u32(-2111569920 + 25920)));
  G2_ST(StW(s, base, o + 4u, u32(-2111569920 + 25880)));
  G2_ST(StW(s, base, o + 16u, u32(-2111569920 + 25784)));
  G2_MEMSET_CONST(76, C::sub_828D8CA0(ctx, base, s));
  ctx.r5.u64 = a5;
  ctx.r4.u64 = desc;
  ctx.r3.s64 = i64(self) + 4;
  G2_ST(StW(s, base, E + 76u, 0));
  G2_ST(StW(s, base, o + 272u, 0));
  G2_CALL(C::__imp__sub_82912F78(ctx, base, s));
  const u64 w60 = LdW(base, o + 60u);
  PPCRegister f0{}, f13{};
  ctx.fpscr.disableFlushMode();
  f0.f64 = double(REX_LOAD_D_F32(o, 116));
  const u32 d69 = LdB(base, u32(desc) + 69u);
  const u32 b56 = LdB(base, o + 56u), b52 = LdB(base, o + 52u);
  G2_ST(StW(s, base, o + 268u, d69));
  const u32 w80 = LdW(base, E + 80u) | 1u;
  G2_ST(StB(s, base, E + 12u, b52));
  G2_ST(StB(s, base, E + 13u, b56));
  const u32 w80b = w80 | 2u;
  G2_ST(StW(s, base, E + 80u, w80));
  f13.u64 = w60;
  f13.f64 = double(f13.s64);
  f13.f64 = double(float(f13.f64));
  f0.f64 = REX_FMULS(f13.f64, f0.f64);
  f0.s64 = rex::ppc::fctidz(f0.f64);
  G2_ST(StW(s, base, E + 16u, f0.u32));
  G2_ST(StW(s, base, E + 80u, w80b));
  G2_ST(StW(s, base, E + 32u, 48000));
  const u32 k = LdB(base, E + 12u), n = LdB(base, E + 13u);
  const u32 t = LdW(base, (k << 2) + u32(-2111569920 + 26040));
  G2_ST(StH(s, base, o + 110u, 1));
  G2_ST(StH(s, base, o + 108u, t * n));
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}
// sub_8291C8C0: factory: an object of 276 bytes from the allocator r4 (vtable[5](r4, 276)); sub_8291C090 (object, r3, allocator) constructs it; the object is stored through r5 and 0 returned;
// no memory (or a null result): E_OUTOFMEMORY.
namespace n_8291C8C0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291C8C0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, alloc = ctx.r4.u64, out = ctx.r5.u64;
  G2_ENTER(112);
  ctx.r4.s64 = 276;
  ctx.r3.u64 = alloc;
  { const u32 fn = LdW(base, LdW(base, u32(alloc)) + 20u); G2_VCALL(fn); }
  if (ctx.r3.u32 != 0u) {
    ctx.r5.u64 = alloc;
    ctx.r4.u64 = self;
    G2_CALL(C::sub_8291C090(ctx, base, s));
    const u64 obj = ctx.r3.u64;
    if (u32(obj) != 0u) {
      ctx.r3.s64 = 0;
      G2_ST(StW(s, base, u32(out), u32(obj)));
      G2_LEAVE();
      return true;
    }
  }
  ctx.r3.u64 = kEOutOfMemory;
  G2_LEAVE();
  return true;
}
}
// sub_8291B790: factory: an object of 312 bytes from the allocator r4, constructed by sub_8291ABA0 (r3, allocator); vtable[30](object) (an init) then: a failure
// releases it through the interface at +4 (vtable[3](object + 4)) and returns the status; else the object is stored through r5; E_OUTOFMEMORY when there is none.
namespace n_8291B790 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291B790)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, alloc = ctx.r4.u64, out = ctx.r5.u64;
  G2_ENTER(112);
  ctx.r4.s64 = 312;
  ctx.r3.u64 = alloc;
  { const u32 fn = LdW(base, LdW(base, u32(alloc)) + 20u); G2_VCALL(fn); }
  if (ctx.r3.u32 == 0u) { ctx.r3.u64 = kEOutOfMemory; G2_LEAVE(); return true; }
  ctx.r5.u64 = alloc;
  ctx.r4.u64 = self;
  G2_CALL(C::sub_8291ABA0(ctx, base, s));
  const u64 obj = ctx.r3.u64;
  if (u32(obj) == 0u) { ctx.r3.u64 = kEOutOfMemory; G2_LEAVE(); return true; }
  { const u32 fn = LdW(base, LdW(base, u32(obj)) + 120u); G2_VCALL(fn); }
  const u64 st = ctx.r3.u64;
  if (s32(u32(st)) >= 0) {
    G2_ST(StW(s, base, u32(out), u32(obj)));
    G2_LEAVE();
    return true;
  }
  {
    const u32 fn = LdW(base, LdW(base, u32(obj) + 4u) + 12u);
    ctx.r3.s64 = i64(obj) + 4;
    G2_VCALL(fn);
  }
  ctx.r3.u64 = st;
  G2_LEAVE();
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// Small objects of the worker thread's side: callbacks, constructors / destructors, parameter blocks.
// ---------------------------------------------------------------------------------------------------------------------

// sub_8291BAD8: SetValue(this, f1) under the global lock: the single this+116 = float(pow (2.0, f1)) (sub_828D92F0); in the first context entry E = this+184:
// byte E+13 = byte this+56, byte E+12 = byte this+52, word E+80 |= 1, word E+16 = trunc(float(word at this+60, read before the stores) * that single); returns 0.
namespace n_8291BAD8 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291BAD8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const double f31 = ctx.f1.f64;
  G2_ENTER(144);
  G2_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  ctx.f2.f64 = f31;
  ctx.f1.u64 = REX_RO_U64(0x820012B0, 0x4000000000000000ull);
  G2_CALL(C::sub_828D92F0(ctx, base, s));
  const u32 o = u32(self), E = o + 184u;
  const u64 w60 = LdW(base, o + 60u);
  PPCRegister f0{}, f13{};
  ctx.fpscr.disableFlushMode();
  f0.f64 = double(float(ctx.f1.f64));
  G2_STORE_D_F32BEC(o, 116, f0.f64);
  const u32 b56 = LdB(base, o + 56u), b52 = LdB(base, o + 52u);
  const u32 w80 = LdW(base, E + 80u) | 1u;
  G2_ST(StB(s, base, E + 13u, b56));
  G2_ST(StB(s, base, E + 12u, b52));
  G2_ST(StW(s, base, E + 80u, w80));
  f13.u64 = w60;
  f13.f64 = double(f13.s64);
  f13.f64 = double(float(f13.f64));
  f0.f64 = REX_FMULS(f13.f64, f0.f64);
  f0.s64 = rex::ppc::fctidz(f0.f64);
  G2_ST(StW(s, base, E + 16u, f0.u32));
  G2_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}
// sub_8291CBC0: deleting destructor of a wrapper (this): the object at this+8, when set, gets vtable[0] (its destructor call); then this->vtable[0](this, 1); the wrapped object
// then vtable[1] (a release) when it was set.
namespace n_8291CBC0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291CBC0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(112);
  const u32 inner = LdW(base, u32(self) + 8u);
  if (inner != 0u) {
    ctx.r3.u64 = inner;
    const u32 fn = LdW(base, LdW(base, inner));
    G2_VCALL(fn);
  }
  {
    const u32 fn = LdW(base, LdW(base, u32(self)));
    ctx.r4.s64 = 1;
    ctx.r3.u64 = self;
    G2_VCALL(fn);
  }
  if (inner != 0u) {
    const u32 fn = LdW(base, LdW(base, inner) + 4u);
    ctx.r3.u64 = inner;
    G2_VCALL(fn);
  }
  G2_LEAVE();
  return true;
}
}
// sub_8291CF50: destructor of the wrapper (this, r4 = delete flag): vtable = 0x822465C8; the wrapped object (this+8), when set, gets vtable[1] and the word is cleared;
// vtable = 0x82245350; when the flag's bit 0 is set the object is freed (sub_82915B00 (heap 0x82CAD22C, this, tag 0x61820000)); returns this.
namespace n_8291CF50 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291CF50)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, flag = ctx.r4.u64;
  G2_ENTER(112);
  const u32 o = u32(self);
  ctx.r3.u64 = LdW(base, o + 8u);
  G2_ST(StW(s, base, o, u32(-2111569920 + 26056)));
  if (ctx.r3.u32 != 0u) {
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 4u);
    G2_VCALL(fn);
    G2_ST(StW(s, base, o + 8u, 0));
  }
  G2_ST(StW(s, base, o, u32(-2111569920 + 21328)));
  if ((u32(flag) & 1u) != 0u) {
    REX_DEAD_DEF(r3, ctx.r3.s64 = -2100625408 + -11732);
    ctx.r5.s64 = 1635909632;
    ctx.r4.u64 = self;
    G2_CALL(C::__imp__sub_82915B00(ctx, base, s));
  }
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}
// sub_8291D0A0: GetSize(this = a format record, r4 = out): the record's word at +4 (or the default 0x8224555C) goes to the frame, sub_8291E840 (&frame, &frame+8) resolves it; on success a
// 24-byte format block is built in the frame (byte 0 / 4 = 0, byte 5 = max(byte this+0, 6), word 8 = 48000), sub_829156C8 (block, &frame+4) is asked and sub_8291C930 (byte this+2,
// &frame+16) fills 8 bytes; *out = (byte frame+17) * word(frame+4) * 2 + word(frame+8) (+ 44 * byte this+1 + 4 when that byte is set); returns the status.
namespace n_8291D0A0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291D0A0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, out = ctx.r4.u64;
  G2_ENTER(176);
  const u32 o = u32(self);
  u32 r11 = LdW(base, o + 4u);
  if (r11 == 0u) r11 = u32(-2111569920 + 21852);
  ctx.r4.s64 = i64(sp1) + 88;
  G2_ST(StWs(s, base, sp1 + 80u, r11));
  ctx.r3.s64 = i64(sp1) + 80;
  G2_CALL(C::__imp__sub_8291E840(ctx, base, s));
  if (ctx.r3.s32 < 0) { G2_LEAVE(); return true; }
  const u32 b0 = LdB(base, o);
  G2_ST(StDs(s, base, sp1 + 112u, 0));
  G2_ST(StDs(s, base, sp1 + 120u, 0));
  G2_ST(StWs(s, base, sp1 + 128u, 0));
  G2_ST(StBs(s, base, sp1 + 112u, 0));
  G2_ST(StBs(s, base, sp1 + 116u, 0));
  G2_ST(StBs(s, base, sp1 + 117u, b0 > 6u ? b0 : 6u));
  ctx.r4.s64 = i64(sp1) + 84;
  ctx.r3.s64 = i64(sp1) + 112;
  G2_ST(StWs(s, base, sp1 + 120u, 48000));
  G2_CALL(C::__imp__sub_829156C8(ctx, base, s));
  const u64 st = ctx.r3.u64;
  if (s32(u32(st)) < 0) { G2_LEAVE(); return true; }
  ctx.r4.s64 = i64(sp1) + 96;
  ctx.r3.u64 = LdB(base, o + 2u);
  G2_CALL(C::sub_8291C930(ctx, base, s));
  const u32 w84 = LdW(base, sp1 + 84u), b97 = LdB(base, sp1 + 97u), b1 = LdB(base, o + 1u), w88 = LdW(base, sp1 + 88u);
  u64 v = u64(u32(b97 * w84) << 1) + w88;
  if (b1 != 0u) v = u64(b1) * 44u + v + 4u;
  G2_ST(StW(s, base, u32(out), u32(v)));
  ctx.r3.u64 = st;
  G2_LEAVE();
  return true;
}
}
// sub_8291DCB0: constructor of the render object (this, r4 = an owner or null): owner word this+8, count this+4 = 1, vtable 0x822465C8, the owner (if any) vtable[0] (an AddRef);
// vtable = 0x822465DC; three empty lists (anchors at this +68 (stride 24), +80 (16) and +92 / +104 (24)) with their links to themselves; singles this+132 / +136 = 1.0; the word at 0x82CAD284 = this.
namespace n_8291DCB0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291DCB0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, owner = ctx.r4.u64;
  G2_ENTER(96);
  const u32 o = u32(self);
  G2_ST(StW(s, base, o + 8u, u32(owner)));
  G2_ST(StW(s, base, o, u32(-2111569920 + 26056)));
  G2_ST(StW(s, base, o + 4u, 1));
  if (u32(owner) != 0u) {
    ctx.r3.u64 = owner;
    const u32 fn = LdW(base, LdW(base, u32(owner)));
    G2_VCALL(fn);
  }
  const u32 a = o + 80u, b = a + 12u, c = a + 24u, r8 = o + 68u;
  G2_ST(StW(s, base, o, u32(-2111569920 + 26076)));
  G2_ST(StW(s, base, r8, r8));
  G2_ST(StW(s, base, r8 + 8u, 24));
  ctx.r3.u64 = self;
  G2_ST(StW(s, base, r8 + 4u, r8));
  G2_ST(StW(s, base, a + 8u, 16));
  G2_ST(StW(s, base, a, a));
  G2_ST(StW(s, base, a + 4u, a));
  G2_ST(StW(s, base, b + 8u, 24));
  G2_ST(StW(s, base, b, b));
  G2_ST(StW(s, base, b + 4u, b));
  G2_ST(StW(s, base, c + 8u, 24));
  G2_ST(StW(s, base, c, c));
  G2_ST(StW(s, base, c + 4u, c));
  G2_ST(StW(s, base, a + 36u, b));
  G2_ST(StW(s, base, a + 40u, c));
  G2_ST(StW(s, base, o + 132u, 0x3F800000u));
  G2_ST(StW(s, base, o + 136u, 0x3F800000u));
  G2_ST(StWs(s, base, u32(-2100625408 + -11644), o));
  G2_LEAVE();
  return true;
}
}
// sub_8291DD80: wrapper: sub_8291D558 (this); returns this.
namespace n_8291DD80 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291DD80)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(96);
  G2_CALL(C::sub_8291D558(ctx, base, s));
  ctx.r3.u64 = self;
  G2_LEAVE();
  return true;
}
}
// sub_8291CC48: RunSlot(this, r4 = a slot number): under the global lock, for each of the 8 entries (8 bytes: function, argument) of the table at this + 168 + ((r4 << 6) & 0x3FC0) the
// word this+296 = the entry's address and, when its function is set, the lock is left (fresh reads), function (argument) is called and the lock is entered again; at the end this+296 = 0 and the lock is left.
namespace n_8291CC48 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291CC48)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, slot = ctx.r4.u64;
  G2_ENTER(144);
  G2_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  const u32 o = u32(self);
  u32 e = ((u32(slot) << 6) & 0x3FC0u) + o + 168u;
  for (u32 n = 8; n != 0u; --n, e += 8u) {
    G2_ST(StW(s, base, o + 296u, e));
    if (LdW(base, e) != 0u) {
      G2_LEAVE_LOCK();
      ctx.r3.u64 = LdW(base, e + 4u);
      const u32 fn = LdW(base, e);
      G2_VCALL(fn);
      u32 d2 = 0; u64 r2 = 0;
      if (!LockEnter<C>(ctx, base, s, d2, r2) || s.Stopped()) [[unlikely]] return true;
    }
  }
  G2_ST(StW(s, base, o + 296u, 0));
  G2_LEAVE_LOCK();
  G2_LEAVE();
  return true;
}
}
// sub_8291C930: ChannelMask(r3 = a mask, r4 = out (8 bytes)): the 8 bytes are cleared; when KeGetCurrentProcessType () is 1 (title process): the mask's low 6 bits (0 -> 16) pick up to six
// slots: for each set bit i (bits 0..5) byte out[2 + i] = 2, out[1]++ and out[0]++; with bit 4 of the mask (16) set out[6] = 1, else the highest non-empty slot among out[2 + 5 .. 2] gets 1 (rewritten);
// any other process type: out[1] = 1, out[6] = 4.
namespace n_8291C930 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291C930)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 mask = ctx.r3.u64;
  const u32 o = ctx.r4.u32;
  G2_ENTER(112);
  u32 m = u32(mask) & 0x3Fu;
  for (u32 i = 0; i < 8u; ++i) G2_ST(StB(s, base, o + i, 0));
  G2_CALL(C::__imp__KeGetCurrentProcessType(ctx, base, s));
  if (ctx.r3.s32 != 1) {
    G2_ST(StB(s, base, o + 1u, 1));
    G2_ST(StB(s, base, o + 6u, 4));
    G2_LEAVE();
    return true;
  }
  if ((m & 0xFFu) == 0u) m = 16;
  const u32 r6 = m & 0xFFu;
  u32 r8 = r6;
  for (u32 i = 0; i < 6u; ++i) {
    if ((r8 & 1u) != 0u) {
      G2_ST(StB(s, base, o + i + 2u, 2));
      const u32 a = LdB(base, o + 1u), b = LdB(base, o);
      G2_ST(StB(s, base, o + 1u, a + 1u));
      G2_ST(StB(s, base, o, b + 1u));
    }
    r8 >>= 1;
  }
  if ((r6 & 0x10u) != 0u) {
    G2_ST(StB(s, base, o + 6u, 1));
  } else {
    s32 j = 5;
    for (;;) {
      if (LdB(base, (o + 2u) + u32(j)) != 0u) { G2_ST(StB(s, base, o + u32(j) + 2u, 1)); break; }
      --j;
      if (j < 0) break;
    }
  }
  G2_LEAVE();
  return true;
}
}
// sub_8291CDC8: WaitNotBusy(this, r4 = an id): returns at once when the word this+300 or the table word this+4*(thread index + 83) equals the thread object r13+256; else, while the id is found in the six
// words at this+144: the spin lock is given back (the original's depth / owner registers), the critical section 0x82A7FEF4 is left and re-entered as many times as the count word at 0x82A7FF08, and the
// spin lock is taken again (registers kept for the next pass).
namespace n_8291CDC8 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291CDC8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  const u32 id = ctx.r4.u32;
  G2_ENTER(144);
  const u32 thr = LdW(base, ctx.r13.u32 + 256u);
  if (thr == LdW(base, self + 300u)) { G2_LEAVE(); return true; }
  if (thr == LdW(base, ((LdB(base, ctx.r13.u32 + 268u) + 83u) << 2) + self)) { G2_LEAVE(); return true; }
  const u32 arr = self + 144u;
  u32 owner = LdW(base, kLock + 8u);
  u32 depth = LdW(base, kLock + 4u);
  for (;;) {
    bool found = false;
    for (u32 i = 0; i < 6u && !found; ++i) found = LdW(base, arr + 4u * i) == id;
    if (!found) { G2_LEAVE(); return true; }
    if (s32(depth) != 0 && ctx.r13.u32 == owner) {
      const u32 d = depth - 1u;
      G2_ST(StW(s, base, kLock + 4u, d));
      if (s32(d) == 0) {
        const u64 saved = LdB(base, kLock + 12u);
        ctx.r3.u64 = SX(kLock);
        G2_ST(StB(s, base, kLock + 12u, 0));
        G2_ST(StW(s, base, kLock + 8u, 0));
        G2_CALL(C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s));
        ctx.r3.u64 = saved;
        G2_CALL(C::__imp__KfLowerIrql(ctx, base, s));
      }
    }
    const u32 cnt = LdW(base, 0x82A7FF08u);
    if (cnt != 0u) {
      for (u32 k = cnt; k != 0u; --k) { ctx.r3.s64 = -2102919168 + -272 + 4; G2_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s)); }
      for (u32 k = cnt; k != 0u; --k) { ctx.r3.s64 = -2102919168 + -272 + 4; G2_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s)); }
    }
    G2_CALL(C::__imp__KeRaiseIrqlToDpcLevel(ctx, base, s));
    const u64 raised = ctx.r3.u64;
    const u32 me = ctx.r13.u32;
    u32 d = LdW(base, kLock + 4u);
    bool acquire = true;
    if (s32(d) != 0) { owner = LdW(base, kLock + 8u); acquire = me != owner; }
    if (acquire) {
      ctx.r3.u64 = SX(kLock);
      G2_CALL(C::__imp__KeAcquireSpinLockAtRaisedIrql(ctx, base, s));
      owner = me;
      G2_ST(StW(s, base, kLock + 8u, owner));
      G2_ST(StB(s, base, kLock + 12u, u32(raised)));
      d = LdW(base, kLock + 4u);
    }
    depth = d + 1u;
    G2_ST(StW(s, base, kLock + 4u, depth));
  }
}
}
// ---------------------------------------------------------------------------------------------------------------------
// The mixer's work queue and the voice-category volume entry (the worker thread's callees).
// ---------------------------------------------------------------------------------------------------------------------

// sub_8291D180: PumpQueue(this = r3, r4 = a queue record): repeats until the list whose head is at record+36 is empty: under the global lock the first element is unlinked from that list, linked at the
// tail of the list at record+40 (the element offset is the word at head+8), its address is stored at this + 4 * (thread index byte at r13+268 + 36), the lock is left and the element's
// vtable[17] (element) is called; a negative result repeats, else sub_8291FEF0 (0, 1) runs first. On the empty list the lock is left (with the entry's registers), this + 4 * (index + 36) = 0.
namespace n_8291D180 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291D180)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, rec = ctx.r4.u32;
  G2_ENTER(144);
  const u32 idx = LdB(base, ctx.r13.u32 + 268u);
  for (;;) {
    LockRegs lr{};
    if (!EnterRegs<C>(ctx, base, s, lr) || s.Stopped()) [[unlikely]] return true;
    const u32 head = LdW(base, rec + 36u);
    const u32 first = LdW(base, head);
    u32 elem = 0;
    if (head != first) elem = first - LdW(base, head + 8u);
    if (head == first || elem == 0u) {
      u32 r = lr.depth, o = lr.owner; u64 sv = lr.saved;
      if (!LeaveRegs<C>(ctx, base, s, r, o, sv, false) || s.Stopped()) [[unlikely]] return true;
      G2_ST(StW(s, base, ((idx + 36u) << 2) + self, 0));
      G2_LEAVE();
      return true;
    }
    u32 n = LdW(base, head + 8u) + elem;
    const u32 nx = LdW(base, n);
    if (nx != n) {
      G2_ST(StW(s, base, nx + 4u, LdW(base, n + 4u)));
      const u32 pv = LdW(base, n + 4u);
      G2_ST(StW(s, base, pv, LdW(base, n)));
      G2_ST(StW(s, base, n + 4u, n));
      G2_ST(StW(s, base, n, n));
    }
    const u32 t = LdW(base, rec + 40u);
    n = LdW(base, t + 8u) + elem;
    G2_ST(StW(s, base, n, t));
    G2_ST(StW(s, base, n + 4u, LdW(base, t + 4u)));
    G2_ST(StW(s, base, t + 4u, n));
    G2_ST(StW(s, base, LdW(base, n + 4u), n));
    G2_ST(StW(s, base, ((idx + 36u) << 2) + self, elem));
    G2_LEAVE_LOCK();
    ctx.r3.u64 = elem;
    {
      const u32 fn = LdW(base, LdW(base, elem) + 68u);
      G2_VCALL(fn);
    }
    if (ctx.r3.s32 < 0) continue;
    ctx.r4.s64 = 1;
    ctx.r3.s64 = 0;
    G2_CALL(C::__imp__sub_8291FEF0(ctx, base, s));
  }
}
}
// sub_8291D338: under the global lock sub_8291CFE8 (this + 80), and for each of the (byte at this+128) entries of 44 bytes at the word this+124 sub_8291CFE8 (entry) (the swap of two
// words of each); the lock is left. r3 is the lock code's.
namespace n_8291D338 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291D338)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(128);
  G2_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  const u32 o = u32(self);
  ctx.r3.s64 = i64(self) + 80;
  G2_CALL(C::sub_8291CFE8(ctx, base, s));
  if (LdB(base, o + 128u) != 0u) {
    u64 off = 0;
    u32 i = 0;
    do {
      ctx.r3.u64 = u64(LdW(base, o + 124u)) + off;
      G2_CALL(C::sub_8291CFE8(ctx, base, s));
      ++i; off += 44u;
    } while (i < LdB(base, o + 128u));
  }
  G2_LEAVE_LOCK();
  G2_LEAVE();
  return true;
}
}
// sub_8291D420: voice category volume entry (this, r4 = a flag byte): with the flag: sub_8291CC48 (this, 0), XAudioGetVoiceCategoryVolumeChangeMask (word at (this+64 -> +68) +24, &this+140)
// then for each of the two categories whose bit is set in that mask XAudioGetVoiceCategoryVolume (category, &this+132 + 4 * category) (stops at a negative status); when the semaphore owner's
// count (word at 0x82CAD284 -> +304) is above 1 KeReleaseSemaphore (0x82CAD250, 1, count - 1, 0); then for the main list and each of the (byte this+128) entries sub_8291D180 and
// sub_8291CA48 (alternating the two buffers at this+356 / +364); with the flag finally this+140 = 0 and sub_8291CC48 (this, 1).
namespace n_8291D420 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291D420)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 o = u32(self);
  const u32 flag = ctx.r4.u32 & 0xFFu;
  u32 r29 = 1;
  G2_ENTER(144);
  if (flag != 0u) {
    ctx.r4.s64 = 0;
    G2_CALL(C::sub_8291CC48(ctx, base, s));
    u32 r11 = LdW(base, o + 64u);
    r11 = LdW(base, r11 + 68u);
    ctx.r4.s64 = i64(self) + 140;
    ctx.r3.u64 = LdW(base, r11 + 24u);
    G2_CALL(C::__imp__XAudioGetVoiceCategoryVolumeChangeMask(ctx, base, s));
    u32 cat = 0;
    u32 dst = o + 132u;
    do {
      if (ctx.r3.s32 < 0) break;
      if (((r29 << cat) & LdW(base, o + 140u)) != 0u) {
        ctx.r4.u64 = dst;
        ctx.r3.u64 = cat;
        G2_CALL(C::__imp__XAudioGetVoiceCategoryVolume(ctx, base, s));
      }
      ++cat; dst += 4u;
    } while (cat < 2u);
    const u32 obj = LdW(base, u32(-2100625408 + -11644));
    const u32 cnt = LdW(base, obj + 304u);
    if (s32(cnt) > 1) {
      ctx.r6.s64 = 0;
      ctx.r3.s64 = -2100625408 + -11696;
      ctx.r5.s64 = i64(s32(cnt)) - 1;
      ctx.r4.s64 = 1;
      G2_CALL(C::__imp__KeReleaseSemaphore(ctx, base, s));
    }
  }
  ctx.r4.s64 = i64(self) + 80;
  ctx.r3.u64 = self;
  G2_CALL(C::sub_8291D180(ctx, base, s));
  ctx.r4.s64 = i64(self) + 356;
  ctx.r3.u64 = self;
  G2_CALL(C::sub_8291CA48(ctx, base, s));
  if (LdB(base, o + 128u) != 0u) {
    u32 i = 0; u64 off = 0;
    do {
      ctx.r3.u64 = self;
      ctx.r4.u64 = u64(LdW(base, o + 124u)) + off;
      G2_CALL(C::sub_8291D180(ctx, base, s));
      const u64 b = u64(r29 << 3) + self;
      ctx.r3.u64 = self;
      ctx.r4.s64 = i64(b) + 356;
      G2_CALL(C::sub_8291CA48(ctx, base, s));
      ++i; r29 ^= 1u; off += 44u;
    } while (i < LdB(base, o + 128u));
  }
  if (flag != 0u) {
    ctx.r4.s64 = 1;
    ctx.r3.u64 = self;
    G2_ST(StW(s, base, o + 140u, 0));
    G2_CALL(C::sub_8291CC48(ctx, base, s));
  }
  G2_LEAVE();
  return true;
}
}
// sub_8291DB98: one worker pass (this): sub_827C7BC8 (); under the critical section 0x82A7FED4 the word this+300 = the word at r13+256 (the thread object); when the word this+304 is set: KeSetEvent (0x82CAD274, 1, 0), a
// wait object array {0x82CAD264, 0x82CAD240} is built in the frame (44 bytes cleared after it) and KeWaitForMultipleObjects (2, array, 1 (wait any), 3, 1, 0, 0, &frame+96) runs -- a result of 1 skips the
// next step; else sub_8291D338 (this) and sub_8291D420 (this, 1) run. Unless the wait returned 1: vtable[17] of the object at this+64 (r3 = the object) and, when it is not negative, sub_8291FEF0 (0, 1).
// Then this+300 = 0, sub_8291FF28 (), the critical section is left; returns 0.
namespace n_8291DB98 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291DB98)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(192);
  const u32 o = u32(self);
  u32 waited = 0;
  G2_CALL(C::sub_827C7BC8(ctx, base, s));
  const u64 cs = u64(-2102919168 + -304);
  ctx.r3.s64 = i64(cs) + 4;
  G2_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s));
  const u32 w304 = LdW(base, o + 304u);
  const u32 thr = LdW(base, ctx.r13.u32 + 256u);
  G2_ST(StW(s, base, o + 300u, thr));
  if (s32(w304) != 0) {
    ctx.r5.s64 = 0;
    ctx.r3.s64 = -2100625408 + -11660;
    ctx.r4.s64 = 1;
    G2_CALL(C::__imp__KeSetEvent(ctx, base, s));
    G2_ST(StWs(s, base, sp1 + 96u, 0));
    G2_ST(StWs(s, base, sp1 + 80u, u32(-2100625408 + -11676)));
    G2_ST(StWs(s, base, sp1 + 84u, u32(-2100625408 + -11712)));
    ctx.r5.s64 = 44;
    ctx.r4.s64 = 0;
    ctx.r3.s64 = i64(sp1) + 100;
    G2_MEMSET_CONST(44, C::sub_828D8CA0(ctx, base, s));
    ctx.r10.s64 = i64(sp1) + 96;
    ctx.r9.s64 = 0; ctx.r8.s64 = 0; ctx.r7.s64 = 1; ctx.r6.s64 = 3; ctx.r5.s64 = 1;
    ctx.r4.s64 = i64(sp1) + 80;
    ctx.r3.s64 = 2;
    G2_CALL(C::__imp__KeWaitForMultipleObjects(ctx, base, s));
    if (ctx.r3.s32 == 1) waited = 1;
  } else {
    ctx.r3.u64 = self;
    G2_CALL(C::sub_8291D338(ctx, base, s));
    ctx.r4.s64 = 1;
    ctx.r3.u64 = self;
    G2_CALL(C::sub_8291D420(ctx, base, s));
  }
  if (waited == 0u) {
    ctx.r3.u64 = LdW(base, o + 64u);
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 68u);
    G2_VCALL(fn);
    if (ctx.r3.s32 >= 0) {
      ctx.r4.s64 = 1;
      ctx.r3.s64 = 0;
      G2_CALL(C::__imp__sub_8291FEF0(ctx, base, s));
    }
  }
  G2_ST(StW(s, base, o + 300u, 0));
  G2_CALL(C::__imp__sub_8291FF28(ctx, base, s));
  ctx.r3.s64 = i64(cs) + 4;
  G2_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}
// sub_8291CA48: Barrier(this, r4 = an 8-byte flag array): nothing when the word this+304 is 0; else the byte r4[thread index (byte at r13+268)] = 1; the six words this+308 .. this+328 give the pattern
// P (byte i of the doubleword = (word at this+308+4*... non-zero): bytes 0..5 = words 308, 312, 316, 320, 324, 328 non-zero) and the doubleword at r4 is read: zero returns; equal to P: the doubleword is cleared
// and the function returns; else the original spins (rex_spin_hint, re-reading the doubleword) until another thread changes it. The native decides on the first pass: where the original would spin it declines (before
// anything is written), as it does when the byte store would change one of the six words.
namespace n_8291CA48 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291CA48)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  if (s32(LdW(base, self + 304u)) == 0) return true;
  const u32 dst = ctx.r4.u32;
  const u32 slot = LdB(base, ctx.r13.u32 + 268u) + dst;
  if (slot + 1u > self + 308u && slot < self + 332u) [[unlikely]] return false;
  u64 pat = 0;
  for (u32 i = 0; i < 6u; ++i) if (LdW(base, self + 308u + 4u * i) != 0u) pat |= u64(1) << (56u - 8u * i);
  u64 w = LdD(base, dst);
  if (slot >= dst && slot - dst < 8u) { const unsigned sh = 56u - 8u * (slot - dst); w = (w & ~(u64(0xFF) << sh)) | (u64(1) << sh); }
  if (w != 0 && w != pat) [[unlikely]] return false;
  G2_ST(StB(s, base, slot, 1));
  if (w != 0) G2_ST(StD(s, base, dst, 0));
  return true;
}
}
// sub_8291DDB0: CreateRenderEngine(this = r3, r4 = a configuration block): sub_8291FE38 (); the (byte at cfg+1) = N contexts: byte this+128 = N and, when N is set, a block of N 44-byte entries (4 + 44 * N bytes,
// count first, each entry a list anchor with its two inner list anchors set up) is allocated through the allocator at this+8 (vtable[5]) into this+124 (E_OUTOFMEMORY when there is none); sub_8291E880
// (&frame+88 = the word cfg+4 or the default 0x8224555C, allocator, this+60) creates the mixer; then the library's globals are initialised: the two semaphore-guarded lists at 0x82CAD274 / 0x82CAD264 (a flag byte, a
// zero word and an empty list head each), KeInitializeSemaphore (0x82CAD250, 0, 6), the list at 0x82CAD240, the notification record at 0x82CAD230 (callback sub_8291CF08, 0x7D800000) registered with
// ExRegisterTitleTerminateNotification (record, 1); this+304 = 0; sub_8291C930 (byte cfg+2, &frame+96) gives six thread slots: for each slot with a non-zero 2-bit kind an ExCreateThread (sub_8291DAE8, or sub_8291DA20 for kind 1; affinity
// bit 1 << slot in the top byte) creates the render worker thread, ObReferenceObjectByHandle / KeSetBasePriorityThread (15) / KeResumeThread / ObDereferenceObject set it going and this+304 counts it; the handles go to this+308..;
// then a 24-byte format block is built in the frame (byte 5 = max(byte cfg+0, 6), word 8 = 48000) and sub_82915720 (block, allocator, this + 4 * (3 + 2 * slot + k)) runs twice per enabled slot (a negative status stops them);
// at last sub_82930B98 (word cfg+8, this+64) and vtable[7] of the object at (this+64)+68 (r3, 0x82930688). The status of the failing step (or the last call's result) is returned.
namespace n_8291DDB0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291DDB0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, cfg = ctx.r4.u64;
  G2_ENTER(208);
  const u32 o = u32(self), c = u32(cfg);
  G2_CALL(C::__imp__sub_8291FE38(ctx, base, s));
  const u32 n = LdB(base, c + 1u);
  G2_ST(StB(s, base, o + 128u, n));
  u32 blk = 0;
  if (n != 0u) {
    u64 size;
    if (n > 0x05D1745Du) size = 0xFFFFFFFFFFFFFFFFull;
    else { const u64 m = u64(n) * 44u; size = u32(m) <= 0xFFFFFFFBu ? m + 4u : 0xFFFFFFFFFFFFFFFFull; }
    ctx.r4.u64 = size;
    ctx.r3.u64 = LdW(base, o + 8u);
    { const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 20u); G2_VCALL(fn); }
    if (ctx.r3.u32 != 0u) {
      const u32 p = u32(ctx.r3.u64);
      const u32 r4 = p + 4u;
      G2_ST(StW(s, base, p, n));
      s32 r7 = s32(n) - 1;
      u32 r10 = r4;
      if (r7 >= 0) {
        u32 r11 = r10 + 16u;
        do {
          const u32 r3 = r10;
          G2_ST(StW(s, base, r10, r10));
          const u32 r9 = r11 - 4u;
          G2_ST(StW(s, base, r11 - 8u, 16));
          const u32 r8 = r11 + 8u;
          --r7;
          r10 += 44u;
          G2_ST(StW(s, base, r11 - 12u, r3));
          G2_ST(StW(s, base, r11 + 4u, 24));
          G2_ST(StW(s, base, r11 - 4u, r9));
          G2_ST(StW(s, base, r11, r9));
          G2_ST(StW(s, base, r11 + 16u, 24));
          G2_ST(StW(s, base, r11 + 8u, r8));
          G2_ST(StW(s, base, r11 + 12u, r8));
          G2_ST(StW(s, base, r11 + 20u, r9));
          G2_ST(StW(s, base, r11 + 24u, r8));
          r11 += 44u;
        } while (r7 >= 0);
      }
      blk = r4;
    }
    G2_ST(StW(s, base, o + 124u, blk));
    if (blk == 0u) { ctx.r3.u64 = kEOutOfMemory; G2_LEAVE(); return true; }
  }
  u32 w = LdW(base, c + 4u);
  if (w == 0u) w = u32(-2111569920 + 21852);
  ctx.r5.s64 = i64(self) + 60;
  ctx.r4.u64 = LdW(base, o + 8u);
  ctx.r3.s64 = i64(sp1) + 88;
  G2_ST(StWs(s, base, sp1 + 88u, w));
  G2_CALL(C::__imp__sub_8291E880(ctx, base, s));
  u64 r25 = ctx.r3.u64;
  if (s32(u32(r25)) < 0) { G2_LEAVE(); return true; }
  const u32 g1 = u32(-2100625408 + -11660), g2 = u32(-2100625408 + -11676), g3 = u32(-2100625408 + -11712), g4 = u32(-2100625408 + -11728);
  ctx.r3.s64 = -2100625408 + -11696;
  ctx.r5.s64 = 6;
  ctx.r4.s64 = 0;
  G2_ST(StBs(s, base, g1, 1));
  G2_ST(StWs(s, base, g1 + 4u, 0));
  G2_ST(StWs(s, base, g1 + 8u, g1 + 8u));
  G2_ST(StWs(s, base, g1 + 12u, g1 + 8u));
  G2_ST(StBs(s, base, g2, 1));
  G2_ST(StWs(s, base, g2 + 4u, 0));
  G2_ST(StWs(s, base, g2 + 8u, g2 + 8u));
  G2_ST(StWs(s, base, g2 + 12u, g2 + 8u));
  G2_CALL(C::__imp__KeInitializeSemaphore(ctx, base, s));
  ctx.r3.s64 = -2100625408 + -11728;
  ctx.r4.s64 = 1;
  G2_ST(StBs(s, base, g3, 0));
  G2_ST(StWs(s, base, g3 + 4u, 0));
  G2_ST(StWs(s, base, g3 + 8u, g3 + 8u));
  G2_ST(StWs(s, base, g3 + 12u, g3 + 8u));
  G2_ST(StW(s, base, g4, u32(-2104360960 + -12536)));
  G2_ST(StW(s, base, g4 + 4u, 0x7D800000u));
  G2_CALL(C::__imp__ExRegisterTitleTerminateNotification(ctx, base, s));
  ctx.r4.s64 = i64(sp1) + 96;
  G2_ST(StW(s, base, o + 304u, 0));
  ctx.r3.u64 = LdB(base, c + 2u);
  G2_CALL(C::sub_8291C930(ctx, base, s));
  for (u32 i = 0; i < 6u; ++i) {
    G2_ST(StWs(s, base, sp1 + 84u, 0));
    const u32 kind = LdB(base, i + sp1 + 98u);
    if ((kind & 3u) != 0u) {
      const u32 fn = kind != 1u ? u32(-2104360960 + -9496) : u32(-2104360960 + -9696);
      const u32 bit = (i & 0x20u) ? 0u : (1u << (i & 0x3Fu));
      ctx.r7.s64 = i64(s32(fn));
      ctx.r9.u64 = u64(u32(bit << 24)) | (u64(1) & 0xFFFFFFFF00FFFFFFull);
      ctx.r8.s64 = 0; ctx.r6.s64 = 0; ctx.r5.s64 = 0; ctx.r4.s64 = 0;
      ctx.r3.s64 = i64(sp1) + 84;
      G2_CALL(C::__imp__ExCreateThread(ctx, base, s));
      if (ctx.r3.s32 < 0) { ctx.r3.u64 = kEOutOfMemory; G2_LEAVE(); return true; }
      ctx.r5.s64 = i64(sp1) + 80;
      ctx.r4.u64 = LdW(base, u32(-2113929216) + 2512u);
      ctx.r3.u64 = LdW(base, sp1 + 84u);
      G2_CALL(C::__imp__ObReferenceObjectByHandle(ctx, base, s));
      ctx.r4.s64 = 15;
      ctx.r3.u64 = LdW(base, sp1 + 80u);
      G2_CALL(C::__imp__KeSetBasePriorityThread(ctx, base, s));
      ctx.r3.u64 = LdW(base, sp1 + 80u);
      G2_CALL(C::__imp__KeResumeThread(ctx, base, s));
      ctx.r3.u64 = LdW(base, sp1 + 80u);
      G2_CALL(C::__imp__ObDereferenceObject(ctx, base, s));
      G2_ST(StW(s, base, o + 304u, LdW(base, o + 304u) + 1u));
    }
    G2_ST(StW(s, base, o + 308u + 4u * i, LdW(base, sp1 + 84u)));
  }
  const u32 b0 = LdB(base, c);
  G2_ST(StDs(s, base, sp1 + 112u, 0));
  G2_ST(StDs(s, base, sp1 + 120u, 0));
  G2_ST(StWs(s, base, sp1 + 128u, 0));
  G2_ST(StBs(s, base, sp1 + 112u, 0));
  G2_ST(StBs(s, base, sp1 + 116u, 0));
  G2_ST(StBs(s, base, sp1 + 117u, b0 > 6u ? b0 : 6u));
  G2_ST(StWs(s, base, sp1 + 120u, 48000));
  u32 r29 = 3, r28 = 0;
  do {
    if (LdB(base, r28 + sp1 + 98u) != 0u) {
      u32 k = 0;
      do {
        if (s32(u32(r25)) < 0) break;
        const u32 r11 = (r29 + k) << 2;
        ctx.r4.u64 = LdW(base, o + 8u);
        ctx.r3.s64 = i64(sp1) + 112;
        ctx.r5.u64 = u64(r11) + self;
        G2_CALL(C::__imp__sub_82915720(ctx, base, s));
        ++k;
        r25 = ctx.r3.u64;
      } while (k < 2u);
    }
    r29 += 2u; ++r28;
  } while (r29 < 15u);
  if (s32(u32(r25)) < 0) { ctx.r3.u64 = r25; G2_LEAVE(); return true; }
  const u32 inner = o + 64u;
  ctx.r4.u64 = inner;
  ctx.r3.u64 = LdW(base, c + 8u);
  G2_CALL(C::sub_82930B98(ctx, base, s));
  if (ctx.r3.s32 < 0) { G2_LEAVE(); return true; }
  {
    const u32 obj = LdW(base, LdW(base, inner) + 68u);
    ctx.r4.s64 = -2104295424 + 1672;
    ctx.r3.u64 = obj;
    const u32 fn = LdW(base, LdW(base, obj) + 28u);
    G2_VCALL(fn);
  }
  G2_LEAVE();
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// Voice control entry points (Start / Stop / Submit state): the voice's own lock (this+296) around a call into the context table, then
// the inner interface (this+16) under the global lock (the same bodies as sub_8291BE48 / sub_8291BF38).
// ---------------------------------------------------------------------------------------------------------------------

// sub_8291A7E8: Start(this): when bit 1 of the state byte at this+264 is set: under the voice lock sub_82914F58 (table word at this+184); a negative status is returned at once; then, as sub_8291BE48
// does, the inner interface at this+16 gets vtable[21](I, 3, 3) (flags bit 0 clear) or vtable[21](I, 6, 2) (bit 2 set) under the global lock; returns 0.
namespace n_8291A7E8 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291A7E8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(128);
  const u32 o = u32(self);
  if ((LdB(base, o + 264u) & 2u) != 0u) {
    const u64 lk = self + 296u;
    G2_ENTER_LOCK_AT(lk, depth, raised);
    (void)depth; (void)raised;
    ctx.r3.u64 = LdW(base, o + 184u);
    G2_CALL(C::__imp__sub_82914F58(ctx, base, s));
    const u64 st = ctx.r3.u64;
    G2_LEAVE_LOCK_AT(lk);
    if (s32(u32(st)) < 0) { ctx.r3.u64 = st; G2_LEAVE(); return true; }
  }
  LockRegs lr{};
  if (!EnterRegs<C>(ctx, base, s, lr) || s.Stopped()) [[unlikely]] return true;
  const u32 inner = u32(i64(self) + 16);
  const u32 b = LdB(base, inner + 156u);
  u32 d = lr.depth;
  bool call = false; i64 a4 = 0, a5 = 0;
  if ((b & 1u) == 0u) { call = true; a5 = 3; a4 = 3; }
  else if ((b & 4u) != 0u) { call = true; a5 = 2; a4 = 6; }
  if (call) {
    G2_VCALL_INNER(inner, a4, a5);
    d = LdW(base, kLock + 4u);
  }
  G2_LEAVE_D(d);
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}
// sub_8291A9A0: Stop(this, r4): when bit 0 of r4 is set and bit 1 of the state byte this+264 is set: under the voice lock sub_82914660 (table word at this+184); then, as sub_8291BF38 does with r4's
// bit 0 as its flag, the inner interface at this+16 is commanded under the global lock; returns 0.
namespace n_8291A9A0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291A9A0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 flag = ctx.r4.u32 & 1u;
  G2_ENTER(144);
  const u32 o = u32(self);
  if (flag != 0u && (LdB(base, o + 264u) & 2u) != 0u) {
    const u64 lk = self + 296u;
    G2_ENTER_LOCK_AT(lk, depth, raised);
    (void)depth; (void)raised;
    ctx.r3.u64 = LdW(base, o + 184u);
    G2_CALL(C::__imp__sub_82914660(ctx, base, s));
    G2_LEAVE_LOCK_AT(lk);
  }
  LockRegs lr{};
  if (!EnterRegs<C>(ctx, base, s, lr) || s.Stopped()) [[unlikely]] return true;
  const u32 inner = u32(i64(self) + 16);
  const u32 b = LdB(base, inner + 156u);
  u32 d = lr.depth;
  if ((b & 1u) != 0u) {
    if (flag != 0u || (b & 18u) != 0u) {
      G2_VCALL_INNER(inner, 87, 0);
      d = LdW(base, kLock + 4u);
    } else if ((b & 4u) == 0u) {
      G2_VCALL_INNER(inner, 4, 4);
      G2_ST(StH(s, base, inner + 158u, REX_RO_U16(0x82246348, 0xAu)));
      d = LdW(base, kLock + 4u);
    }
  }
  G2_LEAVE_D(d);
  ctx.r3.s64 = 0;
  G2_LEAVE();
  return true;
}
}
// sub_8291A560: Prepare(this): a pass over the contexts (sub_82914890 (table, i), a zero result clears the "all ready" flag); then under the global lock, for the first element of the list at this+20 (link - the
// word at head+8) that is valid (byte +116 set, word +32 set): when its byte +118 is set and every context is ready and byte +119 is clear: sub_82914BD0 (table, i, 128) for each context and byte +119 = 1;
// when +118 is clear: contexts asked with sub_82914E18 (a non-zero answer clears the flag) and, when still ready, a 12-byte block {position, ...} per context built in the frame from the element
// (sub_82918BD0 / sub_82918CA0 seek in the element's table at +8 / +12 with the position word +32 - 128) goes to sub_82914DA0 (table, i, block) and byte +118 = 1; the lock is left with the register depth.
namespace n_8291A560 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_8291A560)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G2_ENTER(176);
  const u32 o = u32(self);
  u32 ready = 1;
  if (LdB(base, o + 56u) != 0u) {
    u32 i = 0;
    do {
      ctx.r4.u64 = i;
      ctx.r3.u64 = LdW(base, o + 184u);
      G2_CALL(C::__imp__sub_82914890(ctx, base, s));
      if (ctx.r3.s32 == 0) { ready = 0; break; }
      i = (i + 1u) & 0xFFu;
    } while (i < LdB(base, o + 56u));
  }
  LockRegs lr{};
  if (!EnterRegs<C>(ctx, base, s, lr) || s.Stopped()) [[unlikely]] return true;
  u32 d = lr.depth;
  const u32 head = o + 20u;
  const u32 first = LdW(base, head);
  u32 el = 0;
  bool go = head != first;
  if (go) { el = first - LdW(base, head + 8u); go = el != 0u; }
  if (go) go = LdB(base, el + 116u) != 0u;
  if (go) go = LdW(base, el + 32u) != 0u;
  if (go) {
    if (LdB(base, el + 118u) != 0u) {
      if ((ready & 0xFFu) == 0u) goto done;
      if (LdB(base, el + 119u) != 0u) goto done;
      if (LdB(base, o + 56u) != 0u) {
        u32 i = 0;
        do {
          ctx.r5.s64 = 128;
          ctx.r3.u64 = LdW(base, o + 184u);
          ctx.r4.u64 = i;
          G2_CALL(C::__imp__sub_82914BD0(ctx, base, s));
          i = (i + 1u) & 0xFFu;
        } while (i < LdB(base, o + 56u));
      }
      G2_ST(StB(s, base, el + 119u, 1));
      d = LdW(base, kLock + 4u);
    } else {
      ready = 1;
      if (LdW(base, el + 16u) != 0u && LdB(base, o + 56u) != 0u) {
        u32 i = 0;
        do {
          ctx.r4.u64 = i;
          ctx.r3.u64 = LdW(base, o + 184u);
          G2_CALL(C::__imp__sub_82914E18(ctx, base, s));
          if (ctx.r3.u32 != 0u) { ready = 0; break; }
          i = (i + 1u) & 0xFFu;
        } while (i < LdB(base, o + 56u));
        d = LdW(base, kLock + 4u);
      }
      if ((ready & 0xFFu) == 0u) goto done;
      if (LdB(base, o + 56u) != 0u) {
        u32 i = 0;
        do {
          const u32 sp = sp1;
          const u32 w32 = LdW(base, el + 32u);
          G2_ST(StWs(s, base, sp + 80u, 0));
          const u32 pos = w32 - 128u;
          ctx.r7.s64 = 0;
          ctx.r4.u64 = LdW(base, el + 12u);
          ctx.r5.u64 = i;
          ctx.r3.u64 = LdW(base, el + 8u);
          ctx.r6.s64 = i64(w32) - 128;
          G2_ST(StWs(s, base, sp + 84u, 0));
          G2_ST(StWs(s, base, sp + 88u, 0));
          G2_ST(StBs(s, base, sp + 90u, 1));
          G2_CALL(C::sub_82918BD0(ctx, base, s));
          const u32 r11 = (pos >> 7) & 3u;
          G2_ST(StWs(s, base, sp + 84u, ctx.r3.u32));
          ctx.r5.u64 = i;
          ctx.r4.u64 = LdW(base, el + 12u);
          ctx.r3.u64 = LdW(base, el + 8u);
          G2_ST(StBs(s, base, sp + 88u, r11));
          G2_CALL(C::sub_82918CA0(ctx, base, s));
          ctx.r5.s64 = i64(sp) + 80;
          G2_ST(StWs(s, base, sp + 80u, ctx.r3.u32));
          ctx.r4.u64 = i;
          ctx.r3.u64 = LdW(base, o + 184u);
          G2_ST(StBs(s, base, sp + 89u, 3));
          G2_CALL(C::__imp__sub_82914DA0(ctx, base, s));
          i = (i + 1u) & 0xFFu;
        } while (i < LdB(base, o + 56u));
      }
      G2_ST(StB(s, base, el + 118u, 1));
      d = LdW(base, kLock + 4u);
    }
  }
done:
  G2_LEAVE_D(d);
  G2_LEAVE();
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// Effect parameter code: float conversions, written from the original's instructions (each float operation in the original's order with the
// macros the generated code uses, the stack temporaries the original builds for int <-> float conversions kept in locals: the frame below the
// caller's r1 is scratch).
// ---------------------------------------------------------------------------------------------------------------------

// sub_829179F0: effect parameter setup (r4 = the source block, r5 = the destination block): fixed words (+8 / +12 = 6, +16 / +20 = 27, +36 = 4, +44 = 6, +48 = 5, single +80 = 100.0), the source's integer fields
// at +0 / +4 / +20 / +28 scaled by 0.01 (+56 / +60 / +64 / +68), the float at +16 (a base-2 log through sub_828DB948 when it is at least 1.0) converted to an index 0..8 (words +32 / +40) with the float at +12 scaled
// (+72), milliseconds fields (+24 -> +0, +32 -> +4: x * 1000 clamped to [1, limit) and truncated), +36 * 0.15 truncated to +24 and +28, and the singles +40 / +44 copied to +76 / +52.
namespace n_829179F0 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_829179F0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 src = ctx.r4.u64, dst = ctx.r5.u64;
  G2_ENTER(128);
  const u32 o = u32(dst), p = u32(src);
  PPCRegister f0{}, f13{}, f12{}, f30{}, f31{}, temp{}, fb0{};
  G2_ST(StW(s, base, o + 48u, REX_RO_U32(0x82245628, 0x5u)));
  G2_ST(StW(s, base, o + 8u, REX_RO_U32(0x82245620, 0x6u)));
  G2_ST(StW(s, base, o + 12u, REX_RO_U32(0x82245620, 0x6u)));
  G2_ST(StW(s, base, o + 16u, REX_RO_U32(0x82245624, 0x1Bu)));
  G2_ST(StW(s, base, o + 20u, REX_RO_U32(0x82245624, 0x1Bu)));
  fb0.u32 = REX_RO_CFG_U32(0x82245638, 0x42C80000u, LdW(base, u32(-2111569920) + 22072u));
  f0.f64 = rex::ppc::SingleToDoublePure(fb0.u32);
  temp.u32 = rex::ppc::QuietSingleBits(fb0.u32);
  G2_ST(StW(s, base, o + 80u, temp.u32));
  f0.s64 = i64(s32(LdW(base, p)));
  f0.f64 = double(f0.s64);
  ctx.fpscr.disableFlushMode();
  temp.u32 = REX_RO_U32(0x82258A4C, 0x3C23D70A);
  f31.f64 = double(temp.f32);
  f0.f64 = double(float(f0.f64));
  f0.f64 = REX_FMULS(f0.f64, f31.f64);
  G2_STORE_D_F32BEC(o, 56, f0.f64);
  const u32 w4 = LdW(base, p + 4u);
  G2_ST(StW(s, base, o + 36u, 4));
  G2_ST(StW(s, base, o + 44u, 6));
  f0.s64 = i64(s32(w4));
  f0.f64 = double(f0.s64);
  temp.u32 = REX_RO_U32(0x82258A24, 0x3F800000);
  f30.f64 = double(temp.f32);
  f0.f64 = double(float(f0.f64));
  f0.f64 = REX_FMULS(f0.f64, f31.f64);
  G2_STORE_D_F32BEC(o, 60, f0.f64);
  f0.f64 = double(REX_LOAD_D_F32(p, 16));
  const bool below = f0.f64 < f30.f64;
  auto toIndex = [&](double v) -> u32 {   // fctiwz, then clamp the low word to [-8, 0) / 0.. as the original: < -8 -> 0, < 0 -> +8, else 8
    f0.s64 = rex::ppc::fctiwz(v);
    return f0.u32;
  };
  u32 idx;
  if (!below) {
    G2_ST(StW(s, base, o + 40u, 8));
    ctx.f1.f64 = double(REX_LOAD_D_F32(p, 16));
    G2_CALL(C::__imp__sub_828DB948(ctx, base, s));
    REX_FLUSH_KNOWN_OFF();
    f13.f64 = double(float(ctx.f1.f64));
    f0.u64 = REX_RO_U64(0x82246338, 0xC010000000000000ull);
    f0.f64 = f13.f64 * f0.f64;
    G2_ST(StW(s, base, sp1 + 80u, toIndex(f0.f64)));
    const s32 v = s32(LdW(base, sp1 + 80u));
    idx = v >= -8 ? (v >= 0 ? 8u : u32(v + 8)) : 0u;
    G2_ST(StW(s, base, o + 32u, idx));
    if (v >= -8) REX_FLUSH_KNOWN_OFF();
    f0.f64 = double(REX_LOAD_D_F32(p, 12));
    f13.f64 = double(REX_LOAD_D_F32(p, 16));
    f0.f64 = REX_FMULS(f0.f64, f13.f64);
  } else {
    G2_ST(StW(s, base, o + 32u, 8));
    REX_FLUSH_KNOWN_OFF();
    ctx.f1.f64 = double(REX_LOAD_D_F32(p, 16));
    G2_CALL(C::__imp__sub_828DB948(ctx, base, s));
    REX_FLUSH_KNOWN_OFF();
    f13.f64 = double(float(ctx.f1.f64));
    f0.u64 = REX_RO_U64(0x821E42C0, 0x4010000000000000ull);
    f0.f64 = f13.f64 * f0.f64;
    G2_ST(StW(s, base, sp1 + 80u, toIndex(f0.f64)));
    const s32 v = s32(LdW(base, sp1 + 80u));
    idx = v >= -8 ? (v >= 0 ? 8u : u32(v + 8)) : 0u;
    G2_ST(StW(s, base, o + 40u, idx));
    REX_FLUSH_KNOWN_OFF();
    f0.f64 = double(REX_LOAD_D_F32(p, 12));
  }
  REX_FLUSH_KNOWN_OFF();
  G2_STORE_D_F32BEC(o, 72, f0.f64);
  const u32 w20 = LdW(base, p + 20u);
  f0.s64 = i64(s32(w20));
  f0.f64 = double(f0.s64);
  f0.f64 = double(float(f0.f64));
  f0.f64 = REX_FMULS_L(f0.f64, f31.f64);
  G2_STORE_D_F32BEC(o, 64, f0.f64);
  f13.u64 = REX_RO_U32(0x82245618, 0x12Cu);
  f0.f64 = double(REX_LOAD_D_F32(p, 24));
  f13.f64 = double(f13.s64);
  temp.u32 = REX_RO_U32(0x82002B34, 0x447A0000);
  f12.f64 = double(temp.f32);
  f0.f64 = REX_FMULS(f0.f64, f12.f64);
  f13.f64 = double(float(f13.f64));
  if (!(f0.f64 < f13.f64)) f0.f64 = REX_FSUBS_L(f13.f64, f30.f64);
  REX_FLUSH_KNOWN_OFF();
  if (!(f0.f64 > f30.f64)) f0.f64 = f30.f64;
  f0.s64 = rex::ppc::fctidz(f0.f64);
  G2_ST(StW(s, base, o, f0.u32));
  const u32 w28 = LdW(base, p + 28u);
  f0.s64 = i64(s32(w28));
  f0.f64 = double(f0.s64);
  f0.f64 = double(float(f0.f64));
  REX_FLUSH_KNOWN_OFF();
  f0.f64 = REX_FMULS_L(f0.f64, f31.f64);
  G2_STORE_D_F32BEC(o, 68, f0.f64);
  f13.u64 = REX_RO_U32(0x8224561C, 0x55u);
  f0.f64 = double(REX_LOAD_D_F32(p, 32));
  f0.f64 = REX_FMULS(f0.f64, f12.f64);
  f13.f64 = double(f13.s64);
  f13.f64 = double(float(f13.f64));
  if (!(f0.f64 < f13.f64)) f0.f64 = REX_FSUBS_L(f13.f64, f30.f64);
  f0.s64 = rex::ppc::fctidz(f0.f64);
  G2_ST(StW(s, base, o + 4u, f0.u32));
  REX_FLUSH_KNOWN_OFF();
  f13.f64 = double(REX_LOAD_D_F32(p, 36));
  temp.u32 = REX_RO_U32(0x82001110, 0x3E19999A);
  f0.f64 = double(temp.f32);
  f0.f64 = REX_FMULS(f13.f64, f0.f64);
  f0.s64 = rex::ppc::fctidz(f0.f64);
  G2_ST(StW(s, base, sp1 + 80u, f0.u32));
  const u32 w80 = LdW(base, sp1 + 80u);
  G2_ST(StW(s, base, o + 24u, w80));
  G2_ST(StW(s, base, o + 28u, w80));
  fb0.u32 = LdW(base, p + 40u);
  temp.u32 = rex::ppc::QuietSingleBits(fb0.u32);
  G2_ST(StW(s, base, o + 76u, temp.u32));
  fb0.u32 = LdW(base, p + 44u);
  temp.u32 = rex::ppc::QuietSingleBits(fb0.u32);
  G2_ST(StW(s, base, o + 52u, temp.u32));
  G2_LEAVE();
  return true;
}
}
// sub_82917CC8: SetParam(this, r4 = the parameter number, r5 = a source block): the block at this+4 is replaced (48 bytes copied from the source, number 0) or one field of it is set from the source (numbers 1..12:
// words / singles at source +0 .. +44 go to this+4 .. +48; a single is copied through lfs / stfs, a signalling NaN quieted); any other number leaves it. Then sub_82915B10 (&frame+80) fills a default 24-byte block, sub_829179F0
// (this+4, &frame+80) with f1 = the single at (this's virtual base + 88) re-derives it, and sub_82915FF0 (virtual base, &frame+80) applies it. Its result is the function's.
namespace n_82917CC8 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82917CC8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, sel = ctx.r4.u64, srcp = ctx.r5.u64;
  G2_ENTER(192);
  const u32 o = u32(self), src = u32(srcp);
  if (u32(sel) <= 12u) {
    switch (u32(sel)) {
      case 0:
        ctx.r3.s64 = i64(self) + 4;
        ctx.r5.s64 = 48;
        ctx.r4.u64 = srcp;
        G2_MEMCPY_CONST(48, C::sub_828D7DB0(ctx, base, s));
        break;
      case 1: G2_ST(StW(s, base, o + 4u, LdW(base, src))); break;
      case 2: G2_ST(StW(s, base, o + 8u, LdW(base, src + 4u))); break;
      case 3: G2_ST(StW(s, base, o + 12u, QuietBits(LdW(base, src + 8u)))); break;
      case 4: G2_ST(StW(s, base, o + 16u, QuietBits(LdW(base, src + 12u)))); break;
      case 5: G2_ST(StW(s, base, o + 20u, QuietBits(LdW(base, src + 16u)))); break;
      case 6: G2_ST(StW(s, base, o + 24u, LdW(base, src + 20u))); break;
      case 7: G2_ST(StW(s, base, o + 28u, QuietBits(LdW(base, src + 24u)))); break;
      case 8: G2_ST(StW(s, base, o + 32u, LdW(base, src + 28u))); break;
      case 9: G2_ST(StW(s, base, o + 36u, QuietBits(LdW(base, src + 32u)))); break;
      case 10: G2_ST(StW(s, base, o + 40u, QuietBits(LdW(base, src + 36u)))); break;
      case 11: G2_ST(StW(s, base, o + 44u, QuietBits(LdW(base, src + 40u)))); break;
      default: G2_ST(StW(s, base, o + 48u, QuietBits(LdW(base, src + 44u)))); break;
    }
  }
  ctx.r3.s64 = i64(sp1) + 80;
  G2_CALL(C::__imp__sub_82915B10(ctx, base, s));
  {
    const u32 vb = LdW(base, LdW(base, o) + 4u) + o;
    ctx.r5.s64 = i64(sp1) + 80;
    ctx.r4.s64 = i64(self) + 4;
    ctx.fpscr.disableFlushMode();
    ctx.f1.f64 = double(REX_LOAD_D_F32(vb, 88));
  }
  G2_CALL(C::sub_829179F0(ctx, base, s));
  {
    const u32 vb = LdW(base, LdW(base, o) + 4u) + o;
    ctx.r4.s64 = i64(sp1) + 80;
    ctx.r3.u64 = u64(LdW(base, LdW(base, o) + 4u)) + self;
    (void)vb;
  }
  G2_CALL(C::sub_82915FF0(ctx, base, s));
  G2_LEAVE();
  return true;
}
}
// sub_82917E20: constructor body of the effect parameter object (this, r4 = a flag): with the flag the vtable 0x82246340 is stored and sub_82916E20 (this+52) runs; then the virtual base's vtable word
// (0x82245380) is stored at this + (vtable word 1), word this+4 = -10000, this+8 = 0, this+24 = -10000, this+32 = -10000 and the singles this+12 = 0.0, +16 = 1.0, +20 = 0.5, +28 = 0.02, +36 = 0.04,
// +40 / +44 = 100.0, +48 = 5000.0 (constants of the image, quieted as lfs / stfs do); returns this.
namespace n_82917E20 {

#if PGR4_SDK_AUDIO_G2_OFF || defined(PGR4_SDK_AUDIO_G2_OFF_82917E20)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 flag = ctx.r4.u32;
  G2_ENTER(112);
  const u32 o = u32(self);
  G2_ST(StWs(s, base, sp1 + 80u, 0));
  if (flag != 0u) {
    ctx.r3.s64 = i64(self) + 52;
    G2_ST(StW(s, base, o, 0x82246340u));
    G2_CALL(C::sub_82916E20(ctx, base, s));
  }
  const u32 vb = LdW(base, LdW(base, o) + 4u);
  const u32 f13 = REX_RO_CFG_U32(0x82258A0C, 0x0u, LdW(base, 0x82258A0Cu));
  const u32 f12 = REX_RO_CFG_U32(0x82258A24, 0x3F800000u, LdW(base, 0x82258A24u));
  ctx.r3.u64 = self;
  G2_ST(StW(s, base, vb + o, 0x82245380u));
  G2_ST(StW(s, base, o + 12u, QuietBits(f13)));
  G2_ST(StW(s, base, o + 16u, QuietBits(f12)));
  G2_ST(StW(s, base, o + 4u, 0xFFFFD8F0u));
  G2_ST(StW(s, base, o + 8u, 0));
  G2_ST(StW(s, base, o + 24u, 0xFFFFD8F0u));
  const u32 f11 = REX_RO_CFG_U32(0x82258A18, 0x3F000000u, LdW(base, 0x82258A18u));
  G2_ST(StW(s, base, o + 20u, QuietBits(f11)));
  G2_ST(StW(s, base, o + 32u, 0xFFFFD8F0u));
  const u32 f10 = REX_RO_CFG_U32(0x8200117C, 0x3CA3D70Au, LdW(base, 0x8200117Cu));
  G2_ST(StW(s, base, o + 28u, QuietBits(f10)));
  const u32 f9 = REX_RO_CFG_U32(0x8215BEAC, 0x3D23D70Au, LdW(base, 0x8215BEACu));
  G2_ST(StW(s, base, o + 36u, QuietBits(f9)));
  const u32 f0 = REX_RO_CFG_U32(0x8218CE54, 0x42C80000u, LdW(base, 0x8218CE54u));
  G2_ST(StW(s, base, o + 40u, QuietBits(f0)));
  G2_ST(StW(s, base, o + 44u, QuietBits(f0)));
  const u32 f8 = REX_RO_CFG_U32(0x8215B45C, 0x459C4000u, LdW(base, 0x8215B45Cu));
  G2_ST(StW(s, base, o + 48u, QuietBits(f8)));
  G2_LEAVE();
  return true;
}
}

}  // namespace pgr4_sdk_audio_g2

namespace n_82918FD0 = pgr4_sdk_audio_g2::n_82918FD0;
namespace n_82918FD8 = pgr4_sdk_audio_g2::n_82918FD8;
namespace n_82918FE0 = pgr4_sdk_audio_g2::n_82918FE0;
namespace n_82918FE8 = pgr4_sdk_audio_g2::n_82918FE8;
namespace n_829191C8 = pgr4_sdk_audio_g2::n_829191C8;
namespace n_829191D0 = pgr4_sdk_audio_g2::n_829191D0;
namespace n_82919B08 = pgr4_sdk_audio_g2::n_82919B08;
namespace n_82919B10 = pgr4_sdk_audio_g2::n_82919B10;
namespace n_82919B18 = pgr4_sdk_audio_g2::n_82919B18;
namespace n_82919B20 = pgr4_sdk_audio_g2::n_82919B20;
namespace n_82919B28 = pgr4_sdk_audio_g2::n_82919B28;
namespace n_82919B30 = pgr4_sdk_audio_g2::n_82919B30;
namespace n_82919B38 = pgr4_sdk_audio_g2::n_82919B38;
namespace n_82919B40 = pgr4_sdk_audio_g2::n_82919B40;
namespace n_82919B48 = pgr4_sdk_audio_g2::n_82919B48;
namespace n_82919B50 = pgr4_sdk_audio_g2::n_82919B50;
namespace n_82919B58 = pgr4_sdk_audio_g2::n_82919B58;
namespace n_8291AB80 = pgr4_sdk_audio_g2::n_8291AB80;
namespace n_8291AB88 = pgr4_sdk_audio_g2::n_8291AB88;
namespace n_8291AB90 = pgr4_sdk_audio_g2::n_8291AB90;
namespace n_8291AB98 = pgr4_sdk_audio_g2::n_8291AB98;
namespace n_8291B840 = pgr4_sdk_audio_g2::n_8291B840;
namespace n_8291B848 = pgr4_sdk_audio_g2::n_8291B848;
namespace n_8291B850 = pgr4_sdk_audio_g2::n_8291B850;
namespace n_8291B858 = pgr4_sdk_audio_g2::n_8291B858;
namespace n_8291B860 = pgr4_sdk_audio_g2::n_8291B860;
namespace n_8291BCF0 = pgr4_sdk_audio_g2::n_8291BCF0;
namespace n_8291BCF8 = pgr4_sdk_audio_g2::n_8291BCF8;
namespace n_8291BD00 = pgr4_sdk_audio_g2::n_8291BD00;
namespace n_8291BD08 = pgr4_sdk_audio_g2::n_8291BD08;
namespace n_8291BD10 = pgr4_sdk_audio_g2::n_8291BD10;
namespace n_8291BD18 = pgr4_sdk_audio_g2::n_8291BD18;
namespace n_8291BD20 = pgr4_sdk_audio_g2::n_8291BD20;
namespace n_8291BD28 = pgr4_sdk_audio_g2::n_8291BD28;
namespace n_8291BD30 = pgr4_sdk_audio_g2::n_8291BD30;
namespace n_8291BD38 = pgr4_sdk_audio_g2::n_8291BD38;
namespace n_8291BD40 = pgr4_sdk_audio_g2::n_8291BD40;
namespace n_8291BD48 = pgr4_sdk_audio_g2::n_8291BD48;
namespace n_8291BD50 = pgr4_sdk_audio_g2::n_8291BD50;
namespace n_8291BD58 = pgr4_sdk_audio_g2::n_8291BD58;
namespace n_8291BD60 = pgr4_sdk_audio_g2::n_8291BD60;
namespace n_8291BD68 = pgr4_sdk_audio_g2::n_8291BD68;
namespace n_8291BD70 = pgr4_sdk_audio_g2::n_8291BD70;
namespace n_8291C080 = pgr4_sdk_audio_g2::n_8291C080;
namespace n_8291C088 = pgr4_sdk_audio_g2::n_8291C088;
namespace n_82918FF0 = pgr4_sdk_audio_g2::n_82918FF0;
namespace n_82919008 = pgr4_sdk_audio_g2::n_82919008;
namespace n_82919150 = pgr4_sdk_audio_g2::n_82919150;
namespace n_82919C50 = pgr4_sdk_audio_g2::n_82919C50;
namespace n_8291C068 = pgr4_sdk_audio_g2::n_8291C068;
namespace n_8291B868 = pgr4_sdk_audio_g2::n_8291B868;
namespace n_8291B878 = pgr4_sdk_audio_g2::n_8291B878;
namespace n_8291B8D0 = pgr4_sdk_audio_g2::n_8291B8D0;
namespace n_8291B8E0 = pgr4_sdk_audio_g2::n_8291B8E0;
namespace n_8291B950 = pgr4_sdk_audio_g2::n_8291B950;
namespace n_82918BD0 = pgr4_sdk_audio_g2::n_82918BD0;
namespace n_82918CA0 = pgr4_sdk_audio_g2::n_82918CA0;
namespace n_82917EF8 = pgr4_sdk_audio_g2::n_82917EF8;
namespace n_82917F38 = pgr4_sdk_audio_g2::n_82917F38;
namespace n_82918060 = pgr4_sdk_audio_g2::n_82918060;
namespace n_8291B960 = pgr4_sdk_audio_g2::n_8291B960;
namespace n_8291B900 = pgr4_sdk_audio_g2::n_8291B900;
namespace n_8291B888 = pgr4_sdk_audio_g2::n_8291B888;
namespace n_8291B9B8 = pgr4_sdk_audio_g2::n_8291B9B8;
namespace n_8291CB50 = pgr4_sdk_audio_g2::n_8291CB50;
namespace n_8291CF08 = pgr4_sdk_audio_g2::n_8291CF08;
namespace n_8291BA18 = pgr4_sdk_audio_g2::n_8291BA18;
namespace n_8291BBF0 = pgr4_sdk_audio_g2::n_8291BBF0;
namespace n_8291BD78 = pgr4_sdk_audio_g2::n_8291BD78;
namespace n_8291CFE8 = pgr4_sdk_audio_g2::n_8291CFE8;
namespace n_82919250 = pgr4_sdk_audio_g2::n_82919250;
namespace n_82919348 = pgr4_sdk_audio_g2::n_82919348;
namespace n_829194A8 = pgr4_sdk_audio_g2::n_829194A8;
namespace n_82917F50 = pgr4_sdk_audio_g2::n_82917F50;
namespace n_82917FB8 = pgr4_sdk_audio_g2::n_82917FB8;
namespace n_82918430 = pgr4_sdk_audio_g2::n_82918430;
namespace n_82918D60 = pgr4_sdk_audio_g2::n_82918D60;
namespace n_82918DD8 = pgr4_sdk_audio_g2::n_82918DD8;
namespace n_82918E68 = pgr4_sdk_audio_g2::n_82918E68;
namespace n_82918F28 = pgr4_sdk_audio_g2::n_82918F28;
namespace n_82919028 = pgr4_sdk_audio_g2::n_82919028;
namespace n_829190F8 = pgr4_sdk_audio_g2::n_829190F8;
namespace n_82919080 = pgr4_sdk_audio_g2::n_82919080;
namespace n_82919160 = pgr4_sdk_audio_g2::n_82919160;
namespace n_829191D8 = pgr4_sdk_audio_g2::n_829191D8;
namespace n_82919208 = pgr4_sdk_audio_g2::n_82919208;
namespace n_829180D0 = pgr4_sdk_audio_g2::n_829180D0;
namespace n_829184D0 = pgr4_sdk_audio_g2::n_829184D0;
namespace n_82918798 = pgr4_sdk_audio_g2::n_82918798;
namespace n_82918A08 = pgr4_sdk_audio_g2::n_82918A08;
namespace n_829197E0 = pgr4_sdk_audio_g2::n_829197E0;
namespace n_829198E0 = pgr4_sdk_audio_g2::n_829198E0;
namespace n_82919A30 = pgr4_sdk_audio_g2::n_82919A30;
namespace n_82919B60 = pgr4_sdk_audio_g2::n_82919B60;
namespace n_8291BE48 = pgr4_sdk_audio_g2::n_8291BE48;
namespace n_8291BF38 = pgr4_sdk_audio_g2::n_8291BF38;
namespace n_8291C090 = pgr4_sdk_audio_g2::n_8291C090;
namespace n_8291C8C0 = pgr4_sdk_audio_g2::n_8291C8C0;
namespace n_8291B790 = pgr4_sdk_audio_g2::n_8291B790;
namespace n_8291BAD8 = pgr4_sdk_audio_g2::n_8291BAD8;
namespace n_8291CBC0 = pgr4_sdk_audio_g2::n_8291CBC0;
namespace n_8291CF50 = pgr4_sdk_audio_g2::n_8291CF50;
namespace n_8291D0A0 = pgr4_sdk_audio_g2::n_8291D0A0;
namespace n_8291DCB0 = pgr4_sdk_audio_g2::n_8291DCB0;
namespace n_8291DD80 = pgr4_sdk_audio_g2::n_8291DD80;
namespace n_8291CC48 = pgr4_sdk_audio_g2::n_8291CC48;
namespace n_8291C930 = pgr4_sdk_audio_g2::n_8291C930;
namespace n_8291CDC8 = pgr4_sdk_audio_g2::n_8291CDC8;
namespace n_8291D180 = pgr4_sdk_audio_g2::n_8291D180;
namespace n_8291D338 = pgr4_sdk_audio_g2::n_8291D338;
namespace n_8291D420 = pgr4_sdk_audio_g2::n_8291D420;
namespace n_8291DB98 = pgr4_sdk_audio_g2::n_8291DB98;
namespace n_8291CA48 = pgr4_sdk_audio_g2::n_8291CA48;
namespace n_8291DDB0 = pgr4_sdk_audio_g2::n_8291DDB0;
namespace n_8291A7E8 = pgr4_sdk_audio_g2::n_8291A7E8;
namespace n_8291A9A0 = pgr4_sdk_audio_g2::n_8291A9A0;
namespace n_8291A560 = pgr4_sdk_audio_g2::n_8291A560;
namespace n_829179F0 = pgr4_sdk_audio_g2::n_829179F0;
namespace n_82917CC8 = pgr4_sdk_audio_g2::n_82917CC8;
namespace n_82917E20 = pgr4_sdk_audio_g2::n_82917E20;

}  // namespace banjo::hand
