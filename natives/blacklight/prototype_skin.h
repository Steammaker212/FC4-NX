// From blacklight_reswitch's app/src/cpu/hot/prototype_skin.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). From blacklight_reswitch by lemasterxar5 (GPL-3.0). Reference code, not built: see
// natives/README.md.
// prototype-nx (2026-12-06, the goal of 30 fps at 50 % crowd): a hand-written native of sub_8281B940, Prototype's
// four-bone CPU skinning of one vertex stream (the crowd's pedestrians). run108's profile: the job threads spend
// ~600 samples a second in its loop (sub_8281CC18's copy, 99 % in one loop of ~356 AArch64 instructions a vertex:
// the guest's software-pipelined schedule keeps ~60 vector registers live, so the copy spills and reloads every
// iteration), and Main XThread waits ~16 ms a frame for those jobs.
//
// The same operations in the same order for each vertex, with the same helpers as the generated code (the generator's
// vector forms: REX_BSWAP128 loads, simde_mm_vslo / VecSrw / cvtepu32, REX_VMADDFP's fused multiply-add, VMinFp /
// VMaxFp, simde_mm_dp_ps, simde_mm_perm_epi8_, REX_VRSQRTEFP, the 2:10:10:10 pack of prototype_pack.h, REX_VSEL,
// the unaligned stores with their store cards), only not software-pipelined: one vertex is decoded, blended, stored,
// then the next. Every output byte, every store card, the bounds (v32 / v33) and every register the original leaves
// behind (the copy's write-back set and the original's other registers) are the original's. The guest's stores of a
// vertex come after the loads of the next one in the original; the native declines when the output could overlap the
// input stream (then the order could matter), and when the vertex count is under 2 (the original's loop needs two).
#pragma once
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <rex/ppc/context.h>

#include "cpu/hot/prototype_pack.h"

namespace prototype::skin {
bool NativeOn();  // prototype_native_skin (app/src/cpu/prototype_natives.cpp), latched at the first call
}

namespace banjo::hand::n_8281B940 {

template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
#if defined(REX_VMADDFP) && defined(REX_STVLX_C) && defined(REX_BSWAP128) && defined(REX_VRSQRTEFP) && defined(REX_VSEL)
  if constexpr (!std::is_same_v<S, ::banjo::hot::Fast>) {
    return false;  // the guard's logged run: the generated copy
  } else {
    static const bool on = ::prototype::skin::NativeOn();
    if (!on)
      return false;
    const int32_t n = ctx.r5.s32;
    if (n < 2)
      return false;
    const uint32_t p0 = ctx.r4.u32, q0 = ctx.r3.u32;
    {
      // The output [q0, q0 + 24 n + 8) against the input stream [p0, p0 + 32 n + 16) (both read and written in
      // 16-byte blocks: one block of margin on each side).
      const uint64_t out_lo = uint64_t(q0) & ~uint64_t(15), out_hi = uint64_t(q0) + 24ull * uint64_t(n) + 48;
      const uint64_t in_lo = uint64_t(p0) & ~uint64_t(15), in_hi = uint64_t(p0) + 32ull * uint64_t(n) + 48;
      if (out_lo < in_hi && in_lo < out_hi)
        return false;
    }
    using V = simde__m128;
    using I = simde__m128i;
    const auto LV = [base](uint32_t ea) -> I {
      ea &= ~0xFu;
      return REX_BSWAP128(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(ea)));
    };
    const auto F = [](I x) { return simde_mm_castsi128_ps(x); };
    const auto Iv = [](V x) { return simde_mm_castps_si128(x); };
    const auto LdV = [](const PPCVRegister& r) { return simde_mm_load_ps(r.f32); };
    const auto LdI = [](const PPCVRegister& r) { return simde_mm_load_si128((const simde__m128i*)r.u8); };
    const auto StV = [](PPCVRegister& r, V x) { simde_mm_store_ps(r.f32, x); };
    const auto StI = [](PPCVRegister& r, I x) { simde_mm_store_si128((simde__m128i*)r.u8, x); };
    const auto Splat = [](V x, int g) -> V {  // vspltw128 of guest element g (host lane 3 - g)
      const I xi = simde_mm_castps_si128(x);
      switch (g) {
        case 0: return simde_mm_castsi128_ps(simde_mm_shuffle_epi32(xi, 0xFF));
        case 1: return simde_mm_castsi128_ps(simde_mm_shuffle_epi32(xi, 0xAA));
        default: return simde_mm_castsi128_ps(simde_mm_shuffle_epi32(xi, 0x55));
      }
    };

    // stw r7,-16(r1); mflr r7; stw r7,-8(r1); bl sub_8281ADC8 (the constants: v0-v9, v13, v14, the bounds v32 / v33)
    const uint32_t r1 = ctx.r1.u32;
    REX_STORE_D_U32(r1, -16, ctx.r7.u32);
    ctx.r7.u64 = ctx.lr;
    REX_STORE_D_U32(r1, -8, ctx.r7.u32);
    ctx.lr = 0x8281B950;
    C::sub_8281ADC8(ctx, base, s);
    if (s.Stopped())
      return true;

    const uint32_t r6 = ctx.r6.u32;
    const I k0 = LdI(ctx.v0), k2 = LdI(ctx.v2), k5 = LdI(ctx.v5), k6 = LdI(ctx.v6), k7 = LdI(ctx.v7),
            k13 = LdI(ctx.v13), k14 = LdI(ctx.v14);
    const V k1 = LdV(ctx.v1), k3 = LdV(ctx.v3), k4 = LdV(ctx.v4), k8 = LdV(ctx.v8), k9 = LdV(ctx.v9);
    V lo = LdV(ctx.v32), hi = LdV(ctx.v33);
    // vslo by v5 (rex::ppc::simde_mm_vslo: host byte j of the result is byte j - s of the source, zero below s, with
    // s = (byte 0 of v5 >> 3) & 15; its ARM64 form is a variable-length memcpy, a library call each vertex). v5 is the
    // setup's constant for the whole call, so the same bytes come from one table lookup (index bit 7 set: zero).
    I kSlo;
    {
      const int sh = (simde_mm_extract_epi8(k5, 0) >> 3) & 0xF;
      alignas(16) uint8_t ix[16];
      for (int j = 0; j < 16; ++j)
        ix[j] = j >= sh ? uint8_t(j - sh) : uint8_t(0x80);
      kSlo = simde_mm_load_si128((const simde__m128i*)ix);
    }

    // One vertex's values, as the original leaves them in its registers.
    struct Vert {
      I v76;
      V v59, v53, v54, v55, v56, v57, v58, v46, v47, v48, v49, v51, v52;
      V v34, v35, v36, v37, v38, v39, v40, v41;
      V v60, v61, v63, v64, v65, v66, v67, v68, v69, v70, v71, v72, v73, v74, v75;
    };
    const auto Compute = [&]<bool kLast>(uint32_t p, Vert& o) __attribute__((always_inline)) {
      const uint32_t b0 = (uint32_t(REX_LOAD_D_U16(p, 12)) << 6) + r6;
      const uint32_t b1 = (uint32_t(REX_LOAD_D_U16(p, 14)) << 6) + r6;
      const uint32_t b2 = (uint32_t(REX_LOAD_D_U16(p, 16)) << 6) + r6;
      const uint32_t b3 = (uint32_t(REX_LOAD_D_U16(p, 18)) << 6) + r6;
      const V pos = F(LV(p));
      const I raw = LV(p + 16);
      o.v76 = simde_mm_and_si128(raw, k13);
      const I s59 = simde_mm_shuffle_epi8(raw, kSlo);  // rex::ppc::simde_mm_vslo(raw, v5): see kSlo
      const I a56 = rex::ppc::VecSrw(s59, k6);
      const I a53 = simde_mm_and_si128(s59, k7);
      const I b59 = rex::ppc::VecSrw(a56, k6);
      const I b56 = simde_mm_and_si128(a56, k7);
      V n = rex::ppc::simde_mm_cvtepu32_ps_(a53);
      const I c59 = simde_mm_and_si128(b59, k7);
      V t = rex::ppc::simde_mm_cvtepu32_ps_(b56);
      V w = rex::ppc::simde_mm_cvtepu32_ps_(c59);
      n = simde_mm_mul_ps(n, k4);
      t = simde_mm_mul_ps(t, k4);
      w = simde_mm_mul_ps(w, k3);
      n = simde_mm_sub_ps(n, k1);
      t = simde_mm_sub_ps(t, k1);
      const V nx = Splat(n, 0), ny = Splat(n, 1), nz = Splat(n, 2);
      const V tx = Splat(t, 0), ty = Splat(t, 1), tz = Splat(t, 2);
      const V px = Splat(pos, 0), py = Splat(pos, 1), pz = Splat(pos, 2);
      const V w0 = Splat(w, 0), w1 = Splat(w, 1), w2 = Splat(w, 2);
      V w3 = simde_mm_add_ps(simde_mm_castsi128_ps(simde_mm_setzero_si128()), w0);
      w3 = simde_mm_add_ps(w3, w1);
      w3 = simde_mm_add_ps(w3, w2);
      w3 = simde_mm_sub_ps(k1, w3);
      const V R00 = F(LV(b0)), R01 = F(LV(b0 + 16)), R02 = F(LV(b0 + 32)), R03 = F(LV(b0 + 48));
      const V R10 = F(LV(b1)), R11 = F(LV(b1 + 16)), R12 = F(LV(b1 + 32)), R13 = F(LV(b1 + 48));
      const V R20 = F(LV(b2)), R21 = F(LV(b2 + 16)), R22 = F(LV(b2 + 32)), R23 = F(LV(b2 + 48));
      const V R30 = F(LV(b3)), R31 = F(LV(b3 + 16)), R32 = F(LV(b3 + 32)), R33 = F(LV(b3 + 48));
      V a0 = simde_mm_mul_ps(nx, R00), a1 = simde_mm_mul_ps(nx, R10), a2 = simde_mm_mul_ps(nx, R20),
        a3 = simde_mm_mul_ps(nx, R30);
      V c0 = simde_mm_mul_ps(tx, R00), c1 = simde_mm_mul_ps(tx, R10), c2 = simde_mm_mul_ps(tx, R20),
        c3 = simde_mm_mul_ps(tx, R30);
      V q0v = REX_VMADDFP(px, R00, R03), q1v = REX_VMADDFP(px, R10, R13), q2v = REX_VMADDFP(px, R20, R23),
        q3v = REX_VMADDFP(px, R30, R33);
      a0 = REX_VMADDFP(ny, R01, a0);
      c0 = REX_VMADDFP(ty, R01, c0);
      a1 = REX_VMADDFP(ny, R11, a1);
      c1 = REX_VMADDFP(ty, R11, c1);
      c2 = REX_VMADDFP(ty, R21, c2);
      a2 = REX_VMADDFP(ny, R21, a2);
      a3 = REX_VMADDFP(ny, R31, a3);
      c3 = REX_VMADDFP(ty, R31, c3);
      q0v = REX_VMADDFP(py, R01, q0v);
      q1v = REX_VMADDFP(py, R11, q1v);
      q2v = REX_VMADDFP(py, R21, q2v);
      q3v = REX_VMADDFP(py, R31, q3v);
      a0 = REX_VMADDFP(nz, R02, a0);
      c0 = REX_VMADDFP(tz, R02, c0);
      a1 = REX_VMADDFP(nz, R12, a1);
      c1 = REX_VMADDFP(tz, R12, c1);
      c2 = REX_VMADDFP(tz, R22, c2);
      a2 = REX_VMADDFP(nz, R22, a2);
      a3 = REX_VMADDFP(nz, R32, a3);
      c3 = REX_VMADDFP(tz, R32, c3);
      q0v = REX_VMADDFP(pz, R02, q0v);
      q1v = REX_VMADDFP(pz, R12, q1v);
      q2v = REX_VMADDFP(pz, R22, q2v);
      q3v = REX_VMADDFP(pz, R32, q3v);
      a0 = simde_mm_mul_ps(a0, w0);
      c0 = simde_mm_mul_ps(c0, w0);
      a1 = simde_mm_mul_ps(a1, w1);
      c1 = simde_mm_mul_ps(c1, w1);
      V m0 = simde_mm_mul_ps(q0v, w0);
      V m1 = simde_mm_mul_ps(q1v, w1);
      a0 = REX_VMADDFP(a2, w2, a0);
      c0 = REX_VMADDFP(c2, w2, c0);
      a1 = REX_VMADDFP(a3, w3, a1);
      c1 = REX_VMADDFP(c3, w3, c1);
      m0 = REX_VMADDFP(q2v, w2, m0);
      m1 = REX_VMADDFP(q3v, w3, m1);
      o.v34 = simde_mm_add_ps(a0, a1);
      o.v38 = simde_mm_add_ps(c0, c1);
      o.v40 = simde_mm_add_ps(m0, m1);
      if constexpr (kLast) {
        o.v59 = w;
        o.v35 = a1; o.v36 = a2; o.v37 = a3; o.v39 = c1; o.v41 = c3;
        o.v53 = nx; o.v54 = ny; o.v55 = nz; o.v56 = tx; o.v57 = ty; o.v58 = tz;
        o.v46 = w0; o.v47 = w1; o.v48 = w2; o.v49 = w3; o.v51 = py; o.v52 = pz;
        o.v60 = m0; o.v61 = R01; o.v63 = q0v; o.v64 = m1; o.v65 = R11; o.v66 = R12; o.v67 = q1v;
        o.v68 = R20; o.v69 = R21; o.v70 = R22; o.v71 = q2v; o.v72 = R30; o.v73 = R31; o.v74 = R32; o.v75 = q3v;
      }
    };
    // The store of one vertex: the position (vperm of v40 into the stream's layout) at q, the packed normal and
    // tangent at q + 16; the bounds. Returns the registers it leaves (v10, v11, v12, the vperm's result).
    // stvlx at ea and stvrx at ea + 16 of one vector: its 16 guest bytes at ea, whatever ea's alignment (stvlx writes
    // the first 16 - (ea & 15), stvrx the last ea & 15 from the next 16-byte boundary; with ea aligned stvrx writes
    // nothing). The same two cards (ea's page, then ea + 16's).
    // prototype-nx (2026-12-07): the cards of a vertex's two stores (q, q + 16, q + 16, q + 32) taken as q's in
    // StoreA and q + 32's in StoreB: the pages are increasing and 32 bytes apart at most, so q + 16's page is q's or
    // q + 32's, and the run macro marks the same pages in the same order.
    const auto Store16 = [base](uint32_t ea, I v) { std::memcpy(REX_RAW_ADDR(ea), &(v = REX_BSWAP128(v)), 16); };
    // What the store of a vertex reads of it (the next vertex's loads and blend run while it is stored).
    struct Hot {
      I v76;
      V v34, v38, v40;
    };
    const auto HotOf = [](const Vert& v) { return Hot{v.v76, v.v34, v.v38, v.v40}; };
    struct Out {
      V v10, v11, v12;
      I perm;
    };
    // The store of a vertex in two phases, so the next vertex's loads and blend sit between the long chain (dot,
    // reciprocal square root, scale) and its consumers (the packs and the stores): phase A starts the chain and stores
    // the position, phase B packs and stores the normal and tangent. The packs stay in vector registers (the word
    // inserted into its lane, no round trip through a PPCVRegister in memory).
    struct Mid {
      V t10, t11, n12;
      I v76, perm;
    };
    const auto PackOf = [](V x) __attribute__((always_inline)) {
      alignas(16) float f[4];
      simde_mm_store_ps(f, x);
      return ::prototype::pack::Pack2101010(f);
    };
    const auto StoreA = [&](uint32_t q, const Hot& v, Mid& m) __attribute__((always_inline)) {
      V d = simde_mm_dp_ps(v.v34, v.v34, 0xEF);
      m.perm = rex::ppc::simde_mm_perm_epi8_(Iv(v.v40), k0, k2);
      lo = rex::ppc::VMinFp(lo, v.v40);
      hi = rex::ppc::VMaxFp(hi, v.v40);
      Store16(q, m.perm);
      REX_CARD(q);
      d = REX_VRSQRTEFP(d);
      const V n11 = simde_mm_mul_ps(v.v34, d);
      m.n12 = simde_mm_mul_ps(v.v38, d);
      m.t10 = REX_VMADDFP(n11, k9, k8);
      m.t11 = REX_VMADDFP(m.n12, k9, k8);
      m.v76 = v.v76;
    };
    const auto StoreB = [&](uint32_t q, const Mid& m, Out& o) __attribute__((always_inline)) {
      const I r10 = simde_mm_insert_epi32(Iv(m.t10), int(PackOf(m.t10)), 3);  // u32[3]
      const I r11 = simde_mm_insert_epi32(Iv(m.t11), int(PackOf(m.t11)), 2);  // u32[2]
      I sel = REX_VSEL(k14, r10, r11);
      sel = simde_mm_or_si128(sel, m.v76);
      Store16(q + 16, sel);
      REX_CARD(q + 32);
      o.v10 = F(sel);
      o.v11 = F(r11);
      o.v12 = m.n12;
      o.perm = m.perm;
    };

    // Software-pipelined as the original: vertex i + 1 is loaded and blended while vertex i is stored (the overlap
    // check above makes the order of the stream's loads and the output's stores free; the stores keep their order).
    Vert cur;
    Out last{}, before{};
    Mid mid;
    uint32_t q = q0;
    Compute.template operator()<false>(p0, cur);
    Hot h = HotOf(cur);
    for (int32_t i = 1; i + 1 < n; ++i) {
      // Cache hints only (a prefetch neither faults nor changes memory): the stream 4 vertices ahead (128 bytes, the
      // run108 profile's stalls sat on its loads) and the output 4 vertices ahead, for writing.
      __builtin_prefetch(REX_RAW_ADDR(p0 + 32u * uint32_t(i + 4)), 0, 3);
      __builtin_prefetch(REX_RAW_ADDR(q + 96u), 1, 3);
      StoreA(q, h, mid);
      Compute.template operator()<false>(p0 + 32u * uint32_t(i), cur);
      StoreB(q, mid, before);
      q += 24;
      h = HotOf(cur);
    }
    StoreA(q, h, mid);
    Compute.template operator()<true>(p0 + 32u * uint32_t(n - 1), cur);
    StoreB(q, mid, before);
    q += 24;
    StoreA(q, HotOf(cur), mid);
    StoreB(q, mid, last);
    // The original's end: lwz r7,-16(r1); stvx v32 at r7; addi r7,16; stvx v33 at r7; lwz r5,-8(r1); mtlr r5.
    {
      PPCVRegister rlo, rhi;
      StV(rlo, lo);
      StV(rhi, hi);
      uint32_t ea = REX_LOAD_D_U32(r1, -16);
      const uint32_t r7_loaded = ea;
      ea &= ~0xFu;
      REX_CARD(ea), simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(ea), REX_BSWAP128(LdI(rlo)));
      ea = (r7_loaded + 16) & ~0xFu;
      REX_CARD(ea), simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(ea), REX_BSWAP128(LdI(rhi)));
      ctx.r7.u64 = uint64_t(r7_loaded) + 16;
      ctx.r5.u64 = REX_LOAD_D_U32(r1, -8);
      ctx.lr = ctx.r5.u64;
      StV(ctx.v32, lo);
      StV(ctx.v33, hi);
    }
    // The registers the original leaves: the last vertex's (cur), the store before it (v17), the next vertex's
    // preloaded indices and position (r9-r12, v50: read past the stream's end as the original reads them).
    const uint32_t pn = p0 + 32u * uint32_t(n);
    ctx.r3.u64 = q;
    ctx.r4.u64 = uint64_t(pn) + 16;
    ctx.r8.u64 = 32;
    ctx.r9.u64 = REX_LOAD_D_U16(pn, 12);
    ctx.r10.u64 = REX_LOAD_D_U16(pn, 14);
    ctx.r12.u64 = REX_LOAD_D_U16(pn, 18);
    ctx.r11.u64 = REX_LOAD_D_U16(pn, 16);
    StI(ctx.v50, LV(pn));
    StV(ctx.v10, last.v10);
    StV(ctx.v11, last.v11);
    StV(ctx.v12, last.v12);
    StI(ctx.v16, cur.v76);
    StI(ctx.v17, before.perm);
    StI(ctx.v62, last.perm);
    StI(ctx.v76, cur.v76);
    StV(ctx.v59, cur.v59);
    StV(ctx.v34, cur.v34); StV(ctx.v35, cur.v35); StV(ctx.v36, cur.v36); StV(ctx.v37, cur.v37);
    StV(ctx.v38, cur.v38); StV(ctx.v39, cur.v39); StV(ctx.v40, cur.v40); StV(ctx.v41, cur.v41);
    StV(ctx.v46, cur.v46); StV(ctx.v47, cur.v47); StV(ctx.v48, cur.v48); StV(ctx.v49, cur.v49);
    StV(ctx.v51, cur.v51); StV(ctx.v52, cur.v52); StV(ctx.v53, cur.v53); StV(ctx.v54, cur.v54);
    StV(ctx.v55, cur.v55); StV(ctx.v56, cur.v56); StV(ctx.v57, cur.v57); StV(ctx.v58, cur.v58);
    StV(ctx.v60, cur.v60); StV(ctx.v61, cur.v61); StV(ctx.v63, cur.v63); StV(ctx.v64, cur.v64);
    StV(ctx.v65, cur.v65); StV(ctx.v66, cur.v66); StV(ctx.v67, cur.v67); StV(ctx.v68, cur.v68);
    StV(ctx.v69, cur.v69); StV(ctx.v70, cur.v70); StV(ctx.v71, cur.v71); StV(ctx.v72, cur.v72);
    StV(ctx.v73, cur.v73); StV(ctx.v74, cur.v74); StV(ctx.v75, cur.v75);
    return true;
  }
#else
  (void)ctx;
  (void)base;
  return false;
#endif
}

}  // namespace banjo::hand::n_8281B940
