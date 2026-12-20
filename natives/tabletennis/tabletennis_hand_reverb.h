// tabletennis-nx (2026-12-12): XAudio's reverb, princeton_digital::stereo_room_t<float>::process (sub_82467370 with its ten
// members), as native code: pgr4-nx's native of sub_8290FFA8 (its pgr4_hand_reverb.h, itself from banjo-nx's
// banjo_reverb_native.cpp), from the natives library. The rules: tabletennis_hand_natives.h. Included inside `namespace
// banjo::hand` at the end of banjo_hand_natives.h; no #include lines.
//
// The same library routine at XDK 2.0.2417: the room's layout, the sections and their delays are PGR4's to the byte (the
// ten member calls come in the same order with the same room offsets). Another compile, so other choices of which product
// each fmadds fuses; they were read from this game's code with a symbolic run of the listing (docs/tabletennis-natives.md).
// Against PGR4's build:
//   - threetap: out1 = fma(t0, c0, t1 * c1) (there fma(t1, c1, t0 * c0));
//   - vardelay: the plain path that wraps is NOT fused, (a * g) + (b * xf); the fading path and the 16384 line's path inside
//     the line fuse b * xf at every position (no unrolled exception);
//   - the late network: allpass 1 adds s27 first, (fma(a, t, s27) + s20) + in; the filters 4 and 11 are fma(h, c3, c1 * v)
//     and fma(c1, v, h * c3) (there the other way round each);
//   - the rest (occlusion, the allpasses, twotap, the cross-mix with its one odd position, the sections, the output mix) is
//     the same.
// Not written, unlike PGR4's: the original's stack frame (r1 - 17,888: buffers, pointer spills; dead at the return), so
// `inexact` in hand.txt; the caller (sub_82468AA0) reads no register it leaves. The PC check (tabletennis_hand_check)
// compares the room (309,712 bytes), the four outputs and the home slot at r1 + 20 byte for byte with the game's own code.
//
// Profile (PC, prof1): 17,365 samples in sub_82467370 and about 9,900 in its members, 5 % of all guest samples: the hottest
// audio code of this game. On the consoles of PGR3 / PGR4 / N&B it is 25-60 % of the audio thread.
//
// Declined (the copy runs): ranges that wrap or cross the physical view, inputs or outputs overlapping the room, write
// indices outside their lines (the game's advance by 256 a call), a non-finite input sample or a NaN gain or coefficient
// (operand order would decide which of two NaNs survives), and every later call on a room that has seen one.

namespace ttrv {

using u8 = uint8_t;
using u32 = uint32_t;

[[gnu::always_inline]] inline u32 Ld32(const u8* p) {
  u32 v;
  std::memcpy(&v, p, 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline void St32(u8* p, u32 v) {
  v = __builtin_bswap32(v);
  std::memcpy(p, &v, 4);
}
[[gnu::always_inline]] inline float LdF(const u8* p) { return std::bit_cast<float>(Ld32(p)); }
[[gnu::always_inline]] inline void StF(u8* p, float f) { St32(p, std::bit_cast<u32>(f)); }
// QuietSingleBits: what the copy stores for a float it loaded and stores again (lfs / stfs quiet a signalling NaN).
[[gnu::always_inline]] inline float Q(float f) {
  u32 w = std::bit_cast<u32>(f);
  if ((w & 0x7FC00000u) == 0x7F800000u && (w & 0x003FFFFFu)) w |= 0x00400000u;
  return std::bit_cast<float>(w);
}
// fmadds as the copies compute it: a * c + b rounded once to single precision.
[[gnu::always_inline]] inline float Fm(float a, float c, float b) { return __builtin_fmaf(a, c, b); }

using F4 = float __attribute__((vector_size(16)));
using B16 = uint8_t __attribute__((vector_size(16)));

[[gnu::always_inline]] inline F4 Splat(float f) { return F4{f, f, f, f}; }
template <class T>
[[gnu::always_inline]] inline T At(const float* p) {
  if constexpr (std::is_same_v<T, float>) {
    return *p;
  } else {
    F4 v;
    std::memcpy(&v, p, 16);
    return v;
  }
}
[[gnu::always_inline]] inline void Put(float* p, F4 v) { std::memcpy(p, &v, 16); }
[[gnu::always_inline]] inline B16 Swap32(B16 b) {
  return __builtin_shufflevector(b, b, 3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12);
}
[[gnu::always_inline]] inline F4 LdF4(const u8* p) {
  B16 b;
  std::memcpy(&b, p, 16);
  b = Swap32(b);
  F4 v;
  std::memcpy(&v, &b, 16);
  return v;
}
[[gnu::always_inline]] inline void StF4(u8* p, F4 v) {
  B16 b;
  std::memcpy(&b, &v, 16);
  b = Swap32(b);
  std::memcpy(p, &b, 16);
}
[[gnu::always_inline]] inline F4 Fm(F4 a, F4 c, F4 b) {
#if defined(__aarch64__)
  return F4(vfmaq_f32(float32x4_t(b), float32x4_t(a), float32x4_t(c)));
#else
  return F4{__builtin_fmaf(a[0], c[0], b[0]), __builtin_fmaf(a[1], c[1], b[1]), __builtin_fmaf(a[2], c[2], b[2]),
            __builtin_fmaf(a[3], c[3], b[3])};
#endif
}

// Four consecutive entries of a circular line from index i (big-endian guest floats); the group across the end goes
// out of line.
template <u32 M>
[[gnu::noinline, gnu::cold]] inline F4 LineLd4Wrap(const u8* line, u32 i) {
  return F4{LdF(line + 4 * i), LdF(line + 4 * ((i + 1) & M)), LdF(line + 4 * ((i + 2) & M)),
            LdF(line + 4 * ((i + 3) & M))};
}
template <u32 M>
[[gnu::noinline, gnu::cold]] inline void LineSt4Wrap(u8* line, u32 i, F4 v) {
  for (u32 k = 0; k < 4; ++k) StF(line + 4 * ((i + k) & M), v[k]);
}
template <u32 M>
[[gnu::always_inline]] inline F4 LineLd4(const u8* line, u32 i) {
  i &= M;
  if (i <= M - 3) [[likely]]
    return LdF4(line + 4 * i);
  return LineLd4Wrap<M>(line, i);
}
template <u32 M>
[[gnu::always_inline]] inline void LineSt4(u8* line, u32 i, F4 v) {
  i &= M;
  if (i <= M - 3) [[likely]]
    StF4(line + 4 * i, v);
  else
    LineSt4Wrap<M>(line, i, v);
}
// A line written at w + j and read at w + j - d can go 4 samples a step unless a read needs a write of its own group.
template <u32 M>
[[gnu::always_inline]] inline bool GroupSafe(u32 d) {
  d &= M;
  return d == 0 || d >= 4;
}

struct Consts {
  float one, step, idle, fade_scale, copy_step, late_out, tap_in;
};

constexpr u32 kRoom = 309712;  // the end of the last vardelay_t<256> (+308656 + 32 + 1024)
constexpr u32 kInputSpan = 1040;

// One call: the room (guest address and host pointer) and its store cards.
struct Call {
  u8* base;
  u32 room;
  u8* r;
  [[gnu::always_inline]] void CardW(u32 off) const { ::banjo::hot::Card(base, room + off, 4); }
  // the pages of a line's slots [w, w + n) (mod N), the line at room offset line_off
  [[gnu::always_inline]] void CardRing(u32 line_off, u32 N, u32 w, u32 n) const {
    w &= N - 1;
    const u32 first = (N - w < n) ? N - w : n;
    ::banjo::hot::Card(base, room + line_off + 4 * w, 4 * first);
    if (first < n) ::banjo::hot::Card(base, room + line_off, 4 * (n - first));
  }
};

// vardelay_t<float, N>::preprocess (sub_82465CB8 N = 16384, sub_82466DF0 N = 256): +4 crossfade xf, +8 delay A, +12
// delay B, +16 target, +20 last, +24 write index, +32 line. out[0] = last; out[j + 1] = sample j. in may be out + 2 (the
// 256 stage runs on one stack buffer): in[j] is read before out[j + 1] is written, as in the original.
template <u32 N, bool kCopyPath>
inline void VarDelay(const Call& c, u32 o_off, const float* in, float* out, const Consts& k) {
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
  const u32 n = fw >> 1;
  if (n < 256) {
    float g = k.one - xf;
    for (u32 j = 0; j < n; ++j) {
      const float a = LdF(line + 4 * ((w + j - dA) & M));
      const float b = LdF(line + 4 * ((w + j - dB) & M));
      StF(line + 4 * (w + j), Q(in[j]));
      out[j + 1] = Fm(b, xf, a * g);
      xf = xf - k.step;
      g = g + k.step;
    }
    const u32 target = Ld32(o + 16);
    xf = (target == dA) ? k.idle : k.one;
    g = k.one - xf;
    St32(o + 12, dA);
    St32(o + 8, target);
    c.CardW(o_off + 8);
    c.CardW(o_off + 12);
    dB = dA;
    dA = target;
    for (u32 j = n; j < 256; ++j) {
      const float a = LdF(line + 4 * ((w + j - dA) & M));
      const float b = LdF(line + 4 * ((w + j - dB) & M));
      StF(line + 4 * (w + j), Q(in[j]));
      out[j + 1] = Fm(b, xf, a * g);
      xf = xf - k.step;
      g = g + k.step;
    }
    StF(o + 4, xf);
    St32(o + 24, (w + 256) & M);
    StF(o + 20, Q(out[256]));
    c.CardW(o_off + 4);
    c.CardW(o_off + 20);
    c.CardW(o_off + 24);
    c.CardRing(o_off + 32, N, w, 256);
    return;
  }
  bool fused = false;  // the 16384 line's path that stays inside the line
  if constexpr (kCopyPath) {
    const u32 wa = w - dA, wb = w - dB;
    if (w + 256 < N && wb + 256 < N && wa + 256 < N && int32_t(wb) >= 0 && int32_t(wa) >= 0) {
      if (!fading) {
        // The vector copy: 65 chunks of 16 bytes (lvlx/lvrx, stvlx/stvrx), each read before it is written: the line
        // gets in[0..260), out[1..261) the old line from w - dB, both as raw bytes.
        u8* dst = line + 4 * w;
        const u8* src = line + 4 * wb;
        for (u32 ch = 0; ch < 65; ++ch) {
          u32 old[4];
          std::memcpy(old, src + 16 * ch, 16);
          for (u32 q = 0; q < 4; ++q) St32(dst + 16 * ch + 4 * q, std::bit_cast<u32>(in[4 * ch + q]));
          for (u32 q = 0; q < 4; ++q) {
            const u32 v = __builtin_bswap32(old[q]);
            std::memcpy(out + 1 + 4 * ch + q, &v, 4);
          }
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
      fused = true;
    }
  }
  // Steady state: out = B * xf + A * (1 - xf), xf stepping each sample: fused inside the line, else two products
  // and an add.
  alignas(16) float xs[256], gs[256];
  float g = k.one - xf;
  for (u32 j = 0; j < 256; ++j) {
    xs[j] = xf;
    gs[j] = g;
    g = g + k.step;
    xf = xf - k.step;
  }
  // (in may be out + 2: a group's four inputs are loaded before its outputs are stored, and no later group reads those.)
  if (GroupSafe<M>(dA) && GroupSafe<M>(dB)) {
    for (u32 j = 0; j < 256; j += 4) {
      const F4 a = LineLd4<M>(line, w - dA + j);
      const F4 b = LineLd4<M>(line, w - dB + j);
      const F4 x = At<F4>(in + j);
      F4 xq;
      for (u32 q = 0; q < 4; ++q) xq[q] = Q(x[q]);
      StF4(line + 4 * (w + j), xq);
      const F4 ag = a * At<F4>(gs + j);
      Put(out + j + 1, fused ? Fm(b, At<F4>(xs + j), ag) : ag + b * At<F4>(xs + j));
    }
  } else {
    for (u32 j = 0; j < 256; ++j) {
      const float a = LdF(line + 4 * ((w - dA + j) & M));
      const float b = LdF(line + 4 * ((w - dB + j) & M));
      StF(line + 4 * (w + j), Q(in[j]));
      const float ag = a * gs[j];
      out[j + 1] = fused ? Fm(b, xs[j], ag) : ag + b * xs[j];
    }
  }
  StF(o + 4, xf);
  St32(o + 24, (w + 256) & M);
  StF(o + 20, Q(out[256]));
  c.CardW(o_off + 4);
  c.CardW(o_off + 20);
  c.CardW(o_off + 24);
  c.CardRing(o_off + 32, N, w, 256);
}

// occlusion_t<float, 2>::preprocess (sub_82466398): two one-pole lowpasses in series. +16 s1, +20 s2, +24 gain, +28 a.
// This compile's loop is 4x unrolled: position 0 fuses a * s1 (x * (gain * (1 - a)) rounded), positions 1..3 fuse
// (x * gain) * (1 - a) (a * s1 rounded).
inline void Occlusion(const Call& c, u32 o_off, const float* in, float* out, const Consts& k) {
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

// threetap_t<float, N>::preprocess3 (sub_824664C8 N = 512, sub_82466830 N = 2048): +0 D0, +4 c0, +8 last1, +12 D1,
// +16 c1, +24 D2, +28 c2, +32 last2, +36 write index, +44 line.
template <u32 N>
inline void ThreeTap(const Call& c, u32 o_off, const float* in, float* out1, float* out2) {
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
    for (u32 j = 0; j < 256; j += 4) {
      const F4 t0 = LineLd4<M>(line, w - d0 + j);
      const F4 t1 = LineLd4<M>(line, w - d1 + j);
      const F4 t2 = LineLd4<M>(line, w - d2 + j);
      StF4(line + 4 * (w + j), At<F4>(in + j));
      Put(out2 + j + 1, t2 * c2v);
      Put(out1 + j + 1, Fm(t0, c0v, t1 * c1v));
    }
  } else {
    for (u32 j = 0; j < 256; ++j) {
      const float t0 = LdF(line + 4 * ((w - d0 + j) & M));
      const float t1 = LdF(line + 4 * ((w - d1 + j) & M));
      const float t2 = LdF(line + 4 * ((w - d2 + j) & M));
      StF(line + 4 * (w + j), in[j]);
      out2[j + 1] = t2 * c2;
      out1[j + 1] = Fm(t0, c0, t1 * c1);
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

// allpass_t<float, N> over a block: x[j] in, y[0] = the previous last, y[j + 1] = output of sample j. +0 D, +4 b,
// +8 a, +12 last, +16 write index, +24 line.
template <u32 N>
inline void AllpassRun(const Call& c, u32 o_off, const float* x, float* y) {
  constexpr u32 M = N - 1;
  u8* const o = c.r + o_off;
  u8* const line = o + 24;
  const u32 d = Ld32(o + 0), w = Ld32(o + 16);
  const float b = LdF(o + 4), a = LdF(o + 8);
  y[0] = Q(LdF(o + 12));
  if (GroupSafe<M>(d)) {
    const F4 av = Splat(a), bv = Splat(b);
    for (u32 j = 0; j < 256; j += 4) {
      const F4 t = LineLd4<M>(line, w - d + j);
      const F4 v = Fm(av, t, At<F4>(x + j));
      LineSt4<M>(line, w + j, v);
      Put(y + j + 1, Fm(bv, v, t));
    }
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

// allpass_t<float, N>::preprocess in place (sub_82466598 N = 128, sub_82466900 N = 256, sub_82466A70 N = 512):
// io[j] in, io[0..256] out.
template <u32 N>
inline void AllpassInPlace(const Call& c, u32 o_off, float* io) {
  alignas(16) float y[260];
  AllpassRun<N>(c, o_off, io, y);
  std::memcpy(io, y, 257 * sizeof(float));
}

// allpass_t<float, 512>::preprocess out of place (sub_82466BE0): out[0..255], and in[256] = the last.
inline void Allpass512Out(const Call& c, u32 o_off, float* in, float* out) {
  alignas(16) float y[260];
  AllpassRun<512>(c, o_off, in, y);
  std::memcpy(out, y, 256 * sizeof(float));
  in[256] = y[256];
}

// twotap_t<float, 1024>::preprocess (sub_82466D48): +0 D0, +4 c0, +8 last1, +12 D1, +16 c1, +20 last2, +24 write
// index, +32 line.
inline void TwoTap1024(const Call& c, u32 o_off, const float* in, float* out1, float* out2) {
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
    for (u32 j = 0; j < 256; j += 4) {
      const F4 t0 = LineLd4<M>(line, w - d0 + j);
      const F4 t1 = LineLd4<M>(line, w - d1 + j);
      StF4(line + 4 * (w + j), At<F4>(in + j));
      Put(out1 + j + 1, t0 * c0v);
      Put(out2 + j + 1, t1 * c1v);
    }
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

// ---- The late network (the loop at 82467DFC): its sections, their state, their room offsets. ----

template <u32 N>
struct LineAllpass {  // allpass_t<float, N>: +0 D, +4 b, +8 a, +12 y, +16 write index, +24 line
  static constexpr u32 M = N - 1;
  u8* line;
  u32 d, w, w0;
  float a, b, y;
  void Load(u8* o) {
    d = Ld32(o + 0);
    b = LdF(o + 4);
    a = LdF(o + 8);
    y = LdF(o + 12);
    w = w0 = Ld32(o + 16);
    line = o + 24;
  }
  void Store(u8* o) const {
    StF(o + 12, y);
    St32(o + 16, w);
  }
  void Cards(const Call& c, u32 off) const {
    c.CardW(off + 12);
    c.CardW(off + 16);
    c.CardRing(off + 24, N, w0, 256);
  }
  float Read() const { return LdF(line + 4 * ((w - d) & M)); }
  void Write(float v) {
    StF(line + 4 * w, v);
    w = (w + 1) & M;
  }
};
struct LineAllpassC {  // the 2048 variant with a feed-forward gain: +0 D, +4 b, +8 a, +12 c, +16 y, +20 index, +28 line
  static constexpr u32 M = 2047;
  u8* line;
  u32 d, w, w0;
  float a, b, cc, y;
  void Load(u8* o) {
    d = Ld32(o + 0);
    b = LdF(o + 4);
    a = LdF(o + 8);
    cc = LdF(o + 12);
    y = LdF(o + 16);
    w = w0 = Ld32(o + 20);
    line = o + 28;
  }
  void Store(u8* o) const {
    StF(o + 16, y);
    St32(o + 20, w);
  }
  void Cards(const Call& c, u32 off) const {
    c.CardW(off + 16);
    c.CardW(off + 20);
    c.CardRing(off + 28, 2048, w0, 256);
  }
  float Read() const { return LdF(line + 4 * ((w - d) & M)); }
  void Write(float v) {
    StF(line + 4 * w, v);
    w = (w + 1) & M;
  }
};
struct LineTwoTap {  // twotap_t<float, 4096>: +0 D0, +4 c0, +8 y0, +12 D1, +16 c1, +20 y1, +24 index, +32 line
  static constexpr u32 M = 4095;
  u8* line;
  u32 d0, d1, w, w0;
  float c0, c1, y0, y1;
  void Load(u8* o) {
    d0 = Ld32(o + 0);
    c0 = LdF(o + 4);
    y0 = LdF(o + 8);
    d1 = Ld32(o + 12);
    c1 = LdF(o + 16);
    y1 = LdF(o + 20);
    w = w0 = Ld32(o + 24);
    line = o + 32;
  }
  void Store(u8* o) const {
    StF(o + 8, y0);
    StF(o + 20, y1);
    St32(o + 24, w);
  }
  void Cards(const Call& c, u32 off) const {
    c.CardW(off + 8);
    c.CardW(off + 20);
    c.CardW(off + 24);
    c.CardRing(off + 32, 4096, w0, 256);
  }
  float Read0() const { return LdF(line + 4 * ((w - d0) & M)); }
  float Read1() const { return LdF(line + 4 * ((w - d1) & M)); }
  void Write(float v) {
    StF(line + 4 * w, v);
    w = (w + 1) & M;
  }
};
struct History {  // a two-sample history read at a fixed tap (index & 1)
  float h0, h1;
  bool second;
  void Load(const u8* p, u32 index) {
    h0 = LdF(p);
    h1 = LdF(p + 4);
    second = (index & 1) != 0;
  }
  void Store(u8* p) const {
    StF(p, h0);
    StF(p + 4, h1);
  }
  float Tap() const { return second ? h1 : h0; }
  void Push(float x) {
    h1 = h0;
    h0 = x;
  }
};
struct SecA {  // +0 index, +4 c, +8 y, +16 history
  float c, y;
  History h;
  void Load(u8* o) {
    c = LdF(o + 4);
    y = LdF(o + 8);
    h.Load(o + 16, Ld32(o + 0));
  }
  void Store(u8* o) const {
    StF(o + 8, y);
    h.Store(o + 16);
  }
  void Cards(const Call& cl, u32 off) const {
    cl.CardW(off + 8);
    cl.CardW(off + 16);
    cl.CardW(off + 20);
  }
};
struct SecB {  // +0 index, +4 c1, +8 c2, +12 c3, +16 y, +24 history
  float c1, c2, c3, y;
  History h;
  void Load(u8* o) {
    c1 = LdF(o + 4);
    c2 = LdF(o + 8);
    c3 = LdF(o + 12);
    y = LdF(o + 16);
    h.Load(o + 24, Ld32(o + 0));
  }
  void Store(u8* o) const {
    StF(o + 16, y);
    h.Store(o + 24);
  }
  void Cards(const Call& cl, u32 off) const {
    cl.CardW(off + 16);
    cl.CardW(off + 24);
    cl.CardW(off + 28);
  }
};
struct SecC {  // +0 index, +4 y, +8 c, +12 c0, +20 history
  float y, c, c0;
  History h;
  void Load(u8* o) {
    y = LdF(o + 4);
    c = LdF(o + 8);
    c0 = LdF(o + 12);
    h.Load(o + 20, Ld32(o + 0));
  }
  void Store(u8* o) const {
    StF(o + 4, y);
    h.Store(o + 20);
  }
  void Cards(const Call& cl, u32 off) const {
    cl.CardW(off + 4);
    cl.CardW(off + 20);
    cl.CardW(off + 24);
  }
};

struct LateState {
  LineAllpass<512> ap1, ap2, ap8, ap9;
  LineAllpass<2048> ap15, ap17, ap21, ap23;
  LineAllpass<1024> ap18, ap25;
  LineAllpassC apc16, apc22;
  LineTwoTap tt6, tt13, tt19, tt26;
  SecA s3, s7, s10, s14;
  SecB s4, s11;
  SecC s5, s12, s20, s27;

#define TTRV_LATE(X)                                                                                                \
  X(ap1, 167544) X(ap2, 169616) X(s3, 171688) X(s4, 171712) X(s5, 171744) X(tt6, 171772) X(s7, 188188)                \
  X(ap8, 188212) X(ap9, 190284) X(s10, 192356) X(s11, 192380) X(s12, 192412) X(tt13, 192440) X(s14, 208856)          \
  X(ap15, 208880) X(apc16, 217096) X(ap17, 225316) X(ap18, 233532) X(tt19, 237652) X(s20, 254068) X(ap21, 254096)    \
  X(apc22, 262312) X(ap23, 270532) X(ap25, 278748) X(tt26, 282868) X(s27, 299284)
  void Load(u8* r) {
#define TTRV_LOAD(m, off) m.Load(r + off);
    TTRV_LATE(TTRV_LOAD)
#undef TTRV_LOAD
  }
  void Store(u8* r) const {
#define TTRV_STORE(m, off) m.Store(r + off);
    TTRV_LATE(TTRV_STORE)
#undef TTRV_STORE
  }
  void Cards(const Call& c) const {
#define TTRV_CARDS(m, off) m.Cards(c, off);
    TTRV_LATE(TTRV_CARDS)
#undef TTRV_CARDS
  }
};

// The buffers the late network reads and writes (the original's stack buffers, host arrays here).
struct LateIo {
  float* al5;   // L two-tap out1: the late network's L input, then its output (front L)
  float* al6p;  // L two-tap out2 (two samples into its buffer)
  float* ar5;
  float* ar6p;
  const float* l3;    // L threetap 2048 out2
  const float* r3;    // R threetap 2048 out2
  const float* lmix;  // the cross-mixes
  const float* rmix;
};

// One sample at a time, as the guest runs it: each section reads the others' outputs of the previous sample.
inline void LatePerSample(LateState& state, const LateIo& io, float tap_in, float late_out) {
  LateState st = state;
  auto& [ap1, ap2, ap8, ap9, ap15, ap17, ap21, ap23, ap18, ap25, apc16, apc22, tt6, tt13, tt19, tt26, s3, s7, s10, s14,
         s4, s11, s5, s12, s20, s27] = st;
  for (u32 j = 0; j < 256; ++j) {
    const float in_al5 = io.al5[j], in_ar5 = io.ar5[j], in_al6 = io.al6p[j], in_ar6 = io.ar6p[j];
    const float l3 = io.l3[j], r3 = io.r3[j];

    const float t1 = ap1.Read();
    const float v1 = (Fm(t1, ap1.a, s27.y) + s20.y) + in_al5;
    ap1.Write(v1);
    const float n1 = Fm(v1, ap1.b, t1);

    const float t2 = ap2.Read();
    const float v2 = Fm(t2, ap2.a, ap1.y);
    ap2.Write(v2);
    const float n2 = Fm(ap2.b, v2, t2);

    const float x3 = l3 + ap2.y;
    const float n3 = Fm(s3.h.Tap(), s3.c, x3);

    const float h4 = s4.h.Tap();
    const float v4 = Fm(h4, s4.c2, s3.y);
    const float n4 = Fm(h4, s4.c3, v4 * s4.c1);

    const float v5 = Fm(s5.h.Tap(), s5.c0, s4.y);
    const float n5 = v5 * s5.c;

    const float n6a = tt6.Read0() * tt6.c0;
    const float n6b = tt6.c1 * tt6.Read1();
    tt6.Write(s5.y * tap_in);

    const float n7 = s7.h.Tap() * s7.c;

    const float t8 = ap8.Read();
    const float v8 = Fm(t8, ap8.a, s27.y - s20.y) + in_ar5;
    ap8.Write(v8);
    const float n8 = Fm(ap8.b, v8, t8);

    const float t9 = ap9.Read();
    const float v9 = Fm(t9, ap9.a, ap8.y);
    ap9.Write(v9);
    const float n9 = Fm(ap9.b, v9, t9);

    const float x10 = r3 + ap9.y;
    const float n10 = Fm(s10.h.Tap(), s10.c, x10);

    const float h11 = s11.h.Tap();
    const float v11 = Fm(h11, s11.c2, s10.y);
    const float n11 = Fm(s11.c1, v11, h11 * s11.c3);

    const float v12 = Fm(s12.h.Tap(), s12.c0, s11.y);
    const float n12 = s12.c * v12;

    const float r13b = tt13.Read1();
    const float r13a = tt13.Read0();
    const float n13b = r13b * tt13.c1;
    const float n13a = r13a * tt13.c0;
    tt13.Write(s12.y * tap_in);

    const float n14 = s14.h.Tap() * s14.c;

    const float t15 = ap15.Read();
    const float v15 = (Fm(ap15.a, t15, in_ar6) + s14.y) + s7.y;
    ap15.Write(v15);
    const float n15 = Fm(ap15.b, v15, t15);

    const float x16 = in_al6 + ap15.y;
    const float t16 = apc16.Read();
    apc16.Write(Fm(apc16.a, t16, x16));
    const float n16 = Fm(x16, apc16.b, t16 * apc16.cc);

    const float t17 = ap17.Read();
    const float v17 = Fm(t17, ap17.a, apc16.y);
    ap17.Write(v17);
    const float n17 = Fm(v17, ap17.b, t17);

    const float t18 = ap18.Read();
    const float v18 = Fm(ap18.a, t18, in_al6) + ap17.y;
    ap18.Write(v18);
    const float n18 = Fm(v18, ap18.b, t18);

    const float n19b = tt19.Read1() * tt19.c1;
    const float n19a = tt19.Read0() * tt19.c0;
    tt19.Write(l3 + ap18.y);

    const float n20 = Fm(s20.h.Tap(), s20.c0, tt19.y0 * s20.c);

    const float t21 = ap21.Read();
    const float v21 = Fm(t21, ap21.a, s14.y - s7.y) + in_al6;
    ap21.Write(v21);
    const float n21 = Fm(v21, ap21.b, t21);

    const float x22 = in_ar6 + ap21.y;
    const float t22 = apc22.Read();
    apc22.Write(Fm(t22, apc22.a, x22));
    const float n22 = Fm(x22, apc22.b, apc22.cc * t22);

    const float t23 = ap23.Read();
    const float v23 = Fm(t23, ap23.a, apc22.y);
    ap23.Write(v23);
    const float n23 = Fm(ap23.b, v23, t23);

    io.ar5[j] = ((io.rmix[j] + tt19.y1) + tt13.y1) * late_out;  // rmix + 19b first
    io.ar6p[j] = tt13.y1;
    io.al6p[j] = tt6.y1;
    io.al5[j] = ((io.lmix[j] + tt26.y1) + tt6.y1) * late_out;  // lmix + 26b first

    const float t25 = ap25.Read();
    const float v25 = Fm(t25, ap25.a, in_ar6) + ap23.y;
    ap25.Write(v25);
    const float n25 = Fm(ap25.b, v25, t25);

    const float r26b = tt26.Read1();
    const float r26a = tt26.Read0();
    const float n26a = r26a * tt26.c0;
    const float n26b = tt26.c1 * r26b;
    tt26.Write(r3 + ap25.y);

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
    tt6.y1 = n6b;
    s7.y = n7;
    ap8.y = n8;
    ap9.y = n9;
    s10.y = n10;
    s11.y = n11;
    s12.y = n12;
    tt13.y0 = n13a;
    tt13.y1 = n13b;
    s14.y = n14;
    ap15.y = n15;
    apc16.y = n16;
    ap17.y = n17;
    ap18.y = n18;
    tt19.y0 = n19a;
    tt19.y1 = n19b;
    s20.y = n20;
    ap21.y = n21;
    apc22.y = n22;
    ap23.y = n23;
    ap25.y = n25;
    tt26.y0 = n26a;
    tt26.y1 = n26b;
    s27.y = n27;
  }
  state = st;
}

// The same network a section at a time (banjo-nx's LateBlock): every feedback path goes through one of the four 4096
// two-tap lines, so when no tap of those reads a sample written in this block (delay mod 4096 is 0 or >= 256), the
// tap outputs of all 256 samples are known up front and every other section runs over the block in dependency order.
// Y[k][j] = what section k shows the others at sample j: Y[k][0] its stored output, Y[k][j + 1] its output of sample j.
inline bool LateBlockOk(const LateState& st) {
  const auto ok = [](u32 d) {
    d &= LineTwoTap::M;
    return d == 0 || d >= 256;
  };
  for (const LineTwoTap* t : {&st.tt6, &st.tt13, &st.tt19, &st.tt26})
    if (!ok(t->d0) || !ok(t->d1)) return false;
  return true;
}
inline void TapBlock(LineTwoTap& t, float* y0, float* y1) {
  constexpr u32 M = LineTwoTap::M;
  u8* const line = t.line;
  const u32 r0 = t.w - t.d0, r1 = t.w - t.d1;
  const F4 c0 = Splat(t.c0), c1 = Splat(t.c1);
  y0[0] = t.y0;
  y1[0] = t.y1;
  for (u32 j = 0; j < 256; j += 4) {
    Put(y0 + j + 1, LineLd4<M>(line, r0 + j) * c0);
    Put(y1 + j + 1, c1 * LineLd4<M>(line, r1 + j));
  }
  t.y0 = y0[256];
  t.y1 = y1[256];
}
template <class F>
inline void TapWriteBlock(LineTwoTap& t, F value) {
  constexpr u32 M = LineTwoTap::M;
  u8* const line = t.line;
  const u32 w = t.w;
  for (u32 j = 0; j < 256; j += 4) LineSt4<M>(line, w + j, value.template operator()<F4>(j));
  t.w = (w + 256) & M;
}
template <class Line, class In, class Out>
inline void AllpassBlock(Line& l, float* y, In in, Out out) {
  constexpr u32 M = Line::M;
  u8* const line = l.line;
  const u32 d = l.d;
  const float a = l.a, b = l.b;
  u32 w = l.w;
  y[0] = l.y;
  if (GroupSafe<M>(d)) {
    const F4 a4 = Splat(a), b4 = Splat(b);
    for (u32 j = 0; j < 256; j += 4) {
      const F4 t = LineLd4<M>(line, w + j - d);
      const F4 v = in(j, t, a4);
      LineSt4<M>(line, w + j, v);
      Put(y + j + 1, out(v, t, b4));
    }
    w = (w + 256) & M;
  } else {
    for (u32 j = 0; j < 256; ++j) {
      const float t = LdF(line + 4 * ((w - d) & M));
      const float v = in(j, t, a);
      StF(line + 4 * w, v);
      w = (w + 1) & M;
      y[j + 1] = out(v, t, b);
    }
  }
  l.w = w;
  l.y = y[256];
}
template <class In, class Mix, class Out>
inline void AllpassCBlock(LineAllpassC& l, float* y, In in, Mix mix, Out out) {
  constexpr u32 M = LineAllpassC::M;
  u8* const line = l.line;
  const u32 d = l.d;
  const float a = l.a, b = l.b, cc = l.cc;
  u32 w = l.w;
  y[0] = l.y;
  if (GroupSafe<M>(d)) {
    const F4 a4 = Splat(a), b4 = Splat(b), c4 = Splat(cc);
    for (u32 j = 0; j < 256; j += 4) {
      const F4 x = in.template operator()<F4>(j);
      const F4 t = LineLd4<M>(line, w + j - d);
      LineSt4<M>(line, w + j, mix(t, a4, x));
      Put(y + j + 1, out(x, t, b4, c4));
    }
    w = (w + 256) & M;
  } else {
    for (u32 j = 0; j < 256; ++j) {
      const float x = in.template operator()<float>(j);
      const float t = LdF(line + 4 * ((w - d) & M));
      StF(line + 4 * w, mix(t, a, x));
      w = (w + 1) & M;
      y[j + 1] = out(x, t, b, cc);
    }
  }
  l.w = w;
  l.y = y[256];
}
template <class Sec, class Out>
inline void HistFirBlock(Sec& sec, const float* x, float* y, Out out) {
  alignas(16) float hx[260];
  hx[0] = sec.h.h1;
  hx[1] = sec.h.h0;
  std::memcpy(hx + 2, x, 256 * sizeof(float));
  const float* const tap = sec.h.second ? hx : hx + 1;
  y[0] = sec.y;
  for (u32 j = 0; j < 256; j += 4) Put(y + j + 1, out(At<F4>(tap + j), At<F4>(x + j)));
  sec.h.h0 = x[255];
  sec.h.h1 = x[254];
  sec.y = y[256];
}

enum LateRow {
  kY1, kY2, kY3, kY4, kY5, kY6a, kY6b, kY7, kY8, kY9, kY10, kY11, kY12, kY13a, kY13b,
  kY14, kY15, kY16, kY17, kY18, kY19a, kY19b, kY20, kY21, kY22, kY23, kY25, kY26a, kY26b, kY27,
  kX3, kX10,
  kLateRows
};

inline void LateBlock(LateState& st, const LateIo& io, float tap_in, float late_out, float (*Y)[260]) {
  float* const al5 = io.al5;
  float* const ar5 = io.ar5;
  float* const al6p = io.al6p;
  float* const ar6p = io.ar6p;
  const float* const l3 = io.l3;
  const float* const r3 = io.r3;

  TapBlock(st.tt6, Y[kY6a], Y[kY6b]);
  TapBlock(st.tt13, Y[kY13a], Y[kY13b]);
  TapBlock(st.tt19, Y[kY19a], Y[kY19b]);
  TapBlock(st.tt26, Y[kY26a], Y[kY26b]);
  {
    const F4 c7 = Splat(st.s7.c), c14 = Splat(st.s14.c);
    HistFirBlock(st.s7, Y[kY6a], Y[kY7], [c7](F4 h, F4) { return h * c7; });
    HistFirBlock(st.s14, Y[kY13a], Y[kY14], [c14](F4 h, F4) { return h * c14; });
    const F4 c20 = Splat(st.s20.c), c20b = Splat(st.s20.c0);
    HistFirBlock(st.s20, Y[kY19a], Y[kY20], [=](F4 h, F4 x) { return Fm(h, c20b, x * c20); });
    const F4 c27 = Splat(st.s27.c), c27b = Splat(st.s27.c0);
    HistFirBlock(st.s27, Y[kY26a], Y[kY27], [=](F4 h, F4 x) { return Fm(h, c27b, c27 * x); });
  }
  {
    const float* y27 = Y[kY27];
    const float* y20 = Y[kY20];
    AllpassBlock(
        st.ap1, Y[kY1],
        [=](u32 j, auto t, auto a) {
          using T = decltype(t);
          return (Fm(t, a, At<T>(y27 + j)) + At<T>(y20 + j)) + At<T>(al5 + j);
        },
        [](auto v, auto t, auto b) { return Fm(v, b, t); });
    AllpassBlock(
        st.ap8, Y[kY8],
        [=](u32 j, auto t, auto a) {
          using T = decltype(t);
          return Fm(t, a, At<T>(y27 + j) - At<T>(y20 + j)) + At<T>(ar5 + j);
        },
        [](auto v, auto t, auto b) { return Fm(b, v, t); });
  }
  {
    const float* y1 = Y[kY1];
    const float* y8 = Y[kY8];
    AllpassBlock(
        st.ap2, Y[kY2], [=](u32 j, auto t, auto a) { return Fm(t, a, At<decltype(t)>(y1 + j)); },
        [](auto v, auto t, auto b) { return Fm(b, v, t); });
    AllpassBlock(
        st.ap9, Y[kY9], [=](u32 j, auto t, auto a) { return Fm(t, a, At<decltype(t)>(y8 + j)); },
        [](auto v, auto t, auto b) { return Fm(b, v, t); });
  }
  {
    const float* y2 = Y[kY2];
    const float* y9 = Y[kY9];
    float* x3 = Y[kX3];
    float* x10 = Y[kX10];
    for (u32 j = 0; j < 256; j += 4) {
      Put(x3 + j, At<F4>(l3 + j) + At<F4>(y2 + j));
      Put(x10 + j, At<F4>(r3 + j) + At<F4>(y9 + j));
    }
    const F4 c3 = Splat(st.s3.c), c10 = Splat(st.s10.c);
    HistFirBlock(st.s3, x3, Y[kY3], [c3](F4 h, F4 x) { return Fm(h, c3, x); });
    HistFirBlock(st.s10, x10, Y[kY10], [c10](F4 h, F4 x) { return Fm(h, c10, x); });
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
    for (u32 j = 0; j < 256; ++j) {
      const float hp = p.h.Tap();
      const float vp = Fm(hp, p.c2, y3[j]);
      y4[j + 1] = Fm(hp, p.c3, vp * p.c1);
      const float hq = q.h.Tap();
      const float vq = Fm(hq, q.c2, y10[j]);
      y11[j + 1] = Fm(q.c1, vq, hq * q.c3);
      const float vu = Fm(u.h.Tap(), u.c0, y4[j]);
      y5[j + 1] = vu * u.c;
      const float vv = Fm(v.h.Tap(), v.c0, y11[j]);
      y12[j + 1] = v.c * vv;
      p.h.Push(vp);
      q.h.Push(vq);
      u.h.Push(vu);
      v.h.Push(vv);
    }
    p.y = y4[256];
    q.y = y11[256];
    u.y = y5[256];
    v.y = y12[256];
    st.s4 = p;
    st.s11 = q;
    st.s5 = u;
    st.s12 = v;
  }
  {
    const float* y5 = Y[kY5];
    const float* y12 = Y[kY12];
    const F4 g = Splat(tap_in);
    TapWriteBlock(st.tt6, [=]<class T>(u32 j) { return At<T>(y5 + j) * g; });
    TapWriteBlock(st.tt13, [=]<class T>(u32 j) { return At<T>(y12 + j) * g; });
  }
  {
    const float* y14 = Y[kY14];
    const float* y7 = Y[kY7];
    AllpassBlock(
        st.ap15, Y[kY15],
        [=](u32 j, auto t, auto a) {
          using T = decltype(t);
          return (Fm(a, t, At<T>(ar6p + j)) + At<T>(y14 + j)) + At<T>(y7 + j);
        },
        [](auto v, auto t, auto b) { return Fm(b, v, t); });
    AllpassBlock(
        st.ap21, Y[kY21],
        [=](u32 j, auto t, auto a) {
          using T = decltype(t);
          return Fm(t, a, At<T>(y14 + j) - At<T>(y7 + j)) + At<T>(al6p + j);
        },
        [](auto v, auto t, auto b) { return Fm(v, b, t); });
  }
  {
    const float* y15 = Y[kY15];
    const float* y21 = Y[kY21];
    AllpassCBlock(
        st.apc16, Y[kY16], [=]<class T>(u32 j) { return At<T>(al6p + j) + At<T>(y15 + j); },
        [](auto t, auto a, auto x) { return Fm(a, t, x); },
        [](auto x, auto t, auto b, auto c) { return Fm(x, b, t * c); });
    AllpassCBlock(
        st.apc22, Y[kY22], [=]<class T>(u32 j) { return At<T>(ar6p + j) + At<T>(y21 + j); },
        [](auto t, auto a, auto x) { return Fm(t, a, x); },
        [](auto x, auto t, auto b, auto c) { return Fm(x, b, c * t); });
  }
  {
    const float* y16 = Y[kY16];
    const float* y22 = Y[kY22];
    AllpassBlock(
        st.ap17, Y[kY17], [=](u32 j, auto t, auto a) { return Fm(t, a, At<decltype(t)>(y16 + j)); },
        [](auto v, auto t, auto b) { return Fm(v, b, t); });
    AllpassBlock(
        st.ap23, Y[kY23], [=](u32 j, auto t, auto a) { return Fm(t, a, At<decltype(t)>(y22 + j)); },
        [](auto v, auto t, auto b) { return Fm(b, v, t); });
  }
  {
    const float* y17 = Y[kY17];
    const float* y23 = Y[kY23];
    AllpassBlock(
        st.ap18, Y[kY18],
        [=](u32 j, auto t, auto a) {
          using T = decltype(t);
          return Fm(a, t, At<T>(al6p + j)) + At<T>(y17 + j);
        },
        [](auto v, auto t, auto b) { return Fm(v, b, t); });
    AllpassBlock(
        st.ap25, Y[kY25],
        [=](u32 j, auto t, auto a) {
          using T = decltype(t);
          return Fm(t, a, At<T>(ar6p + j)) + At<T>(y23 + j);
        },
        [](auto v, auto t, auto b) { return Fm(b, v, t); });
  }
  {
    const float* y18 = Y[kY18];
    const float* y25 = Y[kY25];
    TapWriteBlock(st.tt19, [=]<class T>(u32 j) { return At<T>(l3 + j) + At<T>(y18 + j); });
    TapWriteBlock(st.tt26, [=]<class T>(u32 j) { return At<T>(r3 + j) + At<T>(y25 + j); });
  }
  {
    const float* y6b = Y[kY6b];
    const float* y13b = Y[kY13b];
    const float* y19b = Y[kY19b];
    const float* y26b = Y[kY26b];
    const F4 g = Splat(late_out);
    for (u32 j = 0; j < 256; j += 4) {
      Put(ar5 + j, ((At<F4>(io.rmix + j) + At<F4>(y19b + j)) + At<F4>(y13b + j)) * g);
      Put(ar6p + j, At<F4>(y13b + j));
      Put(al6p + j, At<F4>(y6b + j));
      Put(al5 + j, ((At<F4>(io.lmix + j) + At<F4>(y26b + j)) + At<F4>(y6b + j)) * g);
    }
  }
}

// ---- guards ----

inline bool IndexOk(const u8* r, u32 off, u32 len, u32 frame) { return Ld32(r + off) + frame <= len; }

// Every delay-line write of this call stays inside its line (the original writes linearly from the write index and
// wraps it after).
inline bool StateOk(const u8* r) {
  for (u32 vd : {104u, 65672u}) {
    const u32 w = Ld32(r + vd + 24);
    if (!(w <= 16124 || w == 16128)) return false;
  }
  for (u32 o : {131312u, 149432u})
    if (!IndexOk(r, o + 36, 512, 256)) return false;
  for (u32 o : {133404u, 151524u, 142176u, 160296u})
    if (Ld32(r + o + 16) != 0) return false;
  for (u32 o : {133940u, 152060u})
    if (!IndexOk(r, o + 36, 2048, 256)) return false;
  for (u32 o : {143224u, 161344u, 299312u, 301384u, 303456u, 305528u})
    if (!IndexOk(r, o + 16, 512, 256)) return false;
  for (u32 o : {145296u, 163416u})
    if (!IndexOk(r, o + 24, 1024, 256)) return false;
  for (u32 o : {307600u, 308656u})
    if (Ld32(r + o + 24) != 0) return false;
  for (u32 o : {167544u, 169616u, 188212u, 190284u})
    if (!IndexOk(r, o + 16, 512, 1)) return false;
  for (u32 o : {208880u, 225316u, 254096u, 270532u})
    if (!IndexOk(r, o + 16, 2048, 1)) return false;
  for (u32 o : {217096u, 262312u})
    if (!IndexOk(r, o + 20, 2048, 1)) return false;
  for (u32 o : {233532u, 278748u})
    if (!IndexOk(r, o + 16, 1024, 1)) return false;
  for (u32 o : {171772u, 192440u, 237652u, 282868u})
    if (!IndexOk(r, o + 24, 4096, 1)) return false;
  return true;
}

[[gnu::always_inline]] inline bool NaN(u32 w) { return (w & 0x7FFFFFFFu) > 0x7F800000u; }

// The gains and coefficients (and the room's scalar outputs): no NaN among them.
inline bool ParamsOk(const u8* r) {
  static constexpr u32 kWords[] = {
      92, 96, 104 + 4, 65672 + 4, 131240 + 16, 131240 + 20, 131240 + 24, 131240 + 28, 131272 + 16, 131272 + 20,
      131272 + 24, 131272 + 28, 131304, 131308, 149424, 149428, 131312 + 4, 131312 + 16, 131312 + 28, 149432 + 4,
      149432 + 16, 149432 + 28, 133940 + 4, 133940 + 16, 133940 + 28, 152060 + 4, 152060 + 16, 152060 + 28,
      133404 + 4, 133404 + 8, 151524 + 4, 151524 + 8, 142176 + 4, 142176 + 8, 160296 + 4, 160296 + 8, 143224 + 4,
      143224 + 8, 161344 + 4, 161344 + 8, 299312 + 4, 299312 + 8, 301384 + 4, 301384 + 8, 303456 + 4, 303456 + 8,
      305528 + 4, 305528 + 8, 145296 + 4, 145296 + 16, 163416 + 4, 163416 + 16, 307600 + 4, 308656 + 4,
      // the late network's coefficients
      167544 + 4, 167544 + 8, 169616 + 4, 169616 + 8, 188212 + 4, 188212 + 8, 190284 + 4, 190284 + 8, 208880 + 4,
      208880 + 8, 225316 + 4, 225316 + 8, 254096 + 4, 254096 + 8, 270532 + 4, 270532 + 8, 233532 + 4, 233532 + 8,
      278748 + 4, 278748 + 8, 217096 + 4, 217096 + 8, 217096 + 12, 262312 + 4, 262312 + 8, 262312 + 12,
      171772 + 4, 171772 + 16, 192440 + 4, 192440 + 16, 237652 + 4, 237652 + 16, 282868 + 4, 282868 + 16,
      171688 + 4, 188188 + 4, 192356 + 4, 208856 + 4, 171712 + 4, 171712 + 8, 171712 + 12, 192380 + 4, 192380 + 8,
      192380 + 12, 171744 + 8, 171744 + 12, 192412 + 8, 192412 + 12, 254068 + 8, 254068 + 12, 299284 + 8,
      299284 + 12};
  for (u32 o : kWords)
    if (NaN(Ld32(r + o))) return false;
  return true;
}

// Rooms that once had a non-finite input or a NaN parameter: their lines may hold NaNs from then on (the copy ran),
// so every later call is left to the copy.
inline std::atomic<u32> g_tainted[8];
inline bool Tainted(u32 room) {
  for (auto& t : g_tainted)
    if (t.load(std::memory_order_relaxed) == room) return true;
  return false;
}
inline void Taint(u32 room) {
  for (auto& t : g_tainted) {
    u32 z = 0;
    if (t.load(std::memory_order_relaxed) == room) return;
    if (t.compare_exchange_strong(z, room, std::memory_order_relaxed)) return;
  }
  g_tainted[0].store(room, std::memory_order_relaxed);  // full: the oldest goes (it is still declined below)
}

// The original's stack buffers: 260 samples each (257 used; the vardelay's vector copy writes 261).
struct Scratch {
  alignas(64) float in_l[264], in_r[264], vdo[264], occ[264];
  alignas(64) float l_tt1[264], l_tt2[264], l_t1[264], l3[264], l_ap[264];
  alignas(64) float r_tt1[264], r_tt2[264], r_t1[264], r3[264], r_ap[264];
  alignas(64) float lmix[264], rmix[264], al5[264], ar5[264], al6c[268], ar6c[268];
  alignas(64) float Y[kLateRows][260];
};
inline Scratch& ThreadScratch() {
  thread_local Scratch* s = nullptr;
  if (!s) s = new Scratch{};
  return *s;
}

// The cross-mix of the two input chains into the late network (the loop at 82467814): lmix from the
// L chain's threetap 2048 out1 and R's threetap 512 out1, rmix the other way round. Position 1 of each group of 8 of
// the L mix fuses the other way (the guest compile's).
inline void CrossMix(const Call& c, float* lmix, float* rmix, const float* r_tt1, const float* l_t1,
                     const float* l_tt2, const float* l_tt1, const float* r_t1, const float* r_tt2) {
  const u8* const r = c.r;
  const float g = LdF(r + 96);
  const float g_l0 = LdF(r + 131304), g_t1 = LdF(r + 131308);
  const float g_r0 = LdF(r + 149424), g_r1 = LdF(r + 149428);
  const F4 gv = Splat(g), l0v = Splat(g_l0), t1v = Splat(g_t1), r0v = Splat(g_r0), r1v = Splat(g_r1);
  for (u32 j = 0; j < 256; j += 4) {
    F4 l = (Fm(At<F4>(r_tt1 + j), r0v, At<F4>(l_t1 + j) * t1v) + At<F4>(l_tt2 + j)) * gv;
    if ((j & 7) == 0) l[1] = Fm(g_t1, l_t1[j + 1], Fm(r_tt1[j + 1], g_r0, l_tt2[j + 1])) * g;
    const F4 rr = (Fm(At<F4>(l_tt1 + j), l0v, At<F4>(r_t1 + j) * r1v) + At<F4>(r_tt2 + j)) * gv;
    Put(lmix + j, l);
    Put(rmix + j, rr);
  }
}

}  // namespace ttrv

// ---------------------------------------------------------------------------------------------------------------------
// sub_82467370 - stereo_room_t<float>::process: r3 = the room, r4 = the two input pointers (L, R; +100 of the room picks L
// only / R only), r5 = the output pointers (0, 1, 3 and 4 written), 256 samples.
namespace n_82467370 {

inline bool Run(PPCContext& ctx, uint8_t* base) {
  using namespace ttrv;
  const u32 room = ctx.r3.u32, vin = ctx.r4.u32, vout = ctx.r5.u32, sp = ctx.r1.u32;
  if (!detail::Straight(room, kRoom) || !detail::Straight(vin, 8) || !detail::Straight(vout, 20)) [[unlikely]] return false;
  if (Tainted(room)) [[unlikely]] return false;
  u8* const r = ::banjo::hot::Raw(base, room);
  const int32_t mode = int32_t(Ld32(r + 100));
  const u32 in0 = tt::LdW(base, vin), in1 = tt::LdW(base, vin + 4);
  const u32 in_l = mode == 2 ? in1 : in0, in_r = mode == 1 ? in0 : in1;
  const u32 outs[4] = {tt::LdW(base, vout), tt::LdW(base, vout + 4), tt::LdW(base, vout + 12), tt::LdW(base, vout + 16)};
  const u32 frame = sp - 17888u;
  for (u32 in : {in_l, in_r}) {
    const u32 ilo = in & ~15u, ilen = (in - ilo) + kInputSpan;
    if (!detail::Straight(ilo, ilen) || tt::Overlap(ilo, ilen, room, kRoom) || tt::Overlap(ilo, ilen, frame, 17920))
        [[unlikely]]
      return false;
    for (u32 o : outs)
      if (tt::Overlap(ilo, ilen, o & ~15u, 1024)) [[unlikely]] return false;
  }
  for (u32 o : outs)
    if (!detail::Straight(o & ~15u, 1024) || tt::Overlap(o & ~15u, 1024, room, kRoom) ||
        tt::Overlap(o & ~15u, 1024, frame, 17920)) [[unlikely]]
      return false;
  if (!StateOk(r)) [[unlikely]] return false;

  Scratch& sc = ThreadScratch();
  {
    // Non-finite input samples or a NaN parameter: left to the copy, this call and every later one on this room.
    const u8* const pl = ::banjo::hot::Raw(base, in_l);
    const u8* const pr = ::banjo::hot::Raw(base, in_r);
    u32 any = 0;
    for (u32 i = 0; i < kInputSpan / 4; ++i) {
      const u32 a = Ld32(pl + 4 * i), b = Ld32(pr + 4 * i);
      any |= u32((a & 0x7F800000u) == 0x7F800000u) | u32((b & 0x7F800000u) == 0x7F800000u);
      std::memcpy(sc.in_l + i, &a, 4);
      std::memcpy(sc.in_r + i, &b, 4);
    }
    if (any || !ParamsOk(r)) [[unlikely]] {
      Taint(room);
      return false;
    }
  }
  const Call c{base, room, r};
  ctx.fpscr.disableFlushMode();
  Consts k;
  k.one = tt::LdF(base, 0x82003DACu);
  k.step = tt::LdF(base, 0x82079F90u);
  k.idle = tt::LdF(base, 0x82003DA8u);
  k.fade_scale = tt::LdF(base, 0x820058B8u);
  k.copy_step = tt::LdF(base, 0x820058B4u);
  k.late_out = tt::LdF(base, 0x82003EB8u);
  k.tap_in = tt::LdF(base, 0x820058BCu);

  // The two input chains.
  float* const al6p = sc.al6c + 2;
  float* const ar6p = sc.ar6c + 2;
  VarDelay<16384, true>(c, 104, sc.in_l, sc.vdo, k);
  Occlusion(c, 131240, sc.vdo, sc.occ, k);
  ThreeTap<512>(c, 131312, sc.occ, sc.l_tt1, sc.l_tt2);
  AllpassInPlace<128>(c, 133404, sc.l_tt1);
  ThreeTap<2048>(c, 133940, sc.l_tt1, sc.l_t1, sc.l3);
  AllpassInPlace<256>(c, 142176, sc.l_t1);
  Allpass512Out(c, 143224, sc.l_t1, sc.l_ap);
  TwoTap1024(c, 145296, sc.l_ap, sc.al5, al6p);
  VarDelay<16384, true>(c, 65672, sc.in_r, sc.vdo, k);
  Occlusion(c, 131272, sc.vdo, sc.occ, k);
  ThreeTap<512>(c, 149432, sc.occ, sc.r_tt1, sc.r_tt2);
  AllpassInPlace<128>(c, 151524, sc.r_tt1);
  ThreeTap<2048>(c, 152060, sc.r_tt1, sc.r_t1, sc.r3);
  AllpassInPlace<256>(c, 160296, sc.r_t1);
  Allpass512Out(c, 161344, sc.r_t1, sc.r_ap);
  TwoTap1024(c, 163416, sc.r_ap, sc.ar5, ar6p);

  CrossMix(c, sc.lmix, sc.rmix, sc.r_tt1, sc.l_t1, sc.l_tt2, sc.l_tt1, sc.r_t1, sc.r_tt2);

  // The late network.
  LateState st;
  st.Load(r);
  const LateIo io{sc.al5, al6p, sc.ar5, ar6p, sc.l3, sc.r3, sc.lmix, sc.rmix};
  if (LateBlockOk(st))
    LateBlock(st, io, k.tap_in, k.late_out, sc.Y);
  else
    LatePerSample(st, io, k.tap_in, k.late_out);
  st.Store(r);
  st.Cards(c);

  // Output allpasses and the final vardelays.
  AllpassInPlace<512>(c, 299312, sc.al5);
  AllpassInPlace<512>(c, 301384, sc.al5);
  AllpassInPlace<512>(c, 303456, sc.ar5);
  AllpassInPlace<512>(c, 305528, sc.ar5);
  VarDelay<256, false>(c, 307600, al6p, sc.al6c, k);
  VarDelay<256, false>(c, 308656, ar6p, sc.ar6c, k);
  tt::StkW(base, sp + 20u, room);  // stw r30,17908(r1): the caller's home slot

  // The output mix (flush on): front = (one - wet) * in + wet * late, surround = 2 * wet * tail. Every load of a step
  // comes before its stores; the outputs do not overlap the inputs (above), and their order among themselves is the
  // original's (surround L, surround R, front L, front R).
  ctx.fpscr.enableFlushMode();
  {
    using V = simde__m128;
    const auto host = [](const float* p) { return simde_mm_loadu_ps(p); };
    const auto ld = [&](u32 a) {  // lvx: lane k = word k here, as the host arrays
      F4 v = LdF4(::banjo::hot::Raw(base, a & ~15u));
      V o;
      std::memcpy(&o, &v, 16);
      return o;
    };
    const auto put = [&](u32 a, V v) {
      F4 o;
      std::memcpy(&o, &v, 16);
      StF4(::banjo::hot::Raw(base, a & ~15u), o);
    };
    const V wet = simde_mm_set1_ps(LdF(r + 92));
    const V dry = simde_mm_sub_ps(ld(0x825C2310u), wet), wet2 = simde_mm_add_ps(wet, wet);
    for (u32 i = 0; i < 256; i += 8) {
      const u32 b = 4 * i;
      const V f0 = REX_VMADDFP(dry, ld(in_l + b), simde_mm_mul_ps(wet, host(sc.al5 + i)));
      const V f1 = REX_VMADDFP(dry, ld(in_l + 16 + b), simde_mm_mul_ps(wet, host(sc.al5 + i + 4)));
      const V g0 = REX_VMADDFP(dry, ld(in_r + b), simde_mm_mul_ps(wet, host(sc.ar5 + i)));
      const V g1 = REX_VMADDFP(dry, ld(in_r + 16 + b), simde_mm_mul_ps(wet, host(sc.ar5 + i + 4)));
      const V s0 = simde_mm_mul_ps(wet2, host(sc.al6c + i)), s1 = simde_mm_mul_ps(wet2, host(sc.al6c + i + 4));
      const V t0 = simde_mm_mul_ps(wet2, host(sc.ar6c + i)), t1 = simde_mm_mul_ps(wet2, host(sc.ar6c + i + 4));
      put(outs[2] + b, s0);
      put(outs[3] + b, t0);
      put(outs[2] + 16 + b, s1);
      put(outs[3] + 16 + b, t1);
      put(outs[0] + b, f0);
      put(outs[0] + 16 + b, f1);
      put(outs[1] + 16 + b, g1);
      put(outs[1] + b, g0);
    }
    for (u32 o : outs) ::banjo::hot::Card(base, o & ~15u, 1024);
  }
  return true;
}

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!tt::On(kN82467370) || !tt::Runs<S>()) [[unlikely]] return false;
#if TT_HAND_CHECK
  if (tt::CheckWanted(kN82467370)) [[unlikely]] return tt::CheckReverb(ctx, base, &Run);
#endif
  return Run(ctx, base);
}

}  // namespace n_82467370
