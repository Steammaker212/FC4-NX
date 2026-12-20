// Beautiful Katamari: SDK library natives ported from Project Gotham Racing 4 (pgr3_sdk_audio_g1_natives.h) by tools/port_natives.py.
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
template <class S> [[gnu::always_inline]] inline bool StWs(S& s, u8* base, u32 a, u32 v) {
  if (!s.Note(a, 4)) [[unlikely]] return false;
  v = __builtin_bswap32(v); std::memcpy(::banjo::hot::Raw(base, a), &v, 4); return true;
}
// stfs of a loaded single's bits (lfs then stfs: a signalling NaN is quieted), and the float load as the generated code makes it
[[gnu::always_inline]] inline u32 QuietBits(u32 w) { return rex::ppc::QuietSingleBits(w); }

// a `lis` constant in a register: sign-extended to 64 bits as the generated code has it
[[gnu::always_inline]] constexpr u64 SX(u32 v) { return u64(int64_t(int32_t(v))); }

#define G1_ST(call) do { if (!(call)) [[unlikely]] return true; } while (0)

// sub_824657D0 / 824655A8 / 82468FE8: a descriptor fill: out->b0 = kind, out->h2 = value, out->b4 = 0; returns 0.
// Ported by tools/port_natives.py from PGR4 native 8240FE40 (same instructions, addresses remapped).
namespace n_824657D0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824657D0)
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
// Ported by tools/port_natives.py from PGR4 native 82412738 (same instructions, addresses remapped).
namespace n_824655A8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824655A8)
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
// Ported by tools/port_natives.py from PGR4 native 82412B88 (same instructions, addresses remapped).
namespace n_82468FE8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82468FE8)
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

// sub_82465590: AddRef of the second interface (this + 4 holds the count at +4 of itself): r3 = ++*(this+8).
// Ported by tools/port_natives.py from PGR4 native 82412B28 (same instructions, addresses remapped).
namespace n_82465590 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82465590)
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
// Ported by tools/port_natives.py from PGR4 native 82413450 (same instructions, addresses remapped).
namespace n_82464190 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82464190)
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

// sub_824642D8 / 82413B8: *out = float at this+92 / this+96 (lfs then stfs: a signalling NaN comes out quiet); returns 0.
// Ported by tools/port_natives.py from PGR4 native 82413598 (same instructions, addresses remapped).
namespace n_824642D8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824642D8)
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
// sub_824642E8 / 8241....: float at this+92 / this+96 = f1 (stfs: the generated code's REX_STORE_D_F32ANY_C); returns 0.
// Ported by tools/port_natives.py from PGR4 native 824135A8 (same instructions, addresses remapped).
namespace n_824642E8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824642E8)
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

// sub_82469F08 / 82469F30: the three words at this+20, +24, +28 (a buffer's format: sample rate, channels...) to out[0..2];
// returns 0. 82469F30 takes an interface pointer (this - 8, null stays null).
// Ported by tools/port_natives.py from PGR4 native 82414610 (same instructions, addresses remapped).
namespace n_82469F08 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82469F08)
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
// Ported by tools/port_natives.py from PGR4 native 82414638 (same instructions, addresses remapped).
namespace n_82469F30 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82469F30)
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

// sub_82464290: copies 14 words from this+32 to out (if out != 0), then the byte at this+153 to *flag (if flag != 0); returns 0.
// Ported by tools/port_natives.py from PGR4 native 82413550 (same instructions, addresses remapped).
namespace n_82464290 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82464290)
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

// sub_824656C0: a base-class constructor of the interface objects: word8 = 1, word12 = *(r4 + 4) (the owner), the two
// vtable words 0 / 4 = 0x8200587C / 0x82005860 (word 4 first holds 0x820057C8 for a moment, as in the original).
// Ported by tools/port_natives.py from PGR4 native 82412810 (same instructions, addresses remapped).
namespace n_824656C0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_824656C0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  G1_ST(StW(s, base, o + 8u, 1));
  G1_ST(StW(s, base, o + 4u, 0x820057C8u));
  const u32 owner = LdW(base, ctx.r4.u32 + 4u);
  G1_ST(StW(s, base, o + 12u, owner));
  G1_ST(StW(s, base, o, 0x8200587Cu));
  G1_ST(StW(s, base, o + 4u, 0x82005860u));
  return true;
}
}

// sub_82468D40: the destructor body of the voice object (r3 = the object): vtable words 0 / 4 = 0x820058EC / 0x820058D0, then the
// virtual-base adjustment through the sub-object at +16 (its vtable's word 4 is the offset): *(this + 16 + 52 + off - 52)
// = 0x820058C4 with off = *(*(this+16) + 4), the word at this+68 = 0x820058C0, word 4 = 0x82003DB0.
// Ported by tools/port_natives.py from PGR4 native 824125A0 (same instructions, addresses remapped).
namespace n_82468D40 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82468D40)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  G1_ST(StW(s, base, o, 0x820058ECu));
  G1_ST(StW(s, base, o + 4u, 0x820058D0u));
  const u32 r11 = o + 68u;
  const u32 vt = LdW(base, o + 16u);
  const u32 adj = LdW(base, vt + 4u);
  G1_ST(StW(s, base, (adj + r11) - 52u, 0x820058C4u));
  G1_ST(StW(s, base, r11, 0x820058C0u));
  G1_ST(StW(s, base, o + 4u, 0x82003DB0u));
  return true;
}
}

// sub_82471A48: the default effect parameters (r3 = the parameter block): ints and floats, the floats read from the image
// (0x82005DBC / 5C / 60 / 64) and stored as lfs / stfs leave them.
// Ported by tools/port_natives.py from PGR4 native 82414D20 (same instructions, addresses remapped).
namespace n_82471A48 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82471A48)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u32 o = ctx.r3.u32;
  const u32 fb12 = LdW(base, 0x82005DBCu), fb11 = LdW(base, 0x82005DC4u);
  G1_ST(StW(s, base, o + 52u, QuietBits(fb12)));
  G1_ST(StW(s, base, o, 5));
  G1_ST(StW(s, base, o + 72u, QuietBits(fb11)));
  G1_ST(StW(s, base, o + 4u, 5));
  G1_ST(StW(s, base, o + 8u, 6));
  const u32 fb0 = LdW(base, 0x82005DC0u);
  const u32 fb13 = LdW(base, 0x82005DC8u);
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

// sub_82469C00: the channel-layout table lookup (r3 = source channels, r4 = destination channels as bytes, r5 = out record):
// for a supported pair stores the byte (the layout's channel count) at out+0 and the pointer to the mix matrix at out+4
// (matrices in the table at 0x820059A8: +0, +48, +96, +144), returns out; otherwise returns 0 and writes nothing.
// Ported by tools/port_natives.py from PGR4 native 824149C0 (same instructions, addresses remapped).
namespace n_82469C00 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82469C00)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  constexpr u32 T = 0x820059A8u;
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

// The delay-line preload (sub_82471C30 / 70 / FD8 / 15040 / 150A8 / 15110 / 15178): r3 = a ring buffer object whose float at +4 is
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
// Ported by tools/port_natives.py from PGR4 native 82414F08 (same instructions, addresses remapped).
namespace n_82471C30 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82471C30)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<2048>(ctx, base, s); }
}
// Ported by tools/port_natives.py from PGR4 native 82414F70 (same instructions, addresses remapped).
namespace n_82471C98 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82471C98)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<64>(ctx, base, s); }
}
// Ported by tools/port_natives.py from PGR4 native 82414FD8 (same instructions, addresses remapped).
namespace n_82471D00 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82471D00)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<16>(ctx, base, s); }
}
// Ported by tools/port_natives.py from PGR4 native 82415040 (same instructions, addresses remapped).
namespace n_82471D68 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82471D68)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<256>(ctx, base, s); }
}
// Ported by tools/port_natives.py from PGR4 native 824150A8 (same instructions, addresses remapped).
namespace n_82471DD0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82471DD0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<32>(ctx, base, s); }
}
// Ported by tools/port_natives.py from PGR4 native 82415110 (same instructions, addresses remapped).
namespace n_82471E38 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82471E38)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { if (kOff) return false; return DelayFill<128>(ctx, base, s); }
}
// Ported by tools/port_natives.py from PGR4 native 82415178 (same instructions, addresses remapped).
namespace n_82471EA0 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82471EA0)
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
constexpr u64 kEInvalidArg = 0xFFFFFFFF80070057ull;  // lis r3,-32761; ori r3,r3,87 (sign-extended)

// An adjustor thunk: r3 += DELTA, then a tail call.
#define G1_TAIL_ADD(DELTA, CALLEE) \
  template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) { \
    if (kOff) return false; \
    ctx.r3.s64 = ctx.r3.s64 + (DELTA); \
    C::CALLEE(ctx, base, s); \
    return true; \
  }

// sub_8225C6A8: if (this) this->vtable[0](this, 1) (the scalar-deleting destructor with the delete flag); r3 unchanged.
// Ported by tools/port_natives.py from PGR4 native 8240FEB8 (same instructions, addresses remapped).
namespace n_8225C6A8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_8225C6A8)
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

// sub_82469EE8 / 8246FD88: from an interface pointer to the object (this - 8, null stays null): the object's vtable slot 4 / 8.
// Ported by tools/port_natives.py from PGR4 native 824145D0 (same instructions, addresses remapped).
namespace n_82469EE8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82469EE8)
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
// Ported by tools/port_natives.py from PGR4 native 824145F0 (same instructions, addresses remapped).
namespace n_8246FD88 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_8246FD88)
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

// sub_82465508: this->vtable[28](this, *(r4 + 8)) as a tail call.
// Ported by tools/port_natives.py from PGR4 native 824126B0 (same instructions, addresses remapped).
namespace n_82465508 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82465508)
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

// sub_82468F50: SetValue(this, kindA, kindB, in) with kindA/B bytes: (1,3) -> slot 40 (r4 = *in), (0,2) -> slot 32 (r4 = byte *in),
// (2,3) -> slot 48 (r4 = *in); else E_INVALIDARG. A tail call.
// Ported by tools/port_natives.py from PGR4 native 82412A88 (same instructions, addresses remapped).
namespace n_82468F50 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82468F50)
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

// sub_82463F20 / 82463FE8: property dispatch through the sub-object at this+12 (r3 += 12): kinds (2,3) with the property size
// at r6+4: 56 or 60 -> slot 44 / 48 of the sub-object (62: with the data pointer r4 = *r6, r5 = 0 or r4 + 56 / byte r4+56);
// (0,1) -> slot 52 / 56, (1,1) -> slot 60 / 64; else E_INVALIDARG.
// Ported by tools/port_natives.py from PGR4 native 824131F0 (same instructions, addresses remapped).
namespace n_82463F20 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82463F20)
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

// sub_82464318: the destructor of that object without the free: vtables 0x82005838 / 0x820057E8, sub_8246A350(this + 12),
// vtable 0x82003DB0; r3 is the callee's.
// Ported by tools/port_natives.py from PGR4 native 82413620 (same instructions, addresses remapped).
namespace n_82464318 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82464318)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self = ctx.r3.u64;
  G1_ENTER(96);
  ctx.r3.s64 = int64_t(self) + 12;
  G1_ST(StW(s, base, u32(self), 0x82005838u));
  G1_ST(StW(s, base, u32(ctx.r3.u64), 0x820057E8u));
  G1_CALL(C::__imp__sub_8246A350(ctx, base, s));
  G1_ST(StW(s, base, u32(self), 0x82003DB0u));
  G1_LEAVE();
  return true;
}
}

// sub_82464110: the constructor of the voice-sink object: word 4 = 1, word 8 = *(r4 + 4), sub_8246A310 on this + 12, vtables
// 0x82005838 / 0x820057E8 (word 0 held 0x820057C8 meanwhile); the result register is a dead definition of the build.
// Ported by tools/port_natives.py from PGR4 native 824133D0 (same instructions, addresses remapped).
namespace n_82464110 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82464110)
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
  G1_ST(StW(s, base, u32(self), 0x820057C8u));
  G1_ST(StW(s, base, u32(self) + 4u, 1));
  const u32 owner = LdW(base, ctx.r4.u32 + 4u);
  G1_ST(StW(s, base, u32(self) + 8u, owner));
  G1_CALL(C::__imp__sub_8246A310(ctx, base, s));
  REX_DEAD_DEF(r3, ctx.r3.u64 = self);
  G1_ST(StW(s, base, u32(self), 0x82005838u));
  G1_ST(StW(s, base, u32(sub), 0x820057E8u));
  G1_LEAVE();
  return true;
}
}

// ---------------------------------------------------------------------------------------------------------------------
// Lock-taking wrappers. Two locks: the library's critical section at 0x825C2344 (RtlEnter / RtlLeaveCriticalSection) and XAudio's
// recursive spin lock object at 0x825F7C50 (+4 depth, +8 owner thread (r13), +12 the saved IRQL byte) taken with
// KeRaiseIrqlToDpcLevel + KeAcquireSpinLockAtRaisedIrql and released with KeReleaseSpinLockFromRaisedIrql + KfLowerIrql, in
// the original's order (lock order is behaviour: nothing here reorders, merges or drops a kernel call).
// ---------------------------------------------------------------------------------------------------------------------
#define G1_CALL_B(x) do { x; if (s.Stopped()) [[unlikely]] return false; } while (0)
constexpr u32 kCs = 0x825C2344u;
constexpr u32 kLock = 0x825F7C50u;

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

// ---------------------------------------------------------------------------------------------------------------------
// Methods with their own frames and indirect calls.
// ---------------------------------------------------------------------------------------------------------------------

// sub_8246A078: Release(this): the count at +4 is decremented (the stored word wraps, the returned register does not); at zero the object's
// vtable[3](this) (the destructor) runs and 0 is returned, else the new count (a 64-bit value, -1 for a count that was 0).
// Ported by tools/port_natives.py from PGR4 native 8240FE60 (same instructions, addresses remapped).
namespace n_8246A078 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_8246A078)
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

// sub_82463FE8: property dispatch through the sub-object at this + 12 (see 82463F20): (2,3) with the size word r6+4 = 56 / 60 -> slot 48 (r5 = 0 /
// byte r4+56), (0,1) -> slot 56 (f1 = *r6), (1,1) -> slot 64 (f1 = *r6); else E_INVALIDARG. A tail call.
// Ported by tools/port_natives.py from PGR4 native 824132B8 (same instructions, addresses remapped).
namespace n_82463FE8 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_82463FE8)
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

// sub_8246A210: from an interface pointer to the buffer object (this - 8, null stays null), then sub_8246A0E8 (the format change).
// Ported by tools/port_natives.py from PGR4 native 824148C0 (same instructions, addresses remapped).
namespace n_8246A210 {

#if PGR3_SDK_AUDIO_G1_OFF || defined(PGR3_SDK_AUDIO_G1_OFF_8246A210)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  ctx.r3.s64 = ctx.r3.u32 != 0 ? ctx.r3.s64 - 8 : 0;
  C::sub_8246A0E8(ctx, base, s);
  return true;
}
}
}  // namespace pgr3_sdk_audio_g1
// Ported by tools/port_natives.py from PGR4 native 8240FE40 (same instructions, addresses remapped).
namespace n_824657D0 = pgr3_sdk_audio_g1::n_824657D0;
// Ported by tools/port_natives.py from PGR4 native 82412738 (same instructions, addresses remapped).
namespace n_824655A8 = pgr3_sdk_audio_g1::n_824655A8;
// Ported by tools/port_natives.py from PGR4 native 82412B88 (same instructions, addresses remapped).
namespace n_82468FE8 = pgr3_sdk_audio_g1::n_82468FE8;
// Ported by tools/port_natives.py from PGR4 native 82412B28 (same instructions, addresses remapped).
namespace n_82465590 = pgr3_sdk_audio_g1::n_82465590;
// Ported by tools/port_natives.py from PGR4 native 82413450 (same instructions, addresses remapped).
namespace n_82464190 = pgr3_sdk_audio_g1::n_82464190;
// Ported by tools/port_natives.py from PGR4 native 82413598 (same instructions, addresses remapped).
namespace n_824642D8 = pgr3_sdk_audio_g1::n_824642D8;
// Ported by tools/port_natives.py from PGR4 native 824135A8 (same instructions, addresses remapped).
namespace n_824642E8 = pgr3_sdk_audio_g1::n_824642E8;
// Ported by tools/port_natives.py from PGR4 native 82414610 (same instructions, addresses remapped).
namespace n_82469F08 = pgr3_sdk_audio_g1::n_82469F08;
// Ported by tools/port_natives.py from PGR4 native 82414638 (same instructions, addresses remapped).
namespace n_82469F30 = pgr3_sdk_audio_g1::n_82469F30;
// Ported by tools/port_natives.py from PGR4 native 82413550 (same instructions, addresses remapped).
namespace n_82464290 = pgr3_sdk_audio_g1::n_82464290;
// Ported by tools/port_natives.py from PGR4 native 82412810 (same instructions, addresses remapped).
namespace n_824656C0 = pgr3_sdk_audio_g1::n_824656C0;
// Ported by tools/port_natives.py from PGR4 native 824125A0 (same instructions, addresses remapped).
namespace n_82468D40 = pgr3_sdk_audio_g1::n_82468D40;
// Ported by tools/port_natives.py from PGR4 native 82414D20 (same instructions, addresses remapped).
namespace n_82471A48 = pgr3_sdk_audio_g1::n_82471A48;
// Ported by tools/port_natives.py from PGR4 native 824149C0 (same instructions, addresses remapped).
namespace n_82469C00 = pgr3_sdk_audio_g1::n_82469C00;
// Ported by tools/port_natives.py from PGR4 native 82414F08 (same instructions, addresses remapped).
namespace n_82471C30 = pgr3_sdk_audio_g1::n_82471C30;
// Ported by tools/port_natives.py from PGR4 native 82414F70 (same instructions, addresses remapped).
namespace n_82471C98 = pgr3_sdk_audio_g1::n_82471C98;
// Ported by tools/port_natives.py from PGR4 native 82414FD8 (same instructions, addresses remapped).
namespace n_82471D00 = pgr3_sdk_audio_g1::n_82471D00;
// Ported by tools/port_natives.py from PGR4 native 82415040 (same instructions, addresses remapped).
namespace n_82471D68 = pgr3_sdk_audio_g1::n_82471D68;
// Ported by tools/port_natives.py from PGR4 native 824150A8 (same instructions, addresses remapped).
namespace n_82471DD0 = pgr3_sdk_audio_g1::n_82471DD0;
// Ported by tools/port_natives.py from PGR4 native 82415110 (same instructions, addresses remapped).
namespace n_82471E38 = pgr3_sdk_audio_g1::n_82471E38;
// Ported by tools/port_natives.py from PGR4 native 82415178 (same instructions, addresses remapped).
namespace n_82471EA0 = pgr3_sdk_audio_g1::n_82471EA0;
// Ported by tools/port_natives.py from PGR4 native 8240FEB8 (same instructions, addresses remapped).
namespace n_8225C6A8 = pgr3_sdk_audio_g1::n_8225C6A8;
// Ported by tools/port_natives.py from PGR4 native 824145D0 (same instructions, addresses remapped).
namespace n_82469EE8 = pgr3_sdk_audio_g1::n_82469EE8;
// Ported by tools/port_natives.py from PGR4 native 824145F0 (same instructions, addresses remapped).
namespace n_8246FD88 = pgr3_sdk_audio_g1::n_8246FD88;
// Ported by tools/port_natives.py from PGR4 native 824126B0 (same instructions, addresses remapped).
namespace n_82465508 = pgr3_sdk_audio_g1::n_82465508;
// Ported by tools/port_natives.py from PGR4 native 82412A88 (same instructions, addresses remapped).
namespace n_82468F50 = pgr3_sdk_audio_g1::n_82468F50;
// Ported by tools/port_natives.py from PGR4 native 824131F0 (same instructions, addresses remapped).
namespace n_82463F20 = pgr3_sdk_audio_g1::n_82463F20;
// Ported by tools/port_natives.py from PGR4 native 82413620 (same instructions, addresses remapped).
namespace n_82464318 = pgr3_sdk_audio_g1::n_82464318;
// Ported by tools/port_natives.py from PGR4 native 824133D0 (same instructions, addresses remapped).
namespace n_82464110 = pgr3_sdk_audio_g1::n_82464110;
// Ported by tools/port_natives.py from PGR4 native 8240FE60 (same instructions, addresses remapped).
namespace n_8246A078 = pgr3_sdk_audio_g1::n_8246A078;
// Ported by tools/port_natives.py from PGR4 native 824132B8 (same instructions, addresses remapped).
namespace n_82463FE8 = pgr3_sdk_audio_g1::n_82463FE8;
// Ported by tools/port_natives.py from PGR4 native 824148C0 (same instructions, addresses remapped).
namespace n_8246A210 = pgr3_sdk_audio_g1::n_8246A210;
}  // namespace banjo::hand