namespace pgr4rv2 {

using namespace pgr4rv;

// The room's store cards: a page whose card Renut reads is one of pages > 0x9FFFE or 0x7F000..0x80000 (banjo_hot_common.h's CardPage;
// the REX_CARD_RANGE_PLAIN form reads 0x9FFFF.. too). CardPage on every other page is a compare and nothing else, and the late
// network's 26 sections made about 110 such calls (LateState::Cards, the stages' CardW / CardRing): when the whole room lies
// outside those pages (below 0x7F000000, or in 0x80000000..0x9FFFEFFF) none of them can do anything and they are skipped.
struct Call2 : Call {
  bool live;
  [[gnu::always_inline]] void CardW(u32 off) const {
    if (live) Call::CardW(off);
  }
  [[gnu::always_inline]] void CardRing(u32 line_off, u32 N, u32 w, u32 n) const {
    if (live) Call::CardRing(line_off, N, w, n);
  }
};
[[gnu::always_inline]] inline bool RoomCardsLive(u32 room, u32 len) {
  const u32 p0 = room >> 12, p1 = uint32_t((uint64_t(room) + len - 1) >> 12);
  return !(p1 <= 0x7EFFFu || (p0 >= 0x80000u && p1 <= 0x9FFFEu));
}
using I4 = int32_t __attribute__((vector_size(16)));
using U4 = uint32_t __attribute__((vector_size(16)));

// A float word as lfs / stfs leave it: a signalling NaN comes out quiet (four lanes).
[[gnu::always_inline]] inline F4 Q4(F4 x) {
  U4 w = std::bit_cast<U4>(x);
  const U4 snan = (U4)(((w & 0x7FC00000u) == 0x7F800000u) & ((w & 0x003FFFFFu) != 0u));
  w |= snan & 0x00400000u;
  return std::bit_cast<F4>(w);
}

// One chain of the crossfade, in units of the binade's ulp: value_j = float(m0 + j * d) * u. Prepares (m0, d, u);
// false when the 256 steps (+ the one step the loop's last iteration still takes) do not stay inside the binade.
// dec: value -= step (xf), else value += step (g).
struct Jump {
  int32_t m0, d;
  float u;
  float end;  // the value after 256 steps
};
[[gnu::always_inline]] inline bool MakeJump(float x0, float step, bool dec, Jump& J) {
  const uint32_t xb = std::bit_cast<uint32_t>(x0), sb = std::bit_cast<uint32_t>(step);
  const uint32_t e = (xb >> 23) & 0xFF, es = (sb >> 23) & 0xFF;
  if (e < 40 || e > 200 || es == 0 || es >= 255 || (sb >> 31)) return false;  // zero, denormal, huge, non-finite: serial
  if (e <= es) return false;                                                    // |x| near the step: crosses binades
  const uint32_t sh = e - es;                                                   // t = S / 2^sh, S = the step's 24-bit mantissa
  const uint32_t S = (sb & 0x7FFFFFu) | 0x800000u;
  uint32_t R;
  if (sh >= 32) {
    R = 0;  // t < 2^-8: the step is lost to rounding, the value never moves
  } else {
    const uint32_t rem = S & ((1u << sh) - 1u);
    if (rem == (1u << (sh - 1))) return false;  // a tie: round-half-even depends on the parity of the value
    R = (S + (1u << (sh - 1))) >> sh;
  }
  const bool neg = (xb >> 31) != 0;
  const int32_t mag = int32_t((xb & 0x7FFFFFu) | 0x800000u);
  const int32_t m0 = neg ? -mag : mag;
  // value moves by -R (dec) or +R (inc) units: m_{j+1} = m_j + d
  const int32_t d = dec ? -int32_t(R) : int32_t(R);
  const int64_t m256 = int64_t(m0) + 256 * int64_t(d);
  // |m| must stay below 2^24 while it grows (sum < 2^(p+1)), and above 2^23 while it shrinks (difference >= 2^p)
  const int64_t a256 = m256 < 0 ? -m256 : m256;
  const bool shrinks = (dec != neg);  // the magnitude falls: positive xf stepping down, negative g stepping up
  if (shrinks ? (a256 < (1 << 23) + 1 || (m256 < 0) != (m0 < 0)) : a256 >= (1 << 24)) return false;
  J.m0 = m0;
  J.d = d;
  J.u = std::bit_cast<float>(uint32_t(e - 23) << 23);  // 2^(e - 127 - 23)
  J.end = float(int32_t(m256)) * J.u;
  return true;
}


// occlusion_t<float, 2>::preprocess (as pgr4rv::Occlusion, cards gated)
inline void Occlusion2(const Call2& c, u32 o_off, const float* in, float* out, const Consts& k) {
  u8* const o = c.r + o_off;
  const float a = LdF(o + 28), gain = LdF(o + 24);
  float s2 = LdF(o + 20), s1 = LdF(o + 16);
  const float oma = k.one - a;
  const float g = gain * oma;
  out[0] = Q(s2);
  for (u32 j = 0; j < 256; ++j) {
    const float x = in[j];
    const float as1 = a * s1, as2 = a * s2;
    const float n1 = (j & 3) == 0 ? Fm(a, s1, x * g) : Fm(x * gain, oma, as1);
    const float n2 = Fm(g, s1, as2);
    s1 = n1;
    s2 = n2;
    out[j + 1] = n2;
  }
  StF(o + 16, s1);
  StF(o + 20, s2);
  c.CardW(o_off + 16);
  c.CardW(o_off + 20);
}


// What limits the block path (REWRITE round 2). A two-tap line's FIRST tap (d0) feeds the network (s7, s14, s20, s27 history); its
// SECOND tap (d1) only feeds the final output mix and the next block's y1 state (tt.y1 is read by nothing else), so a short d1 (the
// game sets the four d1 to one value, the "reverb delay" prime capped at 4095, and to 1 when that parameter is 0) is no feedback:
// the block path reads tap 1 AFTER the block's line writes when 1 <= (d1 & 4095) < 256 (the sample j - d1 it needs is then written,
// and no later write of the block lands in the slot: positions written later are N - 255 .. N - 1 behind, never reached), and BEFORE
// them as before otherwise. Only d0 limits the block: all four d0 (mod 4096) 0 or >= 256 -> one block; else the smallest d0 below 256
// is the segment length (a multiple of 4; below 8 the per-sample code runs).
inline bool LateOk2(const LateState& st) {
  for (const LineTwoTap* t : {&st.tt6, &st.tt13, &st.tt19, &st.tt26}) {
    const u32 d = t->d0 & LineTwoTap::M;
    if (d != 0 && d < 256) return false;
  }
  return true;
}
inline u32 LateSegLen(const LateState& st) {
  u32 m = 256;
  for (const LineTwoTap* t : {&st.tt6, &st.tt13, &st.tt19, &st.tt26}) {
    const u32 d = t->d0 & LineTwoTap::M;
    if (d != 0 && d < m) m = d;
  }
  return m & ~3u;
}
[[gnu::always_inline]] inline bool Tap1After(const LineTwoTap& t) {
  const u32 d = t.d1 & LineTwoTap::M;
  return d != 0 && d < 256;
}
// the old rule's smallest wrapped delay over all eight taps (the histogram of counters 13..21)
inline u32 LateMinDelay(const LateState& st) {
  u32 m = 4095;
  for (const LineTwoTap* t : {&st.tt6, &st.tt13, &st.tt19, &st.tt26})
    for (u32 d : {t->d0, t->d1}) m = std::min<u32>(m, d & LineTwoTap::M);
  return m;
}
inline bool LateOldOk(const LateState& st) {
  for (const LineTwoTap* t : {&st.tt6, &st.tt13, &st.tt19, &st.tt26})
    for (u32 d : {t->d0, t->d1}) {
      d &= LineTwoTap::M;
      if (d != 0 && d < 256) return false;
    }
  return true;
}

// ---- ring lines without the per-group wrap test ----
// Every stage walks its delay lines four samples a group, K streams in lockstep (a tap read, a write). The current code
// tests every access for a ring wrap (and, cmp, branch, lsl: four instructions a stream a group, a third of the loop).
// A group straddles the end of a ring only when the stream's index is not a multiple of 4, and then once a window, so
// RunWindow cuts the 64 groups into runs in which no stream reaches its ring's end: the run's loop works on raw
// pointers, and the group at the end of a stream's ring goes through the checked group code (the current one).
template <u32 M, int K, class Fast, class Slow>
[[gnu::always_inline]] inline void RunWindow(const u32 (&pos)[K], Fast&& fast, Slow&& slow) {
  u32 j = 0;
  while (j < 256) {
    u32 p[K];
    u32 n = (256 - j) >> 2;
    for (int k = 0; k < K; ++k) {
      p[k] = (pos[k] + j) & M;
      n = std::min<u32>(n, (M + 1 - p[k]) >> 2);
    }
    if (n == 0) [[unlikely]] {
      slow(j);
      j += 4;
      continue;
    }
    fast(j, p, n);
    j += 4 * n;
  }
}

// threetap_t<float, N>::preprocess3 (as pgr4rv::ThreeTap)
template <u32 N>
inline void ThreeTap2(const Call2& c, u32 o_off, const float* in, float* out1, float* out2) {
  constexpr u32 M = N - 1;
  u8* const o = c.r + o_off;
  u8* const line = o + 44;
  const u32 d0 = Ld32(o + 0), d1 = Ld32(o + 12), d2 = Ld32(o + 24), w = Ld32(o + 36);
  const float c0 = LdF(o + 4), c1 = LdF(o + 16), c2 = LdF(o + 28);
  out1[0] = Q(LdF(o + 8));
  out2[0] = Q(LdF(o + 32));
  const bool alias = (in < out1 + 260 && out1 < in + 256) || (in < out2 + 260 && out2 < in + 256);
  if (GroupSafe<M>(d0) && GroupSafe<M>(d1) && GroupSafe<M>(d2) && !alias) {
    const F4 c0v = Splat(c0), c1v = Splat(c1), c2v = Splat(c2);
    const u32 pos[3] = {w - d0, w - d1, w - d2};
    RunWindow<M>(
        pos,
        [&](u32 j, const u32 (&p)[3], u32 n) {
          const u8* r0 = line + 4 * p[0];
          const u8* r1 = line + 4 * p[1];
          const u8* r2 = line + 4 * p[2];
          u8* wp = line + 4 * (w + j);
          const float* ip = in + j;
          float* o1 = out1 + j + 1;
          float* o2 = out2 + j + 1;
          for (u32 g = 0; g < n; ++g) {
            const F4 t0 = LdF4(r0), t1 = LdF4(r1), t2 = LdF4(r2);
            StF4(wp, At<F4>(ip));
            Put(o2, t2 * c2v);
            Put(o1, Fm(t1, c1v, t0 * c0v));
            r0 += 16; r1 += 16; r2 += 16; wp += 16; ip += 4; o1 += 4; o2 += 4;
          }
        },
        [&](u32 j) {
          const F4 t0 = LineLd4<M>(line, w - d0 + j);
          const F4 t1 = LineLd4<M>(line, w - d1 + j);
          const F4 t2 = LineLd4<M>(line, w - d2 + j);
          StF4(line + 4 * (w + j), At<F4>(in + j));
          Put(out2 + j + 1, t2 * c2v);
          Put(out1 + j + 1, Fm(t1, c1v, t0 * c0v));
        });
  } else {
    for (u32 j = 0; j < 256; ++j) {
      const float t0 = LdF(line + 4 * ((w - d0 + j) & M));
      const float t1 = LdF(line + 4 * ((w - d1 + j) & M));
      const float t2 = LdF(line + 4 * ((w - d2 + j) & M));
      StF(line + 4 * (w + j), in[j]);
      out2[j + 1] = t2 * c2;
      out1[j + 1] = Fm(t1, c1, t0 * c0);
    }
  }
  StF(o + 8, Q(out1[256]));
  StF(o + 32, Q(out2[256]));
  St32(o + 36, (w + 256) & M);
  c.CardW(o_off + 8);
  c.CardW(o_off + 32);
  c.CardW(o_off + 36);
  c.CardRing(o_off + 44, N, w, 256);
}

// allpass_t<float, N> over a block (as pgr4rv::AllpassRun)
template <u32 N>
inline void AllpassRun2(const Call2& c, u32 o_off, const float* x, float* y) {
  constexpr u32 M = N - 1;
  u8* const o = c.r + o_off;
  u8* const line = o + 24;
  const u32 d = Ld32(o + 0), w = Ld32(o + 16);
  const float b = LdF(o + 4), a = LdF(o + 8);
  y[0] = Q(LdF(o + 12));
  if (GroupSafe<M>(d)) {
    const F4 av = Splat(a), bv = Splat(b);
    const u32 pos[2] = {w - d, w};
    RunWindow<M>(
        pos,
        [&](u32 j, const u32 (&p)[2], u32 n) {
          const u8* r0 = line + 4 * p[0];
          u8* wp = line + 4 * p[1];
          const float* xp = x + j;
          float* yp = y + j + 1;
          for (u32 g = 0; g < n; ++g) {
            const F4 t = LdF4(r0);
            const F4 v = Fm(av, t, At<F4>(xp));
            StF4(wp, v);
            Put(yp, Fm(bv, v, t));
            r0 += 16; wp += 16; xp += 4; yp += 4;
          }
        },
        [&](u32 j) {
          const F4 t = LineLd4<M>(line, w - d + j);
          const F4 v = Fm(av, t, At<F4>(x + j));
          LineSt4<M>(line, w + j, v);
          Put(y + j + 1, Fm(bv, v, t));
        });
  } else {
    for (u32 j = 0; j < 256; ++j) {
      const float t = LdF(line + 4 * ((w - d + j) & M));
      const float v = Fm(a, t, x[j]);
      StF(line + 4 * ((w + j) & M), v);
      y[j + 1] = Fm(b, v, t);
    }
  }
  StF(o + 12, Q(y[256]));
  St32(o + 16, (w + 256) & M);
  c.CardW(o_off + 12);
  c.CardW(o_off + 16);
  c.CardRing(o_off + 24, N, w, 256);
}
template <u32 N>
inline void AllpassInPlace2(const Call2& c, u32 o_off, float* io) {
  alignas(16) float y[260];
  AllpassRun2<N>(c, o_off, io, y);
  std::memcpy(io, y, 257 * sizeof(float));
}
inline void Allpass512Out2(const Call2& c, u32 o_off, float* in, float* out) {
  alignas(16) float y[260];
  AllpassRun2<512>(c, o_off, in, y);
  std::memcpy(out, y, 256 * sizeof(float));
  in[256] = y[256];
}

// twotap_t<float, 1024>::preprocess (as pgr4rv::TwoTap1024)
inline void TwoTap1024v2(const Call2& c, u32 o_off, const float* in, float* out1, float* out2) {
  constexpr u32 M = 1023;
  u8* const o = c.r + o_off;
  u8* const line = o + 32;
  const u32 d0 = Ld32(o + 0), d1 = Ld32(o + 12), w = Ld32(o + 24);
  const float c0 = LdF(o + 4), c1 = LdF(o + 16);
  out1[0] = Q(LdF(o + 8));
  out2[0] = Q(LdF(o + 20));
  const bool alias = (in < out1 + 260 && out1 < in + 256) || (in < out2 + 260 && out2 < in + 256);
  if (GroupSafe<M>(d0) && GroupSafe<M>(d1) && !alias) {
    const F4 c0v = Splat(c0), c1v = Splat(c1);
    const u32 pos[2] = {w - d0, w - d1};
    RunWindow<M>(
        pos,
        [&](u32 j, const u32 (&p)[2], u32 n) {
          const u8* r0 = line + 4 * p[0];
          const u8* r1 = line + 4 * p[1];
          u8* wp = line + 4 * (w + j);
          const float* ip = in + j;
          float* o1 = out1 + j + 1;
          float* o2 = out2 + j + 1;
          for (u32 g = 0; g < n; ++g) {
            const F4 t0 = LdF4(r0), t1 = LdF4(r1);
            StF4(wp, At<F4>(ip));
            Put(o1, t0 * c0v);
            Put(o2, t1 * c1v);
            r0 += 16; r1 += 16; wp += 16; ip += 4; o1 += 4; o2 += 4;
          }
        },
        [&](u32 j) {
          const F4 t0 = LineLd4<M>(line, w - d0 + j);
          const F4 t1 = LineLd4<M>(line, w - d1 + j);
          StF4(line + 4 * (w + j), At<F4>(in + j));
          Put(out1 + j + 1, t0 * c0v);
          Put(out2 + j + 1, t1 * c1v);
        });
  } else {
    for (u32 j = 0; j < 256; ++j) {
      const float t0 = LdF(line + 4 * ((w - d0 + j) & M));
      const float t1 = LdF(line + 4 * ((w - d1 + j) & M));
      StF(line + 4 * (w + j), in[j]);
      out1[j + 1] = t0 * c0;
      out2[j + 1] = t1 * c1;
    }
  }
  StF(o + 8, Q(out1[256]));
  StF(o + 20, Q(out2[256]));
  St32(o + 24, (w + 256) & M);
  c.CardW(o_off + 8);
  c.CardW(o_off + 20);
  c.CardW(o_off + 24);
  c.CardRing(o_off + 32, 1024, w, 256);
}

// vardelay_t<float, N>::preprocess: as pgr4rv::VarDelay (same bytes, same registers), steady state vectorised.
template <u32 N, bool kCopyPath>
inline void VarDelay2(const Call2& c, u32 o_off, const float* in, float* out, const Consts& k, float* fct) {
  constexpr u32 M = N - 1;
  u8* const o = c.r + o_off;
  u8* const line = o + 32;
  out[0] = Q(LdF(o + 20));
  const u32 w = Ld32(o + 24);
  u32 dA = Ld32(o + 8);
  u32 dB = Ld32(o + 12);
  float xf = LdF(o + 4);
  const bool fading = (dA - dB > 4u) || (dB - dA > 4u);
  const u32 fw = u32(uint64_t(rex::ppc::fctidz(double(xf * k.fade_scale))));
  std::memcpy(fct, &fw, 4);
  const u32 n = fw >> 1;
  if (n < 256) {
    PGR4_FAST_STAT(6);
    pgr4rv::VarDelay<N, kCopyPath>(c, o_off, in, out, k, fct);  // the crossfade end: the current code, unchanged
    return;
  }
  if constexpr (kCopyPath) {
    const u32 wa = w - dA, wb = w - dB;
    if (w + 256 < N && wb + 256 < N && wa + 256 < N && int32_t(wb) >= 0 && int32_t(wa) >= 0 && !fading) {
      PGR4_FAST_STAT(5);
      // The vector copy (65 chunks of 16 bytes, each read before it is written): the line gets in[0..260) (byte
      // swapped), out[1..261) the old line from w - dB (swapped to host order). Two 16-byte loads, two swaps, two
      // stores a chunk (the current code moves the input word by word).
      u8* dst = line + 4 * w;
      const u8* src = line + 4 * wb;
      for (u32 ch = 0; ch < 65; ++ch) {
        const F4 old = LdF4(src + 16 * ch);
        StF4(dst + 16 * ch, At<F4>(in + 4 * ch));  // raw bits of in[] to the line, swapped (Ld/StF4 swap both ways)
        Put(out + 1 + 4 * ch, old);
      }
      St32(o + 24, w + 256);
      StF(o + 4, xf - k.copy_step);
      StF(o + 20, Q(out[256]));
      c.CardW(o_off + 24);
      c.CardW(o_off + 4);
      c.CardW(o_off + 20);
      c.CardRing(o_off + 32, N, w, 260);
      return;
    }
  }
  // Steady state: out = B * xf + A * (1 - xf), xf stepping each sample.
  const float g0 = k.one - xf;
  const intptr_t cf = (reinterpret_cast<intptr_t>(in) - reinterpret_cast<intptr_t>(out)) / 4;
  const bool alias_ok = cf >= 1 || cf <= -256;  // reads ahead of every earlier write (in >= out + 1), or disjoint
  if (GroupSafe<M>(dA) && GroupSafe<M>(dB) && alias_ok) [[likely]] {
    Jump jx, jg;
    const bool jump = MakeJump(xf, k.step, true, jx) && MakeJump(g0, k.step, false, jg);
    float xfEnd;
    if (jump) [[likely]] {
      PGR4_FAST_STAT(7);
      xfEnd = jx.end;
      const I4 lane = {0, 1, 2, 3};
      I4 mx = jx.m0 + lane * jx.d, mg = jg.m0 + lane * jg.d;
      const I4 stepx = I4{jx.d, jx.d, jx.d, jx.d} * 4, stepg = I4{jg.d, jg.d, jg.d, jg.d} * 4;
      const F4 ux = Splat(jx.u), ug = Splat(jg.u);
      const u32 pos[2] = {w - dA, w - dB};
      RunWindow<M>(
          pos,
          [&](u32 j, const u32 (&p)[2], u32 n) {
            const u8* ra = line + 4 * p[0];
            const u8* rb = line + 4 * p[1];
            u8* wp = line + 4 * (w + j);
            const float* ip = in + j;
            float* op = out + j + 1;
            for (u32 g = 0; g < n; ++g) {
              const F4 a = LdF4(ra), b = LdF4(rb);
              const F4 x = At<F4>(ip);
              const F4 xv = __builtin_convertvector(mx, F4) * ux;
              const F4 gv = __builtin_convertvector(mg, F4) * ug;
              StF4(wp, Q4(x));
              Put(op, Fm(b, xv, a * gv));
              mx += stepx;
              mg += stepg;
              ra += 16; rb += 16; wp += 16; ip += 4; op += 4;
            }
          },
          [&](u32 j) {
            const F4 a = LineLd4<M>(line, w - dA + j);
            const F4 b = LineLd4<M>(line, w - dB + j);
            const F4 x = At<F4>(in + j);
            const F4 xv = __builtin_convertvector(mx, F4) * ux;
            const F4 gv = __builtin_convertvector(mg, F4) * ug;
            StF4(line + 4 * (w + j), Q4(x));
            Put(out + j + 1, Fm(b, xv, a * gv));
            mx += stepx;
            mg += stepg;
          });
    } else {
      PGR4_FAST_STAT(3);
      alignas(16) float xs[256], gs[256];
      float xq = xf, g = g0;
      for (u32 j = 0; j < 256; ++j) {
        xs[j] = xq;
        gs[j] = g;
        g = g + k.step;
        xq = xq - k.step;
      }
      xfEnd = xq;
      const u32 pos[2] = {w - dA, w - dB};
      RunWindow<M>(
          pos,
          [&](u32 j, const u32 (&p)[2], u32 n) {
            const u8* ra = line + 4 * p[0];
            const u8* rb = line + 4 * p[1];
            u8* wp = line + 4 * (w + j);
            const float* ip = in + j;
            for (u32 g = 0; g < n; ++g) {
              const F4 a = LdF4(ra), b = LdF4(rb);
              StF4(wp, Q4(At<F4>(ip)));
              Put(out + j + 4 * g + 1, Fm(b, At<F4>(xs + j + 4 * g), a * At<F4>(gs + j + 4 * g)));
              ra += 16; rb += 16; wp += 16; ip += 4;
            }
          },
          [&](u32 j) {
            const F4 a = LineLd4<M>(line, w - dA + j);
            const F4 b = LineLd4<M>(line, w - dB + j);
            StF4(line + 4 * (w + j), Q4(At<F4>(in + j)));
            Put(out + j + 1, Fm(b, At<F4>(xs + j), a * At<F4>(gs + j)));
          });
    }
    PGR4_FAST_STAT(2);
    StF(o + 4, xfEnd);
  } else {
    PGR4_FAST_STAT(4);
    alignas(16) float xs[256], gs[256];
    float xq = xf, g = g0;
    for (u32 j = 0; j < 256; ++j) {
      xs[j] = xq;
      gs[j] = g;
      g = g + k.step;
      xq = xq - k.step;
    }
    for (u32 j = 0; j < 256; ++j) {
      const float a = LdF(line + 4 * ((w - dA + j) & M));
      const float b = LdF(line + 4 * ((w - dB + j) & M));
      StF(line + 4 * (w + j), Q(in[j]));
      out[j + 1] = Fm(b, xs[j], a * gs[j]);
    }
    StF(o + 4, xq);
  }
  St32(o + 24, (w + 256) & M);
  StF(o + 20, Q(out[256]));
  c.CardW(o_off + 4);
  c.CardW(o_off + 20);
  c.CardW(o_off + 24);
  c.CardRing(o_off + 32, N, w, 256);
}

// RunWindow over `len` samples (a multiple of 4)
template <u32 M, int K, class Fast, class Slow>
[[gnu::always_inline]] inline void RunWindowN(const u32 (&pos)[K], u32 len, Fast&& fast, Slow&& slow) {
  u32 j = 0;
  while (j < len) {
    u32 p[K];
    u32 n = (len - j) >> 2;
    for (int k = 0; k < K; ++k) {
      p[k] = (pos[k] + j) & M;
      n = std::min<u32>(n, (M + 1 - p[k]) >> 2);
    }
    if (n == 0) [[unlikely]] {
      slow(j);
      j += 4;
      continue;
    }
    fast(j, p, n);
    j += 4 * n;
  }
}

template <class Sec, class Out>
inline void HistFirBlock2(Sec& sec, const float* x, float* y, Out out, u32 len) {
  alignas(16) float hx[260];
  hx[0] = sec.h.h1;
  hx[1] = sec.h.h0;
  std::memcpy(hx + 2, x, len * sizeof(float));
  const float* const tap = sec.h.second ? hx : hx + 1;
  y[0] = sec.y;
  for (u32 j = 0; j < len; j += 4) Put(y + j + 1, out(At<F4>(tap + j), At<F4>(x + j)));
  sec.h.h0 = x[len - 1];
  sec.h.h1 = x[len - 2];
  sec.y = y[len];
}
inline void TapBlock2(LineTwoTap& t, float* y0, float* y1, u32 len, bool defer1) {
  constexpr u32 M = LineTwoTap::M;
  u8* const line = t.line;
  const u32 r0 = t.w - t.d0, r1 = t.w - t.d1;
  const F4 c0 = Splat(t.c0), c1 = Splat(t.c1);
  y0[0] = t.y0;
  y1[0] = t.y1;
  if (defer1) {  // tap 1 is read after the block's writes (TapRead1After)
    const u32 pos[1] = {r0};
    RunWindowN<M>(pos, len,
        [&](u32 j, const u32 (&p)[1], u32 n) {
          const u8* a = line + 4 * p[0];
          float* o0 = y0 + j + 1;
          for (u32 g = 0; g < n; ++g) {
            Put(o0, LdF4(a) * c0);
            a += 16; o0 += 4;
          }
        },
        [&](u32 j) { Put(y0 + j + 1, LineLd4<M>(line, r0 + j) * c0); });
    t.y0 = y0[len];
    return;
  }
  const u32 pos[2] = {r0, r1};
  RunWindowN<M>(pos, len,
      [&](u32 j, const u32 (&p)[2], u32 n) {
        const u8* a = line + 4 * p[0];
        const u8* b = line + 4 * p[1];
        float* o0 = y0 + j + 1;
        float* o1 = y1 + j + 1;
        for (u32 g = 0; g < n; ++g) {
          Put(o0, LdF4(a) * c0);
          Put(o1, c1 * LdF4(b));
          a += 16; b += 16; o0 += 4; o1 += 4;
        }
      },
      [&](u32 j) {
        Put(y0 + j + 1, LineLd4<M>(line, r0 + j) * c0);
        Put(y1 + j + 1, c1 * LineLd4<M>(line, r1 + j));
      });
  t.y0 = y0[len];
  t.y1 = y1[len];
}
// tap 1 of a block whose line writes are done: the line slot of sample j - d1 holds what the per-sample code read at sample j.
// w0 is the line's write index before the block.
inline void TapRead1After(LineTwoTap& t, u32 w0, float* y1, u32 len) {
  constexpr u32 M = LineTwoTap::M;
  u8* const line = t.line;
  const u32 r1 = w0 - t.d1;
  const F4 c1 = Splat(t.c1);
  const u32 pos[1] = {r1};
  RunWindowN<M>(pos, len,
      [&](u32 j, const u32 (&p)[1], u32 n) {
        const u8* b = line + 4 * p[0];
        float* o1 = y1 + j + 1;
        for (u32 g = 0; g < n; ++g) {
          Put(o1, c1 * LdF4(b));
          b += 16; o1 += 4;
        }
      },
      [&](u32 j) { Put(y1 + j + 1, c1 * LineLd4<M>(line, r1 + j)); });
  t.y1 = y1[len];
}
template <class F>
inline void TapWriteBlock2(LineTwoTap& t, F value, u32 len) {
  constexpr u32 M = LineTwoTap::M;
  u8* const line = t.line;
  const u32 w = t.w;
  const u32 pos[1] = {w};
  RunWindowN<M>(pos, len,
      [&](u32 j, const u32 (&p)[1], u32 n) {
        u8* wp = line + 4 * p[0];
        for (u32 g = 0; g < n; ++g) {
          StF4(wp, value.template operator()<F4>(j + 4 * g));
          wp += 16;
        }
      },
      [&](u32 j) { LineSt4<M>(line, w + j, value.template operator()<F4>(j)); });
  t.w = (w + len) & M;
}
template <class Line, class In, class Out>
inline void AllpassBlock2(Line& l, float* y, In in, Out out, u32 len) {
  constexpr u32 M = Line::M;
  u8* const line = l.line;
  const u32 d = l.d;
  const float a = l.a, b = l.b;
  u32 w = l.w;
  y[0] = l.y;
  if (GroupSafe<M>(d)) {
    const F4 a4 = Splat(a), b4 = Splat(b);
    const u32 pos[2] = {w - d, w};
    RunWindowN<M>(pos, len,
        [&](u32 j, const u32 (&p)[2], u32 n) {
          const u8* r0 = line + 4 * p[0];
          u8* wp = line + 4 * p[1];
          for (u32 g = 0; g < n; ++g) {
            const F4 t = LdF4(r0);
            const F4 v = in(j + 4 * g, t, a4);
            StF4(wp, v);
            Put(y + j + 4 * g + 1, out(v, t, b4));
            r0 += 16; wp += 16;
          }
        },
        [&](u32 j) {
          const F4 t = LineLd4<M>(line, w + j - d);
          const F4 v = in(j, t, a4);
          LineSt4<M>(line, w + j, v);
          Put(y + j + 1, out(v, t, b4));
        });
    w = (w + len) & M;
  } else {
    for (u32 j = 0; j < len; ++j) {
      const float t = LdF(line + 4 * ((w - d) & M));
      const float v = in(j, t, a);
      StF(line + 4 * w, v);
      w = (w + 1) & M;
      y[j + 1] = out(v, t, b);
    }
  }
  l.w = w;
  l.y = y[len];
}
template <class In, class Mix, class Out>
inline void AllpassCBlock2(LineAllpassC& l, float* y, In in, Mix mix, Out out, u32 len) {
  constexpr u32 M = LineAllpassC::M;
  u8* const line = l.line;
  const u32 d = l.d;
  const float a = l.a, b = l.b, cc = l.cc;
  u32 w = l.w;
  y[0] = l.y;
  if (GroupSafe<M>(d)) {
    const F4 a4 = Splat(a), b4 = Splat(b), c4 = Splat(cc);
    const u32 pos[2] = {w - d, w};
    RunWindowN<M>(pos, len,
        [&](u32 j, const u32 (&p)[2], u32 n) {
          const u8* r0 = line + 4 * p[0];
          u8* wp = line + 4 * p[1];
          for (u32 g = 0; g < n; ++g) {
            const F4 x = in.template operator()<F4>(j + 4 * g);
            const F4 t = LdF4(r0);
            StF4(wp, mix(t, a4, x));
            Put(y + j + 4 * g + 1, out(x, t, b4, c4));
            r0 += 16; wp += 16;
          }
        },
        [&](u32 j) {
          const F4 x = in.template operator()<F4>(j);
          const F4 t = LineLd4<M>(line, w + j - d);
          LineSt4<M>(line, w + j, mix(t, a4, x));
          Put(y + j + 1, out(x, t, b4, c4));
        });
    w = (w + len) & M;
  } else {
    for (u32 j = 0; j < len; ++j) {
      const float x = in.template operator()<float>(j);
      const float t = LdF(line + 4 * ((w - d) & M));
      StF(line + 4 * w, mix(t, a, x));
      w = (w + 1) & M;
      y[j + 1] = out(x, t, b, cc);
    }
  }
  l.w = w;
  l.y = y[len];
}

inline void LateSeg2(LateState& st, const LateIo& io, u32 len, u32 gs, float tap_in, float late_out, float (*Y)[260]) {
  float* const al5 = io.al5;
  float* const ar5 = io.ar5;
  float* const al6p = io.al6p;
  float* const ar6p = io.ar6p;
  const float* const l3 = io.l3;
  const float* const r3 = io.r3;

  const bool df6 = Tap1After(st.tt6), df13 = Tap1After(st.tt13), df19 = Tap1After(st.tt19), df26 = Tap1After(st.tt26);
  const u32 w6 = st.tt6.w, w13 = st.tt13.w, w19 = st.tt19.w, w26 = st.tt26.w;
  TapBlock2(st.tt6, Y[kY6a], Y[kY6b], len, df6);
  TapBlock2(st.tt13, Y[kY13a], Y[kY13b], len, df13);
  TapBlock2(st.tt19, Y[kY19a], Y[kY19b], len, df19);
  TapBlock2(st.tt26, Y[kY26a], Y[kY26b], len, df26);
  {
    const F4 c7 = Splat(st.s7.c), c14 = Splat(st.s14.c);
    HistFirBlock2(st.s7, Y[kY6a], Y[kY7], [c7](F4 h, F4) { return h * c7; }, len);
    HistFirBlock2(st.s14, Y[kY13a], Y[kY14], [c14](F4 h, F4) { return h * c14; }, len);
    const F4 c20 = Splat(st.s20.c), c20b = Splat(st.s20.c0);
    HistFirBlock2(st.s20, Y[kY19a], Y[kY20], [=](F4 h, F4 x) { return Fm(h, c20b, x * c20); }, len);
    const F4 c27 = Splat(st.s27.c), c27b = Splat(st.s27.c0);
    HistFirBlock2(st.s27, Y[kY26a], Y[kY27], [=](F4 h, F4 x) { return Fm(h, c27b, c27 * x); }, len);
  }
  {
    const float* y27 = Y[kY27];
    const float* y20 = Y[kY20];
    AllpassBlock2(
        st.ap1, Y[kY1],
        [=](u32 j, auto t, auto a) {
          using T = decltype(t);
          return (Fm(t, a, At<T>(al5 + j)) + At<T>(y27 + j)) + At<T>(y20 + j);
        },
        [](auto v, auto t, auto b) { return Fm(v, b, t); }, len);
    AllpassBlock2(
        st.ap8, Y[kY8],
        [=](u32 j, auto t, auto a) {
          using T = decltype(t);
          return Fm(t, a, At<T>(y27 + j) - At<T>(y20 + j)) + At<T>(ar5 + j);
        },
        [](auto v, auto t, auto b) { return Fm(b, v, t); }, len);
  }
  {
    const float* y1 = Y[kY1];
    const float* y8 = Y[kY8];
    AllpassBlock2(
        st.ap2, Y[kY2], [=](u32 j, auto t, auto a) { return Fm(t, a, At<decltype(t)>(y1 + j)); },
        [](auto v, auto t, auto b) { return Fm(b, v, t); }, len);
    AllpassBlock2(
        st.ap9, Y[kY9], [=](u32 j, auto t, auto a) { return Fm(t, a, At<decltype(t)>(y8 + j)); },
        [](auto v, auto t, auto b) { return Fm(b, v, t); }, len);
  }
  {
    const float* y2 = Y[kY2];
    const float* y9 = Y[kY9];
    float* x3 = Y[kX3];
    float* x10 = Y[kX10];
    for (u32 j = 0; j < len; j += 4) {
      Put(x3 + j, At<F4>(l3 + j) + At<F4>(y2 + j));
      Put(x10 + j, At<F4>(r3 + j) + At<F4>(y9 + j));
    }
    const F4 c3 = Splat(st.s3.c), c10 = Splat(st.s10.c);
    HistFirBlock2(st.s3, x3, Y[kY3], [c3](F4 h, F4 x) { return Fm(h, c3, x); }, len);
    HistFirBlock2(st.s10, x10, Y[kY10], [c10](F4 h, F4 x) { return Fm(h, c10, x); }, len);
  }
  {
    const float* y3 = Y[kY3];
    const float* y10 = Y[kY10];
    float* y4 = Y[kY4];
    float* y11 = Y[kY11];
    float* y5 = Y[kY5];
    float* y12 = Y[kY12];
    SecB p = st.s4, q = st.s11;
    SecC u = st.s5, v = st.s12;
    y4[0] = p.y;
    y11[0] = q.y;
    y5[0] = u.y;
    y12[0] = v.y;
    for (u32 j = 0; j < len; ++j) {
      const float hp = p.h.Tap();
      const float vp = Fm(hp, p.c2, y3[j]);
      y4[j + 1] = Fm(p.c1, vp, hp * p.c3);
      const float hq = q.h.Tap();
      const float vq = Fm(hq, q.c2, y10[j]);
      y11[j + 1] = Fm(q.c3, hq, q.c1 * vq);
      const float vu = Fm(u.h.Tap(), u.c0, y4[j]);
      y5[j + 1] = vu * u.c;
      const float vv = Fm(v.h.Tap(), v.c0, y11[j]);
      y12[j + 1] = v.c * vv;
      p.h.Push(vp);
      q.h.Push(vq);
      u.h.Push(vu);
      v.h.Push(vv);
    }
    p.y = y4[len];
    q.y = y11[len];
    u.y = y5[len];
    v.y = y12[len];
    st.s4 = p;
    st.s11 = q;
    st.s5 = u;
    st.s12 = v;
  }
  {
    const float* y5 = Y[kY5];
    const float* y12 = Y[kY12];
    const F4 g = Splat(tap_in);
    TapWriteBlock2(st.tt6, [=]<class T>(u32 j) { return At<T>(y5 + j) * g; }, len);
    TapWriteBlock2(st.tt13, [=]<class T>(u32 j) { return At<T>(y12 + j) * g; }, len);
    if (df6) TapRead1After(st.tt6, w6, Y[kY6b], len);
    if (df13) TapRead1After(st.tt13, w13, Y[kY13b], len);
  }
  {
    const float* y14 = Y[kY14];
    const float* y7 = Y[kY7];
    AllpassBlock2(
        st.ap15, Y[kY15],
        [=](u32 j, auto t, auto a) {
          using T = decltype(t);
          return (Fm(a, t, At<T>(ar6p + j)) + At<T>(y14 + j)) + At<T>(y7 + j);
        },
        [](auto v, auto t, auto b) { return Fm(b, v, t); }, len);
    AllpassBlock2(
        st.ap21, Y[kY21],
        [=](u32 j, auto t, auto a) {
          using T = decltype(t);
          return Fm(t, a, At<T>(y14 + j) - At<T>(y7 + j)) + At<T>(al6p + j);
        },
        [](auto v, auto t, auto b) { return Fm(v, b, t); }, len);
  }
  {
    const float* y15 = Y[kY15];
    const float* y21 = Y[kY21];
    AllpassCBlock2(
        st.apc16, Y[kY16], [=]<class T>(u32 j) { return At<T>(al6p + j) + At<T>(y15 + j); },
        [](auto t, auto a, auto x) { return Fm(a, t, x); },
        [](auto x, auto t, auto b, auto c) { return Fm(x, b, t * c); }, len);
    AllpassCBlock2(
        st.apc22, Y[kY22], [=]<class T>(u32 j) { return At<T>(ar6p + j) + At<T>(y21 + j); },
        [](auto t, auto a, auto x) { return Fm(t, a, x); },
        [](auto x, auto t, auto b, auto c) { return Fm(x, b, c * t); }, len);
  }
  {
    const float* y16 = Y[kY16];
    const float* y22 = Y[kY22];
    AllpassBlock2(
        st.ap17, Y[kY17], [=](u32 j, auto t, auto a) { return Fm(t, a, At<decltype(t)>(y16 + j)); },
        [](auto v, auto t, auto b) { return Fm(v, b, t); }, len);
    AllpassBlock2(
        st.ap23, Y[kY23], [=](u32 j, auto t, auto a) { return Fm(t, a, At<decltype(t)>(y22 + j)); },
        [](auto v, auto t, auto b) { return Fm(b, v, t); }, len);
  }
  {
    const float* y17 = Y[kY17];
    const float* y23 = Y[kY23];
    AllpassBlock2(
        st.ap18, Y[kY18],
        [=](u32 j, auto t, auto a) {
          using T = decltype(t);
          return Fm(a, t, At<T>(al6p + j)) + At<T>(y17 + j);
        },
        [](auto v, auto t, auto b) { return Fm(v, b, t); }, len);
    AllpassBlock2(
        st.ap25, Y[kY25],
        [=](u32 j, auto t, auto a) {
          using T = decltype(t);
          return Fm(t, a, At<T>(ar6p + j)) + At<T>(y23 + j);
        },
        [](auto v, auto t, auto b) { return Fm(b, v, t); }, len);
  }
  {
    const float* y18 = Y[kY18];
    const float* y25 = Y[kY25];
    TapWriteBlock2(st.tt19, [=]<class T>(u32 j) { return At<T>(l3 + j) + At<T>(y18 + j); }, len);
    TapWriteBlock2(st.tt26, [=]<class T>(u32 j) { return At<T>(r3 + j) + At<T>(y25 + j); }, len);
    if (df19) TapRead1After(st.tt19, w19, Y[kY19b], len);
    if (df26) TapRead1After(st.tt26, w26, Y[kY26b], len);
  }
  // the outputs the copy spills at the top of sample 255 (its outputs of sample 254): this segment holds them if gs <= 254 < gs + len
  if (gs <= 254 && 254 < gs + len) {
    const u32 q = 255 - gs;
    st.y17_last = Y[kY17][q];
    st.y22_last = Y[kY22][q];
    st.y23_last = Y[kY23][q];
    st.y25_last = Y[kY25][q];
    st.y26a_last = Y[kY26a][q];
  }
  {
    const float* y6b = Y[kY6b];
    const float* y13b = Y[kY13b];
    const float* y19b = Y[kY19b];
    const float* y26b = Y[kY26b];
    const F4 g = Splat(late_out);
    for (u32 j = 0; j < len; j += 4) {
      Put(ar5 + j, ((At<F4>(io.rmix + j) + At<F4>(y19b + j)) + At<F4>(y13b + j)) * g);
      Put(ar6p + j, At<F4>(y13b + j));
      Put(al6p + j, At<F4>(y6b + j));
      Put(al5 + j, ((At<F4>(io.lmix + j) + At<F4>(y26b + j)) + At<F4>(y6b + j)) * g);
    }
  }
}

// ---- the per-sample late network on rows (a d0 tap of 1..7) ----
// The per-sample code (pgr4rv::LatePerSample, 508-511 instructions a sample) reads and writes sixteen ring lines through
// masked indices, byte swapped, and keeps the lines' write indices in the state. Here every line is a row of host floats:
// read[j] is what the line shows sample j, write[j] what sample j stores. A line whose delay is 0 or >= 256 only reads old
// slots: read = the 256 slots (w - d + j) decoded up front, write = a second row, stored afterwards. A line with 1 <= d < 256
// reads what it wrote d samples ago: one row R of d + 256 floats, R[0..d) the old slots (w - d ..), read = R, write = R + d.
// Sample j is then the original statement sequence with `rd[j]` and `wr[j]` for Read() and Write(); no index, no mask, no swap,
// no card call in the loop; the rings are stored after the loop in vectors. The second taps (tt.y1) are not in the loop at all
// (they only feed the outputs): their rows are read before the stores (d1 outside 1..255) or after them (1..255) as in LateSeg2.
struct RowsScratch {
  alignas(16) float R[16][512 + 8];
};
inline RowsScratch& ThreadRows() {
  thread_local RowsScratch* s = nullptr;
  if (!s) s = new RowsScratch;
  return *s;
}
template <u32 M>
inline void LoadRow(const u8* line, u32 start, u32 n, float* out) {
  u32 j = 0;
  for (; j + 4 <= n; j += 4) Put(out + j, LineLd4<M>(line, start + j));
  for (; j < n; ++j) out[j] = LdF(line + 4 * ((start + j) & M));
}
template <u32 M>
inline void StoreRow(u8* line, u32 w, const float* row) {
  for (u32 j = 0; j < 256; j += 4) LineSt4<M>(line, w + j, At<F4>(row + j));
}
template <u32 M>
struct RowLine {
  float* rd;
  float* wr;
  void Prep(const u8* line, u32 w, u32 d, float* R) {
    d &= M;
    rd = R;
    if (d == 0 || d >= 256) {
      LoadRow<M>(line, w - d, 256, R);
      wr = R + 256;
    } else {
      LoadRow<M>(line, w - d, d, R);
      wr = R + d;
    }
  }
};

inline void LatePerSampleRows(LateState& state, const LateIo& io, float tap_in, float late_out, float (*Y)[260]) {
  RowsScratch& rs = ThreadRows();
  LateState st = state;
  RowLine<511> L1, L2, L8, L9;
  RowLine<2047> L15, L17, L21, L23, C16, C22;
  RowLine<1023> L18, L25;
  RowLine<4095> T6, T13, T19, T26;
  L1.Prep(st.ap1.line, st.ap1.w, st.ap1.d, rs.R[0]);
  L2.Prep(st.ap2.line, st.ap2.w, st.ap2.d, rs.R[1]);
  L8.Prep(st.ap8.line, st.ap8.w, st.ap8.d, rs.R[2]);
  L9.Prep(st.ap9.line, st.ap9.w, st.ap9.d, rs.R[3]);
  L15.Prep(st.ap15.line, st.ap15.w, st.ap15.d, rs.R[4]);
  L17.Prep(st.ap17.line, st.ap17.w, st.ap17.d, rs.R[5]);
  L21.Prep(st.ap21.line, st.ap21.w, st.ap21.d, rs.R[6]);
  L23.Prep(st.ap23.line, st.ap23.w, st.ap23.d, rs.R[7]);
  C16.Prep(st.apc16.line, st.apc16.w, st.apc16.d, rs.R[8]);
  C22.Prep(st.apc22.line, st.apc22.w, st.apc22.d, rs.R[9]);
  L18.Prep(st.ap18.line, st.ap18.w, st.ap18.d, rs.R[10]);
  L25.Prep(st.ap25.line, st.ap25.w, st.ap25.d, rs.R[11]);
  T6.Prep(st.tt6.line, st.tt6.w, st.tt6.d0, rs.R[12]);
  T13.Prep(st.tt13.line, st.tt13.w, st.tt13.d0, rs.R[13]);
  T19.Prep(st.tt19.line, st.tt19.w, st.tt19.d0, rs.R[14]);
  T26.Prep(st.tt26.line, st.tt26.w, st.tt26.d0, rs.R[15]);
  // tap 1 before the stores where it must be (d1 = 0, or >= 256: the old slot), its row 0 the state
  const bool df6 = Tap1After(st.tt6), df13 = Tap1After(st.tt13), df19 = Tap1After(st.tt19), df26 = Tap1After(st.tt26);
  const u32 w6 = st.tt6.w, w13 = st.tt13.w, w19 = st.tt19.w, w26 = st.tt26.w;
  const auto read1 = [&](LineTwoTap& t, float* y1, bool after) {
    y1[0] = t.y1;
    if (!after) TapRead1After(t, t.w, y1, 256);  // the same read, done before the stores: the slots are the old ones
  };
  read1(st.tt6, Y[kY6b], df6);
  read1(st.tt13, Y[kY13b], df13);
  read1(st.tt19, Y[kY19b], df19);
  read1(st.tt26, Y[kY26b], df26);

  const float *rd1 = L1.rd, *rd2 = L2.rd, *rd8 = L8.rd, *rd9 = L9.rd, *rd15 = L15.rd, *rd17 = L17.rd, *rd21 = L21.rd, *rd23 = L23.rd,
              *rc16 = C16.rd, *rc22 = C22.rd, *rd18 = L18.rd, *rd25 = L25.rd, *rt6 = T6.rd, *rt13 = T13.rd, *rt19 = T19.rd, *rt26 = T26.rd;
  float *wr1 = L1.wr, *wr2 = L2.wr, *wr8 = L8.wr, *wr9 = L9.wr, *wr15 = L15.wr, *wr17 = L17.wr, *wr21 = L21.wr, *wr23 = L23.wr,
        *wc16 = C16.wr, *wc22 = C22.wr, *wr18 = L18.wr, *wr25 = L25.wr, *wt6 = T6.wr, *wt13 = T13.wr, *wt19 = T19.wr, *wt26 = T26.wr;
  auto& [ap1, ap2, ap8, ap9, ap15, ap17, ap21, ap23, ap18, ap25, apc16, apc22, tt6, tt13, tt19, tt26, s3, s7, s10, s14,
         s4, s11, s5, s12, s20, s27, y17_last, y22_last, y23_last, y25_last, y26a_last] = st;
  for (u32 j = 0; j < 256; ++j) {
    if (j == 255) {
      y17_last = ap17.y;
      y22_last = apc22.y;
      y23_last = ap23.y;
      y25_last = ap25.y;
      y26a_last = tt26.y0;
    }
    const float in_al5 = io.al5[j], in_ar5 = io.ar5[j], in_al6 = io.al6p[j], in_ar6 = io.ar6p[j];
    const float l3 = io.l3[j], r3 = io.r3[j];

    const float t1 = rd1[j];
    const float v1 = (Fm(t1, ap1.a, in_al5) + s27.y) + s20.y;
    wr1[j] = v1;
    const float n1 = Fm(v1, ap1.b, t1);

    const float t2 = rd2[j];
    const float v2 = Fm(t2, ap2.a, ap1.y);
    wr2[j] = v2;
    const float n2 = Fm(ap2.b, v2, t2);

    const float x3 = l3 + ap2.y;
    const float n3 = Fm(s3.h.Tap(), s3.c, x3);

    const float h4 = s4.h.Tap();
    const float v4 = Fm(h4, s4.c2, s3.y);
    const float n4 = Fm(s4.c1, v4, h4 * s4.c3);

    const float v5 = Fm(s5.h.Tap(), s5.c0, s4.y);
    const float n5 = v5 * s5.c;

    const float n6a = rt6[j] * tt6.c0;
    wt6[j] = s5.y * tap_in;

    const float n7 = s7.h.Tap() * s7.c;

    const float t8 = rd8[j];
    const float v8 = Fm(t8, ap8.a, s27.y - s20.y) + in_ar5;
    wr8[j] = v8;
    const float n8 = Fm(ap8.b, v8, t8);

    const float t9 = rd9[j];
    const float v9 = Fm(t9, ap9.a, ap8.y);
    wr9[j] = v9;
    const float n9 = Fm(ap9.b, v9, t9);

    const float x10 = r3 + ap9.y;
    const float n10 = Fm(s10.h.Tap(), s10.c, x10);

    const float h11 = s11.h.Tap();
    const float v11 = Fm(h11, s11.c2, s10.y);
    const float n11 = Fm(s11.c3, h11, s11.c1 * v11);

    const float v12 = Fm(s12.h.Tap(), s12.c0, s11.y);
    const float n12 = s12.c * v12;

    const float n13a = rt13[j] * tt13.c0;
    wt13[j] = s12.y * tap_in;

    const float n14 = s14.h.Tap() * s14.c;

    const float t15 = rd15[j];
    const float v15 = (Fm(ap15.a, t15, in_ar6) + s14.y) + s7.y;
    wr15[j] = v15;
    const float n15 = Fm(ap15.b, v15, t15);

    const float x16 = in_al6 + ap15.y;
    const float t16 = rc16[j];
    wc16[j] = Fm(apc16.a, t16, x16);
    const float n16 = Fm(x16, apc16.b, t16 * apc16.cc);

    const float t17 = rd17[j];
    const float v17 = Fm(t17, ap17.a, apc16.y);
    wr17[j] = v17;
    const float n17 = Fm(v17, ap17.b, t17);

    const float t18 = rd18[j];
    const float v18 = Fm(ap18.a, t18, in_al6) + ap17.y;
    wr18[j] = v18;
    const float n18 = Fm(v18, ap18.b, t18);

    wt19[j] = l3 + ap18.y;
    const float n19a = rt19[j] * tt19.c0;

    const float n20 = Fm(s20.h.Tap(), s20.c0, tt19.y0 * s20.c);

    const float t21 = rd21[j];
    const float v21 = Fm(t21, ap21.a, s14.y - s7.y) + in_al6;
    wr21[j] = v21;
    const float n21 = Fm(v21, ap21.b, t21);

    const float x22 = in_ar6 + ap21.y;
    const float t22 = rc22[j];
    wc22[j] = Fm(t22, apc22.a, x22);
    const float n22 = Fm(x22, apc22.b, apc22.cc * t22);

    const float t23 = rd23[j];
    const float v23 = Fm(t23, ap23.a, apc22.y);
    wr23[j] = v23;
    const float n23 = Fm(ap23.b, v23, t23);

    const float t25 = rd25[j];
    const float v25 = Fm(t25, ap25.a, in_ar6) + ap23.y;
    wr25[j] = v25;
    const float n25 = Fm(ap25.b, v25, t25);

    const float n26a = rt26[j] * tt26.c0;
    wt26[j] = r3 + ap25.y;

    const float n27 = Fm(s27.h.Tap(), s27.c0, s27.c * tt26.y0);

    s3.h.Push(x3);
    s4.h.Push(v4);
    s5.h.Push(v5);
    s7.h.Push(tt6.y0);
    s10.h.Push(x10);
    s11.h.Push(v11);
    s12.h.Push(v12);
    s14.h.Push(tt13.y0);
    s20.h.Push(tt19.y0);
    s27.h.Push(tt26.y0);
    ap1.y = n1;
    ap2.y = n2;
    s3.y = n3;
    s4.y = n4;
    s5.y = n5;
    tt6.y0 = n6a;
    s7.y = n7;
    ap8.y = n8;
    ap9.y = n9;
    s10.y = n10;
    s11.y = n11;
    s12.y = n12;
    tt13.y0 = n13a;
    s14.y = n14;
    ap15.y = n15;
    apc16.y = n16;
    ap17.y = n17;
    ap18.y = n18;
    tt19.y0 = n19a;
    s20.y = n20;
    ap21.y = n21;
    apc22.y = n22;
    ap23.y = n23;
    ap25.y = n25;
    tt26.y0 = n26a;
    s27.y = n27;
  }
  // the lines: stores, new write indices
  StoreRow<511>(st.ap1.line, st.ap1.w, wr1);
  StoreRow<511>(st.ap2.line, st.ap2.w, wr2);
  StoreRow<511>(st.ap8.line, st.ap8.w, wr8);
  StoreRow<511>(st.ap9.line, st.ap9.w, wr9);
  StoreRow<2047>(st.ap15.line, st.ap15.w, wr15);
  StoreRow<2047>(st.ap17.line, st.ap17.w, wr17);
  StoreRow<2047>(st.ap21.line, st.ap21.w, wr21);
  StoreRow<2047>(st.ap23.line, st.ap23.w, wr23);
  StoreRow<2047>(st.apc16.line, st.apc16.w, wc16);
  StoreRow<2047>(st.apc22.line, st.apc22.w, wc22);
  StoreRow<1023>(st.ap18.line, st.ap18.w, wr18);
  StoreRow<1023>(st.ap25.line, st.ap25.w, wr25);
  StoreRow<4095>(st.tt6.line, st.tt6.w, wt6);
  StoreRow<4095>(st.tt13.line, st.tt13.w, wt13);
  StoreRow<4095>(st.tt19.line, st.tt19.w, wt19);
  StoreRow<4095>(st.tt26.line, st.tt26.w, wt26);
  st.ap1.w = (st.ap1.w + 256) & 511;
  st.ap2.w = (st.ap2.w + 256) & 511;
  st.ap8.w = (st.ap8.w + 256) & 511;
  st.ap9.w = (st.ap9.w + 256) & 511;
  st.ap15.w = (st.ap15.w + 256) & 2047;
  st.ap17.w = (st.ap17.w + 256) & 2047;
  st.ap21.w = (st.ap21.w + 256) & 2047;
  st.ap23.w = (st.ap23.w + 256) & 2047;
  st.apc16.w = (st.apc16.w + 256) & 2047;
  st.apc22.w = (st.apc22.w + 256) & 2047;
  st.ap18.w = (st.ap18.w + 256) & 1023;
  st.ap25.w = (st.ap25.w + 256) & 1023;
  st.tt6.w = (st.tt6.w + 256) & 4095;
  st.tt13.w = (st.tt13.w + 256) & 4095;
  st.tt19.w = (st.tt19.w + 256) & 4095;
  st.tt26.w = (st.tt26.w + 256) & 4095;
  // tap 1 after the stores, then the four outputs (as the end of LateSeg2)
  if (df6) TapRead1After(st.tt6, w6, Y[kY6b], 256);
  if (df13) TapRead1After(st.tt13, w13, Y[kY13b], 256);
  if (df19) TapRead1After(st.tt19, w19, Y[kY19b], 256);
  if (df26) TapRead1After(st.tt26, w26, Y[kY26b], 256);
  st.tt6.y1 = Y[kY6b][256];
  st.tt13.y1 = Y[kY13b][256];
  st.tt19.y1 = Y[kY19b][256];
  st.tt26.y1 = Y[kY26b][256];
  {
    const float* y6b = Y[kY6b];
    const float* y13b = Y[kY13b];
    const float* y19b = Y[kY19b];
    const float* y26b = Y[kY26b];
    const F4 g = Splat(late_out);
    for (u32 j = 0; j < 256; j += 4) {
      Put(io.ar5 + j, ((At<F4>(io.rmix + j) + At<F4>(y19b + j)) + At<F4>(y13b + j)) * g);
      Put(io.ar6p + j, At<F4>(y13b + j));
      Put(io.al6p + j, At<F4>(y6b + j));
      Put(io.al5 + j, ((At<F4>(io.lmix + j) + At<F4>(y26b + j)) + At<F4>(y6b + j)) * g);
    }
  }
  state = st;
}

}  // namespace pgr4rv2

namespace n_8290FFA8_v2 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  using namespace pgr4rv;
  if (!PGR4_FAST_ON(0)) [[unlikely]] return ::banjo::hand::n_8290FFA8::Native(ctx, base, s);
  if (!katamari::KOn(kP4Reverb)) [[unlikely]] return false;
  const u32 room = ctx.r3.u32, vin = ctx.r4.u32, vout = ctx.r5.u32, sp = ctx.r1.u32;
  const u32 F = sp - kFrame, lo = F - kImgLo;
  if (!detail::Straight(room, kRoom) || !detail::Straight(vin, 8) || !detail::Straight(vout, 20) ||
      !detail::Straight(lo, kImgBytes) || pgr4::Overlap(room, kRoom, lo, kImgBytes)) [[unlikely]]
    return (PGR4_FAST_STAT(1), false);
  // A frame in pages whose store cards Renut reads (some of the copy's frame stores mark them): left to the copy.
  if (pgr4::Overlap(lo, kImgBytes, 0x7EFFF000u, 0x01001000u) || uint64_t(lo) + kImgBytes > 0x9FFFF000ull) [[unlikely]]
    return (PGR4_FAST_STAT(1), false);
  if (Tainted(room)) [[unlikely]] return (PGR4_FAST_STAT(1), false);
  u8* const r = ::banjo::hot::Raw(base, room);
  const int32_t mode = int32_t(Ld32(r + 100));
  const u32 in0 = pgr4::GetW(base, vin), in1 = pgr4::GetW(base, vin + 4);
  const u32 in_l = mode == 2 ? in1 : in0, in_r = mode == 1 ? in0 : in1;
  const u32 outs[4] = {pgr4::GetW(base, vout), pgr4::GetW(base, vout + 4), pgr4::GetW(base, vout + 12),
                       pgr4::GetW(base, vout + 16)};
  for (u32 in : {in_l, in_r}) {
    const u32 ilo = in & ~15u, ilen = (in - ilo) + kInputSpan;
    if (!detail::Straight(ilo, ilen) || pgr4::Overlap(ilo, ilen, room, kRoom) || pgr4::Overlap(ilo, ilen, lo, kImgBytes))
        [[unlikely]]
      return (PGR4_FAST_STAT(1), false);
    for (u32 o : outs)
      if (pgr4::Overlap(ilo, ilen, o & ~15u, 1024)) [[unlikely]] return (PGR4_FAST_STAT(1), false);
  }
  for (u32 o : outs)
    if (!detail::Straight(o & ~15u, 1024) || pgr4::Overlap(o & ~15u, 1024, room, kRoom) ||
        pgr4::Overlap(o & ~15u, 1024, lo, kImgBytes)) [[unlikely]]
      return (PGR4_FAST_STAT(1), false);
  if (!StateOk(r)) [[unlikely]] return (PGR4_FAST_STAT(1), false);
  // Non-finite input samples or a NaN parameter: left to the copy, this call and every later one on this room.
  {
    bool finite = ParamsOk(r);
    for (u32 in : {in_l, in_r}) {
      const u8* p = ::banjo::hot::Raw(base, in);
      u32 any = 0;
      for (u32 i = 0; i < kInputSpan / 4; ++i) any |= u32((Ld32(p + 4 * i) & 0x7F800000u) == 0x7F800000u);
      finite = finite && !any;
    }
    if (!finite) [[unlikely]] {
      Taint(room);
      return (PGR4_FAST_STAT(1), false);
    }
  }
  s.Hand(kP4Reverb, 256);
  PGR4_FAST_STAT(0);
  if (!s.Note(room, kRoom) || !s.Note(lo, kImgBytes)) [[unlikely]] return true;
  for (u32 o : outs)
    if (!s.Note(o & ~15u, 1024)) [[unlikely]] return true;

  Scratch& sc = ThreadScratch();
  pgr4rv2::Call2 c{{base, room, r, F, sc.img}, pgr4rv2::RoomCardsLive(room, kRoom)};
  {
    const u8* g = ::banjo::hot::Raw(base, lo);
    for (u32 i = 0; i < kImgBytes / 4; ++i) {
      const u32 v = Ld32(g + 4 * i);
      std::memcpy(sc.img + i, &v, 4);
    }
    for (u32 i = 0; i < kInputSpan / 4; ++i) {
      const u32 a = Ld32(::banjo::hot::Raw(base, in_l) + 4 * i), b = Ld32(::banjo::hot::Raw(base, in_r) + 4 * i);
      std::memcpy(sc.in_l + i, &a, 4);
      std::memcpy(sc.in_r + i, &b, 4);
    }
  }
  ctx.fpscr.disableFlushMode();
  PPCRegister temp{};
  Consts k;
  temp.u32 = REX_RO_U32(0x82258A24, 0x3F800000);
  k.one = temp.f32;
  temp.u32 = REX_RO_U32(0x82258A30, 0x3951B717);
  k.step = temp.f32;
  temp.u32 = REX_RO_U32(0x82258A0C, 0x00000000);
  k.idle = temp.f32;
  temp.u32 = REX_RO_U32(0x82002670, 0x461C4000);
  k.fade_scale = temp.f32;
  temp.u32 = REX_RO_U32(0x82245394, 0x3D51B717);
  k.copy_step = temp.f32;
  temp.u32 = REX_RO_U32(0x821B5D88, 0x40000000);
  k.late_out = temp.f32;
  const u32 tap_bits = REX_RO_CFG_U32(0x82000FA0, 0x41000000u, pgr4::GetW(base, 0x82000FA0u));
  k.tap_in = std::bit_cast<float>(tap_bits);

  // The two input chains, each as the copy runs it (the R chain reuses the L chain's buffers).
  float* const vdo = c.At(7648);
  float* const occ = c.At(9824);
  pgr4rv2::VarDelay2<16384, true>(c, 104, sc.in_l, vdo, k, c.At(-128));
  pgr4rv2::Occlusion2(c, 131240, vdo, occ, k);
  pgr4rv2::ThreeTap2<512>(c, 131312, occ, c.At(4544), c.At(6608));
  pgr4rv2::AllpassInPlace2<128>(c, 133404, c.At(4544));
  const u32 l_t1 = (F + 14207) & ~127u;
  pgr4rv2::ThreeTap2<2048>(c, 133940, c.At(4544), c.At(int32_t(l_t1 - F)), c.At(13040));
  pgr4rv2::AllpassInPlace2<256>(c, 142176, c.At(int32_t(l_t1 - F)));
  pgr4rv2::Allpass512Out2(c, 143224, c.At(int32_t(l_t1 - F)), c.At(3504));
  const u32 al5 = (F + 16543) & ~127u, al6c = (F + 15375) & ~127u;
  pgr4rv2::TwoTap1024v2(c, 145296, c.At(3504), c.At(int32_t(al5 - F)), c.At(int32_t(al6c - F) + 8));
  pgr4rv2::VarDelay2<16384, true>(c, 65672, sc.in_r, vdo, k, c.At(-128));
  pgr4rv2::Occlusion2(c, 131272, vdo, occ, k);
  pgr4rv2::ThreeTap2<512>(c, 149432, occ, c.At(2464), c.At(3504));
  pgr4rv2::AllpassInPlace2<128>(c, 151524, c.At(2464));
  pgr4rv2::ThreeTap2<2048>(c, 152060, c.At(2464), c.At(1424), c.At(12000));
  pgr4rv2::AllpassInPlace2<256>(c, 160296, c.At(1424));
  pgr4rv2::Allpass512Out2(c, 161344, c.At(1424), c.At(384));
  const u32 ar5 = (F + 9951) & ~127u, ar6c = (F + 7775) & ~127u;
  pgr4rv2::TwoTap1024v2(c, 163416, c.At(384), c.At(int32_t(ar5 - F)), c.At(int32_t(ar6c - F) + 8));

  // Cross-mix into lmix (F + 5584) and rmix (F + 384, the R allpass's output buffer again).
  CrossMix(c, c.At(5584), c.At(384), c.At(2464), c.At(int32_t(l_t1 - F)), c.At(6608), c.At(4544), c.At(1424),
           c.At(3504));

  // The late network.
  LateState st;
  st.Load(r);
#if PGR4_FAST_DIAG
  {
    const auto den = [](const u8* p) {
      const u32 w = Ld32(p);
      return (w & 0x7F800000u) == 0 && (w & 0x7FFFFFu) != 0;
    };
    if (den(r + 131240 + 16) || den(r + 131240 + 20) || den(r + 131272 + 16) || den(r + 131272 + 20)) PGR4_FAST_STAT(11);
    if (c.live) PGR4_FAST_STAT(12);
  }
#endif
  const u32 w22 = st.apc22.w;
  const LateIo io{c.At(int32_t(al5 - F)), c.At(int32_t(al6c - F) + 8), c.At(int32_t(ar5 - F)), c.At(int32_t(ar6c - F) + 8),
                  c.At(13040), c.At(12000), c.At(5584), c.At(384)};
  const float f1 = *c.At(12000 + 1020);
  const bool oldok = pgr4rv2::LateOldOk(st);
  if (!oldok) {  // the histogram of the smallest wrapped tap delay (all eight taps) of the calls the old rule refused: 13..20 = 0..7, 21 = >= 8
    const u32 md = pgr4rv2::LateMinDelay(st);
    PGR4_FAST_STAT(md < 8 ? 13 + md : 21);
  }
  if (pgr4rv2::LateOk2(st)) {
    PGR4_FAST_STAT(8);  // the whole block at once (no d0 tap reads a sample written in this block; a short d1 is read after the writes)
    if (!oldok) PGR4_FAST_STAT(22);  // taken by the short-d1 form
    pgr4rv2::LateSeg2(st, io, 256, 0, k.tap_in, k.late_out, sc.Y);
  } else if (const u32 seg = pgr4rv2::LateSegLen(st); seg >= 8) {
    PGR4_FAST_STAT(9);  // a d0 tap of 8..255 samples (mod 4096): segments of its length, each one the block path
    PGR4_FAST_STAT(22);
    for (u32 gs = 0; gs < 256; gs += seg) {
      const u32 len = std::min<u32>(seg, 256 - gs);
      const LateIo sio{io.al5 + gs, io.al6p + gs, io.ar5 + gs, io.ar6p + gs, io.l3 + gs, io.r3 + gs, io.lmix + gs, io.rmix + gs};
      pgr4rv2::LateSeg2(st, sio, len, gs, k.tap_in, k.late_out, sc.Y);
    }
  } else {
    PGR4_FAST_STAT(10);  // a d0 tap of 1..7: the per-sample network (on rows)
    PGR4_FAST_STAT(23);
    {
      u32 all1 = 1, any27 = 0;
      for (const LineTwoTap* t : {&st.tt6, &st.tt13, &st.tt19, &st.tt26}) {
        const u32 d = t->d0 & LineTwoTap::M;
        if (d != 1) all1 = 0;
        if (d >= 2 && d <= 7) any27 = 1;
      }
      if (all1) PGR4_FAST_STAT(24);
      if (any27) PGR4_FAST_STAT(25);
#if PGR4_FAST_DIAG
      {  // diagnostic: is the network's input silent on these calls? 28: the six input rows are all +-0; 29: and the four early-chain mixes too
        u32 any = 0, anym = 0;
        for (u32 j = 0; j < 256; ++j) {
          const float* ins[6] = {io.al5, io.ar5, io.al6p, io.ar6p, io.l3, io.r3};
          for (const float* p : ins) any |= std::bit_cast<u32>(p[j]) << 1;
          anym |= (std::bit_cast<u32>(io.lmix[j]) << 1) | (std::bit_cast<u32>(io.rmix[j]) << 1);
        }
        if (!any) PGR4_FAST_STAT(28);
        if (!any && !anym) PGR4_FAST_STAT(29);
      }
#endif
    }
    PGR4_FAST_STAT(26);  // the per-sample network on rows (a d0 tap of 1..7)
    pgr4rv2::LatePerSampleRows(st, io, k.tap_in, k.late_out, sc.Y);
  }
  st.Store(r);
  if (c.live) st.Cards(c);

  // Output allpasses and the final vardelays.
  pgr4rv2::AllpassInPlace2<512>(c, 299312, c.At(int32_t(al5 - F)));
  pgr4rv2::AllpassInPlace2<512>(c, 301384, c.At(int32_t(al5 - F)));
  pgr4rv2::AllpassInPlace2<512>(c, 303456, c.At(int32_t(ar5 - F)));
  pgr4rv2::AllpassInPlace2<512>(c, 305528, c.At(int32_t(ar5 - F)));
  pgr4rv2::VarDelay2<256, false>(c, 307600, c.At(int32_t(al6c - F) + 8), c.At(int32_t(al6c - F)), k, c.At(-112));
  pgr4rv2::VarDelay2<256, false>(c, 308656, c.At(int32_t(ar6c - F) + 8), c.At(int32_t(ar6c - F)), k, c.At(-112));

  // The frame's words as the copy leaves them: the back chain, the home slot, its pointer spills (room offsets, frame
  // buffers, the inputs and outputs), the late loop's counters and its spills of sample 255.
  {
    static constexpr struct {
      uint16_t at;
      uint32_t room_off;
    } kRoomPtrs[] = {{84, 278748},  {88, 270532},  {108, 254072}, {116, 192460}, {120, 299288}, {124, 171792},
                     {132, 169616}, {136, 254096}, {144, 167544}, {152, 262312}, {160, 237672}, {164, 282888},
                     {168, 171728}, {172, 190296}, {176, 169628}, {180, 188224}, {184, 171748}, {188, 188196},
                     {192, 167556}, {196, 171780}, {200, 171696}, {224, 233544}, {228, 192396}, {232, 192416},
                     {240, 208864}, {248, 217112}, {256, 192364}, {264, 254108}, {268, 282868}, {272, 270544},
                     {276, 299284}, {280, 282876}, {288, 188188}, {296, 190284}, {304, 208856}, {312, 217096},
                     {320, 233532}, {324, 188212}, {328, 192356}, {332, 192448}, {336, 208880}, {340, 225328},
                     {344, 225316}, {348, 262328}, {356, 171688}, {360, 254068}, {364, 208892}, {368, 278760},
                     {372, 237660}};
    for (const auto& e : kRoomPtrs) c.SetW(e.at, room + e.room_off);
    c.SetW(0, sp);
    c.SetW(int32_t(kFrame) + 20, room);
    c.SetW(148, in_l);
    c.SetW(140, in_r);
    c.SetW(316, outs[0]);
    c.SetW(308, outs[1]);
    c.SetW(300, outs[2]);
    c.SetW(292, outs[3]);
    c.SetW(220, al5);
    c.SetW(208, al6c + 8);
    c.SetW(212, ar5);
    c.SetW(216, ar6c + 8);
    c.SetW(92, al5 - ar5);
    c.SetW(96, al6c + 8 - ar5);
    c.SetW(128, ar6c + 8 - ar5);
    c.SetW(252, ar6c + 8 + 1020);
    c.SetW(204, tap_bits);
    c.SetW(80, 1024);
    c.SetW(100, 1024);
    c.SetW(104, 256);
    c.SetW(112, 1280);
    c.SetW(156, ((w22 + 255) & 2047) + 2);
    *c.At(352) = Q(st.y17_last);
    *c.At(236) = Q(st.y22_last);
    *c.At(260) = Q(st.y23_last);
    *c.At(244) = Q(st.y25_last);
    *c.At(284) = Q(st.y26a_last);
  }
  {
    u8* g = ::banjo::hot::Raw(base, lo);
    for (u32 i = 0; i < kImgBytes / 4; ++i) {
      u32 v;
      std::memcpy(&v, sc.img + i, 4);
      St32(g + 4 * i, v);
    }
  }

  // The output mix, the copy's own vector operations on the guest buffers (flush on): front = (dry - wet) * in +
  // wet * late, surround = 2 * wet * tail; per 8 samples every load first, then the stores in the copy's order.
  ctx.fpscr.enableFlushMode();
  {
    simde__m128i t;
    const u32 wa = room + 92;
    simde__m128 v0, v12, v13;
    {
      simde__m128i w = REX_SHUFFLE_TABLE(simde_mm_load_si128((simde__m128i*)::banjo::hot::Raw(base, wa & ~0xFu)),
                                         &VectorMaskL[(wa & 0xF) * 16]);
      w = simde_mm_shuffle_epi32(w, 0xFF);
      v0 = simde_mm_castsi128_ps(w);
      t = REX_BSWAP128(simde_mm_load_si128((simde__m128i*)::banjo::hot::Raw(base, 0x82A7FEC0u)));
      v13 = simde_mm_sub_ps(simde_mm_castsi128_ps(t), v0);
      v12 = simde_mm_add_ps(v0, v0);
    }
    const u32 il = in_l & ~15u, ir = in_r & ~15u;
    const u32 o0 = outs[0] & ~15u, o1 = outs[1] & ~15u, o3 = outs[2] & ~15u, o4 = outs[3] & ~15u;
    auto ld = [&](u32 a) {
      return simde_mm_castsi128_ps(REX_BSWAP128(simde_mm_load_si128((simde__m128i*)::banjo::hot::Raw(base, a))));
    };
    auto st4 = [&](u32 a, simde__m128 v) {
      simde_mm_store_si128((simde__m128i*)::banjo::hot::Raw(base, a), REX_BSWAP128(simde_mm_castps_si128(v)));
    };
    simde__m128 v1{}, v2{}, v3{}, v4{};
    for (u32 i = 0; i < 32; ++i) {
      const u32 b = 32 * i;
      simde__m128 v10 = simde_mm_mul_ps(v0, ld(al5 + 16 + b));
      simde__m128 v9 = simde_mm_mul_ps(v0, ld(ar5 + b));
      simde__m128 v11 = simde_mm_mul_ps(v0, ld(al5 + b));
      simde__m128 v8 = simde_mm_mul_ps(v0, ld(ar5 + 16 + b));
      const simde__m128 v7in = ld(il + 16 + b), v6in = ld(ir + b), v5 = ld(il + b);
      v4 = ld(ir + 16 + b);
      v3 = simde_mm_mul_ps(v12, ld(al6c + b));
      v2 = simde_mm_mul_ps(v12, ld(al6c + 16 + b));
      v1 = ld(ar6c + b);
      const simde__m128 v31 = ld(ar6c + 16 + b);
      v10 = REX_VMADDFP(v13, v7in, v10);
      v9 = REX_VMADDFP(v13, v6in, v9);
      v11 = REX_VMADDFP(v13, v5, v11);
      v8 = REX_VMADDFP(v13, v4, v8);
      const simde__m128 v7 = simde_mm_mul_ps(v12, v1), v6 = simde_mm_mul_ps(v12, v31);
      st4(o3 + b, v3);
      st4(o3 + 16 + b, v2);
      st4(o0 + 16 + b, v10);
      st4(o1 + b, v9);
      st4(o0 + b, v11);
      st4(o1 + 16 + b, v8);
      st4(o4 + b, v7);
      st4(o4 + 16 + b, v6);
    }
    for (u32 o : {o3, o0, o1, o4}) pgr4a::CardV(base, o, 1024);
    simde_mm_store_ps(ctx.v1.f32, v1);
    simde_mm_store_ps(ctx.v2.f32, v2);
    simde_mm_store_ps(ctx.v3.f32, v3);
    simde_mm_store_ps(ctx.v4.f32, v4);
  }
  ctx.f1.f64 = double(f1);
  ctx.r3.u64 = uint64_t(al5) - uint64_t(in_l);
  ctx.r4.u64 = 0;
  return true;
}

}  // namespace n_8290FFA8_v2
