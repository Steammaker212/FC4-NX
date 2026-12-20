// From ssasr-nx's app/src/cpu/hot/banjo_hand_natives.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
// katamari-nx: the in-run A/B's target in its off half (renut_engine/gpu/banjo_renut_tuning.cpp).
#include <atomic>
#if defined(SSASR_NO_AB)
#include "renut_engine/gpu/ssasr_no_ab.h"  // ssasr-nx (2026-11-26, batch 4 #41)
#else
namespace banjo::renut_gpu {
extern std::atomic<int> g_ab_off;
}  // namespace banjo::renut_gpu
#endif

namespace banjo::hand {

// The natives' own keys (banjo_hot_guest.cpp), each read once: 0 not read yet, 1 off, 2 on.
// katamari-nx: kMatCopy / kMatMul / kMatTranslation are Beautiful Katamari's (the end of this file); kMemset serves its
// C runtime memset too. N&B's other natives stay for reference: hand.txt does not list them here, so they never compile.
enum : uint32_t {
  kMemcpy = 0,
  kMemset = 1,
  kConstants = 2,
  kFlush = 3,
  kAudioFilter = 4,
  kXAudioMix = 5,
  kMatCopy = 6,
  kMatMul = 7,
  kMatTranslation = 8,
  kMatIdentity = 9,
  kMatCompare = 10,
  kCopyWords = 11,
  kStringHash = 12,
  kVec4Update = 13,
  kMatProduct = 14,
  kVecSet = 15,
  kSphereBox = 16,
  kRotate = 17,
  kTransform = 18,
  kIntegrate = 19,
  kSine = 20,
  kXformChain = 21,  // katamari-nx (2026-11-01, rc10): sub_82277E70
  kBoxTest = 22,     // sub_82265C08
  kXlateMul = 23,    // sub_8223A970
  kReverb = 24,      // ssasr-nx (2026-11-26): sub_8237BE40, the game's reverb (ssasr_reverb.h)
  kGameMemcpy = 25,  // ssasr-nx (2026-11-26): sub_8216F670, this game's XDK memcpy (VMX)
  kTrail = 26,       // ssasr-nx (2026-11-26): sub_8262A918's vertex loop (ssasr_trail.h)
  kTreeFind = 27,    // ssasr-nx (2026-11-26, the second batch): sub_8212EAC0, the engine's tree lookup
  kInverseArray = 28,  // sub_82456D90, an array of 3x4 transforms inverted
  // ssasr-nx (2026-11-26, the second batch): made from their copies by tools/ssasr_native_gen.py
  // (app/src/cpu/hot/ssasr_natives.txt; the headers are generated, app/generated/hot/ssasr_native_*.h)
  kNative_82508480 = 29,  // a main-thread function of vector state copies (sub_82508480)
  kNative_825405D8 = 30,  // a main-thread object update (sub_825405D8)
  kNative_82468C28 = 31,  // the engine constants
  kNative_824507D8 = 32,  // an animation sampler
  kNative_8244F008 = 33,  // an animation sampler
  kNative_82469D78 = 34,  // the matrix builder
  kNative_82456A70 = 35,  // an object's draw preparation
  kNative_8263C5A0 = 36,  // a culling loop
  kNatives = 37
};
extern uint8_t g_state[kNatives];
uint8_t Init(uint32_t which);
[[gnu::always_inline]] inline bool On(uint32_t which) {
#if defined(REX_SSASR_NATIVES_FIXED)
  // ssasr-nx (2026-11-26, the non-exact batch row 29; exact): in the in-place build (no hooks, no per-copy keys) the
  // natives are on without their key's byte test at every call; every key defaults to on and the toml sets none off.
  (void)which;
  return true;
#endif
  const uint8_t state = g_state[which];
  if (state == 2) [[likely]] return true;
  return state == 0 && Init(which) == 2;
}

// ---------------------------------------------------------------------------------------------------------------------
// katamari-nx (2026-10-30): Beautiful Katamari's hand-written natives. Chosen from the PC sampling profile of title,
// menus, intro and the first gameplay (docs/katamari-notes.md, "Hot functions"): the hottest guest functions that are
// pure data transforms, whose result can be written exactly from what the generated code does. The tree walkers of
// ranks 3-5 (virtual calls, a scene graph) are left to the localized copies (localized.txt).
//
// Every one reproduces EVERY register its original writes (hand.txt: exact= names all of them), so the guard compares
// everything, and calls the same flush-mode switch at the same point. They decline (the generated copy runs) where
// the generated code's result is not a plain copy: a single-precision signalling NaN (the generated lfs / stfs pair
// widens to double and back, which quiets it on both hosts), a destination ahead of an overlapping source, a range
// that is not one stretch of memory.

// ---------------------------------------------------------------------------------------------------------------------
// katamari-nx (2026-10-30 evening): five more, chosen from the Ryujinx (ARM) profile of the package rc1
// (docs/katamari-notes.md, "Hot functions on ARM").

// ---------------------------------------------------------------------------------------------------------------------
// katamari-nx (2026-10-31): seven more natives, the user's request "hand optimise the top 7 functions of your choice".
// Chosen from the console profile of rc3 (builds/2026-10-31_0030_rc3_dlc_full, handheld clocks, two levels): the
// hottest guest functions that are pure data transforms with no guest call. (The hottest of all either call other
// guest functions, are already natives through their callees, are interlocked reference counts the guard cannot
// compare, or are the movie and audio codecs.) Unlike the first Katamari natives these follow banjo-nx's rule for
// scratch: the volatile registers the original leaves behind are not reproduced (hand.txt names the ones that are),
// so the work is the guest memory, the return value and the host flush mode, which the guard compares as before.

}  // namespace banjo::hand

namespace banjo::hand {

// ---------------------------------------------------------------------------------------------------------------------
// katamari-nx (2026-11-01, the user's request after the rc9 console run: "optimise these two sub_82277E70 and
// sub_822683D0 by hand"). docs/katamari-notes.md, "rc10".

// n_82277E70: left out, its code is the game's own (recompiled) with edits; natives.csv says what it does.

// ---------------------------------------------------------------------------------------------------------------------
// ssasr-nx (2026-11-26, the user: "give every function 0.9ms or over a hand written native"). sub_82468C28, the game's
// per-draw engine constants (1.24 ms a frame on the main thread in rc7's race), copies blocks of them into its constant
// buffer with sixteen calls of this memcpy a draw, and the console's samples put its hottest instructions in them (the
// 128-byte loop: dcbz of the destination line, then each 16-byte vector byte-swapped as it is loaded and again as it
// is stored, a card mark at every store). This native is the copy those calls make, without any of that.
//
// sub_8216F670 - this game's XDK memcpy: r3 = dst, r4 = src, r5 = n (its 32-bit part); returns r3 as it came. Not
// Banjo's sub_82C111C0 (another build of the runtime): this one makes a 176-byte frame (the back chain at r1 - 176, no
// register saves) and copies FORWARD:
//   n < 16:  one doubleword when n >= 8 and src is 8-aligned; then, with src 4-aligned and 4 or more bytes left, the
//            word copier sub_823BEC68 (a byte head to 4-align dst, words, a byte tail) for the bytes down to a multiple
//            of 4; then a byte loop over the rest, which counts down by the word at 0x826603E4 (1 in this image: with
//            anything else the loop would not end where it should, so this DECLINES);
//   n >= 16: stvlx of the head up to 16-byte dst alignment; lvsl of the source's alignment stored to its frame at
//            (r1 - 80) & ~15 (always on this path); 16-byte steps to 128-byte dst alignment; 128-byte blocks (aligned
//            source: dcbz of the next destination line when more than 256 bytes are left; misaligned: sub_82171AE0,
//            dcbz of the next line and vperm); 16-byte steps; stvrx of the tail.
// Facts used: every size and address is the 32-bit part; every store lands in [dst, dst + n) except the two frame
// stores; within each unit the loads precede the stores; a dcbz'd line is in [dst, dst + n) and written whole after it.
// So for a destination that overlaps neither the source nor the frame, and a source that does not overlap the frame,
// the result is the n bytes copied plus the two frame stores. Anything else is DECLINED (the copy runs), as are ranges
// that wrap around 4 GB or leave one view of memory. Reads past src + n (the aligned vector loads) are not repeated:
// they change nothing. Cards: the pages of [dst, dst + n), the pages its stores and dcbz's mark.
// Scratch not reproduced (hand.txt): r4-r12, v0-v9, v50-v63, ctr, cr0, cr6, cr7, xer. r1 ends as it came, r3 too.
namespace n_8216F670 {

constexpr uint32_t kStepVa = 0x826603E4u;

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kGameMemcpy)) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, src = ctx.r4.u32, n = ctx.r5.u32, sp = ctx.r1.u32, frame = sp - 176u;
  if (sp < 176u) [[unlikely]] return false;
  if (n) {
    const uint64_t d = dst, p = src, f = frame, e = sp;
    if (d < p + n && p < d + n) [[unlikely]] return false;  // the ranges overlap
    if (!detail::Straight(dst, n) || !detail::Straight(src, n)) [[unlikely]] return false;
    if ((d < e && f < d + n) || (p < e && f < p + n)) [[unlikely]] return false;  // over the frame
    if (n < 16) {
      // the bytes the byte loop copies: those the doubleword and the word copier leave
      uint32_t at = src, left = n;
      if (left >= 8 && (at & 7u) == 0) {
        at += 8;
        left -= 8;
      }
      if ((at & 3u) == 0 && left >= 4) left &= 3u;
      if (left) {
        uint32_t step;
        std::memcpy(&step, ::banjo::hot::Raw(base, kStepVa), 4);
        if (__builtin_bswap32(step) != 1u) [[unlikely]] return false;
      }
    }
  }
  s.Hand(kGameMemcpy, n);
#if !defined(REX_BACK_CHAIN_ELIDE)
  if (!s.Note(frame, 4)) [[unlikely]] return true;
  {
    const uint32_t chain = __builtin_bswap32(sp);
    std::memcpy(::banjo::hot::Raw(base, frame), &chain, 4);
  }
#endif
  if (n >= 16) {
    // the original's lvsl of the source after the head, stored as it stores it (stvx at r1 + 96 of its frame)
    const uint32_t shifted = src + ((0u - dst) & 0xFu);
    const uint32_t ea = (frame + 96u) & ~0xFu;
    if (!s.Note(ea, 16)) [[unlikely]] return true;
    simde_mm_store_si128((simde__m128i*)::banjo::hot::Raw(base, ea),
                         REX_BSWAP128(simde_mm_load_si128((const simde__m128i*)&VectorShiftTableL[(shifted & 0xFu) * 16])));
  }
  if (n == 0) return true;
  if (!s.Note(dst, n)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, n);
  uint8_t* const to = ::banjo::hot::Raw(base, dst);
  const uint8_t* const from = ::banjo::hot::Raw(base, src);
  if (n <= 64) {
    detail::CopySmall(to, from, n);
  } else if (n <= 128) {
    detail::CopyMedium(to, from, n);
  } else if (n <= 512) {
    // ssasr-nx (2026-11-27, batch 5 H26): 64-byte blocks at a fixed size (inline vector pairs), then the tail, instead of
    // the C library's memcpy (a call and its size dispatch; the race's unnamed 0.6 ms was that function). The ranges
    // do not overlap (tested above), so the bytes are memcpy's.
    uint32_t k = 0;
    for (; k + 64 <= n; k += 64)
      std::memcpy(to + k, from + k, 64);
    if (k < n)
      detail::CopySmall(to + k, from + k, n - k);
  } else {
    std::memcpy(to, from, n);
  }
  return true;
}

}  // namespace n_8216F670

// ---------------------------------------------------------------------------------------------------------------------
// ssasr-nx (2026-11-26, the second batch; the user: "can I have 10 more hand natives before testing on console again on
// the main game thread"). From rc7's console race, the main thread's own game code.

// n_8212EAC0: left out, its code is the game's own (recompiled) with edits; natives.csv says what it does.

// sub_82456D90 - an array of 3x4 transforms inverted (the scene's bones / instances; 0.30 ms a frame on the main thread,
// 0.38 in the heavy windows): r4's +48 = the input (64 bytes each: three rows and a translation), the count at
// [[r4 + 36] + 8], r3's +8 = the output. A leaf; it writes the output only. Per transform (the original's statements,
// in its order, with its macros): the rows' cross products, the determinant (vmsum3fp), its reciprocal estimate and one
// Newton step, the inverse's rows scaled and masked, then the inverted translation. The console's samples sit on that
// one dependent chain (11 of 65 on a single fneg after the Newton step) and on the card checks between the stores.
// The transforms are independent, so here two run side by side (their chains overlap), and the output's cards are
// marked once for its whole range. The same operations on the same values, so the same bits. Taken two at a time only
// when the output is the input (in place) or does not overlap it, both 16-aligned; otherwise DECLINED (the copy runs).
// Registers: none written (the original leaves r5-r10, v0-v13 as scratch: hand.txt exact=r1).

}  // namespace banjo::hand

REX_EXTERN(__imp__sub_82456D90);  // the generated original: the arrays with a NaN in their outputs

namespace banjo::hand {

namespace n_82456D90 {

using V = simde__m128;
using VI = simde__m128i;

[[gnu::always_inline]] inline V LoadV(uint8_t* base, uint32_t ea) {
  return simde_mm_castsi128_ps(REX_BSWAP128(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(ea & ~0xFu))));
}
[[gnu::always_inline]] inline void StoreV(uint8_t* base, uint32_t ea, V v) {
  simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(ea & ~0xFu), REX_BSWAP128(simde_mm_castps_si128(v)));
}
struct Consts {
  V v0, v1, v2, v3, v63;  // the original's names: masks v0, v2, v3; 1.0 (v1); 0 (v63)
};

// vnmsubfp: -(a * b - c), one rounding. On the Switch the shared macro (rex_vnmsubfp_fused_) negates the fused result
// whatever it is, so a NaN the fused multiply-add makes (a degenerate transform: its determinant 0, the reciprocal
// estimate inf, the Newton step inf * 0) comes out negative; the original's compiled code gave the NaN positive (the
// ARM guard, emu_guard_batch2: 0xff against 0x7f), as the 360 does (a NaN result is not negated). So here a NaN lane is
// left as the fused operation gives it; every other lane is the macro's.
[[gnu::always_inline]] inline V Vnmsub(V a, V b, V c) {
#if (defined(__aarch64__) || defined(_M_ARM64)) && defined(REX_VMX_FUSED_MADD)
  const float32x4_t t = vfmaq_f32(vnegq_f32(simde__m128_to_neon_f32(c)), simde__m128_to_neon_f32(a),
                                  simde__m128_to_neon_f32(b));
  const uint32x4_t nan = vmvnq_u32(vceqq_f32(t, t));
  return simde__m128_from_neon_f32(vbslq_f32(nan, t, vnegq_f32(t)));
#else
  return REX_VNMSUBFP(a, b, c);
#endif
}

// One transform: in (4 vectors as loaded) -> out (4 vectors to store), the original's statements.
[[gnu::always_inline]] inline void Invert(const Consts& c, V v61, V v60, V v59, V v46, V out[4]) {
#define SH(v, imm) simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(v), imm))
  const V v8a = SH(v61, 0x78);
  const V v11a = SH(v60, 0x9C);
  const V v9a = SH(v59, 0x9C);
  const V v58 = SH(v60, 0x78);
  const V v57 = SH(v61, 0x9C);
  V v7 = simde_mm_mul_ps(v11a, v8a);
  const V v56 = SH(v59, 0x78);
  V v6 = simde_mm_mul_ps(v9a, v58);
  V v12 = v58;
  V v13 = v57;
  V v10 = v56;
  V v5 = simde_mm_mul_ps(v57, v56);
  v7 = Vnmsub(v13, v12, v7);
  v13 = Vnmsub(v11a, v10, v6);
  v12 = Vnmsub(v9a, v8a, v5);
  v10 = SH(v7, 0xFF);
  v6 = v7;
  const V v4 = SH(v7, 0x55);
  const V v55 = v13;
  v13 = v12;
  V v11 = SH(v12, 0xFF);
  v12 = SH(v12, 0xAA);
  const V v54 = simde_mm_dp_ps(v61, v55, 0xEF);
  V v8 = v55;
  V v9 = SH(v55, 0x55);
  v5 = SH(v55, 0xAA);
#define SEL(m, a, b) simde_mm_castsi128_ps(REX_VSEL(simde_mm_castps_si128(m), simde_mm_castps_si128(a), simde_mm_castps_si128(b)))
  v7 = SEL(c.v2, v10, v8);
  v10 = SEL(c.v2, v4, v9);
  v8 = SEL(c.v2, v6, v5);
  v6 = SEL(c.v3, v7, v11);
  v9 = SEL(c.v3, v10, v13);
  v7 = SEL(c.v3, v8, v12);
  v13 = REX_VREFP(v54);
  v12 = v54;
  v10 = Vnmsub(v13, v12, c.v1);
  v13 = REX_VMADDFP(v10, v13, v13);
  const V v53 = v13;
  const V v52 = simde_mm_mul_ps(v6, v53);
  const V v51 = simde_mm_mul_ps(v7, v53);
  const V v50 = simde_mm_mul_ps(v9, v53);
  out[0] = simde_mm_and_ps(c.v0, v52);
  out[1] = simde_mm_and_ps(c.v0, v51);
  out[2] = simde_mm_and_ps(c.v0, v50);
  const V v45 = simde_mm_sub_ps(c.v63, v46);
  const V v44 = SH(v45, 0xFF);
  v13 = SH(v45, 0xAA);
  v12 = simde_mm_mul_ps(v6, v44);
  v11 = REX_VMADDFP(v7, v13, v12);
  v13 = SH(v45, 0x55);
  v13 = REX_VMADDFP(v9, v13, v11);
  v13 = simde_mm_mul_ps(v13, v53);
  out[3] = SEL(c.v0, c.v1, v13);
#undef SEL
#undef SH
}

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kInverseArray)) [[unlikely]] return false;
  const uint32_t n = REX_LOAD_D_U32(REX_LOAD_D_U32(ctx.r4.u32, 36), 8);
  if (n == 0) return true;  // the original's beqlr: nothing written
  const uint32_t out = REX_LOAD_D_U32(ctx.r3.u32, 8), in = REX_LOAD_D_U32(ctx.r4.u32, 48);
  const uint64_t bytes = uint64_t(n) * 64u;
  if (n > 0x100000u || ((out | in) & 0xFu) != 0 || !detail::Straight(out, uint32_t(bytes)) ||
      !detail::Straight(in, uint32_t(bytes)))
    [[unlikely]] return false;
  if (out != in && uint64_t(out) < uint64_t(in) + bytes && uint64_t(in) < uint64_t(out) + bytes) [[unlikely]]
    return false;
  s.Hand(kInverseArray, n);
  // the loop's constants, as the original makes them before it. Through an empty asm, as tools/ssasr_native_gen.py's
  // "opaque" does: the original holds them in the context, where the compiler cannot fold arithmetic with them (with a
  // known 1.0 or 0 it may, and on the Switch such folds gave the copy of this function a NaN of the other sign).
  VI ones = simde_mm_set1_epi32(1);
  VI zeros = simde_mm_set1_epi32(0);
  __asm__ volatile("" : "+m"(ones));
  __asm__ volatile("" : "+m"(zeros));
  Consts c;
  c.v63 = simde_mm_castsi128_ps(zeros);
  c.v1 = rex::ppc::simde_mm_cvtepu32_ps_(ones);
  const V v62 = LoadV(base, 0x828B0000u + 14448u);
  c.v3 = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(v62), 0xF7));
  c.v2 = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(v62), 0x7F));
  c.v0 = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(v62), 0x57));
  ctx.fpscr.enableFlushMode();
  // Every output first, into a buffer: a NaN's sign is the one thing two compiles of the same statements may give
  // differently (the operands of a commutative multiply in another order, a negation fused or not: the ARM guard found
  // this function's copy, and the first form of this native, giving a degenerate transform's NaN the other sign). So the
  // outputs are stored only when none is a NaN (then every bit is the IEEE result, the original's); with a NaN anywhere,
  // nothing is stored and the generated original runs for the whole array (what rc8 ran for it).
  constexpr uint32_t kMax = 128;
  if (n > kMax) {
    if (s.Open()) return true;
    __imp__sub_82456D90(ctx, base);
    return true;
  }
  alignas(16) V res[4 * kMax];
  simde__m128 bad = simde_mm_setzero_ps();
  uint32_t i = 0;
  for (; i + 2 <= n; i += 2) {
    const uint32_t a = in + 64u * i, b = a + 64u;
    const V a0 = LoadV(base, a), a2 = LoadV(base, a + 32), a1 = LoadV(base, a + 16), a3 = LoadV(base, a + 48);
    const V b0 = LoadV(base, b), b2 = LoadV(base, b + 32), b1 = LoadV(base, b + 16), b3 = LoadV(base, b + 48);
    Invert(c, a0, a2, a1, a3, &res[4 * i]);
    Invert(c, b0, b2, b1, b3, &res[4 * i + 4]);
  }
  if (i < n) {
    const uint32_t a = in + 64u * i;
    const V a0 = LoadV(base, a), a2 = LoadV(base, a + 32), a1 = LoadV(base, a + 16), a3 = LoadV(base, a + 48);
    Invert(c, a0, a2, a1, a3, &res[4 * i]);
  }
#if !defined(REX_SSASR_NAN_SIGN_FREE)
  // ssasr-nx (2026-11-26, SSASR_NON_EXACT): with REX_SSASR_NAN_SIGN_FREE a NaN keeps whatever sign this computation
  // gives it (the only difference the guards found), and the original no longer runs for those arrays.
  for (uint32_t k = 0; k < 4 * n; ++k) bad = simde_mm_or_ps(bad, simde_mm_cmpunord_ps(res[k], res[k]));
  if (simde_mm_movemask_ps(bad) != 0) {
    if (s.Open()) return true;
    __imp__sub_82456D90(ctx, base);
    return true;
  }
#else
  (void)bad;
#endif
  if (!s.Note(out, uint32_t(bytes))) [[unlikely]] return true;
  for (uint32_t k = 0; k < 4 * n; ++k) StoreV(base, out + 16u * k, res[k]);
  ::banjo::hot::Card(base, out, uint32_t(bytes));
  return true;
}

}  // namespace n_82456D90

}  // namespace banjo::hand

// ssasr-nx (2026-11-26, the user: "give every function 0.9ms or over a hand written native"): the game's reverb,
// sub_8237BE40 (6.45 ms a frame on the console's audio thread in rc7's race), made by tools/ssasr_reverb_native.py
// from its copy's text: its loop with the object's fields and the frame's slots as locals (key ssasr_hand_reverb).
// Both headers are the copies' own game code with their loops changed, so they are generated (app/generated/hot,
// post_codegen.py writes them after the copies) and never committed.
#include "hot/ssasr_reverb.h"
// ssasr-nx (2026-11-26): the trail vertex writer, sub_8262A918 (1.14 ms a frame on the main thread in rc7's race),
// made by tools/ssasr_trail_native.py from its copy's text (key ssasr_hand_trail).
#include "hot/ssasr_trail.h"
// ssasr-nx (2026-11-26, the second batch): the natives tools/ssasr_native_gen.py makes from their copies
// (app/src/cpu/hot/ssasr_natives.txt), each its own key. Generated with the copies (post_codegen.py).
#if __has_include("hot/ssasr_natives_all.h")
#include "hot/ssasr_natives_all.h"
#endif

// ssasr-nx (2026-11-30): the memo natives (cpu/ssasr_memo.h).
#include <type_traits>
#include "cpu/ssasr_memo_hook.h"

namespace banjo::hand {

// ssasr-nx (2026-11-30, the user: "work on all the new stuff we are missing"): the material set-up's memo native
// (cpu/ssasr_memo.h; cpu/ssasr_memo_sites.cpp, ssasr_memo_material: off by default). In the production store policy
// only: the guard's and the counting forms decline (the copy runs as before, and the guard compares it with the
// original). A call whose key the memo has seen is answered from what that call did; one it has not is run here as its
// copy with the Recording policy (every store of its own tree noted), and what it did is kept (or, in verify mode,
// compared with the cached answer).
namespace n_8246AC00 {
template <class C, class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if constexpr (!std::is_same_v<S, ::banjo::hot::Fast>) {
    return false;
  } else {
    ::ssasr::memo::Site* site = ::ssasr::memo::MaterialSiteOrNull();
    if (!site) [[likely]] return false;
    switch (::ssasr::memo::Front(site, ctx, base)) {
      case 0:  // answered from the cache
        return true;
      case 1: {  // recorded: the copy runs with every store of its tree noted
        ::ssasr::memo::Recording rs;
        C::sub_8246AC00(ctx, base, rs);
        ::ssasr::memo::Back(site, ctx);
        return true;
      }
      default:
        break;
    }
    return false;
  }
}
}  // namespace n_8246AC00

}  // namespace banjo::hand
