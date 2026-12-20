// Project Gotham Racing 3 (XDK 2.0.2099, title 4D5307D1): hand-written natives of the XAudio library's glue code (slice G1, 0x8240F000
// to 0x82416000: accessors and setters, the zlib inflate routines the library carries, the COM-style object constructors,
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
// Kill switches, all default on: -DPGR3_SDK_AUDIO_G1_OFF=1 (every native here) or -DPGR3_SDK_AUDIO_G1_OFF_<ADDRESS>=1.
#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <rex/ppc/diet_ops.h>

#include <rex/ppc/context.h>
#include <simde/x86/sse2.h>
#include "cpu/banjo_hot_common.h"

#ifndef PGR3_SDK_AUDIO_G1_OFF
#define PGR3_SDK_AUDIO_G1_OFF 0
#endif

#ifdef PGR3_CALL_VIRTUAL
#define G1_CALL_VIRTUAL(fn) PGR3_CALL_VIRTUAL(fn)
#else
#define G1_CALL_VIRTUAL(fn) REX_CALL_INDIRECT_FUNC(fn)
#endif

namespace banjo::hand {

namespace pgr3_sdk_audio_g1 {

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;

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

// ---------------------------------------------------------------------------------------------------------------------
// Accessors, setters and small leaves (no calls). Classes of the first agent's map corrected where the instructions say
// otherwise; each header comment names what the function is from its instructions.
// ---------------------------------------------------------------------------------------------------------------------

// sub_8240FED4: an empty method (blr).
namespace n_8240FED4 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_8240FED4)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict, u8*, S&) { if (kOff) return false; return true; }
}

// sub_8240FED8: GetX(this, out): *out = this->field8; returns S_OK (0).
namespace n_8240FED8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_8240FED8)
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

// sub_8240FE40 / 82412738 / 82412B88: a descriptor fill: out->b0 = kind, out->h2 = value, out->b4 = 0; returns 0.
namespace n_8240FE40 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_8240FE40)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 d = ctx.r4.u32;
  G1_ST(StB(s, base, d, 6));
  G1_ST(StH(s, base, d + 2u, 3750));
  G1_ST(StB(s, base, d + 4u, 0));
  ctx.r3.u64 = 0;
  return true;
}
}
namespace n_82412738 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412738)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 d = ctx.r4.u32;
  G1_ST(StH(s, base, d + 2u, 0));
  G1_ST(StB(s, base, d, 2));
  G1_ST(StB(s, base, d + 4u, 0));
  ctx.r3.u64 = 0;
  return true;
}
}
namespace n_82412B88 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412B88)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 d = ctx.r4.u32;
  G1_ST(StH(s, base, d + 2u, 0));
  G1_ST(StB(s, base, d, 6));
  G1_ST(StB(s, base, d + 4u, 0));
  ctx.r3.u64 = 0;
  return true;
}
}

// sub_82410408: *out = 0x4CA58 (the effect's state size, 314,968); returns 0.
namespace n_82410408 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82410408)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G1_ST(StW(s, base, ctx.r4.u32, 0x4CA58u));
  ctx.r3.u64 = 0;
  return true;
}
}

// sub_82412B28: AddRef of the second interface (this + 4 holds the count at +4 of itself): r3 = ++*(this+8).
namespace n_82412B28 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412B28)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 a = ctx.r3.u32 + 8u;
  const u64 n = u64(LdW(base, a)) + 1u;  // addi r3,r10,1 on the zero-extended word: no 32-bit wrap in the register
  ctx.r3.u64 = n;
  G1_ST(StW(s, base, a, u32(n)));
  return true;
}
}

// sub_82412BA8 / 82413450: *out = byte at this+32 / this+152; returns 0.   sub_82412BB8: byte at this+32 = value; returns 0.
namespace n_82412BA8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412BA8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 v = LdB(base, ctx.r3.u32 + 32u);
  ctx.r3.u64 = 0;
  G1_ST(StB(s, base, ctx.r4.u32, v));
  return true;
}
}
namespace n_82413450 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413450)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 v = LdB(base, ctx.r3.u32 + 152u);
  ctx.r3.u64 = 0;
  G1_ST(StB(s, base, ctx.r4.u32, v));
  return true;
}
}
namespace n_82412BB8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412BB8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32, v = ctx.r4.u32;
  ctx.r3.u64 = 0;
  G1_ST(StB(s, base, o + 32u, v));
  return true;
}
}

// sub_82412BE8: *out = this - 4 (the outer object of an interface at +4); r3 unchanged.
namespace n_82412BE8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412BE8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G1_ST(StW(s, base, ctx.r4.u32, ctx.r3.u32 - 4u));
  return true;
}
}

// sub_82413598 / 82413B8: *out = float at this+92 / this+96 (lfs then stfs: a signalling NaN comes out quiet); returns 0.
namespace n_82413598 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413598)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 w = LdW(base, ctx.r3.u32 + 92u);
  ctx.r3.u64 = 0;
  G1_ST(StW(s, base, ctx.r4.u32, QuietBits(w)));
  return true;
}
}
namespace n_824135B8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824135B8)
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
// sub_824135A8 / 824135C8: float at this+92 / this+96 = f1 (stfs: the generated code's REX_STORE_D_F32ANY_C); returns 0.
namespace n_824135A8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824135A8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 a = ctx.r3.u32 + 92u;
  ctx.r3.u64 = 0;
  if (!s.Note(a, 4)) [[unlikely]] return true;
  REX_STORE_D_F32ANY(a, 0, ctx.f1.f64);
  ::banjo::hot::Card(base, a, 1);
  return true;
}
}
namespace n_824135C8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824135C8)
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

// sub_82414550: an empty method (blr).
namespace n_82414550 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414550)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict, u8*, S&) { if (kOff) return false; return true; }
}

// sub_82414568: this->word4 = 0.
namespace n_82414568 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414568)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G1_ST(StW(s, base, ctx.r3.u32 + 4u, 0));
  return true;
}
}

// sub_824149B0: this->vtable = 0x820EF998 (the base class's vtable, set by a destructor chain).
namespace n_824149B0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824149B0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  G1_ST(StW(s, base, ctx.r3.u32, 0x820EF998u));
  return true;
}
}

// sub_824151E0: this->word100 = value.
namespace n_824151E0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824151E0)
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

// sub_824151E8: this->float92 = f1 * 0.01f (the constant is the float at 0x820011E0; fmuls then stfs).
namespace n_824151E8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824151E8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  REX_FLUSH_KNOWN_OFF();
  const double k = double(std::bit_cast<float>(LdW(base, 0x820011E0u)));
  const double p = REX_FMULS_L(ctx.f1.f64, k);
  G1_ST(StW(s, base, ctx.r3.u32 + 92u, std::bit_cast<u32>(float(p))));
  return true;
}
}

// sub_82414780: *out = this ? this + 8 : 0 (an interface pointer from an object pointer); r3 unchanged.
namespace n_82414780 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414780)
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

// sub_82414610 / 82414638: the three words at this+20, +24, +28 (a buffer's format: sample rate, channels...) to out[0..2];
// returns 0. 82414638 takes an interface pointer (this - 8, null stays null).
namespace n_82414610 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414610)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32, d = ctx.r4.u32;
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
namespace n_82414638 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414638)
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

// sub_82413550: copies 14 words from this+32 to out (if out != 0), then the byte at this+153 to *flag (if flag != 0); returns 0.
namespace n_82413550 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413550)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32, d = ctx.r4.u32, f = ctx.r5.u32;
  if (d != 0) {
    for (u32 i = 0; i < 14; ++i) {  // word by word, as the original: the destination may overlap the source
      const u32 w = LdW(base, o + 32u + 4u * i);
      G1_ST(StW(s, base, d + 4u * i, w));
    }
  }
  if (f != 0) {
    const u32 b = LdB(base, o + 153u);
    G1_ST(StB(s, base, f, b));
  }
  ctx.r3.u64 = 0;
  return true;
}
}

// sub_82413040: *out = 12 * (max(byte this+8, byte at *(this+12)) + 3) (the size of a channel-mixer block; the second
// byte only if the pointer at +12 is not null); returns 0.
namespace n_82413040 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413040)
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
  const u32 k = m + 3u;
  ctx.r3.u64 = 0;
  G1_ST(StW(s, base, ctx.r4.u32, (k + 2u * k) << 2));
  return true;
}
}

// sub_824135D8: the byte distance of a list node from its anchor: node = this (r4 == 0) or *(this+8) + r4; the link is
// word 0 (r5 != 0) or word 4; r3 = link - *(this+8), or 0 when the link is this itself. (64-bit subtract as the original.)
namespace n_824135D8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824135D8)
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

// ---------------------------------------------------------------------------------------------------------------------
// Constructors that only store (no calls), table lookups, fills.
// ---------------------------------------------------------------------------------------------------------------------

// sub_8240F938: zlib's inflate_trees_fixed: *bl = word0, *bd = word1 of the fixed-table block at 0x825291F0, *tl = block + 8,
// *td = block + 4104 (the arguments r3..r6 are the four out pointers); the result in r3 is a dead definition of the build.
namespace n_8240F938 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_8240F938)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  constexpr u32 kBlock = 0x825291F0u;
  const u32 w0 = LdW(base, kBlock), w1 = LdW(base, kBlock + 4u);
  G1_ST(StW(s, base, ctx.r3.u32, w0));
  REX_DEAD_DEF(r3, ctx.r3.s64 = 0);
  G1_ST(StW(s, base, ctx.r4.u32, w1));
  G1_ST(StW(s, base, ctx.r5.u32, kBlock + 8u));
  G1_ST(StW(s, base, ctx.r6.u32, kBlock + 4104u));
  return true;
}
}

// sub_82412810: a base-class constructor of the interface objects: word8 = 1, word12 = *(r4 + 4) (the owner), the two
// vtable words 0 / 4 = 0x820EFA30 / 0x820EFA14 (word 4 first holds 0x820EF9AC for a moment, as in the original).
namespace n_82412810 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412810)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  G1_ST(StW(s, base, o + 8u, 1));
  G1_ST(StW(s, base, o + 4u, 0x820EF9ACu));
  const u32 owner = LdW(base, ctx.r4.u32 + 4u);
  G1_ST(StW(s, base, o + 12u, owner));
  G1_ST(StW(s, base, o, 0x820EFA30u));
  G1_ST(StW(s, base, o + 4u, 0x820EFA14u));
  return true;
}
}

// sub_824125A0: the destructor body of the voice object (r3 = the object): vtable words 0 / 4 = 0x820EF9F4 / 0x820EF9D8, then the
// virtual-base adjustment through the sub-object at +16 (its vtable's word 4 is the offset): *(this + 16 + 52 + off - 52)
// = 0x820EF9D4 with off = *(*(this+16) + 4), the word at this+68 = 0x820EFC40, word 4 = 0x820EF998.
namespace n_824125A0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824125A0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  G1_ST(StW(s, base, o, 0x820EF9F4u));
  G1_ST(StW(s, base, o + 4u, 0x820EF9D8u));
  const u32 r11 = o + 68u;
  const u32 vt = LdW(base, o + 16u);
  const u32 adj = LdW(base, vt + 4u);
  G1_ST(StW(s, base, (adj + r11) - 52u, 0x820EF9D4u));
  G1_ST(StW(s, base, r11, 0x820EFC40u));
  G1_ST(StW(s, base, o + 4u, 0x820EF998u));
  return true;
}
}

// sub_82414D20: the default effect parameters (r3 = the parameter block): ints and floats, the floats read from the image
// (0x820EFC58 / 5C / 60 / 64) and stored as lfs / stfs leave them.
namespace n_82414D20 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414D20)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  const u32 fb12 = LdW(base, 0x820EFC58u), fb11 = LdW(base, 0x820EFC60u);
  G1_ST(StW(s, base, o + 52u, QuietBits(fb12)));
  G1_ST(StW(s, base, o, 5));
  G1_ST(StW(s, base, o + 72u, QuietBits(fb11)));
  G1_ST(StW(s, base, o + 4u, 5));
  G1_ST(StW(s, base, o + 8u, 6));
  const u32 fb0 = LdW(base, 0x820EFC5Cu);
  const u32 fb13 = LdW(base, 0x820EFC64u);
  G1_ST(StW(s, base, o + 56u, QuietBits(fb0)));
  G1_ST(StW(s, base, o + 12u, 6));
  G1_ST(StW(s, base, o + 60u, QuietBits(fb0)));
  G1_ST(StW(s, base, o + 48u, 5));
  G1_ST(StW(s, base, o + 64u, QuietBits(fb0)));
  G1_ST(StW(s, base, o + 68u, QuietBits(fb0)));
  G1_ST(StW(s, base, o + 24u, 8));
  G1_ST(StW(s, base, o + 76u, QuietBits(fb13)));
  G1_ST(StW(s, base, o + 28u, 8));
  G1_ST(StW(s, base, o + 80u, QuietBits(fb13)));
  G1_ST(StW(s, base, o + 32u, 8));
  G1_ST(StW(s, base, o + 36u, 4));
  G1_ST(StW(s, base, o + 40u, 8));
  G1_ST(StW(s, base, o + 44u, 4));
  return true;
}
}

// sub_824148D8: GetSize(format, out): for a PCM format (byte 0 == 0) the byte size of one 256-sample-frame buffer
// 36 + 4 * (4 + channels * (256 / (48000 / rate) & 0xFFFF)), else 36; returns 0. Declines a rate of 0 or above 48000 (the
// original's twllei traps there).
namespace n_824148D8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824148D8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  u32 r11 = 0;
  if (LdB(base, o) == 0) {
    const u32 rate = LdW(base, o + 8u), ch = LdB(base, o + 5u);
    if (rate == 0) [[unlikely]] return false;
    const u32 q = 48000u / rate;
    if (q == 0) [[unlikely]] return false;
    const u32 frames = (256u / q) & 0xFFFFu;
    const int64_t prod = int64_t(int32_t(frames)) * int64_t(int32_t(ch));
    r11 = u32(uint32_t(prod + 4) << 2);
  }
  G1_ST(StW(s, base, ctx.r4.u32, r11 + 36u));
  ctx.r3.u64 = 0;
  return true;
}
}

// sub_824149C0: the channel-layout table lookup (r3 = source channels, r4 = destination channels as bytes, r5 = out record):
// for a supported pair stores the byte (the layout's channel count) at out+0 and the pointer to the mix matrix at out+4
// (matrices in the table at 0x820EFB90: +0, +48, +96, +144), returns out; otherwise returns 0 and writes nothing.
namespace n_824149C0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824149C0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  constexpr u32 T = 0x820EFB90u;
  const u32 a = ctx.r3.u32 & 0xFFu, b = ctx.r4.u32 & 0xFFu, out = ctx.r5.u32;
  u32 byte = 0, ptr = 0;
  bool ok = false;
  if (a != 0 && b != 0) {
    if (a == b) { if (a <= 6) { byte = ctx.r3.u8; ptr = T + 48u; ok = true; } }
    else if (b == 1) { if (a <= 6) { byte = ctx.r3.u8; ptr = T + 96u; ok = true; } }
    else if (a == 1) { if (b == 2 || b == 4 || b == 6) { byte = 2; ptr = T; ok = true; } }
    else if (a == 2) { if (b == 4 || b == 6) { byte = 2; ptr = T + 48u; ok = true; } }
    else if (a == 4) { if (b == 6) { byte = 4; ptr = T + 144u; ok = true; } }
  }
  if (!ok) { ctx.r3.u64 = 0; return true; }
  G1_ST(StB(s, base, out, byte));
  ctx.r3.u64 = ctx.r5.u64;
  G1_ST(StW(s, base, out + 4u, ptr));
  return true;
}
}

// The store cards of `count` consecutive stores of `size` bytes from `a`: each store marks the page of its first byte.
[[gnu::always_inline]] inline void CardStores(u8* base, u32 a, u32 count, u32 size) {
  if (!count) return;
  const u32 last = a + (count - 1u) * size;
  ::banjo::hot::Card(base, a, 1);
  for (u32 p = (a >> 12) + 1; p <= (last >> 12); ++p) ::banjo::hot::Card(base, p << 12, 1);
}

// [a, a + n) is one stretch of host memory (no wrap round 4 GB, not across the physical-view boundary). n >= 1.
[[gnu::always_inline]] inline bool Straight(u32 a, u64 n) {
  if (u64(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(u32(a + n - 1u));
}

// The delay-line preload (sub_82414F08 / 70 / FD8 / 15040 / 150A8 / 15110 / 15178): r3 = a ring buffer object whose float at +4 is
// the fill value; 8 * N floats from +8 are set to it (the original: N iterations of 8 lfs / stfs from +4, each store carded),
// then word 0 = 0 (the ring position). N = 2048, 64, 16, 256, 32, 128, 512. Declines a ring that is not one stretch of memory.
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
namespace n_82414F08 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414F08)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<2048>(ctx, base, s); }
}
namespace n_82414F70 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414F70)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<64>(ctx, base, s); }
}
namespace n_82414FD8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414FD8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<16>(ctx, base, s); }
}
namespace n_82415040 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82415040)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<256>(ctx, base, s); }
}
namespace n_824150A8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824150A8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<32>(ctx, base, s); }
}
namespace n_82415110 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82415110)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<128>(ctx, base, s); }
}
namespace n_82415178 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82415178)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<512>(ctx, base, s); }
}

// ---------------------------------------------------------------------------------------------------------------------
// Functions that make calls (C = the tree's Calls struct: C::sub_X, C::__imp__sub_X, C::__imp__<kernel import>; indirect calls
// through G1_VCALL). Helpers for the original's frame: the back chain (REX_CHAIN_STORE) and r1 moved while a callee runs.
// ---------------------------------------------------------------------------------------------------------------------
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

// An adjustor thunk: r3 += DELTA, then a tail call.
#define G1_TAIL_ADD(DELTA, CALLEE) \
  template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { \
    if (kOff) return false; \
    ctx.r3.s64 = ctx.r3.s64 + (DELTA); \
    C::CALLEE(ctx, base, s); \
    return true; \
  }

namespace n_82412368 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412368)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_TAIL_ADD(-4, __imp__sub_824125A0)
}
namespace n_82412370 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412370)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_TAIL_ADD(-4, sub_8241A4A0)
}
namespace n_82412730 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412730)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_TAIL_ADD(-4, __imp__sub_824127A0)
}
namespace n_82412B18 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412B18)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_TAIL_ADD(-4, __imp__sub_82412FD8)
}
namespace n_82412B20 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412B20)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_TAIL_ADD(-16, __imp__sub_82412FD8)
}
namespace n_82412BC8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412BC8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_TAIL_ADD(16, __imp__sub_824172D8)
}
namespace n_82412BD0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412BD0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_TAIL_ADD(16, sub_82417430)
}
namespace n_82412BD8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412BD8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_TAIL_ADD(16, __imp__sub_82417640)
}
namespace n_82412BE0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412BE0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_TAIL_ADD(16, sub_82417770)
}
namespace n_82412FB8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412FB8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_TAIL_ADD(-16, __imp__sub_82412BC8)
}
namespace n_82412FC0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412FC0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_TAIL_ADD(-16, __imp__sub_82412BD0)
}
namespace n_82412FC8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412FC8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_TAIL_ADD(-16, __imp__sub_82412BD8)
}
namespace n_82412FD0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412FD0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_TAIL_ADD(-16, __imp__sub_82412BE0)
}
namespace n_82413448 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413448)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_TAIL_ADD(-12, __imp__sub_82413B98)
}

// sub_82414D00 / 82414D10: the XDK allocator's glue (r3 = r4, r4 = r5, then the C runtime's two entry points 8219A778 / 8219A170).
namespace n_82414D00 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414D00)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.u64 = ctx.r4.u64; ctx.r4.u64 = ctx.r5.u64;
  C::__imp__sub_8219A778(ctx, base, s);
  return true;
}
}
namespace n_82414D10 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414D10)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.u64 = ctx.r4.u64; ctx.r4.u64 = ctx.r5.u64;
  C::__imp__sub_8219A170(ctx, base, s);
  return true;
}
}

// sub_82413C80: r3 = r5, r4 = r6, r5 = 0x82949CA0, tail call 8241C248.
namespace n_82413C80 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413C80)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.u64 = ctx.r5.u64; ctx.r4.u64 = ctx.r6.u64; ctx.r5.u64 = SX(0x82949CA0u);
  C::__imp__sub_8241C248(ctx, base, s);
  return true;
}
}

// sub_82414558: KeSetEvent(r3, 0, 0) (the event is r3, increment 0, wait 0).
namespace n_82414558 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414558)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r5.u64 = 0; ctx.r4.u64 = 0;
  C::__imp__KeSetEvent(ctx, base, s);
  return true;
}
}

// sub_824143E8: r4 = 0, tail call 82414310.
namespace n_824143E8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824143E8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r4.u64 = 0;
  C::__imp__sub_82414310(ctx, base, s);
  return true;
}
}

// sub_82414530: if (r3) { the object is freed: sub_82414D10(r3 = 0x82949C98 (dead), r4 = the object, r5 = 0x60820008) }.
namespace n_82414530 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414530)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r4.u64 = ctx.r3.u64;
  if (ctx.r4.u32 == 0) return true;
  REX_DEAD_DEF(r3, ctx.r3.u64 = SX(0x82949C98u));
  ctx.r5.u64 = 0x60820008u;
  C::__imp__sub_82414D10(ctx, base, s);
  return true;
}
}

// sub_82413380 / 824133A8: dispatch on the byte at this+8: <= 2 one callee, 3 the other, else E_NOTIMPL.
namespace n_82413380 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413380)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 k = LdB(base, ctx.r3.u32 + 8u);
  if (k <= 2) { C::sub_8241AB50(ctx, base, s); return true; }
  if (k == 3) { C::sub_82418B80(ctx, base, s); return true; }
  ctx.r3.u64 = kENotImpl;
  return true;
}
}
namespace n_824133A8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824133A8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 k = LdB(base, ctx.r3.u32 + 8u);
  if (k <= 2) { C::__imp__sub_8241B2F0(ctx, base, s); return true; }
  if (k == 3) { C::__imp__sub_8241A3E0(ctx, base, s); return true; }
  ctx.r3.u64 = kENotImpl;
  return true;
}
}

// sub_824131C0: copies the two words at r4+68 / +72 to this+168 / +172, then tail call 82417938(this+12, r4+8, r5 = byte r4+64,
// r6 = byte r4+66, r7 = the original r5).
namespace n_824131C0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824131C0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 a3 = ctx.r3.u64, a4 = ctx.r4.u64, a5 = ctx.r5.u64;
  const u32 o = u32(a3), p = u32(a4);
  const u32 w0 = LdW(base, p + 68u);
  G1_ST(StW(s, base, o + 168u, w0));
  const u32 w1 = LdW(base, p + 72u);
  G1_ST(StW(s, base, o + 172u, w1));
  ctx.r6.u64 = LdB(base, p + 66u);
  ctx.r5.u64 = LdB(base, p + 64u);
  ctx.r7.u64 = a5;
  ctx.r4.s64 = int64_t(a4) + 8;
  ctx.r3.s64 = int64_t(a3) + 12;
  C::__imp__sub_82417938(ctx, base, s);
  return true;
}
}

// ---- tail calls through a vtable / a stored pointer ----

// sub_8240F200: r4 = a call record {+36 function, +40 argument}: calls fn(argument, original r3) as a tail call.
namespace n_8240F200 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_8240F200)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 rec = ctx.r4.u32;
  const u64 first = ctx.r3.u64;
  ctx.r3.u64 = LdW(base, rec + 40u);
  const u32 fn = LdW(base, rec + 36u);
  ctx.r4.u64 = first;
  G1_VCALL(fn);
  return true;
}
}

// sub_8240FEB8: if (this) this->vtable[0](this, 1) (the scalar-deleting destructor with the delete flag); r3 unchanged.
namespace n_8240FEB8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_8240FEB8)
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

// sub_824145D0 / 824145F0: from an interface pointer to the object (this - 8, null stays null): the object's vtable slot 4 / 8.
namespace n_824145D0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824145D0)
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
namespace n_824145F0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824145F0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  if (ctx.r3.u32 == 0) [[unlikely]] return false;  // the original would read the vtable at address 0
  ctx.r3.s64 = ctx.r3.s64 - 8;
  const u32 vt = LdW(base, ctx.r3.u32);
  const u32 fn = LdW(base, vt + 8u);
  G1_VCALL(fn);
  return true;
}
}

// sub_824126B0: this->vtable[28](this, *(r4 + 8)) as a tail call.
namespace n_824126B0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824126B0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 vt = LdW(base, ctx.r3.u32);
  ctx.r4.u64 = LdW(base, ctx.r4.u32 + 8u);
  const u32 fn = LdW(base, vt + 28u);
  G1_VCALL(fn);
  return true;
}
}

// sub_82412A88: SetValue(this, kindA, kindB, in) with kindA/B bytes: (1,3) -> slot 40 (r4 = *in), (0,2) -> slot 32 (r4 = byte *in),
// (2,3) -> slot 48 (r4 = *in); else E_INVALIDARG. A tail call.
namespace n_82412A88 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412A88)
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

// sub_824131F0 / 824132B8: property dispatch through the sub-object at this+12 (r3 += 12): kinds (2,3) with the property size
// at r6+4: 56 or 60 -> slot 44 / 48 of the sub-object (62: with the data pointer r4 = *r6, r5 = 0 or r4 + 56 / byte r4+56);
// (0,1) -> slot 52 / 56, (1,1) -> slot 60 / 64; else E_INVALIDARG.
namespace n_824131F0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824131F0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 a = ctx.r4.u32 & 0xFFu, b = ctx.r5.u32 & 0xFFu;
  const u32 r6 = ctx.r6.u32;
  if (a == 2 && b == 3) {
    const u32 size = LdW(base, r6 + 4u);
    if (size == 56) {
      ctx.r3.s64 = ctx.r3.s64 + 12;
      ctx.r4.u64 = LdW(base, r6);
      ctx.r5.s64 = 0;
      const u32 vt = LdW(base, ctx.r3.u32);
      const u32 fn = LdW(base, vt + 44u);
      G1_VCALL(fn);
      return true;
    }
    if (size == 60) {
      ctx.r3.s64 = ctx.r3.s64 + 12;
      ctx.r4.u64 = LdW(base, r6);
      ctx.r5.s64 = ctx.r4.s64 + 56;
      const u32 vt = LdW(base, ctx.r3.u32);
      ctx.r6.u64 = LdW(base, vt + 44u);
      const u32 fn = u32(ctx.r6.u64);
      G1_VCALL(fn);
      return true;
    }
    ctx.r3.u64 = kEInvalidArg;
    return true;
  }
  const u32 size = 0;  // (never used: the remaining kinds do not read r6+4)
  (void)size;
  if (a == 0 && b == 1) {
    ctx.r3.s64 = ctx.r3.s64 + 12;
    ctx.r4.u64 = ctx.r6.u64;
    const u32 vt = LdW(base, ctx.r3.u32);
    const u32 fn = LdW(base, vt + 52u);
    G1_VCALL(fn);
    return true;
  }
  if (a == 1 && b == 1) {
    ctx.r3.s64 = ctx.r3.s64 + 12;
    ctx.r4.u64 = ctx.r6.u64;
    const u32 vt = LdW(base, ctx.r3.u32);
    const u32 fn = LdW(base, vt + 60u);
    G1_VCALL(fn);
    return true;
  }
  ctx.r3.u64 = kEInvalidArg;
  return true;
}
}

// ---------------------------------------------------------------------------------------------------------------------
// Object constructors, destructors and factories of the XAudio COM-style classes (calls; frame as the original allocates it).
// ---------------------------------------------------------------------------------------------------------------------

// The scalar-deleting destructor tails: vtable word = V, and when bit 0 of the flag is set the object is freed through
// sub_82414D10 (r3 = the heap 0x82949C98 (a dead definition), r4 = the object, r5 = 0x60820000, the allocation tag).
// sub_824103B0 (V = 0x820EF998), sub_82414CA8 (V = 0x820EFC40).
template <u32 V, class C, class S>
[[gnu::always_inline]] inline bool DeletingDtor(PPCContext& __restrict ctx, u8* base, S& s) {
  const u64 self = ctx.r3.u64;
  G1_ENTER(96);
  const bool del = (ctx.r4.u32 & 1u) != 0;
  G1_ST(StW(s, base, u32(self), V));
  if (del) {
    REX_DEAD_DEF(r3, ctx.r3.u64 = SX(0x82949C98u));
    ctx.r4.u64 = self;
    ctx.r5.s64 = 0x60820000ll;
    G1_CALL(C::__imp__sub_82414D10(ctx, base, s));
  }
  ctx.r3.u64 = self;
  G1_LEAVE();
  return true;
}
namespace n_824103B0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824103B0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DeletingDtor<0x820EF998u, C>(ctx, base, s); }
}
namespace n_82414CA8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414CA8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DeletingDtor<0x820EFC40u, C>(ctx, base, s); }
}

// sub_824122F0: the deleting destructor of the interface at +52 of the object (r3 = the sub-object, the object is r3 - 52): the
// object's second vtable word (through its virtual base offset) = 0x820EF9D4, this->vtable = 0x820EFC40, then the free as above.
namespace n_824122F0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824122F0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 r3in = ctx.r3.u64;
  G1_ENTER(96);
  const u64 r31 = r3in - 52u;
  const bool del = (ctx.r4.u32 & 1u) != 0;
  const u32 r11 = u32(r31 + 52u);
  const u64 vt = LdW(base, r11 - 52u);
  const u64 off = LdW(base, u32(vt) + 4u);
  const u64 r7 = off + u64(r11);
  G1_ST(StW(s, base, u32(r7) - 52u, 0x820EF9D4u));
  G1_ST(StW(s, base, r11, 0x820EFC40u));
  if (del) {
    REX_DEAD_DEF(r3, ctx.r3.u64 = SX(0x82949C98u));
    ctx.r4.u64 = r31;
    ctx.r5.s64 = 0x60820000ll;
    G1_CALL(C::__imp__sub_82414D10(ctx, base, s));
  }
  ctx.r3.u64 = r31;
  G1_LEAVE();
  return true;
}
}

// sub_82413B98: the deleting destructor of the object whose second part is at +12: vtables 0x820EFB18 / 0x820EFAC8, the part's
// teardown sub_82417920(this + 12), vtable 0x820EF998, then the free as above; r3 = this.
namespace n_82413B98 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413B98)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, flag = ctx.r4.u64;
  G1_ENTER(112);
  ctx.r3.s64 = int64_t(self) + 12;
  G1_ST(StW(s, base, u32(self), 0x820EFB18u));
  G1_ST(StW(s, base, u32(ctx.r3.u64), 0x820EFAC8u));
  G1_CALL(C::__imp__sub_82417920(ctx, base, s));
  G1_ST(StW(s, base, u32(self), 0x820EF998u));
  if ((u32(flag) & 1u) != 0) {
    REX_DEAD_DEF(r3, ctx.r3.u64 = SX(0x82949C98u));
    ctx.r4.u64 = self;
    ctx.r5.s64 = 0x60820000ll;
    G1_CALL(C::__imp__sub_82414D10(ctx, base, s));
  }
  ctx.r3.u64 = self;
  G1_LEAVE();
  return true;
}
}

// sub_82413620: the destructor of that object without the free: vtables 0x820EFB18 / 0x820EFAC8, sub_82417920(this + 12),
// vtable 0x820EF998; r3 is the callee's.
namespace n_82413620 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413620)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G1_ENTER(96);
  ctx.r3.s64 = int64_t(self) + 12;
  G1_ST(StW(s, base, u32(self), 0x820EFB18u));
  G1_ST(StW(s, base, u32(ctx.r3.u64), 0x820EFAC8u));
  G1_CALL(C::__imp__sub_82417920(ctx, base, s));
  G1_ST(StW(s, base, u32(self), 0x820EF998u));
  G1_LEAVE();
  return true;
}
}

// sub_82412FD8: the destructor of the sink object: vtables 0x820EFA8C / 0x820EFA70, the sub-object's 0x820EFA58, sub_824171D0 on the
// sub-object (this + 16), vtable 0x820EF998; returns this.
namespace n_82412FD8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412FD8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G1_ENTER(96);
  ctx.r3.s64 = int64_t(self) + 16;
  G1_ST(StW(s, base, u32(self), 0x820EFA8Cu));
  G1_ST(StW(s, base, u32(self) + 4u, 0x820EFA70u));
  G1_ST(StW(s, base, u32(ctx.r3.u64), 0x820EFA58u));
  G1_CALL(C::sub_824171D0(ctx, base, s));
  G1_ST(StW(s, base, u32(self) + 4u, 0x820EF998u));
  ctx.r3.u64 = self;
  G1_LEAVE();
  return true;
}
}

// sub_82413088: the constructor of that sink object (r4 = the creation record whose word 4 is the owner): word 4 = 0x820EF9AC,
// word 8 = 1, word 12 = *(r4 + 4), sub_824171D0 on this + 16, then the vtables as in the destructor above; returns this.
namespace n_82413088 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413088)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G1_ENTER(112);
  const u64 sub = self + 16u;
  ctx.r3.u64 = sub;
  G1_ST(StW(s, base, u32(self) + 4u, 0x820EF9ACu));
  G1_ST(StW(s, base, u32(self) + 8u, 1));
  const u32 owner = LdW(base, ctx.r4.u32 + 4u);
  G1_ST(StW(s, base, u32(self) + 12u, owner));
  G1_CALL(C::sub_824171D0(ctx, base, s));
  ctx.r3.u64 = self;
  G1_ST(StW(s, base, u32(self), 0x820EFA8Cu));
  G1_ST(StW(s, base, u32(self) + 4u, 0x820EFA70u));
  G1_ST(StW(s, base, u32(sub), 0x820EFA58u));
  G1_LEAVE();
  return true;
}
}

// sub_824133D0: the constructor of the voice-sink object: word 4 = 1, word 8 = *(r4 + 4), sub_824178E0 on this + 12, vtables
// 0x820EFB18 / 0x820EFAC8 (word 0 held 0x820EF9AC meanwhile); the result register is a dead definition of the build.
namespace n_824133D0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824133D0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G1_ENTER(112);
  const u64 sub = self + 12u;
  ctx.r3.u64 = sub;
  G1_ST(StW(s, base, u32(self), 0x820EF9ACu));
  G1_ST(StW(s, base, u32(self) + 4u, 1));
  const u32 owner = LdW(base, ctx.r4.u32 + 4u);
  G1_ST(StW(s, base, u32(self) + 8u, owner));
  G1_CALL(C::__imp__sub_824178E0(ctx, base, s));
  REX_DEAD_DEF(r3, ctx.r3.u64 = self);
  G1_ST(StW(s, base, u32(self), 0x820EFB18u));
  G1_ST(StW(s, base, u32(sub), 0x820EFAC8u));
  G1_LEAVE();
  return true;
}
}

// sub_824127A0: the destructor of the render-driver client object: vtables 0x820EFA30 / 0x820EFA14, the client handle at +16
// is unregistered (XAudioUnregisterRenderDriverClient) and cleared when the call succeeds, vtable word 4 = 0x820EF998;
// returns this.
namespace n_824127A0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824127A0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G1_ENTER(96);
  ctx.r3.u64 = LdW(base, u32(self) + 16u);
  const bool have = ctx.r3.u32 != 0;
  G1_ST(StW(s, base, u32(self), 0x820EFA30u));
  G1_ST(StW(s, base, u32(self) + 4u, 0x820EFA14u));
  if (have) {
    G1_CALL(C::__imp__XAudioUnregisterRenderDriverClient(ctx, base, s));
    if (ctx.r3.s32 >= 0) G1_ST(StW(s, base, u32(self) + 16u, 0));
  }
  G1_ST(StW(s, base, u32(self) + 4u, 0x820EF998u));
  ctx.r3.u64 = self;
  G1_LEAVE();
  return true;
}
}

// sub_824126C8: SetClient(this, token): unregisters the client handle at +16 if there is one (failure returns its code), clears it,
// then if token != 0 registers a new one from the record {token, this->word12} on the stack (XAudioRegisterRenderDriverClient
// into this + 16) and returns its result; otherwise 0.
namespace n_824126C8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824126C8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, token = ctx.r4.u64;
  G1_ENTER(128);
  const u32 slot = u32(self) + 16u;
  ctx.r3.u64 = 0;
  const u32 cur = LdW(base, slot);
  if (cur != 0) {
    ctx.r3.u64 = cur;
    G1_CALL(C::__imp__XAudioUnregisterRenderDriverClient(ctx, base, s));
    if (ctx.r3.s32 < 0) { G1_LEAVE(); return true; }
    G1_ST(StW(s, base, slot, 0));
  }
  if (u32(token) != 0) {
    const u32 w12 = LdW(base, u32(self) + 12u);
    ctx.r4.u64 = slot;
    ctx.r3.s64 = int64_t(sp1) + 80;
    G1_ST(StWs(s, base, sp1 + 80u, u32(token)));
    G1_ST(StWs(s, base, sp1 + 84u, w12));
    G1_CALL(C::__imp__XAudioRegisterRenderDriverClient(ctx, base, s));
  }
  G1_LEAVE();
  return true;
}
}

// sub_82412758: SubmitFrame(this, buffer): the buffer's three words (sub_82414638: rate, channels, samples) to the stack, then
// XAudioSubmitRenderDriverFrame(client handle at +16, the third word); a negative result of the first call is returned as is.
namespace n_82412758 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412758)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G1_ENTER(112);
  ctx.r3.u64 = ctx.r4.u64;
  ctx.r4.s64 = int64_t(sp1) + 80;
  G1_CALL(C::__imp__sub_82414638(ctx, base, s));
  if (ctx.r3.s32 < 0) { G1_LEAVE(); return true; }
  ctx.r4.u64 = LdW(base, sp1 + 88u);
  ctx.r3.u64 = LdW(base, u32(self) + 16u);
  G1_CALL(C::__imp__XAudioSubmitRenderDriverFrame(ctx, base, s));
  G1_LEAVE();
  return true;
}
}

// sub_824124F8: the constructor of the voice object (r3 = the memory, r4 = the creator, whose word 4 is stored at +12): vtable words,
// the reference count 1, the sub-object at +16 (its vtable 0x820F0978, sub_82416098 on +68, sub_824170F8 on +16 with 0), the
// vtable fix-up through the sub-object's virtual base offset, and two 64-bit counters at +0x4CA48 / +0x4CA50 cleared. Returns this.
namespace n_824124F8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824124F8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G1_ENTER(128);
  const u32 o = u32(self);
  G1_ST(StW(s, base, o + 4u, 0x820EF9ACu));
  G1_ST(StW(s, base, o + 8u, 1));
  const u32 creator = LdW(base, ctx.r4.u32 + 4u);
  const u64 sub = self + 16u;
  ctx.r3.s64 = int64_t(sub) + 52;
  G1_ST(StW(s, base, o + 12u, creator));
  G1_ST(StW(s, base, o, 0x820EF9F4u));
  G1_ST(StW(s, base, o + 4u, 0x820EF9D8u));
  G1_ST(StWs(s, base, sp1 + 80u, 0));
  G1_ST(StW(s, base, u32(sub), 0x820F0978u));
  G1_CALL(C::__imp__sub_82416098(ctx, base, s));
  ctx.r4.s64 = 0;
  ctx.r3.u64 = sub;
  G1_CALL(C::__imp__sub_824170F8(ctx, base, s));
  const u64 vt = LdW(base, u32(sub));
  const u64 adj = LdW(base, u32(vt) + 4u);
  G1_ST(StW(s, base, u32(adj + sub), 0x820EF9D4u));
  G1_ST(StD(s, base, u32(self + 0x4CA48u), 0));
  G1_ST(StD(s, base, u32(self + 0x4CA50u), 0));
  ctx.r3.u64 = self;
  G1_LEAVE();
  return true;
}
}

// sub_824125F8: CreateVoice(this = the engine, allocator, out): the allocator's vtable slot 20 gets 0x4CA58 bytes; sub_824124F8 builds
// the voice there; its vtable slot 28 initialises it (this, allocator); on success the pointer goes to *out, on failure it is
// released through the sub-object's slot 12 and the code returned. E_OUTOFMEMORY when an allocation fails.
namespace n_824125F8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824125F8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 engine = ctx.r3.u64, alloc = ctx.r4.u64, out = ctx.r5.u64;
  G1_ENTER(128);
  const u32 fn = LdW(base, LdW(base, u32(alloc)) + 20u);
  ctx.r4.u64 = 0x4CA58u;
  ctx.r3.u64 = alloc;
  G1_VCALL(fn);
  if (ctx.r3.u32 == 0) { ctx.r3.u64 = kEOutOfMemory; G1_LEAVE(); return true; }
  ctx.r5.u64 = alloc;
  ctx.r4.u64 = engine;
  G1_CALL(C::__imp__sub_824124F8(ctx, base, s));
  const u64 voice = ctx.r3.u64;
  if (u32(voice) == 0) { ctx.r3.u64 = kEOutOfMemory; G1_LEAVE(); return true; }
  const u32 fn2 = LdW(base, LdW(base, u32(voice)) + 28u);
  ctx.r5.u64 = alloc;
  ctx.r4.u64 = engine;
  ctx.r3.u64 = voice;
  G1_VCALL(fn2);
  const u64 hr = ctx.r3.u64;
  if (ctx.r3.s32 >= 0) {
    G1_ST(StW(s, base, u32(out), u32(voice)));
    G1_LEAVE();
    return true;
  }
  ctx.r3.s64 = int64_t(voice) + 4;
  const u32 fn3 = LdW(base, LdW(base, ctx.r3.u32) + 12u);
  G1_VCALL(fn3);
  ctx.r3.u64 = hr;
  G1_LEAVE();
  return true;
}
}

// sub_82413108: the same factory for the 36-byte sink object (constructor sub_82413088, initialiser at slot 52 taking (this, engine)).
namespace n_82413108 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413108)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 engine = ctx.r3.u64, alloc = ctx.r4.u64, out = ctx.r5.u64;
  G1_ENTER(128);
  const u32 fn = LdW(base, LdW(base, u32(alloc)) + 20u);
  ctx.r4.u64 = 36;
  ctx.r3.u64 = alloc;
  G1_VCALL(fn);
  if (ctx.r3.u32 == 0) { ctx.r3.u64 = kEOutOfMemory; G1_LEAVE(); return true; }
  REX_DEAD_DEF(r5, ctx.r5.u64 = alloc);
  ctx.r4.u64 = engine;
  G1_CALL(C::__imp__sub_82413088(ctx, base, s));
  const u64 obj = ctx.r3.u64;
  if (u32(obj) == 0) { ctx.r3.u64 = kEOutOfMemory; G1_LEAVE(); return true; }
  const u32 fn2 = LdW(base, LdW(base, u32(obj)) + 52u);
  ctx.r5.u64 = alloc;
  ctx.r4.u64 = engine;
  ctx.r3.u64 = obj;
  G1_VCALL(fn2);
  const u64 hr = ctx.r3.u64;
  if (ctx.r3.s32 >= 0) {
    G1_ST(StW(s, base, u32(out), u32(obj)));
    G1_LEAVE();
    return true;
  }
  ctx.r3.s64 = int64_t(obj) + 4;
  const u32 fn3 = LdW(base, LdW(base, ctx.r3.u32) + 12u);
  G1_VCALL(fn3);
  ctx.r3.u64 = hr;
  G1_LEAVE();
  return true;
}
}

// sub_82412848: the factory for the 20-byte reference-counted adaptor (no constructor call: the fields are stored here; the
// initialiser is the slot at 0x820EFA30 + 32, called with (the new object, engine, allocator)); the same release on failure.
namespace n_82412848 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412848)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 engine = ctx.r3.u64, alloc = ctx.r4.u64, out = ctx.r5.u64;
  G1_ENTER(128);
  const u32 fn = LdW(base, LdW(base, u32(alloc)) + 20u);
  ctx.r4.u64 = 20;
  ctx.r3.u64 = alloc;
  G1_VCALL(fn);
  const u64 obj = ctx.r3.u64;
  if (u32(obj) == 0) { ctx.r3.u64 = kEOutOfMemory; G1_LEAVE(); return true; }
  const u64 inner = obj + 4u;
  G1_ST(StW(s, base, u32(inner), 0x820EF9ACu));
  G1_ST(StW(s, base, u32(inner) + 4u, 1));
  const u32 owner = LdW(base, u32(engine) + 4u);
  ctx.r5.u64 = alloc;
  ctx.r4.u64 = engine;
  const u32 fn2 = LdW(base, 0x820EFA30u + 32u);
  G1_ST(StW(s, base, u32(inner) + 8u, owner));
  G1_ST(StW(s, base, u32(obj), 0x820EFA30u));
  G1_ST(StW(s, base, u32(inner), 0x820EFA14u));
  G1_VCALL(fn2);
  const u64 hr = ctx.r3.u64;
  if (ctx.r3.s32 >= 0) {
    G1_ST(StW(s, base, u32(out), u32(obj)));
    G1_LEAVE();
    return true;
  }
  ctx.r3.u64 = inner;
  const u32 fn3 = LdW(base, LdW(base, u32(inner)) + 12u);
  G1_VCALL(fn3);
  ctx.r3.u64 = hr;
  G1_LEAVE();
  return true;
}
}

// ---------------------------------------------------------------------------------------------------------------------
// Lock-taking wrappers. Two locks: the library's critical section at 0x8252A360 (RtlEnter / RtlLeaveCriticalSection) and XAudio's
// recursive spin lock object at 0x82949C80 (+4 depth, +8 owner thread (r13), +12 the saved IRQL byte) taken with
// KeRaiseIrqlToDpcLevel + KeAcquireSpinLockAtRaisedIrql and released with KeReleaseSpinLockFromRaisedIrql + KfLowerIrql, in
// the original's order (lock order is behaviour: nothing here reorders, merges or drops a kernel call).
// ---------------------------------------------------------------------------------------------------------------------
#define G1_CALL_B(x) do { x; if (s.Stopped()) [[unlikely]] return false; } while (0)
constexpr u32 kCs = 0x8252A360u;
constexpr u32 kLock = 0x82949C80u;

// A virtual call under the critical section: CS enter; obj = r3 (or the word at r3 + 76); target = obj's vtable word SLOT;
// the arguments r4.. (NARGS of them, as they came in; ZERO5: r5 = 0); CS leave; r3 = the call's result (LIVE: else a dead
// definition of the build). FRAME is the original's frame size.
template <u32 FRAME, bool VIA76, u32 SLOT, u32 NARGS, bool ZERO5, bool LIVE, class C, class S>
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
  if constexpr (ZERO5) ctx.r5.s64 = 0;
  const u32 fn = LdW(base, vt + SLOT);
  G1_VCALL(fn);
  const u64 res = ctx.r3.u64;
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  if constexpr (LIVE) ctx.r3.u64 = res; else { REX_DEAD_DEF(r3, ctx.r3.u64 = res); }
  G1_LEAVE();
  return true;
}
#define G1_LOCKED_VCALL(FRAME, VIA76, SLOT, NARGS, ZERO5, LIVE) \
  template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { \
    if (kOff) return false; \
    return LockedVCall<FRAME, VIA76, SLOT, NARGS, ZERO5, LIVE, C>(ctx, base, s); \
  }
namespace n_82413C98 {
#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413C98)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, false, 4, 0, false, false) }
namespace n_82413D00 {
#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413D00)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, false, 8, 0, false, true) }
namespace n_82413D68 {
#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413D68)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(144, false, 28, 4, false, true) }
namespace n_82413DD8 {
#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413DD8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(144, false, 32, 4, false, true) }
namespace n_82413E48 {
#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413E48)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, false, 36, 1, false, true) }
namespace n_82413EA0 {
#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413EA0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, false, 40, 1, false, true) }
namespace n_82413EF8 {
#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413EF8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, false, 48, 1, false, true) }
namespace n_82413F50 {
#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413F50)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(128, true, 28, 2, false, true) }
namespace n_82414058 {
#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414058)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, false, 60, 1, true, true) }
namespace n_824140B0 {
#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824140B0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, true, 48, 0, false, false) }
namespace n_82414118 {
#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414118)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, true, 52, 1, false, true) }
namespace n_82414170 {
#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414170)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, true, 56, 1, false, true) }
namespace n_824141C8 {
#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824141C8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
G1_LOCKED_VCALL(112, true, 64, 1, false, false) }

// sub_82414220: SetFloat(this, f1): under the critical section, the float at this+140 = f1 (stored after the vtable word is read),
// then this->vtable[88](this); returns its result.
namespace n_82414220 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414220)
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
  const u32 fn = LdW(base, vt + 88u);
  G1_VCALL(fn);
  const u64 res = ctx.r3.u64;
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  ctx.r3.u64 = res;
  G1_LEAVE();
  return true;
}
}
// sub_82414298: the same for the object at this+76: its vtable[88](obj, f1).
namespace n_82414298 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414298)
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
  const u32 fn = LdW(base, vt + 88u);
  G1_VCALL(fn);
  const u64 res = ctx.r3.u64;
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  ctx.r3.u64 = res;
  G1_LEAVE();
  return true;
}
}

// A call under the critical section: CS enter; callee (r3 = this, r4 = ARG4 or the original r4, r5 = 0 for 8241D978); CS leave;
// returns the callee's result. sub_82413FB0 (sub_8241CA70(this)), sub_82414008 (sub_8241D978(this, r4, 0)).
namespace n_82413FB0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413FB0)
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
  G1_CALL(C::__imp__sub_8241CA70(ctx, base, s));
  const u64 res = ctx.r3.u64;
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  ctx.r3.u64 = res;
  G1_LEAVE();
  return true;
}
}
namespace n_82414008 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414008)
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
  ctx.r5.s64 = 0;
  ctx.r4.u64 = a4;
  ctx.r3.u64 = self;
  G1_CALL(C::__imp__sub_8241D978(ctx, base, s));
  const u64 res = ctx.r3.u64;
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  ctx.r3.u64 = res;
  G1_LEAVE();
  return true;
}
}
// sub_824143F0 / 82414450: GetX(this, out): under the critical section callee(this, 0, &local); a negative result skips the store of
// the local to *out; returns the result.
template <class C, class S, int WHICH>
[[gnu::always_inline]] inline bool LockedGet(PPCContext& __restrict ctx, u8* base, S& s) {
  const u64 self = ctx.r3.u64, out = ctx.r4.u64;
  G1_ENTER(128);
  ctx.r3.u64 = SX(kCs);
  G1_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s));
  ctx.r5.s64 = int64_t(sp1) + 80;
  ctx.r4.s64 = 0;
  ctx.r3.u64 = self;
  if constexpr (WHICH == 0) { G1_CALL(C::sub_8241D878(ctx, base, s)); } else { G1_CALL(C::__imp__sub_8241DE60(ctx, base, s)); }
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
namespace n_824143F0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824143F0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return LockedGet<C, S, 0>(ctx, base, s); }
}
namespace n_82414450 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414450)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return LockedGet<C, S, 1>(ctx, base, s); }
}

// sub_82414310: under the critical section: if the object at 0x82949CA0 exists, its vtable[1](object) is called and the function returns 0;
// otherwise r4 (r31 = this, or a zeroed 12-byte record on the stack when null) goes to the first non-null entry of the
// function-pointer table 0x82511C50.. (the word at 0x82511C54 when both are null) as entry(r3 = the table slot, r4 = the end,
// r5 = the record, r6 = the original r4), whose result is returned.
namespace n_82414310 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414310)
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
  const u64 obj = LdW(base, 0x82949CA0u);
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
    rec = int64_t(sp1) + 80;
    G1_ST(StDs(s, base, sp1 + 80u, 0));
    G1_ST(StWs(s, base, sp1 + 88u, 0));
  }
  u32 p = 0x82511C50u;
  const u32 end = 0x82511C54u;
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

// ---- the recursive spin lock ----
// Enter: raise, acquire (unless already owned by this thread), owner / IRQL byte stored, depth + 1 stored. `depth` receives the
// register the original keeps (the depth read before the acquire in the recursive case, after it otherwise, plus one);
// `saved` the IRQL the original's r30 / r28 hold (the raise's result register).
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
  G1_CALL_B(C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s));
  ctx.r3.u64 = saved;
  G1_CALL_B(C::__imp__KfLowerIrql(ctx, base, s));
  return true;
}
// Leave, reading the depth again from the lock (the original's re-read).
template <class C, class S>
[[gnu::always_inline]] inline bool LockLeave(PPCContext& __restrict ctx, u8* base, S& s) {
  return LockLeaveWith<C>(ctx, base, s, LdW(base, kLock + 4u));
}
#define G1_ENTER_LOCK(depth, raised) \
  u32 depth = 0; u64 raised = 0; \
  if (!LockEnter<C>(ctx, base, s, depth, raised) || s.Stopped()) [[unlikely]] return true
#define G1_LEAVE_LOCK() if (!LockLeave<C>(ctx, base, s) || s.Stopped()) [[unlikely]] return true

// sub_82413878 / 82413AA8 / 82413978 / 824137B0: object methods under the spin lock (this = the object, flags byte at +152).
// 82413878 Update(this): flags bit 0 clear -> vtable[17](this, 3, 3); else bit 2 set -> vtable[17](this, 6, 2); returns 0.
namespace n_82413878 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413878)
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
  const u32 flags = LdB(base, u32(self) + 152u);
  if ((flags & 1u) == 0) {
    const u32 vt = LdW(base, u32(self));
    ctx.r5.s64 = 3; ctx.r4.s64 = 3; ctx.r3.u64 = self;
    const u32 fn = LdW(base, vt + 68u);
    G1_VCALL(fn);
  } else if ((flags & 4u) != 0) {
    const u32 vt = LdW(base, u32(self));
    ctx.r5.s64 = 2; ctx.r4.s64 = 6; ctx.r3.u64 = self;
    const u32 fn = LdW(base, vt + 68u);
    G1_VCALL(fn);
  }
  G1_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}
// 82413AA8 Flush(this): if the list node at this+4 is not empty (link != itself and link - word at node+8 != 0): vtable[17](this, 8, 8); returns 0.
namespace n_82413AA8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413AA8)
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
    const u32 fn = LdW(base, vt + 68u);
    G1_VCALL(fn);
  }
  G1_LEAVE_LOCK();
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}
// 82413978 Command(this, r4): flags bit 0 set: (r4 bit 0 clear and flags & 0x12 clear and flags bit 2 clear: vtable[17](this, 4, 4) then the halfword at
// 0x820F0998 is copied to this+154) or (r4 bit 0 set or flags & 0x12: vtable[17](this, 87, 0)); returns 0.
namespace n_82413978 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413978)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64;
  G1_ENTER(128);
  G1_ENTER_LOCK(depth, raised);
  const u32 flags = LdB(base, u32(self) + 152u);
  u32 r11 = depth;
  if ((flags & 1u) != 0) {
    if ((u32(a4) & 1u) != 0 || (flags & 18u) != 0) {
      const u32 vt = LdW(base, u32(self));
      ctx.r5.s64 = 0; ctx.r4.s64 = 87; ctx.r3.u64 = self;
      const u32 fn = LdW(base, vt + 68u);
      G1_VCALL(fn);
      r11 = LdW(base, kLock + 4u);
    } else if ((flags & 4u) == 0) {
      const u32 vt = LdW(base, u32(self));
      ctx.r5.s64 = 4; ctx.r4.s64 = 4; ctx.r3.u64 = self;
      const u32 fn = LdW(base, vt + 68u);
      G1_VCALL(fn);
      const u32 h = LdH(base, 0x820F0998u);
      G1_ST(StH(s, base, u32(self) + 154u, h));
      r11 = LdW(base, kLock + 4u);
    }
  }
  if (!LockLeaveWith<C>(ctx, base, s, r11) || s.Stopped()) [[unlikely]] return true;
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}
// 824137B0 SetFlags(this, mask, value): byte at +152 = (byte & ~(mask & 0xFF)) | (value & 0xFF), under the lock.
namespace n_824137B0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824137B0)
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
  const u32 old = LdB(base, u32(self) + 152u);
  G1_ST(StB(s, base, u32(self) + 152u, (old & ~mask) | val));
  G1_LEAVE_LOCK();
  G1_LEAVE();
  return true;
}
}
// 82413678 Dequeue(this, out): under the lock: list node this+4: empty (link == node, or link == the word at node+8) -> unlock with the
// register values the original kept, returns E_FAIL; else *out = link - word (if out != 0), unlock (re-read), returns 0.
namespace n_82413678 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413678)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, out = ctx.r4.u64;
  G1_ENTER(128);
  G1_CALL(C::__imp__KeRaiseIrqlToDpcLevel(ctx, base, s));
  const u64 raised = ctx.r3.u64;
  const u32 me = ctx.r13.u32;
  u32 d = LdW(base, kLock + 4u);
  u32 owner;
  u64 r30;
  if (d == 0 || me != (owner = LdW(base, kLock + 8u))) {
    ctx.r3.u64 = SX(kLock);
    G1_CALL(C::__imp__KeAcquireSpinLockAtRaisedIrql(ctx, base, s));
    owner = me;
    r30 = raised;
    G1_ST(StW(s, base, kLock + 8u, owner));
    G1_ST(StB(s, base, kLock + 12u, u32(r30)));
    d = LdW(base, kLock + 4u);
  } else {
    r30 = LdB(base, kLock + 12u);
  }
  d += 1u;
  G1_ST(StW(s, base, kLock + 4u, d));
  const u32 node = u32(self) + 4u;
  const u32 next = LdW(base, node);
  u32 diff = 0;
  bool have = false;
  if (node != next) {
    diff = next - LdW(base, node + 8u);
    have = diff != 0;
  }
  if (!have) {  // empty: unlock from the registers
    if (d != 0 && me == owner) {
      const u32 d2 = d - 1u;
      G1_ST(StW(s, base, kLock + 4u, d2));
      if (d2 == 0) {
        ctx.r3.u64 = SX(kLock);
        G1_ST(StB(s, base, kLock + 12u, d2));
        G1_ST(StW(s, base, kLock + 8u, d2));
        G1_CALL(C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s));
        ctx.r3.u64 = r30;
        G1_CALL(C::__imp__KfLowerIrql(ctx, base, s));
      }
    }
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

// ---------------------------------------------------------------------------------------------------------------------
// Methods with their own frames and indirect calls.
// ---------------------------------------------------------------------------------------------------------------------

// sub_8240FE60: Release(this): the count at +4 is decremented (the stored word wraps, the returned register does not); at zero the object's
// vtable[3](this) (the destructor) runs and 0 is returned, else the new count (a 64-bit value, -1 for a count that was 0).
namespace n_8240FE60 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_8240FE60)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G1_ENTER(96);
  const int64_t r11 = int64_t(LdW(base, u32(self) + 4u)) - 1;
  G1_ST(StW(s, base, u32(self) + 4u, u32(r11)));
  if (int32_t(r11) != 0) { ctx.r3.s64 = r11; G1_LEAVE(); return true; }
  const u32 fn = LdW(base, LdW(base, u32(self)) + 12u);
  G1_VCALL(fn);
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}
// sub_82412B40: the same for the interface at this + 4 (the count is the word at this + 8, the destructor slot 12 of the interface).
namespace n_82412B40 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412B40)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G1_ENTER(96);
  const u64 itf = self + 4u;
  const int64_t r3 = int64_t(LdW(base, u32(itf) + 4u)) - 1;
  ctx.r3.s64 = r3;
  G1_ST(StW(s, base, u32(itf) + 4u, u32(r3)));
  if (int32_t(r3) != 0) { G1_LEAVE(); return true; }
  const u32 fn = LdW(base, LdW(base, u32(itf)) + 12u);
  ctx.r3.u64 = itf;
  G1_VCALL(fn);
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}

// sub_82412920: Init(this, desc, flag): sub_82417238(this + 16, byte desc+8, word desc+12, r6 = r5) then this->vtable[8](this, byte desc+9)
// when it succeeded; returns the last result.
namespace n_82412920 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412920)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, desc = ctx.r4.u64;
  G1_ENTER(112);
  ctx.r6.u64 = ctx.r5.u64;
  ctx.r3.s64 = int64_t(self) + 16;
  ctx.r5.u64 = LdW(base, u32(desc) + 12u);
  ctx.r4.u64 = LdB(base, u32(desc) + 8u);
  G1_CALL(C::sub_82417238(ctx, base, s));
  if (ctx.r3.s32 < 0) { G1_LEAVE(); return true; }
  const u32 vt = LdW(base, u32(self));
  ctx.r3.u64 = self;
  ctx.r4.u64 = LdB(base, u32(desc) + 9u);
  const u32 fn = LdW(base, vt + 32u);
  G1_VCALL(fn);
  G1_LEAVE();
  return true;
}
}

// sub_82412988: SetProperty(this, kindA, kindB, in) with the kinds as bytes: (1,3) vtable[9](this, *in, *(in+4)); (0,2) vtable[7](this, &local)
// then *in = the local byte (when the call succeeded); (2,3) vtable[11](this, *in); else E_INVALIDARG.
namespace n_82412988 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412988)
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
    ctx.r6.s64 = int64_t(in) + 4;
    ctx.r4.u64 = LdW(base, u32(in));
    const u32 fn = LdW(base, vt + 36u);
    ctx.r5.u64 = LdW(base, ctx.r6.u32);
    G1_VCALL(fn);
    G1_LEAVE();
    return true;
  }
  if (a == 0 && b == 2) {
    const u32 vt = LdW(base, u32(self));
    ctx.r4.s64 = int64_t(sp1) + 80;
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

// sub_824132B8: property dispatch through the sub-object at this + 12 (see 824131F0): (2,3) with the size word r6+4 = 56 / 60 -> slot 48 (r5 = 0 /
// byte r4+56), (0,1) -> slot 56 (f1 = *r6), (1,1) -> slot 64 (f1 = *r6); else E_INVALIDARG. A tail call.
namespace n_824132B8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824132B8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 a = ctx.r4.u32 & 0xFFu, b = ctx.r5.u32 & 0xFFu;
  const u32 r6 = ctx.r6.u32;
  if (a == 2 && b == 3) {
    const u32 size = LdW(base, r6 + 4u);
    if (size == 56) {
      ctx.r3.s64 = ctx.r3.s64 + 12;
      ctx.r4.u64 = LdW(base, r6);
      ctx.r5.s64 = 0;
      const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 48u);
      G1_VCALL(fn);
      return true;
    }
    if (size == 60) {
      ctx.r3.s64 = ctx.r3.s64 + 12;
      ctx.r4.u64 = LdW(base, r6);
      const u32 vt = LdW(base, ctx.r3.u32);
      ctx.r5.u64 = LdB(base, ctx.r4.u32 + 56u);
      ctx.r6.u64 = LdW(base, vt + 48u);
      const u32 fn = u32(ctx.r6.u64);
      G1_VCALL(fn);
      return true;
    }
    ctx.r3.u64 = kEInvalidArg;
    return true;
  }
  if (a == 0 && b == 1) {
    ctx.r3.s64 = ctx.r3.s64 + 12;
    ctx.f1.f64 = REX_LOAD_D_F64ANY(r6, 0);
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 56u);
    G1_VCALL(fn);
    return true;
  }
  if (a == 1 && b == 1) {
    ctx.r3.s64 = ctx.r3.s64 + 12;
    ctx.f1.f64 = REX_LOAD_D_F64ANY(r6, 0);
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 64u);
    G1_VCALL(fn);
    return true;
  }
  ctx.r3.u64 = kEInvalidArg;
  return true;
}
}

// sub_82413460 / 824134B0 / 82413500: Get/SetField(this, value or out): the object comes from this->vtable[18](this, &local) (a negative result is
// returned); GetX: *out = word at obj+16 / +92; SetX: word at obj+16 = value.
template <class C, class S, int WHAT>
[[gnu::always_inline]] inline bool ObjField(PPCContext& __restrict ctx, u8* base, S& s) {
  const u64 self = ctx.r3.u64, arg = ctx.r4.u64;
  G1_ENTER(112);
  const u32 vt = LdW(base, u32(self));
  ctx.r4.s64 = int64_t(sp1) + 80;
  const u32 fn = LdW(base, vt + 72u);
  G1_VCALL(fn);
  if (ctx.r3.s32 < 0) { G1_LEAVE(); return true; }
  const u32 obj = LdW(base, sp1 + 80u);
  if constexpr (WHAT == 0) { const u32 v = LdW(base, obj + 16u); G1_ST(StW(s, base, u32(arg), v)); }
  else if constexpr (WHAT == 1) { G1_ST(StW(s, base, obj + 16u, u32(arg))); }
  else { const u32 v = LdW(base, obj + 92u); G1_ST(StW(s, base, u32(arg), v)); }
  G1_LEAVE();
  return true;
}
namespace n_82413460 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413460)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return ObjField<C, S, 0>(ctx, base, s); }
}
namespace n_824134B0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824134B0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return ObjField<C, S, 1>(ctx, base, s); }
}
namespace n_82413500 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413500)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return ObjField<C, S, 2>(ctx, base, s); }
}

// sub_82413C20: Notify(this, ., arg): obj = sub_82417DB0(this); if obj and the callback pointer at this+156 are not null the callback is called
// with (r3 = &{the word at this-4, the word at obj+92, arg}); returns obj.
namespace n_82413C20 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82413C20)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, arg = ctx.r5.u64;
  G1_ENTER(128);
  G1_CALL(C::sub_82417DB0(ctx, base, s));
  const u64 obj = ctx.r3.u64;
  if (u32(obj) != 0) {
    const u32 cb = LdW(base, u32(self) + 156u);
    if (cb != 0) {
      const u32 w0 = LdW(base, u32(self) - 4u);
      ctx.r3.s64 = int64_t(sp1) + 80;
      const u32 w1 = LdW(base, u32(obj) + 92u);
      G1_ST(StWs(s, base, sp1 + 88u, u32(arg)));
      G1_ST(StWs(s, base, sp1 + 80u, w0));
      G1_ST(StWs(s, base, sp1 + 84u, w1));
      G1_VCALL(cb);
    }
  }
  ctx.r3.u64 = obj;
  G1_LEAVE();
  return true;
}
}

// sub_82414578: Wait(object, ms, alertable): KeWaitForSingleObject(object, 3, 1, alertable != 0, timeout) with the timeout (-10000 * ms 100-ns units,
// at 80(r1)) or null when ms == -1; returns its result.
namespace n_82414578 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414578)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 ms = ctx.r4.u64;
  const bool alert = ctx.r5.s32 != 0;
  G1_ENTER(96);
  if (ctx.r4.s32 == -1) {
    ctx.r7.s64 = 0;
  } else {
    ctx.r7.s64 = int64_t(sp1) + 80;
    const int64_t t = int64_t(u64(u32(ms))) * -10000ll;
    G1_ST(StDs(s, base, sp1 + 80u, u64(t)));
  }
  ctx.r6.s64 = alert ? 1 : 0;
  ctx.r5.s64 = 1;
  ctx.r4.s64 = 3;
  G1_CALL(C::__imp__KeWaitForSingleObject(ctx, base, s));
  G1_LEAVE();
  return true;
}
}

// sub_824144B0: a list head allocation (sub_82414D00 from the heap 0x82949C98: 16 bytes, tag 0x60820008): byte +0 = (r3 == 0), word +4 = (r4 != 0),
// word +8 and +12 point at +8 (an empty circular list); returns the block (null when the allocation fails).
namespace n_824144B0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824144B0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 a3 = ctx.r3.u64, a4 = ctx.r4.u64;
  G1_ENTER(112);
  ctx.r5.s64 = 0x60820008ll;
  ctx.r3.u64 = SX(0x82949C98u);
  ctx.r4.s64 = 16;
  G1_CALL(C::__imp__sub_82414D00(ctx, base, s));
  if (ctx.r3.u32 == 0) { G1_LEAVE(); return true; }
  const u32 blk = ctx.r3.u32;
  G1_ST(StB(s, base, blk, u32(a3) == 0 ? 1u : 0u));
  const u32 f = u32(a4) != 0 ? 1u : 0u;
  const u32 r11 = blk + 8u;
  G1_ST(StW(s, base, blk + 4u, f));
  G1_ST(StW(s, base, r11, r11));
  G1_ST(StW(s, base, blk + 12u, r11));
  G1_LEAVE();
  return true;
}
}

// sub_82414670: the constructor of the frame-buffer object (r3 = memory, r4 = format record, r5 = the allocator): vtable 0x820EFB40, count 1, byte +8 =
// the format's kind, +20 = 0, +24 = 48000, +32 = the format's word +16; for a PCM format (kind 0) the buffer's samples are allocated through
// the allocator's vtable[5] (16 + 4 * channels * (256 / (48000 / rate) & 0xFFFF) bytes) and the pointer (rounded up to 16) stored at +28
// with the sample rate / channels words at +12 / +16, else +12 / +16 = 0 and +28 = the record's word +12. Declines a rate of 0 or above
// 48000 (the original's twllei traps) and a record overlapping the object.
namespace n_82414670 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414670)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 o = u32(self), rec = ctx.r4.u32, allocator = ctx.r5.u32;
  if (u64(o) < u64(rec) + 20 && u64(rec) < u64(o) + 36) [[unlikely]] return false;  // the stores below would change what is read
  if (rec + 4u == 0) [[unlikely]] return false;
  const bool pcm = LdB(base, rec) == 0;
  if (pcm) {
    const u32 rate = LdW(base, rec + 8u);
    if (rate == 0) [[unlikely]] return false;
    const u32 q = 48000u / rate;
    if (q == 0) [[unlikely]] return false;
  }
  G1_ENTER(112);
  G1_ST(StW(s, base, o, 0x820EFB40u));
  G1_ST(StW(s, base, o + 4u, 1));
  const u32 kind = LdB(base, rec);
  G1_ST(StB(s, base, o + 8u, kind));
  const u32 w16 = LdW(base, rec + 16u);
  G1_ST(StB(s, base, o + 20u, 0));
  G1_ST(StW(s, base, o + 24u, 48000u));
  G1_ST(StW(s, base, o + 32u, w16));
  if (pcm) {
    const u32 p30 = rec + 4u;
    const u32 vt = LdW(base, allocator);
    const u32 rate = LdW(base, p30 + 4u);
    const u32 fn = LdW(base, vt + 20u);
    const u32 q = 48000u / rate;
    const u32 frames = (256u / q) & 0xFFFFu;
    const u32 ch = LdB(base, p30 + 1u);
    const u32 bytes = (frames * ch) << 2;
    ctx.r3.u64 = allocator;
    ctx.r4.u64 = bytes + 16u;
    G1_VCALL(fn);
    const u64 got = ctx.r3.u64;
    const u32 aligned = u32((got + 15u) & ~u64(0xF));
    const u32 w0 = LdW(base, p30);
    G1_ST(StW(s, base, o + 12u, w0));
    G1_ST(StW(s, base, o + 28u, aligned));
    G1_ST(StB(s, base, o + 21u, 0));
    const u32 w1 = LdW(base, p30 + 4u);
    G1_ST(StW(s, base, o + 16u, w1));
    ctx.r3.u64 = self;
    G1_LEAVE();
    return true;
  }
  const u32 w12 = LdW(base, rec + 12u);
  G1_ST(StW(s, base, o + 12u, 0));
  G1_ST(StW(s, base, o + 16u, 0));
  G1_ST(StB(s, base, o + 21u, 0));
  G1_ST(StW(s, base, o + 28u, w12));
  ctx.r3.u64 = self;
  G1_LEAVE();
  return true;
}
}

// sub_82414930: CreateBuffer(this = the engine, allocator, out...): the allocator's vtable[5](allocator, 36) makes the memory, sub_82414670
// (memory, engine, allocator) builds the buffer, its vtable[5](buffer, r5) is called, returns 0; E_OUTOFMEMORY when an allocation fails.
namespace n_82414930 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414930)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 engine = ctx.r3.u64, alloc = ctx.r4.u64, arg = ctx.r5.u64;
  G1_ENTER(112);
  const u32 fn = LdW(base, LdW(base, u32(alloc)) + 20u);
  ctx.r4.s64 = 36;
  ctx.r3.u64 = alloc;
  G1_VCALL(fn);
  if (ctx.r3.u32 == 0) { ctx.r3.u64 = kEOutOfMemory; G1_LEAVE(); return true; }
  ctx.r5.u64 = alloc;
  ctx.r4.u64 = engine;
  G1_CALL(C::__imp__sub_82414670(ctx, base, s));
  if (ctx.r3.u32 == 0) { ctx.r3.u64 = kEOutOfMemory; G1_LEAVE(); return true; }
  const u32 fn2 = LdW(base, LdW(base, ctx.r3.u32) + 20u);
  ctx.r4.u64 = arg;
  G1_VCALL(fn2);
  ctx.r3.u64 = 0;
  G1_LEAVE();
  return true;
}
}

// sub_824148C0: from an interface pointer to the buffer object (this - 8, null stays null), then sub_82414798 (the format change).
namespace n_824148C0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824148C0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.u32 != 0 ? ctx.r3.s64 - 8 : 0;
  C::sub_82414798(ctx, base, s);
  return true;
}
}

// sub_82412378: the reverb's wrapper (r3 = this, r4 = the input buffer interface, r5 = the output buffer interface): both buffers' formats
// (sub_82414638: three words each to the stack), the output set to {kind 0, 6 channels, 48000} (sub_824148C0 with flag 3), and by the input's
// channel count (1 or 2; 0 returns 0, more E_INVALIDARG) the reverb's input mode (word +100 of the object at this+16 through its virtual
// base, 0 or 1 via sub_824151E0); then the two pointer sets (input channel 0 and 1, the output's five channels, 1024 bytes
// apart (+0, +1024, +2048, +4096, +5120)) are built on the stack, the timestamp counter sub_823C13D8 is read before and after sub_82410420 (256
// samples) and the 64-bit counters at this+0x4CA50 (+1) and this+0x4CA48 (+= the elapsed ticks) updated. Returns 0 or the first error.
namespace n_82412378 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82412378)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64, a4 = ctx.r4.u64, a5 = ctx.r5.u64;
  G1_ENTER(192);
  ctx.r3.u64 = a4;
  ctx.r4.s64 = int64_t(sp1) + 120;
  G1_CALL(C::__imp__sub_82414638(ctx, base, s));
  if (ctx.r3.s32 < 0) { G1_LEAVE(); return true; }
  ctx.r4.s64 = int64_t(sp1) + 104;
  ctx.r3.u64 = a5;
  G1_CALL(C::__imp__sub_82414638(ctx, base, s));
  if (ctx.r3.s32 < 0) { G1_LEAVE(); return true; }
  ctx.r9.s64 = 0;
  ctx.r10.s64 = 6;
  ctx.r8.u64 = 48000u;
  ctx.r5.s64 = 3;
  ctx.r4.s64 = int64_t(sp1) + 104;
  ctx.r3.u64 = a5;
  G1_ST(StBs(s, base, sp1 + 104u, 0));
  G1_ST(StBs(s, base, sp1 + 105u, 6));
  G1_ST(StWs(s, base, sp1 + 108u, 48000u));
  G1_CALL(C::__imp__sub_824148C0(ctx, base, s));
  if (ctx.r3.s32 < 0) { G1_LEAVE(); return true; }
  const u32 mode = LdB(base, sp1 + 121u);
  if (mode == 0) { ctx.r3.s64 = 0; G1_LEAVE(); return true; }
  if (mode >= 3) { ctx.r3.u64 = kEInvalidArg; G1_LEAVE(); return true; }
  const u32 sub = LdW(base, u32(self) + 16u);
  ctx.r4.s64 = mode == 1 ? 1 : 0;
  ctx.r6.u64 = mode == 2 ? sub : ctx.r6.u64;
  ctx.r5.u64 = mode == 1 ? sub : ctx.r5.u64;
  const u64 r11 = LdW(base, sub + 4u) + self;
  ctx.r3.s64 = int64_t(r11) + 16;
  G1_CALL(C::sub_824151E0(ctx, base, s));
  const u64 chans = LdW(base, sp1 + 128u);
  ctx.r3.s64 = int64_t(sp1) + 88;
  ctx.r4.s64 = int64_t(chans) + 1024;
  G1_ST(StWs(s, base, sp1 + 80u, u32(chans)));
  const u64 out0 = LdW(base, sp1 + 112u);
  G1_ST(StWs(s, base, sp1 + 84u, ctx.r4.u32));
  ctx.r10.s64 = int64_t(out0) + 1024;
  ctx.r9.s64 = int64_t(out0) + 2048;
  ctx.r8.s64 = int64_t(out0) + 4096;
  ctx.r7.s64 = int64_t(out0) + 5120;
  G1_ST(StWs(s, base, sp1 + 144u, u32(out0)));
  G1_ST(StWs(s, base, sp1 + 148u, ctx.r10.u32));
  G1_ST(StWs(s, base, sp1 + 152u, ctx.r9.u32));
  G1_ST(StWs(s, base, sp1 + 156u, ctx.r8.u32));
  G1_ST(StWs(s, base, sp1 + 160u, ctx.r7.u32));
  G1_CALL(C::sub_823C13D8(ctx, base, s));
  ctx.r3.u64 = LdW(base, u32(self) + 16u);
  ctx.r6.s64 = 256;
  ctx.r5.s64 = int64_t(sp1) + 144;
  ctx.r4.s64 = int64_t(sp1) + 80;
  const u64 r11b = LdW(base, ctx.r3.u32 + 4u) + self;
  ctx.r3.s64 = int64_t(r11b) + 16;
  G1_CALL(C::sub_82410420(ctx, base, s));
  ctx.r3.s64 = int64_t(sp1) + 96;
  G1_CALL(C::sub_823C13D8(ctx, base, s));
  const u32 pc = u32(int64_t(self) + 327680 - 13744), pt = u32(int64_t(self) + 327680 - 13752);
  const u64 t0 = LdD(base, sp1 + 88u);
  const u64 cnt = LdD(base, pc);
  const u64 tot = LdD(base, pt);
  const u64 t1 = LdD(base, sp1 + 96u);
  G1_ST(StD(s, base, pc, cnt + 1u));
  G1_ST(StD(s, base, pt, (tot - t0) + t1));
  ctx.r3.s64 = 0;
  G1_LEAVE();
  return true;
}
}

// ---------------------------------------------------------------------------------------------------------------------
// The two larger lock users.
// ---------------------------------------------------------------------------------------------------------------------

// sub_82410110: SetEffectParameter(this, kind (byte), ?, in): the effect object at this+16 (through the vtable's offset word) is set under the
// spin lock: kind 0 -> the whole parameter record (defaults from sub_82414D20 on the stack, then the caller's record's fields converted
// word by word (the floats at +40 and +44 scaled: by 100.0 and by the float at 0x820EF9D0), handed to sub_82415200); kind 1 -> sub_82416F90(sub, 0, word);
// kind 2 -> sub_824151E8(sub, float * 100.0); kind >= 3 -> E_INVALIDARG. Returns 0 (or the error).
namespace n_82410110 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82410110)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  const u32 kind = ctx.r4.u32 & 0xFFu;
  const u32 in = ctx.r6.u32;
  G1_ENTER(240);
  u64 result = 0;
  if (kind >= 3) {
    ctx.r3.u64 = kEInvalidArg;
    G1_LEAVE();
    return true;
  }
  if (kind == 2) {
    ctx.fpscr.disableFlushMode();
    const double f31 = double(std::bit_cast<float>(LdW(base, in)));
    G1_ENTER_LOCK(depth, raised);
    (void)depth; (void)raised;
    const u64 r10 = LdW(base, u32(self) + 16u);
    ctx.fpscr.disableFlushMode();
    const double f0 = double(std::bit_cast<float>(LdW(base, 0x82001180u)));
    const u64 r11 = LdW(base, u32(r10) + 4u);
    ctx.f1.f64 = REX_FMULS_L(f31, f0);
    ctx.r3.s64 = int64_t(r11 + self) + 16;
    G1_CALL(C::sub_824151E8(ctx, base, s));
  } else if (kind == 1) {
    const u64 w = LdW(base, in);
    G1_ENTER_LOCK(depth, raised);
    (void)depth; (void)raised;
    ctx.r5.u64 = w;
    ctx.r4.s64 = 0;
    ctx.r3.s64 = int64_t(self) + 16;
    G1_CALL(C::sub_82416F90(ctx, base, s));
  } else {
    ctx.r3.s64 = int64_t(sp1) + 80;
    const u32 rec = LdW(base, in);
    G1_CALL(C::__imp__sub_82414D20(ctx, base, s));
    const u32 sp = sp1;
    G1_ST(StWs(s, base, sp + 80u, LdW(base, rec)));
    G1_ST(StWs(s, base, sp + 84u, LdB(base, rec + 4u)));
    G1_ST(StWs(s, base, sp + 88u, LdB(base, rec + 6u)));
    G1_ST(StWs(s, base, sp + 92u, LdB(base, rec + 7u)));
    G1_ST(StWs(s, base, sp + 96u, LdB(base, rec + 8u)));
    G1_ST(StWs(s, base, sp + 100u, LdB(base, rec + 9u)));
    G1_ST(StWs(s, base, sp + 104u, LdB(base, rec + 10u)));
    G1_ST(StWs(s, base, sp + 108u, LdB(base, rec + 11u)));
    G1_ST(StWs(s, base, sp + 112u, LdB(base, rec + 12u)));
    G1_ST(StWs(s, base, sp + 116u, LdB(base, rec + 13u)));
    G1_ST(StWs(s, base, sp + 120u, LdB(base, rec + 14u)));
    G1_ST(StWs(s, base, sp + 124u, LdB(base, rec + 15u)));
    G1_ST(StWs(s, base, sp + 128u, LdB(base, rec + 5u)));
    G1_ST(StWs(s, base, sp + 132u, QuietBits(LdW(base, rec + 16u))));
    G1_ST(StWs(s, base, sp + 136u, QuietBits(LdW(base, rec + 20u))));
    G1_ST(StWs(s, base, sp + 140u, QuietBits(LdW(base, rec + 24u))));
    G1_ST(StWs(s, base, sp + 144u, QuietBits(LdW(base, rec + 28u))));
    const u32 fb10 = LdW(base, rec + 32u);
    ctx.fpscr.disableFlushMode();
    const double f0 = double(std::bit_cast<float>(LdW(base, 0x82001180u)));
    G1_ST(StWs(s, base, sp + 148u, QuietBits(fb10)));
    G1_ST(StWs(s, base, sp + 152u, QuietBits(LdW(base, rec + 36u))));
    const double f8 = double(std::bit_cast<float>(LdW(base, rec + 40u)));
    const double f7 = REX_FMULS(f8, f0);
    G1_ST(StWs(s, base, sp + 156u, std::bit_cast<u32>(float(f7))));
    const double f6 = double(std::bit_cast<float>(LdW(base, rec + 44u)));
    const double f0b = double(std::bit_cast<float>(LdW(base, 0x820EF9D0u)));
    const double f5 = REX_FMULS(f6, f0b);
    G1_ST(StWs(s, base, sp + 160u, std::bit_cast<u32>(float(f5))));
    G1_ENTER_LOCK(depth, raised);
    (void)depth; (void)raised;
    ctx.r4.s64 = int64_t(sp1) + 80;
    ctx.r5.u64 = LdW(base, u32(self) + 16u);
    const u64 r11 = LdW(base, ctx.r5.u32 + 4u) + self;
    ctx.r3.s64 = int64_t(r11) + 16;
    G1_CALL(C::sub_82415200(ctx, base, s));
  }
  G1_LEAVE_LOCK();
  ctx.r3.u64 = result;
  G1_LEAVE();
  return true;
}
}

// sub_82414AE0: the library's lock command entry (r3 = a command): 0x10001 take the spin lock, 0x10002 try to take it (E_ABORT when it is busy),
// 0x10003 release it, 0x20001 enter the critical section 0x8252A360, 0x20002 try to enter it (E_ABORT when busy), 0x20003 leave it;
// anything else E_INVALIDARG. Every result register is a dead definition of the build.
namespace n_82414AE0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82414AE0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 cmd = ctx.r3.u32;
  G1_ENTER(112);
#define G1_R3(v) REX_DEAD_DEF(r3, ctx.r3.u64 = (v))
  if (cmd > 0x20001u) {
    const u32 k = cmd - 0x20000u;  // addis r11,r3,-2 ; addic. r11,r11,-2
    const int64_t r11 = int64_t(ctx.r3.s64 - 0x20000ll) - 2;
    (void)k;
    if (int32_t(r11) == 0) {  // 0x20002: try to enter the critical section
      ctx.r3.u64 = SX(kCs);
      G1_CALL(C::__imp__RtlTryEnterCriticalSection(ctx, base, s));
      if (ctx.r3.s32 != 0) { G1_R3(0); G1_LEAVE(); return true; }
      G1_R3(kEAbort);
      G1_LEAVE();
      return true;
    }
    if (u32(r11) == 1u) {  // 0x20003: leave
      ctx.r3.u64 = SX(kCs);
      G1_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
      G1_R3(0);
      G1_LEAVE();
      return true;
    }
    G1_R3(kEInvalidArg);
    G1_LEAVE();
    return true;
  }
  if (cmd == 0x20001u) {
    ctx.r3.u64 = SX(kCs);
    G1_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s));
    G1_R3(0);
    G1_LEAVE();
    return true;
  }
  const int64_t r11 = int64_t(ctx.r3.s64 - 0x10000ll) - 1;
  if (int32_t(r11) == 0 || u32(r11) == 1u) {  // 0x10001 take, 0x10002 try
    const bool tryit = u32(r11) == 1u;
    G1_CALL(C::__imp__KeRaiseIrqlToDpcLevel(ctx, base, s));
    const u64 raised = ctx.r3.u64;
    const u32 me = ctx.r13.u32;
    u32 d = LdW(base, kLock + 4u);
    const bool owned = d != 0 && me == LdW(base, kLock + 8u);
    if (!owned) {
      ctx.r3.u64 = SX(kLock);
      if (tryit) {
        G1_CALL(C::__imp__KeTryToAcquireSpinLockAtRaisedIrql(ctx, base, s));
        if ((ctx.r3.u32 & 0xFFu) == 0) {
          ctx.r3.u64 = raised;
          G1_CALL(C::__imp__KfLowerIrql(ctx, base, s));
          G1_R3(kEAbort);
          G1_LEAVE();
          return true;
        }
      } else {
        G1_CALL(C::__imp__KeAcquireSpinLockAtRaisedIrql(ctx, base, s));
      }
      G1_ST(StW(s, base, kLock + 8u, me));
      G1_ST(StB(s, base, kLock + 12u, u32(raised)));
      d = LdW(base, kLock + 4u);
    }
    d += 1u;
    G1_ST(StW(s, base, kLock + 4u, d));
    G1_R3(0);
    G1_LEAVE();
    return true;
  }
  if (u32(r11) == 2u) {  // 0x10003: release
    const u32 me = ctx.r13.u32;
    const u32 d = LdW(base, kLock + 4u);
    if (d != 0 && me == LdW(base, kLock + 8u)) {
      const u32 d2 = d - 1u;
      G1_ST(StW(s, base, kLock + 4u, d2));
      if (d2 == 0) {
        const u64 saved = LdB(base, kLock + 12u);
        G1_ST(StB(s, base, kLock + 12u, d2));
        G1_ST(StW(s, base, kLock + 8u, d2));
        ctx.r3.u64 = SX(kLock);
        G1_CALL(C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s));
        ctx.r3.u64 = saved;
        G1_CALL(C::__imp__KfLowerIrql(ctx, base, s));
      }
    }
    G1_R3(0);
    G1_LEAVE();
    return true;
  }
  G1_R3(kEInvalidArg);
  G1_LEAVE();
#undef G1_R3
  return true;
}
}

// ---------------------------------------------------------------------------------------------------------------------
// The zlib 1.1.x inflate routines the library carries (from their instructions: inflate_trees_bits, inflate_trees_dynamic,
// inflate_flush). The messages are the string pointers the original stores into z->msg (offset 24 of the stream).
// ---------------------------------------------------------------------------------------------------------------------

// sub_8240F698: inflate_trees_bits(c, bb, hp, hn?, z): a 19-code table: the work area is allocated through z->zalloc (word +32, argument
// word +40: 19 items of 4 bytes), sub_8240F220 (huft_build) builds the table from c (19 codes, the stack words 84(r1) / 92(r1) carry
// &hn and the work area), the work area is freed through z->zfree (word +36); -3 (oversubscribed) stores msg 0x820EF8CC, -5 or an empty
// table with bb == 0 stores msg 0x820EF8A8 and returns -3; -4 when the allocation fails.
namespace n_8240F698 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_8240F698)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 a3 = ctx.r3.u64, a4 = ctx.r4.u64, a5 = ctx.r5.u64, a6 = ctx.r6.u64, z = ctx.r7.u64;
  G1_ENTER(160);
  const u32 zalloc = LdW(base, u32(z) + 32u);
  ctx.r3.u64 = LdW(base, u32(z) + 40u);
  ctx.r5.s64 = 4;
  G1_ST(StWs(s, base, sp1 + 96u, 0));
  ctx.r4.s64 = 19;
  G1_VCALL(zalloc);
  const u64 work = ctx.r3.u64;
  if (int32_t(work) == 0) { ctx.r3.s64 = -4; G1_LEAVE(); return true; }
  G1_ST(StWs(s, base, sp1 + 92u, u32(work)));
  const u64 hnp = int64_t(sp1) + 96;
  ctx.r10.u64 = a6;
  ctx.r9.u64 = a4;
  ctx.r8.u64 = a5;
  ctx.r7.s64 = 0;
  ctx.r6.s64 = 0;
  G1_ST(StWs(s, base, sp1 + 84u, u32(hnp)));
  ctx.r5.s64 = 19;
  ctx.r4.s64 = 19;
  ctx.r3.u64 = a3;
  G1_CALL(C::__imp__sub_8240F220(ctx, base, s));
  u64 r30 = ctx.r3.u64;
  bool msg = false;
  u32 msgp = 0;
  if (int32_t(r30) == -3) { msg = true; msgp = 0x820EF8CCu; }
  else if (int32_t(r30) == -5 || LdW(base, u32(a4)) == 0) { r30 = u64(int64_t(-3)); msg = true; msgp = 0x820EF8A8u; }
  if (msg) G1_ST(StW(s, base, u32(z) + 24u, msgp));
  ctx.r3.u64 = LdW(base, u32(z) + 40u);
  ctx.r4.u64 = work;
  const u32 zfree = LdW(base, u32(z) + 36u);
  G1_VCALL(zfree);
  ctx.r3.u64 = r30;
  G1_LEAVE();
  return true;
}
}

// sub_8240F778: inflate_trees_dynamic(nl, nd, c, bl, bd, tl, td, hp, hn?, z (the stack word 292(r1))): the literal/length table (257 codes,
// the length bases / extras at 0x820EF6B8, +128) and the distance table (the bases / extras at +256, +376) built by sub_8240F220 in a work
// area of 288 words from z->zalloc; the error results and messages as zlib's (-3 with the message strings 0x820EF914 / 0x820EF8F4 / 0x820EF978 / 0x820EF95C / 0x820EF938), the work area freed through z->zfree; returns the result.
namespace n_8240F778 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_8240F778)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 nl = ctx.r3.u64, nd = ctx.r4.u64, c = ctx.r5.u64, bl = ctx.r6.u64, bd = ctx.r7.u64, tl = ctx.r8.u64, td = ctx.r9.u64, hp = ctx.r10.u64;
  G1_ENTER(208);
  const u64 z = LdW(base, sp1 + 292u);   // the caller's stack word (292(r1) of this function's frame)
  const u32 zalloc = LdW(base, u32(z) + 32u);
  ctx.r3.u64 = LdW(base, u32(z) + 40u);
  G1_ST(StWs(s, base, sp1 + 96u, 0));
  ctx.r5.s64 = 4;
  ctx.r4.s64 = 288;
  G1_VCALL(zalloc);
  const u64 work = ctx.r3.u64;
  if (int32_t(work) == 0) { ctx.r3.s64 = -4; G1_LEAVE(); return true; }
  constexpr u32 T = 0x820EF6B8u;
  const u64 hnp = int64_t(sp1) + 96;
  G1_ST(StWs(s, base, sp1 + 92u, u32(work)));
  ctx.r10.u64 = hp; ctx.r9.u64 = bl;
  G1_ST(StWs(s, base, sp1 + 84u, u32(hnp)));
  ctx.r7.u64 = SX(T + 128u); ctx.r8.u64 = tl; ctx.r6.u64 = SX(T); ctx.r5.s64 = 257; ctx.r4.u64 = nl; ctx.r3.u64 = c;
  G1_CALL(C::__imp__sub_8240F220(ctx, base, s));
  u64 r26 = ctx.r3.u64;
  if (int32_t(r26) != 0 || LdW(base, u32(bl)) == 0) {
    u32 msgp;
    if (int32_t(r26) != 0 && int32_t(r26) == -3) msgp = 0x820F0000u - 1772u;
    else if (int32_t(r26) != 0 && int32_t(r26) == -4) msgp = 0;
    else { r26 = u64(int64_t(-3)); msgp = 0x820F0000u - 1804u; }
    if (msgp) G1_ST(StW(s, base, u32(z) + 24u, msgp));
  } else {
    const u64 r11 = u64(u32(nl) << 2);
    G1_ST(StWs(s, base, sp1 + 92u, u32(work)));
    ctx.r7.u64 = SX(T + 376u); ctx.r6.u64 = SX(T + 256u); ctx.r10.u64 = hp;
    G1_ST(StWs(s, base, sp1 + 84u, u32(hnp)));
    ctx.r9.u64 = bd; ctx.r8.u64 = td; ctx.r5.s64 = 0; ctx.r4.u64 = nd; ctx.r3.u64 = r11 + c;
    G1_CALL(C::__imp__sub_8240F220(ctx, base, s));
    u64 r31 = ctx.r3.u64;
    bool ok = false;
    if (int32_t(r31) == 0) {
      if (LdW(base, u32(bd)) != 0 || u32(nl) <= 257u) ok = true;
      else { r31 = u64(int64_t(-3)); G1_ST(StW(s, base, u32(z) + 24u, 0x820F0000u - 1736u)); }
    } else {
      u32 msgp = 0;
      if (int32_t(r31) == -3) msgp = 0x820F0000u - 1672u;
      else if (int32_t(r31) == -5) { msgp = 0x820F0000u - 1700u; r31 = u64(int64_t(-3)); }
      else if (int32_t(r31) != -4) { msgp = 0x820F0000u - 1736u; r31 = u64(int64_t(-3)); }
      if (msgp) G1_ST(StW(s, base, u32(z) + 24u, msgp));
    }
    r26 = ok ? 0u : r31;
  }
  ctx.r3.u64 = LdW(base, u32(z) + 40u);
  ctx.r4.u64 = work;
  const u32 zfree = LdW(base, u32(z) + 36u);
  G1_VCALL(zfree);
  ctx.r3.u64 = r26;
  G1_LEAVE();
  return true;
}
}

// sub_8240F968: inflate_flush(s, z, r): copies the window's pending bytes (s+48 read pointer, s+52 write pointer, s+44 window end, s+40 window
// start) to z->next_out (z+12) in at most two pieces limited by z->avail_out (z+16), updating avail_out / total_out (z+16 / +20), the checksum
// function at s+56 (called with (s+60 the check value, the piece's start, its length), result stored to s+60 and z+48) and sub_824788D0 (the
// copy: r3 = destination, r4 = source, r5 = count); a -5 result becomes 0 when something was copied; returns it.
namespace n_8240F968 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_8240F968)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 sw = ctx.r3.u64, z = ctx.r4.u64;
  u64 r26 = ctx.r5.u64;
  G1_ENTER(144);
  const u32 so = u32(sw), zo = u32(z);
  u64 r28 = LdW(base, so + 48u);
  u64 r11 = LdW(base, so + 52u);
  u64 r27 = LdW(base, zo + 12u);
  if (u32(r28) > u32(r11)) r11 = LdW(base, so + 44u);
  u64 r30 = r11 - r28;
  r11 = LdW(base, zo + 16u);
  if (u32(r30) > u32(r11)) r30 = r11;
  for (int pass = 0; pass < 2; ++pass) {
    if (u32(r30) != 0 && int32_t(r26) == -5) r26 = 0;
    r11 = r11 - r30;
    G1_ST(StW(s, base, zo + 16u, u32(r11)));
    const u64 t = LdW(base, zo + 20u) + r30;
    G1_ST(StW(s, base, zo + 20u, u32(t)));
    const u32 fn = LdW(base, so + 56u);
    if (fn != 0) {
      ctx.r3.u64 = LdW(base, so + 60u);
      ctx.r5.u64 = r30;
      ctx.r4.u64 = r28;
      G1_VCALL(fn);
      G1_ST(StW(s, base, so + 60u, ctx.r3.u32));
      G1_ST(StW(s, base, zo + 48u, ctx.r3.u32));
    }
    ctx.r5.u64 = r30;
    ctx.r4.u64 = r28;
    ctx.r3.u64 = r27;
    G1_CALL(C::sub_824788D0(ctx, base, s));
    if (pass == 1) { r27 = r30 + r27; r11 = r30 + r28; break; }
    const u64 end = LdW(base, so + 44u);
    r11 = r30 + r28;
    r27 = r30 + r27;
    if (u32(r11) != u32(end)) break;
    r11 = LdW(base, so + 52u);
    r28 = LdW(base, so + 40u);
    if (u32(r11) == u32(end)) G1_ST(StW(s, base, so + 52u, u32(r28)));
    const u64 w = LdW(base, so + 52u);
    r11 = LdW(base, zo + 16u);
    r30 = w - r28;
    if (u32(r30) > u32(r11)) r30 = r11;
  }
  G1_ST(StW(s, base, zo + 12u, u32(r27)));
  ctx.r3.u64 = r26;
  G1_ST(StW(s, base, so + 48u, u32(r11)));
  G1_LEAVE();
  return true;
}
}

// ---------------------------------------------------------------------------------------------------------------------
// zlib 1.1.x huft_build (sub_8240F220): the Huffman decoding tables. A leaf: the work arrays (counts c[16], offsets x[17], the table
// stack u[15]) live in the original's red zone below r1 (dead after the return) and are host arrays here; every guest byte it writes
// is written: the three argument words stored at 44 / 52 / 60 (r1) (the caller's frame), the work area v[], the table entries (8 bytes: byte
// exop, byte bits, two bytes of whatever the stack held at r1-366 / r1-365 (the original builds the entry on the stack and loads it
// as a doubleword: the two pad bytes are stale stack: read from the same place), word base), *t, *m, *hn.
// r3 = b (n code lengths), r4 = n, r5 = s (simple codes below s), r6 = d (bases), r7 = e (extra bits), r8 = t (the table out),
// r9 = m (the root bits in / out), r10 = hp (the entries), 84(r1) = hn (the used count), 92(r1) = v (the work area).
// Returns 0, -3 (incomplete / oversubscribed), -4 (more than 1440 entries), -5 (incomplete set). Declines: a code length above 15 (the
// original writes outside its count array), n of 0 or above 4096, a root of more than 15 bits left alone (any value works), and any
// overlap between the memory it writes (v, hp's 1441 entries, t, m, hn, the frame words 44..63) and what it reads (b, d, e).
// ---------------------------------------------------------------------------------------------------------------------
[[gnu::always_inline]] inline u32 Slw(u32 x, u32 n) { return (n & 0x20u) ? 0u : (x << (n & 0x3Fu)); }
[[gnu::always_inline]] inline u32 Srw(u32 x, u32 n) { return (n & 0x20u) ? 0u : (x >> (n & 0x3Fu)); }
[[gnu::always_inline]] inline bool Disjoint(u32 a, u64 an, u32 b, u64 bn) { return !(u64(a) < u64(b) + bn && u64(b) < u64(a) + an); }

namespace n_8240F220 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_8240F220)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 sp = ctx.r1.u32;
  const u32 b = ctx.r3.u32, n = ctx.r4.u32, sv = ctx.r5.u32, d = ctx.r6.u32, e = ctx.r7.u32, t = ctx.r8.u32, m = ctx.r9.u32, hp = ctx.r10.u32;
  if (n == 0 || n > 4096u) [[unlikely]] return false;
  const u32 hn = LdW(base, sp + 84u), v = LdW(base, sp + 92u);
  constexpr u64 kHp = 8ull * 1441ull;
  // the red zone below r1 is the original's scratch: nothing it reads or writes may be there; what it writes may not overlap anything it reads
  const u32 zone = sp - 512u;
  if (!Straight(b, 4ull * n) || !Straight(v, 4ull * n) || !Straight(hp, kHp) || !Straight(t, 4) || !Straight(m, 4) || !Straight(hn, 4) ||
      !Straight(d, 128) || !Straight(e, 128) || !Straight(sp + 44u, 56)) [[unlikely]] return false;
  struct R { u32 a; u64 n; };
  const R wr[] = {{v, 4ull * n}, {hp, kHp}, {t, 4}, {m, 4}, {hn, 4}, {sp + 44u, 20}};              // written
  const R rd[] = {{b, 4ull * n}, {d, 128}, {e, 128}, {sp + 84u, 12}, {sp - 512u, 512}};           // read (and the red zone: neither)
  for (int i = 0; i < 6; ++i) {
    for (int j = i + 1; j < 6; ++j) if (!Disjoint(wr[i].a, wr[i].n, wr[j].a, wr[j].n)) [[unlikely]] return false;
    for (int j = 0; j < 5; ++j) if (!Disjoint(wr[i].a, wr[i].n, rd[j].a, rd[j].n)) [[unlikely]] return false;
  }
  for (int j = 0; j < 4; ++j) if (!Disjoint(rd[j].a, rd[j].n, zone, 512)) [[unlikely]] return false;
  // the code lengths
  u32 c[16] = {};
  for (u32 i = 0; i < n; ++i) {
    const u32 len = LdW(base, b + 4u * i);
    if (len > 15u) [[unlikely]] return false;
    ++c[len];
  }
  const u32 pad2 = LdB(base, sp - 366u), pad3 = LdB(base, sp - 365u);
  u32 lastbase = LdW(base, sp - 364u);   // the entry's base word lives at r1-364: an entry that does not set it repeats the last one
  // the stores of the original's first instructions
  G1_ST(StWs(s, base, sp + 44u, d));
  G1_ST(StWs(s, base, sp + 52u, e));
  G1_ST(StWs(s, base, sp + 60u, t));
  if (c[0] == n) {
    G1_ST(StW(s, base, t, 0));
    ctx.r3.s64 = 0;
    G1_ST(StW(s, base, m, 0));
    return true;
  }
  u32 l = LdW(base, m);
  u32 j = 1;
  for (; j <= 15; ++j) if (c[j]) break;   // j reaches 16 when all are zero
  const u32 k0 = j;
  if (l < j) l = j;
  u32 i = 15;
  for (; i; --i) if (c[i]) break;
  const u32 g = i;
  if (l > i) l = i;
  G1_ST(StW(s, base, m, l));
  u32 y = Slw(1u, j);
  if (j < i) {
    for (;;) {
      const u32 y2 = y - c[j];
      if (int32_t(y2) < 0) { ctx.r3.s64 = -3; return true; }
      ++j;
      y = y2 << 1;
      if (!(j < i)) break;
    }
  }
  const u32 yfin = y - c[i];
  if (int32_t(yfin) < 0) { ctx.r3.s64 = -3; return true; }
  c[i] = c[i] + yfin;
  u32 x[17] = {};
  {
    u32 jj = 0;
    for (u32 idx = 0; idx + 1 < g; ++idx) { jj += c[1 + idx]; x[2 + idx] = jj; }
  }
  // the work area: v[x[len]++] = code index
  for (u32 ii = 0; ii < n; ++ii) {
    const u32 len = LdW(base, b + 4u * ii);
    if (len != 0) { G1_ST(StW(s, base, v + 4u * x[len], ii)); ++x[len]; }
  }
  const u32 nn = x[g];
  x[0] = 0;
  u32 ii = 0;       // the code
  u32 p = v;        // the next value
  int h = -1;
  int w = -int(l);
  u32 u[16] = {};
  u32 q = 0, z = 0;
  const u32 pend = v + 4u * nn;
  int k = int(k0);
  for (; k <= int(g); ++k) {
    u32 a = c[k];
    if (a == 0) continue;
    do {
      --a;
      while (k > w + int(l)) {
        ++h;
        w += int(l);
        z = u32(int(g) - w);
        if (z > l) z = l;
        u32 jj2 = u32(k - w);
        u32 f = Slw(1u, jj2);
        if (f > a + 1u) {
          f = f - a - 1u;
          u32 xp = u32(k);
          if (jj2 < z) {
            for (;;) {
              ++jj2;
              if (!(jj2 < z)) break;
              f <<= 1;
              ++xp;
              if (f <= c[xp]) break;
              f -= c[xp];
            }
          }
        }
        z = Slw(1u, jj2);
        const u32 hnv = LdW(base, hn);
        if (hnv + z > 1440u) { ctx.r3.s64 = -4; return true; }
        q = hp + (hnv << 3);
        G1_ST(StW(s, base, hn, hnv + z));
        u[h] = q;
        if (h != 0) {
          x[h] = ii;
          const u32 exop = jj2 & 0xFFu, bits = l & 0xFFu;
          const u32 jx = Srw(ii, u32(w) - l);
          const u32 baseword = u32((int32_t(q - u[h - 1]) >> 3) - int32_t(jx));
          lastbase = baseword;
          G1_ST(StD(s, base, u[h - 1] + (jx << 3), (u64(exop) << 56) | (u64(bits) << 48) | (u64(pad2) << 40) | (u64(pad3) << 32) | baseword));
        } else {
          G1_ST(StW(s, base, LdW(base, sp + 60u), q));
        }
      }
      const u32 rbits = u32(k - w) & 0xFFu;
      u32 exop;
      if (p >= pend) exop = 192;                      // the base word is left as it was
      else {
        const u32 pv = LdW(base, p);
        p += 4;
        if (pv < sv) { exop = pv < 256u ? 0u : 96u; lastbase = pv; }
        else { exop = (LdW(base, e + 4u * (pv - sv)) + 80u) & 0xFFu; lastbase = LdW(base, d + 4u * (pv - sv)); }
      }
      const u64 ent = (u64(exop) << 56) | (u64(rbits) << 48) | (u64(pad2) << 40) | (u64(pad3) << 32) | lastbase;
      const u32 f = Slw(1u, u32(k - w));
      for (u32 jj = Srw(ii, u32(w)); jj < z; jj += f) G1_ST(StD(s, base, q + (jj << 3), ent));
      u32 jj = Slw(1u, u32(k - 1));
      for (;;) {
        const u32 tt = jj & ii;
        ii ^= jj;
        if (tt == 0) break;
        jj >>= 1;
      }
      u32 mask = Slw(1u, u32(w)) - 1u;
      while ((ii & mask) != x[h]) { --h; w -= int(l); mask = Slw(1u, u32(w)) - 1u; }
    } while (a != 0);
  }
  ctx.r3.s64 = (int32_t(yfin) != 0 && g != 1) ? -5 : 0;
  return true;
}
}

// ---------------------------------------------------------------------------------------------------------------------
// zlib 1.1.x inflate_fast (sub_8240FAC8): the fast inner loop of inflate (the decoder's hot loop for literals and matches).
// r3 = bl, r4 = bd (the table bit counts), r5 = tl, r6 = td (the literal/length and distance tables: entries of 8 bytes: exop, bits, 2 pad,
// base), r7 = the inflate-blocks state (+28 bit count, +32 bit buffer, +40 window start, +44 window end, +48 read pointer, +52 write
// pointer), r8 = the stream (+0 next_in, +4 avail_in, +8 total_in, +24 msg). Returns in r3: 0 (stopped for lack of input or output room),
// 1 (end of block code), -3 (invalid literal/length code: msg 0x82008B7C / invalid distance code: msg 0x82008B98). The masks are the table
// at 0x8252A2F8 (inflate_mask). It writes the output bytes (each store carded), the state words and the stream words in the original's
// order, reading the window / stream / state words again where the original does. No declines: every input runs as the original runs.
// ---------------------------------------------------------------------------------------------------------------------
namespace n_8240FAC8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_8240FAC8)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  constexpr u32 kMask = 0x8252A2F8u;
  const u32 bl = ctx.r3.u32, bd = ctx.r4.u32, tl = ctx.r5.u32, td = ctx.r6.u32, st = ctx.r7.u32, z = ctx.r8.u32;
  const u32 rd0 = LdW(base, st + 48u);
  u32 q = LdW(base, st + 52u);
  u32 p = LdW(base, z);
  u32 n = LdW(base, z + 4u);
  u32 b = LdW(base, st + 32u);
  u32 k = LdW(base, st + 28u);
  u32 m;
  if (q < rd0) m = rd0 - q - 1u; else m = LdW(base, st + 44u) - q;
  const u32 ml = LdW(base, kMask + (bl << 2)), md = LdW(base, kMask + (bd << 2));
  int status = 0;   // 0: stopped for room / input, 1: end of block, -3: invalid code
  for (;;) {
    while (k < 20u) { b |= Slw(LdB(base, p), k); --n; ++p; k += 8u; }
    u32 t = tl + ((ml & b) << 3);
    u32 e = LdB(base, t);
    const u32 bits = LdB(base, t + 1u);
    if (e == 0) {  // a literal
      const u32 bw = LdW(base, t + 4u);
      b = Srw(b, bits); k -= bits;
      G1_ST(StB(s, base, q, bw));
      ++q; --m;
    } else {
      u32 b2 = Srw(b, bits), k2 = k - bits;   // the running bit buffer / count of the second-level and match paths
      bool literal = false;
      bool stop = false;
      while (!(e & 0x10u)) {
        if (e & 0x40u) {
          if (e & 0x20u) status = 1;
          else { G1_ST(StW(s, base, z + 24u, 0x82010000u - 29828u)); status = -3; }
          stop = true;
          break;
        }
        t = t + ((LdW(base, t + 4u) + (LdW(base, kMask + (e << 2)) & b2)) << 3);
        e = LdB(base, t);
        const u32 bits2 = LdB(base, t + 1u);
        if (e == 0) {
          const u32 bw = LdW(base, t + 4u);
          k = k2 - bits2;
          G1_ST(StB(s, base, q, bw));
          b = Srw(b2, bits2);
          literal = true;
          break;
        }
        k2 -= bits2;
        b2 = Srw(b2, bits2);
      }
      if (stop) { b = b2; k = k2; break; }
      if (literal) { ++q; --m; }
      else {  // a length
        e &= 15u;
        const u32 cbase = LdW(base, t + 4u);
        k2 -= e;
        u32 c = (LdW(base, kMask + (e << 2)) & b2) + cbase;
        b2 = Srw(b2, e);
        while (k2 < 15u) { b2 |= Slw(LdB(base, p), k2); --n; ++p; k2 += 8u; }
        t = td + ((md & b2) << 3);
        e = LdB(base, t);
        u32 bits3 = LdB(base, t + 1u);
        k2 -= bits3; b2 = Srw(b2, bits3);
        bool bad = false;
        while (!(e & 0x10u)) {
          if (e & 0x40u) { bad = true; break; }
          t = t + ((LdW(base, t + 4u) + (LdW(base, kMask + (e << 2)) & b2)) << 3);
          bits3 = LdB(base, t + 1u);
          e = LdB(base, t);
          k2 -= bits3; b2 = Srw(b2, bits3);
        }
        if (bad) {
          G1_ST(StW(s, base, z + 24u, 0x82010000u - 29800u));
          status = -3; b = b2; k = k2;
          break;
        }
        e &= 15u;
        while (k2 < e) { b2 |= Slw(LdB(base, p), k2); --n; ++p; k2 += 8u; }
        const u32 dbase = LdW(base, t + 4u);
        k = k2 - e;
        b = Srw(b2, e);
        m -= c;
        const u32 d = (LdW(base, kMask + (e << 2)) & b2) + dbase;
        const u32 win = LdW(base, st + 40u);
        u32 r;
        if (q - win >= d) {
          r = q - d;
          const u32 v0 = LdB(base, r); ++r;
          G1_ST(StB(s, base, q, v0)); ++q;
          const u32 v1 = LdB(base, r); ++r;
          G1_ST(StB(s, base, q, v1)); ++q;
          c -= 2u;
        } else {
          u32 ee = (win - q) + d;
          const u32 wend = LdW(base, st + 44u);
          r = wend - ee;
          if (c > ee) {
            c -= ee;
            do { const u32 v = LdB(base, r); --ee; ++r; G1_ST(StB(s, base, q, v)); ++q; } while (int32_t(ee) != 0);
            r = LdW(base, st + 40u);
          }
        }
        do { const u32 v = LdB(base, r); --c; ++r; G1_ST(StB(s, base, q, v)); ++q; } while (int32_t(c) != 0);
      }
    }
    if (m < 258u || n < 10u) break;
  }
  // UNGRAB (the unused whole bytes of the bit buffer go back to the input), then UPDATE
  u32 c = LdW(base, z + 4u) - n;
  const u32 kb = k >> 3;
  if (kb < c) c = kb;
  G1_ST(StW(s, base, st + 32u, b));
  const u32 np = p - c;
  G1_ST(StW(s, base, st + 28u, k - (c << 3)));
  G1_ST(StW(s, base, z + 4u, c + n));
  const u32 w0 = LdW(base, z), w8 = LdW(base, z + 8u);
  G1_ST(StW(s, base, z, np));
  G1_ST(StW(s, base, z + 8u, (w8 - w0) + np));
  G1_ST(StW(s, base, st + 52u, q));
  ctx.r3.s64 = status;
  return true;
}
}

}  // namespace pgr3_sdk_audio_g1

namespace n_8240FED4 = pgr3_sdk_audio_g1::n_8240FED4;
namespace n_8240FED8 = pgr3_sdk_audio_g1::n_8240FED8;
namespace n_8240FE40 = pgr3_sdk_audio_g1::n_8240FE40;
namespace n_82412738 = pgr3_sdk_audio_g1::n_82412738;
namespace n_82412B88 = pgr3_sdk_audio_g1::n_82412B88;
namespace n_82410408 = pgr3_sdk_audio_g1::n_82410408;
namespace n_82412B28 = pgr3_sdk_audio_g1::n_82412B28;
namespace n_82412BA8 = pgr3_sdk_audio_g1::n_82412BA8;
namespace n_82413450 = pgr3_sdk_audio_g1::n_82413450;
namespace n_82412BB8 = pgr3_sdk_audio_g1::n_82412BB8;
namespace n_82412BE8 = pgr3_sdk_audio_g1::n_82412BE8;
namespace n_82413598 = pgr3_sdk_audio_g1::n_82413598;
namespace n_824135B8 = pgr3_sdk_audio_g1::n_824135B8;
namespace n_824135A8 = pgr3_sdk_audio_g1::n_824135A8;
namespace n_824135C8 = pgr3_sdk_audio_g1::n_824135C8;
namespace n_82414550 = pgr3_sdk_audio_g1::n_82414550;
namespace n_82414568 = pgr3_sdk_audio_g1::n_82414568;
namespace n_824149B0 = pgr3_sdk_audio_g1::n_824149B0;
namespace n_824151E0 = pgr3_sdk_audio_g1::n_824151E0;
namespace n_824151E8 = pgr3_sdk_audio_g1::n_824151E8;
namespace n_82414780 = pgr3_sdk_audio_g1::n_82414780;
namespace n_82414610 = pgr3_sdk_audio_g1::n_82414610;
namespace n_82414638 = pgr3_sdk_audio_g1::n_82414638;
namespace n_82413550 = pgr3_sdk_audio_g1::n_82413550;
namespace n_82413040 = pgr3_sdk_audio_g1::n_82413040;
namespace n_824135D8 = pgr3_sdk_audio_g1::n_824135D8;
namespace n_8240F938 = pgr3_sdk_audio_g1::n_8240F938;
namespace n_82412810 = pgr3_sdk_audio_g1::n_82412810;
namespace n_824125A0 = pgr3_sdk_audio_g1::n_824125A0;
namespace n_82414D20 = pgr3_sdk_audio_g1::n_82414D20;
namespace n_824148D8 = pgr3_sdk_audio_g1::n_824148D8;
namespace n_824149C0 = pgr3_sdk_audio_g1::n_824149C0;
namespace n_82414F08 = pgr3_sdk_audio_g1::n_82414F08;
namespace n_82414F70 = pgr3_sdk_audio_g1::n_82414F70;
namespace n_82414FD8 = pgr3_sdk_audio_g1::n_82414FD8;
namespace n_82415040 = pgr3_sdk_audio_g1::n_82415040;
namespace n_824150A8 = pgr3_sdk_audio_g1::n_824150A8;
namespace n_82415110 = pgr3_sdk_audio_g1::n_82415110;
namespace n_82415178 = pgr3_sdk_audio_g1::n_82415178;
namespace n_82412368 = pgr3_sdk_audio_g1::n_82412368;
namespace n_82412370 = pgr3_sdk_audio_g1::n_82412370;
namespace n_82412730 = pgr3_sdk_audio_g1::n_82412730;
namespace n_82412B18 = pgr3_sdk_audio_g1::n_82412B18;
namespace n_82412B20 = pgr3_sdk_audio_g1::n_82412B20;
namespace n_82412BC8 = pgr3_sdk_audio_g1::n_82412BC8;
namespace n_82412BD0 = pgr3_sdk_audio_g1::n_82412BD0;
namespace n_82412BD8 = pgr3_sdk_audio_g1::n_82412BD8;
namespace n_82412BE0 = pgr3_sdk_audio_g1::n_82412BE0;
namespace n_82412FB8 = pgr3_sdk_audio_g1::n_82412FB8;
namespace n_82412FC0 = pgr3_sdk_audio_g1::n_82412FC0;
namespace n_82412FC8 = pgr3_sdk_audio_g1::n_82412FC8;
namespace n_82412FD0 = pgr3_sdk_audio_g1::n_82412FD0;
namespace n_82413448 = pgr3_sdk_audio_g1::n_82413448;
namespace n_82414D00 = pgr3_sdk_audio_g1::n_82414D00;
namespace n_82414D10 = pgr3_sdk_audio_g1::n_82414D10;
namespace n_82413C80 = pgr3_sdk_audio_g1::n_82413C80;
namespace n_82414558 = pgr3_sdk_audio_g1::n_82414558;
namespace n_824143E8 = pgr3_sdk_audio_g1::n_824143E8;
namespace n_82414530 = pgr3_sdk_audio_g1::n_82414530;
namespace n_82413380 = pgr3_sdk_audio_g1::n_82413380;
namespace n_824133A8 = pgr3_sdk_audio_g1::n_824133A8;
namespace n_824131C0 = pgr3_sdk_audio_g1::n_824131C0;
namespace n_8240F200 = pgr3_sdk_audio_g1::n_8240F200;
namespace n_8240FEB8 = pgr3_sdk_audio_g1::n_8240FEB8;
namespace n_824145D0 = pgr3_sdk_audio_g1::n_824145D0;
namespace n_824145F0 = pgr3_sdk_audio_g1::n_824145F0;
namespace n_824126B0 = pgr3_sdk_audio_g1::n_824126B0;
namespace n_82412A88 = pgr3_sdk_audio_g1::n_82412A88;
namespace n_824131F0 = pgr3_sdk_audio_g1::n_824131F0;
namespace n_824103B0 = pgr3_sdk_audio_g1::n_824103B0;
namespace n_82414CA8 = pgr3_sdk_audio_g1::n_82414CA8;
namespace n_824122F0 = pgr3_sdk_audio_g1::n_824122F0;
namespace n_82413B98 = pgr3_sdk_audio_g1::n_82413B98;
namespace n_82413620 = pgr3_sdk_audio_g1::n_82413620;
namespace n_82412FD8 = pgr3_sdk_audio_g1::n_82412FD8;
namespace n_82413088 = pgr3_sdk_audio_g1::n_82413088;
namespace n_824133D0 = pgr3_sdk_audio_g1::n_824133D0;
namespace n_824127A0 = pgr3_sdk_audio_g1::n_824127A0;
namespace n_824126C8 = pgr3_sdk_audio_g1::n_824126C8;
namespace n_82412758 = pgr3_sdk_audio_g1::n_82412758;
namespace n_824124F8 = pgr3_sdk_audio_g1::n_824124F8;
namespace n_824125F8 = pgr3_sdk_audio_g1::n_824125F8;
namespace n_82413108 = pgr3_sdk_audio_g1::n_82413108;
namespace n_82412848 = pgr3_sdk_audio_g1::n_82412848;
namespace n_82413C98 = pgr3_sdk_audio_g1::n_82413C98;
namespace n_82413D00 = pgr3_sdk_audio_g1::n_82413D00;
namespace n_82413D68 = pgr3_sdk_audio_g1::n_82413D68;
namespace n_82413DD8 = pgr3_sdk_audio_g1::n_82413DD8;
namespace n_82413E48 = pgr3_sdk_audio_g1::n_82413E48;
namespace n_82413EA0 = pgr3_sdk_audio_g1::n_82413EA0;
namespace n_82413EF8 = pgr3_sdk_audio_g1::n_82413EF8;
namespace n_82413F50 = pgr3_sdk_audio_g1::n_82413F50;
namespace n_82414058 = pgr3_sdk_audio_g1::n_82414058;
namespace n_824140B0 = pgr3_sdk_audio_g1::n_824140B0;
namespace n_82414118 = pgr3_sdk_audio_g1::n_82414118;
namespace n_82414170 = pgr3_sdk_audio_g1::n_82414170;
namespace n_824141C8 = pgr3_sdk_audio_g1::n_824141C8;
namespace n_82414220 = pgr3_sdk_audio_g1::n_82414220;
namespace n_82414298 = pgr3_sdk_audio_g1::n_82414298;
namespace n_82413FB0 = pgr3_sdk_audio_g1::n_82413FB0;
namespace n_82414008 = pgr3_sdk_audio_g1::n_82414008;
namespace n_824143F0 = pgr3_sdk_audio_g1::n_824143F0;
namespace n_82414450 = pgr3_sdk_audio_g1::n_82414450;
namespace n_82414310 = pgr3_sdk_audio_g1::n_82414310;
namespace n_82413878 = pgr3_sdk_audio_g1::n_82413878;
namespace n_82413AA8 = pgr3_sdk_audio_g1::n_82413AA8;
namespace n_82413978 = pgr3_sdk_audio_g1::n_82413978;
namespace n_824137B0 = pgr3_sdk_audio_g1::n_824137B0;
namespace n_82413678 = pgr3_sdk_audio_g1::n_82413678;
namespace n_8240FE60 = pgr3_sdk_audio_g1::n_8240FE60;
namespace n_82412B40 = pgr3_sdk_audio_g1::n_82412B40;
namespace n_82412920 = pgr3_sdk_audio_g1::n_82412920;
namespace n_82412988 = pgr3_sdk_audio_g1::n_82412988;
namespace n_824132B8 = pgr3_sdk_audio_g1::n_824132B8;
namespace n_82413460 = pgr3_sdk_audio_g1::n_82413460;
namespace n_824134B0 = pgr3_sdk_audio_g1::n_824134B0;
namespace n_82413500 = pgr3_sdk_audio_g1::n_82413500;
namespace n_82413C20 = pgr3_sdk_audio_g1::n_82413C20;
namespace n_82414578 = pgr3_sdk_audio_g1::n_82414578;
namespace n_824144B0 = pgr3_sdk_audio_g1::n_824144B0;
namespace n_82414670 = pgr3_sdk_audio_g1::n_82414670;
namespace n_82414930 = pgr3_sdk_audio_g1::n_82414930;
namespace n_824148C0 = pgr3_sdk_audio_g1::n_824148C0;
namespace n_82412378 = pgr3_sdk_audio_g1::n_82412378;
namespace n_82410110 = pgr3_sdk_audio_g1::n_82410110;
namespace n_82414AE0 = pgr3_sdk_audio_g1::n_82414AE0;
namespace n_8240F698 = pgr3_sdk_audio_g1::n_8240F698;
namespace n_8240F778 = pgr3_sdk_audio_g1::n_8240F778;
namespace n_8240F968 = pgr3_sdk_audio_g1::n_8240F968;
namespace n_8240F220 = pgr3_sdk_audio_g1::n_8240F220;
namespace n_8240FAC8 = pgr3_sdk_audio_g1::n_8240FAC8;

}  // namespace banjo::hand
