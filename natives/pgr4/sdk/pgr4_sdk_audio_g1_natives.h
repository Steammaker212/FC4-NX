// Project Gotham Racing 4 (XDK 2.0.6132, title 4D5307F9): hand-written natives of the XAudio library's glue code (slice G1, 0x8290E2C0
// to 0x82916000: accessors and setters, the zlib inflate routines the library carries, the COM-style object constructors,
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
// Kill switches, all default on: -DPGR4_SDK_AUDIO_G1_OFF=1 (every native here) or -DPGR4_SDK_AUDIO_G1_OFF_<ADDRESS>=1.
#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <rex/ppc/diet_ops.h>

#include <rex/ppc/context.h>
#include <simde/x86/sse2.h>
#include "cpu/banjo_hot_common.h"

#ifndef PGR4_SDK_AUDIO_G1_OFF
#define PGR4_SDK_AUDIO_G1_OFF 0
#endif

#ifdef PGR4_CALL_VIRTUAL
#define G1_CALL_VIRTUAL(fn) PGR4_CALL_VIRTUAL(fn)
#else
#define G1_CALL_VIRTUAL(fn) REX_CALL_INDIRECT_FUNC(fn)
#endif

namespace banjo::hand {

namespace pgr4_sdk_audio_g1 {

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

#define G1_ST(call) do { if (!(call)) [[unlikely]] return true; } while (0)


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

#define G1_ENTER(N) \
  const u32 sp0 = ctx.r1.u32, sp1 = sp0 - (N); \
  { bool ok_ = true; REX_CHAIN_STORE(ok_ = StWs(s, base, sp1, sp0)); if (!ok_) [[unlikely]] return true; } \
  ctx.r1.u32 = sp1
#define G1_LEAVE() ctx.r1.u32 = sp0
#define G1_CALL(x) do { x; if (s.Stopped()) [[unlikely]] return true; } while (0)
#define G1_VCALL(t) do { if (s.Open()) [[unlikely]] return true; G1_CALL_VIRTUAL(t); } while (0)

constexpr u64 kEFail = 0xFFFFFFFF80004005ull;      // lis r3,-32768; ori r3,r3,16389
constexpr u64 kENotImpl = 0xFFFFFFFF80004001ull;   // ... 16385
constexpr u64 kEAbort = 0xFFFFFFFF80004004ull;     // ... 16388
constexpr u64 kEInvalidArg = 0xFFFFFFFF80070057ull;  // lis r3,-32761; ori r3,r3,87 (sign-extended)
constexpr u64 kEOutOfMemory = 0xFFFFFFFF8007000Eull; // ... 14
constexpr u64 kEAccessDenied = 0xFFFFFFFF80070005ull; // lis r3,-32761; ori r3,r3,5

// A constant-size memcpy / memset call as the generated code makes it: REX_MEMCPY_CONST copies inline when it can (and writes the stack slot r1-8
// the original's memcpy saves r3 in), else makes the call. A guarded (Logged) run ends before it (the inline copy is not recorded).
#define G1_MEMCPY_CONST(n, call) do { if (s.Open()) [[unlikely]] return true; REX_MEMCPY_CONST(n, call); if (s.Stopped()) [[unlikely]] return true; } while (0)
// ---------------------------------------------------------------------------------------------------------------------
// Accessors, setters and small leaves (no calls).
// ---------------------------------------------------------------------------------------------------------------------

// sub_8290E34C: an empty method (blr).
namespace n_8290E34C {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_8290E34C)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict, u8*, S&) { if (kOff) return false; return true; }
}

// sub_8290E350: GetField8: *out = this+8; returns S_OK (0).
namespace n_8290E350 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_8290E350)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 v = LdW(base, ctx.r3.u32 + 8u);
  G1_ST(StW(s, base, ctx.r4.u32, v));
  ctx.r3.u64 = 0;
  return true;
}
}

// sub_8290E2C0 / 82912180: a descriptor fill: out->b0 = kind (6), out->h2 = value (3750 / 0); returns 0.
namespace n_8290E2C0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_8290E2C0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 d = ctx.r4.u32;
  ctx.r3.u64 = 0;
  G1_ST(StB(s, base, d, 6));
  G1_ST(StH(s, base, d + 2u, 3750));
  return true;
}
}
namespace n_82912180 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82912180)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 d = ctx.r4.u32;
  ctx.r3.u64 = 0;
  G1_ST(StB(s, base, d, 6));
  G1_ST(StH(s, base, d + 2u, 0));
  return true;
}
}
// sub_82911DB0: the same with kind 2, value 0.
namespace n_82911DB0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911DB0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 d = ctx.r4.u32;
  ctx.r3.u64 = 0;
  G1_ST(StB(s, base, d, 2));
  G1_ST(StH(s, base, d + 2u, 0));
  return true;
}
}

// sub_8290FF90: *out = 0x4BAB0 (a state size, 309,936); returns 0.
namespace n_8290FF90 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_8290FF90)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.u64 = 0;
  G1_ST(StW(s, base, ctx.r4.u32, 0x4BAB0u));
  return true;
}
}
// sub_82911E38: *out = 28; returns 0.
namespace n_82911E38 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911E38)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.u64 = 0;
  G1_ST(StW(s, base, ctx.r4.u32, 28));
  return true;
}
}
// sub_82911DC8: returns E_NOTIMPL (0x80004001).
namespace n_82911DC8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911DC8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8*, S&) {
  if (kOff) return false;
  ctx.r3.u64 = kENotImpl;
  return true;
}
}

// sub_82912198: *out = word at this+12; returns 0.   sub_829121A8 / 82913258: *out = byte at this+26 / this+156; returns 0.
namespace n_82912198 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82912198)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 v = LdW(base, ctx.r3.u32 + 12u);
  ctx.r3.u64 = 0;
  G1_ST(StW(s, base, ctx.r4.u32, v));
  return true;
}
}
namespace n_829121A8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829121A8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 v = LdB(base, ctx.r3.u32 + 26u);
  ctx.r3.u64 = 0;
  G1_ST(StB(s, base, ctx.r4.u32, v));
  return true;
}
}
namespace n_82913258 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913258)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 v = LdB(base, ctx.r3.u32 + 156u);
  ctx.r3.u64 = 0;
  G1_ST(StB(s, base, ctx.r4.u32, v));
  return true;
}
}
// sub_829121B8: byte at this+26 = value; returns 0.
namespace n_829121B8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829121B8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32, v = ctx.r4.u32;
  ctx.r3.u64 = 0;
  G1_ST(StB(s, base, o + 26u, v));
  return true;
}
}
// sub_829121E0: *out = this (r3 unchanged).
namespace n_829121E0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829121E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G1_ST(StW(s, base, ctx.r4.u32, ctx.r3.u32));
  return true;
}
}

// sub_829133C0 / 82913470: *out = float at this+96 / this+100 (lfs then stfs: a signalling NaN comes out quiet); returns 0.
namespace n_829133C0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829133C0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 w = LdW(base, ctx.r3.u32 + 96u);
  ctx.r3.u64 = 0;
  G1_ST(StW(s, base, ctx.r4.u32, QuietBits(w)));
  return true;
}
}
namespace n_82913470 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913470)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 w = LdW(base, ctx.r3.u32 + 100u);
  ctx.r3.u64 = 0;
  G1_ST(StW(s, base, ctx.r4.u32, QuietBits(w)));
  return true;
}
}
// sub_829133D0 / 82913480: float at this+96 / this+100 = f1 (stfs: REX_STORE_D_F32ANY_C); returns 0.
namespace n_829133D0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829133D0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 a = ctx.r3.u32 + 96u;
  ctx.r3.u64 = 0;
  if (!s.Note(a, 4)) [[unlikely]] return true;
  REX_STORE_D_F32ANY(a, 0, ctx.f1.f64);
  ::banjo::hot::Card(base, a, 1);
  return true;
}
}
namespace n_82913480 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913480)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 a = ctx.r3.u32 + 100u;
  ctx.r3.u64 = 0;
  if (!s.Note(a, 4)) [[unlikely]] return true;
  REX_STORE_D_F32ANY(a, 0, ctx.f1.f64);
  ::banjo::hot::Card(base, a, 1);
  return true;
}
}

// sub_829157A0: this->vtable = 0x82245350 (the base class's vtable).
namespace n_829157A0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829157A0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G1_ST(StW(s, base, ctx.r3.u32, 0x82245350u));
  return true;
}
}
// sub_82915FD0: this->word100 = value.
namespace n_82915FD0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915FD0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G1_ST(StW(s, base, ctx.r3.u32 + 100u, ctx.r4.u32));
  return true;
}
}
// sub_82915FD8: this->float92 = f1 * 0.01f (the constant is the float at 0x82258A4C; fmuls then stfs).
namespace n_82915FD8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915FD8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.fpscr.disableFlushMode();
  const double k = double(std::bit_cast<float>(LdW(base, 0x82258A4Cu)));
  const double p = REX_FMULS_L(ctx.f1.f64, k);
  const u32 a = ctx.r3.u32 + 92u;
  if (!s.Note(a, 4)) [[unlikely]] return true;
  REX_STORE_D_F32BE(a, 0, p);
  ::banjo::hot::Card(base, a, 1);
  return true;
}
}

// sub_82915570: *out = this ? this + 8 : 0 (an interface pointer from an object pointer); r3 unchanged.
namespace n_82915570 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915570)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  G1_ST(StW(s, base, ctx.r4.u32, o != 0 ? o + 8u : 0u));
  return true;
}
}

// sub_82915400 / 82915428: the three words at this+20, +24 and this+28 to out[0..2]; returns 0. 82915428 takes an interface
// pointer (this - 8, null stays null). 82915400's stores are the stack-out kind (no store card).
namespace n_82915400 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915400)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32, d = ctx.r4.u32;
  ctx.r3.u64 = 0;
  const u32 w0 = LdW(base, o + 20u);
  G1_ST(StWs(s, base, d, w0));
  const u32 w1 = LdW(base, o + 24u);
  G1_ST(StWs(s, base, d + 4u, w1));
  const u32 w2 = LdW(base, o + 28u);
  G1_ST(StWs(s, base, d + 8u, w2));
  return true;
}
}
namespace n_82915428 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915428)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 i = ctx.r3.u32, d = ctx.r4.u32;
  const u32 o = i != 0 ? i - 8u : 0u;
  ctx.r3.u64 = 0;
  const u32 w0 = LdW(base, o + 20u);
  G1_ST(StW(s, base, d, w0));
  const u32 w1 = LdW(base, o + 24u);
  G1_ST(StW(s, base, d + 4u, w1));
  const u32 w2 = LdW(base, o + 28u);
  G1_ST(StW(s, base, d + 8u, w2));
  return true;
}
}

// sub_82912E58: *out = 12 * max(byte this+8, byte at *(this+12)) + 28 (the second byte only if the pointer at +12 is not null); returns 0.
namespace n_82912E58 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82912E58)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  u32 m = LdB(base, o + 8u);
  const u32 p = LdW(base, o + 12u);
  if (p != 0) {
    const u32 c = LdB(base, p);
    if (!(m > c)) m = c;
  }
  ctx.r3.u64 = 0;
  G1_ST(StW(s, base, ctx.r4.u32, 12u * m + 28u));
  return true;
}
}

// sub_82913490: the byte distance of a list node from its anchor: node = this (r4 == 0) or *(this+8) + r4; the link is
// word 0 (r5 != 0) or word 4; r3 = link - *(this+8), or 0 when the link is this itself. (64-bit subtract as the original.)
namespace n_82913490 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913490)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S&) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  u64 n;
  if (ctx.r4.u32 != 0) n = u64(LdW(base, o + 8u)) + ctx.r4.u64; else n = ctx.r3.u64;
  const u32 link = LdW(base, u32(n) + (ctx.r5.s32 != 0 ? 0u : 4u));
  if (o == link) { ctx.r3.u64 = 0; return true; }
  ctx.r3.u64 = u64(link) - u64(LdW(base, o + 8u));
  return true;
}
}

// sub_82911E78: a base class constructor: count 1 at +8, vtable words at +0 / +4, +12 = word at (r4 + 4), +16 / +20 = 0.
namespace n_82911E78 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911E78)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  G1_ST(StW(s, base, o + 8u, 1));
  G1_ST(StW(s, base, o + 4u, 0x82245364u));
  const u32 v = LdW(base, ctx.r4.u32 + 4u);
  G1_ST(StW(s, base, o + 12u, v));
  G1_ST(StW(s, base, o, 0x822453FCu));
  G1_ST(StW(s, base, o + 4u, 0x822453E0u));
  G1_ST(StW(s, base, o + 16u, 0));
  G1_ST(StW(s, base, o + 20u, 0));
  return true;
}
}

// sub_82912A60: vtable words: +0 = 0x82245448, +4 = 0x82245428, then +4 = 0x82245350.
namespace n_82912A60 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82912A60)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  G1_ST(StW(s, base, o, 0x82245448u));
  G1_ST(StW(s, base, o + 4u, 0x82245428u));
  G1_ST(StW(s, base, o + 4u, 0x82245350u));
  return true;
}
}

// sub_82911A98: resets the vtable words of an object with an embedded second object at +16 (a destructor's first part):
// +0 = 0x822453C0, +4 = 0x822453A4; the second object's virtual-base word (the vtable at +16, its word 1) addresses
// +16 + that offset: = 0x82245380; +208 = 0x82245614; +4 = 0x82245350.
namespace n_82911A98 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911A98)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  G1_ST(StW(s, base, o, 0x822453C0u));
  G1_ST(StW(s, base, o + 4u, 0x822453A4u));
  const u32 vt = LdW(base, o + 16u);
  const u32 off = LdW(base, vt + 4u);
  G1_ST(StW(s, base, off + (o + 68u) - 52u, 0x82245380u));
  G1_ST(StW(s, base, o + 16u + 192u, 0x82245614u));
  G1_ST(StW(s, base, o + 4u, 0x82245350u));
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// Leaves over the 96-byte entry array (obj + 8 holds the array, index in r4), size computations, tables, delay-line fills.
// ---------------------------------------------------------------------------------------------------------------------

// [a, a + n) is one stretch of host memory (no wrap round 4 GB, not across the physical-view boundary). n >= 1.
[[gnu::always_inline]] inline bool Straight(u32 a, u64 n) {
  if (u64(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(u32(a + n - 1u));
}
// The store cards of `count` consecutive stores of `size` bytes from `a`: each store marks the page of its first byte.
[[gnu::always_inline]] inline void CardStores(u8* base, u32 a, u32 count, u32 size) {
  if (!count) return;
#if !defined(BLUR_CARD_RUN_ALL_PAGES)
  const u32 first = a >> 12, last = (a + (count - 1) * size) >> 12;
  for (u32 p = first; p <= last; ++p) ::banjo::hot::CardPage(base, p);   // each page a store starts in, as the stores' own marks
#else
  ::banjo::hot::Card(base, a, (count - 1) * size + 1);
#endif
}

// The delay-line preload (sub_82915CF8 / 82915D60 / ...): r3 = a ring buffer object whose float at +4 is the fill value;
// 8 * N floats from +8 are set to it (N iterations of 8 lfs / stfs from +4, each store carded), then word 0 = 0 (the ring
// position). N = 2048, 64, 16, 256, 32, 128, 512. Declines a ring that is not one stretch of memory.
template <u32 N, class S>
[[gnu::always_inline]] inline bool DelayFill(PPCContext& __restrict ctx, u8* base, S& s) {
  const u32 o = ctx.r3.u32;
  if (!Straight(o + 8u, 32ull * N)) [[unlikely]] return false;
  const u32 q = QuietBits(LdW(base, o + 4u));  // the stores never reach +4: the same word every time
  if (!s.Note(o + 8u, 32u * N)) [[unlikely]] return true;
  u8* const p = ::banjo::hot::Raw(base, o + 8u);
  const u32 b = __builtin_bswap32(q);
  for (u32 i = 0; i < 8u * N; ++i) std::memcpy(p + 4u * i, &b, 4);
  CardStores(base, o + 8u, 8u * N, 4u);
  G1_ST(StW(s, base, o, 0));
  return true;
}
namespace n_82915CF8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915CF8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<2048>(ctx, base, s); }
}
namespace n_82915D60 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915D60)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<64>(ctx, base, s); }
}
namespace n_82915DC8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915DC8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<16>(ctx, base, s); }
}
namespace n_82915E30 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915E30)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<256>(ctx, base, s); }
}
namespace n_82915E98 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915E98)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<32>(ctx, base, s); }
}
namespace n_82915F00 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915F00)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<128>(ctx, base, s); }
}
namespace n_82915F68 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915F68)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<512>(ctx, base, s); }
}

// sub_82915B10: default effect parameters: a block of words and floats stored at this+0..80 (the floats are lfs / stfs copies
// of four constants of the image at 0x8224562C..38).
namespace n_82915B10 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915B10)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  const u32 f12 = QuietBits(LdW(base, 0x8224562Cu)), f11 = QuietBits(LdW(base, 0x82245634u));
  G1_ST(StW(s, base, o + 52u, f12));
  G1_ST(StW(s, base, o + 0u, 5));
  G1_ST(StW(s, base, o + 72u, f11));
  G1_ST(StW(s, base, o + 4u, 5));
  G1_ST(StW(s, base, o + 8u, 6));
  const u32 f0 = QuietBits(LdW(base, 0x82245630u));
  const u32 f13 = QuietBits(LdW(base, 0x82245638u));
  G1_ST(StW(s, base, o + 56u, f0));
  G1_ST(StW(s, base, o + 12u, 6));
  G1_ST(StW(s, base, o + 60u, f0));
  G1_ST(StW(s, base, o + 48u, 5));
  G1_ST(StW(s, base, o + 64u, f0));
  G1_ST(StW(s, base, o + 68u, f0));
  G1_ST(StW(s, base, o + 24u, 8));
  G1_ST(StW(s, base, o + 76u, f13));
  G1_ST(StW(s, base, o + 28u, 8));
  G1_ST(StW(s, base, o + 80u, f13));
  G1_ST(StW(s, base, o + 32u, 8));
  G1_ST(StW(s, base, o + 36u, 4));
  G1_ST(StW(s, base, o + 40u, 8));
  G1_ST(StW(s, base, o + 44u, 4));
  return true;
}
}

// sub_82914608: the size of a context array: r3 = n contexts, r4 = the format records (12 bytes each: word, byte at +8 ...):
// (n * 96 + 143) & ~127 + the sum of 2 * ((word + 128) * byte) (64-bit sum of 32-bit terms, as the original's add).
namespace n_82914608 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914608)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S&) {
  if (kOff) return false;
  const u32 n = ctx.r3.u32;
  if (n > (1u << 20)) [[unlikely]] return false;  // the original would run 4 billion iterations
  const u32 base0 = (Rlwinm(n * 3u, 5, 0, 26) + 143u) & ~127u;
  u64 sum = 0;
  u32 p = ctx.r4.u32 + 8u;
  for (u32 i = n; i != 0; --i) {
    const u32 w = LdW(base, p - 4u) + 128u;
    const u32 b = LdB(base, p);
    sum += u64((w * b) << 1);
    p += 12u;
  }
  ctx.r3.u64 = sum + u64(base0);
  return true;
}
}

// sub_829146D8: r3 = (word at this+4 >> 18) & 1.
namespace n_829146D8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829146D8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S&) {
  if (kOff) return false;
  ctx.r3.u64 = (LdW(base, ctx.r3.u32 + 4u) >> 18) & 1u;
  return true;
}
}

// sub_829147C0: does entry r4 of the array use the key r5? flags bit 17 (of this+4) picks the descriptor: set = the entry
// itself, clear = the descriptor the entry points to (+64); its bits 20 / 21 enable the keys at entry +84 / +88.
namespace n_829147C0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829147C0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S&) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  const u32 flags = LdW(base, o + 4u);
  const u32 e = EntAddr(base, o, ctx.r4.u32);
  const u32 d = (flags & 0x20000u) != 0 ? LdW(base, e) : LdW(base, LdW(base, e + 64u));
  const u32 t = (d >> 20) & 3u;
  u64 r = 0;
  if ((t & 1u) != 0 && LdW(base, e + 84u) == ctx.r5.u32) r = 1;
  else if ((t & 2u) != 0 && LdW(base, e + 88u) == ctx.r5.u32) r = 1;
  ctx.r3.u64 = r;
  return true;
}
}

// sub_82914840: r3 = ((descriptor word & 0x300000) != 0x300000).  sub_82914890: r3 = (((descriptor word >> 20) & 3) == 0).
namespace n_82914840 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914840)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S&) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  const u32 flags = LdW(base, o + 4u);
  const u32 e = EntAddr(base, o, ctx.r4.u32);
  const u32 d = (flags & 0x20000u) != 0 ? LdW(base, e) : LdW(base, LdW(base, e + 64u));
  ctx.r3.u64 = ((d & 0x300000u) != 0x300000u) ? 1u : 0u;
  return true;
}
}
namespace n_82914890 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914890)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S&) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  const u32 flags = LdW(base, o + 4u);
  const u32 e = EntAddr(base, o, ctx.r4.u32);
  const u32 d = (flags & 0x20000u) != 0 ? LdW(base, e) : LdW(base, LdW(base, e + 64u));
  ctx.r3.u64 = (((d >> 20) & 3u) == 0) ? 1u : 0u;
  return true;
}
}

// sub_82914D30 / 82914D68: r3 = (word at +8 / +12 of the descriptor >> 26) & 31 (descriptor: bit 17 clear = through entry +64).
namespace n_82914D30 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914D30)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S&) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  const u32 flags = LdW(base, o + 4u);
  u32 e = EntAddr(base, o, ctx.r4.u32);
  if ((flags & 0x20000u) == 0) e = LdW(base, e + 64u);
  ctx.r3.u64 = (LdW(base, e + 8u) >> 26) & 31u;
  return true;
}
}
namespace n_82914D68 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914D68)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S&) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  const u32 flags = LdW(base, o + 4u);
  u32 e = EntAddr(base, o, ctx.r4.u32);
  if ((flags & 0x20000u) == 0) e = LdW(base, e + 64u);
  ctx.r3.u64 = (LdW(base, e + 12u) >> 26) & 31u;
  return true;
}
}
// sub_82914E18: r3 = (descriptor word >> 12) & 255.
namespace n_82914E18 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914E18)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S&) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  const u32 flags = LdW(base, o + 4u);
  const u32 e = EntAddr(base, o, ctx.r4.u32);
  const u32 d = (flags & 0x20000u) != 0 ? LdW(base, e) : LdW(base, LdW(base, e + 64u));
  ctx.r3.u64 = (d >> 12) & 0xFFu;
  return true;
}
}
// sub_82914E58: r3 = word at entry + 76.
namespace n_82914E58 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914E58)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S&) {
  if (kOff) return false;
  ctx.r3.u64 = LdW(base, EntAddr(base, ctx.r3.u32, ctx.r4.u32) + 76u);
  return true;
}
}

// sub_82914E78: GetFormat(this, idx, out): the descriptor (as above): bits 20 / 21 clear: out = {0, 0, 0}, else out[0] = word
// of the object at 84 + 4 * (descriptor word16 >> 31), out[1] = descriptor word8 & 0x3FFFFFF, out[2] = byte4 & 7. Returns 0.
// The stores are the stack-out kind (no store card).
namespace n_82914E78 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914E78)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32, out = ctx.r5.u32;
  const u32 flags = LdW(base, o + 4u);
  u32 e = EntAddr(base, o, ctx.r4.u32);
  const u32 ent = e;
  if ((flags & 0x20000u) == 0) e = LdW(base, e + 64u);
  ctx.r3.u64 = 0;
  if ((LdW(base, e) & 0x300000u) == 0) {
    G1_ST(StWs(s, base, out, 0));
    G1_ST(StWs(s, base, out + 4u, 0));
    G1_ST(StWs(s, base, out + 8u, 0));
    return true;
  }
  (void)ent;
  const u32 k = (LdW(base, e + 16u) >> 31) + 21u;
  const u32 w0 = LdW(base, (k << 2) + ent);
  G1_ST(StWs(s, base, out, w0));
  const u32 w1 = LdW(base, e + 8u) & 0x3FFFFFFu;
  G1_ST(StWs(s, base, out + 4u, w1));
  const u32 w2 = LdB(base, e + 4u) & 7u;
  G1_ST(StWs(s, base, out + 8u, w2));
  return true;
}
}

// sub_82914F00: SetFields(this, idx, r5, r6): entry word8 = (word8 & 0xFC000000) | (r5 & 0x3FFFFFF); entry word4 bits 24..26 =
// r6's low three bits (<< 24). (r3 = 0 is a dead definition.)
namespace n_82914F00 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914F00)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 e = EntAddr(base, ctx.r3.u32, ctx.r4.u32);
  REX_DEAD_DEF(r3, ctx.r3.s64 = 0);
  const u32 w8 = LdW(base, e + 8u), w4 = LdW(base, e + 4u);
  const u32 n5 = (w8 & 0xFC000000u) | (ctx.r5.u32 & 0x03FFFFFFu);
  const u32 n4 = ((ctx.r6.u32 << 24) & 0x07000000u) | (w4 & 0xF8FFFFFFu);
  G1_ST(StW(s, base, e + 8u, n5));
  G1_ST(StW(s, base, e + 4u, n4));
  return true;
}
}

// sub_82914F38: r3 = 0 for r3 == 32767, else 32 + ((r3 >> 11) & 0x7FFF).
namespace n_82914F38 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914F38)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8*, S&) {
  if (kOff) return false;
  const u32 v = ctx.r3.u32;
  if (v == 32767u) { ctx.r3.u64 = 0; return true; }
  ctx.r3.u64 = u64((v >> 11) & 0x7FFFu) + 32u;
  return true;
}
}

// sub_829156C8: the size of a frame record: *out = 36 when this+0 byte != 0, else 36 + 4 * (32 + channels(byte at +5) *
// (256 / (48000 / rate))) (the second divisor as a halfword product); returns 0. A zero rate or quotient traps in the original:
// declined. The store is the stack-out kind (no store card).
namespace n_829156C8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829156C8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  u32 r11 = 0;
  if (LdB(base, o) == 0) {
    const u32 rate = LdW(base, o + 8u);
    const u32 ch = LdB(base, o + 5u);
    if (rate == 0) [[unlikely]] return false;
    const u32 q1 = 48000u / rate;
    if (q1 == 0) [[unlikely]] return false;
    const u32 q2 = (256u / q1) & 0xFFFFu;
    r11 = (q2 * ch + 32u) << 2;
  }
  r11 += 36u;
  ctx.r3.u64 = 0;
  G1_ST(StWs(s, base, ctx.r4.u32, r11));
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// Ring-buffer positions of the 96-byte contexts, the dcbz clear, the channel layout table.
// ---------------------------------------------------------------------------------------------------------------------

// sub_829148E8: bytes (in sample units) between the context's read position and its write position: the descriptor d (the
// entry for flags bit 17, else the descriptor behind entry +64): word4 bit 31 set: a = d.w0 bits 27..31, k = d.w36 & 31:
// a >= k ? a - k : (d.w0 bits 22..26) - k + a; clear: d.w0 bits 22..26; then ((that << 8) - h82) >> (1 + word4 bit 29).
namespace n_829148E8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829148E8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S&) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  const u32 flags = LdW(base, o + 4u);
  const u32 e = EntAddr(base, o, ctx.r4.u32);
  const u32 d = (flags & 0x20000u) != 0 ? e : LdW(base, e + 64u);
  const u32 w4 = LdW(base, d + 4u);
  u32 v;
  if ((w4 & 0x80000000u) != 0) {
    const u32 w0 = LdW(base, d + 0u), w36 = LdW(base, d + 36u);
    const u32 a = (w0 >> 27) & 31u, k = w36 & 31u;
    if (a < k) v = ((w0 >> 22) & 31u) - k + a; else v = a - k;
  } else {
    v = (LdW(base, d + 0u) >> 22) & 31u;
  }
  const u32 h = LdH(base, e + 82u);
  const u32 diff = (v << 8) - h;
  ctx.r3.u64 = diff >> (((w4 >> 29) & 1u) + 1u);
  return true;
}
}

// sub_82914B28: GetWritePosition(this, idx, out): *out = ((w36 & 31) << 8) + w68 + h82 (the card-marked store comes first), then
// r3 = the bytes left in the ring ((n << 8) + (256 - h82 when h82 != 0)) >> (1 + word4 bit 29), n by the positions in word0.
namespace n_82914B28 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914B28)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 e = EntAddr(base, ctx.r3.u32, ctx.r4.u32);
  const u32 w36 = LdW(base, e + 36u), w68 = LdW(base, e + 68u), h = LdH(base, e + 82u);
  G1_ST(StW(s, base, ctx.r5.u32, ((w36 & 31u) << 8) + w68 + h));
  const u32 w0 = LdW(base, e), w4 = LdW(base, e + 4u);
  u32 k = LdW(base, e + 36u) & 31u;
  const u32 a = (w0 >> 27) & 31u, b = (w0 >> 22) & 31u;
  u32 flag = (w4 >> 31) & 1u;
  u32 pre = 0;
  if (h != 0) { pre = 256u - h; k += 1; flag = 1; }
  u32 n = 0;
  if (a > k) n = a - k;
  else if (a < k) n = b - k;
  else if ((flag & 0xFFu) == 0) n = b - k;
  ctx.r3.u64 = ((n << 8) + pre) >> (((w4 >> 29) & 1u) + 1u);
  return true;
}
}

// sub_82914BD0: Advance(this, idx, bytes): the read position (word0 bits 27..31) moves by (bytes >> (7 - word4 bit 29)) frames, wrapping
// at the size in word0 bits 22..26; sets word4 bit 31; r3 = 1, or 0 (and the position takes word8's low 26 bits) when the move is
// at least the size.
namespace n_82914BD0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914BD0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 e = EntAddr(base, ctx.r3.u32, ctx.r4.u32);
  const u32 w4 = LdW(base, e + 4u), w0 = LdW(base, e);
  const u32 x = ctx.r5.u32 >> (7u - ((w4 >> 29) & 1u));
  const u32 b = (w0 >> 22) & 31u;
  u32 v;
  u64 r3;
  if (x >= b) {
    v = LdW(base, e + 8u) & 0x03FFFFFFu;
    r3 = 0;
  } else {
    v = ((w0 >> 27) & 31u) - x + b;
    if (!(v < b)) v -= b;
    r3 = 1;
  }
  ctx.r3.u64 = r3;
  G1_ST(StW(s, base, e + 4u, w4 | 0x80000000u));
  G1_ST(StW(s, base, e, (w0 & 0x07FFFFFFu) | ((v << 27) & 0xF8000000u)));
  return true;
}
}

// sub_82914DA0: SetDescriptor(this, idx, rec): e.w0 = (rec.b10 << 12) | (e.w0 & 0xFFF00FFF); e.w4 bits 18..19 = rec.b8, bits 12..14 =
// rec.b9; e.w12 low 26 bits = rec.w0; e.w16 top 6 bits = rec.w4 low 26 bits... (the original's loads and stores in its order).
namespace n_82914DA0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914DA0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 rec = ctx.r5.u32;
  const u32 b10 = LdB(base, rec + 10u);
  const u32 e = EntAddr(base, ctx.r3.u32, ctx.r4.u32);
  ctx.r3.u64 = 0;
  const u32 w0 = LdW(base, e);
  u32 w4 = LdW(base, e + 4u);
  const u32 w12 = LdW(base, e + 12u), w16 = LdW(base, e + 16u);
  G1_ST(StW(s, base, e, (b10 << 12) | (w0 & 0xFFF00FFFu)));
  const u32 b8 = LdB(base, rec + 8u);
  w4 = ((b8 << 12) & 0x3000u) | (w4 & ~0x3000u);
  G1_ST(StW(s, base, e + 4u, w4));
  const u32 b9 = LdB(base, rec + 9u);
  w4 = ((b9 << 17) & 0xE0000u) | (w4 & ~0xE0000u);
  G1_ST(StW(s, base, e + 4u, w4));
  const u32 r0 = LdW(base, rec);
  G1_ST(StW(s, base, e + 12u, (r0 & 0x03FFFFFFu) | (w12 & 0xFC000000u)));
  const u32 r4 = LdW(base, rec + 4u);
  G1_ST(StW(s, base, e + 16u, (w16 & 0xFC000000u) | (r4 & 0x03FFFFFFu)));
  return true;
}
}

// sub_82914C58: ResetContext(this, idx): clears the ring (dcbz128 over (word4 bit 29 + 1) * 256 bytes at the pointer in e+72, the
// loop's counters kept in the stack words r1-16 / -12 / -8 / -4 exactly as the original keeps them), then fixes up the fields
// (positions zeroed, word4 bit 31 set, masks), returns 0.
namespace n_82914C58 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914C58)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 sp = ctx.r1.u32;
  const u32 e = EntAddr(base, ctx.r3.u32, ctx.r4.u32);
  G1_ST(StWs(s, base, sp - 16u, 0));
  u32 r8 = ((LdW(base, e + 4u) >> 29) & 1u) + 1u;
  G1_ST(StWs(s, base, sp - 12u, e));
  r8 <<= 8;
  G1_ST(StWs(s, base, sp - 4u, e));
  G1_ST(StWs(s, base, sp - 8u, r8));
  u32 r11 = e;
  u32 r10 = e;
  if (r8 != 0) {
    u32 r9 = 0;
    do {
      r11 = LdW(base, r11 + 72u);
      const u32 ea = (r9 + r11) & ~127u;
      if (!s.Note(ea, 128)) [[unlikely]] return true;
      ::banjo::hot::Card(base, ea, 1);
      REX_DCBZ128(ea);
      r11 = LdW(base, sp - 16u);
      r9 = r11 + 128u;
      r11 = LdW(base, sp - 8u);
      const bool more = r9 < r11;
      r11 = LdW(base, sp - 12u);
      G1_ST(StWs(s, base, sp - 16u, r9));
      if (!more) break;
    } while (true);
    r10 = LdW(base, sp - 4u);
  }
  const u32 w16 = LdW(base, r10 + 16u);
  u32 w4 = LdW(base, r10 + 4u);
  ctx.r3.u64 = 0;
  const u32 n16 = w16 & 0x7FFFFFFFu;
  const u32 w0 = LdW(base, r10);
  const u32 w12 = LdW(base, r10 + 12u);
  u32 w36 = LdW(base, r10 + 36u);
  u32 n0 = w0 & 0x07FFF000u;
  w4 = 0x80000000u | (w4 & 0x7FFFF000u);
  n0 &= 0xFFCFFFFFu;
  w36 &= 0xFFFFFFE0u;
  const u32 n12 = w12 & 0x03FFFFFFu;
  G1_ST(StW(s, base, r10 + 20u, 0));
  G1_ST(StW(s, base, r10 + 24u, 0));
  G1_ST(StW(s, base, r10 + 16u, n16));
  G1_ST(StW(s, base, r11 + 84u, 0));
  G1_ST(StW(s, base, r11 + 88u, 0));
  G1_ST(StW(s, base, r11 + 76u, 0));
  G1_ST(StW(s, base, r10, n0));
  G1_ST(StW(s, base, r10 + 36u, w36));
  G1_ST(StW(s, base, r10 + 4u, w4));
  G1_ST(StH(s, base, r11 + 82u, 0));
  G1_ST(StW(s, base, r10 + 8u, 0));
  G1_ST(StW(s, base, r10 + 12u, n12));
  return true;
}
}

// sub_829157B0: the channel layout lookup: r3 / r4 = input / output channel counts (bytes, 1..6): on a match writes the layout
// record {byte kind, word table pointer} at r5 and returns r5, else 0. Table base 0x82245564 (+48, +96, +144).
namespace n_829157B0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829157B0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 a = ctx.r3.u32 & 0xFFu, b = ctx.r4.u32 & 0xFFu, rec = ctx.r5.u32;
  constexpr u32 T = 0x82245564u;
  auto put = [&](u32 kind, u32 tab) -> bool {
    ctx.r3.u64 = rec;
    if (!StB(s, base, rec, kind)) return false;
    if (!StW(s, base, rec + 4u, tab)) return false;
    return true;
  };
  auto fail = [&]() { ctx.r3.u64 = 0; return true; };
  if (a == 0 || b == 0) return fail();
  if (a == b) {
    if (a > 6) return fail();
    G1_ST(put(ctx.r3.u32, T + 48u));
    return true;
  }
  if (b == 1) {
    if (a > 6) return fail();
    G1_ST(put(ctx.r3.u32, T + 96u));
    return true;
  }
  if (a == 1) {
    if (b == 2 || b == 4 || b == 6) { G1_ST(put(2, T)); return true; }
    return fail();
  }
  if (a == 2) {
    if (b == 4 || b == 6) { G1_ST(put(2, T + 48u)); return true; }
    return fail();
  }
  if (a == 4 && b == 6) { G1_ST(put(4, T + 144u)); return true; }
  return fail();
}
}

// sub_82914978: Write(this, idx, bytes, out): out = the write position of the context (((w36 & 31) << 8) + w68 + h82), then
// the byte count (bytes << (1 + word4 bit 29)) is taken into the ring: first up to the end of the 256-byte block (the halfword
// h82 counts what is already in it), then whole blocks while the ring (word0 bits 27..31 read position, bits 22..26 size,
// w36 & 31 the write cursor) has room, the rest into the block halfword; the consumed bytes (>> shift) are added to the word
// at entry + 76 and returned.
namespace n_82914978 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914978)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  const u32 off = ctx.r4.u32 * 96u;
  const u32 e = LdW(base, o + 8u) + off;
  const u32 w36 = LdW(base, e + 36u), w68 = LdW(base, e + 68u), h = LdH(base, e + 82u);
  G1_ST(StW(s, base, ctx.r6.u32, ((w36 & 31u) << 8) + w68 + h));
  u32 r10 = ctx.r5.u32 << (((LdW(base, e + 4u) >> 29) & 1u) + 1u);
  u32 r31 = 0;
  if (h != 0) {
    const u32 r8 = 256u - h;
    if (r10 < r8) {
      r31 = r10;
      G1_ST(StH(s, base, LdW(base, o + 8u) + off + 82u, r10 + h));
      r10 = 0;
    } else {
      r31 = r8;
      r10 -= r8;
      G1_ST(StH(s, base, LdW(base, o + 8u) + off + 82u, 0));
      const u32 w0 = LdW(base, e);
      u32 w36b = LdW(base, e + 36u);
      const u32 sz = (w0 >> 22) & 31u;
      u32 r9 = (w36b & 31u) + 1u;
      if (!(r9 < sz)) r9 = 0;
      const u32 w4 = LdW(base, e + 4u);
      w36b = (w36b & ~31u) | (r9 & 31u);
      G1_ST(StW(s, base, e + 36u, w36b));
      G1_ST(StW(s, base, e + 4u, w4 | 0x80000000u));
      if (r9 == 0) r10 = 0;
    }
  }
  const u32 w36c = LdW(base, e + 36u);
  u32 r8 = (r10 >> 8) & 0xFFFFFFu;
  const u32 w0 = LdW(base, e);
  const u32 r30 = r10 & 0xFFu;
  const u32 cur = w36c & 31u;
  const u32 rd = (w0 >> 27) & 31u;
  u32 r9 = 0;
  if (rd > cur) r9 = rd - cur;
  else if (rd < cur || (LdW(base, e + 4u) & 0x80000000u) == 0) r9 = ((w0 >> 22) & 31u) - cur;
  if (r8 != 0) {
    if (!(r8 < r9)) r8 = r9;
    r10 = cur + r8;
    r31 += r8 << 8;
    r9 -= r8;
    if (!(r10 < ((w0 >> 22) & 31u))) r10 = 0;
    const u32 w4 = LdW(base, e + 4u);
    G1_ST(StW(s, base, e + 36u, (w36c & ~31u) | (r10 & 31u)));
    G1_ST(StW(s, base, e + 4u, w4 | 0x80000000u));
  }
  if (r30 != 0 && r9 != 0) {
    r31 += r30;
    G1_ST(StH(s, base, LdW(base, o + 8u) + off + 82u, r30));
  }
  const u32 w4d = LdW(base, e + 4u);
  const u32 e2 = off + LdW(base, o + 8u);
  const u32 r3 = r31 >> (((w4d >> 29) & 1u) + 1u);
  ctx.r3.u64 = r3;
  const u32 t = LdW(base, e2 + 76u);
  G1_ST(StW(s, base, e2 + 76u, t + r3));
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// The XMA context table: functions that read / write the hardware registers at 0x7FEA1800.. through the MMIO forms
// (REX_MM_LOAD_* / REX_MM_STORE_*_C of the generated code: an address in 0x7F000000..0x7FFFFFFF goes to the MMIO handler).
// A guarded (Logged) run ends before an MMIO access it cannot take back.
// ---------------------------------------------------------------------------------------------------------------------
template <class S> [[gnu::always_inline]] inline bool MmLd32(S& s, u8* base, u32 a, u32& out) {
  if (REX_IS_MMIO_ADDR(a)) { if (s.Open()) [[unlikely]] return false; }
  out = u32(REX_MM_LOAD_U32(a));
  return true;
}
template <class S> [[gnu::always_inline]] inline bool MmLd16(S& s, u8* base, u32 a, u32& out) {
  if (REX_IS_MMIO_ADDR(a)) { if (s.Open()) [[unlikely]] return false; }
  out = u32(REX_MM_LOAD_U16(a));
  return true;
}
template <class S> [[gnu::always_inline]] inline bool MmSt32(S& s, u8* base, u32 a, u32 v) {
  if (REX_IS_MMIO_ADDR(a)) { if (s.Open()) [[unlikely]] return false; }
  else if (!s.Note(a, 4)) [[unlikely]] return false;
  REX_MM_STORE_U32_C(a, v);
  return true;
}
#define G1_MM(call) do { if (!(call)) [[unlikely]] return true; } while (0)

// A 16-byte vector store at (ea & ~15) with its card (lvx128 / stvx128 are byte-swapped copies of the 16 bytes).
[[gnu::always_inline]] inline void LdV(u8* base, u32 ea, u8 (&v)[16]) { std::memcpy(v, ::banjo::hot::Raw(base, ea & ~0xFu), 16); }
template <class S> [[gnu::always_inline]] inline bool StV(S& s, u8* base, u32 ea, const u8 (&v)[16]) {
  ea &= ~0xFu;
  if (!s.Note(ea, 16)) [[unlikely]] return false;
  std::memcpy(::banjo::hot::Raw(base, ea), v, 16);
  ::banjo::hot::Card(base, ea, 1);
  return true;
}

// sub_82914398: library start: the word at the register 0x7FEA1800 (MMIO load, byte-reversed) goes to 0x82CAD210.
namespace n_82914398 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914398)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict, u8* base, S& s) {
  if (kOff) return false;
  u32 v;
  if (!MmLd32(s, base, 0x7FEA1800u, v)) return true;
  G1_ST(StWs(s, base, 0x82CAD210u, __builtin_bswap32(v)));
  return true;
}
}

// sub_82915028 / 829152C0 (its last third): for each context (count at this+0, entries of 96 bytes at *(this+8), a halfword at +80 =
// the hardware slot): the register REG + 4 * (slot >> 5) gets bit (slot & 31) (stwbrx of 1 << bit: MMIO store with its card),
// then eieio. The count is read again after each store. false = the guarded run ended at an MMIO access.
template <u32 REG, class S>
[[gnu::always_inline]] inline bool KickAll(u8* base, S& s, u32 o, u32 count) {
  u32 off = 0;
  for (u32 i = 0; i < count; ) {
    const u32 h = LdH(base, LdW(base, o + 8u) + off + 80u);
    const u32 a = ((h >> 5) + REG) << 2;
    const u32 v = 1u << (h & 31u);
    if (!MmSt32(s, base, a, __builtin_bswap32(v))) return false;
    REX_GUEST_EIEIO();
    count = LdW(base, o);
    ++i;
    off += 96u;
  }
  return true;
}
namespace n_82915028 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915028)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  const u32 w4 = LdW(base, o + 4u);
  u32 r11 = w4;
  if ((w4 & 0x30000u) == 0) {
    const u32 count = LdW(base, o);
    if (count > 4096u) [[unlikely]] return false;
    if (!KickAll<0x1FFA8690u>(base, s, o, count)) return true;
    r11 = LdW(base, o + 4u);
  }
  ctx.r3.u64 = 0;
  G1_ST(StW(s, base, o + 4u, r11 | 0x10000u));
  return true;
}
}

// sub_829152C0: ReleaseContexts(this): (1) the first loop's dcbf cache flushes (no code in the build), (2) flags bit 17 set and count
// != 0: for each entry, the 48 bytes at the entry (lvx128 at +16 / +32 / +0) are copied to the block at entry +64 (stvx128 at
// +0 / +16 / +32, store cards), (3) KickAll over the register 0x7FEA1940, (4) flags &= ~0x30000; returns 0.
namespace n_829152C0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829152C0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  const u32 count = LdW(base, o);
  if (count > 4096u) [[unlikely]] return false;
  if ((LdW(base, o + 4u) & 0x20000u) != 0 && count != 0) {
    u32 off = 0, i = 0;
    do {
      const u32 e = LdW(base, o + 8u) + off;
      off += 96u;
      ++i;
      const u32 p = LdW(base, e + 64u);
      u8 v0[16], v13[16], v12[16];
      LdV(base, e + 16u, v0);
      LdV(base, e + 32u, v13);
      LdV(base, e, v12);
      G1_ST(StV(s, base, p, v12));
      G1_ST(StV(s, base, p + 16u, v0));
      G1_ST(StV(s, base, p + 32u, v13));
    } while (i < LdW(base, o));
  }
  const u32 c2 = LdW(base, o);
  if (c2 != 0) { if (!KickAll<0x1FFA8650u>(base, s, o, c2)) return true; }
  const u32 w4 = LdW(base, o + 4u);
  ctx.r3.u64 = 0;
  G1_ST(StW(s, base, o + 4u, w4 & 0xFFFCFFFFu));
  return true;
}
}

// sub_82915170: AcquireContexts(this): flags bit 17 set: returns 1 at once. Else reads the register 0x7FEA1818 (byte-reversed) and
// looks for an entry whose halfword at +80 (MMIO load) equals it xor 512: found: returns 0. Otherwise, for each entry: the 48 bytes
// of the block at entry +64 are copied into the entry (+0 / +16 / +32), and by the descriptor word (bits 20 / 21 of entry +0)
// the words +20 / +0 (bit 20 clear) and +24 / +4 (bit 21 clear) are cleared through MMIO stores, +84 / +88 zeroed; word +16 loses
// its top bit when both bits are clear; flags |= 0x20000; returns 1.
namespace n_82915170 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915170)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  if ((LdW(base, o + 4u) & 0x20000u) == 0) {
    const u32 count = LdW(base, o);
    if (count > 4096u) [[unlikely]] return false;
    u32 reg;
    if (!MmLd32(s, base, 0x7FEA1818u, reg)) return true;
    const u32 key = __builtin_bswap32(reg) ^ 512u;
    if (count != 0) {
      u32 p = LdW(base, o + 8u) + 80u, i = 0;
      for (;;) {
        u32 h;
        if (!MmLd16(s, base, p, h)) return true;
        if (h == key) { ctx.r3.u64 = 0; return true; }
        const u32 c = LdW(base, o);
        ++i;
        p += 96u;
        if (!(i < c)) break;
      }
      u32 off = 0;
      i = 0;
      do {
        const u32 e = LdW(base, o + 8u) + off;
        u32 ptr;
        if (!MmLd32(s, base, e + 64u, ptr)) return true;
        u8 v0[16], v13[16], v12[16];
        LdV(base, ptr + 16u, v0);
        LdV(base, ptr + 32u, v13);
        LdV(base, ptr, v12);
        G1_ST(StV(s, base, e, v12));
        u32 w0;
        if (!MmLd32(s, base, e, w0)) return true;
        G1_ST(StV(s, base, e + 16u, v0));
        const u32 t = (w0 >> 20) & 3u;
        G1_ST(StV(s, base, e + 32u, v13));
        if ((t & 1u) == 0) {
          G1_MM(MmSt32(s, base, e + 20u, 0));
          G1_MM(MmSt32(s, base, e, w0 & 0xFFFFF000u));
          G1_ST(StW(s, base, LdW(base, o + 8u) + off + 84u, 0));
        }
        if ((t & 2u) == 0) {
          u32 w4;
          if (!MmLd32(s, base, e + 4u, w4)) return true;
          G1_MM(MmSt32(s, base, e + 24u, 0));
          G1_MM(MmSt32(s, base, e + 4u, w4 & 0xFFFFF000u));
          G1_ST(StW(s, base, LdW(base, o + 8u) + off + 88u, 0));
        }
        if (t == 0) {
          const u32 w = LdW(base, e + 16u);
          G1_ST(StW(s, base, e + 16u, w & 0x7FFFFFFFu));
        }
        ++i;
        off += 96u;
      } while (i < LdW(base, o));
    }
    G1_ST(StW(s, base, o + 4u, LdW(base, o + 4u) | 0x20000u));
  }
  ctx.r3.u64 = 1;
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// Natives that make calls: adjustor thunks and tail glue, constructors / destructors, small glue. C = the tree's Calls struct
// (C::sub_X, C::__imp__sub_X, C::__imp__<kernel import>), spelled as the original's statements spell them.
// ---------------------------------------------------------------------------------------------------------------------

// An adjustor thunk: r3 += DELTA, then a tail call.
#define G1_TAIL_ADD(DELTA, CALLEE) \
  template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { \
    if (kOff) return false; \
    ctx.r3.s64 = ctx.r3.s64 + (DELTA); \
    C::CALLEE(ctx, base, s); \
    return true; \
  }
namespace n_82911800 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911800)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_TAIL_ADD(-4, __imp__sub_82911A98)
}
namespace n_82911DA8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911DA8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_TAIL_ADD(-4, __imp__sub_82911E48)
}
namespace n_82912130 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82912130)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_TAIL_ADD(-4, sub_82912A60)
}
namespace n_82913250 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913250)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_TAIL_ADD(-12, __imp__sub_82913A40)
}
// sub_82913268: a plain tail call to sub_82917FB8.
namespace n_82913268 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913268)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  C::sub_82917FB8(ctx, base, s);
  return true;
}
}
// sub_82914D... glue: r3 = r4, r4 = r5 (the XDK allocator's glue to the C runtime's entry points 8230C270 / 8230BD20).
namespace n_82915AF0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915AF0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.u64 = ctx.r4.u64; ctx.r4.u64 = ctx.r5.u64;
  C::__imp__sub_8230C270(ctx, base, s);
  return true;
}
}
namespace n_82915B00 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915B00)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.u64 = ctx.r4.u64; ctx.r4.u64 = ctx.r5.u64;
  C::__imp__sub_8230BD20(ctx, base, s);
  return true;
}
}
// sub_829142D0: r4 = 0, tail call sub_82914178.
namespace n_829142D0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829142D0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r4.s64 = 0;
  C::sub_82914178(ctx, base, s);
  return true;
}
}
// sub_829156B0: r3 = this ? this - 8 : 0 (an interface pointer to its object), tail call sub_82915588.
namespace n_829156B0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829156B0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  if (ctx.r3.u32 != 0) ctx.r3.s64 = ctx.r3.s64 - 8; else ctx.r3.s64 = 0;
  C::sub_82915588(ctx, base, s);
  return true;
}
}
// sub_82913198 / 829131C0: dispatch by the kind byte at this+8: 0..3 and 4 go to two routines, else E_NOTIMPL.
namespace n_82913198 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913198)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 k = LdB(base, ctx.r3.u32 + 8u);
  if (k <= 3u) { C::sub_8291C068(ctx, base, s); return true; }
  if (k == 4u) { C::sub_82919C50(ctx, base, s); return true; }
  ctx.r3.u64 = kENotImpl;
  return true;
}
}
namespace n_829131C0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829131C0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 k = LdB(base, ctx.r3.u32 + 8u);
  if (k <= 3u) { C::__imp__sub_8291C8C0(ctx, base, s); return true; }
  if (k == 4u) { C::sub_8291B790(ctx, base, s); return true; }
  ctx.r3.u64 = kENotImpl;
  return true;
}
}

// ---- deleting destructors: the original's frame is 96 bytes; the free is sub_82915B00(heap 0x82CAD22C, ptr, tag 0x61820000) ----
#define G1_FREE_IF(flagexpr, ptr) \
  if ((flagexpr) & 1u) { \
    REX_DEAD_DEF(r3, ctx.r3.s64 = -2100625408 + -11732); \
    ctx.r5.s64 = 1635909632; \
    ctx.r4.u64 = (ptr); \
    G1_CALL(C::__imp__sub_82915B00(ctx, base, s)); \
  }
// sub_8290FF38: vtable = 0x82245350; deleting form frees this.
namespace n_8290FF38 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_8290FF38)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 flag = ctx.r4.u32;
  G1_ENTER(96);
  G1_ST(StW(s, base, u32(self), 0x82245350u));
  G1_FREE_IF(flag, self);
  ctx.r3.u64 = self;
  G1_LEAVE();
  return true;
}
}
// sub_82911788: this - 192 is the object: its virtual-base slot (vtable word 1 of the subobject at +0) gets 0x82245380, +192 gets 0x82245614.
namespace n_82911788 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911788)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 obj = ctx.r3.u64 - 192u;
  const u32 flag = ctx.r4.u32;
  G1_ENTER(96);
  const u32 o = u32(obj);
  const u32 vt = LdW(base, o);
  const u32 off = LdW(base, vt + 4u);
  G1_ST(StW(s, base, off + o, 0x82245380u));
  G1_ST(StW(s, base, o + 192u, 0x82245614u));
  G1_FREE_IF(flag, obj);
  ctx.r3.u64 = obj;
  G1_LEAVE();
  return true;
}
}
// sub_82911970: the same for this - 52 (+52 = 0x82245614).
namespace n_82911970 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911970)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 obj = ctx.r3.u64 - 52u;
  const u32 flag = ctx.r4.u32;
  G1_ENTER(96);
  const u32 o = u32(obj);
  const u32 vt = LdW(base, o);
  const u32 off = LdW(base, vt + 4u);
  G1_ST(StW(s, base, off + o, 0x82245380u));
  G1_ST(StW(s, base, o + 52u, 0x82245614u));
  G1_FREE_IF(flag, obj);
  ctx.r3.u64 = obj;
  G1_LEAVE();
  return true;
}
}
// sub_82915A98: vtable = 0x82245614; deleting form frees this.
namespace n_82915A98 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915A98)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 flag = ctx.r4.u32;
  G1_ENTER(96);
  G1_ST(StW(s, base, u32(self), 0x82245614u));
  G1_FREE_IF(flag, self);
  ctx.r3.u64 = self;
  G1_LEAVE();
  return true;
}
}
// sub_82913A40: deleting destructor of the object with the embedded part at +12: vtables 0x822454E8 / 0x82245488 stored, the part's
// destructor sub_82917F38(this + 12), then vtable = 0x82245350 and the free.
namespace n_82913A40 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913A40)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 flag = ctx.r4.u32;
  G1_ENTER(112);
  const u32 o = u32(self);
  G1_ST(StW(s, base, o, 0x822454E8u));
  G1_ST(StW(s, base, o + 12u, 0x82245488u));
  ctx.r3.s64 = ctx.r3.s64 + 12;
  G1_CALL(C::__imp__sub_82917F38(ctx, base, s));
  G1_ST(StW(s, base, o, 0x82245350u));
  G1_FREE_IF(flag, self);
  ctx.r3.u64 = self;
  G1_LEAVE();
  return true;
}
}
// sub_829134D8: the destructor without the free (the callee's result stays in r3).
namespace n_829134D8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829134D8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  G1_ENTER(96);
  G1_ST(StW(s, base, o, 0x822454E8u));
  G1_ST(StW(s, base, o + 12u, 0x82245488u));
  ctx.r3.s64 = i64(o) + 12;
  G1_CALL(C::__imp__sub_82917F38(ctx, base, s));
  G1_ST(StW(s, base, o, 0x82245350u));
  G1_LEAVE();
  return true;
}
}
// sub_829131E8: a constructor: vtable 0x82245364, count 1, word8 = *(r4 + 4), the part at +12 constructed by sub_82917EF8(this + 12),
// then the vtables 0x822454E8 / 0x82245488. Returns this (a dead definition).
namespace n_829131E8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829131E8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  G1_ENTER(96);
  ctx.r3.s64 = i64(o) + 12;
  G1_ST(StW(s, base, o, 0x82245364u));
  G1_ST(StW(s, base, o + 4u, 1));
  const u32 v = LdW(base, ctx.r4.u32 + 4u);
  G1_ST(StW(s, base, o + 8u, v));
  G1_CALL(C::__imp__sub_82917EF8(ctx, base, s));
  REX_DEAD_DEF(r3, ctx.r3.u64 = o);
  G1_ST(StW(s, base, o, 0x822454E8u));
  G1_ST(StW(s, base, o + 12u, 0x82245488u));
  G1_LEAVE();
  return true;
}
}
// sub_82911E48: this stays; sub_82911CF0(this) and returns this.
namespace n_82911E48 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911E48)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G1_ENTER(96);
  G1_CALL(C::sub_82911CF0(ctx, base, s));
  ctx.r3.u64 = self;
  G1_LEAVE();
  return true;
}
}
// sub_829119E8: constructor of the render-driver client object (this, r4 = the source: its word at +4 goes to this+12).
namespace n_829119E8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829119E8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  G1_ENTER(128);
  G1_ST(StW(s, base, o + 4u, 0x82245364u));
  G1_ST(StW(s, base, o + 8u, 1));
  const u32 v = LdW(base, ctx.r4.u32 + 4u);
  G1_ST(StW(s, base, o + 12u, v));
  G1_ST(StW(s, base, o, 0x822453C0u));
  G1_ST(StW(s, base, o + 4u, 0x822453A4u));
  G1_ST(StW(s, base, o + 16u, 0x8224539Cu));
  ctx.r3.s64 = i64(o) + 16 + 192;
  G1_CALL(C::sub_82916E20(ctx, base, s));
  ctx.r4.s64 = 0;
  ctx.r3.s64 = i64(o) + 16;
  G1_CALL(C::sub_82917E20(ctx, base, s));
  const u32 vt = LdW(base, o + 16u);
  const u32 off = LdW(base, vt + 4u);
  G1_ST(StW(s, base, off + (o + 16u), 0x82245398u));
  ctx.r3.s64 = i64(o) + 16 + 52;
  G1_CALL(C::__imp__sub_82915B10(ctx, base, s));
  ctx.r3.u64 = o;
  G1_ST(StD(s, base, o + 0x4BAA0u, 0));
  G1_ST(StD(s, base, o + 0x4BAA8u, 0));
  G1_LEAVE();
  return true;
}
}

// sub_82911BC8: SetRenderClient(this, callback): unregisters the old handle (this+24), registers {callback, this+12} (a record on the stack
// at r1 + 80) with the render driver; the handle is written to this+24. Returns the result.
namespace n_82911BC8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911BC8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32, cb = ctx.r4.u32;
  G1_ENTER(128);
  ctx.r3.u64 = 0;
  const u32 h = LdW(base, o + 24u);
  if (h != 0) {
    ctx.r3.u64 = h;
    G1_CALL(C::__imp__XAudioUnregisterRenderDriverClient(ctx, base, s));
    if (ctx.r3.s32 < 0) { G1_LEAVE(); return true; }
    G1_ST(StW(s, base, o + 24u, 0));
  }
  if (cb == 0) { G1_LEAVE(); return true; }
  const u32 w = LdW(base, o + 12u);
  ctx.r4.s64 = i64(o) + 24;
  ctx.r3.s64 = i64(sp1) + 80;
  G1_ST(StWs(s, base, sp1 + 80u, cb));
  G1_ST(StWs(s, base, sp1 + 84u, w));
  G1_CALL(C::__imp__XAudioRegisterRenderDriverClient(ctx, base, s));
  G1_LEAVE();
  return true;
}
}

// sub_82911CF0: a destructor part: vtables 0x822453FC / 0x822453E0, the word at 0x82CAE404 = 6144, the compare-and-swap of 0x82A65760
// (0 -> 6144), the render-driver registration (this+24) dropped when it exists and the call succeeds, vtable word 4 = 0x82245350.
namespace n_82911CF0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911CF0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  G1_ENTER(112);
  G1_ST(StW(s, base, o, 0x822453FCu));
  G1_ST(StW(s, base, o + 4u, 0x822453E0u));
  G1_ST(StWs(s, base, 0x82CAE404u, 6144));
  {
    constexpr u32 ea = 0x82A65760u;
    for (;;) {
      const u32 reserved = *reinterpret_cast<u32*>(REX_RAW_ADDR(ea));
      const s32 r8 = s32(__builtin_bswap32(reserved));
      if (r8 != 0) {
        if (!s.Note(ea, 4)) [[unlikely]] return true;
        (void)REX_GUEST_CAS_C(ea, reinterpret_cast<uint32_t*>(REX_RAW_ADDR(ea)), s32(reserved), __builtin_bswap32(r8));
        break;
      }
      if (!s.Note(ea, 4)) [[unlikely]] return true;
      if (REX_GUEST_CAS_C(ea, reinterpret_cast<uint32_t*>(REX_RAW_ADDR(ea)), s32(reserved), __builtin_bswap32(6144u))) break;
    }
  }
  const u32 h = LdW(base, o + 24u);
  ctx.r3.u64 = h;
  if (h != 0) {
    G1_CALL(C::__imp__XAudioUnregisterRenderDriverClient(ctx, base, s));
    if (ctx.r3.s32 >= 0) G1_ST(StW(s, base, o + 24u, 0));
  }
  G1_ST(StW(s, base, o + 4u, 0x82245350u));
  G1_LEAVE();
  return true;
}
}

// sub_82911C30: AppendBlock(this, src): the cursor word 0x82A65760: if it is not 6144, 6144 is added atomically (a compare-and-swap loop)
// and the old value r3 is the block's address: 0 stores the word at 0x82CAE404 to this+16 and ends; else this+20 counts consecutive
// blocks (r3 - this+16 == 6144: +1, else 1), this+16 = r3, and up to 14 consecutive blocks 6144 bytes are copied from *(src+8)
// (sub_828D7DB0(r3 = the block, src data, 6144)) followed by lwsync.
namespace n_82911C30 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911C30)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  G1_ENTER(96);
  constexpr u32 ea = 0x82A65760u;
  if (LdW(base, ea) != 6144u) {
    u32 old;
    for (;;) {
      const u32 reserved = *reinterpret_cast<u32*>(REX_RAW_ADDR(ea));
      old = __builtin_bswap32(reserved);
      if (!s.Note(ea, 4)) [[unlikely]] return true;
      if (REX_GUEST_CAS_C(ea, reinterpret_cast<uint32_t*>(REX_RAW_ADDR(ea)), s32(reserved), __builtin_bswap32(6144u + old))) break;
    }
    ctx.r3.u64 = old;
    if (old == 0) {
      const u32 w = LdW(base, 0x82CAE404u);
      G1_ST(StW(s, base, o + 16u, w));
      G1_LEAVE();
      return true;
    }
    u32 r10 = LdW(base, o + 16u);
    r10 = old - r10;
    if (r10 != 6144u) r10 = 1; else r10 = LdW(base, o + 20u) + 1u;
    G1_ST(StW(s, base, o + 20u, r10));
    G1_ST(StW(s, base, o + 16u, old));
    if (r10 > 14u) { G1_LEAVE(); return true; }
    ctx.r5.s64 = 6144;
    ctx.r4.u64 = LdW(base, ctx.r4.u32 + 8u);
    G1_CALL(C::sub_828D7DB0(ctx, base, s));
    REX_GUEST_LWSYNC();
  }
  G1_LEAVE();
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// Virtual dispatch: COM-style objects (vtable at +0, a second interface at +4 with its count at +8), factories, property
// dispatchers. Indirect calls (bctr / bctrl) are made with G1_VCALL at the original's point, the target read at that moment.
// ---------------------------------------------------------------------------------------------------------------------

// sub_8290E2D8: Release(this): the count at +4 is decremented (the stored word wraps, the returned register does not); at zero the
// object's vtable[3](this) (the destructor) runs and 0 is returned, else the new count (a 64-bit value, -1 for a count that was 0).
namespace n_8290E2D8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_8290E2D8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G1_ENTER(96);
  const i64 r11 = i64(LdW(base, u32(self) + 4u)) - 1;
  G1_ST(StW(s, base, u32(self) + 4u, u32(r11)));
  if (s32(r11) != 0) { ctx.r3.s64 = r11; G1_LEAVE(); return true; }
  const u32 fn = LdW(base, LdW(base, u32(self)) + 12u);
  G1_VCALL(fn);
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}
// sub_82912138: the same for the interface at this + 4 (the count is the word at this + 8, the destructor slot 3 of the interface).
namespace n_82912138 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82912138)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G1_ENTER(96);
  const u64 itf = self + 4u;
  const i64 r3 = i64(LdW(base, u32(itf) + 4u)) - 1;
  ctx.r3.s64 = r3;
  G1_ST(StW(s, base, u32(itf) + 4u, u32(r3)));
  if (s32(r3) != 0) { G1_LEAVE(); return true; }
  const u32 fn = LdW(base, LdW(base, u32(itf)) + 12u);
  ctx.r3.u64 = itf;
  G1_VCALL(fn);
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}
// sub_8290E330: if (this) this->vtable[0](this, 1) (the scalar-deleting destructor with the delete flag); r3 unchanged.
namespace n_8290E330 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_8290E330)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  if (ctx.r3.u32 == 0) return true;
  const u32 vt = LdW(base, ctx.r3.u32);
  ctx.r4.s64 = 1;
  const u32 fn = LdW(base, vt);
  G1_VCALL(fn);
  return true;
}
}
// sub_829153E0: from an interface pointer to the object (this - 8, null stays null): the object's vtable slot 1.
namespace n_829153E0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829153E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  if (ctx.r3.u32 == 0) [[unlikely]] return false;  // the original would read the vtable at address 0
  ctx.r3.s64 = ctx.r3.s64 - 8;
  const u32 vt = LdW(base, ctx.r3.u32);
  const u32 fn = LdW(base, vt + 4u);
  G1_VCALL(fn);
  return true;
}
}
// sub_82911BA8: the word at 0x82CAE404 = 0, then this->vtable[7](this, *(r4 + 8)) as a tail call.
namespace n_82911BA8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911BA8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G1_ST(StWs(s, base, 0x82CAE404u, 0));
  const u32 vt = LdW(base, ctx.r3.u32);
  ctx.r4.u64 = LdW(base, ctx.r4.u32 + 8u);
  const u32 fn = LdW(base, vt + 28u);
  G1_VCALL(fn);
  return true;
}
}
// sub_829121C8: this->vtable[14](this, r4, 0) as a tail call (r5 = 0).
namespace n_829121C8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829121C8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 vt = LdW(base, ctx.r3.u32);
  ctx.r5.s64 = 0;
  const u32 fn = LdW(base, vt + 56u);
  G1_VCALL(fn);
  return true;
}
}

// sub_82911FA0: SetProperty(this, kindA, kindB, in) with the kinds as bytes: (1,3) vtable[9](this, *in, *(in+4), in + 4); (0,2) vtable[7](this,
// &local) then *in = the local byte (when the call succeeded); (2,3) vtable[11](this, *in); else E_INVALIDARG.
namespace n_82911FA0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911FA0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 a = ctx.r4.u32 & 0xFFu, b = ctx.r5.u32 & 0xFFu;
  const u64 self = ctx.r3.u64, in = ctx.r6.u64;
  G1_ENTER(112);
  if (a == 1 && b == 3) {
    const u32 vt = LdW(base, u32(self));
    ctx.r6.s64 = i64(in) + 4;
    ctx.r5.u64 = LdW(base, u32(in) + 4u);
    ctx.r4.u64 = LdW(base, u32(in));
    const u32 fn = LdW(base, vt + 36u);
    G1_VCALL(fn);
    G1_LEAVE();
    return true;
  }
  if (a == 0 && b == 2) {
    const u32 vt = LdW(base, u32(self));
    ctx.r4.s64 = i64(sp1) + 80;
    const u32 fn = LdW(base, vt + 28u);
    G1_VCALL(fn);
    if (ctx.r3.s32 < 0) { G1_LEAVE(); return true; }
    G1_ST(StW(s, base, u32(in), LdB(base, sp1 + 80u)));
    G1_LEAVE();
    return true;
  }
  if (a == 2 && b == 3) {
    const u32 vt = LdW(base, u32(self));
    ctx.r4.u64 = LdW(base, u32(in));
    const u32 fn = LdW(base, vt + 44u);
    G1_VCALL(fn);
    G1_LEAVE();
    return true;
  }
  ctx.r3.u64 = kEInvalidArg;
  G1_LEAVE();
  return true;
}
}
// sub_829120A0: the same dispatch as a tail call: (1,3) slot 10 (r4 = *in), (0,2) slot 8 (r4 = byte *in), (2,3) slot 12 (r4 = *in).
namespace n_829120A0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829120A0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 a = ctx.r4.u32 & 0xFFu, b = ctx.r5.u32 & 0xFFu;
  if (a == 1 && b == 3) {
    const u32 vt = LdW(base, ctx.r3.u32);
    ctx.r4.u64 = LdW(base, ctx.r6.u32);
    const u32 fn = LdW(base, vt + 40u);
    G1_VCALL(fn);
    return true;
  }
  if (a == 0 && b == 2) {
    const u32 vt = LdW(base, ctx.r3.u32);
    ctx.r4.u64 = LdW(base, ctx.r6.u32) & 0xFFu;
    const u32 fn = LdW(base, vt + 32u);
    G1_VCALL(fn);
    return true;
  }
  if (a == 2 && b == 3) {
    const u32 vt = LdW(base, ctx.r3.u32);
    ctx.r4.u64 = LdW(base, ctx.r6.u32);
    const u32 fn = LdW(base, vt + 48u);
    G1_VCALL(fn);
    return true;
  }
  ctx.r3.u64 = kEInvalidArg;
  return true;
}
}

// sub_82912FA8 / 829130A0: property dispatch through the sub-object at this+12 (r3 += 12): kinds (2,3) with the size word at in+4 = 56 / 60:
// slot 13 (82912FA8: r4 = *in, r5 = 0 or r4 + 56) / slot 14 (829130A0: r4 = *in, r5 = 0 or the byte at r4 + 56); (0,1) / (1,1) / (3,1):
// 82912FA8 slots 15 / 17 / 19 (r4 = in), 829130A0 slots 16 / 18 / 20 (f1 = the float *in); else E_INVALIDARG. Tail calls.
namespace n_82912FA8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82912FA8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 a = ctx.r4.u32 & 0xFFu, b = ctx.r5.u32 & 0xFFu;
  const u64 self = ctx.r3.u64;
  ctx.r4.u64 = ctx.r6.u64;
  u32 slot = 0;
  if (a == 2 && b == 3) {
    const u32 size = LdW(base, ctx.r4.u32 + 4u);
    if (size == 56) {
      ctx.r3.s64 = i64(self) + 12;
      const u32 vt = LdW(base, u32(self) + 12u);
      ctx.r4.u64 = LdW(base, ctx.r4.u32);
      ctx.r5.s64 = 0;
      slot = vt + 52u;
    } else if (size == 60) {
      ctx.r3.s64 = i64(self) + 12;
      const u32 vt = LdW(base, u32(self) + 12u);
      ctx.r4.u64 = LdW(base, ctx.r4.u32);
      ctx.r5.s64 = ctx.r4.s64 + 56;
      slot = vt + 52u;
    } else { ctx.r3.u64 = kEInvalidArg; return true; }
  } else if (a == 0 && b == 1) {
    ctx.r3.s64 = i64(self) + 12;
    slot = LdW(base, u32(self) + 12u) + 60u;
  } else if (a == 1 && b == 1) {
    ctx.r3.s64 = i64(self) + 12;
    slot = LdW(base, u32(self) + 12u) + 68u;
  } else if (a == 3 && b == 1) {
    ctx.r3.s64 = i64(self) + 12;
    slot = LdW(base, u32(self) + 12u) + 76u;
  } else { ctx.r3.u64 = kEInvalidArg; return true; }
  const u32 fn = LdW(base, slot);
  G1_VCALL(fn);
  return true;
}
}
namespace n_829130A0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829130A0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 a = ctx.r4.u32 & 0xFFu, b = ctx.r5.u32 & 0xFFu;
  const u64 self = ctx.r3.u64;
  const u32 r6 = ctx.r6.u32;
  u32 slot = 0;
  if (a == 2 && b == 3) {
    const u32 size = LdW(base, r6 + 4u);
    if (size == 56) {
      ctx.r3.s64 = i64(self) + 12;
      const u32 vt = LdW(base, u32(self) + 12u);
      ctx.r4.u64 = LdW(base, r6);
      ctx.r5.s64 = 0;
      slot = vt + 56u;
    } else if (size == 60) {
      ctx.r3.s64 = i64(self) + 12;
      ctx.r4.u64 = LdW(base, r6);
      const u32 vt = LdW(base, u32(self) + 12u);
      ctx.r5.u64 = LdB(base, ctx.r4.u32 + 56u);
      slot = vt + 56u;
    } else { ctx.r3.u64 = kEInvalidArg; return true; }
  } else if (a == 0 && b == 1) {
    ctx.r3.s64 = i64(self) + 12;
    const u32 vt = LdW(base, u32(self) + 12u);
    ctx.f1.f64 = REX_LOAD_D_F64ANY(r6, 0);
    slot = vt + 64u;
  } else if (a == 1 && b == 1) {
    ctx.r3.s64 = i64(self) + 12;
    const u32 vt = LdW(base, u32(self) + 12u);
    ctx.f1.f64 = REX_LOAD_D_F64ANY(r6, 0);
    slot = vt + 72u;
  } else if (a == 3 && b == 1) {
    ctx.r3.s64 = i64(self) + 12;
    const u32 vt = LdW(base, u32(self) + 12u);
    ctx.f1.f64 = REX_LOAD_D_F64ANY(r6, 0);
    slot = vt + 80u;
  } else { ctx.r3.u64 = kEInvalidArg; return true; }
  const u32 fn = LdW(base, slot);
  G1_VCALL(fn);
  return true;
}
}

// sub_82913270 / 829132C0 / 82913310: Get/SetField(this, value or out): the object comes from this->vtable[22](this, &local) (a negative
// result is returned); GetX: *out = word at obj+16 / +36; SetX: word at obj+16 = value.
template <class C, class S, int WHAT>
[[gnu::always_inline]] inline bool ObjField(PPCContext& __restrict ctx, u8* base, S& s) {
  const u64 self = ctx.r3.u64, arg = ctx.r4.u64;
  G1_ENTER(112);
  const u32 vt = LdW(base, u32(self));
  ctx.r4.s64 = i64(sp1) + 80;
  const u32 fn = LdW(base, vt + 88u);
  G1_VCALL(fn);
  if (ctx.r3.s32 < 0) { G1_LEAVE(); return true; }
  const u32 obj = LdW(base, sp1 + 80u);
  if constexpr (WHAT == 0) { const u32 v = LdW(base, obj + 16u); G1_ST(StW(s, base, u32(arg), v)); }
  else if constexpr (WHAT == 1) { G1_ST(StW(s, base, obj + 16u, u32(arg))); }
  else { const u32 v = LdW(base, obj + 36u); G1_ST(StW(s, base, u32(arg), v)); }
  G1_LEAVE();
  return true;
}
namespace n_82913270 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913270)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return ObjField<C, S, 0>(ctx, base, s); }
}
namespace n_829132C0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829132C0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return ObjField<C, S, 1>(ctx, base, s); }
}
namespace n_82913310 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913310)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return ObjField<C, S, 2>(ctx, base, s); }
}

// sub_82913AC8: Notify(this, ., arg): obj = sub_82918A08(this); if obj and the callback pointer at this+160 are not null the callback is called
// with (r3 = &{the word at this-4, the word at obj+36, arg}); returns obj.
namespace n_82913AC8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913AC8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, arg = ctx.r5.u64;
  G1_ENTER(128);
  G1_CALL(C::sub_82918A08(ctx, base, s));
  const u64 obj = ctx.r3.u64;
  if (u32(obj) != 0) {
    const u32 cb = LdW(base, u32(self) + 160u);
    if (cb != 0) {
      const u32 w0 = LdW(base, u32(self) - 4u);
      ctx.r3.s64 = i64(sp1) + 80;
      G1_ST(StWs(s, base, sp1 + 88u, u32(arg)));
      G1_ST(StWs(s, base, sp1 + 80u, w0));
      const u32 w1 = LdW(base, u32(obj) + 36u);
      G1_ST(StWs(s, base, sp1 + 84u, w1));
      G1_VCALL(cb);
    }
  }
  ctx.r3.u64 = obj;
  G1_LEAVE();
  return true;
}
}

// sub_82911DD8: SubmitFrame(this, buffer): the buffer interface's format (sub_82915428 into the stack record at r1 + 80), this->vtable[8](this,
// &record), then XAudioSubmitRenderDriverFrame(handle at this+24, the record's third word). A negative result of the first call is returned.
namespace n_82911DD8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911DD8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G1_ENTER(112);
  ctx.r3.u64 = ctx.r4.u64;
  ctx.r4.s64 = i64(sp1) + 80;
  G1_CALL(C::sub_82915428(ctx, base, s));
  if (ctx.r3.s32 < 0) { G1_LEAVE(); return true; }
  const u32 vt = LdW(base, u32(self));
  ctx.r4.s64 = i64(sp1) + 80;
  ctx.r3.u64 = self;
  const u32 fn = LdW(base, vt + 32u);
  G1_VCALL(fn);
  ctx.r4.u64 = LdW(base, sp1 + 88u);
  ctx.r3.u64 = LdW(base, u32(self) + 24u);
  G1_CALL(C::__imp__XAudioSubmitRenderDriverFrame(ctx, base, s));
  G1_LEAVE();
  return true;
}
}

// sub_82911AF0: CreateClient(this = r3, allocator = r4, out = r5): obj = allocator->vtable[5](allocator, 0x4BAB0); sub_829119E8(r3 = obj, this,
// allocator) builds it; this->vtable[7](obj, this, allocator) initialises; on failure the second interface's destructor slot 3 runs. *out = obj.
namespace n_82911AF0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911AF0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, alloc = ctx.r4.u64, out = ctx.r5.u64;
  G1_ENTER(128);
  ctx.r4.u64 = 0x4BAB0u;
  ctx.r3.u64 = alloc;
  const u32 fn0 = LdW(base, LdW(base, u32(alloc)) + 20u);
  G1_VCALL(fn0);
  if (u32(ctx.r3.u64) == 0) { ctx.r3.u64 = kEOutOfMemory; G1_LEAVE(); return true; }
  ctx.r5.u64 = alloc; ctx.r4.u64 = self;
  G1_CALL(C::sub_829119E8(ctx, base, s));
  const u64 obj = ctx.r3.u64;
  if (u32(obj) == 0) { ctx.r3.u64 = kEOutOfMemory; G1_LEAVE(); return true; }
  const u32 vt = LdW(base, u32(obj));
  ctx.r5.u64 = alloc; ctx.r4.u64 = self; ctx.r3.u64 = obj;
  const u32 fn1 = LdW(base, vt + 28u);
  G1_VCALL(fn1);
  const u64 res = ctx.r3.u64;
  if (ctx.r3.s32 < 0) {
    const u32 vt2 = LdW(base, u32(obj) + 4u);
    ctx.r3.s64 = i64(obj) + 4;
    const u32 fn2 = LdW(base, vt2 + 12u);
    G1_VCALL(fn2);
    ctx.r3.u64 = res;
    G1_LEAVE();
    return true;
  }
  G1_ST(StW(s, base, u32(out), u32(obj)));
  G1_LEAVE();
  return true;
}
}

// sub_82911EC0 / 82912EA0: CreateObject(this, allocator, out): obj = allocator->vtable[5](allocator, 28); the object at obj + 4 (count 1, word8 =
// *(this + 4)) and obj's own vtable words are written, then the constant slot (a vtable of the image) is called as init(obj, this, allocator); on
// failure the part at obj + 4 is released (slot 3); *out = obj.
template <class C, class S, u32 VT0, u32 VT1, u32 INIT, bool ZERO>
[[gnu::always_inline]] inline bool CreateObj(PPCContext& __restrict ctx, u8* base, S& s) {
  const u64 self = ctx.r3.u64, alloc = ctx.r4.u64, out = ctx.r5.u64;
  G1_ENTER(128);
  ctx.r4.s64 = 28;
  ctx.r3.u64 = alloc;
  const u32 fn0 = LdW(base, LdW(base, u32(alloc)) + 20u);
  G1_VCALL(fn0);
  const u64 obj = ctx.r3.u64;
  if (u32(obj) == 0) { ctx.r3.u64 = kEOutOfMemory; G1_LEAVE(); return true; }
  const u32 o = u32(obj), p = o + 4u;
  G1_ST(StW(s, base, p, 0x82245364u));
  G1_ST(StW(s, base, p + 4u, 1));
  ctx.r5.u64 = alloc;
  ctx.r4.u64 = self;
  const u32 v = LdW(base, u32(self) + 4u);
  G1_ST(StW(s, base, p + 8u, v));
  G1_ST(StW(s, base, o, VT0));
  G1_ST(StW(s, base, o + 4u, VT1));
  if constexpr (ZERO) {
    G1_ST(StW(s, base, o + 16u, 0));
    G1_ST(StW(s, base, o + 20u, 0));
  }
  const u32 fn1 = LdW(base, INIT);
  G1_VCALL(fn1);
  const u64 res = ctx.r3.u64;
  if (ctx.r3.s32 < 0) {
    const u32 fn2 = LdW(base, LdW(base, p) + 12u);
    ctx.r3.u64 = p;
    G1_VCALL(fn2);
    ctx.r3.u64 = res;
    G1_LEAVE();
    return true;
  }
  G1_ST(StW(s, base, u32(out), o));
  G1_LEAVE();
  return true;
}
namespace n_82911EC0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911EC0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return CreateObj<C, S, 0x822453FCu, 0x822453E0u, 0x82245420u, true>(ctx, base, s); }
}
namespace n_82912EA0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82912EA0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return CreateObj<C, S, 0x82245448u, 0x82245428u, 0x8224547Cu, false>(ctx, base, s); }
}

// sub_829121E8: SetFormat(this, desc, allocator): the channel count n = max(byte desc+8, byte at *(desc+12)); byte this+24 = that; n != 0:
// this+20 = allocator->vtable[5](allocator, 12 * n); this->vtable[10](this, *(desc+12)); on success this->vtable[8](this, byte desc+9).
namespace n_829121E8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829121E8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, desc = ctx.r4.u64, alloc = ctx.r5.u64;
  G1_ENTER(112);
  const u32 d = u32(desc);
  const u32 p = LdW(base, d + 12u);
  u32 r10 = LdB(base, d + 8u);
  if (p != 0) {
    const u32 c = LdB(base, p);
    if (!((r10 & 0xFFu) > c)) r10 = c;
  }
  const u32 n = r10 & 0xFFu;
  G1_ST(StB(s, base, u32(self) + 24u, r10));
  if (n != 0) {
    const u32 fn0 = LdW(base, LdW(base, u32(alloc)) + 20u);
    ctx.r3.u64 = alloc;
    ctx.r4.u64 = (n + 2u * n) << 2;
    G1_VCALL(fn0);
    G1_ST(StW(s, base, u32(self) + 20u, ctx.r3.u32));
  }
  const u32 vt = LdW(base, u32(self));
  ctx.r3.u64 = self;
  ctx.r4.u64 = LdW(base, d + 12u);
  const u32 fn1 = LdW(base, vt + 40u);
  G1_VCALL(fn1);
  if (ctx.r3.s32 < 0) { G1_LEAVE(); return true; }
  const u32 vt2 = LdW(base, u32(self));
  ctx.r3.u64 = self;
  ctx.r4.u64 = LdB(base, d + 9u);
  const u32 fn2 = LdW(base, vt2 + 32u);
  G1_VCALL(fn2);
  G1_LEAVE();
  return true;
}
}

// sub_82915460: a ring client constructor (this, desc, allocator): vtable 0x82245514, count 1, byte +8 = byte desc, +20 = 0, +24 = 48000,
// +32 = *(desc+16); when the byte is zero: the buffer size 4 * (32 + channels * (256 / (48000 / rate))) from the format at desc+4 is
// allocated through allocator->vtable[5] and the aligned address (+127 & ~127) goes to this+28, the format copied to this+12; else this+12 /
// +16 = 0 and +28 = *(desc+12). The divisions trap in the original on a zero rate or quotient: declined. Overlapping blocks are declined.
namespace n_82915460 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915460)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32, desc = ctx.r4.u32;
  const u64 alloc = ctx.r5.u64;
  if (o + 40u > desc && desc + 24u > o) [[unlikely]] return false;   // the blocks overlap
  if (LdB(base, desc) == 0) {
    const u32 rate = LdW(base, desc + 8u);
    if (rate == 0 || 48000u / rate == 0) [[unlikely]] return false;
  }
  G1_ENTER(112);
  G1_ST(StW(s, base, o, 0x82245514u));
  G1_ST(StW(s, base, o + 4u, 1));
  const u32 b = LdB(base, desc);
  G1_ST(StB(s, base, o + 8u, b));
  const u32 w16 = LdW(base, desc + 16u);
  const u32 b8 = LdB(base, o + 8u);
  G1_ST(StB(s, base, o + 20u, 0));
  G1_ST(StW(s, base, o + 24u, 48000u));
  G1_ST(StW(s, base, o + 32u, w16));
  if (b8 != 0) {
    const u32 w12 = LdW(base, desc + 12u);
    ctx.r3.u64 = o;
    G1_ST(StW(s, base, o + 12u, 0));
    G1_ST(StW(s, base, o + 16u, 0));
    G1_ST(StB(s, base, o + 21u, 0));
    G1_ST(StW(s, base, o + 28u, w12));
    G1_LEAVE();
    return true;
  }
  const u32 f = desc + 4u;
  const u32 rate = LdW(base, f + 4u);
  const u32 ch = LdB(base, f + 1u);
  const u32 q = 48000u / rate;
  const u32 n = ((256u / q) & 0xFFFFu) * ch + 32u;
  ctx.r3.u64 = alloc;
  ctx.r4.u64 = n << 2;
  const u32 fn = LdW(base, LdW(base, u32(alloc)) + 20u);
  G1_VCALL(fn);
  const u32 aligned = (ctx.r3.u32 + 127u) & ~127u;
  if (f != 0) {
    const u32 w0 = LdW(base, f);
    ctx.r3.u64 = o;
    G1_ST(StW(s, base, o + 12u, w0));
    const u32 w1 = LdW(base, f + 4u);
    G1_ST(StW(s, base, o + 28u, aligned));
    G1_ST(StB(s, base, o + 21u, 0));
    G1_ST(StW(s, base, o + 16u, w1));
  } else {
    G1_ST(StW(s, base, o + 12u, 0));
    ctx.r3.u64 = o;
    G1_ST(StW(s, base, o + 16u, 0));
    G1_ST(StW(s, base, o + 28u, aligned));
    G1_ST(StB(s, base, o + 21u, 0));
  }
  G1_LEAVE();
  return true;
}
}

// sub_82915720: CreateRingClient(this, allocator, out): obj = allocator->vtable[5](allocator, 36); sub_82915460(this, obj-less: r3 = this, r4 = ...);
// a null result is E_OUTOFMEMORY; else the new object's vtable[5](object, out) and 0 is returned.
namespace n_82915720 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915720)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, alloc = ctx.r4.u64, out = ctx.r5.u64;
  G1_ENTER(112);
  ctx.r4.s64 = 36;
  ctx.r3.u64 = alloc;
  const u32 fn0 = LdW(base, LdW(base, u32(alloc)) + 20u);
  G1_VCALL(fn0);
  if (u32(ctx.r3.u64) == 0) { ctx.r3.u64 = kEOutOfMemory; G1_LEAVE(); return true; }
  ctx.r5.u64 = alloc; ctx.r4.u64 = self;
  G1_CALL(C::sub_82915460(ctx, base, s));
  if (u32(ctx.r3.u64) == 0) { ctx.r3.u64 = kEOutOfMemory; G1_LEAVE(); return true; }
  const u32 vt = LdW(base, ctx.r3.u32);
  ctx.r4.u64 = out;
  const u32 fn1 = LdW(base, vt + 20u);
  G1_VCALL(fn1);
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}

// sub_82913B28: SetEvent(r5, r6): sub_82914398() (the register read), then sub_8291E150(r3 = r5, r4 = r6, r5 = 0x82CAD284).
namespace n_82913B28 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913B28)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r5 = ctx.r5.u64, r6 = ctx.r6.u64;
  G1_ENTER(112);
  G1_CALL(C::sub_82914398(ctx, base, s));
  ctx.r5.s64 = -2100625408 + -11644;
  ctx.r4.u64 = r6;
  ctx.r3.u64 = r5;
  G1_CALL(C::sub_8291E150(ctx, base, s));
  G1_LEAVE();
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// Critical-section wrappers: the library's critical section at 0x82A7FEF4 (RtlEnterCriticalSection / RtlLeaveCriticalSection),
// called in the original's order around one call.
// ---------------------------------------------------------------------------------------------------------------------
constexpr u32 kCs = 0x82A7FEF4u;

// A virtual call under the critical section: CS enter; obj = r3 (or the word at r3 + 76); target = obj's vtable word SLOT;
// the arguments r4.. (NARGS of them, as they came in); CS leave; r3 = the call's result (LIVE: else a dead definition of the build).
// FRAME is the original's frame size.
template <u32 FRAME, bool VIA76, u32 SLOT, u32 NARGS, bool LIVE, class C, class S>
[[gnu::always_inline]] inline bool LockedVCall(PPCContext& __restrict ctx, u8* base, S& s) {
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64, a5 = ctx.r5.u64, a6 = ctx.r6.u64, a7 = ctx.r7.u64;
  G1_ENTER(FRAME);
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s));
  u64 obj = self;
  if constexpr (VIA76) obj = LdW(base, u32(self) + 76u);
  const u32 vt = LdW(base, u32(obj));
  ctx.r3.u64 = obj;
  if constexpr (NARGS >= 1) ctx.r4.u64 = a4;
  if constexpr (NARGS >= 2) ctx.r5.u64 = a5;
  if constexpr (NARGS >= 3) ctx.r6.u64 = a6;
  if constexpr (NARGS >= 4) ctx.r7.u64 = a7;
  const u32 fn = LdW(base, vt + SLOT);
  G1_VCALL(fn);
  const u64 res = ctx.r3.u64;
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  if constexpr (LIVE) ctx.r3.u64 = res; else { REX_DEAD_DEF(r3, ctx.r3.u64 = res); }
  G1_LEAVE();
  return true;
}
#define G1_LOCKED_VCALL(FRAME, VIA76, SLOT, NARGS, LIVE) \
  template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { \
    if (kOff) return false; \
    return LockedVCall<FRAME, VIA76, SLOT, NARGS, LIVE, C>(ctx, base, s); \
  }
namespace n_82913B78 {
#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913B78)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, false, 4, 0, false) }
namespace n_82913BE0 {
#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913BE0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, false, 8, 0, false) }
namespace n_82913C48 {
#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913C48)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(144, false, 32, 4, true) }
namespace n_82913CB8 {
#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913CB8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, false, 36, 1, true) }
namespace n_82913D10 {
#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913D10)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, false, 40, 1, true) }
namespace n_82913D68 {
#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913D68)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, false, 48, 1, true) }
namespace n_82913DC0 {
#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913DC0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(128, true, 28, 2, true) }
namespace n_82913EC0 {
#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913EC0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, false, 60, 1, true) }
namespace n_82913F18 {
#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913F18)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, true, 56, 0, false) }
namespace n_82913F80 {
#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913F80)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, true, 60, 1, true) }
namespace n_82913FD8 {
#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913FD8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, true, 64, 1, false) }
namespace n_82914030 {
#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914030)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, true, 72, 1, false) }

// sub_82914088: SetFloat(this, f1): under the critical section, the float at this+140 = f1, vtable[23](this) (slot offset 92); returns its result.
namespace n_82914088 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914088)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const double f31 = ctx.f1.f64;
  G1_ENTER(112);
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s));
  const u32 vt = LdW(base, u32(self));
  if (!s.Note(u32(self) + 140u, 4)) [[unlikely]] return true;
  REX_STORE_D_F32ANY(u32(self), 140, f31);
  ::banjo::hot::Card(base, u32(self) + 140u, 1);
  ctx.r3.u64 = self;
  const u32 fn = LdW(base, vt + 92u);
  G1_VCALL(fn);
  const u64 res = ctx.r3.u64;
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  ctx.r3.u64 = res;
  G1_LEAVE();
  return true;
}
}
// sub_82914100: the same for the object at this+76: its vtable[24](obj, f1).
namespace n_82914100 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914100)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const double f31 = ctx.f1.f64;
  G1_ENTER(112);
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s));
  const u64 obj = LdW(base, u32(self) + 76u);
  ctx.r3.u64 = obj;
  ctx.f1.f64 = f31;
  const u32 vt = LdW(base, u32(obj));
  const u32 fn = LdW(base, vt + 96u);
  G1_VCALL(fn);
  const u64 res = ctx.r3.u64;
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  ctx.r3.u64 = res;
  G1_LEAVE();
  return true;
}
}

// A call under the critical section: CS enter; callee (r3 = this, r4 = the original r4 for 82913E78); CS leave; returns the callee's result
// (a dead definition for 82913E20).
namespace n_82913E20 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913E20)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G1_ENTER(112);
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s));
  ctx.r3.u64 = self;
  G1_CALL(C::__imp__sub_8291E960(ctx, base, s));
  const u64 res = ctx.r3.u64;
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  REX_DEAD_DEF(r3, ctx.r3.u64 = res);
  G1_LEAVE();
  return true;
}
}
namespace n_82913E78 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913E78)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64;
  G1_ENTER(112);
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s));
  ctx.r4.u64 = a4;
  ctx.r3.u64 = self;
  G1_CALL(C::sub_8291F7B0(ctx, base, s));
  const u64 res = ctx.r3.u64;
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  ctx.r3.u64 = res;
  G1_LEAVE();
  return true;
}
}
// sub_829142D8 / 82914338: GetX(this, out): under the critical section callee(this, 0, &local); a negative result skips the store of the
// local to *out; returns the result.
template <class C, class S, int WHICH>
[[gnu::always_inline]] inline bool LockedGet(PPCContext& __restrict ctx, u8* base, S& s) {
  const u64 self = ctx.r3.u64, out = ctx.r4.u64;
  G1_ENTER(128);
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s));
  ctx.r5.s64 = i64(sp1) + 80;
  ctx.r4.s64 = 0;
  ctx.r3.u64 = self;
  if constexpr (WHICH == 0) { G1_CALL(C::sub_8291F6B0(ctx, base, s)); } else { G1_CALL(C::sub_8291FC80(ctx, base, s)); }
  const u64 res = ctx.r3.u64;
  if (ctx.r3.s32 >= 0) {
    const u32 v = LdW(base, sp1 + 80u);
    G1_ST(StW(s, base, u32(out), v));
  }
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  ctx.r3.u64 = res;
  G1_LEAVE();
  return true;
}
namespace n_829142D8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829142D8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return LockedGet<C, S, 0>(ctx, base, s); }
}
namespace n_82914338 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914338)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return LockedGet<C, S, 1>(ctx, base, s); }
}

// sub_82914178: under the critical section: if the object at the word 0x82CAD284 exists, its vtable[1](object) is called and the function returns
// 0; otherwise r5 (this, or a zeroed 12-byte record on the stack when this is null) goes to the first non-null entry of the function-pointer table
// 0x82A15F80.. (the word at 0x82A15F84 when both are null) as entry(r3 = the table slot, r4 = the end, r5 = the record, r6 = the original r4),
// whose result is returned.
namespace n_82914178 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914178)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64;
  G1_ENTER(128);
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s));
  const u64 obj = LdW(base, 0x82CAD284u);
  ctx.r3.u64 = obj;
  if (u32(obj) != 0) {
    const u32 fn = LdW(base, LdW(base, u32(obj)) + 4u);
    G1_VCALL(fn);
    ctx.r3.u64 = SX(kCs);
    G1_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
    ctx.r3.u64 = 0;
    G1_LEAVE();
    return true;
  }
  u64 rec = self;
  if (u32(self) == 0) {
    rec = i64(sp1) + 80;
    G1_ST(StDs(s, base, sp1 + 80u, 0));
    G1_ST(StWs(s, base, sp1 + 88u, 0));
  }
  u32 p = 0x82A15F80u;
  const u32 end = 0x82A15F84u;
  if (p < end) {
    do {
      if (LdW(base, p) != 0) break;
      p += 4;
    } while (p < end);
  }
  ctx.r3.u64 = SX(p);
  ctx.r4.u64 = SX(end);
  ctx.r6.u64 = a4;
  ctx.r5.u64 = rec;
  const u32 fn = LdW(base, p);
  G1_VCALL(fn);
  const u64 res = ctx.r3.u64;
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  ctx.r3.u64 = res;
  G1_LEAVE();
  return true;
}
}

// sub_82914250: GetField(this = r3 out pointer): under the critical section: the object word at 0x82CAD284: null -> E_FAIL; its word at +64 null
// -> E_FAIL; else *out = that word; returns 0 (the result registers are dead definitions).
namespace n_82914250 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914250)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 out = ctx.r3.u64;
  G1_ENTER(112);
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s));
  const u32 obj = LdW(base, 0x82CAD284u);
  ctx.r3.u64 = SX(kCs);
  if (obj != 0) {
    const u32 w = LdW(base, obj + 64u);
    if (w != 0) {
      G1_ST(StWs(s, base, u32(out), w));
      G1_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
      REX_DEAD_DEF(r3, ctx.r3.s64 = 0);
      G1_LEAVE();
      return true;
    }
  }
  G1_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  REX_DEAD_DEF(r3, ctx.r3.u64 = kEFail);
  G1_LEAVE();
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// Functions under XAudio's recursive spin lock object at 0x82CAD214 (+4 depth, +8 owner thread (r13), +12 the saved IRQL byte),
// taken with KeRaiseIrqlToDpcLevel + KeAcquireSpinLockAtRaisedIrql and released with KeReleaseSpinLockFromRaisedIrql + KfLowerIrql,
// in the original's order (lock order is behaviour: nothing here reorders, merges or drops a kernel call). The leave reads the
// lock words again: nothing between the enter and the leave can change them but the body's own stores (no body here stores
// into the lock).
// ---------------------------------------------------------------------------------------------------------------------
constexpr u32 kLock = 0x82CAD214u;
#define G1_CALL_B(x) do { x; if (s.Stopped()) [[unlikely]] return false; } while (0)

// Enter: raise, acquire (unless already owned by this thread), owner / IRQL byte stored, depth + 1 stored. `depth` receives the depth
// the original keeps in its register; `raised` the raise's result. false: the guarded run ended.
template <class C, class S>
[[gnu::always_inline]] inline bool LockEnter(PPCContext& __restrict ctx, u8* base, S& s, u32& depth, u64& raised) {
  G1_CALL_B(C::__imp__KeRaiseIrqlToDpcLevel(ctx, base, s));
  raised = ctx.r3.u64;
  const u32 me = ctx.r13.u32;
  u32 d = LdW(base, kLock + 4u);
  if (d == 0 || me != LdW(base, kLock + 8u)) {
    ctx.r3.u64 = SX(kLock);
    G1_CALL_B(C::__imp__KeAcquireSpinLockAtRaisedIrql(ctx, base, s));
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
  G1_CALL_B(C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s));
  ctx.r3.u64 = saved;
  G1_CALL_B(C::__imp__KfLowerIrql(ctx, base, s));
  return true;
}
#define G1_ENTER_LOCK(depth, raised) \
  u32 depth = 0; u64 raised = 0; \
  if (!LockEnter<C>(ctx, base, s, depth, raised) || s.Stopped()) [[unlikely]] return true
#define G1_LEAVE_LOCK() if (!LockLeave<C>(ctx, base, s) || s.Stopped()) [[unlikely]] return true

// sub_82913668: SetFlags(this, mask, value): byte at +156 = (byte & ~(mask & 0xFF)) | (value & 0xFF), under the lock.
namespace n_82913668 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913668)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64, a5 = ctx.r5.u64;
  G1_ENTER(144);
  G1_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  const u32 val = u32(a5) & 0xFFu, mask = u32(a4) & 0xFFu;
  const u32 old = LdB(base, u32(self) + 156u);
  G1_ST(StB(s, base, u32(self) + 156u, (old & ~mask) | val));
  G1_LEAVE_LOCK();
  G1_LEAVE();
  return true;
}
}
// sub_82913730: Update(this): flags byte at +156: bit 0 clear -> vtable[21](this, 3, 3); else bit 2 set -> vtable[21](this, 6, 2); returns 0.
namespace n_82913730 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913730)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G1_ENTER(128);
  G1_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  const u32 flags = LdB(base, u32(self) + 156u);
  if ((flags & 1u) == 0) {
    const u32 vt = LdW(base, u32(self));
    ctx.r5.s64 = 3; ctx.r4.s64 = 3; ctx.r3.u64 = self;
    const u32 fn = LdW(base, vt + 84u);
    G1_VCALL(fn);
  } else if ((flags & 4u) != 0) {
    const u32 vt = LdW(base, u32(self));
    ctx.r5.s64 = 2; ctx.r4.s64 = 6; ctx.r3.u64 = self;
    const u32 fn = LdW(base, vt + 84u);
    G1_VCALL(fn);
  }
  G1_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}
// sub_82913950: Flush(this): if the list node at this+4 is not empty (link != itself and link - word at node+8 != 0): vtable[21](this, 8, 8); returns 0.
namespace n_82913950 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913950)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G1_ENTER(128);
  G1_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  const u32 node = u32(self) + 4u;
  const u32 next = LdW(base, node);
  bool call = false;
  if (node != next) {
    const u32 w = LdW(base, node + 8u);
    call = (next - w) != 0;
  }
  if (call) {
    const u32 vt = LdW(base, u32(self));
    ctx.r5.s64 = 8; ctx.r4.s64 = 8; ctx.r3.u64 = self;
    const u32 fn = LdW(base, vt + 84u);
    G1_VCALL(fn);
  }
  G1_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}
// sub_82913820: Command(this, r4): flags bit 0 set: (r4 bit 0 clear and flags & 0x12 clear and flags bit 2 clear: vtable[21](this, 4, 4) then
// the halfword at 0x82246348 is copied to this+158) or (r4 bit 0 set or flags & 0x12: vtable[21](this, 87, 0)); returns 0.
namespace n_82913820 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913820)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64;
  G1_ENTER(128);
  G1_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  const u32 flags = LdB(base, u32(self) + 156u);
  if ((flags & 1u) != 0) {
    if ((u32(a4) & 1u) != 0 || (flags & 18u) != 0) {
      const u32 vt = LdW(base, u32(self));
      ctx.r5.s64 = 0; ctx.r4.s64 = 87; ctx.r3.u64 = self;
      const u32 fn = LdW(base, vt + 84u);
      G1_VCALL(fn);
    } else if ((flags & 4u) == 0) {
      const u32 vt = LdW(base, u32(self));
      ctx.r5.s64 = 4; ctx.r4.s64 = 4; ctx.r3.u64 = self;
      const u32 fn = LdW(base, vt + 84u);
      G1_VCALL(fn);
      const u32 h = LdH(base, 0x82246348u);
      G1_ST(StH(s, base, u32(self) + 158u, h));
    }
  }
  G1_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}
// sub_82913530: Dequeue(this, out): under the lock: list node this+4: empty (link == node, or link == the word at node+8) -> unlock, returns
// E_FAIL; else *out = link - word (if out != 0), unlock, returns 0.
namespace n_82913530 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913530)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, out = ctx.r4.u64;
  G1_ENTER(128);
  G1_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  const u32 node = u32(self) + 4u;
  const u32 link = LdW(base, node);
  u32 diff = 0;
  bool have = false;
  if (node != link) {
    diff = link - LdW(base, node + 8u);
    have = diff != 0;
  }
  if (!have) {
    G1_LEAVE_LOCK();
    ctx.r3.u64 = kEFail;
    G1_LEAVE();
    return true;
  }
  if (u32(out) != 0) G1_ST(StW(s, base, u32(out), diff));
  G1_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}

// sub_829158D0: the library's lock command entry (r3 = command): 0x10001 take the spin lock (raise, acquire, owner / depth), 0x10002 try to take
// it (E_ABORT when the try fails, after lowering the IRQL), 0x10003 leave it, 0x20001 / 0x20002 / 0x20003 enter / try / leave the critical section
// (0x82A7FEF4); anything else E_INVALIDARG. Returns 0 on success.
namespace n_829158D0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829158D0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 cmd = ctx.r3.u32;
  G1_ENTER(112);
  u32 v;
  bool cs = false;
  if (cmd > 0x20001u) {
    v = cmd - 0x20002u;
    if (v == 0) {                                   // 0x20002: try to enter the critical section
      ctx.r3.u64 = SX(kCs);
      G1_CALL(C::__imp__RtlTryEnterCriticalSection(ctx, base, s));
      if (ctx.r3.s32 != 0) ctx.r3.s64 = 0; else ctx.r3.u64 = kEAbort;
      G1_LEAVE();
      return true;
    }
    if (v == 1) {                                   // 0x20003: leave the critical section
      ctx.r3.u64 = SX(kCs);
      G1_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
      ctx.r3.s64 = 0;
      G1_LEAVE();
      return true;
    }
    ctx.r3.u64 = kEInvalidArg;
    G1_LEAVE();
    return true;
  }
  if (cmd == 0x20001u) {                            // enter the critical section
    ctx.r3.u64 = SX(kCs);
    G1_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s));
    ctx.r3.s64 = 0;
    G1_LEAVE();
    return true;
  }
  (void)cs;
  v = cmd - 0x10001u;
  if (v == 0) {                                     // 0x10001: take the spin lock
    u32 depth = 0; u64 raised = 0;
    if (!LockEnter<C>(ctx, base, s, depth, raised) || s.Stopped()) [[unlikely]] return true;
    ctx.r3.s64 = 0;
    G1_LEAVE();
    return true;
  }
  if (v == 1) {                                     // 0x10002: try to take the spin lock
    G1_CALL(C::__imp__KeRaiseIrqlToDpcLevel(ctx, base, s));
    const u64 raised = ctx.r3.u64;
    const u32 me = ctx.r13.u32;
    u32 d = LdW(base, kLock + 4u);
    if (d == 0 || me != LdW(base, kLock + 8u)) {
      ctx.r3.u64 = SX(kLock);
      G1_CALL(C::__imp__KeTryToAcquireSpinLockAtRaisedIrql(ctx, base, s));
      if ((ctx.r3.u32 & 0xFFu) == 0) {
        ctx.r3.u64 = raised;
        G1_CALL(C::__imp__KfLowerIrql(ctx, base, s));
        ctx.r3.u64 = kEAbort;
        G1_LEAVE();
        return true;
      }
      G1_ST(StW(s, base, kLock + 8u, me));
      G1_ST(StB(s, base, kLock + 12u, u32(raised)));
      d = LdW(base, kLock + 4u);
    }
    G1_ST(StW(s, base, kLock + 4u, d + 1u));
    ctx.r3.s64 = 0;
    G1_LEAVE();
    return true;
  }
  if (v == 2) {                                     // 0x10003: leave the spin lock
    if (!LockLeave<C>(ctx, base, s) || s.Stopped()) [[unlikely]] return true;
    ctx.r3.s64 = 0;
    G1_LEAVE();
    return true;
  }
  ctx.r3.u64 = kEInvalidArg;
  G1_LEAVE();
  return true;
}
}

// sub_82911648: Process(this, r4, r5): under the spin lock the pending parameter changes are applied: byte +188 set: sub_82915FD8(this + vbase,
// f1 = the float at +184); byte +189 set: sub_82915FF0(this + vbase, this + 52); else byte +190 set: sub_82917CC8(this, 0, this + 136); the three
// flag bytes are cleared; then, outside the lock, the room process sub_8290FFA8(this + vbase, r4, r5, 256). Returns its result.
namespace n_82911648 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911648)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64, a5 = ctx.r5.u64;
  const u32 o = u32(self);
  G1_ENTER(144);
  G1_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  if (LdB(base, o + 188u) != 0) {
    const u32 vt = LdW(base, o);
    ctx.f1.f64 = REX_LOAD_D_F64ANY(o, 184);
    ctx.r3.u64 = u64(LdW(base, vt + 4u)) + self;
    G1_CALL(C::sub_82915FD8(ctx, base, s));
  }
  if (LdB(base, o + 189u) != 0) {
    const u32 vt = LdW(base, o);
    ctx.r4.s64 = i64(self) + 52;
    ctx.r3.u64 = u64(LdW(base, vt + 4u)) + self;
    G1_CALL(C::sub_82915FF0(ctx, base, s));
  } else if (LdB(base, o + 190u) != 0) {
    ctx.r5.s64 = i64(self) + 136;
    ctx.r4.s64 = 0;
    ctx.r3.u64 = self;
    G1_CALL(C::sub_82917CC8(ctx, base, s));
  }
  G1_ST(StB(s, base, o + 188u, 0));
  G1_ST(StB(s, base, o + 189u, 0));
  G1_ST(StB(s, base, o + 190u, 0));
  G1_LEAVE_LOCK();
  const u32 vt = LdW(base, o);
  ctx.r6.s64 = 256;
  ctx.r5.u64 = a5;
  ctx.r4.u64 = a4;
  ctx.r3.u64 = u64(LdW(base, vt + 4u)) + self;
  G1_CALL(C::sub_8290FFA8(ctx, base, s));
  G1_LEAVE();
  return true;
}
}

// sub_829122B0: GetChannels(this, out, want, sizeOut): under the lock: want == 0: *sizeOut = 8 * (count + 1) (count = byte this+16); else out =
// {byte count, pointer out+8} followed by `count` records {byte, byte, float} copied from the 12-byte entries at *(this+20) (byte +0, byte +1,
// float +8) into 8-byte records (the loop reads the pointers again every pass). Returns 0.
namespace n_829122B0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829122B0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, out = ctx.r4.u64, want = ctx.r5.u64, sizeOut = ctx.r6.u64;
  const u32 o = u32(self), d = u32(out);
  G1_ENTER(144);
  G1_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  const u32 count = LdB(base, o + 16u);
  const u32 bytes = (count + 1u) << 3;
  if (u32(want) == 0) {
    G1_ST(StW(s, base, u32(sizeOut), bytes));
  } else {
    G1_ST(StB(s, base, d, count));
    G1_ST(StW(s, base, d + 4u, d + 8u));
    if (LdB(base, o + 16u) != 0) {
      u32 i = 0, ro = 0, ri = 0;
      do {
        ++i;
        const u32 b0 = LdB(base, LdW(base, o + 20u) + ri);
        G1_ST(StB(s, base, ro + LdW(base, d + 4u), b0));
        const u32 b1 = LdB(base, LdW(base, o + 20u) + ri + 1u);
        G1_ST(StB(s, base, LdW(base, d + 4u) + ro + 1u, b1));
        const u32 src = LdW(base, o + 20u) + ri;
        const u32 dst = LdW(base, d + 4u) + ro;
        const u32 f = LdW(base, src + 8u);
        ri += 12u; ro += 8u;
        G1_ST(StW(s, base, dst + 4u, QuietBits(f)));
      } while (i < LdB(base, o + 16u));
    }
  }
  G1_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}

// sub_82912408: SetChannels(this, in): under the lock: in == 0: byte +16 = byte +25 = 0; else the count n = byte in+0 above the capacity (byte this+24)
// leaves the lock twice (the original's error path) and returns E_INVALIDARG; otherwise byte +16 = n, the 8-byte records of *(in+4) {byte, byte,
// float, float} are copied into the 12-byte entries at *(this+20) (bytes +0 / +1, floats +4 / +8), and byte +25 = the greatest of (entry byte +1) + 1.
namespace n_82912408 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82912408)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, in = ctx.r4.u64;
  const u32 o = u32(self), p = u32(in);
  G1_ENTER(128);
  G1_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  if (p != 0) {
    const u32 n = LdB(base, p);
    if (n > LdB(base, o + 24u)) {
      G1_LEAVE_LOCK();
      G1_LEAVE_LOCK();
      ctx.r3.u64 = kEInvalidArg;
      G1_LEAVE();
      return true;
    }
    G1_ST(StB(s, base, o + 16u, n));
    if ((n & 0xFFu) != 0) {
      u32 i = 0, ro = 0, ri = 0;
      do {
        ++i;
        const u32 b0 = LdB(base, LdW(base, p + 4u) + ri);
        G1_ST(StB(s, base, ro + LdW(base, o + 20u), b0));
        const u32 b1 = LdB(base, LdW(base, p + 4u) + ri + 1u);
        G1_ST(StB(s, base, LdW(base, o + 20u) + ro + 1u, b1));
        const u32 f1 = LdW(base, LdW(base, p + 4u) + ri + 4u);
        G1_ST(StW(s, base, LdW(base, o + 20u) + ro + 4u, QuietBits(f1)));
        const u32 f2 = LdW(base, LdW(base, p + 4u) + ri + 4u);
        const u32 dst = LdW(base, o + 20u) + ro;
        ri += 8u; ro += 12u;
        G1_ST(StW(s, base, dst + 8u, QuietBits(f2)));
      } while (i < LdB(base, o + 16u));
    }
    u32 best = 0;
    if (LdB(base, o + 16u) != 0) {
      u32 q = LdW(base, o + 20u) + 1u;
      u32 left = LdB(base, o + 16u);
      do {
        const u32 v = LdB(base, q) + 1u;
        if (v > best) best = v;
        --left;
        q += 12u;
      } while (left != 0);
    }
    G1_ST(StB(s, base, o + 25u, best));
  } else {
    G1_ST(StB(s, base, o + 16u, 0));
    G1_ST(StB(s, base, o + 25u, 0));
  }
  G1_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}

// sub_82912660: GetGains(this, in): under the lock: for each of byte in+0 records {byte index, float} (8 bytes each, at *(in+4)): the float =
// the float at +8 of entry `index` (12-byte entries at *(this+20)) when index < byte this+16, else the constant at 0x82258A24; returns 0.
namespace n_82912660 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82912660)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, in = ctx.r4.u64;
  const u32 o = u32(self), p = u32(in);
  G1_ENTER(128);
  G1_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  if (LdB(base, p) != 0) {
    const double f0 = rex::ppc::SingleToDoublePure(LdW(base, 0x82258A24u));
    u32 i = 0, off = 0;
    do {
      const u32 e = off + LdW(base, p + 4u);
      const u32 lim = LdB(base, o + 16u);
      if (!(LdB(base, e) < lim)) {
        const u32 a = e + 4u;
        if (!s.Note(a, 4)) [[unlikely]] return true;
        REX_STORE_D_F32ANY(a, 0, f0);
        ::banjo::hot::Card(base, a, 1);
      } else {
        const u32 e2 = off + LdW(base, p + 4u);
        const u32 tab = LdW(base, o + 20u);
        const u32 idx = LdB(base, e2);
        const u32 w = LdW(base, tab + idx * 12u + 8u);
        G1_ST(StW(s, base, e2 + 4u, QuietBits(w)));
      }
      ++i;
      off += 8u;
    } while (i < LdB(base, p));
  }
  G1_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}

// sub_82912790: SetGains(this, in, both): under the lock: for each of byte in+0 records {byte index, float} at *(in+4): index >= byte this+16 leaves
// the lock twice and returns E_INVALIDARG (the original's error path); else the float goes to +8 of entry `index` (12-byte entries at *(this+20)) and,
// when `both` (byte r5) is not zero, to +4 as well. Returns 0.
namespace n_82912790 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82912790)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, in = ctx.r4.u64, both = ctx.r5.u64;
  const u32 o = u32(self), p = u32(in);
  G1_ENTER(144);
  G1_ENTER_LOCK(depth, raised);
  (void)depth; (void)raised;
  if (LdB(base, p) != 0) {
    u32 i = 0;
    for (;;) {
      const u32 ro = i << 3;
      const u32 idx0 = LdB(base, LdW(base, p + 4u) + ro);
      if (!(idx0 < LdB(base, o + 16u))) {
        G1_LEAVE_LOCK();
        G1_LEAVE_LOCK();
        ctx.r3.u64 = kEInvalidArg;
        G1_LEAVE();
        return true;
      }
      const u32 e = LdW(base, p + 4u) + ro;
      const u32 tab = LdW(base, o + 20u);
      const u32 idx = LdB(base, e);
      const u32 w = LdW(base, e + 4u);
      const u32 dst = tab + idx * 12u;
      G1_ST(StW(s, base, dst + 8u, QuietBits(w)));
      if ((u32(both) & 0xFFu) != 0) {
        const u32 a = dst + 4u;
        if (!s.Note(a, 4)) [[unlikely]] return true;
        REX_STORE_D_F32ANY(a, 0, rex::ppc::SingleToDoublePure(w));
        ::banjo::hot::Card(base, a, 1);
      }
      i = (i + 1u) & 0xFFu;
      if (!(i < LdB(base, p))) break;
    }
  }
  G1_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// The XMA context table and small glue that make calls.
// ---------------------------------------------------------------------------------------------------------------------

// sub_82912F78: (this, rec, r5): this+172 = word rec+72, this+176 = word rec+76, then sub_82917F50(this + 12, rec + 8, byte rec+68, byte rec+69, r5) as a
// tail call (the original's r5 goes to r7).
namespace n_82912F78 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82912F78)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, rec = ctx.r4.u64, a5 = ctx.r5.u64;
  ctx.r7.u64 = a5;
  ctx.r4.s64 = i64(rec) + 8;
  ctx.r3.s64 = i64(self) + 12;
  const u32 w72 = LdW(base, u32(rec) + 72u);
  G1_ST(StW(s, base, u32(self) + 172u, w72));
  const u32 w76 = LdW(base, u32(rec) + 76u);
  G1_ST(StW(s, base, u32(self) + 176u, w76));
  ctx.r6.u64 = LdB(base, u32(rec) + 69u);
  ctx.r5.u64 = LdB(base, u32(rec) + 68u);
  C::__imp__sub_82917F50(ctx, base, s);
  return true;
}
}

// sub_82913360: GetInfo(this, out, flag): out != 0: 56 bytes are copied from this+36 (sub_828D7DB0); flag != 0: *flag = byte this+157; returns 0.
namespace n_82913360 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913360)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, out = ctx.r4.u64, flag = ctx.r5.u64;
  G1_ENTER(112);
  ctx.r3.u64 = out;
  if (u32(out) != 0) {
    ctx.r4.s64 = i64(self) + 36;
    ctx.r5.s64 = 56;
    G1_MEMCPY_CONST(56, C::sub_828D7DB0(ctx, base, s));
  }
  ctx.r3.s64 = 0;
  if (u32(flag) != 0) {
    const u32 b = LdB(base, u32(self) + 157u);
    G1_ST(StB(s, base, u32(flag), b));
  }
  G1_LEAVE();
  return true;
}
}

// sub_82911808: Prepare(this, iface1, iface2): the formats of both interfaces (sub_82915428 into records at r1 + 120 / 104); the second interface
// must accept the format {0, 6, 48000} (sub_829156B0(iface2, &record, 3)); by the byte at r1 + 121 (0: none, 1 / 2: ok) sub_82915FD0(this + vbase + 16, 0 / 1) is called, the
// process sub_82911648 runs on this + 16 with two timestamp pairs from sub_826A5088, and the accumulated time (end - start) and count are added to the doublewords
// at this + 0x4BAA0 / + 0x4BAA8; returns 0.
namespace n_82911808 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82911808)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64, a5 = ctx.r5.u64;
  const u32 o = u32(self);
  G1_ENTER(192);
  ctx.r3.u64 = a4;
  ctx.r4.s64 = i64(sp1) + 120;
  G1_CALL(C::sub_82915428(ctx, base, s));
  if (ctx.r3.s32 < 0) { G1_LEAVE(); return true; }
  ctx.r4.s64 = i64(sp1) + 104;
  ctx.r3.u64 = a5;
  G1_CALL(C::sub_82915428(ctx, base, s));
  if (ctx.r3.s32 < 0) { G1_LEAVE(); return true; }
  ctx.r5.s64 = 3;
  ctx.r4.s64 = i64(sp1) + 104;
  ctx.r3.u64 = a5;
  G1_ST(StBs(s, base, sp1 + 104u, 0));
  G1_ST(StBs(s, base, sp1 + 105u, 6));
  G1_ST(StWs(s, base, sp1 + 108u, 48000u));
  G1_CALL(C::__imp__sub_829156B0(ctx, base, s));
  if (ctx.r3.s32 < 0) { G1_LEAVE(); return true; }
  const u32 k = LdB(base, sp1 + 121u);
  if (k < 1) { ctx.r3.s64 = 0; G1_LEAVE(); return true; }
  u32 r4;
  if (k == 1) r4 = 1;
  else if (k < 3) r4 = 0;
  else { ctx.r3.u64 = kEInvalidArg; G1_LEAVE(); return true; }
  ctx.r4.u64 = r4;
  const u32 inner = o + 16u;
  ctx.r3.u64 = u64(LdW(base, LdW(base, inner) + 4u)) + self + 16u;
  G1_CALL(C::sub_82915FD0(ctx, base, s));
  u32 r11 = LdW(base, sp1 + 128u);
  ctx.r3.s64 = i64(sp1) + 88;
  G1_ST(StWs(s, base, sp1 + 80u, r11));
  G1_ST(StWs(s, base, sp1 + 84u, r11 + 1024u));
  r11 = LdW(base, sp1 + 112u);
  G1_ST(StWs(s, base, sp1 + 144u, r11));
  G1_ST(StWs(s, base, sp1 + 148u, r11 + 1024u));
  G1_ST(StWs(s, base, sp1 + 152u, r11 + 2048u));
  G1_ST(StWs(s, base, sp1 + 156u, r11 + 4096u));
  G1_ST(StWs(s, base, sp1 + 160u, r11 + 5120u));
  G1_CALL(C::sub_826A5088(ctx, base, s));
  ctx.r5.s64 = i64(sp1) + 144;
  ctx.r4.s64 = i64(sp1) + 80;
  ctx.r3.u64 = inner;
  G1_CALL(C::sub_82911648(ctx, base, s));
  ctx.r3.s64 = i64(sp1) + 96;
  G1_CALL(C::sub_826A5088(ctx, base, s));
  const u32 a0 = o + 0x4BAA0u, a1 = o + 0x4BAA8u;
  const u64 t0 = LdD(base, sp1 + 88u);
  const u64 acc = LdD(base, a0);
  const u64 cnt = LdD(base, a1);
  const u64 t1 = LdD(base, sp1 + 96u);
  G1_ST(StD(s, base, a1, cnt + 1u));
  G1_ST(StD(s, base, a0, acc - t0 + t1));
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}

// sub_82915588: SubmitBuffer(this, rec, flags): rec (or this+12 when null) is the buffer's format {.., channels byte at +1, rate word at +4}; the
// sizes in samples 256 / (48000 / rate) * channels are compared with the ring's: the first larger than the ring's: E_OUTOFMEMORY; flags bit 0
// clear and the ring's larger than the first: 0x8000FFFF; flags bit 1: memset of the unused part of the ring (sub_828D8CA0); byte this+21 =
// channels byte; returns 0. A zero rate or quotient traps in the original: declined.
namespace n_82915588 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915588)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  const u32 f = ctx.r4.u32 != 0 ? ctx.r4.u32 : o + 12u;
  const u32 flags = ctx.r5.u32 & 0xFFu;
  const u32 rate = LdW(base, f + 4u), chIn = LdB(base, f + 1u), rate2 = LdW(base, o + 24u), ch2 = LdB(base, o + 13u);
  const u32 r16 = LdW(base, o + 16u), ch3 = LdB(base, o + 21u);
  if (rate == 0 || rate2 == 0 || r16 == 0) [[unlikely]] return false;
  const u32 q1 = 48000u / rate, q2 = 48000u / r16, q3 = 48000u / rate2;
  if (q1 == 0 || q2 == 0 || q3 == 0) [[unlikely]] return false;
  const u32 sizeIn = ((256u / q1) & 0xFFFFu) * chIn;
  const u32 sizeRing = ((256u / q2) & 0xFFFFu) * ch2;
  u32 sizeCur = ((256u / q3) & 0xFFFFu) * ch3;
  G1_ENTER(112);
  if (!(sizeIn <= sizeRing)) { ctx.r3.u64 = kEOutOfMemory; G1_LEAVE(); return true; }
  const u32 bit0 = flags & 1u;
  if (bit0 == 0 && !(sizeCur <= sizeIn)) { ctx.r3.u64 = 0xFFFFFFFF8000FFFFull; G1_LEAVE(); return true; }
  if ((flags & 2u) != 0) {
    if (bit0 != 0) sizeCur = 0;
    const u32 n = sizeIn - sizeCur;
    ctx.r3.u64 = u64(LdW(base, o + 28u)) + u64(sizeCur << 2);
    ctx.r5.u64 = n << 2;
    ctx.r4.s64 = 0;
    G1_CALL(C::sub_828D8CA0(ctx, base, s));
  }
  const u32 b = LdB(base, f + 1u);
  ctx.r3.s64 = 0;
  G1_ST(StB(s, base, o + 21u, b));
  G1_LEAVE();
  return true;
}
}

// sub_82914660: ReleaseContexts(this): for each of the count (word +0) entries (96 bytes at *(this+8)): a non-null context pointer at entry +64 is
// released (XMAReleaseContext) and cleared; flags (this+4) bit 18 cleared; returns 0.
namespace n_82914660 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914660)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 o = u32(self);
  G1_ENTER(128);
  u32 count = LdW(base, o);
  if (count != 0) {
    u32 i = 0, off = 0;
    for (;;) {
      const u32 p = LdW(base, LdW(base, o + 8u) + off + 64u);
      if (p != 0) {
        ctx.r3.u64 = p;
        G1_CALL(C::__imp__XMAReleaseContext(ctx, base, s));
        G1_ST(StW(s, base, LdW(base, o + 8u) + off + 64u, 0));
      }
      count = LdW(base, o);
      ++i;
      off += 96u;
      if (!(i < count)) break;
    }
  }
  const u32 w = LdW(base, o + 4u);
  ctx.r3.s64 = 0;
  G1_ST(StW(s, base, o + 4u, w & 0xFFFBFFFFu));
  G1_LEAVE();
  return true;
}
}

// sub_829145B0: DestroyContexts(this): ReleaseContexts (sub_82914660), then when flags bit 1 is clear the block is freed (sub_82915B00(heap, this, tag)); returns 0.
namespace n_829145B0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829145B0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G1_ENTER(96);
  G1_CALL(C::__imp__sub_82914660(ctx, base, s));
  if ((LdW(base, u32(self) + 4u) & 2u) == 0) {
    REX_DEAD_DEF(r3, ctx.r3.s64 = -2100625408 + -11732);
    ctx.r5.s64 = -1484652544; ctx.r5.u64 |= 7u;
    ctx.r4.u64 = self;
    G1_CALL(C::__imp__sub_82915B00(ctx, base, s));
  }
  REX_DEAD_DEF(r3, ctx.r3.s64 = 0);
  G1_LEAVE();
  return true;
}
}

// sub_829146E8: SetBuffer(this, idx, ptr, size): entry idx of the 96-byte array: the first free of the two buffer slots (descriptor word0 bits 20 / 21
// clear) takes the physical address of ptr (MmGetPhysicalAddress) at +20 / +24, the size bits (r6 >> 11, 21 bits) merged into the word +0 / +4, the
// pointer at +84 / +88 and the valid bit set (0x100000 / 0x200000); no free slot: E_ACCESSDENIED (0x80070005); when no slot was in use the first word
// of ptr's block gives the format (sub_82914F38) merged into the top six bits of the word +8. Returns 0.
namespace n_829146E8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829146E8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a5 = ctx.r5.u64;
  const u32 o = u32(self);
  G1_ENTER(128);
  const u32 e = EntAddr(base, o, ctx.r4.u32);
  u32 r30 = (ctx.r6.u32 >> 11) & 0x1FFFFFu;
  const u32 r28 = (LdW(base, e) >> 20) & 3u;
  if ((r28 & 1u) == 0) {
    ctx.r3.u64 = a5;
    G1_CALL(C::__imp__MmGetPhysicalAddress(ctx, base, s));
    const u32 w0 = LdW(base, e);
    G1_ST(StW(s, base, e + 20u, ctx.r3.u32));
    r30 = (w0 & 0xFFFFF000u) | (r30 & 0x00000FFFu);
    G1_ST(StW(s, base, e, r30 | 0x100000u));
    G1_ST(StW(s, base, e + 84u, u32(a5)));
  } else if ((r28 & 2u) == 0) {
    ctx.r3.u64 = a5;
    G1_CALL(C::__imp__MmGetPhysicalAddress(ctx, base, s));
    const u32 w4 = LdW(base, e + 4u), w0 = LdW(base, e);
    r30 = (w4 & 0xFFFFF000u) | (r30 & 0x00000FFFu);
    G1_ST(StW(s, base, e + 24u, ctx.r3.u32));
    G1_ST(StW(s, base, e + 4u, r30));
    G1_ST(StW(s, base, e, w0 | 0x200000u));
    G1_ST(StW(s, base, e + 88u, u32(a5)));
  } else {
    ctx.r3.u64 = kEAccessDenied;
    G1_LEAVE();
    return true;
  }
  if (r28 == 0) {
    ctx.r3.u64 = LdW(base, u32(a5));
    G1_CALL(C::sub_82914F38(ctx, base, s));
    if (ctx.r3.u32 != 0) {
      const u32 w8 = LdW(base, e + 8u);
      G1_ST(StW(s, base, e + 8u, (w8 & 0xFC000000u) | (ctx.r3.u32 & 0x03FFFFFFu)));
    }
  }
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}

// sub_82914F58: CreateContexts(this): for each entry whose context pointer (+64) is null: XMACreateContext(&entry +64) (a negative result is returned at
// once, nothing after it is done), the context's physical address (MmGetPhysicalAddress) minus the word at 0x82CAD210 >> 6 (16 bits) goes to the halfword at +80,
// and bit (slot & 31) is written to the register 0x7FEA1A80-ish (stwbrx, MMIO store) + eieio; then flags |= 0x40000; returns the last result.
namespace n_82914F58 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82914F58)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 o = u32(self);
  G1_ENTER(160);
  u64 r23 = 0;
  u32 count = LdW(base, o);
  if (count != 0) {
    u32 i = 0, off = 0;
    for (;;) {
      const u32 e = LdW(base, o + 8u) + off;
      if (LdW(base, e + 64u) == 0) {
        ctx.r3.u64 = u64(e) + 64u;
        G1_CALL(C::__imp__XMACreateContext(ctx, base, s));
        r23 = ctx.r3.u64;
        if (s32(r23) < 0) { ctx.r3.u64 = r23; G1_LEAVE(); return true; }
        ctx.r3.u64 = LdW(base, e + 64u);
        G1_CALL(C::__imp__MmGetPhysicalAddress(ctx, base, s));
        const u32 w = LdW(base, 0x82CAD210u);
        const u32 h = u32(s32(ctx.r3.u32 - w) >> 6) & 0xFFFFu;
        G1_ST(StH(s, base, e + 80u, h));
        const u32 a = ((h >> 5) + 0x1FFA86A0u) << 2;
        G1_MM(MmSt32(s, base, a, __builtin_bswap32(1u << (h & 31u))));
        REX_GUEST_EIEIO();
      }
      count = LdW(base, o);
      ++i;
      off += 96u;
      if (!(i < count)) break;
    }
  }
  const u32 w4 = LdW(base, o + 4u);
  G1_ST(StW(s, base, o + 4u, w4 | 0x40000u));
  ctx.r3.u64 = r23;
  G1_LEAVE();
  return true;
}
}

// sub_829143B0: CreateContextTable(count, formats, flags, out, mem): size = sub_82914608(count, formats); mem (or sub_82915AF0(heap 0x82CAD22C, size,
// tag 0xA7820007), E_OUTOFMEMORY when null) is cleared (sub_826A4970), the count / entries pointer / flags (| 0x30000) written, each entry takes the data pointer
// (+68), the sample-rate class (0: <= 24000, 1: <= 32000, 2: <= 44100, 3: above) into word +4 bits 27..28, channels - 1 into bit 29, the byte at format+9 into bits
// 20..23, the physical addresses of the data (+28) and of the second area (+32) from MmGetPhysicalAddress, the sizes into word +0 bits 22..26, and the data
// pointers advance; flags bit 0 clear: sub_82914F58 creates the hardware contexts (a negative result destroys the table and is returned); *out = mem; returns 0.
namespace n_829143B0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829143B0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 a3 = ctx.r3.u64, a4 = ctx.r4.u64, a5 = ctx.r5.u64, a6 = ctx.r6.u64, a7 = ctx.r7.u64;
  const u32 count0 = u32(a3);
  G1_ENTER(160);
  ctx.r4.u64 = a4;
  ctx.r3.u64 = a3;
  G1_CALL(C::__imp__sub_82914608(ctx, base, s));
  u64 r30 = ctx.r3.u64;
  u64 r26 = a7;
  if (u32(r26) == 0) {
    ctx.r3.s64 = -2100625408 + -11732;
    ctx.r5.s64 = -1484652544; ctx.r5.u64 |= 7u;
    ctx.r4.u64 = r30;
    G1_CALL(C::__imp__sub_82915AF0(ctx, base, s));
    r26 = ctx.r3.u64;
    if (u32(r26) == 0) { ctx.r3.u64 = kEOutOfMemory; G1_LEAVE(); return true; }
  }
  const u32 m = u32(r26);
  const u32 r31 = (Rlwinm(count0 * 3u, 5, 0, 26) + 143u) & ~127u;
  const u64 total = r30;
  r30 = r30 - r31;
  ctx.r5.u64 = total;
  ctx.r4.s64 = 0;
  ctx.r3.u64 = r26;
  G1_CALL(C::sub_826A4970(ctx, base, s));
  const u64 r29base = u64(r31) + r26;
  G1_ST(StW(s, base, m, count0));
  G1_ST(StW(s, base, m + 8u, m + 16u));
  G1_ST(StW(s, base, m + 4u, u32(a5) | 0x30000u));
  u64 r29 = r29base;
  if (count0 != 0) {
    u32 left = count0, off = 0, rec = u32(a4) + 8u;
    do {
      const u32 e = LdW(base, m + 8u) + off;
      G1_ST(StW(s, base, e + 68u, u32(r29)));
      const u32 rate = LdW(base, rec - 8u);
      u32 cls;
      if (rate <= 24000u) cls = 0;
      else if (rate <= 32000u) cls = 1;
      else cls = 2u + (rate > 44100u ? 1u : 0u);
      u32 w4 = LdW(base, e + 4u);
      w4 = ((cls << 27) & 0x18000000u) | (w4 & ~0x18000000u);
      ctx.r3.u64 = r29;
      G1_ST(StW(s, base, e + 4u, w4));
      const u32 ch = LdB(base, rec);
      w4 = (((ch - 1u) << 29) & 0x20000000u) | (w4 & ~0x20000000u);
      G1_ST(StW(s, base, e + 4u, w4));
      const u32 bb = LdB(base, rec + 1u);
      w4 = ((bb << 20) & 0x00F00000u) | (w4 & ~0x00F00000u);
      G1_ST(StW(s, base, e + 4u, w4));
      G1_CALL(C::__imp__MmGetPhysicalAddress(ctx, base, s));
      const u32 w4b = LdW(base, e + 4u);
      G1_ST(StW(s, base, e + 28u, ctx.r3.u32));
      const u32 ch2 = LdB(base, rec), fr = LdW(base, rec - 4u);
      u32 w0 = LdW(base, e);
      G1_ST(StW(s, base, e + 4u, w4b | 0x80000000u));
      const u32 prod = ch2 * fr;
      w0 = ((prod << 15) & 0x07C00000u) | (w0 & ~0x07C00000u);
      G1_ST(StW(s, base, e, w0));
      const u32 ch3 = LdB(base, rec), fr3 = LdW(base, rec - 4u);
      r29 += (ch3 * fr3) << 1;
      ctx.r3.u64 = r29;
      G1_ST(StW(s, base, e + 72u, u32(r29)));
      G1_CALL(C::__imp__MmGetPhysicalAddress(ctx, base, s));
      G1_ST(StW(s, base, e + 32u, ctx.r3.u32));
      --left;
      r29 += LdB(base, rec) << 8;
      off += 96u;
      rec += 12u;
    } while (left != 0);
  }
  if ((u32(a5) & 1u) == 0) {
    ctx.r3.u64 = r26;
    G1_CALL(C::__imp__sub_82914F58(ctx, base, s));
    const u64 r31b = ctx.r3.u64;
    if (s32(r31b) < 0) {
      ctx.r3.u64 = r26;
      G1_CALL(C::__imp__sub_829145B0(ctx, base, s));
      ctx.r3.u64 = r31b;
      G1_LEAVE();
      return true;
    }
  }
  ctx.r3.s64 = 0;
  G1_ST(StW(s, base, u32(a6), m));
  G1_LEAVE();
  return true;
}
}

// sub_829150A8: WaitContexts(this): sub_82915170(this) (returns non-zero when done) is retried until it is, or until the elapsed timebase exceeds a
// eighth of KeQueryPerformanceFrequency: then the registers at 0x7FEA1804 get 0 and 0x03000000 (MMIO stores), sub_82915170 runs once more, every entry is reset
// (sub_82914C58), flags |= 0x80000 and 1 is returned; 0 when the wait ended by itself.
namespace n_829150A8 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829150A8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 o = u32(self);
  G1_ENTER(112);
  const u64 t0 = REX_QUERY_TIMEBASE();
  G1_CALL(C::__imp__sub_82915170(ctx, base, s));
  if (ctx.r3.s32 != 0) { ctx.r3.s64 = 0; G1_LEAVE(); return true; }
  for (;;) {
    const u64 t1 = REX_QUERY_TIMEBASE();
    const u64 el = t1 - t0;
    G1_CALL(C::__imp__KeQueryPerformanceFrequency(ctx, base, s));
    if (el > (ctx.r3.u64 >> 3)) break;
    rex_spin_hint();
    ctx.r3.u64 = self;
    G1_CALL(C::__imp__sub_82915170(ctx, base, s));
    if (ctx.r3.s32 != 0) { ctx.r3.s64 = 0; G1_LEAVE(); return true; }
  }
  G1_MM(MmSt32(s, base, 0x7FEA1804u, 0));
  REX_GUEST_EIEIO();
  G1_MM(MmSt32(s, base, 0x7FEA1804u, 0x03000000u));
  REX_GUEST_EIEIO();
  ctx.r3.u64 = self;
  G1_CALL(C::__imp__sub_82915170(ctx, base, s));
  u32 count = LdW(base, o);
  if (count != 0) {
    u32 i = 0;
    do {
      ctx.r4.u64 = i;
      ctx.r3.u64 = self;
      G1_CALL(C::sub_82914C58(ctx, base, s));
      count = LdW(base, o);
      ++i;
    } while (i < count);
  }
  const u32 w4 = LdW(base, o + 4u);
  ctx.r3.s64 = 1;
  G1_ST(StW(s, base, o + 4u, w4 | 0x80000u));
  G1_LEAVE();
  return true;
}
}
// ---------------------------------------------------------------------------------------------------------------------
// The longer functions of this slice: the gain accessors that go through the C runtime, the reverb's shelving-filter design and
// parameter set-up, the reverb object's parameter get and set, and the mixer's block routine. Each is written from what the function
// does (2026-12-17): the fields it reads, the calls it makes and the order of its loads and stores. A load is repeated where the
// original reads a word again after a store or a call. Arithmetic uses the tree's own single-precision forms (REX_FMULS and the
// like) at each step, as the recompiled code does, so the results are the same bits in every build.
// ---------------------------------------------------------------------------------------------------------------------
constexpr u32 kEngine = 0x82CAD284u;    // the word that holds the engine object
// stfs of a computed single to a heap object: recorded, stored big-endian, the card marked (the generated code's REX_STORE_D_F32BE_C);
// G1_STFA is the form for a value rounded in any rounding mode (REX_STORE_D_F32ANY_C)
#define G1_STF(a, v) do { const u32 a_ = u32(a); if (!s.Note(a_, 4)) [[unlikely]] return true; REX_STORE_D_F32BE(a_, 0, v); ::banjo::hot::Card(base, a_, 1); } while (0)
#define G1_STFA(a, v) do { const u32 a_ = u32(a); if (!s.Note(a_, 4)) [[unlikely]] return true; REX_STORE_D_F32ANY(a_, 0, v); ::banjo::hot::Card(base, a_, 1); } while (0)
// the same store to the stack frame (no card)
#define G1_STFS(a, v) do { const u32 a_ = u32(a); if (!s.Note(a_, 4)) [[unlikely]] return true; REX_STORE_D_F32BE(a_, 0, v); } while (0)
// a single's bits as the double the generated code computes with
[[gnu::always_inline]] inline double SingleValue(u32 bits) { return double(std::bit_cast<float>(bits)); }
[[gnu::always_inline]] inline double DoubleValue(u64 bits) { return std::bit_cast<double>(bits); }

// The library's spin locks (the global one at kLock and one in each voice object): +4 the nesting depth, +8 the owning thread (r13), +12
// the IRQL to go back to. `lock` is the register value the original passes to the kernel (its low word is the address).
// SpinEnterAt: KeRaiseIrqlToDpcLevel; unless this thread owns the lock already: KeAcquireSpinLockAtRaisedIrql, the owner and the IRQL byte
// stored, the depth read again; then depth + 1 stored. `depth` is the stored depth. `irql` is the level a release that follows at once
// lowers to without reading the byte again: the raise's result when the lock was taken here, else the stored byte.
// These helpers return false when the guard's logged run has ended (the native then returns true at once).
template <class C, class S>
[[gnu::always_inline]] inline bool SpinEnterAt(PPCContext& __restrict ctx, u8* base, S& s, u64 lock, u32& depth, u64& irql) {
  const u32 at = u32(lock);
  G1_CALL_B(C::__imp__KeRaiseIrqlToDpcLevel(ctx, base, s));
  const u64 raised = ctx.r3.u64;
  const u32 me = ctx.r13.u32;
  u32 d = LdW(base, at + 4u);
  if (d != 0 && me == LdW(base, at + 8u)) {
    irql = LdB(base, at + 12u);
  } else {
    ctx.r3.u64 = lock;
    G1_CALL_B(C::__imp__KeAcquireSpinLockAtRaisedIrql(ctx, base, s));
    if (!StW(s, base, at + 8u, me)) return false;
    if (!StB(s, base, at + 12u, u32(raised))) return false;
    d = LdW(base, at + 4u);
    irql = raised;
  }
  d += 1u;
  if (!StW(s, base, at + 4u, d)) return false;
  depth = d;
  return true;
}
// The release at depth zero: the IRQL byte and the owner cleared, KeReleaseSpinLockFromRaisedIrql, KfLowerIrql(irql).
template <class C, class S>
[[gnu::always_inline]] inline bool SpinReleaseAt(PPCContext& __restrict ctx, u8* base, S& s, u64 lock, u64 irql) {
  const u32 at = u32(lock);
  ctx.r3.u64 = lock;
  if (!StB(s, base, at + 12u, 0)) return false;
  if (!StW(s, base, at + 8u, 0)) return false;
  G1_CALL_B(C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s));
  ctx.r3.u64 = irql;
  G1_CALL_B(C::__imp__KfLowerIrql(ctx, base, s));
  return true;
}
// Leave with the depth and the owner the original has in hand at that point (`depth` becomes what its register holds afterwards): nothing
// at depth zero or when another thread owns the lock; else depth - 1 stored and, at zero, the release with the IRQL byte read now.
// `reread`: the original reads the depth word again after a release.
template <class C, class S>
[[gnu::always_inline]] inline bool SpinLeaveWithAt(PPCContext& __restrict ctx, u8* base, S& s, u64 lock, u32& depth, u32 owner, bool reread) {
  const u32 at = u32(lock);
  if (depth == 0 || ctx.r13.u32 != owner) return true;
  depth -= 1u;
  if (!StW(s, base, at + 4u, depth)) return false;
  if (depth != 0) return true;
  const u64 irql = LdB(base, at + 12u);
  if (!SpinReleaseAt<C>(ctx, base, s, lock, irql)) return false;
  if (reread) depth = LdW(base, at + 4u);
  return true;
}
// The usual leave: the depth and the owner are read now.
template <class C, class S>
[[gnu::always_inline]] inline bool SpinLeaveNowAt(PPCContext& __restrict ctx, u8* base, S& s, u64 lock) {
  u32 depth = LdW(base, u32(lock) + 4u);
  return SpinLeaveWithAt<C>(ctx, base, s, lock, depth, LdW(base, u32(lock) + 8u), false);
}
// The leave right after an enter, nothing in between: the depth, the owner (this thread) and the IRQL are still in registers.
template <class C, class S>
[[gnu::always_inline]] inline bool SpinLeaveHeldAt(PPCContext& __restrict ctx, u8* base, S& s, u64 lock, u32 depth, u64 irql) {
  if (depth == 0) return true;
  depth -= 1u;
  if (!StW(s, base, u32(lock) + 4u, depth)) return false;
  if (depth != 0) return true;
  return SpinReleaseAt<C>(ctx, base, s, lock, irql);
}
// The same for the global lock.
template <class C, class S>
[[gnu::always_inline]] inline bool SpinEnter(PPCContext& __restrict ctx, u8* base, S& s, u32& depth, u64& irql) {
  return SpinEnterAt<C>(ctx, base, s, SX(kLock), depth, irql);
}
template <class C, class S>
[[gnu::always_inline]] inline bool SpinLeaveWith(PPCContext& __restrict ctx, u8* base, S& s, u32& depth, u32 owner, bool reread) {
  return SpinLeaveWithAt<C>(ctx, base, s, SX(kLock), depth, owner, reread);
}
template <class C, class S>
[[gnu::always_inline]] inline bool SpinLeave(PPCContext& __restrict ctx, u8* base, S& s, u32& depth, bool reread) {
  return SpinLeaveWithAt<C>(ctx, base, s, SX(kLock), depth, LdW(base, kLock + 8u), reread);
}
template <class C, class S>
[[gnu::always_inline]] inline bool SpinLeaveHeld(PPCContext& __restrict ctx, u8* base, S& s, u32 depth, u64 irql) {
  return SpinLeaveHeldAt<C>(ctx, base, s, SX(kLock), depth, irql);
}

// sub_829133E0: GetFloat(this, out r4): *out = log(the float at this+100) / ln 2 (the C runtime's log, sub_828DB7C8, times the
// constant 1.442695 at 0x82245510): the stored linear value as a power of two. Returns 0.
namespace n_829133E0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_829133E0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, out = ctx.r4.u32;
  G1_ENTER(96);
  ctx.fpscr.disableFlushMode();
  ctx.f1.f64 = double(REX_LOAD_D_F32(self, 100));
  G1_CALL(C::sub_828DB7C8(ctx, base, s));
  ctx.fpscr.disableFlushMode();
  const double natural = double(float(ctx.f1.f64));
  ctx.r3.s64 = 0;
  G1_STF(out, REX_FMULS(natural, SingleValue(REX_RO_U32(0x82245510, 0x3FB8AA3B))));
  G1_LEAVE();
  return true;
}
}

// sub_82913428: SetFloat(this, f1): the float at this+100 = 2 to the power f1 (the C runtime's pow, sub_828D92F0, with the constant 2.0
// at 0x820012B0), rounded to single. Returns 0.
namespace n_82913428 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82913428)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G1_ENTER(96);
  ctx.f2.f64 = ctx.f1.f64;
  ctx.f1.u64 = REX_RO_U64(0x820012B0, 0x4000000000000000ull);
  G1_CALL(C::sub_828D92F0(ctx, base, s));
  const double power = rex::ppc::RoundToSingleAnyMode(ctx.f1.f64);
  ctx.r3.s64 = 0;
  G1_STFA(self + 100u, power);
  G1_LEAVE();
  return true;
}
}

// sub_82915B90: the design of one of the reverb's shelving filters (r3: a record of floats; 0 the sample rate, 4 the corner frequency,
// 8 and 12 two gains in dB; the results go to 24 and 28). With total = gain8 + gain12 and share = gain8 / total for a negative total
// (else 1):
//   g      = sqrt(10 ^ ((1 - share) * total / 10))          (the gain the filter itself applies, as an amplitude)
//   [24]   = sqrt(10 ^ (share * total / 20))                (the level that goes with it; the original stores the power first)
//   [28]   = 0 for g >= 0.995, else with c = cos(2 pi * corner / rate) (sub_828D8598):
//            (1 - c g - sqrt(2 g (1 - c) - g^2 (1 - c^2))) / (1 - g)      (the one-pole coefficient)
// pow and sqrt-by-pow are the C runtime's pow (sub_828D92F0), called as the original calls it; each step is rounded to single where
// the original rounds it.
namespace n_82915B90 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915B90)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32;
  G1_ENTER(144);
  ctx.fpscr.disableFlushMode();
  const double gain12 = double(REX_LOAD_D_F32(self, 12));
  const double gain8 = double(REX_LOAD_D_F32(self, 8));
  const double total = REX_FADDS(gain12, gain8);
  const double zero = SingleValue(REX_RO_U32(0x82245630, 0x00000000));
  const double one = SingleValue(REX_RO_U32(0x82245634, 0x3F800000));
  const double share = total < zero ? REX_FDIVS(gain8, total) : one;
  const double rest = REX_FSUBS(one, share);
  const double turns = double(REX_LOAD_D_F32(self, 4)) * DoubleValue(REX_RO_U64(0x822462C8, 0x401921FB54524550ull));
  const double rate = double(REX_LOAD_D_F32(self, 0));
  const double filter_db = REX_FMULS(rest, total);
  const u64 ten = REX_RO_U64(0x821E4220, 0x4024000000000000ull);
  const u64 half = REX_RO_U64(0x820012E0, 0x3FE0000000000000ull);
  ctx.f1.u64 = ten;
  ctx.f2.f64 = REX_FMULS(filter_db, SingleValue(REX_RO_U32(0x82258A20, 0x3DCCCCCD)));
  const double angle = double(float(turns / rate));
  G1_CALL(C::sub_828D92F0(ctx, base, s));
  ctx.fpscr.disableFlushMode();
  ctx.f1.f64 = double(float(ctx.f1.f64));
  ctx.f2.u64 = half;
  G1_CALL(C::sub_828D92F0(ctx, base, s));
  const double root = ctx.f1.f64;
  ctx.fpscr.disableFlushMode();
  const double level_db = REX_FMULS_L(share, total);
  ctx.f1.u64 = ten;
  const double g = double(float(root));
  ctx.f2.f64 = REX_FMULS(level_db, SingleValue(REX_RO_U32(0x82001290, 0x3D4CCCCD)));
  G1_CALL(C::sub_828D92F0(ctx, base, s));
  ctx.fpscr.disableFlushMode();
  ctx.f1.f64 = double(float(ctx.f1.f64));
  G1_STF(self + 24u, ctx.f1.f64);
  ctx.f2.u64 = half;
  G1_CALL(C::sub_828D92F0(ctx, base, s));
  ctx.fpscr.disableFlushMode();
  const double limit = SingleValue(REX_RO_U32(0x822420E8, 0x3F7EB852));
  G1_STF(self + 24u, double(float(ctx.f1.f64)));
  if (g < limit) {
    ctx.f1.f64 = angle;
    G1_CALL(C::sub_828D8598(ctx, base, s));
    ctx.fpscr.disableFlushMode();
    const double c = double(float(ctx.f1.f64));
    const double gg = REX_FMULS_L(g, g);
    const double two = DoubleValue(REX_RO_U64(0x820012B0, 0x4000000000000000ull));
    const double cc = REX_FMULS(c, c);
    const double unit = DoubleValue(REX_RO_U64(0x820012C0, 0x3FF0000000000000ull));
    const double cg = REX_FMULS_L(c, g);
    const double reach = (unit - c) * g;
    const double below = REX_FSUBS_L(unit, g);
    const double spread = (unit - cc) * gg;
    const double above = unit - cg;
    const double root_of = sqrt(std::fma(reach, two, -spread));
    G1_STF(self + 28u, REX_FDIVS(REX_FSUBS_L(above, root_of), below));
  } else {
    G1_STF(self + 28u, zero);
  }
  G1_LEAVE();
  return true;
}
}

// sub_82915FF0: the reverb's parameter set-up (this: the effect's state; r4: the 84-byte parameter block, kept as a copy at this+4).
// Everything in the network is derived from the block and the sample rate this[88]:
//   * the room's size (the float at +80) gives two scales, `size` and `scale` (twice it), held to 0.3 .. 1; the float at +76 (0 .. 100)
//     opens the network's four sections one after the other (`q1` .. `q4`, each 0 .. 1 over a quarter of its range);
//   * every delay line's length is a prime near scale x a base length (sub_8291FF60 finds it; some may not be 0), stored at the head
//     of its record, with length - 1 beside it where the line is read at its end;
//   * the decay time (the float at +72) over the mean loop length gives the feedback gain: 10 ^ (-3 / (time / (half the sum of the
//     lengths / rate))), through the C runtime's pow as the original calls it; its square root over two is the cross-feed gain;
//   * the diffusion, density and filter settings (the words at +8 .. +44) index the library's coefficient tables;
//   * the four output levels are 10 ^ (dB / 20) of the float at +68 times a table gain, and this[96] that of the float at +64;
//   * the two shelving filters at this+131240 / +131272 are designed again (sub_82915B90) after each of their three settings;
//   * the pre-delay (the word at +0) and the rear delay (+48), in milliseconds, become sample counts for two delay lines each; a
//     line that is at rest (read and write positions equal) starts at the new length with a gain of 1.
// Every multiply, divide and rounding is the tree's form of the original instruction, in the original's order.
#define G1_FF60(whole) do { ctx.r3.u64 = (whole); G1_CALL(C::__imp__sub_8291FF60(ctx, base, s)); } while (0)
#define G1_POW10(exponent) do { ctx.f1.u64 = LdD(base, 0x821E4220u); ctx.f2.f64 = (exponent); G1_CALL(C::sub_828D92F0(ctx, base, s)); } while (0)
namespace n_82915FF0 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_82915FF0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  // the image's constants, by address: singles, doubles and the coefficient tables
  constexpr u32 kMilli = 0x82258A6Cu, kOne = 0x82245634u, kFifty = 0x820024E4u, kSeventyFive = 0x82001F18u, kTwentyFive = 0x82003BE0u,
                kHundredth = 0x82258A4Cu, kRoomSlope = 0x82245644u, kRoomBase = 0x821AC658u, kPerRate = 0x822232F4u, kLeast = 0x82001260u,
                kTwo = 0x821B5D88u, kQuarter = 0x8215BEACu, kZero = 0x82245630u, kHalf = 0x82258A18u, kEighth = 0x821F7984u,
                kCross = 0x822462D0u, kCrossBase = 0x82002B40u, kFifth = 0x82245640u, kTwoFifths = 0x82245644u, kThreeFifths = 0x82245654u;
  constexpr u32 kTen = 0x821E4220u, kMinusThree = 0x822462D8u, kHalfD = 0x820012E0u, kTwentieth = 0x82002DE0u;
  const u64 self64 = ctx.r3.u64;
  const u32 self = u32(self64), par = ctx.r4.u32;
  const auto KS = [&](u32 address) { return SingleValue(LdW(base, address)); };
  const auto KD = [&](u32 address) { return DoubleValue(LdD(base, address)); };
  const auto At = [&](u32 address) { return double(REX_LOAD_F32(address)); };
  const auto Whole = [](double v) { return u64(u32(u64(rex::ppc::fctidz(v)))); };
  const auto Count = [](u32 n) { return double(float(double(i64(u64(n))))); };
  const auto Neg = [](double v) { PPCRegister a{}, b{}; b.f64 = v; REX_FNEG(a, b); return a.f64; };
  (void)kTen;
  G1_ENTER(432);

  ctx.r5.s64 = 84;
  ctx.r3.u64 = self64 + 4u;
  G1_MEMCPY_CONST(84, C::sub_828D7DB0(ctx, base, s));

  // the decay lines' common length, from the word at +4 (milliseconds)
  const u32 decay_ms = LdW(base, par + 4u);
  u64 whole = 1;
  if (decay_ms != 0) {
    ctx.fpscr.disableFlushMode();
    const double rate = double(REX_LOAD_D_F32(self, 88));
    whole = Whole(REX_FMULS(REX_FMULS(rate, Count(decay_ms)), KS(kMilli)));
  }
  G1_FF60(whole);
  const u32 common = ctx.r3.u32 > 4095u ? 4095u : ctx.r3.u32;
  G1_ST(StW(s, base, self + 171784u, common));
  G1_ST(StW(s, base, self + 192452u, common));
  G1_ST(StW(s, base, self + 237664u, common));
  ctx.fpscr.disableFlushMode();
  G1_ST(StW(s, base, self + 282880u, common));

  // the room's size and the four sections
  const double room = double(REX_LOAD_D_F32(par, 80));
  double sized;
  if (room < KS(kFifty)) {
    const double rate = double(REX_LOAD_D_F32(self, 88));
    sized = REX_FMULS(REX_FMULS(REX_FMADDS_KNOWN(room, KS(kRoomSlope), KS(kRoomBase)), KS(kHundredth)), rate);
  } else {
    const double hundredths = REX_FMULS(room, KS(kHundredth));
    sized = REX_FMULS(hundredths, double(REX_LOAD_D_F32(self, 88)));
  }
  const double per_rate = REX_FMULS(sized, KS(kPerRate));
  const double size = per_rate < KS(kLeast) ? KS(kLeast) : per_rate;
  const double doubled = REX_FMULS(size, KS(kTwo));
  const double scale = doubled < KS(kLeast) ? KS(kLeast) : doubled > KS(kOne) ? KS(kOne) : doubled;
  const double opening = double(REX_LOAD_D_F32(par, 76));
  double q1 = KS(kOne), q2 = KS(kOne), q3 = KS(kOne), q4 = KS(kZero);
  if (opening < KS(kSeventyFive)) {
    if (opening < KS(kFifty)) {
      if (opening < KS(kTwentyFive)) {
        q1 = REX_FMULS(opening, KS(kQuarter));
        q2 = KS(kZero);
      } else {
        q2 = REX_FMULS(REX_FSUBS(opening, KS(kTwentyFive)), KS(kQuarter));
      }
      q3 = KS(kZero);
    } else {
      q3 = REX_FMULS(REX_FSUBS(opening, KS(kFifty)), KS(kQuarter));
    }
  } else {
    q4 = REX_FMULS(REX_FSUBS(opening, KS(kSeventyFive)), KS(kQuarter));
  }

  // the delay lines' lengths
  const u64 early_a = Whole(REX_FMULS(scale, KS(0x82246328u)));
  G1_FF60(early_a);
  const u32 line1 = ctx.r3.u32;
  ctx.fpscr.disableFlushMode();
  const double early_b = REX_FMULS_L(scale, KS(0x82246324u));
  G1_ST(StW(s, base, self + 131312u, line1));
  G1_ST(StW(s, base, self + 131324u, line1 - 1u));
  G1_FF60(Whole(early_b));
  const u32 line2 = ctx.r3.u32;
  G1_ST(StW(s, base, self + 133940u, line2));
  G1_ST(StW(s, base, self + 133952u, line2 - 1u));
  const double spread = Count(LdW(base, par + 4u) != 0 ? 9u : 1020u);
  ctx.fpscr.disableFlushMode();
  const u64 early_c = Whole(REX_FMULS_L(spread, scale));
  G1_FF60(early_c);
  G1_ST(StW(s, base, self + 145296u, ctx.r3.u32));
  G1_FF60(early_a);
  const u32 line4 = ctx.r3.u32;
  ctx.fpscr.disableFlushMode();
  const double early_d = REX_FMULS_L(scale, KS(0x82246320u));
  G1_ST(StW(s, base, self + 149432u, line4));
  G1_ST(StW(s, base, self + 149444u, line4 - 1u));
  G1_FF60(Whole(early_d));
  const u32 line5 = ctx.r3.u32;
  G1_ST(StW(s, base, self + 152060u, line5));
  G1_ST(StW(s, base, self + 152072u, line5 - 1u));
  G1_FF60(early_c);
  const u32 line6 = ctx.r3.u32;
  ctx.fpscr.disableFlushMode();
  const double fourth = REX_FMULS_L(q4, scale);
  G1_ST(StW(s, base, self + 163416u, line6));
  G1_FF60(Whole(REX_FMULS(fourth, KS(0x8224631Cu))));
  const u32 line7 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  ctx.fpscr.disableFlushMode();
  const double len8 = REX_FMULS_L(scale, KS(0x82246318u));
  G1_ST(StW(s, base, self + 167544u, line7));
  G1_FF60(Whole(len8));
  const u32 line8 = ctx.r3.u32;
  ctx.fpscr.disableFlushMode();
  const double fourth_size = REX_FMULS_L(q4, size);
  G1_ST(StW(s, base, self + 169616u, line8));
  G1_FF60(Whole(REX_FMULS(fourth_size, KS(0x82246314u))));
  const u32 line9 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  ctx.fpscr.disableFlushMode();
  const double len10 = REX_FMULS_L(fourth, KS(0x82246310u));
  G1_ST(StW(s, base, self + 171772u, line9));
  G1_FF60(Whole(len10));
  const u32 line10 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  ctx.fpscr.disableFlushMode();
  const double len11 = REX_FMULS_L(scale, KS(0x8224630Cu));
  G1_ST(StW(s, base, self + 188212u, line10));
  G1_FF60(Whole(len11));
  const u32 line11 = ctx.r3.u32;
  ctx.fpscr.disableFlushMode();
  const double third_size = REX_FMULS_L(q3, size);
  G1_ST(StW(s, base, self + 190284u, line11));
  G1_FF60(Whole(REX_FMULS(third_size, KS(0x82246308u))));
  const u32 line12 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  ctx.fpscr.disableFlushMode();
  const double second = REX_FMULS_L(q2, scale);
  G1_ST(StW(s, base, self + 192440u, line12));
  G1_FF60(Whole(REX_FMULS(second, KS(0x82246304u))));
  const u32 line13 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  ctx.fpscr.disableFlushMode();
  const double third = REX_FMULS_L(q3, scale);
  G1_ST(StW(s, base, self + 208880u, line13));
  G1_FF60(Whole(REX_FMULS(third, KS(0x82246300u))));
  const u32 line14 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  ctx.fpscr.disableFlushMode();
  const double len15 = REX_FMULS_L(scale, KS(0x822462FCu));
  G1_ST(StW(s, base, self + 217096u, line14 - 1u));
  G1_FF60(Whole(len15));
  G1_ST(StW(s, base, self + 225316u, ctx.r3.u32));
  ctx.fpscr.disableFlushMode();
  G1_FF60(Whole(REX_FMULS_L(fourth, KS(0x822462F8u))));
  const u32 line16 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  ctx.fpscr.disableFlushMode();
  const double first_size = REX_FMULS_L(q1, size);
  G1_ST(StW(s, base, self + 233532u, line16));
  G1_FF60(Whole(REX_FMULS(first_size, KS(0x822462F4u))));
  const u32 line17 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  ctx.fpscr.disableFlushMode();
  const double len18 = REX_FMULS_L(second, KS(0x822462F0u));
  G1_ST(StW(s, base, self + 237652u, line17));
  G1_FF60(Whole(len18));
  const u32 line18 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  ctx.fpscr.disableFlushMode();
  const double len19 = REX_FMULS_L(third, KS(0x822462ECu));
  G1_ST(StW(s, base, self + 254096u, line18));
  G1_FF60(Whole(len19));
  const u32 line19 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  ctx.fpscr.disableFlushMode();
  const double len20 = REX_FMULS_L(fourth, KS(0x822462E8u));
  G1_ST(StW(s, base, self + 262312u, line19));
  G1_FF60(Whole(len20));
  const u32 line20 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  ctx.fpscr.disableFlushMode();
  const double len21 = REX_FMULS_L(fourth, KS(0x822462E4u));
  G1_ST(StW(s, base, self + 270532u, line20));
  G1_FF60(Whole(len21));
  G1_ST(StW(s, base, self + 278748u, ctx.r3.u32));
  ctx.fpscr.disableFlushMode();
  G1_FF60(Whole(REX_FMULS_L(size, KS(0x822462E0u))));
  const u32 line22 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;

  // the feedback gain from the decay time over the mean loop
  u32 loop = LdW(base, self + 190284u) + LdW(base, self + 254096u);
  ctx.fpscr.disableFlushMode();
  const double rate = double(REX_LOAD_D_F32(self, 88));
  loop += LdW(base, self + 188212u);
  loop += LdW(base, self + 278748u);
  loop += LdW(base, self + 270532u);
  loop += LdW(base, self + 237652u);
  loop += LdW(base, self + 171772u);
  loop += LdW(base, self + 262312u);
  loop += LdW(base, self + 225316u);
  loop += LdW(base, self + 217096u);
  loop += LdW(base, self + 169616u);
  loop += LdW(base, self + 233532u);
  loop += LdW(base, self + 167544u);
  loop += LdW(base, self + 208880u);
  loop += line22;
  loop += LdW(base, self + 192440u);
  G1_ST(StW(s, base, self + 282868u, line22));
  const double decay_time = double(REX_LOAD_D_F32(par, 72));
  const double loop_time = REX_FDIVS(Count(loop >> 1), rate);
  const double loops = decay_time / loop_time;
  G1_POW10(KD(kMinusThree) / loops);

  // the coefficient tables
  const u32 set16 = LdW(base, par + 16u), set12 = LdW(base, par + 12u);
  ctx.fpscr.disableFlushMode();
  const double power = ctx.f1.f64 * KD(kHalfD);
  const u32 set8 = LdW(base, par + 8u);
  const double level_a = At((set16 << 2) + 0x822459B8u);
  const double damp_a = At((set16 << 2) + 0x82245700u);
  const double tone_a = At((set16 << 2) + 0x822457B8u);
  const double in_gain = At((set8 << 2) + 0x82245838u);
  const double feedback = REX_FSQRTS_L(power);
  const double cross = REX_FMULS(feedback, KS(kHalf));
  const double tap_l = At((set12 << 2) + 0x822458B8u);
  const double tap_r = At((set8 << 2) + 0x82245938u);
  const double level_a8 = REX_FMULS(level_a, KS(kEighth));
  const u32 set24 = LdW(base, par + 24u);
  const double absorb = REX_FNEG_FUSED(REX_FMADDS_KNOWN(feedback, KS(kCross), -KS(kCrossBase)));
  const u32 set28 = LdW(base, par + 28u), set32 = LdW(base, par + 32u);
  const double tap_l2 = At((set8 << 2) + 0x822458B8u);
  const u32 set20 = LdW(base, par + 20u);
  const double in_gain2 = At((set12 << 2) + 0x82245838u);
  const double tap_r2 = At((set12 << 2) + 0x82245938u);
  const u32 set40 = LdW(base, par + 40u), set36 = LdW(base, par + 36u);
  const double diffuse_a = At((set24 << 2) + 0x82246288u);
  const u32 set44 = LdW(base, par + 44u);
  const double diffuse_b = At((set28 << 2) + 0x82246288u);
  const double damp_a_out = REX_FMULS(damp_a, absorb);
  const double tone_b = At((set20 << 2) + 0x822457B8u);
  const double tone_b_out = REX_FMULS(tone_b, absorb);
  const double tone_a_out = REX_FMULS(tone_a, absorb);
  const double level_b = At((set20 << 2) + 0x822459B8u);
  const u32 pre_ms = LdW(base, par);
  const double damp_b = At((set20 << 2) + 0x82245700u);
  const double cross_back = Neg(cross);
  const double damp_b_out = REX_FMULS(damp_b, absorb);
  const double level_b8 = REX_FMULS(level_b, KS(kEighth));
  const double tone_b8 = REX_FMULS(tone_b_out, KS(kEighth));
  const double tone_a8 = REX_FMULS(tone_a_out, KS(kEighth));
  const u32 by_density = (set32 * 10u + set36) << 2, by_shape = (set40 * 15u + set44) << 2;
  const double late_a = At(by_density + 0x82245A38u);
  const double late_b = At((set44 << 2) + 0x8224577Cu);
  const double late_c = At(by_density + 0x82245C40u);
  const double late_d = At(by_shape + 0x82245E48u);
  const double late_e = At(by_shape + 0x82246068u);
  const double late_f = At((set44 << 2) + 0x822456C4u);

  // the pre-delay: two lines take the new length; one at rest starts at it with a gain of 1
  u32 pre = 1u;
  if (pre_ms != 0) {
    const double rate_now = double(REX_LOAD_D_F32(self, 88));
    pre = u32(Whole(REX_FMULS(REX_FMULS(Count(pre_ms), rate_now), SingleValue(QuietBits(LdW(base, kMilli))))));
  }
  for (const u32 line : {self + 104u, self + 65672u}) {
    const u32 reading = LdW(base, line + 12u), writing = LdW(base, line + 8u);
    G1_ST(StW(s, base, line + 16u, pre));
    if (reading == writing) {
      G1_ST(StW(s, base, line + 8u, pre));
      G1_ST(StW(s, base, line + 4u, QuietBits(LdW(base, kOne))));
    }
  }

  // the coefficients into their records
  const double diffuse_a_back = Neg(diffuse_a);
  G1_ST(StW(s, base, self + 131316u, QuietBits(LdW(base, kFifth))));
  G1_ST(StW(s, base, self + 131328u, QuietBits(LdW(base, kTwoFifths))));
  G1_STF(self + 131340u, in_gain);
  G1_STF(self + 133412u, diffuse_a);
  G1_STF(self + 133408u, diffuse_a_back);
  G1_ST(StW(s, base, self + 133944u, QuietBits(LdW(base, kFifth))));
  G1_ST(StW(s, base, self + 133956u, QuietBits(LdW(base, kThreeFifths))));
  G1_STF(self + 133968u, level_a8);
  G1_STF(self + 142184u, diffuse_a);
  G1_STF(self + 142180u, diffuse_a_back);
  G1_STF(self + 143232u, diffuse_a);
  G1_STF(self + 143228u, diffuse_a_back);
  G1_ST(StW(s, base, self + 149436u, QuietBits(LdW(base, kFifth))));
  G1_STF(self + 145300u, damp_a_out);
  G1_STF(self + 145312u, tone_a_out);
  G1_STF(self + 131304u, tap_l);
  G1_STF(self + 131308u, tap_r);
  G1_STF(self + 149448u, KS(kTwoFifths));
  G1_STF(self + 149460u, in_gain2);
  G1_STF(self + 151532u, diffuse_a);
  G1_STF(self + 151528u, diffuse_a_back);
  G1_STF(self + 152064u, KS(kFifth));
  const double diffuse_b_back = Neg(diffuse_b);
  G1_STF(self + 152076u, KS(kThreeFifths));
  G1_STF(self + 152088u, level_b8);
  G1_STF(self + 160304u, diffuse_a);
  G1_STF(self + 160300u, diffuse_a_back);
  G1_STF(self + 161352u, diffuse_a);
  G1_STF(self + 161348u, diffuse_a_back);
  G1_STF(self + 163420u, damp_b_out);
  G1_STF(self + 163432u, tone_b_out);
  G1_STF(self + 149424u, tap_l2);
  G1_STF(self + 149428u, tap_r2);
  G1_STF(self + 167552u, diffuse_b);
  G1_STF(self + 167548u, diffuse_b_back);
  G1_STF(self + 169624u, diffuse_b);
  G1_STF(self + 169620u, diffuse_b_back);
  G1_STF(self + 171752u, late_e);
  G1_STF(self + 171756u, late_f);
  G1_STF(self + 171692u, late_a);
  G1_STF(self + 171724u, late_d);
  G1_STF(self + 171716u, late_b);
  G1_STF(self + 171720u, late_c);
  G1_STF(self + 188192u, feedback);
  G1_STF(self + 188220u, diffuse_b);
  G1_STF(self + 188216u, diffuse_b_back);
  G1_STF(self + 190292u, diffuse_b);
  G1_STF(self + 190288u, diffuse_b_back);
  G1_STF(self + 192424u, late_f);
  G1_STF(self + 192360u, late_a);
  G1_STF(self + 192384u, late_b);
  G1_STF(self + 192388u, late_c);
  G1_STF(self + 192392u, late_d);
  G1_STF(self + 192420u, late_e);
  G1_STF(self + 208860u, feedback);
  G1_STF(self + 233540u, diffuse_b);
  G1_STF(self + 233536u, diffuse_b_back);
  G1_STF(self + 254076u, cross);
  G1_STF(self + 254080u, cross);
  G1_STF(self + 278756u, diffuse_b);
  G1_STF(self + 278752u, diffuse_b_back);
  G1_STF(self + 299292u, cross_back);
  G1_STF(self + 299296u, cross_back);

  // the output levels
  G1_POW10(double(REX_LOAD_D_F32(par, 68)) * KD(kTwentieth));
  ctx.fpscr.disableFlushMode();
  G1_STF(self + 171788u, REX_FMULS_L(double(float(ctx.f1.f64)), level_a));
  G1_POW10(double(REX_LOAD_D_F32(par, 68)) * KD(kTwentieth));
  ctx.fpscr.disableFlushMode();
  G1_STF(self + 192456u, REX_FMULS_L(double(float(ctx.f1.f64)), level_b));
  G1_POW10(double(REX_LOAD_D_F32(par, 68)) * KD(kTwentieth));
  ctx.fpscr.disableFlushMode();
  G1_STF(self + 237668u, REX_FMULS_L(double(float(ctx.f1.f64)), tone_a8));
  G1_POW10(double(REX_LOAD_D_F32(par, 68)) * KD(kTwentieth));
  ctx.fpscr.disableFlushMode();
  G1_STF(self + 282884u, REX_FMULS_L(double(float(ctx.f1.f64)), tone_b8));
  G1_POW10(double(REX_LOAD_D_F32(par, 64)) * KD(kTwentieth));
  ctx.fpscr.disableFlushMode();
  const double out_diffuse = REX_FMULS_L(diffuse_b, KS(kThreeFifths));
  G1_STF(self + 96u, double(float(ctx.f1.f64)));
  const double out_diffuse_back = Neg(out_diffuse);
  G1_STF(self + 299320u, out_diffuse);
  G1_STF(self + 299316u, out_diffuse_back);
  G1_STF(self + 301392u, out_diffuse);
  G1_STF(self + 301388u, out_diffuse_back);
  G1_STF(self + 303464u, out_diffuse);
  G1_STF(self + 303460u, out_diffuse_back);
  G1_STF(self + 305536u, out_diffuse);
  G1_STF(self + 305532u, out_diffuse_back);

  // the two shelving filters: each of three settings, then the design
  for (const u32 filter : {131240u, 131272u}) {
    for (const u32 field : {4u, 8u, 12u}) {
      G1_ST(StW(s, base, self + filter + field, QuietBits(LdW(base, par + 48u + field))));
      ctx.r3.u64 = self64 + filter;
      G1_CALL(C::sub_82915B90(ctx, base, s));
    }
  }

  // the rear delay, as the pre-delay
  const u32 rear_ms = LdW(base, par + 48u);
  u32 rear = 1u;
  if (rear_ms != 0) {
    ctx.fpscr.disableFlushMode();
    const double rate_now = double(REX_LOAD_D_F32(self, 88));
    rear = u32(Whole(REX_FMULS(REX_FMULS(Count(rear_ms), rate_now), SingleValue(QuietBits(LdW(base, kMilli))))));
  }
  for (const u32 line : {self + 307600u, self + 308656u}) {
    const u32 reading = LdW(base, line + 12u), writing = LdW(base, line + 8u);
    G1_ST(StW(s, base, line + 16u, rear));
    if (reading == writing) {
      G1_ST(StW(s, base, line + 8u, rear));
      G1_ST(StW(s, base, line + 4u, QuietBits(LdW(base, kOne))));
    }
  }
  G1_LEAVE();
  return true;
}
}
#undef G1_FF60
#undef G1_POW10

// sub_8290E360: a read-out of the reverb object (this, what r4, out r6), under the spin lock.
//   what 2: *out = the room's level, the float at this + this[16][4] + 108, as it is shown (times 100, then times 0.01).
//   what 3: *out = the share of the processor the effect used since the last call: the time counter at this+309920 over the time
//           now (sub_826A50A8 into the frame), over the block counter at this+309928 times the block's length (1 / 187.5 s). Both
//           counters are cleared.
//   Anything else: E_INVALIDARG. Returns 0 otherwise.
namespace n_8290E360 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_8290E360)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 self = ctx.r3.u32, out = ctx.r6.u32;
  const u32 what = ctx.r4.u32 & 0xFFu;
  G1_ENTER(176);
  u32 depth = 0;
  u64 irql = 0;
  if (what == 2u) {
    G1_ST(SpinEnter<C>(ctx, base, s, depth, irql));
    ctx.fpscr.disableFlushMode();
    const u32 room = LdW(base, LdW(base, self + 16u) + 4u) + self;
    const double percent = REX_FMULS(double(REX_LOAD_D_F32(room, 108)), SingleValue(REX_RO_U32(0x8218CE54, 0x42C80000)));
    G1_ST(SpinLeaveHeld<C>(ctx, base, s, depth, irql));
    ctx.fpscr.disableFlushMode();
    G1_STF(out, REX_FMULS_L(percent, SingleValue(REX_RO_U32(0x82258A4C, 0x3C23D70A))));
  } else if (what == 3u) {
    const u32 used_time = self + 309920u, block_count = self + 309928u;
    ctx.r3.s64 = i64(sp1) + 80;
    G1_CALL(C::__imp__sub_826A50A8(ctx, base, s));
    G1_ST(SpinEnter<C>(ctx, base, s, depth, irql));
    const double now = double(i64(LdD(base, sp1 + 80u)));
    const double used = double(i64(LdD(base, used_time)));
    const double blocks = double(i64(LdD(base, block_count)));
    ctx.fpscr.disableFlushMode();
    const double share = used / now;
    const double span = blocks * DoubleValue(REX_RO_U64(0x82245388, 0x3F75D867C3ECE2A5ull));
    G1_STF(out, REX_FDIVS_L(share, span));
    G1_ST(StD(s, base, used_time, 0));
    G1_ST(StD(s, base, block_count, 0));
    depth = LdW(base, kLock + 4u);
    G1_ST(SpinLeave<C>(ctx, base, s, depth, false));
  } else {
    ctx.r3.u64 = kEInvalidArg;
    G1_LEAVE();
    return true;
  }
  ctx.r3.u64 = 0;
  G1_LEAVE();
  return true;
}
}

// sub_8290E588: a setting of the reverb object (this, what r4, r6 = a pointer to the value), handed over under the spin lock (taken
// twice, as the original nests it) with a "changed" byte for the audio thread to pick up.
//   what 0: the full parameter block: the 84-byte internal form is made in the frame (sub_82915B10 presets it) from the caller's
//           record: a word, twelve bytes widened to words (byte 5 last), six floats as they are, the float at +40 times 100 and the
//           one at +44 times 3.28 (metres to feet), copied to this+68; byte this[205] = 1.
//   what 1: 48 bytes copied to this+152; byte this[206] = 1.
//   what 2: one float times 100 to this[200]; byte this[204] = 1.
//   Anything else: E_INVALIDARG. Returns 0 otherwise.
namespace n_8290E588 {

#if PGR4_SDK_AUDIO_G1_OFF || defined(PGR4_SDK_AUDIO_G1_OFF_8290E588)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self64 = ctx.r3.u64;
  const u32 self = u32(self64), value = ctx.r6.u32;
  const u32 what = ctx.r4.u32 & 0xFFu;
  G1_ENTER(240);
  u32 depth = 0;
  u64 unused = 0;
  if (what == 0) {
    const u32 record = sp1 + 80u;
    ctx.r3.s64 = i64(record);
    const u32 from = LdW(base, value);
    G1_CALL(C::__imp__sub_82915B10(ctx, base, s));
    G1_ST(StWs(s, base, record, LdW(base, from)));
    G1_ST(StWs(s, base, record + 4u, LdB(base, from + 4u)));
    for (u32 i = 0; i < 10u; ++i) G1_ST(StWs(s, base, record + 8u + 4u * i, LdB(base, from + 6u + i)));
    G1_ST(StWs(s, base, record + 48u, LdB(base, from + 5u)));
    for (u32 i = 0; i < 6u; ++i) G1_ST(StWs(s, base, record + 52u + 4u * i, QuietBits(LdW(base, from + 16u + 4u * i))));
    ctx.fpscr.disableFlushMode();
    G1_STFS(record + 76u, REX_FMULS(double(REX_LOAD_D_F32(from, 40)), SingleValue(REX_RO_U32(0x8218CE54, 0x42C80000))));
    G1_STFS(record + 80u, REX_FMULS(double(REX_LOAD_D_F32(from, 44)), SingleValue(REX_RO_U32(0x82245390, 0x4051F948))));
    G1_ST(SpinEnter<C>(ctx, base, s, depth, unused));
    G1_ST(SpinEnter<C>(ctx, base, s, depth, unused));
    ctx.r3.u64 = self64 + 68u;
    ctx.r4.s64 = i64(record);
    ctx.r5.s64 = 84;
    G1_MEMCPY_CONST(84, C::sub_828D7DB0(ctx, base, s));
    G1_ST(StB(s, base, self + 205u, 1));
  } else if (what == 1u) {
    const u32 from = LdW(base, value);
    G1_ST(SpinEnter<C>(ctx, base, s, depth, unused));
    G1_ST(SpinEnter<C>(ctx, base, s, depth, unused));
    ctx.r3.u64 = self64 + 152u;
    ctx.r5.s64 = 48;
    ctx.r4.u64 = from;
    G1_MEMCPY_CONST(48, C::sub_828D7DB0(ctx, base, s));
    G1_ST(StB(s, base, self + 206u, 1));
  } else if (what == 2u) {
    ctx.fpscr.disableFlushMode();
    const double level = double(REX_LOAD_D_F32(value, 0));
    G1_ST(SpinEnter<C>(ctx, base, s, depth, unused));
    G1_ST(SpinEnter<C>(ctx, base, s, depth, unused));
    ctx.fpscr.disableFlushMode();
    G1_STF(self + 200u, REX_FMULS_L(level, SingleValue(REX_RO_U32(0x8218CE54, 0x42C80000))));
    G1_ST(StB(s, base, self + 204u, 1));
  } else {
    ctx.r3.u64 = kEInvalidArg;
    G1_LEAVE();
    return true;
  }
  depth = LdW(base, kLock + 4u);
  G1_ST(SpinLeave<C>(ctx, base, s, depth, true));
  G1_ST(SpinLeave<C>(ctx, base, s, depth, false));
  ctx.r3.u64 = 0;
  G1_LEAVE();
  return true;
}
}

// sub_82912A88 (the mixer's block routine) has its native in fast/pgr4_fast_router.h (n_82912A88_v2); where that one declines, the
// recompiled code runs.

}  // namespace pgr4_sdk_audio_g1

namespace n_8290E34C = pgr4_sdk_audio_g1::n_8290E34C;
namespace n_8290E350 = pgr4_sdk_audio_g1::n_8290E350;
namespace n_8290E2C0 = pgr4_sdk_audio_g1::n_8290E2C0;
namespace n_82912180 = pgr4_sdk_audio_g1::n_82912180;
namespace n_82911DB0 = pgr4_sdk_audio_g1::n_82911DB0;
namespace n_8290FF90 = pgr4_sdk_audio_g1::n_8290FF90;
namespace n_82911E38 = pgr4_sdk_audio_g1::n_82911E38;
namespace n_82911DC8 = pgr4_sdk_audio_g1::n_82911DC8;
namespace n_82912198 = pgr4_sdk_audio_g1::n_82912198;
namespace n_829121A8 = pgr4_sdk_audio_g1::n_829121A8;
namespace n_82913258 = pgr4_sdk_audio_g1::n_82913258;
namespace n_829121B8 = pgr4_sdk_audio_g1::n_829121B8;
namespace n_829121E0 = pgr4_sdk_audio_g1::n_829121E0;
namespace n_829133C0 = pgr4_sdk_audio_g1::n_829133C0;
namespace n_82913470 = pgr4_sdk_audio_g1::n_82913470;
namespace n_829133D0 = pgr4_sdk_audio_g1::n_829133D0;
namespace n_82913480 = pgr4_sdk_audio_g1::n_82913480;
namespace n_829157A0 = pgr4_sdk_audio_g1::n_829157A0;
namespace n_82915FD0 = pgr4_sdk_audio_g1::n_82915FD0;
namespace n_82915FD8 = pgr4_sdk_audio_g1::n_82915FD8;
namespace n_82915570 = pgr4_sdk_audio_g1::n_82915570;
namespace n_82915400 = pgr4_sdk_audio_g1::n_82915400;
namespace n_82915428 = pgr4_sdk_audio_g1::n_82915428;
namespace n_82912E58 = pgr4_sdk_audio_g1::n_82912E58;
namespace n_82913490 = pgr4_sdk_audio_g1::n_82913490;
namespace n_82911E78 = pgr4_sdk_audio_g1::n_82911E78;
namespace n_82912A60 = pgr4_sdk_audio_g1::n_82912A60;
namespace n_82911A98 = pgr4_sdk_audio_g1::n_82911A98;
namespace n_82915CF8 = pgr4_sdk_audio_g1::n_82915CF8;
namespace n_82915D60 = pgr4_sdk_audio_g1::n_82915D60;
namespace n_82915DC8 = pgr4_sdk_audio_g1::n_82915DC8;
namespace n_82915E30 = pgr4_sdk_audio_g1::n_82915E30;
namespace n_82915E98 = pgr4_sdk_audio_g1::n_82915E98;
namespace n_82915F00 = pgr4_sdk_audio_g1::n_82915F00;
namespace n_82915F68 = pgr4_sdk_audio_g1::n_82915F68;
namespace n_82915B10 = pgr4_sdk_audio_g1::n_82915B10;
namespace n_82914608 = pgr4_sdk_audio_g1::n_82914608;
namespace n_829146D8 = pgr4_sdk_audio_g1::n_829146D8;
namespace n_829147C0 = pgr4_sdk_audio_g1::n_829147C0;
namespace n_82914840 = pgr4_sdk_audio_g1::n_82914840;
namespace n_82914890 = pgr4_sdk_audio_g1::n_82914890;
namespace n_82914D30 = pgr4_sdk_audio_g1::n_82914D30;
namespace n_82914D68 = pgr4_sdk_audio_g1::n_82914D68;
namespace n_82914E18 = pgr4_sdk_audio_g1::n_82914E18;
namespace n_82914E58 = pgr4_sdk_audio_g1::n_82914E58;
namespace n_82914E78 = pgr4_sdk_audio_g1::n_82914E78;
namespace n_82914F00 = pgr4_sdk_audio_g1::n_82914F00;
namespace n_82914F38 = pgr4_sdk_audio_g1::n_82914F38;
namespace n_829156C8 = pgr4_sdk_audio_g1::n_829156C8;
namespace n_829148E8 = pgr4_sdk_audio_g1::n_829148E8;
namespace n_82914B28 = pgr4_sdk_audio_g1::n_82914B28;
namespace n_82914BD0 = pgr4_sdk_audio_g1::n_82914BD0;
namespace n_82914DA0 = pgr4_sdk_audio_g1::n_82914DA0;
namespace n_82914C58 = pgr4_sdk_audio_g1::n_82914C58;
namespace n_829157B0 = pgr4_sdk_audio_g1::n_829157B0;
namespace n_82914978 = pgr4_sdk_audio_g1::n_82914978;
namespace n_82914398 = pgr4_sdk_audio_g1::n_82914398;
namespace n_82915028 = pgr4_sdk_audio_g1::n_82915028;
namespace n_829152C0 = pgr4_sdk_audio_g1::n_829152C0;
namespace n_82915170 = pgr4_sdk_audio_g1::n_82915170;
namespace n_82911800 = pgr4_sdk_audio_g1::n_82911800;
namespace n_82911DA8 = pgr4_sdk_audio_g1::n_82911DA8;
namespace n_82912130 = pgr4_sdk_audio_g1::n_82912130;
namespace n_82913250 = pgr4_sdk_audio_g1::n_82913250;
namespace n_82913268 = pgr4_sdk_audio_g1::n_82913268;
namespace n_82915AF0 = pgr4_sdk_audio_g1::n_82915AF0;
namespace n_82915B00 = pgr4_sdk_audio_g1::n_82915B00;
namespace n_829142D0 = pgr4_sdk_audio_g1::n_829142D0;
namespace n_829156B0 = pgr4_sdk_audio_g1::n_829156B0;
namespace n_82913198 = pgr4_sdk_audio_g1::n_82913198;
namespace n_829131C0 = pgr4_sdk_audio_g1::n_829131C0;
namespace n_8290FF38 = pgr4_sdk_audio_g1::n_8290FF38;
namespace n_82911788 = pgr4_sdk_audio_g1::n_82911788;
namespace n_82911970 = pgr4_sdk_audio_g1::n_82911970;
namespace n_82915A98 = pgr4_sdk_audio_g1::n_82915A98;
namespace n_82913A40 = pgr4_sdk_audio_g1::n_82913A40;
namespace n_829134D8 = pgr4_sdk_audio_g1::n_829134D8;
namespace n_829131E8 = pgr4_sdk_audio_g1::n_829131E8;
namespace n_82911E48 = pgr4_sdk_audio_g1::n_82911E48;
namespace n_829119E8 = pgr4_sdk_audio_g1::n_829119E8;
namespace n_82911BC8 = pgr4_sdk_audio_g1::n_82911BC8;
namespace n_82911CF0 = pgr4_sdk_audio_g1::n_82911CF0;
namespace n_82911C30 = pgr4_sdk_audio_g1::n_82911C30;
namespace n_8290E2D8 = pgr4_sdk_audio_g1::n_8290E2D8;
namespace n_82912138 = pgr4_sdk_audio_g1::n_82912138;
namespace n_8290E330 = pgr4_sdk_audio_g1::n_8290E330;
namespace n_829153E0 = pgr4_sdk_audio_g1::n_829153E0;
namespace n_82911BA8 = pgr4_sdk_audio_g1::n_82911BA8;
namespace n_829121C8 = pgr4_sdk_audio_g1::n_829121C8;
namespace n_82911FA0 = pgr4_sdk_audio_g1::n_82911FA0;
namespace n_829120A0 = pgr4_sdk_audio_g1::n_829120A0;
namespace n_82912FA8 = pgr4_sdk_audio_g1::n_82912FA8;
namespace n_829130A0 = pgr4_sdk_audio_g1::n_829130A0;
namespace n_82913270 = pgr4_sdk_audio_g1::n_82913270;
namespace n_829132C0 = pgr4_sdk_audio_g1::n_829132C0;
namespace n_82913310 = pgr4_sdk_audio_g1::n_82913310;
namespace n_82913AC8 = pgr4_sdk_audio_g1::n_82913AC8;
namespace n_82911DD8 = pgr4_sdk_audio_g1::n_82911DD8;
namespace n_82911AF0 = pgr4_sdk_audio_g1::n_82911AF0;
namespace n_82911EC0 = pgr4_sdk_audio_g1::n_82911EC0;
namespace n_82912EA0 = pgr4_sdk_audio_g1::n_82912EA0;
namespace n_829121E8 = pgr4_sdk_audio_g1::n_829121E8;
namespace n_82915460 = pgr4_sdk_audio_g1::n_82915460;
namespace n_82915720 = pgr4_sdk_audio_g1::n_82915720;
namespace n_82913B28 = pgr4_sdk_audio_g1::n_82913B28;
namespace n_82913B78 = pgr4_sdk_audio_g1::n_82913B78;
namespace n_82913BE0 = pgr4_sdk_audio_g1::n_82913BE0;
namespace n_82913C48 = pgr4_sdk_audio_g1::n_82913C48;
namespace n_82913CB8 = pgr4_sdk_audio_g1::n_82913CB8;
namespace n_82913D10 = pgr4_sdk_audio_g1::n_82913D10;
namespace n_82913D68 = pgr4_sdk_audio_g1::n_82913D68;
namespace n_82913DC0 = pgr4_sdk_audio_g1::n_82913DC0;
namespace n_82913EC0 = pgr4_sdk_audio_g1::n_82913EC0;
namespace n_82913F18 = pgr4_sdk_audio_g1::n_82913F18;
namespace n_82913F80 = pgr4_sdk_audio_g1::n_82913F80;
namespace n_82913FD8 = pgr4_sdk_audio_g1::n_82913FD8;
namespace n_82914030 = pgr4_sdk_audio_g1::n_82914030;
namespace n_82914088 = pgr4_sdk_audio_g1::n_82914088;
namespace n_82914100 = pgr4_sdk_audio_g1::n_82914100;
namespace n_82913E20 = pgr4_sdk_audio_g1::n_82913E20;
namespace n_82913E78 = pgr4_sdk_audio_g1::n_82913E78;
namespace n_829142D8 = pgr4_sdk_audio_g1::n_829142D8;
namespace n_82914338 = pgr4_sdk_audio_g1::n_82914338;
namespace n_82914178 = pgr4_sdk_audio_g1::n_82914178;
namespace n_82914250 = pgr4_sdk_audio_g1::n_82914250;
namespace n_82913668 = pgr4_sdk_audio_g1::n_82913668;
namespace n_82913730 = pgr4_sdk_audio_g1::n_82913730;
namespace n_82913950 = pgr4_sdk_audio_g1::n_82913950;
namespace n_82913820 = pgr4_sdk_audio_g1::n_82913820;
namespace n_82913530 = pgr4_sdk_audio_g1::n_82913530;
namespace n_829158D0 = pgr4_sdk_audio_g1::n_829158D0;
namespace n_82911648 = pgr4_sdk_audio_g1::n_82911648;
namespace n_829122B0 = pgr4_sdk_audio_g1::n_829122B0;
namespace n_82912408 = pgr4_sdk_audio_g1::n_82912408;
namespace n_82912660 = pgr4_sdk_audio_g1::n_82912660;
namespace n_82912790 = pgr4_sdk_audio_g1::n_82912790;
namespace n_82912F78 = pgr4_sdk_audio_g1::n_82912F78;
namespace n_82913360 = pgr4_sdk_audio_g1::n_82913360;
namespace n_82911808 = pgr4_sdk_audio_g1::n_82911808;
namespace n_82915588 = pgr4_sdk_audio_g1::n_82915588;
namespace n_82914660 = pgr4_sdk_audio_g1::n_82914660;
namespace n_829145B0 = pgr4_sdk_audio_g1::n_829145B0;
namespace n_829146E8 = pgr4_sdk_audio_g1::n_829146E8;
namespace n_82914F58 = pgr4_sdk_audio_g1::n_82914F58;
namespace n_829143B0 = pgr4_sdk_audio_g1::n_829143B0;
namespace n_829150A8 = pgr4_sdk_audio_g1::n_829150A8;
namespace n_829133E0 = pgr4_sdk_audio_g1::n_829133E0;
namespace n_82913428 = pgr4_sdk_audio_g1::n_82913428;
namespace n_82915B90 = pgr4_sdk_audio_g1::n_82915B90;
namespace n_82915FF0 = pgr4_sdk_audio_g1::n_82915FF0;
namespace n_8290E360 = pgr4_sdk_audio_g1::n_8290E360;
namespace n_8290E588 = pgr4_sdk_audio_g1::n_8290E588;

}  // namespace banjo::hand
