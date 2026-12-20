// From pgr3-nx's app/src/cpu/hot/pgr3_hand_worker.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
// pgr3-nx (2026-12-02): hand-written natives of the game's worker threads (the animation worker XT@822819E8; the
// loader XT@82252AB0 and the worker XT@8228E150 have none, see below). The rules: pgr3_hand_common.h. Included inside
// `namespace banjo::hand` at the end of banjo_hand_natives.h; no #include lines.
//
// Notes, the profile evidence and the functions NOT written (sub_821B12D0, the LZX decoder of the two XT@82252AB0
// threads: not a wait loop; sub_8226E568, sub_82282810, sub_823BBE18, sub_823BB6E0): docs/pgr3-natives-worker-main.md.
// hand.txt lines: hand_worker_main.draft.txt. sub_8227D090 (the skin palette) followed in a second step (the end of
// this file).

// ---------------------------------------------------------------------------------------------------------------------
// sub_8227BE80 - the skeleton's hierarchy pass (XT@822819E8, the animation worker; a leaf, 287 instructions).
// r3 = the pose: +0 the skeleton (int8 parent index of bone i at +4+i; with +884 set, a scale vector at +80+28i),
// +4 the local records, +16 the global records (28 bytes a bone: a rotation quaternion, then a translation);
// r4 = the first bone (0: bone 0's record is copied as it is, lfs/stfs word by word, and the pass starts at 1),
// r5 = the last bone (inclusive). For each bone, with L its local record and P its parent's global record:
//   q = L.q (x) P.q                 four vmsum4fp128 of sign-flipped lanes of L.q with permutations of P.q;
//   t = rot(P.q, lt) + P.t          eight more: R = P.q (x) (lt, 0), then R (x) conj-like P.q, plus P.t;
// lt = L.t, or with +884 set L.t * rsqrte(|L.t|^2) * |S| (|S| = |S|^2 * rsqrte(|S|^2), 0 when |S|^2 is 0).
// Stores: q with stvlx/stvrx at G (16 bytes), t with three stvewx at G+16 (word-aligned), the loop's pointers and
// counter in the red zone (r1-80..r1-48), r3/r5/r4 at r1+20/+36/+28, eight zero bytes at r1-8 (the local r31).
//
// Console (con4_stereo, race, XT@822819E8): 45 of its 758 samples (1.7 % of a core), a member of the sub_8227D090
// copy; flat over the twelve vmsum4fp128 a bone (fmul + two faddp + the vrlimi128/vmrghw lane moves around them), the
// stvlx/stvrx and stvewx stores with a card check each, the pointers and the counter stored and reloaded through the
// red zone every bone.
// What the native removes: each group of four vmsum4fp128 is one transposed product: lane j of the result is
// ((a3*b3 + a2*b2) + (a1*b1 + a0*b0)) with a_k lane k of the left quaternion (its sign flipped where the original's
// vxor / vrlimi128 flip it) and b_k the original's permutation of the right one: the same products (left operand
// first), the same sums in the same order as the dot-product form, 4 fmul + 3 fadd instead of 4 x (fmul + 2 faddp)
// and the merges (the expressions were taken from the listing by a symbolic trace, both paths, and compared lane by
// lane: docs/pgr3-natives-worker-main.md); q and t leave as two 16-byte stores (28 bytes, one card range); the red
// zone is written once, with the last bone's values; the rsqrte estimates are the generated code's REX_VRSQRTEFP.
// Exactness: every byte the original writes (bone 0's words with rex::ppc::QuietSingleBits, the red zone's final
// values, the 8 zero bytes under REX_DEAD_SAVE); registers r3-r10 and f8-f13 as the original leaves them (hand.txt
// exact=); NOT reproduced: v0-v13, the last bone's vector scratch (both callers, sub_8227C300's two sites, write them
// before reading them; LiveOut keeps them only because it cannot prove that). v28-v31 are the generated code's locals.
// Declines (nothing written yet): the global records not 4-aligned (stvewx), a first bone < 0 or more than 65536
// bones or the last at INT32_MAX (the original's counter would wrap), a record range that wraps 4 GB or crosses the
// physical view, a record range on the stack slots r1-80..r1+40, the global records over the pose's +0..+20 or +884.
namespace n_8227BE80 {

// The sign-flip lanes of a_k for the three products (bit j: lane j flipped), k = 0..3; b_k = the right operand
// reversed (k = 0), halves swapped (1), pairs swapped (2), as it is (3).
inline constexpr uint8_t kFlipQ[4] = {0x0C, 0x09, 0x0A, 0x00};  // q = L.q (x) P.q
inline constexpr uint8_t kFlipR[4] = {0x03, 0x06, 0x05, 0x00};  // R = P.q (x) (lt, 0)
inline constexpr uint8_t kFlipT[4] = {0x04, 0x01, 0x02, 0x00};  // t = R (x) P.q (+ P.t)

#if defined(__aarch64__)
struct Masks {
  uint32x4_t q[3], r[3], t[3];
};
[[gnu::always_inline]] inline uint32x4_t SignLanes(uint8_t bits) {
  const uint32_t t[4] = {bits & 1u ? pgr3wm::kSign : 0u, bits & 2u ? pgr3wm::kSign : 0u,
                         bits & 4u ? pgr3wm::kSign : 0u, bits & 8u ? pgr3wm::kSign : 0u};
  return vld1q_u32(t);
}
[[gnu::always_inline]] inline float32x4_t Flip(float32x4_t v, uint32x4_t m) {
  return vreinterpretq_f32_u32(veorq_u32(vreinterpretq_u32_f32(v), m));
}
[[gnu::always_inline]] inline float32x4_t Rev(float32x4_t v) { return vrev64q_f32(vextq_f32(v, v, 2)); }
// Lane j: ((a3*b3 + a2*b2) + (a1*b1 + a0*b0)), a_k = lane k of a (flipped by m[k]), b_k = b permuted as above.
[[gnu::always_inline]] inline float32x4_t Prod(float32x4_t a, float32x4_t b, const uint32x4_t* m) {
  const float32x4_t m3 = vmulq_f32(vdupq_laneq_f32(a, 3), b);
  const float32x4_t m2 = vmulq_f32(Flip(vdupq_laneq_f32(a, 2), m[2]), vrev64q_f32(b));
  const float32x4_t m1 = vmulq_f32(Flip(vdupq_laneq_f32(a, 1), m[1]), vextq_f32(b, b, 2));
  const float32x4_t m0 = vmulq_f32(Flip(vdupq_laneq_f32(a, 0), m[0]), Rev(b));
  return vaddq_f32(vaddq_f32(m3, m2), vaddq_f32(m1, m0));
}
#else
[[gnu::always_inline]] inline float Fl(float x, unsigned flip) {
  return pgr3::Bits(pgr3::Word(x) ^ (flip ? pgr3wm::kSign : 0u));
}
[[gnu::always_inline]] inline void Prod(const float* a, const float* b, const uint8_t* fl, float* out) {
  for (int j = 0; j < 4; ++j) {
    const float m3 = Fl(a[3], (fl[3] >> j) & 1u) * b[j];
    const float m2 = Fl(a[2], (fl[2] >> j) & 1u) * b[j ^ 1];
    const float m1 = Fl(a[1], (fl[1] >> j) & 1u) * b[(j + 2) & 3];
    const float m0 = Fl(a[0], (fl[0] >> j) & 1u) * b[3 - j];
    out[j] = (m3 + m2) + (m1 + m0);
  }
}
#endif

// vrsqrtefp of a splat, as the generated code computes it (REX_VRSQRTEFP: the fast estimate on the Switch).
[[gnu::always_inline]] inline float Rsqrte(float x) {
  return simde_mm_cvtss_f32(REX_VRSQRTEFP(simde_mm_set1_ps(x)));
}

template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kN8227BE80)) [[unlikely]] return false;
  using pgr3::LdB;
  using pgr3::LdW;
  using pgr3wm::Overlap;
  const uint32_t sp = ctx.r1.u32;
  const uint64_t r3e = ctx.r3.u64, r4e = ctx.r4.u64, r5e = ctx.r5.u64;
  const uint32_t th = uint32_t(r3e);
  const bool root = int32_t(uint32_t(r4e)) == 0;
  const int32_t first = root ? 1 : int32_t(uint32_t(r4e));
  const int32_t last = int32_t(uint32_t(r5e));
  const uint32_t skel = LdW(base, th), lrec = LdW(base, th + 4u), grec = LdW(base, th + 16u);
  const bool scaled = LdB(base, th + 884u) != 0;

  // Declines, before anything is written.
  const uint64_t stk = uint64_t(sp) - 80u, stkn = 120;  // r1-80 .. r1+40: every stack slot the pass touches
  if ((grec & 3u) != 0 || sp < 80u || stk + stkn > 0x100000000ull) [[unlikely]] return false;
  if (Overlap(th, 20, stk, stkn) || Overlap(uint64_t(th) + 884u, 1, stk, stkn)) [[unlikely]] return false;
  if (root) {
    if (!detail::Straight(lrec, 28) || !detail::Straight(grec, 28) || Overlap(grec, 28, stk, stkn) ||
        Overlap(lrec, 28, stk, stkn) || Overlap(grec, 28, th, 20) || Overlap(grec, 28, uint64_t(th) + 884u, 1))
        [[unlikely]]
      return false;
  }
  const bool runs = first <= last;
  if (runs) {
    if (first < 0 || last == INT32_MAX || int64_t(last) - first >= 65536) [[unlikely]] return false;
    const uint64_t n = uint64_t(int64_t(last) - first + 1);
    const uint64_t g0 = uint64_t(grec) + 28u * uint64_t(first), l0 = uint64_t(lrec) + 28u * uint64_t(first);
    const uint64_t pl = uint64_t(grec) - 3584u, pn = 7168;  // parents: grec + 28 * [-128, 127]
    const uint64_t b0 = uint64_t(skel) + 4u + uint64_t(first);
    if (g0 + 28u * n > 0x100000000ull || l0 + 28u * n > 0x100000000ull || grec < 3584u ||
        pl + pn > 0x100000000ull || b0 + n > 0x100000000ull)
        [[unlikely]]
      return false;
    if (!detail::Straight(uint32_t(g0), uint32_t(28u * n)) || !detail::Straight(uint32_t(l0), uint32_t(28u * n)) ||
        !detail::Straight(uint32_t(pl), uint32_t(pn)) || !detail::Straight(uint32_t(b0), uint32_t(n)))
        [[unlikely]]
      return false;
    if (Overlap(g0, 28u * n, stk, stkn) || Overlap(l0, 28u * n, stk, stkn) || Overlap(pl, pn, stk, stkn) ||
        Overlap(b0, n, stk, stkn) || Overlap(g0, 28u * n, th, 20) || Overlap(g0, 28u * n, uint64_t(th) + 884u, 1))
        [[unlikely]]
      return false;
    if (scaled) {
      const uint64_t s0 = uint64_t(skel) + 80u + 28u * uint64_t(first);
      if (s0 + 28u * n > 0x100000000ull || !detail::Straight(uint32_t(s0), uint32_t(28u * n)) ||
          Overlap(s0, 28u * n, stk, stkn))
          [[unlikely]]
        return false;
    }
  }
  s.Hand(kN8227BE80, runs ? uint32_t(last - first + 1) : 0u);

  // The entry's stores: std r31,-8(r1) (the generated code's local r31: zero), stw r3,20 / r5,36 / r4,28.
  bool ok = true;
  REX_DEAD_SAVE(ok = pgr3wm::W64(s, base, sp - 8u, 0));
  if (!ok) [[unlikely]] return true;
  if (!pgr3wm::W32(s, base, sp + 20u, uint32_t(r3e)) || !pgr3wm::W32(s, base, sp + 36u, uint32_t(r5e)) ||
      !pgr3wm::W32(s, base, sp + 28u, uint32_t(r4e)))
      [[unlikely]]
    return true;
  uint64_t r8 = ctx.r8.u64, r9 = ctx.r9.u64;
  if (root) {
    // Bone 0: lfs / stfs word by word (each stored word quieted as the generated code's stfs), f13..f8 the last six.
    r9 = lrec;
    r8 = grec;
    double f[7];
    for (uint32_t k = 0; k < 7; ++k) {
      const uint32_t w = LdW(base, lrec + 4u * k);
      f[k] = rex::ppc::SingleToDoublePure(w);
      if (k == 0 && !pgr3wm::W32(s, base, sp + 28u, 1)) [[unlikely]] return true;
      if (!pgr3wm::W32C(s, base, grec + 4u * k, rex::ppc::QuietSingleBits(w))) [[unlikely]] return true;
    }
    ctx.f13.f64 = f[1];
    ctx.f12.f64 = f[2];
    ctx.f11.f64 = f[3];
    ctx.f10.f64 = f[4];
    ctx.f9.f64 = f[5];
    ctx.f8.f64 = f[6];
  }
  // The scale byte is read after bone 0's copy (the declines exclude an overlap, so it is the value read above).
  // The counter's first store: r1-72 (scaled) or r1-68.
  const uint32_t slotI = scaled ? sp - 72u : sp - 68u;
  if (!pgr3wm::W32(s, base, slotI, uint32_t(first))) [[unlikely]] return true;
  if (!runs) {
    ctx.r8.u64 = r8;
    ctx.r9.u64 = r9;
    ctx.r10.u64 = scaled ? (root ? 1u : r4e) : 0u;
    return true;
  }

  uint32_t gLast = 0, lLast = 0, pLast = 0, pbLast = 0;
#if defined(__aarch64__)
  Masks m;
  for (int k = 0; k < 3; ++k) {
    m.q[k] = SignLanes(kFlipQ[k]);
    m.r[k] = SignLanes(kFlipR[k]);
    m.t[k] = SignLanes(kFlipT[k]);
  }
  const float32x4_t zero = vdupq_n_f32(0.0f);
#endif
  for (int32_t i = first;; ++i) {
    const uint32_t u = uint32_t(i);
    const uint32_t pb = LdB(base, skel + u + 4u);
    const uint32_t L = lrec + 28u * u, G = grec + 28u * u, P = grec + uint32_t(28 * int32_t(int8_t(pb)));
    ctx.fpscr.enableFlushMode();
#if defined(__aarch64__)
    const float32x4_t lq = pgr3::Ld4(::banjo::hot::Raw(base, L));
    const float32x4_t pq = pgr3::Ld4(::banjo::hot::Raw(base, P));
    float32x4_t ltz = vextq_f32(pgr3::Ld4(::banjo::hot::Raw(base, L + 12u)), zero, 1);  // L.t, +0
    const float32x4_t pt = vextq_f32(pgr3::Ld4(::banjo::hot::Raw(base, P + 12u)), zero, 1);
    if (scaled) {
      const uint32_t sa = skel + 80u + 28u * u;
      const float s0 = pgr3::Bits(LdW(base, sa)), s1 = pgr3::Bits(LdW(base, sa + 4u)),
                  s2 = pgr3::Bits(LdW(base, sa + 8u));
      const float sq2 = s2 * s2, sq1 = s1 * s1, sq0 = s0 * s0;
      const float ss = (0.0f + sq2) + (sq1 + sq0);
      const float lt0 = vgetq_lane_f32(ltz, 0), lt1 = vgetq_lane_f32(ltz, 1), lt2 = vgetq_lane_f32(ltz, 2);
      const float lq2 = lt2 * lt2, lq1 = lt1 * lt1, lq0 = lt0 * lt0;
      const float ll = (0.0f + lq2) + (lq1 + lq0);
      const float sr = ss * Rsqrte(ss);
      const float scale = ss == 0.0f ? ss : sr;      // vcmpeqfp + vsel
      const float32x4_t lr = vmulq_f32(ltz, vdupq_n_f32(Rsqrte(ll)));
      ltz = vsetq_lane_f32(0.0f, vmulq_f32(lr, vdupq_n_f32(scale)), 3);
    }
    const float32x4_t q = Prod(lq, pq, m.q);
    const float32x4_t r = Prod(pq, ltz, m.r);
    const float32x4_t t = vaddq_f32(Prod(r, pq, m.t), pt);
    if (!s.Note(G, 28)) [[unlikely]] return true;
    ::banjo::hot::Card(base, G, 28);
    pgr3::St4(::banjo::hot::Raw(base, G), q);
    pgr3::St4(::banjo::hot::Raw(base, G + 12u), vextq_f32(q, t, 3));  // q.w again, t.x, t.y, t.z
#else
    float lq[4], pq[4], ltz[4], pt[4], q[4], r[4], t[4];
    for (uint32_t k = 0; k < 4; ++k) {
      lq[k] = pgr3::Bits(LdW(base, L + 4u * k));
      pq[k] = pgr3::Bits(LdW(base, P + 4u * k));
    }
    for (uint32_t k = 0; k < 3; ++k) {
      ltz[k] = pgr3::Bits(LdW(base, L + 16u + 4u * k));
      pt[k] = pgr3::Bits(LdW(base, P + 16u + 4u * k));
    }
    ltz[3] = 0.0f;
    pt[3] = 0.0f;
    if (scaled) {
      const uint32_t sa = skel + 80u + 28u * u;
      const float s0 = pgr3::Bits(LdW(base, sa)), s1 = pgr3::Bits(LdW(base, sa + 4u)),
                  s2 = pgr3::Bits(LdW(base, sa + 8u));
      const float sq2 = s2 * s2, sq1 = s1 * s1, sq0 = s0 * s0;
      const float ss = (0.0f + sq2) + (sq1 + sq0);
      const float lq2 = ltz[2] * ltz[2], lq1 = ltz[1] * ltz[1], lq0 = ltz[0] * ltz[0];
      const float ll = (0.0f + lq2) + (lq1 + lq0);
      const float sr = ss * Rsqrte(ss);
      const float scale = ss == 0.0f ? ss : sr;
      const float rl = Rsqrte(ll);
      for (int k = 0; k < 3; ++k) {
        const float a = ltz[k] * rl;
        ltz[k] = a * scale;
      }
    }
    Prod(lq, pq, kFlipQ, q);
    Prod(pq, ltz, kFlipR, r);
    Prod(r, pq, kFlipT, t);
    if (!s.Note(G, 28)) [[unlikely]] return true;
    ::banjo::hot::Card(base, G, 28);
    for (uint32_t k = 0; k < 4; ++k) {
      const uint32_t w = __builtin_bswap32(pgr3::Word(q[k]));
      std::memcpy(::banjo::hot::Raw(base, G + 4u * k), &w, 4);
    }
    for (uint32_t k = 0; k < 3; ++k) {
      const float tk = t[k] + pt[k];
      const uint32_t w = __builtin_bswap32(pgr3::Word(tk));
      std::memcpy(::banjo::hot::Raw(base, G + 16u + 4u * k), &w, 4);
    }
#endif
    gLast = G;
    lLast = L;
    pLast = P;
    pbLast = pb;
    if (i == last) break;
  }

  // The red zone with the last bone's values, the registers as the original's last bone leaves them.
  const uint32_t ilast = uint32_t(last);
  if (scaled) {
    if (!pgr3wm::W32(s, base, sp - 80u, gLast) || !pgr3wm::W32(s, base, sp - 64u, lLast) ||
        !pgr3wm::W32(s, base, sp - 60u, pLast) || !pgr3wm::W32(s, base, sp - 72u, ilast + 1u))
        [[unlikely]]
      return true;
    ctx.r3.u64 = 12;
    ctx.r4.u64 = 16;
    ctx.r5.u64 = uint32_t(r5e);
    ctx.r6.u64 = ilast;
    ctx.r7.u64 = 8;
    ctx.r8.u64 = 4;
    ctx.r9.u64 = gLast;
    ctx.r10.u64 = uint64_t(ilast) + 1u;
  } else {
    if (!pgr3wm::W32(s, base, sp - 56u, uint32_t(int32_t(int8_t(pbLast)))) ||
        !pgr3wm::W32(s, base, sp - 52u, lLast) || !pgr3wm::W32(s, base, sp - 48u, pLast) ||
        !pgr3wm::W32(s, base, sp - 76u, gLast) || !pgr3wm::W32(s, base, sp - 68u, ilast + 1u))
        [[unlikely]]
      return true;
    ctx.r3.u64 = 16;
    ctx.r4.u64 = pbLast;
    ctx.r5.u64 = uint32_t(r5e);
    ctx.r6.u64 = ilast;
    ctx.r7.u64 = gLast;
    ctx.r8.u64 = gLast;
    ctx.r9.u64 = 8;
    ctx.r10.u64 = 4;
  }
  return true;
}

}  // namespace n_8227BE80

// ---------------------------------------------------------------------------------------------------------------------
// sub_8227D688 - a pose set into an animation context (XT@822819E8; 89 instructions). r3 = the context, r4 = the
// pose (+0 the bone count n, its records from +64, 28 bytes each), r5 = a flag byte.
// It stores r4 at +0 and the flag at +884, grows the three arrays at +4, +16, +736 to n (sub_8227C8D8 twice,
// sub_8227C990: calls only when a capacity word is below n) and stores n as their sizes, zeroes +732, then copies the
// n records, each as a 16-byte lvlx/lvrx + stvlx/stvrx from pose+64+28i to *(+4)+28i and three words lvlx/lvrx +
// vspltw + stvewx from pose+80+28i to *(+4)+28i+16, the destination and the counter stored to r1+80 / r1+84 and the
// context reloaded from r1+180 every record; then sub_8227AE78 (r3 = the context, r4 = 0x8278CAD0), +748 = -1, +880 =
// the word at 0x8278CF98.
//
// Console (con4_stereo, race, XT@822819E8): 37 of 758 samples (1.3 % of a core), flat over its copy: the per-record
// copy (two unaligned vector loads and stores through the byte-reversal tables, three card-checked word stores, the
// three stack round trips) and the inlined sub_8227AE78.
// What the native removes: the record loop becomes one copy of 28 n bytes (the records are contiguous on both sides)
// with one card range; the loop's final state (r1+80, r1+84, r3-r10, v0, v12, v13) is written once.
// Exactness: the stores in the original's order up to the loop (carded where the original's are), the copy's bytes
// are the record loop's (a forward copy, chunks read before written: the same as a memmove when the destination does
// not start inside the source past its first record, declined otherwise), sub_8227AE78 runs as its copy with the
// registers the loop leaves (so the registers it does not write end as the original's), then r10 = -1 and the two
// stores. Every register the original writes is the original's: hand.txt exact= lists them all.
// Declines (nothing written yet): a capacity below n (the growth calls: the copy handles them), n >= 2^27, a
// destination not 4-aligned (stvewx), ranges that wrap or cross the physical view, the destination over the source
// past its first record, over the loop's stack slots or the context's +0..+8, the source over r1+80..r1+88, the pose's
// count word or the context's +0 / +884 / +12 / +24 / +744 aliasing what is stored before them, the stack frame over
// the context.
namespace n_8227D688 {

template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kN8227D688)) [[unlikely]] return false;
  using pgr3::LdW;
  using pgr3wm::Overlap;
  const uint32_t sp0 = ctx.r1.u32, sp1 = sp0 - 160u;
  const uint64_t r3e = ctx.r3.u64, r4e = ctx.r4.u64, r5e = ctx.r5.u64;
  const uint32_t th = uint32_t(r3e), src = uint32_t(r4e);

  // Declines, before anything is written. The stores before the loop: th+0, th+884, th+12, th+24, th+744, th+732,
  // r1+180, r1+84, the back chain at r1; the loop's: r1+80, r1+84 and the records.
  if (sp0 < 160u || Overlap(sp1, 188, th, 888)) [[unlikely]] return false;
  if (Overlap(src, 4, th, 4) || Overlap(src, 4, uint64_t(th) + 884u, 1) || Overlap(src, 4, sp1, 4)) [[unlikely]]
    return false;  // the count word is read after these three stores
  const uint32_t n = LdW(base, src);
  if (int32_t(LdW(base, th + 12u)) < int32_t(n) || int32_t(LdW(base, th + 24u)) < int32_t(n) ||
      int32_t(LdW(base, th + 744u)) < int32_t(n))
      [[unlikely]]
    return false;  // an array grows: sub_8227C8D8 / sub_8227C990
  const uint32_t dst = LdW(base, th + 4u);
  const bool loop = int32_t(n) > 0;
  if (loop) {
    const uint64_t bytes = 28ull * n;
    const uint64_t s64 = uint64_t(src) + 64u;  // src as the loop reloads it from th+0 (the value stored there)
    if (n >= (1u << 27) || (dst & 3u) != 0 || s64 + bytes > 0x100000000ull || uint64_t(dst) + bytes > 0x100000000ull)
        [[unlikely]]
      return false;
    if (!detail::Straight(uint32_t(s64), uint32_t(bytes)) || !detail::Straight(dst, uint32_t(bytes))) [[unlikely]]
      return false;
    if ((Overlap(dst, bytes, s64, bytes) && uint64_t(dst) > s64) || Overlap(dst, bytes, uint64_t(sp1) + 80u, 8) ||
        Overlap(dst, bytes, uint64_t(sp1) + 180u, 4) || Overlap(dst, bytes, th, 8) ||
        Overlap(s64, bytes, uint64_t(sp1) + 80u, 8))
        [[unlikely]]
      return false;
  }
  s.Hand(kN8227D688, n);
  const uint32_t cap3 = LdW(base, th + 744u);

  // The stores before the loop, in the original's order (the declines exclude the aliasing that would make the
  // loads above see them).
  bool chained = true;
  REX_CHAIN_STORE(chained = pgr3wm::W32(s, base, sp1, sp0));
  if (!chained) [[unlikely]] return true;
  ctx.r1.u32 = sp1;
  if (!pgr3wm::W32C(s, base, th, uint32_t(r4e)) || !pgr3wm::W8C(s, base, th + 884u, uint32_t(r5e) & 0xFFu))
      [[unlikely]]
    return true;
  if (!pgr3wm::W32(s, base, sp1 + 180u, th)) [[unlikely]] return true;
  if (!pgr3wm::W32C(s, base, th + 12u, n) || !pgr3wm::W32C(s, base, th + 24u, n) ||
      !pgr3wm::W32C(s, base, th + 744u, n))
      [[unlikely]]
    return true;
  ctx.r5.u64 = cap3;
  if (!pgr3wm::W32(s, base, sp1 + 84u, 0) || !pgr3wm::W32C(s, base, th + 732u, 0)) [[unlikely]] return true;

  if (loop) {
    // The record loop as one copy. The last record's three words (the loop's last lvlx/lvrx, v13/v12/v0) are read
    // first: the copy may overwrite them when the destination starts below the source.
    const uint32_t i = n - 1u;
    const uint64_t r10 = uint64_t(i) * 28u + src + 80u;  // r11 * 28 + *(th+0) + 80
    const uint32_t a12 = uint32_t(r10);
    const uint32_t w0 = LdW(base, a12), w1 = LdW(base, a12 + 4u), w2 = LdW(base, a12 + 8u);
    const uint32_t bytes = 28u * n;
    if (!s.Note(dst, bytes)) [[unlikely]] return true;
    ::banjo::hot::Card(base, dst, bytes);
    std::memmove(::banjo::hot::Raw(base, dst), ::banjo::hot::Raw(base, src + 64u), bytes);
    const uint32_t dlast = uint32_t(uint64_t(dst) + 28ull * i);
    if (!pgr3wm::W32(s, base, sp1 + 80u, dlast) || !pgr3wm::W32(s, base, sp1 + 84u, n)) [[unlikely]] return true;
    ctx.r3.u64 = dlast;
    ctx.r4.u64 = 8;
    ctx.r5.u64 = 4;
    ctx.r6.u64 = 12;
    ctx.r7.u64 = 16;
    ctx.r8.u64 = 16;
    ctx.r9.u64 = i;
    ctx.r10.u64 = r10;
    pgr3wm::SetV(ctx.v13, w0, w0, w0, w0);  // vspltw of elements 0, 1, 2
    pgr3wm::SetV(ctx.v12, w1, w1, w1, w1);
    pgr3wm::SetV(ctx.v0, w2, w2, w2, w2);
  }

  // sub_8227AE78 (its copy), then +748 = -1 and +880.
  ctx.r3.u64 = r3e;
  ctx.r4.s64 = int64_t(-2105999360) + -13616;
  C::sub_8227AE78(ctx, base, s);
  if (s.Stopped()) return true;
  ctx.r10.s64 = -1;
  if (!pgr3wm::W32C(s, base, th + 748u, 0xFFFFFFFFu)) [[unlikely]] return true;
  if (!pgr3wm::W32C(s, base, th + 880u, LdW(base, 0x8278CF98u))) [[unlikely]] return true;
  ctx.r1.u32 = sp0;
  return true;
}

}  // namespace n_8227D688

// ---------------------------------------------------------------------------------------------------------------------
// sub_8227D090 - the skin palette (XT@822819E8, the animation worker; 221 instructions). r3 = the pose (+0 the
// skeleton: its bone count n at +0, the inverse-bind records from +1744, 28 bytes a bone; +16 the global records, 28
// bytes a bone), r4 = the palette (24 bytes a bone). It stores the back chain and r3 / r4 at r1+372 / r1+380 (its
// caller's frame), calls sub_8227C300 (r4 = n - 1: the hierarchy pass up to bone n - 1, through sub_8227BE80), stores 0
// at r1+80, then for each bone i < n: G = global record i (lvlx/lvrx: a quaternion, then 12 bytes of translation), B =
// inverse-bind record i, twelve vmsum4fp128 (simde_mm_dp_ps) of sign-flipped lane blends compose them, the quaternion
// becomes a 3x4 matrix (vaddfp / vmulfp / vsubfp), its rows are transposed through 19 stvx to r1+96..r1+304 (two read
// back with lvx128), three vpkd3d128 pack the rows to float16 x 4 and six stvewx store them: 24 bytes at (r4 & ~3) +
// 24 i. Per bone also: G at r1+240, the palette pointer (r1+380) and the counter (r1+80) stored and reloaded, r31
// reloaded from r1+372.
//
// Console (con4_stereo, race, XT@822819E8): 2.1 % of a core in the report below 20 fps (its own code; its members
// sub_8227BE80 and sub_8227D688 have natives of their own above).
// What the native removes: the 19 vector stores to the stack and the four stack round trips of every bone (only the
// last bone's values survive: each bone writes the same slots before it reads any of them, so they are stored once,
// with the last bone's values, in the original's order; the two lvx128 reloads take the registers they reload), the
// float16 pack as scalar code with a float compare and branches per lane (the copy's formula is integer apart from
// `> 65504.0f`, which on |x|'s bits is `> 0x477FE000` under any flush mode: a NaN, an infinity or a value above 65504
// either way, a denormal below either way), done as integer NEON on four lanes, the six card-checked stvewx as one
// 24-byte store a bone (one card range for the call), the flush-mode check of every bone (set once before the first),
// the two 16-byte lvlx / lvrx / vor loads as one load each (tools/localize_native.py's merged loads: the same bytes).
// The arithmetic is the copy's statements as they are (simde_mm_dp_ps, the blends, the same operands in the same order;
// app/generated/hot/n_8227D090.h's loop), so every float is the copy's; the 12-byte lvlx / lvrx / vsldoi loads too.
// Exactness: every byte the original writes (the back chain, r1+372, r1+380, r1+80, sub_8227C300's as its copy, the
// palette, and the stack slots r1+96..r1+319 and r1+240 with the last bone's values); registers r1, r3-r10 and v0-v13
// as the original leaves them (hand.txt exact=; f8-f13 and the rest sub_8227C300's copy leaves itself); the flush mode.
// The guard does not compare v0-v13 of this hook (sub_8227BE80's native inside sub_8227C300 leaves them as it found
// them); this native's v0-v13 are the last bone's, as the original's.
// Declines (nothing written yet): r1 not 16-aligned or near either end of the address space, the pose's +0..+751 or the
// count word on the stack (r1-1024 .. r1+32: this frame, sub_8227C300's and sub_8227BE80's), n >= 2^24, a record or
// palette range that wraps 4 GB or crosses the physical view, a record or palette range on that stack area, the
// global records or the palette over the pose's +0..+19 (the two pointers the loop reads: the declines keep them as
// read before the call, since sub_8227C300 writes only the global records 0..n-1, the pose's +748 and the stack). The
// palette may overlap the records: each bone loads before it stores, as the original.
namespace n_8227D090 {

// The float16 of one lane as the copy's vpkd3d128 statements compute it (`temp.f32 != temp.f32 || temp.f32 > 65504.0f`
// on |x| is `|x| > 0x477FE000` on the bits; then 0x7FFF, else exponent e and the mantissa's top ten bits m:
// e > 0x70: ((e - 0x70) << 10) + m, else (0x400 + m) >> (0x71 - e), 0 for a shift past 31; the sign on top).
[[gnu::always_inline]] inline uint32_t Half(uint32_t x) {
  const uint32_t a = x & 0x7FFFFFFFu;
  uint32_t h = 0x7FFFu;
  if (a <= 0x477FE000u) {
    const uint32_t e = a >> 23, m = (x & 0x7FE000u) >> 13;
    h = e > 0x70u ? ((e - 0x70u) << 10) + m : (0x71u - e > 31u ? 0u : (0x400u + m) >> (0x71u - e));
  }
  return h | ((x & 0x80000000u) >> 16);
}

#if defined(__aarch64__)
// Half on the four lanes (host lane j = Half(lane j)). USHL by e - 0x71 (-0x71..-1 where it is used) shifts right, and
// to 0 for a count of 32 or more, as the copy's `> 31 ? 0x0`.
[[gnu::always_inline]] inline uint16x4_t Halves(const PPCVRegister& v) {
  const uint32x4_t x = vld1q_u32(v.u32);
  const uint32x4_t a = vandq_u32(x, vdupq_n_u32(0x7FFFFFFFu));
  const uint32x4_t clamp = vcgtq_u32(a, vdupq_n_u32(0x477FE000u));
  const uint32x4_t e = vshrq_n_u32(a, 23);
  const uint32x4_t m = vandq_u32(vshrq_n_u32(x, 13), vdupq_n_u32(0x3FFu));
  const uint32x4_t norm = vaddq_u32(vshlq_n_u32(vsubq_u32(e, vdupq_n_u32(0x70u)), 10), m);
  const uint32x4_t den =
      vshlq_u32(vaddq_u32(m, vdupq_n_u32(0x400u)), vsubq_s32(vreinterpretq_s32_u32(e), vdupq_n_s32(0x71)));
  uint32x4_t h = vbslq_u32(vcgtq_u32(e, vdupq_n_u32(0x70u)), norm, den);
  h = vbslq_u32(clamp, vdupq_n_u32(0x7FFFu), h);
  h = vorrq_u32(h, vandq_u32(vshrq_n_u32(x, 16), vdupq_n_u32(0x8000u)));
  return vmovn_u32(h);
}
// The 8 bytes of the two stvewx of a packed vector: its words (h3 << 16 | h2) then (h1 << 16 | h0), big-endian.
[[gnu::always_inline]] inline uint8x8_t PackedBytes(uint16x4_t h) { return vrev64_u8(vreinterpret_u8_u16(h)); }
// Word 1 (h3 << 16 | h2: vspltw 0 of the packed vector) and word 0 (h1 << 16 | h0: vspltw 1).
[[gnu::always_inline]] inline uint32_t PackedHi(uint16x4_t h) { return vget_lane_u32(vreinterpret_u32_u16(h), 1); }
[[gnu::always_inline]] inline uint32_t PackedLo(uint16x4_t h) { return vget_lane_u32(vreinterpret_u32_u16(h), 0); }
#endif
[[gnu::always_inline]] inline void Splat(PPCVRegister& v, uint32_t w) { v.u32[0] = v.u32[1] = v.u32[2] = v.u32[3] = w; }

// What every bone uses: the two record arrays, the frame (r1 after the stwu) and the three constant vectors of the
// loop's entry (vspltisw v1,-1; vspltisw v9,0; vslw v5,v1,v1).
struct Env {
  uint32_t skel, grec, frame;
  PPCVRegister v1, v5, v9;
};

// stvx of a stack slot (16-aligned: the declines), as the copy's `if (s.Note(ea, 16)) store(REX_BSWAP128(v))`.
template <class S>
[[gnu::always_inline]] inline bool StV(S& s, uint8_t* base, uint32_t a, const PPCVRegister& v) {
  if (!s.Note(a, 16)) [[unlikely]] return false;
  simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(a), REX_BSWAP128(simde_mm_load_si128((const simde__m128i*)v.u8)));
  return true;
}

// One bone: the copy's loop body (app/generated/hot/n_8227D090.h, loc_8227D0E0 .. the blt), its statements kept where
// they compute (the ll_ names are the copy's). kLast: the last bone, which also makes the original's stack stores (in
// its order) and leaves v0-v13 in ctx. d = the bone's 24 palette bytes ((r4 & ~3) + 24 i, already noted by the caller).
// false: the logged form's run is over.
template <bool kLast, class S>
[[gnu::always_inline]] inline bool Bone(PPCContext& __restrict ctx, uint8_t* base, S& s, const Env& e, uint32_t i,
                                        uint32_t d) {
  PPCVRegister ll_v1 = e.v1, ll_v5 = e.v5, ll_v9 = e.v9;
  PPCVRegister ll_v0, ll_v2, ll_v3, ll_v4, ll_v6, ll_v7, ll_v8, ll_v10, ll_v11, ll_v12, ll_v13, v28, v29, v30, v31,
      vTemp;
  PPCRegister temp{};
  (void)ctx;
  const uint32_t r11 = e.grec + 28u * i;
  const uint32_t rk = e.skel + 28u * i;   // add r10,r10,r11 (B = rk + 1744)
  {
    simde__m128i a = simde_mm_load_si128((simde__m128i*)ll_v1.u8);
    simde__m128i b = simde_mm_load_si128((simde__m128i*)ll_v1.u8);
    simde__m128i shift = simde_mm_and_si128(b, simde_mm_set1_epi32(0x1F));
    simde_mm_store_si128((simde__m128i*)ll_v10.u8, REX_SLLV_31(a, shift));
  }
  if constexpr (kLast)
    if (!pgr3wm::W32(s, base, e.frame + 240u, r11)) [[unlikely]] return false;
  // lvlx v0,0,r11 / lvrx v12,r11,r7 / vor v0,v0,v12: the 16 bytes at G (the merged load's form).
  simde_mm_store_si128((simde__m128i*)ll_v0.u8, REX_BSWAP128(simde_mm_loadu_si128((simde__m128i*)REX_RAW_ADDR(r11))));
  temp.u32 = r11 + 16u + 12u;
  simde_mm_store_si128((simde__m128i*)ll_v13.u8, temp.u32 & 0xF ? REX_SHUFFLE_TABLE(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(temp.u32 & ~0xF)), &VectorMaskR[(temp.u32 & 0xF) * 16]) : simde_mm_setzero_si128());
  simde_mm_store_si128((simde__m128i*)ll_v13.u8, simde_mm_alignr_epi8(simde_mm_load_si128((simde__m128i*)ll_v13.u8), simde_mm_load_si128((simde__m128i*)ll_v13.u8), 12));
  temp.u32 = r11 + 16u;
  simde_mm_store_si128((simde__m128i*)ll_v8.u8, REX_SHUFFLE_TABLE(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(temp.u32 & ~0xF)), &VectorMaskL[(temp.u32 & 0xF) * 16]));
  simde_mm_store_si128((simde__m128i*)ll_v4.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)ll_v0.u32), 0x4E));
  simde_mm_store_si128((simde__m128i*)v31.u8, simde_mm_or_si128(simde_mm_load_si128((simde__m128i*)ll_v8.u8), simde_mm_load_si128((simde__m128i*)ll_v13.u8)));
  // lvlx v12,0,r11 / lvrx v7,r11,r8 / vor v12,v12,v7: the 16 bytes at B = rk + 1744.
  simde_mm_store_si128((simde__m128i*)ll_v12.u8, REX_BSWAP128(simde_mm_loadu_si128((simde__m128i*)REX_RAW_ADDR(rk + 1744u))));
  simde_mm_store_si128((simde__m128i*)ll_v3.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)ll_v0.u32), 0xB1));
  simde_mm_store_si128((simde__m128i*)ll_v2.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)ll_v0.u32), 0x1B));
  temp.u32 = rk + 1760u + 12u;
  simde_mm_store_si128((simde__m128i*)ll_v11.u8, temp.u32 & 0xF ? REX_SHUFFLE_TABLE(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(temp.u32 & ~0xF)), &VectorMaskR[(temp.u32 & 0xF) * 16]) : simde_mm_setzero_si128());
  simde_mm_store_si128((simde__m128i*)ll_v11.u8, simde_mm_alignr_epi8(simde_mm_load_si128((simde__m128i*)ll_v11.u8), simde_mm_load_si128((simde__m128i*)ll_v11.u8), 12));
  temp.u32 = rk + 1760u;
  simde_mm_store_si128((simde__m128i*)ll_v6.u8, REX_SHUFFLE_TABLE(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(temp.u32 & ~0xF)), &VectorMaskL[(temp.u32 & 0xF) * 16]));
  simde_mm_store_si128((simde__m128i*)ll_v13.u8, simde_mm_xor_si128(simde_mm_load_si128((simde__m128i*)ll_v12.u8), simde_mm_load_si128((simde__m128i*)ll_v10.u8)));
  simde_mm_store_si128((simde__m128i*)ll_v6.u8, simde_mm_or_si128(simde_mm_load_si128((simde__m128i*)ll_v6.u8), simde_mm_load_si128((simde__m128i*)ll_v11.u8)));
  simde_mm_store_si128((simde__m128i*)ll_v11.u8, simde_mm_xor_si128(simde_mm_load_si128((simde__m128i*)ll_v0.u8), simde_mm_load_si128((simde__m128i*)ll_v5.u8)));
  simde_mm_store_si128((simde__m128i*)ll_v10.u8, simde_mm_load_si128((simde__m128i*)ll_v13.u8));
  simde_mm_store_si128((simde__m128i*)ll_v8.u8, simde_mm_load_si128((simde__m128i*)ll_v13.u8));
  simde_mm_store_si128((simde__m128i*)ll_v7.u8, simde_mm_load_si128((simde__m128i*)ll_v13.u8));
  simde_mm_store_ps(ll_v13.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v13.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v12.f32), 228), 11));
  simde_mm_store_ps(ll_v10.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v10.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v12.f32), 228), 1));
  simde_mm_store_ps(ll_v8.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v8.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v12.f32), 228), 13));
  simde_mm_store_ps(ll_v7.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v7.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v12.f32), 228), 7));
  simde_mm_store_ps(ll_v11.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v11.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v0.f32), 228), 1));
  // (ctx.fpscr.enableFlushMode(): the caller's, once before the first bone)
  simde_mm_store_ps(ll_v12.f32, simde_mm_dp_ps(simde_mm_load_ps(ll_v10.f32), simde_mm_load_ps(ll_v0.f32), 0xFF));
  simde_mm_store_ps(ll_v10.f32, simde_mm_dp_ps(simde_mm_load_ps(ll_v8.f32), simde_mm_load_ps(ll_v4.f32), 0xFF));
  simde_mm_store_ps(ll_v8.f32, simde_mm_dp_ps(simde_mm_load_ps(ll_v7.f32), simde_mm_load_ps(ll_v3.f32), 0xFF));
  simde_mm_store_ps(ll_v7.f32, simde_mm_dp_ps(simde_mm_load_ps(ll_v13.f32), simde_mm_load_ps(ll_v2.f32), 0xFF));
  simde_mm_store_si128((simde__m128i*)ll_v13.u8, simde_mm_load_si128((simde__m128i*)ll_v9.u8));
  simde_mm_store_ps(ll_v13.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v13.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v6.f32), 228), 14));
  simde_mm_store_si128((simde__m128i*)v30.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)ll_v13.u32), 0x4E));
  simde_mm_store_si128((simde__m128i*)v29.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)ll_v13.u32), 0xB1));
  simde_mm_store_si128((simde__m128i*)v28.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)ll_v13.u32), 0x1B));
  simde_mm_store_si128((simde__m128i*)ll_v10.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)ll_v12.u32), simde_mm_load_si128((simde__m128i*)ll_v10.u32)));
  simde_mm_store_si128((simde__m128i*)ll_v12.u8, simde_mm_xor_si128(simde_mm_load_si128((simde__m128i*)ll_v11.u8), simde_mm_load_si128((simde__m128i*)ll_v5.u8)));
  simde_mm_store_si128((simde__m128i*)ll_v8.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)ll_v8.u32), simde_mm_load_si128((simde__m128i*)ll_v7.u32)));
  simde_mm_store_si128((simde__m128i*)ll_v7.u8, simde_mm_load_si128((simde__m128i*)ll_v12.u8));
  simde_mm_store_si128((simde__m128i*)ll_v6.u8, simde_mm_load_si128((simde__m128i*)ll_v12.u8));
  simde_mm_store_si128((simde__m128i*)ll_v10.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)ll_v10.u32), simde_mm_load_si128((simde__m128i*)ll_v8.u32)));
  simde_mm_store_si128((simde__m128i*)ll_v8.u8, simde_mm_load_si128((simde__m128i*)ll_v12.u8));
  simde_mm_store_ps(ll_v12.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v12.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v11.f32), 228), 11));
  simde_mm_store_ps(ll_v7.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v7.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v11.f32), 228), 13));
  simde_mm_store_ps(ll_v6.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v6.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v11.f32), 228), 7));
  simde_mm_store_ps(ll_v8.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v8.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v11.f32), 228), 1));
  simde_mm_store_ps(ll_v12.f32, simde_mm_dp_ps(simde_mm_load_ps(ll_v12.f32), simde_mm_load_ps(v28.f32), 0xFF));
  simde_mm_store_ps(ll_v11.f32, simde_mm_dp_ps(simde_mm_load_ps(ll_v7.f32), simde_mm_load_ps(v30.f32), 0xFF));
  simde_mm_store_ps(ll_v13.f32, simde_mm_dp_ps(simde_mm_load_ps(ll_v8.f32), simde_mm_load_ps(ll_v13.f32), 0xFF));
  simde_mm_store_ps(ll_v8.f32, simde_mm_dp_ps(simde_mm_load_ps(ll_v6.f32), simde_mm_load_ps(v29.f32), 0xFF));
  simde_mm_store_si128((simde__m128i*)ll_v13.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)ll_v13.u32), simde_mm_load_si128((simde__m128i*)ll_v11.u32)));
  simde_mm_store_si128((simde__m128i*)ll_v12.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)ll_v8.u32), simde_mm_load_si128((simde__m128i*)ll_v12.u32)));
  simde_mm_store_si128((simde__m128i*)ll_v12.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)ll_v13.u32), simde_mm_load_si128((simde__m128i*)ll_v12.u32)));
  simde_mm_store_si128((simde__m128i*)ll_v13.u8, simde_mm_xor_si128(simde_mm_load_si128((simde__m128i*)ll_v12.u8), simde_mm_load_si128((simde__m128i*)ll_v5.u8)));
  simde_mm_store_si128((simde__m128i*)ll_v11.u8, simde_mm_load_si128((simde__m128i*)ll_v13.u8));
  simde_mm_store_si128((simde__m128i*)ll_v8.u8, simde_mm_load_si128((simde__m128i*)ll_v13.u8));
  simde_mm_store_si128((simde__m128i*)ll_v7.u8, simde_mm_load_si128((simde__m128i*)ll_v13.u8));
  simde_mm_store_ps(ll_v13.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v13.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v12.f32), 228), 11));
  simde_mm_store_ps(ll_v11.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v11.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v12.f32), 228), 1));
  simde_mm_store_ps(ll_v8.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v8.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v12.f32), 228), 13));
  simde_mm_store_ps(ll_v7.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v7.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v12.f32), 228), 7));
  simde_mm_store_ps(ll_v13.f32, simde_mm_dp_ps(simde_mm_load_ps(ll_v13.f32), simde_mm_load_ps(ll_v2.f32), 0xFF));
  simde_mm_store_ps(ll_v0.f32, simde_mm_dp_ps(simde_mm_load_ps(ll_v11.f32), simde_mm_load_ps(ll_v0.f32), 0xFF));
  simde_mm_store_ps(ll_v12.f32, simde_mm_dp_ps(simde_mm_load_ps(ll_v8.f32), simde_mm_load_ps(ll_v4.f32), 0xFF));
  simde_mm_store_ps(ll_v11.f32, simde_mm_dp_ps(simde_mm_load_ps(ll_v7.f32), simde_mm_load_ps(ll_v3.f32), 0xFF));
  simde_mm_store_si128((simde__m128i*)ll_v0.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)ll_v0.u32), simde_mm_load_si128((simde__m128i*)ll_v12.u32)));
  simde_mm_store_si128((simde__m128i*)ll_v13.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)ll_v11.u32), simde_mm_load_si128((simde__m128i*)ll_v13.u32)));
  simde_mm_store_si128((simde__m128i*)ll_v11.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)ll_v10.u32), 0xF8));
  simde_mm_store_si128((simde__m128i*)ll_v8.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)ll_v10.u32), 0x0));
  simde_mm_store_si128((simde__m128i*)ll_v12.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)ll_v0.u32), simde_mm_load_si128((simde__m128i*)ll_v13.u32)));
  simde_mm_store_ps(ll_v0.f32, simde_mm_add_ps(simde_mm_load_ps(ll_v10.f32), simde_mm_load_ps(ll_v10.f32)));
  REX_VUPKD3D_SHORT2(vTemp, temp, ll_v9);
  ll_v13 = vTemp;
  simde_mm_store_ps(ll_v7.f32, simde_mm_add_ps(simde_mm_load_ps(ll_v12.f32), simde_mm_load_ps(v31.f32)));
  simde_mm_store_si128((simde__m128i*)ll_v4.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)ll_v13.u32), 0x1));
  simde_mm_store_ps(ll_v12.f32, simde_mm_mul_ps(simde_mm_load_ps(ll_v10.f32), simde_mm_load_ps(ll_v0.f32)));
  simde_mm_store_si128((simde__m128i*)ll_v10.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)ll_v0.u32), 0x64));
  simde_mm_store_si128((simde__m128i*)ll_v6.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)ll_v0.u32), 0x9C));
  simde_mm_store_ps(ll_v0.f32, simde_mm_mul_ps(simde_mm_load_ps(ll_v11.f32), simde_mm_load_ps(ll_v10.f32)));
  simde_mm_store_ps(ll_v11.f32, simde_mm_mul_ps(simde_mm_load_ps(ll_v8.f32), simde_mm_load_ps(ll_v6.f32)));
  simde_mm_store_si128((simde__m128i*)ll_v10.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)ll_v12.u32), 0xBF));
  simde_mm_store_si128((simde__m128i*)ll_v8.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)ll_v12.u32), 0x5B));
  simde_mm_store_ps(ll_v12.f32, simde_mm_sub_ps(simde_mm_load_ps(ll_v4.f32), simde_mm_load_ps(ll_v10.f32)));
  simde_mm_store_ps(ll_v10.f32, simde_mm_add_ps(simde_mm_load_ps(ll_v0.f32), simde_mm_load_ps(ll_v11.f32)));
  simde_mm_store_ps(ll_v11.f32, simde_mm_sub_ps(simde_mm_load_ps(ll_v0.f32), simde_mm_load_ps(ll_v11.f32)));
  if constexpr (kLast)
    if (!StV(s, base, e.frame + 96u, ll_v12)) [[unlikely]] return false;
  simde_mm_store_ps(ll_v0.f32, simde_mm_sub_ps(simde_mm_load_ps(ll_v12.f32), simde_mm_load_ps(ll_v8.f32)));
  simde_mm_store_si128((simde__m128i*)ll_v12.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)ll_v10.u32), 0xBD));
  simde_mm_store_si128((simde__m128i*)ll_v10.u8, simde_mm_alignr_epi8(simde_mm_load_si128((simde__m128i*)ll_v11.u8), simde_mm_load_si128((simde__m128i*)ll_v10.u8), 8));
  simde_mm_store_ps(ll_v12.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v12.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v11.f32), 57), 6));
  simde_mm_store_si128((simde__m128i*)ll_v11.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)ll_v10.u32), 0x77));
  if constexpr (kLast)
    if (!StV(s, base, e.frame + 128u, ll_v10)) [[unlikely]] return false;
  simde_mm_store_si128((simde__m128i*)ll_v4.u8, simde_mm_load_si128((simde__m128i*)ll_v11.u8));
  if constexpr (kLast)
    if (!StV(s, base, e.frame + 96u, ll_v0)) [[unlikely]] return false;
  simde_mm_store_ps(ll_v0.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v0.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v13.f32), 57), 1));
  simde_mm_store_si128((simde__m128i*)ll_v13.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)ll_v13.u32), 0x54));
  simde_mm_store_si128((simde__m128i*)ll_v8.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)ll_v0.u32), 0xF8));
  if constexpr (kLast)
    if (!StV(s, base, e.frame + 96u, ll_v0)) [[unlikely]] return false;
  simde_mm_store_si128((simde__m128i*)ll_v6.u8, simde_mm_load_si128((simde__m128i*)ll_v0.u8));
  simde_mm_store_si128((simde__m128i*)ll_v3.u8, simde_mm_load_si128((simde__m128i*)ll_v13.u8));
  simde_mm_store_ps(ll_v4.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v4.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v0.f32), 228), 3));
  simde_mm_store_si128((simde__m128i*)ll_v10.u32, simde_mm_unpacklo_epi32(simde_mm_load_si128((simde__m128i*)ll_v8.u32), simde_mm_load_si128((simde__m128i*)ll_v12.u32)));
  simde_mm_store_si128((simde__m128i*)ll_v0.u8, simde_mm_load_si128((simde__m128i*)ll_v9.u8));
  simde_mm_store_ps(ll_v6.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v6.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v12.f32), 57), 6));
  simde_mm_store_ps(ll_v3.f32, simde_mm_blend_ps(simde_mm_load_ps(ll_v3.f32), simde_mm_permute_ps(simde_mm_load_ps(ll_v7.f32), 228), 14));
  if constexpr (kLast)
    if (!StV(s, base, e.frame + 112u, ll_v8)) [[unlikely]] return false;
  simde_mm_store_si128((simde__m128i*)ll_v8.u8, simde_mm_load_si128((simde__m128i*)ll_v6.u8));
  simde_mm_store_si128((simde__m128i*)ll_v7.u8, simde_mm_load_si128((simde__m128i*)ll_v3.u8));
  if constexpr (kLast)
    if (!StV(s, base, e.frame + 128u, ll_v11)) [[unlikely]] return false;
  simde_mm_store_si128((simde__m128i*)ll_v11.u8, simde_mm_load_si128((simde__m128i*)ll_v4.u8));
  simde_mm_store_si128((simde__m128i*)ll_v12.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)ll_v7.u32), simde_mm_load_si128((simde__m128i*)ll_v10.u32)));
  if constexpr (kLast)
    if (!StV(s, base, e.frame + 144u, ll_v13)) [[unlikely]] return false;
  simde_mm_store_si128((simde__m128i*)ll_v13.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)ll_v11.u32), simde_mm_load_si128((simde__m128i*)ll_v8.u32)));
  if constexpr (kLast)
    if (!StV(s, base, e.frame + 128u, ll_v11)) [[unlikely]] return false;
  simde_mm_store_si128((simde__m128i*)ll_v2.u32, simde_mm_unpacklo_epi32(simde_mm_load_si128((simde__m128i*)ll_v12.u32), simde_mm_load_si128((simde__m128i*)ll_v13.u32)));
  simde_mm_store_si128((simde__m128i*)ll_v11.u32, simde_mm_unpacklo_epi32(simde_mm_load_si128((simde__m128i*)ll_v11.u32), simde_mm_load_si128((simde__m128i*)ll_v8.u32)));
  if constexpr (kLast)
    if (!StV(s, base, e.frame + 256u, ll_v13) || !StV(s, base, e.frame + 112u, ll_v10)) [[unlikely]] return false;
  simde_mm_store_si128((simde__m128i*)ll_v10.u32, simde_mm_unpacklo_epi32(simde_mm_load_si128((simde__m128i*)ll_v7.u32), simde_mm_load_si128((simde__m128i*)ll_v10.u32)));
  if constexpr (kLast)
    if (!StV(s, base, e.frame + 272u, ll_v12)) [[unlikely]] return false;
  simde_mm_store_si128((simde__m128i*)v31.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)ll_v10.u32), simde_mm_load_si128((simde__m128i*)ll_v11.u32)));
  if constexpr (kLast)
    if (!StV(s, base, e.frame + 192u, ll_v2)) [[unlikely]] return false;
  simde_mm_store_si128((simde__m128i*)v30.u32, simde_mm_unpacklo_epi32(simde_mm_load_si128((simde__m128i*)ll_v10.u32), simde_mm_load_si128((simde__m128i*)ll_v11.u32)));
  if constexpr (kLast)
    if (!StV(s, base, e.frame + 96u, ll_v8)) [[unlikely]] return false;
  simde_mm_store_si128((simde__m128i*)ll_v8.u32, simde_mm_unpackhi_epi32(simde_mm_load_si128((simde__m128i*)ll_v12.u32), simde_mm_load_si128((simde__m128i*)ll_v13.u32)));
  if constexpr (kLast)
    if (!StV(s, base, e.frame + 288u, ll_v11) || !StV(s, base, e.frame + 208u, v31) ||
        !StV(s, base, e.frame + 144u, ll_v7) || !StV(s, base, e.frame + 304u, ll_v10) ||
        !StV(s, base, e.frame + 224u, v30) || !StV(s, base, e.frame + 176u, ll_v8))
        [[unlikely]]
      return false;
  // The three vpkd3d128 (of v8, of v2 as lvx128 v28 reloads it from r1+192, of v31 as v27 from r1+208) and the six
  // stvewx: 24 bytes at d. vpkd3d128 writes halfwords 0..3 of a zeroed register (vor vX,v9,v9), so its words are
  // (h3 << 16 | h2) and (h1 << 16 | h0); vspltw 0 / 1 splat them for the stvewx.
#if defined(__aarch64__)
  const uint16x4_t h8 = Halves(ll_v8), h2 = Halves(ll_v2), h31 = Halves(v31);
  uint8_t* const o = ::banjo::hot::Raw(base, d);
  vst1q_u8(o, vcombine_u8(PackedBytes(h8), PackedBytes(h2)));
  vst1_u8(o + 16, PackedBytes(h31));
  if constexpr (kLast) {
    Splat(ll_v12, PackedHi(h2));
    Splat(ll_v13, PackedHi(h31));
    Splat(ll_v0, PackedLo(h31));
  }
#else
  const uint32_t w[6] = {(Half(ll_v8.u32[3]) << 16) | Half(ll_v8.u32[2]), (Half(ll_v8.u32[1]) << 16) | Half(ll_v8.u32[0]),
                         (Half(ll_v2.u32[3]) << 16) | Half(ll_v2.u32[2]), (Half(ll_v2.u32[1]) << 16) | Half(ll_v2.u32[0]),
                         (Half(v31.u32[3]) << 16) | Half(v31.u32[2]), (Half(v31.u32[1]) << 16) | Half(v31.u32[0])};
  uint8_t* const o = ::banjo::hot::Raw(base, d);
  for (int k = 0; k < 6; ++k) {
    const uint32_t b = __builtin_bswap32(w[k]);
    std::memcpy(o + 4 * k, &b, 4);
  }
  if constexpr (kLast) {
    Splat(ll_v12, w[2]);
    Splat(ll_v13, w[4]);
    Splat(ll_v0, w[5]);
  }
#endif
  if constexpr (kLast) {
    ctx.v0 = ll_v0;
    ctx.v1 = ll_v1;
    ctx.v2 = ll_v2;
    ctx.v3 = ll_v3;
    ctx.v4 = ll_v4;
    ctx.v5 = ll_v5;
    ctx.v6 = ll_v6;
    ctx.v7 = ll_v7;
    ctx.v8 = ll_v8;
    ctx.v9 = ll_v9;
    ctx.v10 = ll_v10;
    ctx.v11 = ll_v11;
    ctx.v12 = ll_v12;
    ctx.v13 = ll_v13;
  }
  return true;
}

template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kN8227D090)) [[unlikely]] return false;
  using pgr3::LdW;
  using pgr3wm::Overlap;
  const uint32_t sp0 = ctx.r1.u32, frame = sp0 - 352u;
  const uint32_t pose = ctx.r3.u32, out0 = ctx.r4.u32;

  // Declines, before anything is written. stk: every stack byte this call and its callees write or this call reads
  // (r1-1024 .. r1+32: the frame, r1+372 / r1+380, sub_8227C300's frame and sub_8227BE80's red zone below it).
  if ((sp0 & 0xFu) != 0 || sp0 < 0x2000u || sp0 > 0xFFFFF000u) [[unlikely]] return false;
  const uint64_t stk = uint64_t(sp0) - 1024u, stkn = 1056;
  if (Overlap(pose, 752, stk, stkn)) [[unlikely]] return false;  // +0 / +16 read after stores, +748 written
  const uint32_t skel = LdW(base, pose);
  if (Overlap(skel, 4, stk, stkn)) [[unlikely]] return false;     // the count word is read after three stores
  const uint32_t n = LdW(base, skel);
  const uint32_t grec = LdW(base, pose + 16u);
  const bool loop = int32_t(n) > 0;
  const uint32_t dst = out0 & ~3u;  // the stvewx addresses of bone i: (r4 + 24 i) & ~3 = (r4 & ~3) + 24 i
  if (loop) {
    if (n >= (1u << 24)) [[unlikely]] return false;
    const uint64_t rb = 28ull * n, ob = 24ull * n, b0 = uint64_t(skel) + 1744u;
    if (uint64_t(grec) + rb > 0x100000000ull || b0 + rb > 0x100000000ull || uint64_t(dst) + ob > 0x100000000ull)
        [[unlikely]]
      return false;
    if (!detail::Straight(grec, uint32_t(rb)) || !detail::Straight(uint32_t(b0), uint32_t(rb)) ||
        !detail::Straight(dst, uint32_t(ob)))
        [[unlikely]]
      return false;
    if (Overlap(grec, rb, stk, stkn) || Overlap(b0, rb, stk, stkn) || Overlap(dst, ob, stk, stkn) ||
        Overlap(grec, rb, pose, 20) || Overlap(dst, ob, pose, 20))
        [[unlikely]]
      return false;
  }
  s.Hand(kN8227D090, loop ? n : 0u);

  // stwu r1,-352(r1); stw r31,372(r1); stw r30,380(r1); addi r4,r29,-1; bl sub_8227C300.
  bool chained = true;
  REX_CHAIN_STORE(chained = pgr3wm::W32(s, base, frame, sp0));
  if (!chained) [[unlikely]] return true;
  ctx.r1.u32 = frame;
  if (!pgr3wm::W32(s, base, frame + 372u, pose) || !pgr3wm::W32(s, base, frame + 380u, out0)) [[unlikely]]
    return true;
  ctx.r4.s64 = int64_t(uint64_t(n)) + -1;
  C::sub_8227C300(ctx, base, s);
  if (s.Stopped()) return true;
  // sub_8227C300 restores r1 (its stwu / addi pair); the original's r1-relative registers are 64-bit adds to it.
  const uint64_t r1f = ctx.r1.u64;
  ctx.r10.s64 = 0;
  if (!pgr3wm::W32(s, base, frame + 80u, 0)) [[unlikely]] return true;
  if (!loop) {
    ctx.r1.u64 = r1f + 352u;
    return true;
  }

  Env e;
  e.skel = skel;  // the pose's +0 and +16 as read before the call: sub_8227C300 does not write them (the declines)
  e.grec = grec;
  e.frame = frame;
  simde_mm_store_si128((simde__m128i*)e.v1.u32, simde_mm_set1_epi32(int(0xFFFFFFFF)));
  simde_mm_store_si128((simde__m128i*)e.v9.u32, simde_mm_set1_epi32(int(0x0)));
  {
    simde__m128i a = simde_mm_load_si128((simde__m128i*)e.v1.u8);
    simde__m128i b = simde_mm_load_si128((simde__m128i*)e.v1.u8);
    simde__m128i shift = simde_mm_and_si128(b, simde_mm_set1_epi32(0x1F));
    simde_mm_store_si128((simde__m128i*)e.v5.u8, REX_SLLV_31(a, shift));
  }
  ctx.fpscr.enableFlushMode();  // the original's, before the first vmsum4fp128 of every bone (nothing turns it off)
  const uint32_t bytes = 24u * n;
  if (!s.Note(dst, bytes)) [[unlikely]] return true;
  const uint32_t last = n - 1u;
  for (uint32_t i = 0; i < last; ++i) Bone<false>(ctx, base, s, e, i, dst + 24u * i);
  if (!Bone<true>(ctx, base, s, e, last, dst + 24u * last)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, bytes);

  // The loop's end: stw r30,380(r1) (r4 + 24 n), stw r10,80(r1) (n); the registers as the last bone leaves them.
  const uint32_t outLast = out0 + 24u * last;
  if (!pgr3wm::W32(s, base, frame + 380u, outLast + 24u) || !pgr3wm::W32(s, base, frame + 80u, n)) [[unlikely]]
    return true;
  ctx.r3.u64 = outLast;
  ctx.r4.u64 = r1f + 176u;
  ctx.r5.u64 = last;
  ctx.r6.u64 = r1f + 208u;
  ctx.r7.u64 = r1f + 192u;
  ctx.r8.u64 = 4;
  ctx.r9.u64 = 4;
  ctx.r10.u64 = uint64_t(last) + 1u;
  ctx.r1.u64 = r1f + 352u;
  return true;
}

}  // namespace n_8227D090
