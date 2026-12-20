// Project Gotham Racing 3 (XDK 2.0.2099, title 4D5307D1) - hand-written natives of the statically linked Direct3D-side library code
// (0x823C1000..0x8240F000: the system helper layer, the Direct3D runtime's unhooked parts, D3DX maths, XGraphics / resource-header
// routines). See notes.md and library_map.md.
//
// Form: banjo_hand_natives.h's (namespace banjo::hand::n_<ADDR>, template <class S> bool Native(PPCContext&, uint8_t*, S&); the ones
// that make guest calls are template <class C, class S> and call C::sub_X(ctx, base, s) then `if (s.Stopped()) return true;`).
// false = declined: nothing written, nothing changed (the recompiled function runs). s.Note(addr, len) comes before every guest store.
// Every native was written from the generated code of THIS game's function; notes.md has the evidence.
// Kill switches: -DPGR3_SDK_D3D_OFF (all) or -DPGR3_SDK_D3D_OFF_<ADDRESS> (one); all default to on.
// Include after banjo_hot_common.h (needs only Raw / Card / PhysOff from it) inside the tree's native file scope.
#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include <rex/ppc/context.h>
#include <rex/ppc/diet_ops.h>
#include <simde/x86/sse2.h>

#include "cpu/banjo_hot_common.h"

#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823C7E70)
#define PGR3_D3D_ON_823C7E70 0
#else
#define PGR3_D3D_ON_823C7E70 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823C7F30)
#define PGR3_D3D_ON_823C7F30 0
#else
#define PGR3_D3D_ON_823C7F30 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E1870)
#define PGR3_D3D_ON_823E1870 0
#else
#define PGR3_D3D_ON_823E1870 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E1920)
#define PGR3_D3D_ON_823E1920 0
#else
#define PGR3_D3D_ON_823E1920 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E1FB0)
#define PGR3_D3D_ON_823E1FB0 0
#else
#define PGR3_D3D_ON_823E1FB0 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E2048)
#define PGR3_D3D_ON_823E2048 0
#else
#define PGR3_D3D_ON_823E2048 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E20E8)
#define PGR3_D3D_ON_823E20E8 0
#else
#define PGR3_D3D_ON_823E20E8 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E22C8)
#define PGR3_D3D_ON_823E22C8 0
#else
#define PGR3_D3D_ON_823E22C8 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E2418)
#define PGR3_D3D_ON_823E2418 0
#else
#define PGR3_D3D_ON_823E2418 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E27B8)
#define PGR3_D3D_ON_823E27B8 0
#else
#define PGR3_D3D_ON_823E27B8 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E2910)
#define PGR3_D3D_ON_823E2910 0
#else
#define PGR3_D3D_ON_823E2910 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E38A0)
#define PGR3_D3D_ON_823E38A0 0
#else
#define PGR3_D3D_ON_823E38A0 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E3A00)
#define PGR3_D3D_ON_823E3A00 0
#else
#define PGR3_D3D_ON_823E3A00 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E3AB8)
#define PGR3_D3D_ON_823E3AB8 0
#else
#define PGR3_D3D_ON_823E3AB8 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E3B30)
#define PGR3_D3D_ON_823E3B30 0
#else
#define PGR3_D3D_ON_823E3B30 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E3C10)
#define PGR3_D3D_ON_823E3C10 0
#else
#define PGR3_D3D_ON_823E3C10 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E69A0)
#define PGR3_D3D_ON_823E69A0 0
#else
#define PGR3_D3D_ON_823E69A0 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E6A38)
#define PGR3_D3D_ON_823E6A38 0
#else
#define PGR3_D3D_ON_823E6A38 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E8AA8)
#define PGR3_D3D_ON_823E8AA8 0
#else
#define PGR3_D3D_ON_823E8AA8 1
#endif
#if defined(PGR3_SDK_D3D_OFF) || defined(PGR3_SDK_D3D_OFF_823E9A68)
#define PGR3_D3D_ON_823E9A68 0
#else
#define PGR3_D3D_ON_823E9A68 1
#endif

namespace banjo::hand {
namespace pgr3d {

// [a, a + n) is one stretch of host memory (no 4 GB wrap, does not cross the physical-view boundary). n >= 1.
[[gnu::always_inline]] inline bool Straight(uint32_t a, uint32_t n) {
  if (uint64_t(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(a + n - 1u);
}
// Do [a, a + an) and [b, b + bn) share a byte (32-bit address space, no wrap: the caller has checked Straight)?
[[gnu::always_inline]] inline bool Overlap(uint32_t a, uint32_t an, uint32_t b, uint32_t bn) {
  return uint64_t(a) < uint64_t(b) + bn && uint64_t(b) < uint64_t(a) + an;
}
[[gnu::always_inline]] inline uint32_t Ld32(uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline uint32_t Ld16(uint8_t* base, uint32_t a) {
  uint16_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 2);
  return __builtin_bswap16(v);
}
[[gnu::always_inline]] inline uint32_t Ld8(uint8_t* base, uint32_t a) { return *::banjo::hot::Raw(base, a); }
// The stores. St*: no store card (the stack); Sc*: with the card (the originals' REX_STORE_*_C). The caller has called s.Note.
[[gnu::always_inline]] inline void St32(uint8_t* base, uint32_t a, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 4);
}
[[gnu::always_inline]] inline void Sc32(uint8_t* base, uint32_t a, uint32_t v) {
  St32(base, a, v);
  ::banjo::hot::Card(base, a, 4);
}
[[gnu::always_inline]] inline void St16(uint8_t* base, uint32_t a, uint32_t v) {
  const uint16_t w = __builtin_bswap16(uint16_t(v));
  std::memcpy(::banjo::hot::Raw(base, a), &w, 2);
}
[[gnu::always_inline]] inline void Sc16(uint8_t* base, uint32_t a, uint32_t v) {
  St16(base, a, v);
  ::banjo::hot::Card(base, a, 2);
}
[[gnu::always_inline]] inline void St8(uint8_t* base, uint32_t a, uint32_t v) { *::banjo::hot::Raw(base, a) = uint8_t(v); }
[[gnu::always_inline]] inline void Sc8(uint8_t* base, uint32_t a, uint32_t v) {
  St8(base, a, v);
  ::banjo::hot::Card(base, a, 1);
}

// ---- vector helpers: a PPC vector register in the host's lane order (PPC word i = host lane 3 - i, as the generated code's
// REX_BSWAP128 loads put it). Word order below is PPC order: w0 is the first word in memory.
using V = simde__m128;
[[gnu::always_inline]] inline V Vw(uint32_t w0, uint32_t w1, uint32_t w2, uint32_t w3) {
  return simde_mm_castsi128_ps(simde_mm_set_epi32(int(w0), int(w1), int(w2), int(w3)));
}
[[gnu::always_inline]] inline V Vf(uint32_t w) { return simde_mm_castsi128_ps(simde_mm_set1_epi32(int(w))); }
template <int I>
[[gnu::always_inline]] inline V Splat(V v) {  // vspltw
  return simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(v), (3 - I) * 0x55));
}
template <int I>
[[gnu::always_inline]] inline uint32_t Wd(V v) {  // PPC word I
  return uint32_t(simde_mm_cvtsi128_si32(simde_mm_shuffle_epi32(simde_mm_castps_si128(v), (3 - I) * 0x55)));
}
// 16 bytes at addr as a vector (what lvx + lvsl + vperm give; any byte alignment).
[[gnu::always_inline]] inline V LdV(uint8_t* base, uint32_t a) {
  return Vw(Ld32(base, a), Ld32(base, a + 4), Ld32(base, a + 8), Ld32(base, a + 12));
}
[[gnu::always_inline]] inline V Zero() { return simde_mm_setzero_ps(); }
// A NaN among float words: declined by the FP natives (which payload a two-NaN operation returns depends on the host instruction's
// operand order, which the compiler may commute: the native and the original need not agree).
[[gnu::always_inline]] inline bool IsNan(uint32_t w) { return (w & 0x7FFFFFFFu) > 0x7F800000u; }
// The aligned 16-byte blocks that unaligned loads of [a, a + last] touch (lvx at a, a + 16, ... a + last): [lo, lo + n). false: wraps
// the 4-GB space or is not one host stretch.
[[gnu::always_inline]] inline bool BlockRange(uint32_t a, uint32_t last, uint32_t& lo, uint32_t& n) {
  if (uint64_t(a) + last > 0xFFFFFFFFull) return false;
  lo = a & ~15u;
  n = ((a + last) | 15u) - lo + 1u;
  return Straight(lo, n);
}
// Stack words of the D3DX-style leaves: the caller's frame slot 20(r1) and the red zone [sp - 16, sp) (a vector spilled and
// reloaded through it): all of [sp - 16, sp + 24) is declined to alias anything else.
struct Stk {
  uint32_t sp, slot, rz;
  bool Ok() const { return !(sp & 15u) && sp >= 16u && sp <= 0xFFFFFFE0u && Straight(rz, 40); }
  bool Clear(uint32_t a, uint32_t n) const { return !Overlap(rz, 40, a, n); }
};
[[gnu::always_inline]] inline Stk MakeStk(uint32_t sp) { return Stk{sp, sp + 20u, sp - 16u}; }


}  // namespace pgr3d

// ============================== D3DX-style vector / matrix leaves (0x823E1xxx - 0x823E3Cxx) ==============================
// The shared shape of these functions (the Xbox 360 D3DX math, hand-scheduled VMX128): r3 = result pointer, saved at 20(r1) and
// returned in r3; inputs are loaded by lvx + lvsl + vperm (so any byte alignment: the bytes at the address), results stored by
// stvewx through lvsr / vperm (word i at r3 + 4 i for a 4-aligned r3). Every input is loaded before the first result store.
// Scratch not reproduced: v0-v13 and r4-r11 (and r27-r31 as locals of the generated code: unchanged here, as there).
// Red zone: the normalisers spill a vector at -16(r1) (an epsilon in four words, then the reciprocal-root vector).

// --- common: the vector result and its stack words
namespace pgr3d {
template <class S>
[[gnu::always_inline]] inline bool StoreFrame(uint8_t* base, S& s, const Stk& k, uint32_t out) {
  if (!s.Note(k.slot, 4)) return false;
  St32(base, k.slot, out);
  return true;
}
}  // namespace pgr3d

// sub_823E22C8 - D3DXMatrixTranspose(out = r3, in = r4): out[4 i + j] = in[4 j + i] over 16 big-endian floats; the input is read as
// 64 bytes at r4 (any byte alignment), the output stored by 16 stvewx through the pointer saved at 20(r1), which is returned in r3.
// Declined: an output that is not 4-aligned, the stack word 20(r1) inside the input blocks or the output, ranges that wrap.
namespace n_823E22C8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823E22C8) [[unlikely]] return false;
  const uint32_t out = ctx.r3.u32, in = ctx.r4.u32, sp = ctx.r1.u32, slot = sp + 20u;
  if (out & 3u) [[unlikely]] return false;
  uint32_t lo, n;
  if (!pgr3d::BlockRange(in, 63, lo, n) || !pgr3d::Straight(out, 64) || !pgr3d::Straight(slot, 4)) [[unlikely]] return false;
  if (pgr3d::Overlap(slot, 4, lo, n) || pgr3d::Overlap(slot, 4, out, 64)) [[unlikely]] return false;
  uint32_t w[16];
  for (int i = 0; i < 16; i++) w[i] = pgr3d::Ld32(base, in + 4u * i);
  if (!s.Note(slot, 4)) [[unlikely]] return true;
  pgr3d::St32(base, slot, out);
  if (!s.Note(out, 64)) [[unlikely]] return true;
  for (int i = 0; i < 4; i++)
    for (int j = 0; j < 4; j++) pgr3d::Sc32(base, out + 16u * i + 4u * j, w[4 * j + i]);
  ctx.r3.u64 = out;
  return true;
}
}  // namespace n_823E22C8

namespace pgr3d {
// The normalisers' shared core. v11 = the vector, mask = 0xEF (three components) or 0xFF (four): length squared by the dot product; if
// FLT_MIN (the word at 0x820010B4, 0x00800000) is >= it in every lane the result is zero, else v11 * (reciprocal-root estimate refined by
// one Newton step, the original's operation order). Writes the red zone as the original does (four stfs of the epsilon, then the
// vector when the root path ran) and returns the result vector (zero, or v11 times the refined root).
template <int MASK, class S>
[[gnu::always_inline]] inline bool NormScale(PPCContext& ctx, uint8_t* base, S& s, const Stk& k, V v11, V& res, bool& stopped) {
  ctx.fpscr.enableFlushMode();
  V v12 = simde_mm_dp_ps(v11, v11, MASK);
  const V v10 = Vf(0x00800000u);
  uint32_t rz[4] = {0x00800000u, 0x00800000u, 0x00800000u, 0x00800000u};
  if (simde_mm_movemask_ps(simde_mm_cmpge_ps(v10, v12)) == 0xF) {
    res = Zero();
  } else {
    V v13 = simde_mm_castsi128_ps(simde_mm_set1_epi32(1));
    V v0 = REX_VRSQRTEFP(v12);
    v13 = REX_VCFSX_N(simde_mm_castps_si128(v13), 1);
    const V t10 = simde_mm_mul_ps(v0, v0);
    const V t12 = simde_mm_mul_ps(v12, v13);
    v13 = REX_VNMSUBFP(t12, t10, v13);
    v0 = REX_VMADDFP(v0, v13, v0);
    rz[0] = Wd<0>(v0); rz[1] = Wd<1>(v0); rz[2] = Wd<2>(v0); rz[3] = Wd<3>(v0);
    res = simde_mm_mul_ps(v11, v0);
  }
  if (!s.Note(k.rz, 16)) { stopped = true; return false; }
  for (int i = 0; i < 4; i++) St32(base, k.rz + 4u * i, rz[i]);
  return true;
}
}  // namespace pgr3d

// sub_823E1870 - D3DXVec3Normalize(out = r3, in = r4): three floats at r4; length squared by vmsum3fp; zero if <= FLT_MIN, else x / sqrt
// by the estimate + one Newton step. Stores x', y', z' at r3, r3 + 4, r3 + 8 (a 12-byte result), returns r3.
// Declined: r1 not 16-aligned, r3 not 4-aligned, anything overlapping the frame words (20(r1), the red zone) or the input blocks.
namespace n_823E1870 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823E1870) [[unlikely]] return false;
  const uint32_t out = ctx.r3.u32, in = ctx.r4.u32;
  const pgr3d::Stk k = pgr3d::MakeStk(ctx.r1.u32);
  uint32_t lo, n;
  if ((out & 3u) || !k.Ok() || !pgr3d::BlockRange(in, 11, lo, n) || !pgr3d::Straight(out, 12)) [[unlikely]] return false;
  if (!k.Clear(lo, n) || !k.Clear(out, 12)) [[unlikely]] return false;
  const uint32_t x = pgr3d::Ld32(base, in), y = pgr3d::Ld32(base, in + 4), z = pgr3d::Ld32(base, in + 8);
  if (pgr3d::IsNan(x) || pgr3d::IsNan(y) || pgr3d::IsNan(z)) [[unlikely]] return false;
  const pgr3d::V v11 = pgr3d::Vw(x, y, z, 0);
  pgr3d::V r;
  bool stopped = false;
  if (!pgr3d::NormScale<0xEF>(ctx, base, s, k, v11, r, stopped)) return stopped;
  if (!pgr3d::StoreFrame(base, s, k, out)) [[unlikely]] return true;
  if (!s.Note(out, 12)) [[unlikely]] return true;
  pgr3d::Sc32(base, out, pgr3d::Wd<0>(r));
  pgr3d::Sc32(base, out + 4, pgr3d::Wd<1>(r));
  pgr3d::Sc32(base, out + 8, pgr3d::Wd<2>(r));
  return true;
}
}  // namespace n_823E1870

// sub_823E38A0 - D3DXVec4Normalize(out = r3, in = r4): as 823E1870 with four components (vmsum4fp, mask 0xFF), four words stored.
namespace n_823E38A0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823E38A0) [[unlikely]] return false;
  const uint32_t out = ctx.r3.u32, in = ctx.r4.u32;
  const pgr3d::Stk k = pgr3d::MakeStk(ctx.r1.u32);
  uint32_t lo, n;
  if ((out & 3u) || !k.Ok() || !pgr3d::BlockRange(in, 15, lo, n) || !pgr3d::Straight(out, 16)) [[unlikely]] return false;
  if (!k.Clear(lo, n) || !k.Clear(out, 16)) [[unlikely]] return false;
  const pgr3d::V v11 = pgr3d::LdV(base, in);
  if (pgr3d::IsNan(pgr3d::Wd<0>(v11)) || pgr3d::IsNan(pgr3d::Wd<1>(v11)) || pgr3d::IsNan(pgr3d::Wd<2>(v11)) || pgr3d::IsNan(pgr3d::Wd<3>(v11)))
    [[unlikely]] return false;
  pgr3d::V r;
  bool stopped = false;
  if (!pgr3d::NormScale<0xFF>(ctx, base, s, k, v11, r, stopped)) return stopped;
  if (!pgr3d::StoreFrame(base, s, k, out)) [[unlikely]] return true;
  if (!s.Note(out, 16)) [[unlikely]] return true;
  pgr3d::Sc32(base, out, pgr3d::Wd<0>(r));
  pgr3d::Sc32(base, out + 4, pgr3d::Wd<1>(r));
  pgr3d::Sc32(base, out + 8, pgr3d::Wd<2>(r));
  pgr3d::Sc32(base, out + 12, pgr3d::Wd<3>(r));
  return true;
}
}  // namespace n_823E38A0

// sub_823E3A00 - the four-component twin of 823E1870: the length is the three-component dot (vmsum3fp, mask 0xEF) of the four loaded
// words, all four are scaled and stored (the w word is scaled too), zero if the length squared <= FLT_MIN.
namespace n_823E3A00 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823E3A00) [[unlikely]] return false;
  const uint32_t out = ctx.r3.u32, in = ctx.r4.u32;
  const pgr3d::Stk k = pgr3d::MakeStk(ctx.r1.u32);
  uint32_t lo, n;
  if ((out & 3u) || !k.Ok() || !pgr3d::BlockRange(in, 15, lo, n) || !pgr3d::Straight(out, 16)) [[unlikely]] return false;
  if (!k.Clear(lo, n) || !k.Clear(out, 16)) [[unlikely]] return false;
  const pgr3d::V v11 = pgr3d::LdV(base, in);
  if (pgr3d::IsNan(pgr3d::Wd<0>(v11)) || pgr3d::IsNan(pgr3d::Wd<1>(v11)) || pgr3d::IsNan(pgr3d::Wd<2>(v11)) || pgr3d::IsNan(pgr3d::Wd<3>(v11)))
    [[unlikely]] return false;
  pgr3d::V r;
  bool stopped = false;
  if (!pgr3d::NormScale<0xEF>(ctx, base, s, k, v11, r, stopped)) return stopped;
  if (!pgr3d::StoreFrame(base, s, k, out)) [[unlikely]] return true;
  if (!s.Note(out, 16)) [[unlikely]] return true;
  pgr3d::Sc32(base, out, pgr3d::Wd<0>(r));
  pgr3d::Sc32(base, out + 4, pgr3d::Wd<1>(r));
  pgr3d::Sc32(base, out + 8, pgr3d::Wd<2>(r));
  pgr3d::Sc32(base, out + 12, pgr3d::Wd<3>(r));
  return true;
}
}  // namespace n_823E3A00

namespace pgr3d {
// Checks shared by the transform / multiply leaves: out (r3, 4-aligned, `outBytes`), the input blocks, the frame words.
[[gnu::always_inline]] inline bool Prep(const Stk& k, uint32_t out, uint32_t outBytes, uint32_t in1, uint32_t last1, uint32_t in2, uint32_t last2) {
  uint32_t lo, n;
  if ((out & 3u) || !k.Ok() || !Straight(out, outBytes)) return false;
  if (!k.Clear(out, outBytes)) return false;
  if (!BlockRange(in1, last1, lo, n) || !k.Clear(lo, n)) return false;
  if (last2 && (!BlockRange(in2, last2, lo, n) || !k.Clear(lo, n))) return false;
  return true;
}
[[gnu::always_inline]] inline bool Prep1(const Stk& k, uint32_t out, uint32_t outBytes, uint32_t in1, uint32_t last1) {
  return Prep(k, out, outBytes, in1, last1, 0, 0);
}
// All the 16 words of a matrix at a, in PPC order (row i = words 4 i .. 4 i + 3).
[[gnu::always_inline]] inline void LdM(uint8_t* base, uint32_t a, uint32_t w[16]) {
  for (int i = 0; i < 16; i++) w[i] = Ld32(base, a + 4u * i);
}
[[gnu::always_inline]] inline V RowV(const uint32_t w[16], int i) { return Vw(w[4 * i], w[4 * i + 1], w[4 * i + 2], w[4 * i + 3]); }
[[gnu::always_inline]] inline V ColV(const uint32_t w[16], int j) { return Vw(w[j], w[4 + j], w[8 + j], w[12 + j]); }
[[gnu::always_inline]] inline bool AnyNan(const uint32_t* w, int n) {
  for (int i = 0; i < n; i++)
    if (IsNan(w[i])) return true;
  return false;
}
}  // namespace pgr3d

// sub_823E20E8 - D3DXMatrixMultiply(out = r3, a = r4, b = r5): out[i][j] = vmsum4fp(row i of a, column j of b); both matrices read as 64
// bytes at any alignment, 16 words stored at r3 (4-aligned), r3 returned. 61 callers. The dot is simde_mm_dp_ps(row, column, 0xFF), as
// the original's vmsum4fp128 (flush mode switched on). NaN words in either matrix are declined.
namespace n_823E20E8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823E20E8) [[unlikely]] return false;
  const uint32_t out = ctx.r3.u32, ma = ctx.r4.u32, mb = ctx.r5.u32;
  const pgr3d::Stk k = pgr3d::MakeStk(ctx.r1.u32);
  if (!pgr3d::Prep(k, out, 64, ma, 63, mb, 63)) [[unlikely]] return false;
  uint32_t a[16], b[16];
  pgr3d::LdM(base, ma, a);
  pgr3d::LdM(base, mb, b);
  if (pgr3d::AnyNan(a, 16) || pgr3d::AnyNan(b, 16)) [[unlikely]] return false;
  ctx.fpscr.enableFlushMode();
  uint32_t r[16];
  for (int j = 0; j < 4; j++) {
    const pgr3d::V c = pgr3d::ColV(b, j);
    for (int i = 0; i < 4; i++) r[4 * i + j] = pgr3d::Wd<0>(simde_mm_dp_ps(pgr3d::RowV(a, i), c, 0xFF));
  }
  if (!pgr3d::StoreFrame(base, s, k, out)) [[unlikely]] return true;
  if (!s.Note(out, 64)) [[unlikely]] return true;
  for (int i = 0; i < 16; i++) pgr3d::Sc32(base, out + 4u * i, r[i]);
  ctx.r3.u64 = out;
  return true;
}
}  // namespace n_823E20E8

// sub_823E2418 - the transposed product: out[j][i] = vmsum4fp(row i of a (r4), column j of b (r5)), i.e. out = transpose(a * b) (4 callers).
namespace n_823E2418 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823E2418) [[unlikely]] return false;
  const uint32_t out = ctx.r3.u32, ma = ctx.r4.u32, mb = ctx.r5.u32;
  const pgr3d::Stk k = pgr3d::MakeStk(ctx.r1.u32);
  if (!pgr3d::Prep(k, out, 64, ma, 63, mb, 63)) [[unlikely]] return false;
  uint32_t a[16], b[16];
  pgr3d::LdM(base, ma, a);
  pgr3d::LdM(base, mb, b);
  if (pgr3d::AnyNan(a, 16) || pgr3d::AnyNan(b, 16)) [[unlikely]] return false;
  ctx.fpscr.enableFlushMode();
  uint32_t r[16];
  for (int j = 0; j < 4; j++) {
    const pgr3d::V c = pgr3d::ColV(b, j);
    for (int i = 0; i < 4; i++) r[4 * j + i] = pgr3d::Wd<0>(simde_mm_dp_ps(pgr3d::RowV(a, i), c, 0xFF));
  }
  if (!pgr3d::StoreFrame(base, s, k, out)) [[unlikely]] return true;
  if (!s.Note(out, 64)) [[unlikely]] return true;
  for (int i = 0; i < 16; i++) pgr3d::Sc32(base, out + 4u * i, r[i]);
  ctx.r3.u64 = out;
  return true;
}
}  // namespace n_823E2418

// sub_823E3C10 - D3DXVec4Transform(out = r3, v = r4, m = r5): out[j] = vmsum4fp(v, column j of m); four words stored at r3 (26 callers).
namespace n_823E3C10 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823E3C10) [[unlikely]] return false;
  const uint32_t out = ctx.r3.u32, vin = ctx.r4.u32, mp = ctx.r5.u32;
  const pgr3d::Stk k = pgr3d::MakeStk(ctx.r1.u32);
  if (!pgr3d::Prep(k, out, 16, vin, 15, mp, 63)) [[unlikely]] return false;
  uint32_t m[16], v[4];
  pgr3d::LdM(base, mp, m);
  for (int i = 0; i < 4; i++) v[i] = pgr3d::Ld32(base, vin + 4u * i);
  if (pgr3d::AnyNan(m, 16) || pgr3d::AnyNan(v, 4)) [[unlikely]] return false;
  ctx.fpscr.enableFlushMode();
  const pgr3d::V vv = pgr3d::Vw(v[0], v[1], v[2], v[3]);
  uint32_t r[4];
  for (int j = 0; j < 4; j++) r[j] = pgr3d::Wd<0>(simde_mm_dp_ps(vv, pgr3d::ColV(m, j), 0xFF));
  if (!pgr3d::StoreFrame(base, s, k, out)) [[unlikely]] return true;
  if (!s.Note(out, 16)) [[unlikely]] return true;
  for (int i = 0; i < 4; i++) pgr3d::Sc32(base, out + 4u * i, r[i]);
  ctx.r3.u64 = out;
  return true;
}
}  // namespace n_823E3C10

// sub_823E2048 - D3DXVec3Transform(out = r3, v = r4, m = r5): out = x * row0 + y * row1 + z * row2 + row3, a four-word result (vmaddfp chain
// from the last row: ((row2 * z + row3), y * row1 + .., x * row0 + ..)). The vector is three words at r4.
namespace n_823E2048 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823E2048) [[unlikely]] return false;
  const uint32_t out = ctx.r3.u32, vin = ctx.r4.u32, mp = ctx.r5.u32;
  const pgr3d::Stk k = pgr3d::MakeStk(ctx.r1.u32);
  if (!pgr3d::Prep(k, out, 16, vin, 11, mp, 63)) [[unlikely]] return false;
  uint32_t m[16];
  pgr3d::LdM(base, mp, m);
  const uint32_t x = pgr3d::Ld32(base, vin), y = pgr3d::Ld32(base, vin + 4), z = pgr3d::Ld32(base, vin + 8);
  if (pgr3d::AnyNan(m, 16) || pgr3d::IsNan(x) || pgr3d::IsNan(y) || pgr3d::IsNan(z)) [[unlikely]] return false;
  ctx.fpscr.enableFlushMode();
  using pgr3d::V;
  V t = REX_VMADDFP(pgr3d::RowV(m, 2), pgr3d::Vf(z), pgr3d::RowV(m, 3));
  t = REX_VMADDFP(pgr3d::Vf(y), pgr3d::RowV(m, 1), t);
  t = REX_VMADDFP(pgr3d::Vf(x), pgr3d::RowV(m, 0), t);
  if (!pgr3d::StoreFrame(base, s, k, out)) [[unlikely]] return true;
  if (!s.Note(out, 16)) [[unlikely]] return true;
  pgr3d::Sc32(base, out, pgr3d::Wd<0>(t));
  pgr3d::Sc32(base, out + 4, pgr3d::Wd<1>(t));
  pgr3d::Sc32(base, out + 8, pgr3d::Wd<2>(t));
  pgr3d::Sc32(base, out + 12, pgr3d::Wd<3>(t));
  ctx.r3.u64 = out;
  return true;
}
}  // namespace n_823E2048

// sub_823E1FB0 - D3DXVec2Transform(out = r3, v = r4, m = r5): out = x * row0 + y * row1 + row3 (four words); the vector is two words at r4.
namespace n_823E1FB0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823E1FB0) [[unlikely]] return false;
  const uint32_t out = ctx.r3.u32, vin = ctx.r4.u32, mp = ctx.r5.u32;
  const pgr3d::Stk k = pgr3d::MakeStk(ctx.r1.u32);
  if (!pgr3d::Prep(k, out, 16, vin, 7, mp, 63)) [[unlikely]] return false;
  uint32_t m[16];
  pgr3d::LdM(base, mp, m);
  const uint32_t x = pgr3d::Ld32(base, vin), y = pgr3d::Ld32(base, vin + 4);
  if (pgr3d::AnyNan(m, 16) || pgr3d::IsNan(x) || pgr3d::IsNan(y)) [[unlikely]] return false;
  ctx.fpscr.enableFlushMode();
  using pgr3d::V;
  V t = REX_VMADDFP(pgr3d::RowV(m, 1), pgr3d::Vf(y), pgr3d::RowV(m, 3));
  t = REX_VMADDFP(pgr3d::Vf(x), pgr3d::RowV(m, 0), t);
  if (!pgr3d::StoreFrame(base, s, k, out)) [[unlikely]] return true;
  if (!s.Note(out, 16)) [[unlikely]] return true;
  pgr3d::Sc32(base, out, pgr3d::Wd<0>(t));
  pgr3d::Sc32(base, out + 4, pgr3d::Wd<1>(t));
  pgr3d::Sc32(base, out + 8, pgr3d::Wd<2>(t));
  pgr3d::Sc32(base, out + 12, pgr3d::Wd<3>(t));
  ctx.r3.u64 = out;
  return true;
}
}  // namespace n_823E1FB0

// sub_823E1920 - D3DXVec3TransformCoord(out = r3, v = r4, m = r5): p = x * row0 + y * row1 + z * row2 + row3 (the vmaddfp chain of 823E2048),
// then divided by p.w by reciprocal estimate + two Newton steps with a NaN select (vcmpeqfp of the refined value), three words stored.
// The constant 1.0 is word 3 of vupkd3d128 of zero (the original's way of making it).
namespace n_823E1920 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823E1920) [[unlikely]] return false;
  const uint32_t out = ctx.r3.u32, vin = ctx.r4.u32, mp = ctx.r5.u32;
  const pgr3d::Stk k = pgr3d::MakeStk(ctx.r1.u32);
  if (!pgr3d::Prep(k, out, 12, vin, 11, mp, 63)) [[unlikely]] return false;
  uint32_t m[16];
  pgr3d::LdM(base, mp, m);
  const uint32_t x = pgr3d::Ld32(base, vin), y = pgr3d::Ld32(base, vin + 4), z = pgr3d::Ld32(base, vin + 8);
  if (pgr3d::AnyNan(m, 16) || pgr3d::IsNan(x) || pgr3d::IsNan(y) || pgr3d::IsNan(z)) [[unlikely]] return false;
  ctx.fpscr.enableFlushMode();
  using pgr3d::V;
  V p = REX_VMADDFP(pgr3d::RowV(m, 2), pgr3d::Vf(z), pgr3d::RowV(m, 3));
  p = REX_VMADDFP(pgr3d::Vf(y), pgr3d::RowV(m, 1), p);
  p = REX_VMADDFP(pgr3d::Vf(x), pgr3d::RowV(m, 0), p);
  const V one = pgr3d::Vf(0x3F800000u);
  const V w = pgr3d::Splat<3>(p);
  const V r0 = REX_VREFP(w);
  V t = REX_VNMSUBFP(w, r0, one);
  t = REX_VMADDFP(r0, t, r0);
  const V u = REX_VNMSUBFP(w, t, one);
  const V ok = simde_mm_cmpeq_ps(t, t);
  t = REX_VMADDFP(t, u, t);
  const V sel = simde_mm_castsi128_ps(REX_VSEL(simde_mm_castps_si128(ok), simde_mm_castps_si128(r0), simde_mm_castps_si128(t)));
  const V res = simde_mm_mul_ps(p, sel);
  if (!pgr3d::StoreFrame(base, s, k, out)) [[unlikely]] return true;
  if (!s.Note(out, 12)) [[unlikely]] return true;
  pgr3d::Sc32(base, out, pgr3d::Wd<0>(res));
  pgr3d::Sc32(base, out + 4, pgr3d::Wd<1>(res));
  pgr3d::Sc32(base, out + 8, pgr3d::Wd<2>(res));
  return true;
}
}  // namespace n_823E1920

// sub_823E2910 - D3DXMatrixTranslation(out = r3, x = f1, y = f2, z = f3): the identity with (x, y, z, 1) as the fourth row (16 words at r3,
// 13 callers). Stack as the original: std r30 / r31 (zeros: the saved registers are locals of the generated code) at -16 / -8(r1), the
// three floats (stfs: the build's REX_STORE_D_F32ANY conversion) at -32 .. -24, 1.0 at -20, the result pointer at 20(r1).
// Declined: r1 not 16-aligned, r3 not 4-aligned, the output over the frame words.
namespace n_823E2910 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823E2910) [[unlikely]] return false;
  const uint32_t out = ctx.r3.u32, sp = ctx.r1.u32;
  const pgr3d::Stk k = pgr3d::MakeStk(sp);
  if ((out & 3u) || !k.Ok() || !pgr3d::Straight(out, 64) || !pgr3d::Straight(sp - 32u, 56) || pgr3d::Overlap(sp - 32u, 56, out, 64)) [[unlikely]]
    return false;
  if (!s.Note(sp - 32u, 32)) [[unlikely]] return true;
  REX_STORE_D_U64(sp, -16, 0);
  REX_STORE_D_U64(sp, -8, 0);
  REX_STORE_D_F32ANY(sp, -32, ctx.f1.f64);
  REX_STORE_D_F32ANY(sp, -28, ctx.f2.f64);
  REX_STORE_D_F32ANY(sp, -24, ctx.f3.f64);
  pgr3d::St32(base, sp - 20u, 0x3F800000u);
  if (!pgr3d::StoreFrame(base, s, k, out)) [[unlikely]] return true;
  const uint32_t x = pgr3d::Ld32(base, sp - 32u), y = pgr3d::Ld32(base, sp - 28u), z = pgr3d::Ld32(base, sp - 24u);
  if (!s.Note(out, 64)) [[unlikely]] return true;
  const uint32_t o[16] = {0x3F800000u, 0, 0, 0, 0, 0x3F800000u, 0, 0, 0, 0, 0x3F800000u, 0, x, y, z, 0x3F800000u};
  for (int i = 0; i < 16; i++) pgr3d::Sc32(base, out + 4u * i, o[i]);
  ctx.r3.u64 = out;
  return true;
}
}  // namespace n_823E2910

// sub_823E27B8 - D3DXMatrixScaling(out = r3, x = f1, y = f2, z = f3): the diagonal (x, y, z, 1) (16 words at r3, 9 callers). Stack as the
// original: the three floats at -48, -32, -16 (stfs with the flush mode switched off first: float(double)), 0.0 (the word at 0x82000850)
// in the other nine words of [-48, 0), the result pointer at 20(r1).
namespace n_823E27B8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823E27B8) [[unlikely]] return false;
  const uint32_t out = ctx.r3.u32, sp = ctx.r1.u32;
  const pgr3d::Stk k = pgr3d::MakeStk(sp);
  if ((out & 3u) || !k.Ok() || !pgr3d::Straight(out, 64) || !pgr3d::Straight(sp - 48u, 72)) [[unlikely]] return false;
  if (pgr3d::Overlap(sp - 48u, 72, out, 64)) [[unlikely]] return false;
  if (!s.Note(sp - 48u, 48)) [[unlikely]] return true;
  ctx.fpscr.disableFlushMode();
  const float fx = float(ctx.f1.f64), fy = float(ctx.f2.f64), fz = float(ctx.f3.f64);
  const uint32_t x = std::bit_cast<uint32_t>(fx), y = std::bit_cast<uint32_t>(fy), z = std::bit_cast<uint32_t>(fz);
  const uint32_t stk[12] = {x, 0, 0, 0, y, 0, 0, 0, z, 0, 0, 0};
  for (int i = 0; i < 12; i++) pgr3d::St32(base, sp - 48u + 4u * i, stk[i]);
  if (!pgr3d::StoreFrame(base, s, k, out)) [[unlikely]] return true;
  if (!s.Note(out, 64)) [[unlikely]] return true;
  const uint32_t o[16] = {x, 0, 0, 0, 0, y, 0, 0, 0, 0, z, 0, 0, 0, 0, 0x3F800000u};
  for (int i = 0; i < 16; i++) pgr3d::Sc32(base, out + 4u * i, o[i]);
  ctx.r3.u64 = out;
  return true;
}
}  // namespace n_823E27B8

// sub_823E3AB8 - D3DXPlaneFromPointNormal-style (out = r3, a = r4, b = r5; two callers): the four-word result is (b.x, b.y, b.z, -(a . b))
// with the three-component dot (vmsum3fp mask 0xEF) negated by a sign xor. Both inputs are three words at the address.
namespace n_823E3AB8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823E3AB8) [[unlikely]] return false;
  const uint32_t out = ctx.r3.u32, pa = ctx.r4.u32, pb = ctx.r5.u32;
  const pgr3d::Stk k = pgr3d::MakeStk(ctx.r1.u32);
  if (!pgr3d::Prep(k, out, 16, pa, 11, pb, 11)) [[unlikely]] return false;
  uint32_t a[3], b[3];
  for (int i = 0; i < 3; i++) a[i] = pgr3d::Ld32(base, pa + 4u * i), b[i] = pgr3d::Ld32(base, pb + 4u * i);
  if (pgr3d::AnyNan(a, 3) || pgr3d::AnyNan(b, 3)) [[unlikely]] return false;
  ctx.fpscr.enableFlushMode();
  const uint32_t d = pgr3d::Wd<0>(simde_mm_dp_ps(pgr3d::Vw(a[0], a[1], a[2], 0), pgr3d::Vw(b[0], b[1], b[2], 0), 0xEF)) ^ 0x80000000u;
  if (!pgr3d::StoreFrame(base, s, k, out)) [[unlikely]] return true;
  if (!s.Note(out, 16)) [[unlikely]] return true;
  pgr3d::Sc32(base, out, b[0]);
  pgr3d::Sc32(base, out + 4, b[1]);
  pgr3d::Sc32(base, out + 8, b[2]);
  pgr3d::Sc32(base, out + 12, d);
  return true;
}
}  // namespace n_823E3AB8

// sub_823E3B30 - D3DXPlaneFromPoints(out = r3, p1 = r4, p2 = r5, p3 = r6): n = cross(p1 - p2, p1 - p3) normalised as in the Vec3Normalize
// family (estimate + one Newton step, and the dot length 0 selects the zero length itself), result (n, -(n . p1)). Inputs: three words each.
// Any NaN in the result is declined (the original's NaN operand order is the compiler's).
namespace n_823E3B30 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823E3B30) [[unlikely]] return false;
  const uint32_t out = ctx.r3.u32, p1 = ctx.r4.u32, p2 = ctx.r5.u32, p3 = ctx.r6.u32;
  const pgr3d::Stk k = pgr3d::MakeStk(ctx.r1.u32);
  uint32_t lo, n;
  if (!pgr3d::Prep(k, out, 16, p1, 11, p2, 11)) [[unlikely]] return false;
  if (!pgr3d::BlockRange(p3, 11, lo, n) || !k.Clear(lo, n)) [[unlikely]] return false;
  uint32_t a[3], b[3], c[3];
  for (int i = 0; i < 3; i++) a[i] = pgr3d::Ld32(base, p1 + 4u * i), b[i] = pgr3d::Ld32(base, p2 + 4u * i), c[i] = pgr3d::Ld32(base, p3 + 4u * i);
  if (pgr3d::AnyNan(a, 3) || pgr3d::AnyNan(b, 3) || pgr3d::AnyNan(c, 3)) [[unlikely]] return false;
  using pgr3d::V;
  const bool flushWas = ctx.fpscr.flushModeIsOn();
  ctx.fpscr.enableFlushMode();
  const V v12 = pgr3d::Vw(a[0], a[1], a[2], 0);
  const V d1 = simde_mm_sub_ps(v12, pgr3d::Vw(b[0], b[1], b[2], 0));
  const V d2 = simde_mm_sub_ps(v12, pgr3d::Vw(c[0], c[1], c[2], 0));
  const V v10 = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(d1), 0x78));
  const V v11 = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(d1), 0x9C));
  const V w0 = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(d2), 0x78));
  const V w13 = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(d2), 0x9C));
  const V prod = simde_mm_mul_ps(v11, w0);
  const V cr = REX_VNMSUBFP(v10, w13, prod);
  const V len2 = simde_mm_dp_ps(cr, cr, 0xEF);
  V rs = REX_VRSQRTEFP(len2);
  const V half = REX_VCFSX_N(simde_mm_set1_epi32(1), 1);
  const V t6 = simde_mm_mul_ps(len2, half);
  const V zmask = simde_mm_cmpeq_ps(len2, simde_mm_setzero_ps());
  const V t5 = simde_mm_mul_ps(rs, rs);
  const V h = REX_VNMSUBFP(t6, t5, half);
  rs = REX_VMADDFP(rs, h, rs);
  const V nrm = simde_mm_mul_ps(cr, rs);
  const V sel = simde_mm_castsi128_ps(REX_VSEL(simde_mm_castps_si128(zmask), simde_mm_castps_si128(nrm), simde_mm_castps_si128(len2)));
  const V dd = simde_mm_castsi128_ps(simde_mm_xor_si128(simde_mm_castps_si128(simde_mm_dp_ps(sel, v12, 0xEF)), simde_mm_set1_epi32(int(0x80000000u))));
  const uint32_t r0 = pgr3d::Wd<0>(sel), r1 = pgr3d::Wd<1>(sel), r2 = pgr3d::Wd<2>(sel), r3 = pgr3d::Wd<3>(dd);
  if (pgr3d::IsNan(r0) || pgr3d::IsNan(r1) || pgr3d::IsNan(r2) || pgr3d::IsNan(r3)) [[unlikely]] {
    if (!flushWas) ctx.fpscr.disableFlushMode();  // a decline changes nothing, the flush mode included
    return false;
  }
  if (!pgr3d::StoreFrame(base, s, k, out)) [[unlikely]] return true;
  if (!s.Note(out, 16)) [[unlikely]] return true;
  pgr3d::Sc32(base, out, r0);
  pgr3d::Sc32(base, out + 4, r1);
  pgr3d::Sc32(base, out + 8, r2);
  pgr3d::Sc32(base, out + 12, r3);
  return true;
}
}  // namespace n_823E3B30

// ============================== block copy chunk helpers (0x823C7E70, 0x823C7F30) ==============================
// sub_823C7E70 / sub_823C7F30 (the two chunk copiers of the XMemCpy-style routine 823C13F0, one caller each): r3 = destination (16-aligned for stvx),
// r4 = source (any alignment: lvsl + vperm over the adjacent blocks gives exactly the 128 bytes at the address), r5 = byte count; while r5 >= 128 one
// 128-byte chunk is loaded (eight vectors) and then stored (eight stvx), r3 / r4 advance 128, r5 falls by 128. dcbt / dcbf are hints, and the dcbzl
// (the 128-byte line holding dst + 128, only while r5 >= 256) zeroes bytes that the next chunk overwrites, so the effect is a plain forward copy of
// 128 * (r5 / 128) bytes. Registers: r3 / r4 / r5 as left, r6 = 16, r7 = 32, r8 = 48, r9 = 63, r10 = 1024, r12 = 128 always, r11 = the last chunk's
// destination + 64 when a chunk was copied (scratch v0-v9 and cr7 not reproduced).
// Declined: a destination that is not 16-aligned (stvx would store below it), source and destination ranges that overlap (the dcbzl would erase
// source bytes), ranges that wrap or leave the host stretch, the vector registers' effect is not reproduced (exact= lists what is).
namespace pgr3d {
template <class S>
[[gnu::always_inline]] inline bool ChunkCopy(PPCContext& ctx, uint8_t* base, S& s) {
  const uint32_t dst = ctx.r3.u32, src = ctx.r4.u32, n = ctx.r5.u32;
  const uint32_t chunks = n >> 7, bytes = chunks << 7;
  if (chunks) {
    if ((dst & 15u) || !Straight(dst, bytes) || !Straight(src, bytes) || Overlap(dst, bytes, src, bytes)) return false;
    if (!s.Note(dst, bytes)) return true;
    ::banjo::hot::Card(base, dst, bytes);
    std::memmove(::banjo::hot::Raw(base, dst), ::banjo::hot::Raw(base, src), bytes);
    ctx.r3.u64 += bytes;
    ctx.r4.u64 += bytes;
    ctx.r5.u64 -= bytes;
  }
  ctx.r6.u64 = 16; ctx.r7.u64 = 32; ctx.r8.u64 = 48; ctx.r9.u64 = 63; ctx.r10.u64 = 1024;
  return true;
}
}  // namespace pgr3d

namespace n_823C7E70 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823C7E70) [[unlikely]] return false;
  return pgr3d::ChunkCopy(ctx, base, s);
}
}  // namespace n_823C7E70
namespace n_823C7F30 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823C7F30) [[unlikely]] return false;
  return pgr3d::ChunkCopy(ctx, base, s);
}
}  // namespace n_823C7F30
// ============================== resource-descriptor endian swappers (0x823E69A0 .. 0x823E9A68) ==============================
// Each copies fields of the structure at r4 to r3, byte-reversing them (lhz / rotate / sth, or lwz / rlwimi x2 / rlwinm x2 / or / stw), one field at a
// time in the original's order (load, then store: an overlapping or in-place copy behaves as the original). One caller each. Scratch r9-r11
// are not reproduced. Declined: a range that wraps or crosses the physical-view boundary.
// sub_823E69A0 - a 14-byte descriptor: halves at 0, 6, 8 and words at 2, 10 byte-swapped from r4 to r3.
namespace n_823E69A0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823E69A0) [[unlikely]] return false;
  const uint32_t o = ctx.r3.u32, i = ctx.r4.u32;
  if (!pgr3d::Straight(o, 14) || !pgr3d::Straight(i, 14)) [[unlikely]] return false;
  { const uint32_t v = __builtin_bswap16(pgr3d::Ld16(base, i + 0));
    if (!s.Note(o + 0, 2)) [[unlikely]] return true;
    pgr3d::Sc16(base, o + 0, v); }
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 2));
    if (!s.Note(o + 2, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 2, v); }
  { const uint32_t v = __builtin_bswap16(pgr3d::Ld16(base, i + 6));
    if (!s.Note(o + 6, 2)) [[unlikely]] return true;
    pgr3d::Sc16(base, o + 6, v); }
  { const uint32_t v = __builtin_bswap16(pgr3d::Ld16(base, i + 8));
    if (!s.Note(o + 8, 2)) [[unlikely]] return true;
    pgr3d::Sc16(base, o + 8, v); }
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 10));
    if (!s.Note(o + 10, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 10, v); }
  return true;
}
}  // namespace n_823E69A0

// sub_823E8AA8 - six halfwords (offsets 3, 5, 8, 10, 12, 14) byte-swapped from r4 to r3.
namespace n_823E8AA8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823E8AA8) [[unlikely]] return false;
  const uint32_t o = ctx.r3.u32, i = ctx.r4.u32;
  if (!pgr3d::Straight(o, 16) || !pgr3d::Straight(i, 16)) [[unlikely]] return false;
  { const uint32_t v = __builtin_bswap16(pgr3d::Ld16(base, i + 3));
    if (!s.Note(o + 3, 2)) [[unlikely]] return true;
    pgr3d::Sc16(base, o + 3, v); }
  { const uint32_t v = __builtin_bswap16(pgr3d::Ld16(base, i + 5));
    if (!s.Note(o + 5, 2)) [[unlikely]] return true;
    pgr3d::Sc16(base, o + 5, v); }
  { const uint32_t v = __builtin_bswap16(pgr3d::Ld16(base, i + 8));
    if (!s.Note(o + 8, 2)) [[unlikely]] return true;
    pgr3d::Sc16(base, o + 8, v); }
  { const uint32_t v = __builtin_bswap16(pgr3d::Ld16(base, i + 10));
    if (!s.Note(o + 10, 2)) [[unlikely]] return true;
    pgr3d::Sc16(base, o + 10, v); }
  { const uint32_t v = __builtin_bswap16(pgr3d::Ld16(base, i + 12));
    if (!s.Note(o + 12, 2)) [[unlikely]] return true;
    pgr3d::Sc16(base, o + 12, v); }
  { const uint32_t v = __builtin_bswap16(pgr3d::Ld16(base, i + 14));
    if (!s.Note(o + 14, 2)) [[unlikely]] return true;
    pgr3d::Sc16(base, o + 14, v); }
  return true;
}
}  // namespace n_823E8AA8

// sub_823E6A38 - a 40-byte descriptor: words at 0, 4, 8, 16 .. 36 and halves at 12, 14 byte-swapped from r4 to r3.
namespace n_823E6A38 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823E6A38) [[unlikely]] return false;
  const uint32_t o = ctx.r3.u32, i = ctx.r4.u32;
  if (!pgr3d::Straight(o, 40) || !pgr3d::Straight(i, 40)) [[unlikely]] return false;
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 0));
    if (!s.Note(o + 0, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 0, v); }
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 4));
    if (!s.Note(o + 4, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 4, v); }
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 8));
    if (!s.Note(o + 8, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 8, v); }
  { const uint32_t v = __builtin_bswap16(pgr3d::Ld16(base, i + 12));
    if (!s.Note(o + 12, 2)) [[unlikely]] return true;
    pgr3d::Sc16(base, o + 12, v); }
  { const uint32_t v = __builtin_bswap16(pgr3d::Ld16(base, i + 14));
    if (!s.Note(o + 14, 2)) [[unlikely]] return true;
    pgr3d::Sc16(base, o + 14, v); }
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 16));
    if (!s.Note(o + 16, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 16, v); }
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 20));
    if (!s.Note(o + 20, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 20, v); }
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 24));
    if (!s.Note(o + 24, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 24, v); }
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 28));
    if (!s.Note(o + 28, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 28, v); }
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 32));
    if (!s.Note(o + 32, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 32, v); }
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 36));
    if (!s.Note(o + 36, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 36, v); }
  return true;
}
}  // namespace n_823E6A38

// sub_823E9A68 - eight words (offsets 0 .. 28) byte-swapped from r4 to r3.
namespace n_823E9A68 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!PGR3_D3D_ON_823E9A68) [[unlikely]] return false;
  const uint32_t o = ctx.r3.u32, i = ctx.r4.u32;
  if (!pgr3d::Straight(o, 32) || !pgr3d::Straight(i, 32)) [[unlikely]] return false;
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 0));
    if (!s.Note(o + 0, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 0, v); }
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 4));
    if (!s.Note(o + 4, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 4, v); }
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 8));
    if (!s.Note(o + 8, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 8, v); }
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 12));
    if (!s.Note(o + 12, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 12, v); }
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 16));
    if (!s.Note(o + 16, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 16, v); }
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 20));
    if (!s.Note(o + 20, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 20, v); }
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 24));
    if (!s.Note(o + 24, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 24, v); }
  { const uint32_t v = __builtin_bswap32(pgr3d::Ld32(base, i + 28));
    if (!s.Note(o + 28, 4)) [[unlikely]] return true;
    pgr3d::Sc32(base, o + 28, v); }
  return true;
}
}  // namespace n_823E9A68


}  // namespace banjo::hand
