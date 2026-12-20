// From pgr3-nx's app/src/cpu/hot/pgr3_hand_main.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
// pgr3-nx (2026-12-02): hand-written natives of the Main XThread. The rules: pgr3_hand_common.h. Included inside
// `namespace banjo::hand` at the end of banjo_hand_natives.h; no #include lines.
//
// Notes, the profile evidence and the functions NOT written: docs/pgr3-natives-worker-main.md. hand.txt lines:
// hand_worker_main.draft.txt.

// ---------------------------------------------------------------------------------------------------------------------
// The helpers both of this batch's headers use (pgr3_hand_main.h and pgr3_hand_worker.h; whichever is read first
// defines them). Guest stores here are the generated code's: recorded first (the guard's logged form; false = the run
// is over, the native returns true at once), big-endian, and the heap ones mark their store cards (the stack ones do
// not, as the generated code's REX_STORE_D_* without _C).
// ---------------------------------------------------------------------------------------------------------------------
#ifndef PGR3_WM_HELPERS
#define PGR3_WM_HELPERS
namespace pgr3wm {

template <class S>
[[gnu::always_inline]] inline bool W32(S& s, uint8_t* base, uint32_t a, uint32_t v) {  // stack word
  if (!s.Note(a, 4)) [[unlikely]] return false;
  const uint32_t b = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &b, 4);
  return true;
}
template <class S>
[[gnu::always_inline]] inline bool W32C(S& s, uint8_t* base, uint32_t a, uint32_t v) {  // heap word, carded
  if (!W32(s, base, a, v)) [[unlikely]] return false;
  ::banjo::hot::Card(base, a, 4);
  return true;
}
template <class S>
[[gnu::always_inline]] inline bool W8C(S& s, uint8_t* base, uint32_t a, uint32_t v) {  // heap byte, carded
  if (!s.Note(a, 1)) [[unlikely]] return false;
  *::banjo::hot::Raw(base, a) = uint8_t(v);
  ::banjo::hot::Card(base, a, 1);
  return true;
}
template <class S>
[[gnu::always_inline]] inline bool W64(S& s, uint8_t* base, uint32_t a, uint64_t v) {  // stack doubleword
  if (!s.Note(a, 8)) [[unlikely]] return false;
  const uint64_t b = __builtin_bswap64(v);
  std::memcpy(::banjo::hot::Raw(base, a), &b, 8);
  return true;
}
// n bytes already in guest order (the caller checked detail::Straight(a, n)).
template <class S>
[[gnu::always_inline]] inline bool WBytes(S& s, uint8_t* base, uint32_t a, const void* p, uint32_t n) {
  if (!s.Note(a, n)) [[unlikely]] return false;
  std::memcpy(::banjo::hot::Raw(base, a), p, n);
  return true;
}
// [a, a + n) and [b, b + m) share a byte (64-bit ends: a range may run past 4 GB here, the callers check Straight).
[[gnu::always_inline]] inline bool Overlap(uint64_t a, uint64_t n, uint64_t b, uint64_t m) {
  return n != 0 && m != 0 && a < b + m && b < a + n;
}
// A vector register as the generated code holds it (REX layout: u32[3] = guest element 0) from four guest words.
[[gnu::always_inline]] inline void SetV(PPCVRegister& v, uint32_t e0, uint32_t e1, uint32_t e2, uint32_t e3) {
  v.u32[3] = e0;
  v.u32[2] = e1;
  v.u32[1] = e2;
  v.u32[0] = e3;
}
inline constexpr uint32_t kSign = 0x80000000u;

}  // namespace pgr3wm
#endif  // PGR3_WM_HELPERS

// ---------------------------------------------------------------------------------------------------------------------
// sub_82233B40 - the scene's frustum cull (Main XThread). r3 = the scene. 1048 bytes: 261 instructions, its member
// sub_82157558 (the six planes of the camera's matrix, normalised) and the save / restore of v114-v127.
//
// What it does: builds the six planes on its stack (sub_82157558 into r1+128..r1+223), keeps them (v127..v122) and
// their -|p| (v120..v115), then walks two lists of 48-byte entries (centre at +0, half extents at +16, a pointer at
// +32): for each entry, per plane i, d_i = vmsum4fp(plane_i, centre) and r_i = vmsum3fp(-|plane_i|, extents); the
// entry is outside when some r_i > d_i (vcmpgtfp). Visible entries of the first list go to sub_822499D0 (r3 = scene,
// r4 = entry+32's pointer p, r5 = p + 12, r6 = p + 28 or 0 by the halfword at p+38, r7 = the halfword at *(p+44)),
// of the second (only when the byte at 0x82784854 is set and the word at 0x82784700 is not 1) to sub_82233180
// (r3 = scene + 1688, r4 = r1 + 112 with the pointer stored at r1+116); the second list has a 7th test, the entry
// is also dropped when vmsum4fp(centre, v114) > the extents' w, v114 = (f5, f6, f7, f8): the camera matrix's last
// column times 1024 / (float(view word +8) * scale0 * scale1), stored at r1+96..r1+115 and read back with lvlx.
//
// Console (con4_stereo, race, Main XThread): 213 of 3840 thread samples, 1.7 % of a core in the report below 20 fps,
// the hottest game function of the thread: ~190 of them in the two loops' vmsum4fp / vmsum3fp, each one fmul (+ and)
// + two faddp on the A57 (simde_mm_dp_ps: 12 per entry, 13 in the second list), the vrlimi128 blends (mov v.s[]) and
// zip2s that put the six results into two vectors, and the vcmpeqfp128. record of the mask.
// What the native removes: the per-entry dot products are computed four planes at a time, transposed: d for planes
// 0-3 is (pd*cw + pc*cz) + (pb*cy + pa*cx) with p? the planes' components by lane, which is exactly the sum order of
// the dot-product form ((lane0 + lane1) + (lane2 + lane3) of the host lanes = (w + z) + (y + x)), the same products
// (plane operand first) and the same adds (first operand first); r likewise with the masked lane's +0 kept as the
// first operand of its add. Planes 4 and 5 fill a second vector (4, 5, 4, 4 as the original's blend leaves them;
// the 7th test in its lane 3 in the second list). No blends, no per-entry dot-product reductions: about a third of
// the original's A57 instructions an entry.
// Exactness: every guest byte: the 14 vector saves (carded, as __savevmx_114's), the back chain (REX_CHAIN_STORE),
// r25 at r1+532, the members' stores (sub_82157558 runs as its copy), the doubleword at r1+112 and the four floats at
// r1+96..r1+112, r1+116 per visible entry of the second list; the flush mode switched where the original switches it
// (on at every entry, off after the first list); the scalar part with the generated code's macros (REX_FMULS,
// REX_FDIVS, REX_LOAD_D_F32, REX_RO_U32). Registers left as the original leaves them: r1, r3, r12, f0, f5-f13,
// v114-v127 (reloaded from the save area as __restvmx_114 does); f1-f4 and the rest of the callees' outputs are the
// callees' own. NOT reproduced (hand.txt leaves them out, the guard skips them): r5-r10 and v0-v13, the last entry's
// scratch (r4 and r11 are dead at the exit by LiveOut anyway); the one caller (sub_8224D7xx) writes all of them
// before reading them. Calls: the working v114/v115-v127 are put in the context before the first call of each list
// (the callees' non-volatile saves then store what the original's would), the callee is trusted to keep them (the
// ABI's non-volatile VMX registers; the copy reloads them after each call, this keeps its own).
// Declines: none (any input runs; a stop of the guard's logged form ends it at that store).
namespace n_82233B40 {

inline constexpr uint32_t kMatrix = 0x82545610u;  // r28: lis r11,-32172; addi r28,r11,22032
inline constexpr uint32_t kView = 0x8254550Cu;
inline constexpr uint32_t kScale1 = 0x825455D0u;
inline constexpr uint32_t kFlag = 0x82784854u;
inline constexpr uint32_t kMode = 0x82784700u;

// (end - begin) / 48 as the original divides: mulhw by 0x2AAAAAAB, srawi 3, plus the sign bit.
[[gnu::always_inline]] inline int32_t Div48(uint32_t diff) {
  const int32_t hi = int32_t((int64_t(int32_t(diff)) * int64_t(0x2AAAAAAB)) >> 32);
  const int32_t q = hi >> 3;
  return int32_t(uint32_t(q) + (uint32_t(q) >> 31));
}

// The six planes' words (PPC element order) as loaded by the original's lvx128 from r1+128..r1+223.
struct Planes {
  uint32_t w[6][4];
#if defined(__aarch64__)
  float32x4_t pa, pb, pc, pd, na, nb, nc;  // planes 0-3, one plane a lane: components a, b, c, d; -|a|, -|b|, -|c|
  float32x4_t qa, qb, qc, qd, ma, mb, mc;  // planes 4, 5, 4, 4 likewise (the blend's lanes)
#endif
};

#if defined(__aarch64__)
// Component k of planes i0..i3, one plane a lane; orr = the sign bit for -|p| ((p & ~sign) ^ sign: the original's
// vandc128 then vxor128 with the sign mask).
[[gnu::always_inline]] inline float32x4_t Col(const Planes& f, int i0, int i1, int i2, int i3, int k, uint32_t orr) {
  const uint32_t t[4] = {f.w[i0][k] | orr, f.w[i1][k] | orr, f.w[i2][k] | orr, f.w[i3][k] | orr};
  return vreinterpretq_f32_u32(vld1q_u32(t));
}
#endif

[[gnu::always_inline]] inline void LoadPlanes(uint8_t* base, uint32_t sp1, Planes& f) {
  for (uint32_t k = 0; k < 6; ++k) {
    const uint32_t ea = (sp1 + 128u + 16u * k) & ~15u;  // lvx128 v(127-k),r0,r(1+128+16k)
    for (uint32_t j = 0; j < 4; ++j) f.w[k][j] = pgr3::LdW(base, ea + 4u * j);
  }
#if defined(__aarch64__)
  using pgr3wm::kSign;
  f.pa = Col(f, 0, 1, 2, 3, 0, 0);
  f.pb = Col(f, 0, 1, 2, 3, 1, 0);
  f.pc = Col(f, 0, 1, 2, 3, 2, 0);
  f.pd = Col(f, 0, 1, 2, 3, 3, 0);
  f.na = Col(f, 0, 1, 2, 3, 0, kSign);
  f.nb = Col(f, 0, 1, 2, 3, 1, kSign);
  f.nc = Col(f, 0, 1, 2, 3, 2, kSign);
  f.qa = Col(f, 4, 5, 4, 4, 0, 0);
  f.qb = Col(f, 4, 5, 4, 4, 1, 0);
  f.qc = Col(f, 4, 5, 4, 4, 2, 0);
  f.qd = Col(f, 4, 5, 4, 4, 3, 0);
  f.ma = Col(f, 4, 5, 4, 4, 0, kSign);
  f.mb = Col(f, 4, 5, 4, 4, 1, kSign);
  f.mc = Col(f, 4, 5, 4, 4, 2, kSign);
#endif
}

// The working v115-v127 (and v121 = 0) in the context, as the copy hands them to a callee.
[[gnu::always_inline]] inline void PutPlanes(PPCContext& ctx, const Planes& f) {
  using pgr3wm::kSign;
  using pgr3wm::SetV;
  PPCVRegister* const p[6] = {&ctx.v127, &ctx.v126, &ctx.v125, &ctx.v124, &ctx.v123, &ctx.v122};
  PPCVRegister* const n[6] = {&ctx.v120, &ctx.v119, &ctx.v118, &ctx.v117, &ctx.v116, &ctx.v115};
  for (int k = 0; k < 6; ++k) {
    SetV(*p[k], f.w[k][0], f.w[k][1], f.w[k][2], f.w[k][3]);
    SetV(*n[k], f.w[k][0] | kSign, f.w[k][1] | kSign, f.w[k][2] | kSign, f.w[k][3] | kSign);
  }
  SetV(ctx.v121, 0, 0, 0, 0);
}

// true: the entry is dropped (some lane of the original's two vcmpgtfp masks is set). c, e: the guest vectors at
// entry & ~15 and (entry + 16) & ~15. s7 / sw: the second list's 7th test (v114), else null.
[[gnu::always_inline]] inline bool Outside(const Planes& f, uint8_t* base, uint32_t ec, uint32_t ee,
                                           const uint32_t* s7) {
#if defined(__aarch64__)
  const float32x4_t c = pgr3::Ld4(::banjo::hot::Raw(base, ec));
  const float32x4_t e = pgr3::Ld4(::banjo::hot::Raw(base, ee));
  const float32x4_t cx = vdupq_laneq_f32(c, 0), cy = vdupq_laneq_f32(c, 1), cz = vdupq_laneq_f32(c, 2),
                    cw = vdupq_laneq_f32(c, 3);
  const float32x4_t ex = vdupq_laneq_f32(e, 0), ey = vdupq_laneq_f32(e, 1), ez = vdupq_laneq_f32(e, 2);
  const float32x4_t zero = vdupq_n_f32(0.0f);
  // vmsum4fp128 (plane, centre): (d*cw + c*cz) + (b*cy + a*cx); vmsum3fp128 (-|plane|, extents): (+0 + c*ez) +
  // (b*ey + a*ex). Plane operand first in every product, the first operand first in every add.
  const float32x4_t d = vaddq_f32(vaddq_f32(vmulq_f32(f.pd, cw), vmulq_f32(f.pc, cz)),
                                  vaddq_f32(vmulq_f32(f.pb, cy), vmulq_f32(f.pa, cx)));
  const float32x4_t r = vaddq_f32(vaddq_f32(zero, vmulq_f32(f.nc, ez)),
                                  vaddq_f32(vmulq_f32(f.nb, ey), vmulq_f32(f.na, ex)));
  float32x4_t d2 = vaddq_f32(vaddq_f32(vmulq_f32(f.qd, cw), vmulq_f32(f.qc, cz)),
                             vaddq_f32(vmulq_f32(f.qb, cy), vmulq_f32(f.qa, cx)));
  float32x4_t r2 = vaddq_f32(vaddq_f32(zero, vmulq_f32(f.mc, ez)),
                             vaddq_f32(vmulq_f32(f.mb, ey), vmulq_f32(f.ma, ex)));
  if (s7) {
    // vmsum4fp128 v0,v0,v114 (centre first): (cw*s3 + cz*s2) + (cy*s1 + cx*s0), into lane 3 against e.w
    // (vrlimi128 v7,v0,1,1 / vrlimi128 v10,v13,1,0).
    const float32x4_t sv = vreinterpretq_f32_u32(vld1q_u32(s7));
    const float32x4_t pr = vmulq_f32(c, sv);
    const float32x4_t rv = vrev64q_f32(vextq_f32(pr, pr, 2));  // w, z, y, x
    const float32x4_t h = vpaddq_f32(rv, rv);                   // w + z, y + x
    const float32x4_t sum = vpaddq_f32(h, h);                    // (w + z) + (y + x)
    r2 = vcopyq_laneq_f32(r2, 3, sum, 0);
    d2 = vcopyq_laneq_f32(d2, 3, e, 3);
  }
  const uint32x4_t m = vorrq_u32(vcgtq_f32(r, d), vcgtq_f32(r2, d2));
  return vmaxvq_u32(m) != 0;
#else
  float c[4], e[4];
  for (int j = 0; j < 4; ++j) {
    c[j] = pgr3::Bits(pgr3::LdW(base, ec + 4u * j));
    e[j] = pgr3::Bits(pgr3::LdW(base, ee + 4u * j));
  }
  bool out = false;
  for (int i = 0; i < 6; ++i) {
    const float pa = pgr3::Bits(f.w[i][0]), pb = pgr3::Bits(f.w[i][1]), pc = pgr3::Bits(f.w[i][2]),
                pd = pgr3::Bits(f.w[i][3]);
    const float na = pgr3::Bits(f.w[i][0] | pgr3wm::kSign), nb = pgr3::Bits(f.w[i][1] | pgr3wm::kSign),
                nc = pgr3::Bits(f.w[i][2] | pgr3wm::kSign);
    const float m3 = pd * c[3];
    const float m2 = pc * c[2];
    const float m1 = pb * c[1];
    const float m0 = pa * c[0];
    const float d = (m3 + m2) + (m1 + m0);
    const float k2 = nc * e[2];
    const float k1 = nb * e[1];
    const float k0 = na * e[0];
    const float r = (0.0f + k2) + (k1 + k0);
    out |= r > d;
  }
  if (s7) {
    const float m3 = c[3] * pgr3::Bits(s7[3]);
    const float m2 = c[2] * pgr3::Bits(s7[2]);
    const float m1 = c[1] * pgr3::Bits(s7[1]);
    const float m0 = c[0] * pgr3::Bits(s7[0]);
    const float sum = (m3 + m2) + (m1 + m0);
    out |= sum > e[3];
  }
  return out;
#endif
}

template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kN82233B40)) [[unlikely]] return false;
  using pgr3::LdB;
  using pgr3::LdH;
  using pgr3::LdW;
  const uint64_t r25 = ctx.r3.u64;
  const uint32_t sp0 = ctx.r1.u32;
  const uint32_t save = sp0 - 64u;    // r12 of __savevmx_114 / __restvmx_114
  const uint32_t sp1 = sp0 - 512u;
  s.Hand(kN82233B40, 1);

  // __savevmx_114: v114..v127 at (r12 - 224 + 16 k) & ~15, carded as the member's stores are.
  {
    PPCVRegister* const v[14] = {&ctx.v114, &ctx.v115, &ctx.v116, &ctx.v117, &ctx.v118, &ctx.v119, &ctx.v120,
                                 &ctx.v121, &ctx.v122, &ctx.v123, &ctx.v124, &ctx.v125, &ctx.v126, &ctx.v127};
    for (uint32_t k = 0; k < 14; ++k) {
      const uint32_t ea = (save - 224u + 16u * k) & ~15u;
      if (!s.Note(ea, 16)) [[unlikely]] return true;
      ::banjo::hot::Card(base, ea, 16);
      simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(ea),
                           REX_BSWAP128(simde_mm_load_si128((simde__m128i*)v[k]->u8)));
    }
  }
  bool chained = true;
  REX_CHAIN_STORE(chained = pgr3wm::W32(s, base, sp1, sp0));  // the back chain (stwu), unless the build elides it
  if (!chained) [[unlikely]] return true;
  ctx.r1.u32 = sp1;
  if (!pgr3wm::W32(s, base, sp1 + 532u, uint32_t(r25))) [[unlikely]] return true;

  // sub_82157558 (its copy): the planes at r1+128.
  ctx.r3.s64 = ctx.r1.s64 + 128;
  ctx.r4.s64 = int64_t(-2108424192) + 22032;  // r28
  C::sub_82157558(ctx, base, s);
  if (s.Stopped()) return true;

  Planes f;
  LoadPlanes(base, sp1, f);
  bool put = false;  // the working v114-v127 in the context (before the first call)

  // The first list: r29 = scene + 56 * (word at scene + 36908) + 36796; entries [*(r29+4), *(r29+8)).
  const uint32_t idx = LdW(base, uint32_t(r25) + 36908u);
  const uint32_t r29 = uint32_t(uint64_t(idx) * 56u + r25 + 36796u);
  {
    const uint32_t b1 = LdW(base, r29 + 4u);
    if (b1 != 0) {
      const int32_t n1 = Div48(LdW(base, r29 + 8u) - b1);
      if (n1 != 0) {
        pgr3::Prefetch(base, b1);
        pgr3::Prefetch(base, b1 + 128u);
        pgr3::Prefetch(base, b1 + 256u);
        pgr3::Prefetch(base, b1 + 384u);
        for (int32_t i = 0; i < n1; ++i) {
          pgr3::Prefetch(base, b1 + 48u * uint32_t(i) + 512u);
          const uint32_t obj = LdW(base, r29 + 4u) + 48u * uint32_t(i);  // the list is reloaded every entry
          ctx.fpscr.enableFlushMode();
          if (Outside(f, base, obj & ~15u, (obj + 16u) & ~15u, nullptr)) continue;
          const uint32_t p = LdW(base, obj + 32u);
          uint64_t r6 = 0;
          const uint32_t h38 = LdH(base, p + 38u);
          if (int32_t(int16_t(h38)) > -1) r6 = uint64_t(p) + 28u;
          const uint32_t q = LdW(base, p + 44u);
          if (!put) {
            PutPlanes(ctx, f);
            put = true;
          }
          ctx.r1.u32 = sp1;
          ctx.r3.u64 = r25;
          ctx.r4.u64 = p;
          ctx.r5.u64 = uint64_t(p) + 12u;
          ctx.r6.u64 = r6;
          ctx.r7.u64 = LdH(base, q);
          ctx.r8.u64 = h38;
          C::sub_822499D0(ctx, base, s);
          if (s.Stopped()) return true;
        }
      }
    }
  }

  // 0x82233D58: sub_82252D08 (r3 = 0x8278C460), the 7th test's vector.
  const uint32_t view = LdW(base, kView);
  const uint32_t r31 = LdW(base, view + 8u);
  ctx.r3.s64 = int64_t(-2105999360) + -15264;
  const int64_t r10 = int64_t(int32_t(r31));  // extsw
  ctx.fpscr.disableFlushMode();
  double f0 = double(REX_LOAD_D_F32(ctx.r3.u32, 0));
  const uint32_t b2 = LdW(base, r29 + 20u);
  if (!pgr3wm::W64(s, base, sp1 + 112u, uint64_t(r10))) [[unlikely]] return true;
  PPCRegister f5, f6, f7, f8, f9, f10, f11, f12, f13;
  f13.u64 = uint64_t(r10);
  f12.f64 = double(f13.s64);  // fcfid
  f13.f64 = double(REX_LOAD_D_F32(kMatrix, 60));
  f11.f64 = double(float(f12.f64));  // frsp
  f10.f64 = REX_FMULS(f11.f64, f0);
  f0 = double(REX_LOAD_D_F32(kScale1, 0));
  f9.f64 = REX_FMULS(f10.f64, f0);
  {
    PPCRegister temp;
    temp.u32 = REX_RO_U32(0x82010F74, 0x44800000);
    f0 = double(temp.f32);
  }
  f0 = REX_FDIVS(f0, f9.f64);
  f8.f64 = REX_FMULS(f0, f13.f64);
  f13.f64 = double(REX_LOAD_D_F32(kMatrix, 44));
  f7.f64 = REX_FMULS(f0, f13.f64);
  f13.f64 = double(REX_LOAD_D_F32(kMatrix, 28));
  f6.f64 = REX_FMULS(f0, f13.f64);
  f13.f64 = double(REX_LOAD_D_F32(kMatrix, 12));
  f5.f64 = REX_FMULS(f0, f13.f64);
  const uint32_t w8 = pgr3::Word(float(f8.f64)), w7 = pgr3::Word(float(f7.f64)), w6 = pgr3::Word(float(f6.f64)),
                 w5 = pgr3::Word(float(f5.f64));
  if (!pgr3wm::W32(s, base, sp1 + 96u, w8)) [[unlikely]] return true;
  if (!pgr3wm::W32(s, base, sp1 + 100u, w7)) [[unlikely]] return true;
  if (!pgr3wm::W32(s, base, sp1 + 104u, w6)) [[unlikely]] return true;
  if (!pgr3wm::W32(s, base, sp1 + 112u, w5)) [[unlikely]] return true;
  ctx.f5 = f5;
  ctx.f6 = f6;
  ctx.f7 = f7;
  ctx.f8 = f8;
  ctx.f9 = f9;
  ctx.f10 = f10;
  ctx.f11 = f11;
  ctx.f12 = f12;
  ctx.f13 = f13;
  // v114 = (f5, f6, f7, f8): the lvlx / vrlimi128 of r1+112, +104, +100, +96 read back those four words.
  const uint32_t s7[4] = {w5, w6, w7, w8};

  if (b2 != 0) {
    const int32_t n2 = Div48(LdW(base, r29 + 24u) - b2);
    if (n2 != 0) {
      const uint32_t flag = LdB(base, kFlag);
      ctx.r3.u64 = flag;
      if (flag != 0 && int32_t(LdW(base, kMode)) != 1) {
        const uint32_t b2p = LdW(base, r29 + 20u);  // reloaded for the prefetches (r31)
        pgr3::Prefetch(base, b2p);
        pgr3::Prefetch(base, b2p + 128u);
        pgr3::Prefetch(base, b2p + 256u);
        pgr3::Prefetch(base, b2p + 384u);
        for (int32_t i = 0; i < n2; ++i) {
          pgr3::Prefetch(base, b2p + 48u * uint32_t(i) + 512u);
          const uint32_t obj = LdW(base, r29 + 20u) + 48u * uint32_t(i);
          ctx.fpscr.enableFlushMode();
          if (Outside(f, base, obj & ~15u, (obj + 16u) & ~15u, s7)) continue;
          const uint32_t q = LdW(base, obj + 32u);
          if (!pgr3wm::W32(s, base, sp1 + 116u, q)) [[unlikely]] return true;
          if (!put) {
            PutPlanes(ctx, f);
            put = true;
          }
          pgr3wm::SetV(ctx.v114, w5, w6, w7, w8);
          ctx.r1.u32 = sp1;
          ctx.r3.s64 = int64_t(r25) + 1688;
          ctx.r4.s64 = ctx.r1.s64 + 112;
          C::sub_82233180(ctx, base, s);
          if (s.Stopped()) return true;
        }
      }
    }
  }

  // __restvmx_114 and the return: v114..v127 from the save area, r1 back.
  ctx.r1.u32 = sp0;
  {
    PPCVRegister* const v[14] = {&ctx.v114, &ctx.v115, &ctx.v116, &ctx.v117, &ctx.v118, &ctx.v119, &ctx.v120,
                                 &ctx.v121, &ctx.v122, &ctx.v123, &ctx.v124, &ctx.v125, &ctx.v126, &ctx.v127};
    for (uint32_t k = 0; k < 14; ++k) {
      const uint32_t ea = (save - 224u + 16u * k) & ~15u;
      simde_mm_store_si128((simde__m128i*)v[k]->u8,
                           REX_BSWAP128(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(ea))));
    }
  }
  return true;
}

}  // namespace n_82233B40
