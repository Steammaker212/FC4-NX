// fc4-nx (2026-12-22): XAudio2 as linked into the game (0x83F50000 to 0x83FA0000), rewritten where it costs (fc4_native.h).
// One pass makes 256 samples (5.33 ms) for every voice, whatever the frame rate: 15 ms of CPU in a village frame of 62 ms.
//
// The walk over the graph (83F73270, 1.0 ms, and the first touch of each object in the functions it calls, about 4 ms more):
//   every pass runs some 100 nodes (voices, sends, effects), each a dozen small objects that nobody has touched for 5 ms.
//   The time goes into waiting for one cache miss after the other. Here the lines of a node are noted when it has run (its
//   objects are in the cache then) and fetched together two nodes ahead in the next pass. A note is only a hint: a wrong
//   one costs a useless fetch, never a wrong result. The walk's lock is taken twice a node; with one mixer thread (the
//   game's setting) nobody else ever takes it (its users: 83F73270, the engine's set-up and its end), so it is left out.
//
// Mixers (3.7 ms): add a voice to a buffer with a volume per output channel, each volume moving by a step per sample.
//   83F5EEB8 one channel to 5.1, 83F5F2C8 stereo to 5.1, 83F5F6C0 every channel to itself (mono sends, buses).
//   The recompiled code checks a store card and swaps bytes through a table for every vector, and adds the steps also where
//   they are zero. Here: the cards once per call, the steps only where a volume moves, and a voice of volume 0 leaves the
//   buffer as it is. The order and the rounding are the game's: fused in the blocks of 4 and 16 samples, a multiply then
//   an add in the samples before and after them and in 83F5F2C8.
//   A step of 0 changes nothing, except that -0 + 0 is +0: a volume of -0 takes the path with steps. Volume 0 changes
//   nothing in the buffer, except a -0 there: a buffer with one (looked for first) is mixed. Not reproduced: an infinite or
//   NaN sample times volume 0, and denormals in the buffer (no float operation leaves one there: flush to zero is on).
//
// Resamplers (2.0 ms): 83F7A918 one channel, 83F7B090 stereo, 16-bit samples, linear. The recompiled code gathers each
//   pair of neighbours with two vector loads, each through a table. Here one 32 or 64-bit load. Exact: 16-bit samples and
//   their differences are exact floats, the one rounding is the game's fused multiply-add.
#include "native/fc4_native.h"

#include <arm_neon.h>

#include <cmath>
#include <cstring>

#include <rex/ppc/fma_single.h>

REX_EXTERN(__imp__sub_83F5EEB8);
REX_EXTERN(__imp__sub_83F5F2C8);
REX_EXTERN(__imp__sub_83F5F6C0);
REX_EXTERN(__imp__sub_83F73270);
REX_EXTERN(__imp__sub_83F7A918);
REX_EXTERN(__imp__sub_83F7B090);

namespace fc4::xaudio {

using namespace fc4::native;

namespace {

// ---------------------------------------------------------------------------------------------------------------- mixers

[[gnu::always_inline]] inline float32x4_t LoadV(const uint8_t* p) { return vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(p))); }
[[gnu::always_inline]] inline float32x2_t LoadD(const uint8_t* p) { return vreinterpret_f32_u8(vrev32_u8(vld1_u8(p))); }
[[gnu::always_inline]] inline void StoreV(uint8_t* p, float32x4_t v) { vst1q_u8(p, vrev32q_u8(vreinterpretq_u8_f32(v))); }
[[gnu::always_inline]] inline void StoreD(uint8_t* p, float32x2_t v) { vst1_u8(p, vrev32_u8(vreinterpret_u8_f32(v))); }
[[gnu::always_inline]] inline float LoadF(const uint8_t* p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return __builtin_bit_cast(float, __builtin_bswap32(v));
}
[[gnu::always_inline]] inline void StoreF(uint8_t* p, float v) {
  const uint32_t w = __builtin_bswap32(__builtin_bit_cast(uint32_t, v));
  std::memcpy(p, &w, 4);
}
[[gnu::always_inline]] inline float32x4_t Set(float a, float b, float c, float d) {
  const float v[4] = {a, b, c, d};
  return vld1q_f32(v);
}

struct Job {
  uint32_t src, dst, volumes, steps, count, channels, adds, planar;
  Job(const PPCContext& ctx, uint8_t* base) {
    const uint32_t at = ctx.r3.u32;
    src = Load32(base, at), dst = Load32(base, at + 4), volumes = Load32(base, at + 8), steps = Load32(base, at + 12);
    count = Load32(base, at + 20), channels = Load32(base, at + 24), adds = Load32(base, at + 32), planar = Load32(base, at + 36);
  }
  bool Sane(uint32_t align) const {
    return count - 1 < 0x10000 && !(src & 3) && !(dst & (align - 1)) && dst < 0xE0000000u && src < 0xE0000000u;
  }
};

// What the volumes do in this call.
enum class Volume { kMoves, kStays, kSilent };
Volume Kind(const float* volume, const float* step, int n) {
  uint32_t steps = 0, volumes = 0;
  bool minus = false;
  for (int i = 0; i < n; ++i) {
    const uint32_t v = __builtin_bit_cast(uint32_t, volume[i]);
    steps |= __builtin_bit_cast(uint32_t, step[i]) << 1, volumes |= v, minus |= v == 0x80000000u;
  }
  return steps || minus ? Volume::kMoves : volumes ? Volume::kStays : Volume::kSilent;
}

// Is there a -0 among 'floats' numbers? (Not a multiple of 4: yes.)
bool HasMinusZero(const uint8_t* p, uint32_t floats) {
  if (floats & 3)
    return true;
  const uint32x4_t minus = vdupq_n_u32(0x00000080u);  // -0 as it lies in guest memory
  while (floats) {
    uint32x4_t any = vdupq_n_u32(0);
    const uint32_t part = floats < 64 ? floats : 64;
    for (uint32_t i = 0; i < part; i += 4)
      any = vorrq_u32(any, vceqq_u32(vreinterpretq_u32_u8(vld1q_u8(p + 4 * i)), minus));
    if (vmaxvq_u32(any))
      return true;
    p += 4 * part, floats -= part;
  }
  return false;
}

// 'w': the volumes of the second sample.
template <bool kAdd, bool kMove>
void MonoTo6(const uint8_t* src, uint8_t* dst, uint32_t count, const float* v, const float* w, const float* d) {
  float32x4_t a0 = Set(v[0], v[1], v[2], v[3]), a1 = Set(v[4], v[5], w[0], w[1]), a2 = Set(w[2], w[3], w[4], w[5]);
  const float32x4_t d0 = Set(d[0], d[1], d[2], d[3]), d1 = Set(d[4], d[5], d[0], d[1]), d2 = Set(d[2], d[3], d[4], d[5]);
  const auto one = [&] {
    const float s = LoadF(src);
    float32x4_t x = vmulq_n_f32(a0, s);
    float32x2_t y = vmul_n_f32(vget_low_f32(a1), s);
    if (kAdd)
      x = vaddq_f32(x, LoadV(dst)), y = vadd_f32(y, LoadD(dst + 16));
    StoreV(dst, x), StoreD(dst + 16, y);
    if (kMove)
      a0 = vaddq_f32(a0, d0), a1 = vaddq_f32(a1, d1);
    src += 4, dst += 24;
  };
  if (uintptr_t(dst) & 8) {  // the game's blocks start at a multiple of 16
    if (kMove)
      a2 = vaddq_f32(a2, d2);
    one(), --count;
  }
  const float32x4_t e0 = vaddq_f32(d0, d0), e1 = vaddq_f32(d1, d1), e2 = vaddq_f32(d2, d2);
  for (; count > 3; count -= 4, src += 16, dst += 96) {
    const float32x4_t s = LoadV(src), ab = vzip1q_f32(s, s), cd = vzip2q_f32(s, s);
    float32x4_t o[6];
    const auto mix = [&](int k, float32x4_t x, float32x4_t a) {
      o[k] = kAdd ? vfmaq_f32(LoadV(dst + 16 * k), x, a) : vmulq_f32(x, a);
    };
    mix(0, vdupq_laneq_f32(s, 0), a0), mix(1, ab, a1), mix(2, vdupq_laneq_f32(s, 1), a2);
    if (kMove)
      a0 = vaddq_f32(a0, e0), a1 = vaddq_f32(a1, e1), a2 = vaddq_f32(a2, e2);
    mix(3, vdupq_laneq_f32(s, 2), a0), mix(4, cd, a1), mix(5, vdupq_laneq_f32(s, 3), a2);
    if (kMove)
      a0 = vaddq_f32(a0, e0), a1 = vaddq_f32(a1, e1), a2 = vaddq_f32(a2, e2);
    for (int k = 0; k < 6; ++k)
      StoreV(dst + 16 * k, o[k]);
  }
  for (; count; --count)
    one();
}

void Mono51(PPCContext& ctx, uint8_t* base) {
  const Job j(ctx, base);
  float v[6], w[6], d[6] = {};
  for (int i = 0; i < 6; ++i) {
    v[i] = w[i] = LoadFloat(base, j.volumes + 4 * i);
    if (j.steps)
      d[i] = LoadFloat(base, j.steps + 4 * i), w[i] = v[i] + d[i];
  }
  const uint8_t* src = At<uint8_t>(base, j.src);
  uint8_t* dst = At<uint8_t>(base, j.dst);
  const Volume kind = Kind(v, d, 6);
  if (kind == Volume::kSilent && j.adds && !HasMinusZero(dst, 6 * j.count))
    return;
  if (kind == Volume::kMoves)
    j.adds ? MonoTo6<true, true>(src, dst, j.count, v, w, d) : MonoTo6<false, true>(src, dst, j.count, v, w, d);
  else
    j.adds ? MonoTo6<true, false>(src, dst, j.count, v, w, d) : MonoTo6<false, false>(src, dst, j.count, v, w, d);
  rex::memory::MarkStoreCards(j.dst, 24 * j.count);
}

template <bool kAdd>
void StereoTo6Moving(const uint8_t* src, uint8_t* dst, uint32_t frames, const float* v, const float* d) {
  float32x4_t l0 = Set(v[0], v[2], v[4], v[6]), r0 = Set(v[1], v[3], v[5], v[7]);
  float32x4_t both = Set(v[8], v[10], v[9], v[11]);
  const float32x4_t dl = Set(d[0], d[2], d[4], d[6]), dr = Set(d[1], d[3], d[5], d[7]), db = Set(d[8], d[10], d[9], d[11]);
  for (; frames; --frames, src += 8, dst += 24) {
    const float32x2_t s = LoadD(src);
    float32x4_t x = vmulq_lane_f32(l0, s, 0);
    float32x2_t y = vmul_lane_f32(vget_low_f32(both), s, 0);
    if (kAdd)
      x = vaddq_f32(x, LoadV(dst)), y = vadd_f32(y, LoadD(dst + 16));
    StoreV(dst, vaddq_f32(x, vmulq_lane_f32(r0, s, 1)));
    StoreD(dst + 16, vadd_f32(y, vmul_lane_f32(vget_high_f32(both), s, 1)));
    l0 = vaddq_f32(l0, dl), r0 = vaddq_f32(r0, dr), both = vaddq_f32(both, db);
  }
}

template <bool kAdd>
void StereoTo6Still(const uint8_t* src, uint8_t* dst, uint32_t frames, const float* v) {
  const float32x4_t l[3] = {Set(v[0], v[2], v[4], v[6]), Set(v[8], v[10], v[0], v[2]), Set(v[4], v[6], v[8], v[10])};
  const float32x4_t r[3] = {Set(v[1], v[3], v[5], v[7]), Set(v[9], v[11], v[1], v[3]), Set(v[5], v[7], v[9], v[11])};
  for (; frames > 1; frames -= 2, src += 16, dst += 48) {
    const float32x4_t s = LoadV(src);
    const float32x4_t ls[3] = {vdupq_laneq_f32(s, 0), vtrn1q_f32(s, s), vdupq_laneq_f32(s, 2)};
    const float32x4_t rs[3] = {vdupq_laneq_f32(s, 1), vtrn2q_f32(s, s), vdupq_laneq_f32(s, 3)};
    float32x4_t o[3];
    for (int k = 0; k < 3; ++k) {
      float32x4_t x = vmulq_f32(ls[k], l[k]);
      if (kAdd)
        x = vaddq_f32(x, LoadV(dst + 16 * k));
      o[k] = vaddq_f32(x, vmulq_f32(rs[k], r[k]));
    }
    for (int k = 0; k < 3; ++k)
      StoreV(dst + 16 * k, o[k]);
  }
  if (frames) {
    const float none[12] = {};
    StereoTo6Moving<kAdd>(src, dst, 1, v, none);
  }
}

void Stereo51(PPCContext& ctx, uint8_t* base) {
  const Job j(ctx, base);
  float v[12], d[12] = {};
  for (int i = 0; i < 12; ++i) {
    v[i] = LoadFloat(base, j.volumes + 4 * i);
    if (j.steps)
      d[i] = LoadFloat(base, j.steps + 4 * i);
  }
  const uint8_t* src = At<uint8_t>(base, j.src);
  uint8_t* dst = At<uint8_t>(base, j.dst);
  const uint32_t frames = (j.count + 1) / 2;
  const Volume kind = Kind(v, d, 12);
  if (kind == Volume::kSilent && j.adds && !HasMinusZero(dst, 6 * frames))
    return;
  if (kind == Volume::kMoves)
    j.adds ? StereoTo6Moving<true>(src, dst, frames, v, d) : StereoTo6Moving<false>(src, dst, frames, v, d);
  else
    j.adds ? StereoTo6Still<true>(src, dst, frames, v) : StereoTo6Still<false>(src, dst, frames, v);
  rex::memory::MarkStoreCards(j.dst, 24 * frames);
}

template <bool kAdd, bool kMove>
void Each(const uint8_t* src, uint8_t* dst, uint32_t dst_at, uint32_t count, float32x4_t g, float32x4_t d) {
  const float32x4_t first = Set(1.0f, 0.0f, 0.0f, 0.0f);
  const auto one = [&] {  // the lanes turn: the first is this sample's
    const float32x4_t next = kMove ? vfmaq_f32(g, d, first) : g;
    float x = vgetq_lane_f32(vmulq_n_f32(g, LoadF(src)), 0);
    if (kAdd) {
      const float32x2_t sum = vadd_f32(vdup_n_f32(x), vdup_n_f32(LoadF(dst)));  // (never fused with the multiply)
      x = vget_lane_f32(sum, 0);
    }
    StoreF(dst, x);
    g = vextq_f32(next, next, 1), d = vextq_f32(d, d, 1);
    src += 4, dst += 4;
  };
  if (count > 15)
    for (; dst_at & 0x3C; dst_at += 4, --count)
      one();
  for (; count > 15; count -= 16, src += 64, dst += 64) {
    float32x4_t o[4];
    for (int k = 0; k < 4; ++k) {
      const float32x4_t s = LoadV(src + 16 * k);
      o[k] = kAdd ? vfmaq_f32(LoadV(dst + 16 * k), s, g) : vmulq_f32(s, g);
      if (kMove)
        g = vaddq_f32(g, d);
    }
    for (int k = 0; k < 4; ++k)
      StoreV(dst + 16 * k, o[k]);
  }
  for (; count; --count)
    one();
}

void EachChannel(PPCContext& ctx, uint8_t* base) {
  const Job j(ctx, base);
  const auto volume = [&](int i) { return LoadFloat(base, j.volumes + 4 * i); };
  const auto step = [&](int i) { return j.steps ? LoadFloat(base, j.steps + 4 * i) : 0.0f; };
  float g[4], d[4];
  if (j.planar || j.channels == 1) {
    const float v = volume(0), s = step(0);
    g[0] = g[1] = g[2] = g[3] = v;
    if (j.steps) {
      g[1] = v + s;
      g[2] = float(rex::ppc::FmaddsSingle(double(s), 2.0, double(v)));
      g[3] = float(rex::ppc::FmaddsSingle(double(s), 3.0, double(v)));
    }
    d[0] = d[1] = d[2] = d[3] = s * 4.0f;
  } else if (j.channels == 2) {
    const float a = volume(0), b = volume(3), da = step(0), db = step(3);
    g[0] = a, g[1] = b, g[2] = j.steps ? da + a : a, g[3] = j.steps ? b + db : b;
    d[0] = d[2] = da * 2.0f, d[1] = d[3] = db * 2.0f;
  } else {
    for (int i = 0; i < 4; ++i)
      g[i] = volume(5 * i), d[i] = step(5 * i);
  }
  const uint8_t* src = At<uint8_t>(base, j.src);
  uint8_t* dst = At<uint8_t>(base, j.dst);
  const Volume kind = Kind(g, d, 4);
  if (kind == Volume::kSilent && j.adds && !HasMinusZero(dst, j.count))
    return;
  const float32x4_t gv = vld1q_f32(g), dv = vld1q_f32(d);
  if (kind == Volume::kMoves)
    j.adds ? Each<true, true>(src, dst, j.dst, j.count, gv, dv) : Each<false, true>(src, dst, j.dst, j.count, gv, dv);
  else
    j.adds ? Each<true, false>(src, dst, j.dst, j.count, gv, dv) : Each<false, false>(src, dst, j.dst, j.count, gv, dv);
  rex::memory::MarkStoreCards(j.dst, 4 * j.count);
}

// ----------------------------------------------------------------------------------------------------------- resamplers

constexpr float kFrom16 = 1.0f / 32768.0f;

[[gnu::always_inline]] inline int16_t Sample(const uint8_t* p) {
  uint16_t v;
  std::memcpy(&v, p, 2);
  return int16_t(__builtin_bswap16(v));
}

// a + (b - a) * fraction for 8 neighbours a, b.
[[gnu::always_inline]] inline void Blend8(uint8_t* out, int16x8_t a, int16x8_t b, uint32x4_t f0, uint32x4_t f1) {
  const float32x4_t a0 = vcvtq_n_f32_s32(vmovl_s16(vget_low_s16(a)), 15), a1 = vcvtq_n_f32_s32(vmovl_high_s16(a), 15);
  const float32x4_t s0 = vcvtq_n_f32_s32(vsubl_s16(vget_low_s16(b), vget_low_s16(a)), 15);
  const float32x4_t s1 = vcvtq_n_f32_s32(vsubl_high_s16(b, a), 15);
  StoreV(out, vfmaq_f32(a0, s0, vcvtq_n_f32_u32(vshrq_n_u32(f0, 1), 31)));
  StoreV(out + 16, vfmaq_f32(a1, s1, vcvtq_n_f32_u32(vshrq_n_u32(f1, 1), 31)));
}

// 83F7A4C8 (one channel) and 83F7AC88 (two): 'count' floats from 16-bit samples; 'at' is 32.32 in frames. Returns the end.
template <int kChannels>
uint64_t Resample(const uint8_t* src, uint8_t* out, uint32_t count, uint64_t at, uint64_t step) {
  constexpr uint32_t kFrames = 8 / kChannels;  // of 8 floats
  const uint32_t low = uint32_t(step);
  const uint32_t mono[4] = {0, low, 2 * low, 3 * low}, stereo[4] = {0, 0, low, low};
  uint32x4_t f = vaddq_u32(vdupq_n_u32(uint32_t(at)), vld1q_u32(kChannels == 1 ? mono : stereo));
  const uint32x4_t half = vdupq_n_u32(low * (kFrames / 2)), whole = vdupq_n_u32(low * kFrames);
  const auto next = [&] {
    const uint8_t* here = src + 2 * kChannels * (at >> 32);
    at += step;
    return here;
  };
  for (; count > 7; count -= 8, out += 32, f = vaddq_u32(f, whole)) {
    int16x8_t a, b;
    if constexpr (kChannels == 1) {
      const auto four = [&] {
        uint32x4_t p = vld1q_dup_u32(reinterpret_cast<const uint32_t*>(next()));
        p = vld1q_lane_u32(reinterpret_cast<const uint32_t*>(next()), p, 1);
        p = vld1q_lane_u32(reinterpret_cast<const uint32_t*>(next()), p, 2);
        p = vld1q_lane_u32(reinterpret_cast<const uint32_t*>(next()), p, 3);
        return vreinterpretq_s16_u8(vrev16q_u8(vreinterpretq_u8_u32(p)));
      };
      const int16x8_t x = four(), y = four();
      a = vuzp1q_s16(x, y), b = vuzp2q_s16(x, y);
    } else {
      const auto two = [&] {
        const uint8x8_t p = vld1_u8(next());
        return vreinterpretq_s32_u8(vrev16q_u8(vcombine_u8(p, vld1_u8(next()))));
      };
      const int32x4_t x = two(), y = two();
      a = vreinterpretq_s16_s32(vuzp1q_s32(x, y)), b = vreinterpretq_s16_s32(vuzp2q_s32(x, y));
    }
    Blend8(out, a, b, f, vaddq_u32(f, half));
  }
  for (; count; count -= kChannels) {
    const float fraction = vcvts_n_f32_u32(uint32_t(at) >> 1, 31);
    const uint8_t* here = next();
    for (int c = 0; c < kChannels; ++c, out += 4) {
      const float a = float(Sample(here + 2 * c)) * kFrom16, b = float(Sample(here + 2 * (c + kChannels))) * kFrom16;
      StoreF(out, std::fmaf(b - a, fraction, a));
    }
  }
  return at;
}

struct Source {
  uint32_t at, src, dst, history, samples, count;
  float fraction, ratio;
  int32_t position;
  Source(const PPCContext& ctx, uint8_t* base, int channels) {
    at = ctx.r3.u32;
    src = Load32(base, at), dst = Load32(base, at + 4), history = Load32(base, at + 8) + 8 * channels;
    fraction = LoadFloat(base, at + 12), ratio = LoadFloat(base, at + 16);
    samples = Load32(base, at + 24), count = Load32(base, at + 28), position = int32_t(Load32(base, at + 36));
  }
  bool Sane(int channels) const {
    const uint32_t odd = uint32_t(channels - 1);
    return samples - 1 < 0x100000 && count - 1 < 0x4000 && !(count & odd) && !(samples & odd) && !(uint32_t(position) & odd) &&
           position >= -channels && position < 0x100000 && ratio > 0.0f && ratio < 256.0f && fraction >= 0.0f &&
           fraction < 1.0f && !(src & 1) && !(dst & 3) && src < 0xE0000000u && dst < 0xE0000000u;
  }
};

// The samples before a block's first are kept as floats in 'history' (index -2 and -1 a channel; 0: the block's first).
template <int kChannels>
void Linear(PPCContext& ctx, uint8_t* base) {
  const Source s(ctx, base, kChannels);
  const uint8_t* src = At<uint8_t>(base, s.src);
  uint8_t* history = At<uint8_t>(base, s.history);
  uint8_t* out = At<uint8_t>(base, s.dst);
  const auto old = [&](int i) { return LoadF(history + 4 * i); };
  const int whole = int(s.ratio), n = int(s.samples);
  const float part = s.ratio - float(whole);
  float f = s.fraction;
  int position = s.position;
  uint32_t done = 0;
  for (int c = 0; c < kChannels; ++c)
    StoreF(history + 4 * c, float(Sample(src + 2 * c)) * kFrom16);
  while (position < kChannels && done < s.count) {
    for (int c = 0; c < kChannels; ++c) {
      const float a = old(position + c - kChannels), b = old(position + c);
      StoreF(out + 4 * (done + c), float(rex::ppc::FmaddsSingle(double(b - a), double(f), double(a))));
    }
    done += kChannels, position += kChannels * whole, f = part + f;
    if (f >= 1.0f)
      f = f - 1.0f, position += kChannels;
  }
  const uint64_t step = uint64_t(int64_t(double(s.ratio) * 4294967296.0));
  const uint64_t start = uint64_t(int64_t(double(f) * 4294967296.0));
  const uint64_t end = Resample<kChannels>(src + 2 * (position - kChannels), out + 4 * done, s.count - done, start, step);
  f = float(double(uint32_t(end)) * 2.3283064365386963e-10);
  position += kChannels * int(end >> 32);
  if (f >= 1.0f)
    position = n, f = 0.0f;
  if (position < n - kChannels)
    position = n - kChannels;
  StoreFloat(base, s.at + 12, f);
  Store32(base, s.at + 36, uint32_t(position - n));
  int i = position - n - kChannels;
  for (; i < -n; ++i)
    StoreF(history + 4 * i, old(i + n));
  for (; i < 0; ++i)
    StoreF(history + 4 * i, float(Sample(src + 2 * (i + n))) * kFrom16);
  rex::memory::MarkStoreCards(s.history - 8 * kChannels, 12 * kChannels);
  rex::memory::MarkStoreCards(s.dst, 4 * s.count);
}

// ------------------------------------------------------------------------------------------------- the walk over the graph

// Vtables: the nodes, two effects (IXAPO), a voice's callbacks for data the hardware decodes, and the range of XAudio2's own.
constexpr uint32_t kVoiceNode = 0x822BC534, kSendNode = 0x822BC4FC, kResampler = 0x8229F878, kMixer = 0x8229F9A0;
constexpr uint32_t kXmaVoice = 0x8229F4F0, kXAudioFirst = 0x8229F000, kXAudioEnd = 0x822A0000;
constexpr uint32_t kOneNode = 0x8257CDA0;  // "how many nodes at once": the word at +104 (a small function shared by many classes)

// The lines of a node, noted after it ran, for the pass to come.
struct alignas(64) Note {
  static constexpr uint32_t kMost = 44;
  uint32_t node, lines, turn, spare;
  uint32_t line[kMost];
  void Add(uint32_t at) {
    if (at && lines < kMost)
      line[lines++] = at;
  }
};
static_assert(sizeof(Note) == 192);

struct Pass {
  static constexpr uint32_t kNotes = 256;
  Note notes[kNotes + 4];
  struct {
    uint32_t address;
    PPCFunc* function;
  } called[64];
};

Pass& ThisPass() {
  static thread_local constinit Pass* pass = nullptr;
  if (!pass) [[unlikely]]
    pass = new Pass();
  return *pass;
}

[[gnu::always_inline]] inline void Fetch(const Note& n, uint8_t* base) {
  for (uint32_t k = 0; k < n.lines; ++k)
    __builtin_prefetch(At<uint8_t>(base, n.line[k]));
}

void NoteEffect(Note& n, uint8_t* base, uint32_t effect) {
  if (!effect)
    return;
  n.Add(effect), n.Add(effect + 64);
  const uint32_t kind = Load32(base, effect);
  if (kind == kResampler) {
    n.Add(Load32(base, effect + 48));
  } else if (kind == kMixer) {
    n.Add(effect + 128), n.Add(effect + 192), n.Add(effect + 256);
    n.Add(Load32(base, effect + 176)), n.Add(Load32(base, effect + 208)), n.Add(Load32(base, effect + 212));
  } else {
    n.Add(effect + 128);
  }
}

// Everything read here was read by the node itself a moment ago.
[[gnu::noinline]] void NoteNode(Note& n, uint8_t* base, uint32_t node, uint32_t cell) {
  n.node = node, n.lines = 0, n.turn = 0;
  const uint32_t kind = Load32(base, node);
  if (kind == kVoiceNode) {
    n.lines = 4;  // where the voice reads: see Remember
    n.line[0] = n.line[1] = n.line[2] = n.line[3] = node;
    n.Add(cell);
    for (uint32_t at = 0; at <= 256; at += 64)
      n.Add(node + at);
    const uint32_t to = Load32(base, node + 80), buffer = to ? Load32(base, to) : 0;
    n.Add(to), n.Add(buffer);
    if (buffer)
      n.Add(Load32(base, buffer + 56));
    NoteEffect(n, base, Load32(base, node + 8));
    NoteEffect(n, base, Load32(base, node + 256));
    const uint32_t client = Load32(base, node + 268), type = client ? Load32(base, client) : 0;
    if (type >= kXAudioFirst && type < kXAudioEnd) {  // 'client' is at +180 of an XAudio2 source voice
      const uint32_t voice = client - 180, leap = Load32(base, voice + 184), owner = Load32(base, voice + 236);
      n.Add(voice + 88), n.Add(client), n.Add(voice + 236), n.Add(owner);
      if (leap)
        n.Add(leap), n.Add(leap + 148), n.Add(Load32(base, leap + 12));
      if (type == kXmaVoice) {
        n.Add(voice + 492), n.Add(voice + 528), n.Add(voice + 576), n.Add(Load32(base, voice + 568));
        if (const uint32_t decoder = Load32(base, voice + 516)) {
          const uint32_t streams = Load32(base, decoder + 8);
          n.Add(decoder), n.Add(streams);
          if (streams)
            n.Add(streams + 64), n.Add(Load32(base, streams + 64));
        }
      }
    }
    return;
  }
  n.Add(cell), n.Add(node), n.Add(node + 64), n.Add(node + 120);
  if (kind == kSendNode) {
    for (const uint32_t list : {Load32(base, node + 40), Load32(base, node + 80)}) {
      const uint32_t buffer = list ? Load32(base, list) : 0;
      n.Add(list), n.Add(buffer);
      if (buffer)
        n.Add(buffer + 56);
    }
    for (const uint32_t list : {Load32(base, node + 108), Load32(base, node + 112)}) {
      n.Add(list);
      if (list)
        n.Add(Load32(base, list));
    }
    NoteEffect(n, base, Load32(base, node + 8));
  }
}

[[gnu::always_inline]] inline void Remember(Note& n, uint8_t* base, uint32_t node, uint32_t cell) {
  if (n.node != node || ++n.turn >= 16) [[unlikely]]  // (now and then again: its objects may have changed)
    NoteNode(n, base, node, cell);
  if (Load32(base, node) != kVoiceNode)
    return;
  if (const uint32_t buffer = Load32(base, node + 184)) {
    const uint32_t at = Load32(base, node + 188);
    n.line[0] = buffer, n.line[1] = at, n.line[2] = at + 64, n.line[3] = at + 128;
  }
}

void Walk(PPCContext& ctx, uint8_t* base) {
  Pass& pass = ThisPass();
  const uint32_t engine = ctx.r3.u32;
  const uint64_t index = ctx.r4.u64, r1 = ctx.r1.u64;
  ctx.r1.u64 = ctx.r1.u32 - 144;
  const auto call = [&](uint32_t address) {
    auto& c = pass.called[(address >> 3) & 63];
    if (c.address != address) [[unlikely]] {
      c.function = rex::runtime::ResolveIndirectFunction(address);
      c.address = address;
    }
    rex::ppc::CallGuest(c.function, ctx, base);
  };
  uint32_t i = 0;
  Fetch(pass.notes[0], base), Fetch(pass.notes[1], base);
  while (uint32_t cell = Load32(base, engine + 616)) {
    if (Load32(base, engine + 632))
      break;
    Store32(base, engine + 616, Load32(base, cell + 4));
    uint32_t node = Load32(base, cell), many;
    if (const uint32_t how = Load32(base, Load32(base, node) + 12); how == kOneNode) {
      many = Load32(base, node + 104);
    } else {
      ctx.r3.u64 = node;
      call(how);
      many = ctx.r3.u32;
    }
    uint32_t next = Load32(base, engine + 616);
    if (many == 0xFFFFFFFFu) {
      Store32(base, engine + 632, 1);
      many = 0;
    } else {
      for (uint32_t k = many - 1; k; --k)
        if (const uint32_t skipped = Load32(base, engine + 616))
          Store32(base, engine + 616, Load32(base, skipped + 4));
    }
    for (; many; --many) {
      Fetch(pass.notes[i + 2], base);
      ctx.r3.u64 = node, ctx.r4.u64 = index;
      call(Load32(base, Load32(base, node)));
      Remember(pass.notes[i], base, node, cell);
      if (i < Pass::kNotes)
        ++i;
      cell = next;
      if (next)
        node = Load32(base, cell), next = Load32(base, cell + 4);
      else
        node = 0;
    }
  }
  ctx.r1.u64 = r1;
}

}  // namespace
}  // namespace fc4::xaudio

#define FC4_XAUDIO_HOOK(address, Plan, handled, Native, ...)                                          \
  REX_HOOK_RAW(sub_##address) {                                                                       \
    using namespace fc4::native;                                                                      \
    using namespace fc4::xaudio;                                                                      \
    static const Mode mode = ModeOf(0x##address);                                                     \
    if (mode == Mode::kOriginal) [[unlikely]]                                                         \
      return __imp__sub_##address(ctx, base);                                                         \
    const Plan;                                                                                       \
    if (!(handled)) [[unlikely]]                                                                      \
      return __imp__sub_##address(ctx, base);                                                         \
    if (mode == Mode::kVerify) [[unlikely]]                                                           \
      return Compare(0x##address, ctx, base, {__VA_ARGS__}, kNone, Native, __imp__sub_##address);     \
    Native(ctx, base);                                                                                \
  }

FC4_XAUDIO_HOOK(83F5EEB8, Job j(ctx, base), j.Sane(8), Mono51, {j.dst, 24 * j.count})
FC4_XAUDIO_HOOK(83F5F2C8, Job j(ctx, base), j.Sane(8) && !(j.src & 7), Stereo51, {j.dst, 24 * ((j.count + 1) / 2)})
FC4_XAUDIO_HOOK(83F5F6C0, Job j(ctx, base), j.Sane(4) && (j.planar || j.channels == 1 || j.channels == 2 || j.channels == 4),
                EachChannel, {j.dst, 4 * j.count})
FC4_XAUDIO_HOOK(83F7A918, Source s(ctx, base, 1), s.Sane(1), Linear<1>, {s.dst, 4 * s.count}, {s.history - 8, 12}, {s.at + 12, 28})
FC4_XAUDIO_HOOK(83F7B090, Source s(ctx, base, 2), s.Sane(2), Linear<2>, {s.dst, 4 * s.count}, {s.history - 16, 24},
                {s.at + 12, 28})

// Runs the whole graph, with its callbacks into the game: nothing to run twice ("verify" runs this one). Several mixer
// threads share the list under its lock: the recompiled code does that.
REX_HOOK_RAW(sub_83F73270) {
  using namespace fc4::native;
  static const Mode mode = ModeOf(0x83F73270);
  if (mode == Mode::kOriginal || Load32(base, ctx.r3.u32 + 60) != 1) [[unlikely]]
    return __imp__sub_83F73270(ctx, base);
  fc4::xaudio::Walk(ctx, base);
}
