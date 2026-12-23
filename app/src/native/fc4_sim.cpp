// fc4-nx (2026-12-22): animation and physics of the game's jobs, rewritten (fc4_native.h; docs/hand-and-machine-optimising-guide.md).
// The simulation must stay bit-identical: every float operation below is the recompiled code's own, in its order, with its
// rounding (fused where the game's vmaddfp is); only their arrangement (which lanes together, what is kept) is new.
//
// Rotations (82525E78, 2.35 ms a frame in the village on four threads): writes the rotations of an animation clip at one time
// into a pose. A clip has tracks that never move (three 15-bit numbers, the fourth from the unit length) and moving ones: blocks
// of up to 8 keys in a bit stream, each track with its own ranges; two keys are read, blended and normalised. The game's code
// does this one track at a time through its stack (three components a call, each with its own constants, table lookups and
// store-to-load round trips: some 500 instructions a track, 32 moving and 17 still tracks a pose). Here one pass reads the
// bits of four tracks, then the arithmetic is done once for the four, a lane a track.
#include "native/fc4_native.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <memory>
#include <vector>

#include <arm_neon.h>

#if defined(REX_VMX_ESTIMATE_ONE_STEP) || defined(REX_VRSQRTEFP_SELECT)
#error "Estimate() below is the recompiled code's default vrsqrtefp"
#endif

REX_EXTERN(__imp__sub_82525E78);
REX_EXTERN(__imp__sub_83AFB970);
REX_EXTERN(__imp__sub_83AFBCE0);
REX_EXTERN(__imp__KeTlsGetValue);

namespace fc4::sim {

using namespace fc4::native;

namespace {

// The game's vrsqrtefp as the recompiled code has it (renut_pch.h, rex_vrsqrtefp_fast_).
[[gnu::always_inline]] inline float32x4_t Estimate(float32x4_t v) {
  float32x4_t e = vrsqrteq_f32(v);
  e = vmulxq_f32(e, vrsqrtsq_f32(vmulxq_f32(v, e), e));
  return vmulxq_f32(e, vrsqrtsq_f32(vmulxq_f32(v, e), e));
}

// The game's step after it: e + e * (0.5 - (v * 0.5) * (e * e)). 'rest' is the bracket (vnmsubfp).
[[gnu::always_inline]] inline float32x4_t Refine(float32x4_t v, float32x4_t e, float32x4_t* rest) {
  const float32x4_t half = vdupq_n_f32(0.5f);
  *rest = vnegq_f32(vfmaq_f32(vnegq_f32(half), vmulq_f32(v, half), vmulq_f32(e, e)));
  return vfmaq_f32(e, e, *rest);
}

// The game's square root: v * its refined estimate; v itself where the estimate is infinite (v = 0).
[[gnu::always_inline]] inline float32x4_t Root(float32x4_t v) {
  const float32x4_t e = Estimate(v);
  float32x4_t rest;
  const float32x4_t r = vmulq_f32(v, Refine(v, e, &rest));
  return vbslq_f32(veorq_u32(vceqq_f32(rest, rest), vceqq_f32(e, e)), v, r);
}

struct Rotations4 {
  float32x4_t e[4];  // elements 0..3 of four rotations
};

// The fourth number goes in at 'place' (0..3), the other three keep their order.
[[gnu::always_inline]] inline Rotations4 Arrange(float32x4_t x, float32x4_t y, float32x4_t z, float32x4_t w, uint32x4_t place) {
  const uint32x4_t at0 = vceqzq_u32(place), at1 = vceqq_u32(place, vdupq_n_u32(1));
  const uint32x4_t at2 = vceqq_u32(place, vdupq_n_u32(2)), at3 = vceqq_u32(place, vdupq_n_u32(3));
  return {{vbslq_f32(at0, w, x), vbslq_f32(at1, w, vbslq_f32(at0, x, y)), vbslq_f32(at2, w, vbslq_f32(at3, z, y)),
           vbslq_f32(at3, w, z)}};
}

// (0 + 1) + (2 + 3): the order of the recompiled code's dot products.
[[gnu::always_inline]] inline float32x4_t Dot(const Rotations4& a, const Rotations4& b) {
  return vaddq_f32(vaddq_f32(vmulq_f32(a.e[0], b.e[0]), vmulq_f32(a.e[1], b.e[1])),
                   vaddq_f32(vmulq_f32(a.e[2], b.e[2]), vmulq_f32(a.e[3], b.e[3])));
}

// The pose being written: rotation 'bone' at pose + byte 1 of the pose + 32 * bone, two flag bits a bone from byte 2 on.
class Pose {
 public:
  Pose(uint8_t* base, uint32_t pose) : base_(base), pose_(pose), rotations_(pose + Load8(base, pose + 1)) {}

  [[gnu::always_inline]] uint8_t* At(uint32_t bone) const {
    return native::At<uint8_t>(base_, (rotations_ + 32 * bone) & ~15u);
  }
  // The rotations of up to four bones; bone ~0: not wanted.
  [[gnu::always_inline]] void Store(const Rotations4& r, const uint32_t* bones, uint32_t count) {
    const float32x4x2_t a = vtrnq_f32(r.e[0], r.e[1]), b = vtrnq_f32(r.e[2], r.e[3]);
    const float64x2_t a0 = vreinterpretq_f64_f32(a.val[0]), a1 = vreinterpretq_f64_f32(a.val[1]);
    const float64x2_t b0 = vreinterpretq_f64_f32(b.val[0]), b1 = vreinterpretq_f64_f32(b.val[1]);
    const float64x2_t rows[4] = {vzip1q_f64(a0, b0), vzip1q_f64(a1, b1), vzip2q_f64(a0, b0), vzip2q_f64(a1, b1)};
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t bone = bones[i];
      if (bone == ~0u)
        continue;
      *native::At<uint8_t>(base_, pose_ + 2 + (bone >> 2)) |= uint8_t(1u << ((bone << 1) & 6));
      vst1q_u8(At(bone), vrev32q_u8(vreinterpretq_u8_f64(rows[i])));
      lowest_ = std::min(lowest_, bone);
      highest_ = std::max(highest_, bone);
    }
  }
  void MarkStores() const {
    if (lowest_ == ~0u)
      return;
    rex::memory::MarkStoreCards(pose_ + 2 + (lowest_ >> 2), (highest_ >> 2) - (lowest_ >> 2) + 1);
    rex::memory::MarkStoreCards((rotations_ + 32 * lowest_) & ~15u, 32 * (highest_ - lowest_) + 16);
  }

 private:
  uint8_t* const base_;
  const uint32_t pose_, rotations_;
  uint32_t lowest_ = ~0u, highest_ = 0;
};

// 824E9A70: where part 'part' of the clip starts, from the clip (0: it has none).
uint32_t Part(uint8_t* base, uint32_t clip, uint32_t part) {
  const uint32_t kind = Load16(base, clip + 4) & 0xC000;
  if (kind == 0x4000)
    return part < 2 ? Load16(base, clip + 2 * (part + 14)) : 0;
  if (kind == 0x8000)
    return part < 6 ? (uint32_t(Load8(base, clip + part + 46)) << 16) + Load16(base, clip + 2 * (part + 17)) : 0;
  return (uint32_t(Load8(base, clip + part + 62)) << 16) + Load16(base, clip + 2 * (part + 20));
}

// Four still tracks: three 15-bit numbers each; their top bits (first, second) say where the fourth goes.
[[gnu::always_inline]] inline Rotations4 StillTracks(const uint16_t* packed, float32x4_t scale, float32x4_t low) {
  const uint16x4x3_t raw = vld3_u16(packed);
  const uint16x4_t h0 = vreinterpret_u16_u8(vrev16_u8(vreinterpret_u8_u16(raw.val[0])));
  const uint16x4_t h1 = vreinterpret_u16_u8(vrev16_u8(vreinterpret_u8_u16(raw.val[1])));
  const uint16x4_t h2 = vreinterpret_u16_u8(vrev16_u8(vreinterpret_u8_u16(raw.val[2])));
  const auto number = [&](uint16x4_t h) {
    return vfmaq_f32(low, vcvtq_f32_u32(vmovl_u16(vbic_u16(h, vdup_n_u16(0x8000)))), scale);
  };
  const float32x4_t x = number(h0), y = number(h1), z = number(h2);
  const uint32x4_t place = vmovl_u16(vorr_u16(vshl_n_u16(vshr_n_u16(h1, 15), 1), vshr_n_u16(h0, 15)));
  const float32x4_t sum = vaddq_f32(vmulq_f32(z, z), vaddq_f32(vmulq_f32(y, y), vmulq_f32(x, x)));
  return Arrange(x, y, z, Root(vsubq_f32(vdupq_n_f32(1.0f), sum)), place);
}

// A moving track in a block: 6 bits (which components never move here, whether signs follow, where the fourth number goes), a
// sign a key for the fourth number, then for each component 16 bits (a lowest value and a range of 8 bits each, or the value
// itself) and 'bits' bits a key.
struct Heads {
  alignas(16) uint32_t head[3][4];   // the 16 bits
  alignas(16) uint32_t keyed[3][4];  // ~0: keys follow
  alignas(16) uint32_t place[4];
};
struct Values {
  alignas(16) uint32_t value[3][4];  // the key's number, or the 16 bits
  alignas(16) uint32_t sign[4];
};
struct Block {
  const uint8_t* data = nullptr;
  uint32_t bit = 0, keys = 0;
};

[[gnu::always_inline]] inline uint32_t Bits(const uint8_t* data, uint32_t bit) {
  uint32_t word;
  std::memcpy(&word, data + (bit >> 3), 4);
  return word >> (bit & 7);
}

[[gnu::always_inline]] inline void SkipTrack(Block& block, uint32_t bits) {
  const uint32_t top = Bits(block.data, block.bit);
  const uint32_t moving = 3 - (top & 1) - ((top >> 1) & 1) - ((top >> 2) & 1);
  block.bit += 6 + ((top & 8) ? block.keys : 0) + 48 + moving * block.keys * bits;
}

template <uint32_t kKeys>
[[gnu::always_inline]] inline void ReadTrack(Block& block, uint32_t bits, const uint32_t (&key)[kKeys], Heads& heads,
                                             Values* const (&values)[kKeys], uint32_t lane) {
  const uint8_t* const data = block.data;
  const uint32_t top = Bits(data, block.bit);
  const uint32_t signed_too = 0u - ((top >> 3) & 1);
  const uint32_t signs = (top >> 6) & ((1u << block.keys) - 1) & signed_too;
  uint32_t at = block.bit + 6 + (block.keys & signed_too);
  heads.place[lane] = (top >> 4) & 3;
  for (uint32_t k = 0; k < kKeys; ++k)
    values[k]->sign[lane] = signs << (31 - key[k]) & 0x80000000u;
  const uint32_t run = block.keys * bits, number = (1u << bits) - 1;
#pragma GCC unroll 3
  for (uint32_t c = 0; c < 3; ++c) {
    const uint32_t keyed = ((top >> c) & 1) - 1;
    const uint32_t head = Bits(data, at) & 0xFFFF;
    heads.head[c][lane] = head;
    heads.keyed[c][lane] = keyed;
#pragma GCC unroll 2
    for (uint32_t k = 0; k < kKeys; ++k) {
      // At most 23 bits from here; read with the byte before, so that nothing past the track's last byte is touched.
      const uint32_t from = at + ((16 + bits * key[k]) & keyed);
      uint32_t word;
      std::memcpy(&word, data + (from >> 3) - 1, 4);
      word = (word >> ((from & 7) + 8)) & number;
      values[k]->value[c][lane] = (word & keyed) | (head & ~keyed);
    }
    at += 16 + (run & keyed);
  }
  block.bit = at;
}

struct Ranges {
  float32x4_t low[3], step[3];
  uint32x4_t place;
};

struct Numbers {  // the game's constants
  float32x4_t low_scale, low_add, range_scale, whole_scale, one;
  explicit Numbers(uint8_t* base)
      : low_scale(vdupq_n_f32(LoadFloat(base, 0x82016080))),
        low_add(vdupq_n_f32(LoadFloat(base, 0x82016088))),
        range_scale(vdupq_n_f32(LoadFloat(base, 0x82016084))),
        whole_scale(vdupq_n_f32(LoadFloat(base, 0x82002B4C))),
        one(vdupq_n_f32(1.0f)) {}
};

[[gnu::always_inline]] inline Ranges RangesOf(const Heads& heads, const float* per_step, const Numbers& n) {
  Ranges r;
  const float32x4_t per = vld1q_f32(per_step);
#pragma GCC unroll 3
  for (uint32_t c = 0; c < 3; ++c) {
    const uint32x4_t head = vld1q_u32(heads.head[c]), keyed = vld1q_u32(heads.keyed[c]);
    const uint32x4_t low = vandq_u32(vandq_u32(head, vdupq_n_u32(255)), keyed);  // a whole value starts at -1 too
    r.low[c] = vfmaq_f32(n.low_add, vcvtq_f32_u32(low), n.low_scale);
    const float32x4_t step = vmulq_f32(vmulq_f32(vcvtq_f32_u32(vshrq_n_u32(head, 8)), n.range_scale), per);
    r.step[c] = vbslq_f32(keyed, step, n.whole_scale);
  }
  r.place = vld1q_u32(heads.place);
  return r;
}

[[gnu::always_inline]] inline Rotations4 KeyOf(const Ranges& r, const Values& v, const Numbers& n) {
  const auto number = [&](uint32_t c) { return vfmaq_f32(r.low[c], vcvtq_f32_u32(vld1q_u32(v.value[c])), r.step[c]); };
  const float32x4_t x = number(0), y = number(1), z = number(2);
  const float32x4_t sum = vfmaq_f32(vfmaq_f32(vmulq_f32(x, x), y, y), z, z);
  const float32x4_t w = Root(vmaxq_f32(vsubq_f32(n.one, sum), vdupq_n_f32(0.0f)));
  return Arrange(x, y, z, vreinterpretq_f32_u32(veorq_u32(vreinterpretq_u32_f32(w), vld1q_u32(v.sign))), r.place);
}

// The blend's constants: all but the dot product is the same for a whole pose.
struct Blend {
  float32x4_t bend, slope, u, twice_less3, one;
  uint32x4_t late;  // the time is in the second half
  Blend(uint8_t* base, float time) {
    const float32x4_t t = vdupq_n_f32(time);
    one = vdupq_n_f32(1.0f);
    bend = vdupq_n_f32(LoadFloat(base, 0x82016000));
    slope = vdupq_n_f32(LoadFloat(base, 0x82016004));
    late = vcgeq_f32(t, vdupq_n_f32(LoadFloat(base, 0x82016008)));
    u = vbslq_f32(late, vsubq_f32(one, t), t);
    twice_less3 = vsubq_f32(vaddq_f32(u, u), vdupq_n_f32(LoadFloat(base, 0x8201600C)));
  }
};

[[gnu::always_inline]] inline Rotations4 Blended(const Rotations4& a, const Rotations4& b, const Blend& k) {
  const float32x4_t dot = Dot(a, b);
  const uint32x4_t turn = vbicq_u32(vdupq_n_u32(0x80000000u), vcgeq_f32(dot, vdupq_n_f32(0.0f)));
  float32x4_t h = vsubq_f32(k.one, vmulq_f32(k.slope, dot));
  h = vmulq_f32(k.bend, vmulq_f32(h, h));
  const float32x4_t m = vaddq_f32(vfmaq_f32(k.one, vmulq_f32(h, k.u), k.twice_less3), h);
  const float32x4_t s = vmulq_f32(k.u, m);
  const float32x4_t weight = vbslq_f32(k.late, vsubq_f32(k.one, s), s);
  Rotations4 r;
#pragma GCC unroll 4
  for (uint32_t i = 0; i < 4; ++i) {
    const float32x4_t to = vreinterpretq_f32_u32(veorq_u32(vreinterpretq_u32_f32(b.e[i]), turn));
    r.e[i] = vfmaq_f32(a.e[i], vsubq_f32(to, a.e[i]), weight);
  }
  const float32x4_t length2 = Dot(r, r);
  float32x4_t rest;
  const float32x4_t scale = Refine(length2, Estimate(length2), &rest);
#pragma GCC unroll 4
  for (uint32_t i = 0; i < 4; ++i)
    r.e[i] = vmulq_f32(r.e[i], scale);
  return r;
}

constexpr uint32_t kMostTracks = 512;

// r3 time (float at +4, key at +8), r4 the pose, r5 (0: nothing to do), r6 the clip, r7 its tracks (8 bytes each: the bone or ~0;
// a byte: 0x30 still, 0x10 moving with 1 + its low four bits a key, others are not rotations).
struct Job {
  uint32_t time, pose, clip, still, still_count, moving;
  uint32_t still_bones[kMostTracks];
  uint32_t moving_bones[kMostTracks];
  uint8_t moving_bits[kMostTracks];
};

bool Prepare(PPCContext& ctx, uint8_t* base, Job& job) {
  job.time = ctx.r3.u32;
  job.pose = ctx.r4.u32;
  job.clip = ctx.r6.u32;
  const uint32_t tracks = ctx.r7.u32, count = Load16(base, job.clip + 4) & 0xFFF;
  if (count > kMostTracks)
    return false;
  const uint8_t* track = At<const uint8_t>(base, tracks);
  uint32_t still = 0, moving = 0;
  for (uint32_t i = 0; i < count; ++i, track += 8) {
    uint32_t bone;
    std::memcpy(&bone, track, 4);
    bone = __builtin_bswap32(bone);
    const uint32_t kind = track[4];
    job.still_bones[still] = bone;
    still += (kind & 0x30) == 0x30;
    job.moving_bones[moving] = bone;
    job.moving_bits[moving] = uint8_t((kind & 15) + 1);
    moving += (kind & 0x30) == 0x10;
  }
  job.still = still;
  job.moving = moving;
  job.still_count = Load16(base, job.clip + 24);
  return still <= job.still_count;  // else the recompiled code writes what its stack holds
}

void Rotations(uint8_t* base, const Job& job) {
  Pose pose(base, job.pose);
  const uint32_t clip = job.clip, kind = Load16(base, clip + 4) & 0xC000;
  if (job.still) {
    const uint8_t* packed = At<const uint8_t>(base, clip + Part(base, clip, 0));
    const float32x4_t scale = vdupq_n_f32(LoadFloat(base, 0x82015FF0)), low = vdupq_n_f32(LoadFloat(base, 0x82015FF4));
    for (uint32_t i = 0; i < job.still; i += 4, packed += 24) {
      const uint32_t n = std::min(job.still - i, 4u);
      uint16_t few[12] = {};
      const uint16_t* from = reinterpret_cast<const uint16_t*>(packed);
      if (n < 4) {
        std::memcpy(few, packed, 6 * n);
        from = few;
      }
      pose.Store(StillTracks(from, scale, low), &job.still_bones[i], n);
    }
  }
  const uint32_t moving_in_clip = kind == 0x4000 ? 0 : Load16(base, clip + 28);
  if (moving_in_clip && job.moving) {
    // The block of the key and, where the next key is in the next one, that one too (8 keys a block, the last has the rest).
    const uint32_t keys = Load16(base, clip + 6), key = std::min<uint32_t>(Load16(base, job.time + 8), keys);
    const uint32_t data = Part(base, clip, 4) ? clip + Part(base, clip, 4) : 0, starts = data + 4 * (key >> 3);
    const uint32_t last = keys >> 3, in_last = (keys & 7) + 1, first = key & 7;
    const uint32_t start = Load32(base, starts);
    Block block{At<const uint8_t>(base, data + start), 0, (key >> 3) == last ? in_last : 8}, next;
    uint32_t second = first + 1;
    if (second == block.keys) {
      if ((key >> 3) == last) {
        second = first;
      } else {
        next = {At<const uint8_t>(base, data + Load32(base, starts + 4)), 0, (key >> 3) + 1 == last ? in_last : 8};
        second = 0;
      }
    }
    const Numbers numbers(base);
    const Blend blend(base, LoadFloat(base, job.time + 4));
    Heads heads{}, next_heads{};
    Values a{}, b{};
    alignas(16) float per_step[4] = {};
    uint32_t bones[4], lanes = 0;
    const auto flush = [&] {
      const Ranges ranges = RangesOf(heads, per_step, numbers);
      const Rotations4 from = KeyOf(ranges, a, numbers);
      const Rotations4 to = KeyOf(next.data ? RangesOf(next_heads, per_step, numbers) : ranges, b, numbers);
      pose.Store(Blended(from, to, blend), bones, lanes);
      lanes = 0;
    };
    for (uint32_t i = 0; i < job.moving; ++i) {
      const uint32_t bone = job.moving_bones[i], bits = job.moving_bits[i];
      if (bone == ~0u) {
        SkipTrack(block, bits);
        if (next.data)
          SkipTrack(next, bits);
        continue;
      }
      __builtin_prefetch(pose.At(bone), 1);
      if (next.data) {
        ReadTrack<1>(block, bits, {first}, heads, {&a}, lanes);
        ReadTrack<1>(next, bits, {second}, next_heads, {&b}, lanes);
      } else {
        ReadTrack<2>(block, bits, {first, second}, heads, {&a, &b}, lanes);
      }
      per_step[lanes] = LoadFloat(base, 0x82016090 + 4 * bits);
      bones[lanes] = bone;
      if (++lanes == 4)
        flush();
    }
    if (lanes)
      flush();
  }
  pose.MarkStores();
}

void RotationsNative(PPCContext& ctx, uint8_t* base) {
  Job job;
  if (Prepare(ctx, base, job))
    Rotations(base, job);
}

// ---------------------------------------------------------------------------------------------------------------------------------
// Rays through the physics broad phase (83B54608, 1.53 ms a frame, 0.91 of it on the frame job): Havok's hkp3AxisSweep::castRay.
// Every body (1,210 in the open world) has a box; on each axis all boxes' ends lie in one sorted list. The game's code sets a
// byte for every body whose box holds the ray's start by walking half of each list, looks through all bytes, then follows the ray
// from end to end in all three lists at once (1,000 ends a ray, some 100 instructions each) to find the 5 bodies it enters: a
// body is entered when the last of its three intervals begins. But each body also has the places of its six ends in the lists: one
// pass over the bodies, two vectors each, leaves those whose places overlap the ray's on every axis; for these few the times of
// the ends say whether and when the ray enters. Sorted as the walk would meet them (time, then the higher axis, then the
// list's order), the callbacks come in the same order with the same limit, and the walk's stop is kept: a callback may shorten the
// ray, but ends of the same place are still taken. Allocations are made and freed as before: the heaps stay the same.
// The same for a box that moves (83B55198, hkp3AxisSweep::castAabb, 0.47 ms, 0.41 on the frame job): its front side meets the ends
// where bodies begin, its back side those where they end.
struct Ends {
  const uint32_t* list;  // big-endian pairs: place (even: a box begins, odd: ends), body
  uint32_t size;         // with one end of body 0 at each side
  uint32_t low, high;    // the first ends after the start's low and high side (a ray: the same)
  uint32_t reach;        // the last end the leading side meets up to time 1, in its direction
  int32_t way;           // 1, -1, 0: no movement on this axis
  float inverse, origin, trail;  // an end's time: place * inverse - origin for the leading side, - trail for the other

  [[gnu::always_inline]] uint32_t Place(uint32_t i) const { return __builtin_bswap32(list[2 * i]); }
  [[gnu::always_inline]] float Time(uint32_t i) const { return float(int32_t(Place(i))) * inverse - origin; }
  [[gnu::always_inline]] float TrailTime(uint32_t i) const { return float(int32_t(Place(i))) * inverse - trail; }

  // How many of the bodies' ends (1 .. size - 2) are at 'place' or before, plus 1.
  uint32_t After(uint32_t place) const {
    uint32_t at = 1, n = size - 2;
    while (n) {
      const uint32_t half = n / 2;
      const bool past = Place(at + half) <= place;
      at = past ? at + half + 1 : at;
      n = past ? n - half - 1 : half;
    }
    return at;
  }
  // The ends up to time 1.
  void Reach() {
    if (!way)
      return;
    uint32_t taken = 0, n = way > 0 ? size - 1 - high : low - 1;
    while (n) {
      const uint32_t half = n / 2, i = taken + half;
      const bool in = Time(way > 0 ? high + i : low - 1 - i) <= 1.0f;
      taken = in ? i + 1 : taken;
      n = in ? n - half - 1 : half;
    }
    reach = way > 0 ? high + taken - 1 : low - taken;
  }
};

struct Ray {
  Ends axis[3];  // x y z
  uint32_t nodes, count;
  uint32_t inside = 0, entered = 0;
};

struct Entry {
  float time;
  uint32_t axis, order, place, handle;
};

constexpr uint32_t kMostBodies = 4096, kMostInside = 256, kMostEntered = 256;
struct RayBodies {
  uint32_t inside[kMostInside];  // handles, in the bodies' order
  Entry entered[kMostEntered];   // in the walk's order
};

// Where a body's two ends of an axis are in its 28 bytes (bytes 24..27: the handle, bit 0 set: not a body).
constexpr uint32_t kFirstEnd[3] = {16, 0, 4}, kLastEnd[3] = {20, 8, 12};

// The game's vrefp (renut_pch.h, rex_vrefp_fast_).
[[gnu::always_inline]] inline float32x4_t Reciprocal(float32x4_t v) {
  float32x4_t e = vrecpeq_f32(v);
  e = vmulxq_f32(e, vrecpsq_f32(v, e));
  return vmulxq_f32(e, vrecpsq_f32(v, e));
}

[[gnu::always_inline]] inline float32x4_t LoadVector(uint8_t* base, uint32_t at) {
  return vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(At<const uint8_t>(base, at & ~15u))));
}

// The game's vrefp and one step.
[[gnu::always_inline]] inline float32x4_t Inverse(float32x4_t v) {
  const float32x4_t guess = Reciprocal(v);
  const float32x4_t rest = vnegq_f32(vfmaq_f32(vnegq_f32(vdupq_n_f32(1.0f)), guess, v));
  return vfmaq_f32(guess, rest, guess);
}

struct Lanes {
  float f[4];
  explicit Lanes(float32x4_t v) { vst1q_f32(f, v); }
};
struct Places {
  uint32_t u[4];
  Places(uint8_t* base, float32x4_t scaled) {
    const float32x4_t v = vmaxq_f32(vminq_f32(scaled, LoadVector(base, 0x8416B0D0)), vdupq_n_f32(0.0f));
    vst1q_u32(u, vcvtq_u32_f32(v));
  }
};

// The three axes. 'from' and 'to': scaled points whose size decides whether a movement counts; 'lead' and 'trail': the scaled sides
// of what moves, in front and behind; 'low' and 'high': its places on the lists at the start. False: for the recompiled code.
bool PrepareAxes(uint8_t* base, uint32_t world, Ray& ray, float32x4_t move, float32x4_t from, float32x4_t to, float32x4_t lead,
                 float32x4_t trail, const Places& low, const Places& high) {
  ray.nodes = Load32(base, world + 160);
  ray.count = Load32(base, world + 164);
  if (ray.count < 2 || ray.count > kMostBodies)
    return false;
  const float32x4_t small = vdupq_n_f32(0x1p-23f), bias = vdupq_n_f32(LoadFloat(base, world + 220)), size = vabsq_f32(move);
  const uint32x4_t still = vorrq_u32(vcgtq_f32(vmulq_f32(small, from), size), vcgtq_f32(vmulq_f32(small, to), size));
  const float32x4_t inverse = Inverse(move);
  const Lanes moves(move), inverses(inverse), origins(vmulq_f32(vsubq_f32(lead, bias), inverse)),
      trails(vmulq_f32(vsubq_f32(trail, bias), inverse));
  uint32_t stills[4];
  vst1q_u32(stills, still);
  for (uint32_t k = 0; k < 3; ++k) {
    Ends& e = ray.axis[k];
    e.list = At<const uint32_t>(base, Load32(base, world + 172 + 12 * k));
    e.size = Load32(base, world + 176 + 12 * k);
    if (e.size < 4 || e.size > 2 * kMostBodies)
      return false;
    e.low = e.After(low.u[k]);
    e.high = high.u[k] == low.u[k] ? e.low : e.After(high.u[k]);
    e.way = stills[k] ? 0 : moves.f[k] < 0.0f ? -1 : 1;
    e.inverse = inverses.f[k];
    e.origin = origins.f[k];
    e.trail = trails.f[k];
    if (e.way && !(__builtin_isfinite(e.inverse) && __builtin_isfinite(e.origin) && __builtin_isfinite(e.trail)))
      return false;
    e.Reach();
  }
  return true;
}

// r3 the broad phase, r4 the rays (start; ends at +20, count +16, stride +24, +28 a cache).
bool PrepareRay(PPCContext& ctx, uint8_t* base, Ray& ray) {
  const uint32_t world = ctx.r3.u32, rays = ctx.r4.u32;
  if (Load32(base, rays + 16) != 1 || Load32(base, rays + 28) != 0)
    return false;
  const float32x4_t start = LoadVector(base, rays), end = LoadVector(base, Load32(base, rays + 20));
  const float32x4_t offset = LoadVector(base, world + 64), scale = LoadVector(base, world + 96);
  const float32x4_t a = vmulq_f32(vaddq_f32(start, offset), scale), b = vmulq_f32(vaddq_f32(end, offset), scale);
  const Places place(base, a);
  return PrepareAxes(base, world, ray, vmulq_f32(scale, vsubq_f32(end, start)), a, b, a, a, place, place);
}

// r3 the broad phase, r4 a box that moves (middle at the start, at the end +16, half its size +32, +48 a cache).
bool PrepareBox(PPCContext& ctx, uint8_t* base, Ray& ray) {
  const uint32_t world = ctx.r3.u32, box = ctx.r4.u32;
  if (Load32(base, box + 48) != 0)
    return false;
  const float32x4_t start = LoadVector(base, box), end = LoadVector(base, box + 16), half = LoadVector(base, box + 32);
  const float32x4_t offset = LoadVector(base, world + 64), scale = LoadVector(base, world + 96);
  const float32x4_t low = vmulq_f32(vaddq_f32(vsubq_f32(start, half), offset), scale);
  const float32x4_t high = vmulq_f32(vaddq_f32(vaddq_f32(start, half), offset), scale);
  const float32x4_t move = vmulq_f32(scale, vsubq_f32(end, start)), to = vmulq_f32(vaddq_f32(end, offset), scale);
  const uint32x4_t up = vcgtq_f32(move, vdupq_n_f32(0.0f));
  const float32x4_t lead = vbslq_f32(up, high, low), trail = vbslq_f32(up, low, high);
  return PrepareAxes(base, world, ray, move, trail, to, lead, trail, Places(base, low), Places(base, high));
}

// 'a' comes after 'b' on the walk: later, or at the same time on a lower axis.
[[gnu::always_inline]] inline bool After(float time_a, uint32_t axis_a, float time_b, uint32_t axis_b) {
  return time_a > time_b || (time_a == time_b && axis_a < axis_b);
}

// Sorted into the bodies found: time, the higher axis, the list's order. False: too many.
bool Enter(Ray& ray, RayBodies& bodies, uint32_t handle, float time, uint32_t axis, uint32_t end) {
  if (ray.entered == kMostEntered)
    return false;
  const Ends& e = ray.axis[axis];
  const Entry entry{time, axis, e.way > 0 ? end : ~end, e.Place(end), handle};
  uint32_t i = ray.entered++;
  for (; i; --i) {
    const Entry& before = bodies.entered[i - 1];
    if (before.axis == axis ? before.time < time || (before.time == time && before.order < entry.order)
                            : After(time, axis, before.time, before.axis))
      break;
    bodies.entered[i] = before;
  }
  bodies.entered[i] = entry;
  return true;
}

// One body whose places overlap the ray's. False: too many.
[[gnu::always_inline]] inline bool TakeBody(uint8_t* base, Ray& ray, RayBodies& bodies, uint32_t body) {
  const uint32_t node = ray.nodes + 28 * body, handle = Load32(base, node + 24);
  if (handle & 1)
    return true;
  uint32_t first[3], last[3], outside = 0;
  for (uint32_t k = 0; k < 3; ++k) {
    first[k] = Load32(base, node + kFirstEnd[k]);
    last[k] = Load32(base, node + kLastEnd[k]);
    outside |= uint32_t(!(first[k] < ray.axis[k].high && last[k] >= ray.axis[k].low)) << k;
  }
  if (!outside) {
    if (ray.inside == kMostInside)
      return false;
    bodies.inside[ray.inside++] = handle;
    return true;
  }
  float time = 0;
  uint32_t axis = 3;
  for (uint32_t k = 0; k < 3; ++k) {
    if (!(outside >> k & 1))
      continue;
    const float t = ray.axis[k].Time(ray.axis[k].way > 0 ? first[k] : last[k]);
    if (axis == 3 || After(t, k, time, axis)) {
      time = t;
      axis = k;
    }
  }
  if (!(time <= 1.0f))
    return true;
  for (uint32_t k = 0; k < 3; ++k) {
    const Ends& e = ray.axis[k];
    if (k != axis && e.way && !After(e.Time(e.way > 0 ? last[k] : first[k]), k, time, axis))
      return true;
  }
  return Enter(ray, bodies, handle, time, axis, ray.axis[axis].way > 0 ? first[axis] : last[axis]);
}

// A moving box: its front meets where a body begins (the body is in on that axis), its back where the body ends (out again). A body
// is entered when it comes in on the last axis. The walk takes what is earlier first; at one time the back, then the higher axis.
[[gnu::always_inline]] inline bool TakeBodyOfBox(uint8_t* base, Ray& ray, RayBodies& bodies, uint32_t body) {
  const uint32_t node = ray.nodes + 28 * body, handle = Load32(base, node + 24);
  if (handle & 1)
    return true;
  struct Event {
    float time;
    uint32_t axis, front, end;
  } events[6];
  uint32_t in = 0, count = 0;
  const auto add = [&](float time, uint32_t axis, uint32_t front, uint32_t end) {
    uint32_t i = count++;
    for (; i; --i) {
      const Event& before = events[i - 1];
      if (before.time < time || (before.time == time && (before.front < front || (before.front == front && before.axis >= axis))))
        break;
      events[i] = before;
    }
    events[i] = {time, axis, front, end};
  };
  for (uint32_t k = 0; k < 3; ++k) {
    const Ends& e = ray.axis[k];
    const uint32_t first = Load32(base, node + kFirstEnd[k]), last = Load32(base, node + kLastEnd[k]);
    const bool over = first < e.high && last >= e.low;
    in |= uint32_t(over) << k;
    if (!e.way)
      continue;
    const uint32_t begins = e.way > 0 ? first : last, ends = e.way > 0 ? last : first;
    if (!over)
      add(e.Time(begins), k, 1, begins);
    add(e.TrailTime(ends), k, 0, ends);
  }
  if (in == 7) {
    if (ray.inside == kMostInside)
      return false;
    bodies.inside[ray.inside++] = handle;
  }
  for (uint32_t i = 0; i < count && events[i].time <= 1.0f; ++i) {
    in ^= 1u << events[i].axis;
    if (in == 7 && events[i].front && !Enter(ray, bodies, handle, events[i].time, events[i].axis, events[i].end))
      return false;
  }
  return true;
}

template <bool kBox>
bool FindBodies(uint8_t* base, Ray& ray, RayBodies& bodies) {
  uint32_t most[3], least[3];  // a body's first end is at 'most' or before, its last end at 'least' or after
  for (uint32_t k = 0; k < 3; ++k) {
    const Ends& e = ray.axis[k];
    most[k] = e.way > 0 ? e.reach : e.high - 1;
    least[k] = e.way < 0 ? e.reach : e.low;
  }
  // The body's words 0..3: first y z, last y z; words 3..6: last z, first x, last x, the handle.
  const uint32x4_t flip0 = {0, 0, ~0u, ~0u}, limit0 = {most[1], most[2], ~least[1], ~least[2]};
  const uint32x4_t flip1 = {0, 0, ~0u, 0}, limit1 = {~0u, most[0], ~least[0], ~0u};
  const uint8_t* node = At<const uint8_t>(base, ray.nodes);
  const auto take = [&](uint32_t body) {
    return kBox ? TakeBodyOfBox(base, ray, bodies, body) : TakeBody(base, ray, bodies, body);
  };
  const auto overlaps = [&](uint32_t body) {
    const uint32x4_t w0 = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(node + 28 * body)));
    const uint32x4_t w1 = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(node + 28 * body + 12)));
    return vandq_u32(vcleq_u32(veorq_u32(w0, flip0), limit0), vcleq_u32(veorq_u32(w1, flip1), limit1));
  };
  uint32_t body = 1;
  for (; body + 4 <= ray.count; body += 4) {
    const uint32x4_t all = vpminq_u32(vpminq_u32(overlaps(body), overlaps(body + 1)), vpminq_u32(overlaps(body + 2), overlaps(body + 3)));
    const uint64_t found = vget_lane_u64(vreinterpret_u64_u16(vmovn_u32(all)), 0);
    if (!found) [[likely]]
      continue;
    for (uint32_t i = 0; i < 4; ++i)
      if ((found >> (16 * i) & 1) && !take(body + i))
        return false;
  }
  for (; body < ray.count; ++body)
    if (vminvq_u32(overlaps(body)) && !take(body))
      return false;
  return true;
}

// The game's virtual calls: function 'slot' of the object at r3.
void CallVirtual(PPCContext& ctx, uint8_t* base, uint32_t slot) {
  const uint32_t target = Load32(base, Load32(base, ctx.r3.u32) + 4 * slot);
  static std::atomic<uint64_t> known[8];  // address, and the function from this one: the game has a handful of these
  auto& entry = known[(target >> 2 ^ target >> 6) & 7];
  const uint64_t word = entry.load(std::memory_order_relaxed);
  const uintptr_t here = reinterpret_cast<uintptr_t>(&Load32);
  PPCFunc* function;
  if (uint32_t(word) == target && word) {
    function = reinterpret_cast<PPCFunc*>(here + int64_t(int32_t(word >> 32)));
  } else {
    function = rex::runtime::ResolveIndirectFunction(target);
    const int64_t away = int64_t(reinterpret_cast<uintptr_t>(function) - here);
    if (away == int32_t(away))
      entry.store(uint64_t(uint32_t(away)) << 32 | target, std::memory_order_relaxed);
  }
  rex::ppc::CallGuest(function, ctx, base);
}

// The body's shape is asked: the new limit is the answer where that is not later.
[[gnu::always_inline]] inline double AskBody(PPCContext& ctx, uint8_t* base, uint32_t collector, uint32_t handle, double limit) {
  ctx.r3.u64 = collector;
  ctx.r4.u64 = handle;
  ctx.r5.u64 = 0;  // which ray
  CallVirtual(ctx, base, 1);
  return float(limit) - float(ctx.f1.f64) >= 0.0f ? ctx.f1.f64 : limit;
}

struct Told {  // for the check: the callbacks in order, the limit after each
  uint32_t count = 0;
  uint32_t handles[512];
  double limits[512];
  void Add(uint32_t handle, double limit) {
    if (count < 512) {
      handles[count] = handle;
      limits[count] = limit;
    }
    ++count;
  }
};

// The callbacks in the walk's order. 'limit' as the bodies inside at the start left it.
void AskEntered(PPCContext& ctx, uint8_t* base, uint32_t collector, const Ray& ray, const RayBodies& bodies, double limit, Told* told) {
  const Entry* before = nullptr;
  for (uint32_t i = 0; i < ray.entered; ++i) {
    const Entry& entry = bodies.entered[i];
    // Not reached; ends in one place are taken together, whatever the callbacks said meanwhile.
    if (entry.time > limit && !(before && before->axis == entry.axis && before->place == entry.place))
      break;
    limit = AskBody(ctx, base, collector, entry.handle, limit);
    if (told)
      told->Add(entry.handle, limit);
    before = &entry;
  }
}

constexpr uint32_t kHeap = 0x84167F94;

// The original's block of a byte a body, unused here; its size, as the heap rounded it, stays at 'at' in the frame.
uint32_t TakeBytes(PPCContext& ctx, uint8_t* base, uint32_t bodies, uint32_t at) {
  Store32(base, at, bodies + 16);
  ctx.r3.u64 = kHeap;
  ctx.r4.u64 = at;
  CallVirtual(ctx, base, 3);
  return ctx.r3.u32;
}
void GiveBytes(PPCContext& ctx, uint8_t* base, uint32_t bytes, uint32_t size) {
  if (!size || (size & 0x80000000u))
    return;
  ctx.r3.u64 = kHeap;
  ctx.r4.u64 = bytes;
  ctx.r5.u64 = size & 0x3FFFFFFF;
  CallVirtual(ctx, base, 4);
}

void CastRay(PPCContext& ctx, uint8_t* base, const Ray& ray, const RayBodies& bodies, Told* told) {
  constexpr uint32_t kRouterSlot = 0x842C2F00;
  const uint32_t collector = ctx.r5.u32, frame = ctx.r1.u32 - 512;
  const uint64_t caller = ctx.r1.u64;
  ctx.r1.u64 = frame;
  Store32(base, frame, uint32_t(caller));
  const uint32_t bytes = TakeBytes(ctx, base, ray.count, frame + 116), bytes_size = Load32(base, frame + 116);
  // A number a ray (one here) from the thread's stack of blocks.
  ctx.r3.u64 = Load32(base, kRouterSlot);
  __imp__KeTlsGetValue(ctx, base);
  const uint32_t router = ctx.r3.u32, size = 128;
  uint32_t limits = Load32(base, router + 12);
  if (int32_t(size) <= int32_t(Load32(base, router + 8)) && limits + size <= Load32(base, router + 16)) {
    Store32(base, router + 12, limits + size);
  } else {
    ctx.r3.u64 = router;
    ctx.r4.u64 = size;
    __imp__sub_83AFB970(ctx, base);
    limits = ctx.r3.u32;
  }
  double limit = 1.0;
  for (uint32_t i = 0; i < ray.inside; ++i) {
    limit = float(AskBody(ctx, base, collector, bodies.inside[i], limit));
    if (told)
      told->Add(bodies.inside[i], limit);
  }
  StoreFloat(base, limits, float(limit));
  AskEntered(ctx, base, collector, ray, bodies, limit, told);
  ctx.r3.u64 = Load32(base, kRouterSlot);
  __imp__KeTlsGetValue(ctx, base);
  if (int32_t(size) <= int32_t(Load32(base, router + 8)) && limits + size == Load32(base, router + 12) &&
      Load32(base, router + 20) != limits) {
    Store32(base, router + 12, limits);
  } else {
    ctx.r4.u64 = limits;
    ctx.r5.u64 = size;
    __imp__sub_83AFBCE0(ctx, base);
  }
  GiveBytes(ctx, base, bytes, bytes_size);
  ctx.r1.u64 = caller;
}

void CastBox(PPCContext& ctx, uint8_t* base, const Ray& ray, const RayBodies& bodies, Told* told) {
  const uint32_t collector = ctx.r5.u32, frame = ctx.r1.u32 - 512;
  const uint64_t caller = ctx.r1.u64;
  ctx.r1.u64 = frame;
  Store32(base, frame, uint32_t(caller));
  const uint32_t bytes = TakeBytes(ctx, base, ray.count, frame + 152), bytes_size = Load32(base, frame + 152);
  double limit = 1.0;
  for (uint32_t i = 0; i < ray.inside; ++i) {
    limit = AskBody(ctx, base, collector, bodies.inside[i], limit);
    if (told)
      told->Add(bodies.inside[i], limit);
  }
  AskEntered(ctx, base, collector, ray, bodies, limit, told);
  GiveBytes(ctx, base, bytes, bytes_size);
  ctx.r1.u64 = caller;
}

// The check: the game's own walk over the same lists with the answers the callbacks gave.
bool SameAsWalk(uint8_t* base, const Ray& ray, const Told& told, bool box) {
  std::vector<uint8_t> in(ray.count, 0);
  const auto handle = [&](uint32_t body) { return Load32(base, ray.nodes + 28 * body + 24); };
  const auto body_at = [&](uint32_t k, uint32_t i) { return __builtin_bswap32(ray.axis[k].list[2 * i + 1]); };
  uint32_t next = 0;
  double limit = 1.0;
  const auto tell = [&](uint32_t body) {
    if (handle(body) & 1)
      return true;
    if (next >= told.count || told.handles[next] != handle(body))
      return false;
    limit = told.limits[next++];
    return true;
  };
  for (uint32_t k = 0; k < 3; ++k) {
    for (uint32_t i = 1; i < ray.axis[k].low; ++i)
      in[body_at(k, i)] ^= uint8_t(1u << k);
    for (uint32_t i = ray.axis[k].low; i < ray.axis[k].high; ++i)
      if (!(ray.axis[k].Place(i) & 1))
        in[body_at(k, i)] ^= uint8_t(1u << k);
  }
  for (uint32_t body = 1; body < ray.count; ++body)
    if (in[body] == 7 && !tell(body))
      return false;
  uint32_t at[2][3];  // the front's ends, the back's
  float time[2][3];
  for (uint32_t k = 0; k < 3; ++k) {
    const Ends& e = ray.axis[k];
    at[0][k] = e.way < 0 ? e.low - 1 : e.high;
    at[1][k] = e.way < 0 ? e.high - 1 : e.low;
    time[0][k] = e.way ? e.Time(at[0][k]) : 2.0f;
    time[1][k] = e.way && box ? e.TrailTime(at[1][k]) : 2.0f;
  }
  const auto soonest = [&](const float* t) {
    const uint32_t k = t[0] >= t[1] ? 1 : 0;
    return t[k] >= t[2] ? 2 : k;
  };
  for (;;) {
    const uint32_t front = soonest(time[0]), back = soonest(time[1]);
    const uint32_t side = box && time[0][front] >= time[1][back] ? 1 : 0, k = side ? back : front;
    if (time[side][k] > limit)
      break;
    const Ends& e = ray.axis[k];
    for (;;) {
      const uint32_t i = at[side][k], body = body_at(k, i), place = e.Place(i);
      if (!body) {
        time[side][k] = 2.0f;
        break;
      }
      // A box: the front takes the ends where bodies begin in its direction, the back the others; a ray: all.
      if (!box || (((place & 1) != 0) == (e.way > 0)) == (side == 1)) {
        in[body] ^= uint8_t(1u << k);
        if (side == 0 && in[body] == 7 && !tell(body))
          return false;
      }
      at[side][k] += uint32_t(e.way);
      time[side][k] = side ? e.TrailTime(at[side][k]) : e.Time(at[side][k]);
      if (e.Place(at[side][k]) != place)
        break;
    }
  }
  return next == told.count;
}

}  // namespace

bool PoseRotations(PPCContext& ctx, uint8_t* base) {
  static const Mode mode = ModeOf(0x82525E78);
  if (mode == Mode::kOriginal)
    return false;
  if (!ctx.r6.u32 || !ctx.r5.u32)
    return true;
  Job job;
  if (!Prepare(ctx, base, job))
    return false;
  if (mode == Mode::kVerify) {
    uint32_t most = 0;
    for (uint32_t i = 0; i < job.still; ++i)
      most = std::max(most, job.still_bones[i] + 1);
    for (uint32_t i = 0; i < job.moving; ++i)
      most = std::max(most, job.moving_bones[i] + 1);
    Compare(0x82525E78, ctx, base, {{job.pose, Load8(base, job.pose + 1) + 32 * most}}, kNone, RotationsNative,
            __imp__sub_82525E78);
    return true;
  }
  Rotations(base, job);
  return true;
}

bool RayThroughBodies(PPCContext& ctx, uint8_t* base) {
  static const Mode mode = ModeOf(0x83B54608);
  Ray ray;
  RayBodies bodies;
  if (mode == Mode::kOriginal || !PrepareRay(ctx, base, ray) || !FindBodies<false>(base, ray, bodies))
    return false;
  if (mode == Mode::kVerify) {
    const auto told = std::make_unique<Told>();
    CastRay(ctx, base, ray, bodies, told.get());
    if (told->count <= 512)
      Checked(0x83B54608, SameAsWalk(base, ray, *told, false), "bodies on the ray");
    return true;
  }
  CastRay(ctx, base, ray, bodies, nullptr);
  return true;
}

bool BoxThroughBodies(PPCContext& ctx, uint8_t* base) {
  static const Mode mode = ModeOf(0x83B55198);
  Ray ray;
  RayBodies bodies;
  if (mode == Mode::kOriginal || !PrepareBox(ctx, base, ray) || !FindBodies<true>(base, ray, bodies))
    return false;
  if (mode == Mode::kVerify) {
    const auto told = std::make_unique<Told>();
    CastBox(ctx, base, ray, bodies, told.get());
    if (told->count <= 512)
      Checked(0x83B55198, SameAsWalk(base, ray, *told, true), "bodies the box meets");
    return true;
  }
  CastBox(ctx, base, ray, bodies, nullptr);
  return true;
}

}  // namespace fc4::sim
