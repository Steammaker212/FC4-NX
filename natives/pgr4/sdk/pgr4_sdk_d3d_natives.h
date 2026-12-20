// Project Gotham Racing 4 (XDK 2.0.6132, title 4D5307F9): hand-written natives of the statically linked Direct3D-side / system
// library code that runs as guest code (D3DX maths, XGraphics helpers, block fills and copies, byte-order helpers). The Direct3D
// device functions (the hooks) and everything only they reach are not here. See notes.md and library_map.md.
//
// Every native here is EXACT: the same stored bytes, the same store-card marks, the same registers its hand_lines.txt line names
// and the same flush-mode state as the recompiled original, for every input it accepts; an input outside what it reproduces
// exactly makes it return false before anything is written or changed (the recompiled function then runs).
//
// Form: banjo_hand_natives.h's (namespace banjo::hand::n_<ADDR>, template <class S> bool Native(PPCContext&, uint8_t*, S&);
// s.Note(addr, len) before every guest store, `if (!s.Note(..)) return true;`). Include after the generated pch (it has its own
// includes). Kill switches: PGR4_SDK_D3D_OFF (all) or PGR4_SDK_D3D_OFF_<ADDRESS> (one); all default to on.
//
// What is NOT written, by design: the words the original keeps below the caller's r1 (the red zone: constants and vectors it
// spills and reads back at once, and the millicode's register saves): dead after the return. The volatile registers the original
// uses as scratch (r4-r12, v0-v13 ...) are not reproduced; hand_lines.txt names the ones a native sets (exact=).
#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <rex/ppc/diet_ops.h>

#include <rex/ppc/context.h>
#include <simde/x86/sse2.h>
#include <simde/x86/sse4.1.h>
#include "cpu/banjo_hot_common.h"

// A value that crosses a flush-mode switch goes through this: the compiler may not move the float operation that makes or
// uses it over the switch (the switch is an asm volatile and so is this).
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E1A00)
#define PGR4_D3D_ON_826E1A00 0
#else
#define PGR4_D3D_ON_826E1A00 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E1970)
#define PGR4_D3D_ON_826E1970 0
#else
#define PGR4_D3D_ON_826E1970 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E1E18)
#define PGR4_D3D_ON_826E1E18 0
#else
#define PGR4_D3D_ON_826E1E18 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E38D0)
#define PGR4_D3D_ON_826E38D0 0
#else
#define PGR4_D3D_ON_826E38D0 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E39D0)
#define PGR4_D3D_ON_826E39D0 0
#else
#define PGR4_D3D_ON_826E39D0 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E1AA0)
#define PGR4_D3D_ON_826E1AA0 0
#else
#define PGR4_D3D_ON_826E1AA0 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E1B60)
#define PGR4_D3D_ON_826E1B60 0
#else
#define PGR4_D3D_ON_826E1B60 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E1CC8)
#define PGR4_D3D_ON_826E1CC8 0
#else
#define PGR4_D3D_ON_826E1CC8 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E3970)
#define PGR4_D3D_ON_826E3970 0
#else
#define PGR4_D3D_ON_826E3970 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E2590)
#define PGR4_D3D_ON_826E2590 0
#else
#define PGR4_D3D_ON_826E2590 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E26A8)
#define PGR4_D3D_ON_826E26A8 0
#else
#define PGR4_D3D_ON_826E26A8 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E2140)
#define PGR4_D3D_ON_826E2140 0
#else
#define PGR4_D3D_ON_826E2140 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E17F0)
#define PGR4_D3D_ON_826E17F0 0
#else
#define PGR4_D3D_ON_826E17F0 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E1910)
#define PGR4_D3D_ON_826E1910 0
#else
#define PGR4_D3D_ON_826E1910 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E1850)
#define PGR4_D3D_ON_826E1850 0
#else
#define PGR4_D3D_ON_826E1850 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826E18B0)
#define PGR4_D3D_ON_826E18B0 0
#else
#define PGR4_D3D_ON_826E18B0 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826A4970)
#define PGR4_D3D_ON_826A4970 0
#else
#define PGR4_D3D_ON_826A4970 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826A4A70)
#define PGR4_D3D_ON_826A4A70 0
#else
#define PGR4_D3D_ON_826A4A70 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826B2310)
#define PGR4_D3D_ON_826B2310 0
#else
#define PGR4_D3D_ON_826B2310 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826B2634)
#define PGR4_D3D_ON_826B2634 0
#else
#define PGR4_D3D_ON_826B2634 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826B2B00)
#define PGR4_D3D_ON_826B2B00 0
#else
#define PGR4_D3D_ON_826B2B00 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826B2E90)
#define PGR4_D3D_ON_826B2E90 0
#else
#define PGR4_D3D_ON_826B2E90 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826A4430)
#define PGR4_D3D_ON_826A4430 0
#else
#define PGR4_D3D_ON_826A4430 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826DFD48)
#define PGR4_D3D_ON_826DFD48 0
#else
#define PGR4_D3D_ON_826DFD48 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826EF1D8)
#define PGR4_D3D_ON_826EF1D8 0
#else
#define PGR4_D3D_ON_826EF1D8 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826B33B0)
#define PGR4_D3D_ON_826B33B0 0
#else
#define PGR4_D3D_ON_826B33B0 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826B2048)
#define PGR4_D3D_ON_826B2048 0
#else
#define PGR4_D3D_ON_826B2048 1
#endif
#if defined(PGR4_SDK_D3D_OFF) || defined(PGR4_SDK_D3D_OFF_826BECD8)
#define PGR4_D3D_ON_826BECD8 0
#else
#define PGR4_D3D_ON_826BECD8 1
#endif
#if defined(__aarch64__)
#define PGR4_D3D_FENCE(x) __asm__ volatile("" : "+w"(x))
#else
#define PGR4_D3D_FENCE(x) __asm__ volatile("" : "+x"(x))
#endif

namespace banjo::hand {

namespace pgr4_sdk_d3d {

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;
using V = simde__m128;

[[gnu::always_inline]] inline u32 Ld32(u8* base, u32 a) {
  u32 v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline u32 Ld16(u8* base, u32 a) {
  uint16_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 2);
  return __builtin_bswap16(v);
}
[[gnu::always_inline]] inline u32 Ld8(u8* base, u32 a) { return *::banjo::hot::Raw(base, a); }
// The stores (the caller has called s.Note): St* without the store card (stack), Sc* with it.
[[gnu::always_inline]] inline void St32(u8* base, u32 a, u32 v) {
  v = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 4);
}
// The store card of one store: the page of its FIRST byte only (the original's REX_CARD(ea): a store running into the next page marks only the first).
[[gnu::always_inline]] inline void Card1(u8* base, u32 a) { ::banjo::hot::Card(base, a, 1); }
[[gnu::always_inline]] inline void Sc32(u8* base, u32 a, u32 v) {
  St32(base, a, v);
  Card1(base, a);
}
[[gnu::always_inline]] inline void St16(u8* base, u32 a, u32 v) {
  const uint16_t w = __builtin_bswap16(uint16_t(v));
  std::memcpy(::banjo::hot::Raw(base, a), &w, 2);
}
[[gnu::always_inline]] inline void St8(u8* base, u32 a, u32 v) { *::banjo::hot::Raw(base, a) = u8(v); }

// [a, a + n) is one stretch of host memory (no wrap round 4 GB, not across the physical-view boundary). n >= 1.
[[gnu::always_inline]] inline bool Straight(u32 a, u64 n) {
  if (u64(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(u32(a + n - 1u));
}
// [a, a + an) and [b, b + bn) share a byte (both Straight).
[[gnu::always_inline]] inline bool Overlap(u32 a, u64 an, u32 b, u64 bn) { return u64(a) < u64(b) + bn && u64(b) < u64(a) + an; }

// The vectors: a PPC vector register in the host's lane order (PPC word i = host lane 3 - i, as the generated code's
// REX_BSWAP128 loads put it). Words below are in PPC order (word 0 = the first in memory).
[[gnu::always_inline]] inline V Vw(u32 w0, u32 w1, u32 w2, u32 w3) {
  return simde_mm_castsi128_ps(simde_mm_set_epi32(int(w0), int(w1), int(w2), int(w3)));
}
[[gnu::always_inline]] inline V Vk(u32 w) { return simde_mm_castsi128_ps(simde_mm_set1_epi32(int(w))); }
template <int I>
[[gnu::always_inline]] inline u32 Wd(V v) {  // PPC word I
  return u32(simde_mm_cvtsi128_si32(simde_mm_shuffle_epi32(simde_mm_castps_si128(v), (3 - I) * 0x55)));
}
// 16 bytes at a as a vector (what lvx + lvsl + vperm give for any byte alignment).
[[gnu::always_inline]] inline V LdV(u8* base, u32 a) { return Vw(Ld32(base, a), Ld32(base, a + 4), Ld32(base, a + 8), Ld32(base, a + 12)); }
// A NaN among float words: declined by the arithmetic natives (which of two NaN payloads a multiply returns follows the host
// instruction's operand order, which a compiler may swap).
[[gnu::always_inline]] inline bool IsNan(u32 w) { return (w & 0x7FFFFFFFu) > 0x7F800000u; }
// The words a stvewx run stores: word i of the (already rotated) result to (a + 4 i) & ~3. Note, store, card.
template <class S>
[[gnu::always_inline]] inline bool PutWords(u8* base, S& s, u32 a, const u32* w, int n) {
  const u32 e = a & ~3u;
  if (!s.Note(e, 4u * n)) [[unlikely]] return false;
  for (int i = 0; i < n; i++) St32(base, e + 4u * i, w[i]);
  ::banjo::hot::Card(base, e, 4u * n);
  return true;
}
// stfs of a double register: the original's own conversion.
[[gnu::always_inline]] inline u32 Stfs(double d) { return std::bit_cast<u32>(float(d)); }

}  // namespace pgr4_sdk_d3d

// ===================================== D3DX-style vector / matrix leaves (0x826E17F0 .. 0x826E3A00) =====================================
// Hand-scheduled VMX128: operands are read with lvx + lvsl + vperm (the bytes AT the pointer, any alignment), results written by stvewx
// (after an lvsr / vperm rotation, i.e. word i at r3 + 4 i for a 4-aligned r3: such a native declines a result pointer that is not
// 4-aligned; where each stored word is a splat of one lane the unaligned store address is (r3 + 4 i) & ~3 exactly as the original's).
// Every input is loaded before the first store (so an output over an input behaves as in the original). The epsilon of the
// normalisers is the word at 0x820010AC, read from the image as the original reads it.
namespace pgr4_sdk_d3d {
// The normalisers' core. v11 = the vector, DP = the dot-product mask the original uses (0xEF: three lanes, 0xFF: all). Zero if
// eps >= length squared in every lane, else v11 * (rsqrt estimate refined by one Newton step), the original's operation order.
template <int DP>
[[gnu::always_inline]] inline V Normalise(PPCContext& ctx, u32 epsBits, V v11) {
  ctx.fpscr.enableFlushMode();
  PGR4_D3D_FENCE(v11);
  V v12 = simde_mm_dp_ps(v11, v11, DP);
  const V eps = Vk(epsBits);
  PGR4_D3D_FENCE(v12);
  if (simde_mm_movemask_ps(simde_mm_cmpge_ps(eps, v12)) == 0xF) return simde_mm_setzero_ps();
  V v13 = REX_VCFSX_N(simde_mm_set1_epi32(1), 1);
  V v0 = REX_VRSQRTEFP(v12);
  const V v10 = simde_mm_mul_ps(v0, v0);
  v12 = simde_mm_mul_ps(v12, v13);
  v13 = REX_VNMSUBFP(v12, v10, v13);
  v0 = REX_VMADDFP(v0, v13, v0);
  return simde_mm_mul_ps(v11, v0);
}
[[gnu::always_inline]] inline u32 Eps(u8* base) { return rex::ppc::QuietSingleBits(REX_RO_CFG_U32(0x820010AC, 0x800000u, Ld32(base, 0x820010ACu))); }
}  // namespace pgr4_sdk_d3d

// sub_826E1A00 - D3DXVec3Normalize(out = r3, in = r4): three floats at r4, x / |v| through the estimate + one Newton step, zero if the
// squared length is <= the epsilon; three words stored (a splat each: any r3 alignment).
// Declined: a NaN in x, y, z; ranges that wrap or cross the physical-view boundary.
namespace n_826E1A00 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826E1A00) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 out = ctx.r3.u32, in = ctx.r4.u32;
  if (!Straight(in, 12) || !Straight(out & ~3u, 12)) [[unlikely]] return false;
  const u32 x = Ld32(base, in), y = Ld32(base, in + 4), z = Ld32(base, in + 8);
  if (IsNan(x) || IsNan(y) || IsNan(z)) [[unlikely]] return false;
  const V r = Normalise<0xEF>(ctx, Eps(base), Vw(x, y, z, 0));
  const u32 w[3] = {Wd<0>(r), Wd<1>(r), Wd<2>(r)};
  PutWords(base, s, out, w, 3);
  return true;
}
}  // namespace n_826E1A00

// sub_826E1970 - the two-component normaliser (out = r3, in = r4): x, y at r4 with the same epsilon test and refinement on x^2 + y^2;
// two words stored (a splat each).
namespace n_826E1970 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826E1970) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 out = ctx.r3.u32, in = ctx.r4.u32;
  if (!Straight(in, 8) || !Straight(out & ~3u, 8)) [[unlikely]] return false;
  const u32 x = Ld32(base, in), y = Ld32(base, in + 4);
  if (IsNan(x) || IsNan(y)) [[unlikely]] return false;
  // the original's dot product is over (0, 0, x, y); the product with the vector is over (x, y, z, w) of which only x, y are stored
  ctx.fpscr.enableFlushMode();
  V vd = Vw(0, 0, x, y), vn = Vw(x, y, 0, 0);
  PGR4_D3D_FENCE(vd);
  PGR4_D3D_FENCE(vn);
  V v13 = simde_mm_dp_ps(vd, vd, 0xFF);
  PGR4_D3D_FENCE(v13);
  V r = simde_mm_setzero_ps();
  if (simde_mm_movemask_ps(simde_mm_cmpge_ps(Vk(Eps(base)), v13)) != 0xF) {
    V v12 = REX_VCFSX_N(simde_mm_set1_epi32(1), 1);
    V v0 = REX_VRSQRTEFP(v13);
    const V v10 = simde_mm_mul_ps(v0, v0);
    v13 = simde_mm_mul_ps(v13, v12);
    v13 = REX_VNMSUBFP(v13, v10, v12);
    v0 = REX_VMADDFP(v0, v13, v0);
    r = simde_mm_mul_ps(vn, v0);
  }
  const u32 w[2] = {Wd<0>(r), Wd<1>(r)};
  PutWords(base, s, out, w, 2);
  return true;
}
}  // namespace n_826E1970

// sub_826E1E18 - the four-component normaliser (out = r3, in = r4): w^2 + x^2 + y^2 + z^2 by a four-lane dot, four words stored.
// Declined: a result pointer that is not 4-aligned; NaN in any of the four.
namespace n_826E1E18 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826E1E18) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 out = ctx.r3.u32, in = ctx.r4.u32;
  if ((out & 3u) || !Straight(in, 16) || !Straight(out, 16)) [[unlikely]] return false;
  const V v = LdV(base, in);
  if (IsNan(Wd<0>(v)) || IsNan(Wd<1>(v)) || IsNan(Wd<2>(v)) || IsNan(Wd<3>(v))) [[unlikely]] return false;
  const V r = Normalise<0xFF>(ctx, Eps(base), v);
  const u32 w[4] = {Wd<0>(r), Wd<1>(r), Wd<2>(r), Wd<3>(r)};
  PutWords(base, s, out, w, 4);
  return true;
}
}  // namespace n_826E1E18

// sub_826E38D0 - the three-length normaliser of a four-word vector (out = r3, in = r4): the length from x, y, z (the dot over three
// lanes), all four words scaled (w too) and stored.
namespace n_826E38D0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826E38D0) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 out = ctx.r3.u32, in = ctx.r4.u32;
  if ((out & 3u) || !Straight(in, 16) || !Straight(out, 16)) [[unlikely]] return false;
  const V v = LdV(base, in);
  if (IsNan(Wd<0>(v)) || IsNan(Wd<1>(v)) || IsNan(Wd<2>(v)) || IsNan(Wd<3>(v))) [[unlikely]] return false;
  const V r = Normalise<0xEF>(ctx, Eps(base), v);
  const u32 w[4] = {Wd<0>(r), Wd<1>(r), Wd<2>(r), Wd<3>(r)};
  PutWords(base, s, out, w, 4);
  return true;
}
}  // namespace n_826E38D0

// The matrix rows: 64 bytes at m as four vectors (what lvx + lvsl + vperm give).
namespace pgr4_sdk_d3d {
[[gnu::always_inline]] inline bool AnyNan16(u8* base, u32 m, u32* w) {
  u32 acc = 0;
  for (int i = 0; i < 16; i++) { w[i] = Ld32(base, m + 4u * i); acc |= u32(IsNan(w[i])); }
  return acc != 0;
}
[[gnu::always_inline]] inline V Row(const u32* w, int i) { return Vw(w[4 * i], w[4 * i + 1], w[4 * i + 2], w[4 * i + 3]); }
}  // namespace pgr4_sdk_d3d

// sub_826E39D0 - D3DXVec4Transform(out = r3, v = r4, m = r5): out = v * m, each word the sum ((w * row3 + z * row2) + (y * row1 + x * row0))
// through the tree's REX_MAT_ROW1; four words stored (20 callers). Declined: r3 not 4-aligned, NaN anywhere.
namespace n_826E39D0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826E39D0) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 out = ctx.r3.u32, in = ctx.r4.u32, mp = ctx.r5.u32;
  if ((out & 3u) || !Straight(in, 16) || !Straight(mp, 64) || !Straight(out, 16)) [[unlikely]] return false;
  u32 m[16];
  const V v = LdV(base, in);
  if (AnyNan16(base, mp, m) || IsNan(Wd<0>(v)) || IsNan(Wd<1>(v)) || IsNan(Wd<2>(v)) || IsNan(Wd<3>(v))) [[unlikely]] return false;
  ctx.fpscr.enableFlushMode();
  V vv = v, r0 = Row(m, 0), r1 = Row(m, 1), r2 = Row(m, 2), r3 = Row(m, 3);
  PGR4_D3D_FENCE(vv);
  PGR4_D3D_FENCE(r0);
  PGR4_D3D_FENCE(r1);
  PGR4_D3D_FENCE(r2);
  PGR4_D3D_FENCE(r3);
  const V r = REX_MAT_ROW1(vv, r3, r2, r1, r0);
  const u32 w[4] = {Wd<0>(r), Wd<1>(r), Wd<2>(r), Wd<3>(r)};
  PutWords(base, s, out, w, 4);
  return true;
}
}  // namespace n_826E39D0

// sub_826E1AA0 - D3DXVec3TransformCoord(out = r3, v = r4, m = r5): (x, y, z, 1) * m, then divided by w through the reciprocal estimate
// with two Newton steps (the original's vrefp / vnmsubfp / vmaddfp chain, the estimate itself where the refined one is NaN);
// three words stored (a splat each: any r3 alignment) (11 callers). Declined: NaN anywhere.
namespace n_826E1AA0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826E1AA0) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 out = ctx.r3.u32, in = ctx.r4.u32, mp = ctx.r5.u32;
  if (!Straight(in, 12) || !Straight(mp, 64) || !Straight(out & ~3u, 12)) [[unlikely]] return false;
  u32 m[16];
  const u32 x = Ld32(base, in), y = Ld32(base, in + 4), z = Ld32(base, in + 8);
  if (AnyNan16(base, mp, m) || IsNan(x) || IsNan(y) || IsNan(z)) [[unlikely]] return false;
  // the original's vupkd3d of zero gives (3.0, 3.0, 0.0, 1.0): word 3 is the 1.0 it splats
  ctx.fpscr.enableFlushMode();
  V r0 = Row(m, 0), r1 = Row(m, 1), r2 = Row(m, 2), r3 = Row(m, 3), vx = Vk(x), vy = Vk(y), vz = Vk(z);
  PGR4_D3D_FENCE(r0);
  PGR4_D3D_FENCE(r1);
  PGR4_D3D_FENCE(r2);
  PGR4_D3D_FENCE(r3);
  PGR4_D3D_FENCE(vx);
  PGR4_D3D_FENCE(vy);
  PGR4_D3D_FENCE(vz);
  const V one = Vk(0x3F800000u);
  V v11 = REX_VMADDFP(r2, vz, r3);
  v11 = REX_VMADDFP(vy, r1, v11);
  v11 = REX_VMADDFP(vx, r0, v11);
  const V w3 = simde_mm_shuffle_ps(v11, v11, 0);  // word 3 in every lane
  V v13 = REX_VREFP(w3);
  V v0 = REX_VNMSUBFP(w3, v13, one);
  v0 = REX_VMADDFP(v13, v0, v13);
  const V v12 = REX_VNMSUBFP(w3, v0, one);
  const V v10 = simde_mm_cmpeq_ps(v0, v0);
  v0 = REX_VMADDFP(v0, v12, v0);
  v0 = simde_mm_castsi128_ps(REX_VSEL(simde_mm_castps_si128(v10), simde_mm_castps_si128(v13), simde_mm_castps_si128(v0)));
  v0 = simde_mm_mul_ps(v11, v0);
  const u32 w[3] = {Wd<0>(v0), Wd<1>(v0), Wd<2>(v0)};
  PutWords(base, s, out, w, 3);
  return true;
}
}  // namespace n_826E1AA0

// sub_826E1B60 - D3DXVec3TransformNormal(out = r3, v = r4, m = r5): x * row0 + y * row1 + z * row2 (no translation), three words stored.
namespace n_826E1B60 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826E1B60) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 out = ctx.r3.u32, in = ctx.r4.u32, mp = ctx.r5.u32;
  if (!Straight(in, 12) || !Straight(mp, 64) || !Straight(out & ~3u, 12)) [[unlikely]] return false;
  u32 m[16];
  const u32 x = Ld32(base, in), y = Ld32(base, in + 4), z = Ld32(base, in + 8);
  if (AnyNan16(base, mp, m) || IsNan(x) || IsNan(y) || IsNan(z)) [[unlikely]] return false;
  ctx.fpscr.enableFlushMode();
  V r0 = Row(m, 0), r1 = Row(m, 1), r2 = Row(m, 2), vx = Vk(x), vy = Vk(y), vz = Vk(z);
  PGR4_D3D_FENCE(r0);
  PGR4_D3D_FENCE(r1);
  PGR4_D3D_FENCE(r2);
  PGR4_D3D_FENCE(vx);
  PGR4_D3D_FENCE(vy);
  PGR4_D3D_FENCE(vz);
  V v11 = simde_mm_mul_ps(vz, r2);
  V v12 = REX_VMADDFP(vy, r1, v11);
  V v0 = REX_VMADDFP(vx, r0, v12);
  const u32 w[3] = {Wd<0>(v0), Wd<1>(v0), Wd<2>(v0)};
  PutWords(base, s, out, w, 3);
  return true;
}
}  // namespace n_826E1B60

// sub_826E1CC8 - D3DXVec3Transform(out = r3, v = r4, m = r5): x * row0 + y * row1 + z * row2 + row3, four words stored.
// Declined: r3 not 4-aligned, NaN anywhere.
namespace n_826E1CC8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826E1CC8) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 out = ctx.r3.u32, in = ctx.r4.u32, mp = ctx.r5.u32;
  if ((out & 3u) || !Straight(in, 12) || !Straight(mp, 64) || !Straight(out, 16)) [[unlikely]] return false;
  u32 m[16];
  const u32 x = Ld32(base, in), y = Ld32(base, in + 4), z = Ld32(base, in + 8);
  if (AnyNan16(base, mp, m) || IsNan(x) || IsNan(y) || IsNan(z)) [[unlikely]] return false;
  ctx.fpscr.enableFlushMode();
  V r0 = Row(m, 0), r1 = Row(m, 1), r2 = Row(m, 2), r3 = Row(m, 3), vx = Vk(x), vy = Vk(y), vz = Vk(z);
  PGR4_D3D_FENCE(r0);
  PGR4_D3D_FENCE(r1);
  PGR4_D3D_FENCE(r2);
  PGR4_D3D_FENCE(r3);
  PGR4_D3D_FENCE(vx);
  PGR4_D3D_FENCE(vy);
  PGR4_D3D_FENCE(vz);
  V v11 = REX_VMADDFP(r2, vz, r3);
  V v12 = REX_VMADDFP(vy, r1, v11);
  V v0 = REX_VMADDFP(vx, r0, v12);
  const u32 w[4] = {Wd<0>(v0), Wd<1>(v0), Wd<2>(v0), Wd<3>(v0)};
  PutWords(base, s, out, w, 4);
  return true;
}
}  // namespace n_826E1CC8

// sub_826E3970 - D3DXPlaneFromPointNormal(out = r3, point = r4, normal = r5): (nx, ny, nz, -(point . normal)) (the dot over x, y, z).
// Declined: r3 not 4-aligned, NaN in either vector's x, y, z.
namespace n_826E3970 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826E3970) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 out = ctx.r3.u32, pt = ctx.r4.u32, nm = ctx.r5.u32;
  if ((out & 3u) || !Straight(pt, 12) || !Straight(nm, 12) || !Straight(out, 16)) [[unlikely]] return false;
  const u32 px = Ld32(base, pt), py = Ld32(base, pt + 4), pz = Ld32(base, pt + 8);
  const u32 nx = Ld32(base, nm), ny = Ld32(base, nm + 4), nz = Ld32(base, nm + 8);
  if (IsNan(px) || IsNan(py) || IsNan(pz) || IsNan(nx) || IsNan(ny) || IsNan(nz)) [[unlikely]] return false;
  ctx.fpscr.enableFlushMode();
  V vp = Vw(px, py, pz, 0), vn = Vw(nx, ny, nz, 0);
  PGR4_D3D_FENCE(vp);
  PGR4_D3D_FENCE(vn);
  const V dp = simde_mm_dp_ps(vp, vn, 0xEF);
  const u32 w[4] = {nx, ny, nz, Wd<0>(dp) ^ 0x80000000u};
  PutWords(base, s, out, w, 4);
  return true;
}
}  // namespace n_826E3970

// sub_826E2590 - D3DXMatrixScaling(out = r3, sx = f1, sy = f2, sz = f3): the diagonal (float(f1), float(f2), float(f3), 1.0), every other word
// +0.0, 16 words stored (17 callers). The converting stfs run with the flush mode switched OFF, which is the state it leaves.
// Declined: r3 not 4-aligned.
namespace n_826E2590 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826E2590) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 out = ctx.r3.u32;
  if ((out & 3u) || !Straight(out, 64)) [[unlikely]] return false;
  ctx.fpscr.disableFlushMode();
  double d1 = ctx.f1.f64, d2 = ctx.f2.f64, d3 = ctx.f3.f64;
  PGR4_D3D_FENCE(d1);
  PGR4_D3D_FENCE(d2);
  PGR4_D3D_FENCE(d3);
  float f1 = float(d1), f2 = float(d2), f3 = float(d3);
  PGR4_D3D_FENCE(f1);
  PGR4_D3D_FENCE(f2);
  PGR4_D3D_FENCE(f3);
  const u32 w[16] = {std::bit_cast<u32>(f1), 0, 0, 0, 0, std::bit_cast<u32>(f2), 0, 0, 0, 0, std::bit_cast<u32>(f3), 0, 0, 0, 0, 0x3F800000u};
  PutWords(base, s, out, w, 16);
  return true;
}
}  // namespace n_826E2590

// sub_826E26A8 - D3DXMatrixTranslation(out = r3, x = f1, y = f2, z = f3): the identity with the last row (float(f1), float(f2), float(f3), c), c the
// word at 0x82258A24 (1.0f; made a quiet NaN if it is a signalling one, as the original's stfs / reload does), 16 words stored
// (22 callers). The conversions are the mode-independent DoubleToSingleAnyMode; the flush mode is left as it was.
// Declined: r3 not 4-aligned.
namespace n_826E26A8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826E26A8) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 out = ctx.r3.u32;
  if ((out & 3u) || !Straight(out, 64)) [[unlikely]] return false;
  const u32 c = rex::ppc::QuietSingleBits(REX_RO_CFG_U32(0x82258A24, 0x3F800000u, Ld32(base, 0x82258A24u)));
  const u32 w[16] = {0x3F800000u, 0, 0, 0, 0, 0x3F800000u, 0, 0, 0, 0, 0x3F800000u, 0,
                     std::bit_cast<u32>(rex::ppc::DoubleToSingleAnyMode(ctx.f1.f64)),
                     std::bit_cast<u32>(rex::ppc::DoubleToSingleAnyMode(ctx.f2.f64)),
                     std::bit_cast<u32>(rex::ppc::DoubleToSingleAnyMode(ctx.f3.f64)), c};
  PutWords(base, s, out, w, 16);
  return true;
}
}  // namespace n_826E26A8

// sub_826E2140 - D3DXMatrixMultiplyTranspose(out = r3, a = r4, b = r5): out[4 j + i] = dot(row i of a, column j of b), i.e. transpose(a * b),
// each element the products' (p0 + p1) + (p2 + p3) as the tree's REX_DP_* macros compute them (7 callers); both matrices read as 64 bytes
// at any alignment; 16 words stored. Declined: r3 not 4-aligned, NaN in either matrix.
namespace n_826E2140 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826E2140) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 out = ctx.r3.u32, ap = ctx.r4.u32, bp = ctx.r5.u32;
  if ((out & 3u) || !Straight(ap, 64) || !Straight(bp, 64) || !Straight(out, 64)) [[unlikely]] return false;
  u32 a[16], b[16];
  if (AnyNan16(base, ap, a) | AnyNan16(base, bp, b)) [[unlikely]] return false;
  ctx.fpscr.enableFlushMode();
  V a0 = Row(a, 0), a1 = Row(a, 1), a2 = Row(a, 2), a3 = Row(a, 3);
  PGR4_D3D_FENCE(a0);
  PGR4_D3D_FENCE(a1);
  PGR4_D3D_FENCE(a2);
  PGR4_D3D_FENCE(a3);
  u32 w[16];
  for (int j = 0; j < 4; j++) {
    V c = Vw(b[j], b[4 + j], b[8 + j], b[12 + j]);
    PGR4_D3D_FENCE(c);
    const V r = REX_DP_QUAD2(REX_DP_PRODUCTS(a3, c, 0xFF), REX_DP_PRODUCTS(a2, c, 0xFF), REX_DP_PRODUCTS(a1, c, 0xFF), REX_DP_PRODUCTS(a0, c, 0xFF));
    w[4 * j] = Wd<0>(r); w[4 * j + 1] = Wd<1>(r); w[4 * j + 2] = Wd<2>(r); w[4 * j + 3] = Wd<3>(r);
  }
  PutWords(base, s, out, w, 16);
  return true;
}
}  // namespace n_826E2140
// ============================ D3DX half-float array converters (0x826E17F0 .. 0x826E1910) ============================
// Four loops over r count elements (count = the low 32 bits of the count register; the loop is a do-while after a zero test): the element
// at a (source) is read, converted, and stored at the destination, one element at a time and in that order (so overlapping arrays
// behave as in the original). The original goes through the red zone [r1 - 16, r1) for each element (dead); the natives decline a run
// whose span touches [r1 - 32, r1 + 16) or is not one stretch of host memory or has more than 1 << 20 elements.
namespace pgr4_sdk_d3d {
// The byte span an element loop touches: n elements of sz bytes from a with a signed stride (mod 2^32 as the original's 64-bit
// adds used through .u32). false: wraps, or not one stretch of memory, or overlaps [r1 - 32, r1 + 16).
[[gnu::always_inline]] inline bool LoopSpan(u32 a, u32 stride, u32 n, u32 sz, u32 r1, u32* lo = nullptr, u64* len = nullptr) {
  const int64_t last = int64_t(a) + int64_t(n - 1u) * int64_t(int32_t(stride));
  if (last < 0 || last > int64_t(0xFFFFFFFFll - sz)) return false;
  const u32 l = u32(last < int64_t(a) ? last : int64_t(a));
  const u64 h = uint64_t((last < int64_t(a) ? int64_t(a) : last)) + sz;
  if (!Straight(l, h - l)) return false;
  if (r1 >= 32u && Overlap(l, h - l, r1 - 32u, 48u)) return false;
  if (lo) *lo = l;
  if (len) *len = h - l;
  return true;
}
[[gnu::always_inline]] inline u32 HalfToFloatBits(u32 h) {
  return (h & 0x7C00u) == 0 ? ((h & 0x8000u) << 16) : (((h & 0x8000u) << 16) | (((h & 0x7C00u) + 0x1C000u) << 13) | ((h & 0x03FFu) << 13));
}
// The float (its bits after the original's lfs / stfs round trip, which makes a signalling NaN quiet) as a half.
[[gnu::always_inline]] inline u32 FloatBitsToHalf(u32 w) {
  const u32 q = rex::ppc::QuietSingleBits(w);
  const float a = std::bit_cast<float>(q & 0x7FFFFFFFu);
  const u32 e = (a != a || a > 65504.0f) ? 0xFFu : ((q & 0x7F800000u) >> 23);
  const u32 m = e != 0xFFu ? ((q & 0x7FE000u) >> 13) : 0u;
  u32 h = e != 0xFFu ? (e > 0x70u ? (((e - 0x70u) << 10) + m) : (0x71u - e > 31u ? 0u : ((0x400u + m) >> (0x71u - e)))) : 0x7FFFu;
  h = (h | ((q & 0x80000000u) >> 16)) & 0xFFFFu;
  return h;
}
}  // namespace pgr4_sdk_d3d

// sub_826E17F0 - half-float array to float array, strided: r3 = destination floats, r4 = destination stride (bytes), r5 = source halfs,
// r6 = source stride, r7 = count. Each: float = sign | (exponent + 112) << 23 | mantissa << 13, a zero exponent giving a signed zero
// (denormal halfs flush; 31 is an ordinary exponent here). The stored word has a signalling NaN made quiet (it cannot be one).
namespace n_826E17F0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826E17F0) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 n = ctx.r7.u32;
  if (n == 0) return true;
  u32 d = ctx.r3.u32, sp = ctx.r5.u32;
  const u32 ds = ctx.r4.u32, ss = ctx.r6.u32, r1 = ctx.r1.u32;
  if (n > (1u << 20) || !LoopSpan(d, ds, n, 4, r1) || !LoopSpan(sp, ss, n, 2, r1)) [[unlikely]] return false;
  for (u32 i = 0; i < n; i++, d += ds, sp += ss) {
    const u32 v = rex::ppc::QuietSingleBits(HalfToFloatBits(Ld16(base, sp)));
    if (!s.Note(d, 4)) [[unlikely]] return true;
    Sc32(base, d, v);
  }
  return true;
}
}  // namespace n_826E17F0

// sub_826E1910 - the same, contiguous: r3 = destination floats (stride 4), r4 = source halfs (stride 2), r5 = count.
namespace n_826E1910 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826E1910) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 n = ctx.r5.u32;
  if (n == 0) return true;
  u32 d = ctx.r3.u32, sp = ctx.r4.u32;
  const u32 r1 = ctx.r1.u32;
  if (n > (1u << 20) || !LoopSpan(d, 4, n, 4, r1) || !LoopSpan(sp, 2, n, 2, r1)) [[unlikely]] return false;
  for (u32 i = 0; i < n; i++, d += 4, sp += 2) {
    const u32 v = rex::ppc::QuietSingleBits(HalfToFloatBits(Ld16(base, sp)));
    if (!s.Note(d, 4)) [[unlikely]] return true;
    Sc32(base, d, v);
  }
  return true;
}
}  // namespace n_826E1910

// sub_826E1850 - float array to half-float array, strided: r3 = destination halfs, r4 = destination stride, r5 = source floats, r6 = source
// stride, r7 = count. Each: round-down conversion (NaN, or above 65504, gives 0x7FFF; the sign bit ORed on; exponents under 2^-14 shift
// the mantissa down, to zero under 2^-25; denormals are zero), the flush mode switched on at the first element.
namespace n_826E1850 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826E1850) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 n = ctx.r7.u32;
  if (n == 0) return true;
  u32 d = ctx.r3.u32, sp = ctx.r5.u32;
  const u32 ds = ctx.r4.u32, ss = ctx.r6.u32, r1 = ctx.r1.u32;
  if (n > (1u << 20) || !LoopSpan(d, ds, n, 2, r1) || !LoopSpan(sp, ss, n, 4, r1)) [[unlikely]] return false;
  ctx.fpscr.enableFlushMode();
  for (u32 i = 0; i < n; i++, d += ds, sp += ss) {
    const u32 h = FloatBitsToHalf(Ld32(base, sp));
    if (!s.Note(d, 2)) [[unlikely]] return true;
    St16(base, d, h);
    Card1(base, d);
  }
  return true;
}
}  // namespace n_826E1850

// sub_826E18B0 - the same, contiguous: r3 = destination halfs (stride 2), r4 = source floats (stride 4), r5 = count.
namespace n_826E18B0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826E18B0) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 n = ctx.r5.u32;
  if (n == 0) return true;
  u32 d = ctx.r3.u32, sp = ctx.r4.u32;
  const u32 r1 = ctx.r1.u32;
  if (n > (1u << 20) || !LoopSpan(d, 2, n, 2, r1) || !LoopSpan(sp, 4, n, 4, r1)) [[unlikely]] return false;
  ctx.fpscr.enableFlushMode();
  for (u32 i = 0; i < n; i++, d += 2, sp += 4) {
    const u32 h = FloatBitsToHalf(Ld32(base, sp));
    if (!s.Note(d, 2)) [[unlikely]] return true;
    St16(base, d, h);
    Card1(base, d);
  }
  return true;
}
}  // namespace n_826E18B0
// ============================ block fills and copies (0x826A4970, 0x826A4A70, the 128-byte chunk copiers 0x826B2310 .. 0x826B2E90) ============================
// Cache-line oriented routines: a `dcbzl` zeroes the 128-byte line that contains its address (the whole line, also before / after the
// bytes the routine goes on to write) and the vector stores ignore the low four bits of their address; the natives do exactly those
// writes, in the original's order, and decline what they cannot reproduce byte for byte.
namespace pgr4_sdk_d3d {
// A dcbzl: the line holding ea, zeroed, its page's store card marked (REX_DCBZ128 is the original's own macro).
template <class S>
[[gnu::always_inline]] inline bool Dcbz(u8* base, S& s, u32 ea) {
  ea &= ~127u;
  if (!s.Note(ea, 128)) [[unlikely]] return false;
  REX_DCBZ128(ea);
  ::banjo::hot::Card(base, ea, 128);
  return true;
}
}  // namespace pgr4_sdk_d3d

// sub_826A4970 - a block fill (a memset by 128-byte lines): dst = r3, the byte value = the low byte of r4, size = r5 (only the whole
// 128-byte blocks, r5 >> 7 of them, are written; fewer than one: nothing). Value 0: a dcbzl at dst + 128 i, i < blocks. Any other value: a
// dcbzl at dst (the line of the first byte, also what lies before dst in that line), then for each block i: a dcbzl at dst + 128 (i + 1)
// when that block follows, and eight 16-byte stores of the value at ((dst + 128 i + 16 k) & ~15) = (dst & ~15) + 128 i + 16 k.
// Declined: more than 65,536 blocks, a range that is not one stretch of memory (31 callers; the game's mixers clear their buffers with it).
namespace n_826A4970 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826A4970) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 dst = ctx.r3.u32, val = ctx.r4.u32 & 0xFFu, blocks = ctx.r5.u32 >> 7;
  if (blocks == 0) return true;
  if (blocks > (1u << 16) || !Straight(dst & ~127u, u64(blocks) * 128u + 256u)) [[unlikely]] return false;
  if (val == 0) {
    for (u32 i = 0; i < blocks; i++)
      if (!Dcbz(base, s, dst + 128u * i)) [[unlikely]] return true;
    return true;
  }
  if (!Dcbz(base, s, dst)) [[unlikely]] return true;
  const u32 b0 = dst & ~15u;
  for (u32 i = 0; i < blocks; i++) {
    if (i + 1 < blocks && !Dcbz(base, s, dst + 128u * (i + 1))) [[unlikely]] return true;
    if (!s.Note(b0 + 128u * i, 128)) [[unlikely]] return true;
    std::memset(::banjo::hot::Raw(base, b0 + 128u * i), int(val), 128);
    ::banjo::hot::Card(base, b0 + 128u * i, 128);
  }
  return true;
}
}  // namespace n_826A4970

// sub_826A4A70 - a block copy by 128-byte blocks (4 callers): dst = r3, src = r4, size = r5. n = r5 < 128: only the line of dst is zeroed
// (a dcbzl, when n > 0). Otherwise n >> 7 blocks are copied: before block i, when more than 256 bytes remain, the line of dst + 128 (i + 1)
// is zeroed; the block is eight 16-byte quadwords from (src & ~15) + 128 i + 16 k to (dst & ~15) + 128 i + 16 k.
// Declined: the source (16-byte rounded) range meeting the destination range (the 128-byte rounded one), more than 65,536 blocks, a range that
// is not one stretch of memory.
namespace n_826A4A70 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826A4A70) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 dst = ctx.r3.u32, src = ctx.r4.u32, n = ctx.r5.u32;
  if (n == 0) return true;
  if (n < 128) {
    if (!Straight(dst & ~127u, 128)) [[unlikely]] return false;
    Dcbz(base, s, dst);
    return true;
  }
  const u32 blocks = n >> 7;
  const u32 d0 = dst & ~127u, s0 = src & ~15u;
  if (blocks > (1u << 16) || !Straight(d0, u64(blocks) * 128u + 256u) || !Straight(s0, u64(blocks) * 128u + 16u)) [[unlikely]] return false;
  if (Overlap(d0, u64(blocks) * 128u + 256u, s0, u64(blocks) * 128u + 16u)) [[unlikely]] return false;
  if (!Dcbz(base, s, dst)) [[unlikely]] return true;
  const u32 b0 = dst & ~15u;
  for (u32 i = 0; i < blocks; i++) {
    if (n - 128u * i > 256u && !Dcbz(base, s, dst + 128u * i + 128u)) [[unlikely]] return true;
    if (!s.Note(b0 + 128u * i, 128)) [[unlikely]] return true;
    std::memcpy(::banjo::hot::Raw(base, b0 + 128u * i), ::banjo::hot::Raw(base, s0 + 128u * i), 128);
    ::banjo::hot::Card(base, b0 + 128u * i, 128);
  }
  return true;
}
}  // namespace n_826A4A70

namespace pgr4_sdk_d3d {
// The chunk copiers' common part: a plain copy of n bytes (n a multiple of 128) to a 16-byte aligned (ZL: 128-byte aligned, the
// variants that dcbzl the destination ahead of their stores, every zeroed line being overwritten before the end) destination from
// src (SRC16: the aligned-down quadwords, as lvx reads them; otherwise the bytes at src), no overlap.
template <bool ZL, bool SRC16, class S>
[[gnu::always_inline]] inline bool ChunkCopy(PPCContext& ctx, u8* base, S& s) {
  using namespace pgr4_sdk_d3d;
  const u32 dst = ctx.r3.u32, src = ctx.r4.u32, n = ctx.r5.u32;
  if (n == 0 || (n & 127u) || n > (1u << 24) || (dst & (ZL ? 127u : 15u))) [[unlikely]] return false;
  const u32 s0 = SRC16 ? (src & ~15u) : src;
  if (!Straight(dst, n) || !Straight(s0, u64(n) + 16u) || Overlap(dst, n, s0, u64(n) + 16u)) [[unlikely]] return false;
  if (!s.Note(dst, n)) [[unlikely]] return true;
  std::memcpy(::banjo::hot::Raw(base, dst), ::banjo::hot::Raw(base, s0), n);
  ::banjo::hot::Card(base, dst, n);
  return true;
}
}  // namespace pgr4_sdk_d3d

// sub_826B2310 / 826B2634 / 826B2B00 / 826B2E90 - the 128-byte chunk copiers behind 826A4EA0 / 826A4F50 (dst r3, src r4, n r5, n a multiple of
// 128; they are called with a 128-byte aligned destination): 2310 reads aligned quadwords (lvx, so from src & ~15), 2634 any source (lvx + vperm: the bytes
// at src), 2B00 and 2E90 the same two with a dcbzl of the destination lines ahead of the stores (every line is written afterwards, as dst is
// 128-aligned). All store with stvlx (a full quadword for an aligned destination) and issue dcbt / dcbf (no effect on the bytes).
// Declined: n = 0 or not a multiple of 128 (the original copies one block and runs on round the 32-bit count), a destination not 16-aligned (128 for the zeroing ones), overlap.
namespace n_826B2310 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826B2310) [[unlikely]] return false;
  return pgr4_sdk_d3d::ChunkCopy<false, true>(ctx, base, s);
}
}  // namespace n_826B2310
namespace n_826B2634 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826B2634) [[unlikely]] return false;
  return pgr4_sdk_d3d::ChunkCopy<false, false>(ctx, base, s);
}
}  // namespace n_826B2634
namespace n_826B2B00 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826B2B00) [[unlikely]] return false;
  return pgr4_sdk_d3d::ChunkCopy<true, true>(ctx, base, s);
}
}  // namespace n_826B2B00
namespace n_826B2E90 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826B2E90) [[unlikely]] return false;
  return pgr4_sdk_d3d::ChunkCopy<true, false>(ctx, base, s);
}
}  // namespace n_826B2E90
// ============================ small leaves of the system layer and the image helpers ============================

// sub_826A4430 - the kernel status code to system error code mapping (7 callers; r3 in, r3 out; the status is the low 32 bits of r3):
// 0xC000009D -> 1167, 0x80000011 -> 170, 0xC0000008 -> 6, 0xC000000D -> 87, 0xC0000010 -> 22, 0xC000009A -> 14, 0xC00000A3 -> 21,
// 0xC0000141 -> 1413, 0xC00001D3 -> 22, 0xC0000163 .. : the remaining pair of the second chain (d = status - 0xC00000A3; d - 0x40000000 +
// 163 = 0 -> 0, = 259 -> 997); every other status leaves r3 exactly as it was (its upper half too).
namespace n_826A4430 {
template <class S>
[[gnu::always_inline]] inline bool Native([[maybe_unused]] PPCContext& __restrict ctx, [[maybe_unused]] u8* base, [[maybe_unused]] S& s) {
  if (!PGR4_D3D_ON_826A4430) [[unlikely]] return false;
  const uint32_t v = ctx.r3.u32;
  int64_t out = -1;
  if (int32_t(v) > int32_t(0xC000009Du)) {
    const uint32_t d = v - 0xC00000A3u;
    if (d == 0) out = 21;
    else if (d == 158) out = 1413;
    else if (d == 560) out = 22;
    else {
      const uint32_t e = d - 0x40000000u + 163u;
      if (e == 0) out = 0;
      else if (e == 259) out = 997;
    }
  } else if (v == 0xC000009Du) {
    out = 1167;
  } else if (v == 0x80000011u) {
    out = 170;
  } else {
    const uint32_t d = v - 0xC0000008u;
    if (d == 0) out = 6;
    else if (d == 5) out = 87;
    else if (d == 8) out = 22;
    else if (d == 146) out = 14;
  }
  if (out >= 0) ctx.r3.s64 = out;
  return true;
}
}  // namespace n_826A4430

// sub_826DFD48 - flush a range of the data cache by 128-byte lines (r3 = start, r4 = size; 16 callers): a range inside [0x7F100000, 0x7FFFFFFF]
// returns at once; any other runs the dcbf loops (no effect on the host: nothing is written) and ends with a sync.
namespace n_826DFD48 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, [[maybe_unused]] u8* base, [[maybe_unused]] S& s) {
  if (!PGR4_D3D_ON_826DFD48) [[unlikely]] return false;
  if (uint32_t(ctx.r3.u32 - 0x7F100000u) > 0x07EFFFFFu) REX_GUEST_SYNC();
  return true;
}
}  // namespace n_826DFD48

// sub_826EF1D8 - colour-key clear (64 callers): r3 = the image object (the key as four floats at +36, +40, +44, +48; the pixel count at +104), r4 = the
// pixel array (four floats a pixel, 16 bytes); each pixel whose four floats all compare equal to the key (floats compare as values:
// -0 = +0, a NaN is never equal) is stored as four zeros (the float at 0x82258A0C, +0.0). The scalar mode: flush OFF once the loop
// starts (not at all when the count is zero). Declined: more than 2^24 pixels, a range that wraps or is not one stretch, the pixels over the key
// or the count word.
namespace n_826EF1D8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826EF1D8) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 obj = ctx.r3.u32, buf = ctx.r4.u32;
  const u32 cnt = Ld32(base, obj + 104);
  const u32 bytes = cnt << 4;
  if (u32(bytes + buf) <= buf) return true;   // the original's `r4 < r4 + 16 * count` test, in 32 bits: nothing to do
  if (cnt >= (1u << 24) || !Straight(buf, u64(bytes)) || !Straight(obj, 112) || Overlap(buf, bytes, obj + 36, 16) || Overlap(buf, bytes, obj + 104, 4)) [[unlikely]] return false;
  ctx.fpscr.disableFlushMode();
  const u32 zero = std::bit_cast<u32>(float(std::bit_cast<float>(u32(REX_RO_U32(0x82258A0C, 0x00000000)))));
  u32 key[4];
  for (int i = 0; i < 4; i++) key[i] = Ld32(base, obj + 36 + 4 * i);
  auto eq = [](u32 a, u32 b) { return !IsNan(a) && !IsNan(b) && (a == b || (((a | b) & 0x7FFFFFFFu) == 0)); };
  for (u32 i = 0; i < cnt; i++) {
    const u32 p = buf + 16 * i;
    if (eq(Ld32(base, p), key[0]) && eq(Ld32(base, p + 4), key[1]) && eq(Ld32(base, p + 8), key[2]) && eq(Ld32(base, p + 12), key[3])) {
      if (!s.Note(p, 16)) [[unlikely]] return true;
      for (int k = 3; k >= 0; k--) Sc32(base, p + 4 * k, zero);
    }
  }
  return true;
}
}  // namespace n_826EF1D8

namespace pgr4_sdk_d3d {
// The thread's last-error store: the word at 336(r13) zero -> *(*(r13 + 256) + 352) = r3 (the original stores with its card).
template <class S>
[[gnu::always_inline]] inline bool SetLastError(PPCContext& ctx, u8* base, S& s) {
  const u32 r13 = ctx.r13.u32;
  if (!Straight(r13 + 256u, 4) || !Straight(r13 + 336u, 4) || r13 > 0xFFFFFE00u) [[unlikely]] return false;
  if (Ld32(base, r13 + 336u) != 0) return true;
  const u32 t = Ld32(base, r13 + 256u) + 352u;
  if (!Straight(t, 4)) [[unlikely]] return false;
  if (!s.Note(t, 4)) [[unlikely]] return true;
  Sc32(base, t, ctx.r3.u32);
  return true;
}
}  // namespace pgr4_sdk_d3d

// sub_826B33B0 - the thread's last-error store (a thread record pointer at 256(r13); the store is skipped when 336(r13) is not zero); 66 callers
// through the thunk 826B2048 below. Registers: r3 as it came.
namespace n_826B33B0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826B33B0) [[unlikely]] return false;
  return pgr4_sdk_d3d::SetLastError(ctx, base, s);
}
}  // namespace n_826B33B0
// sub_826B2048 - the same work (the original inlines 826B33B0 behind a one-instruction thunk).
namespace n_826B2048 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826B2048) [[unlikely]] return false;
  return pgr4_sdk_d3d::SetLastError(ctx, base, s);
}
}  // namespace n_826B2048

// sub_826BECD8 - a bit writer, 16 bits at a time, low byte first (14 callers; r3 = the writer object, r4 = the bit count to take off the free count,
// r5 = the value): the free-bit count (a signed byte at +24) becomes (count - r4) in 8 bits, the value is shifted left by that byte (not at all when its bit
// 5 is set: nothing is ORed) and ORed into the accumulator word at +20 (stored back). While the new count is not above 16 it writes the two top bytes of
// the accumulator, byte +21 then byte +20, to the output pointer at +2136 and +2136 + 1 (the pointer is first set back to the buffer start at +2132, and the
// flag byte +25 set to 1, when it has reached the limit at +2140), leaves the pointer two bytes on, adds 16 to the count byte and shifts the accumulator
// 16 left, and repeats. Declined: an output byte that lands inside the object's own 2144 bytes, a run of more than 12 passes.
namespace n_826BECD8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (!PGR4_D3D_ON_826BECD8) [[unlikely]] return false;
  using namespace pgr4_sdk_d3d;
  const u32 o = ctx.r3.u32;
  if (o > 0xFFFFF000u || !Straight(o, 2144)) [[unlikely]] return false;
  const u32 diffb = (u32(int32_t(int8_t(Ld8(base, o + 24)))) - ctx.r4.u32) & 0xFFu;
  int c = int8_t(diffb);
  u32 acc = Ld32(base, o + 20) | ((diffb & 0x20u) ? 0u : (ctx.r5.u32 << (diffb & 0x3Fu)));
  struct W { u32 a, len, v; } w[8 + 12 * 6];
  int nw = 0;
  w[nw++] = {o + 24, 1, u32(u8(c))};
  w[nw++] = {o + 20, 4, acc};
  if (c <= 16) {
    u32 cur = Ld32(base, o + 2136);
    const u32 lim = Ld32(base, o + 2140), buf = Ld32(base, o + 2132);
    int passes = 0;
    do {
      if (++passes > 12) [[unlikely]] return false;
      if (!(cur < lim)) {
        cur = buf;
        w[nw++] = {o + 2136, 4, cur};
        w[nw++] = {o + 25, 1, 1u};
      }
      if (cur > 0xFFFFFFF0u || !Straight(cur, 2) || Overlap(cur, 2, o, 2144)) [[unlikely]] return false;
      w[nw++] = {cur, 1, (acc >> 16) & 0xFFu};
      cur += 1;
      w[nw++] = {o + 2136, 4, cur};
      w[nw++] = {cur, 1, (acc >> 24) & 0xFFu};
      c = int8_t(u8(c + 16));
      cur += 1;
      acc <<= 16;
      w[nw++] = {o + 24, 1, u32(u8(c))};
      w[nw++] = {o + 2136, 4, cur};
      w[nw++] = {o + 20, 4, acc};
    } while (c <= 16);
  }
  for (int i = 0; i < nw; i++) {
    if (!s.Note(w[i].a, w[i].len)) [[unlikely]] return true;
    if (w[i].len == 4) St32(base, w[i].a, w[i].v); else St8(base, w[i].a, w[i].v);
    Card1(base, w[i].a);
  }
  return true;
}
}  // namespace n_826BECD8

}  // namespace banjo::hand
