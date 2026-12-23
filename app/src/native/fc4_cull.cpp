// fc4-nx (2026-12-22): the game's visibility and pose jobs (0x83880000-0x838C0000) rewritten for the Switch.
//
// 1. The software occlusion rasteriser: sub_838A1BF0, sub_838A19F0 (a terrain sector without and with the near clip),
//    sub_838A1618, sub_838A1DC8 (an occluder's index list without and with it). 6.1 ms a frame with their job
//    sub_838A1E40. They draw into 128x64 depths, big-endian floats in tiles of 4x4 pixels, and keep the nearest.
//    Removed: a sector has 81 vertices and 384 indices, and each index was transformed again; here each vertex once, four
//    at a time. Every tile of a triangle's bounding box went through 48 edge values, 16 depths, 4 loads and 4 stores; here
//    a tile outside an edge costs one compare, a tile without a covered pixel no depth and no memory, and a triangle
//    without a covered pixel no division.
//    Exact: covered pixels, depths and their order are computed by the same operations in the same order. The tile compare
//    only drops tiles whose largest edge value is below zero by more than twice the rounding error of both forms.
//
// 2. The skinning job sub_838A02E8 (2.8 ms with the functions inlined in it): poses down each skeleton (sub_826FCB68),
//    then for each mesh the bones' matrices times the bind matrices (sub_838A0240, sub_82541BC0, sub_826F6768) and the
//    bounds (sub_826FCD10).
//    Removed: for every moved bone the game walked all bones below it to find its children; here a bone asks whether its
//    parent moved. The matrices went through the game's stack (byte swapped, 64 bytes a bone, written twice and read three
//    times); here they stay in registers, four rotations at a time.
//    Exact: the same float operations in the same order; the skeleton is walked from the parents down, and a bone's state
//    is read by nobody between its parent and itself.
//
// 3. The instance culler sub_838B8C50 (2.8 ms with the tests inlined in it): 64 byte entries against the view's planes, the
//    drawing distance, the hiding volumes (sub_8291B2B0, sub_8291B248) and the occlusion depths (sub_8291F6A0,
//    sub_8291AE10).
//    Removed: 6 or 7 planes one at a time for each entry, the volumes' planes read and swapped again for each entry (now
//    once a call, when the first entry needs them), eight corners through the stack with a division each (now two), and
//    pixels looked at before the tiles that answer already.
//    Exact: every test has no effect but its answer, and an entry passes when all agree, so their order is free; each value
//    compared is computed by the same operations in the same order. A NaN on the way to the depths: the game's own code.
#include "native/fc4_native.h"

#if defined(__aarch64__)
#include <arm_neon.h>

#include <algorithm>
#include <bit>
#include <cstring>

REX_EXTERN(__imp__sub_838A1BF0);
REX_EXTERN(__imp__sub_838A19F0);
REX_EXTERN(__imp__sub_838A1618);
REX_EXTERN(__imp__sub_838A1DC8);
REX_EXTERN(__imp__sub_838A02E8);
REX_EXTERN(__imp__sub_826F67D0);
REX_EXTERN(__imp__sub_838B8C50);
REX_EXTERN(__imp__sub_8291F6A0);
REX_EXTERN(__imp__sub_829284A8);

namespace {
using namespace fc4::native;
using F4 = float32x4_t;

#define FC4_INLINE [[gnu::always_inline]] inline

FC4_INLINE F4 LoadF4(const uint8_t* p) { return vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(p))); }
FC4_INLINE void StoreF4(uint8_t* p, F4 v) { vst1q_u8(p, vrev32q_u8(vreinterpretq_u8_f32(v))); }
FC4_INLINE F4 Splat(uint8_t* base, uint32_t at) { return vdupq_n_f32(LoadFloat(base, at)); }

// vrefp as the recompiled code has it (rex_vrefp_fast_ in the generated prefix header).
FC4_INLINE F4 Vrefp(F4 v) {
  F4 e = vrecpeq_f32(v);
#if defined(REX_VRSQRTEFP_SELECT)
  e = vmulq_f32(e, vrecpsq_f32(v, e));
#if !defined(REX_VMX_ESTIMATE_ONE_STEP)
  e = vmulq_f32(e, vrecpsq_f32(v, e));
#endif
#else
  e = vmulxq_f32(e, vrecpsq_f32(v, e));
#if !defined(REX_VMX_ESTIMATE_ONE_STEP)
  e = vmulxq_f32(e, vrecpsq_f32(v, e));
#endif
#endif
  return e;
}
// The game's division: vrefp, two Newton steps, the estimate itself where they give a NaN.
FC4_INLINE F4 Reciprocal(F4 v) {
  const F4 one = vdupq_n_f32(1.0f);
  const F4 e = Vrefp(v);
  const F4 r = vfmaq_f32(e, e, vfmsq_f32(one, v, e));
  return vbslq_f32(vceqq_f32(r, r), vfmaq_f32(r, r, vfmsq_f32(one, v, r)), e);
}

// ---------------------------------------------------------------------------------------------------------------------
// The occlusion rasteriser

constexpr uint32_t kMaxVertices = 128;
constexpr uint32_t kDepthBytes = 128 * 64 * 4;

struct Raster {
  uint8_t* tiles;  // the tile (0, 0) of the screen
  F4 offsets;      // the four pixels' x in a tile
  F4 first, last;  // the smallest and the largest of them
};

struct Points {
  alignas(16) float x[kMaxVertices], y[kMaxVertices], z[kMaxVertices];        // before
  alignas(16) float cx[kMaxVertices], cy[kMaxVertices], cz[kMaxVertices], cw[kMaxVertices];  // clip space
  alignas(16) float screen[kMaxVertices][4];
};

// sub_838A0FB0 and the choice of the winding before it (sub_838A1498, sub_838A1688).
FC4_INLINE void Triangle(const Raster& raster, F4 p1, F4 p2, F4 p3) {
  const F4 e1 = vsubq_f32(p2, p1), e2 = vsubq_f32(p3, p1);
  const F4 products = vmulq_f32(e2, vrev64q_f32(e1));  // e2.x * e1.y, e2.y * e1.x
  const uint32x4_t keep =
      vdupq_laneq_u32(vcgtzq_f32(vsubq_f32(products, vrev64q_f32(products))), 0);
  const F4 a = vbslq_f32(keep, p1, p3), b = p2, c = vbslq_f32(keep, p3, p1);

  // The box in tiles. A NaN in x or y covers nothing, whatever the box is.
  const F4 low = vminq_f32(vminq_f32(p1, p2), p3), high = vmaxq_f32(vmaxq_f32(p1, p2), p3);
  F4 box = vmulq_n_f32(vcombine_f32(vget_low_f32(low), vget_low_f32(high)), 0.25f);
  static constexpr float kLimit[4] = {31.0f, 15.0f, 31.0f, 15.0f};
  box = vminq_f32(vmaxq_f32(box, vdupq_n_f32(0.0f)), vld1q_f32(kLimit));
  const int32x4_t tiles = vcvtq_s32_f32(box);
  const uint64_t from = uint64_t(vgetq_lane_s64(vreinterpretq_s64_s32(tiles), 0));
  const uint64_t to = uint64_t(vgetq_lane_s64(vreinterpretq_s64_s32(tiles), 1));
  const int tx0 = int(uint32_t(from)), ty0 = int(from >> 32), tx1 = int(uint32_t(to)), ty1 = int(to >> 32);

  // The edges a-b, b-c, c-a in lanes 0-2 (lane 3 repeats the third).
  const F4 ab = vsubq_f32(a, b), bc = vsubq_f32(b, c), ca = vsubq_f32(c, a);
  const F4 d01 = vzip1q_f32(ab, bc), v01 = vzip1q_f32(a, b);
  const F4 dx = vcombine_f32(vget_low_f32(d01), vdup_laneq_f32(ca, 0));
  const F4 dy = vcombine_f32(vget_high_f32(d01), vdup_laneq_f32(ca, 1));
  const F4 vx = vcombine_f32(vget_low_f32(v01), vdup_laneq_f32(c, 0));
  const F4 vy = vcombine_f32(vget_high_f32(v01), vdup_laneq_f32(c, 1));

  // An edge's value at a pixel is dx * (y - vy) - dy * (x - vx), then + dx for each row of the tile. 'bound' is its largest
  // value in a tile without the terms of the tile's place, plus the margin: 32 roundings of the largest terms on the
  // screen (both forms together round 17 times at most).
  const F4 zero = vdupq_n_f32(0.0f);
  const F4 magnitude = vfmaq_f32(vmulq_f32(vabsq_f32(dx), vaddq_f32(vabsq_f32(vy), vdupq_n_f32(64.0f))), vabsq_f32(dy),
                                 vaddq_f32(vabsq_f32(vx), vdupq_n_f32(128.0f)));
  const F4 margin = vfmaq_n_f32(vdupq_n_f32(1e-30f), magnitude, 0x1p-19f);
  const F4 corner = vbslq_f32(vcgtzq_f32(dy), raster.first, raster.last);
  F4 bound = vsubq_f32(vmaxq_f32(vmulq_n_f32(dx, 3.0f), zero), vmulq_f32(dy, vsubq_f32(corner, vx)));
  bound = vaddq_f32(bound, margin);

  const F4 dx0 = vdupq_laneq_f32(dx, 0), dx1 = vdupq_laneq_f32(dx, 1), dx2 = vdupq_laneq_f32(dx, 2);
  const F4 ax = vdupq_laneq_f32(vx, 0), bx = vdupq_laneq_f32(vx, 1), cx = vdupq_laneq_f32(vx, 2);
  bool plane = false;
  F4 dzdx = zero, dzdy = zero;
  const F4 az = vdupq_laneq_f32(a, 2);

  for (int ty = ty0; ty <= ty1; ++ty) {
    const F4 ry = vsubq_f32(vdupq_n_f32(float(ty * 4)), vy);
    const F4 k = vmulq_f32(dx, ry);
    const F4 row = vaddq_f32(k, bound);
    uint8_t* tile = raster.tiles + (ty * 32 + tx0) * 64;
    bool inside = false;
    for (int tx = tx0; tx <= tx1; ++tx, tile += 64) {
      const float left = float(tx * 4);
      if (vminvq_f32(vfmsq_n_f32(row, dy, left)) < 0.0f) {
        if (inside)
          break;  // the tiles between two edges are neighbours
        continue;
      }
      inside = true;
      const F4 x = vaddq_f32(raster.offsets, vdupq_n_f32(left));
      const F4 xa = vsubq_f32(x, ax);
      F4 e0 = vsubq_f32(vdupq_laneq_f32(k, 0), vmulq_laneq_f32(xa, dy, 0));
      F4 e1 = vsubq_f32(vdupq_laneq_f32(k, 1), vmulq_laneq_f32(vsubq_f32(x, bx), dy, 1));
      F4 e2 = vsubq_f32(vdupq_laneq_f32(k, 2), vmulq_laneq_f32(vsubq_f32(x, cx), dy, 2));
      uint32x4_t mask[4];
      mask[0] = vcgtzq_f32(vminq_f32(vminq_f32(e0, e1), e2));
      for (int r = 1; r < 4; ++r) {
        e0 = vaddq_f32(e0, dx0);
        e1 = vaddq_f32(e1, dx1);
        e2 = vaddq_f32(e2, dx2);
        mask[r] = vcgtzq_f32(vminq_f32(vminq_f32(e0, e1), e2));
      }
      const uint32x4_t any = vorrq_u32(vorrq_u32(mask[0], mask[1]), vorrq_u32(mask[2], mask[3]));
      if (!vget_lane_u64(vreinterpret_u64_u32(vorr_u32(vget_low_u32(any), vget_high_u32(any))), 0))
        continue;
      if (!plane) {
        plane = true;
        static constexpr uint8_t kZxy[16] = {8, 9, 10, 11, 0, 1, 2, 3, 4, 5, 6, 7, 12, 13, 14, 15};
        const uint8x16_t zxy = vld1q_u8(kZxy);
        const F4 ba = vsubq_f32(b, a);
        const F4 n = vsubq_f32(vmulq_f32(ca, vreinterpretq_f32_u8(vqtbl1q_u8(vreinterpretq_u8_f32(ba), zxy))),
                               vmulq_f32(ba, vreinterpretq_f32_u8(vqtbl1q_u8(vreinterpretq_u8_f32(ca), zxy))));
        const F4 slope = vmulq_f32(vnegq_f32(n), Reciprocal(vdupq_laneq_f32(n, 1)));
        dzdx = vdupq_laneq_f32(slope, 2);
        dzdy = vdupq_laneq_f32(slope, 0);
      }
      F4 z = vaddq_f32(vfmaq_f32(az, dzdx, xa), vmulq_laneq_f32(dzdy, ry, 0));
      for (int r = 0; r < 4; ++r) {
        if (r)
          z = vaddq_f32(z, dzdy);
        const F4 old = LoadF4(tile + r * 16);
        const F4 drawn = vbslq_f32(mask[r], z, vdupq_n_f32(1.0f));
        StoreF4(tile + r * 16, vbslq_f32(vcltq_f32(drawn, old), drawn, old));
      }
    }
  }
}

FC4_INLINE void Store4(float (*to)[4], F4 x, F4 y, F4 z, F4 w) {
  const F4 xz0 = vzip1q_f32(x, z), xz1 = vzip2q_f32(x, z), yw0 = vzip1q_f32(y, w), yw1 = vzip2q_f32(y, w);
  vst1q_f32(to[0], vzip1q_f32(xz0, yw0));
  vst1q_f32(to[1], vzip2q_f32(xz0, yw0));
  vst1q_f32(to[2], vzip1q_f32(xz1, yw1));
  vst1q_f32(to[3], vzip2q_f32(xz1, yw1));
}

// (x, y, z) * (64, -32, 1) + (64, 32, 0) after the division by w.
FC4_INLINE void ToScreen(F4 x, F4 y, F4 z, F4 w, float (*to)[4]) {
  const F4 inverse = Reciprocal(w);
  const F4 one = vdupq_n_f32(1.0f);
  const F4 sx = vfmaq_n_f32(vdupq_n_f32(64.0f), vmulq_f32(x, inverse), 64.0f);
  const F4 sy = vfmaq_n_f32(vdupq_n_f32(32.0f), vmulq_f32(y, inverse), -32.0f);
  const F4 sz = vfmaq_f32(vdupq_n_f32(0.0f), vmulq_f32(z, inverse), one);
  Store4(to, sx, sy, sz, one);
}

// All vertices to the screen. The two forms add in different orders (sub_838A1498; sub_827C0740 for the clipped ones).
template <bool kClip>
FC4_INLINE void Transform(uint8_t* base, uint32_t context, Points& p, uint32_t count) {
  const uint8_t* matrix = At<const uint8_t>(base, context + (kClip ? 0 : 64));
  const F4 m0 = LoadF4(matrix), m1 = LoadF4(matrix + 16), m2 = LoadF4(matrix + 32), m3 = LoadF4(matrix + 48);
  for (uint32_t i = 0; i < count; i += 4) {
    const F4 x = vld1q_f32(p.x + i), y = vld1q_f32(p.y + i), z = vld1q_f32(p.z + i);
    F4 cx, cy, cz, cw;
    if constexpr (kClip) {
      cx = vfmaq_laneq_f32(vfmaq_laneq_f32(vmulq_laneq_f32(z, m2, 0), y, m1, 0), x, m0, 0);
      cy = vfmaq_laneq_f32(vfmaq_laneq_f32(vmulq_laneq_f32(y, m1, 1), x, m0, 1), z, m2, 1);
      cz = vfmaq_laneq_f32(vfmaq_laneq_f32(vmulq_laneq_f32(y, m1, 2), x, m0, 2), z, m2, 2);
      cw = vfmaq_laneq_f32(vfmaq_laneq_f32(vmulq_laneq_f32(y, m1, 3), x, m0, 3), z, m2, 3);
      cx = vaddq_f32(cx, vdupq_laneq_f32(m3, 0));
      cy = vaddq_f32(cy, vdupq_laneq_f32(m3, 1));
      cz = vaddq_f32(cz, vdupq_laneq_f32(m3, 2));
      cw = vaddq_f32(cw, vdupq_laneq_f32(m3, 3));
      vst1q_f32(p.cx + i, cx);
      vst1q_f32(p.cy + i, cy);
      vst1q_f32(p.cz + i, cz);
      vst1q_f32(p.cw + i, cw);
    } else {
      cx = vfmaq_laneq_f32(vfmaq_laneq_f32(vfmaq_laneq_f32(vdupq_laneq_f32(m3, 0), x, m0, 0), y, m1, 0), z, m2, 0);
      cy = vfmaq_laneq_f32(vfmaq_laneq_f32(vfmaq_laneq_f32(vdupq_laneq_f32(m3, 1), x, m0, 1), y, m1, 1), z, m2, 1);
      cz = vfmaq_laneq_f32(vfmaq_laneq_f32(vfmaq_laneq_f32(vdupq_laneq_f32(m3, 2), x, m0, 2), y, m1, 2), z, m2, 2);
      cw = vfmaq_laneq_f32(vfmaq_laneq_f32(vfmaq_laneq_f32(vdupq_laneq_f32(m3, 3), x, m0, 3), y, m1, 3), z, m2, 3);
    }
    ToScreen(cx, cy, cz, cw, p.screen + i);
  }
}

// sub_838A1688: the triangle cut at z = 0, then a fan. The game's cut starts with the second vertex.
[[gnu::noinline]] void ClippedTriangle(const Raster& raster, const Points& p, const uint32_t (&index)[3]) {
  alignas(16) float screen[6][4];
  const auto clip = [&](uint32_t v) {
    const float f[4] = {p.cx[v], p.cy[v], p.cz[v], p.cw[v]};
    return vld1q_f32(f);
  };
  int count = 0;
  for (int i = 0; i < 3; ++i) {
    const uint32_t from = index[i], to = index[i == 2 ? 0 : i + 1];
    const bool from_in = !(p.cz[from] < 0.0f), to_in = !(p.cz[to] < 0.0f);
    if (from_in != to_in) {
      const F4 start = clip(from);
      const float t = (-1.0f / (p.cz[to] - p.cz[from])) * p.cz[from];
      const F4 cut = vfmaq_n_f32(start, vsubq_f32(clip(to), start), t);
      alignas(16) float four[4][4];
      ToScreen(vdupq_laneq_f32(cut, 0), vdupq_laneq_f32(cut, 1), vdupq_laneq_f32(cut, 2), vdupq_laneq_f32(cut, 3), four);
      vst1q_f32(screen[count++], vld1q_f32(four[0]));
    }
    if (to_in)
      vst1q_f32(screen[count++], vld1q_f32(p.screen[to]));
  }
  for (int i = 2; i < count; ++i)
    Triangle(raster, vld1q_f32(screen[0]), vld1q_f32(screen[i - 1]), vld1q_f32(screen[i]));
}

template <bool kClip>
FC4_INLINE void Draw(const Raster& raster, const Points& p, uint32_t i0, uint32_t i1, uint32_t i2) {
  if constexpr (kClip) {
    const int out = (p.cz[i0] < 0.0f) + (p.cz[i1] < 0.0f) + (p.cz[i2] < 0.0f);
    if (out == 3)
      return;
    if (out) {
      const uint32_t index[3] = {i0, i1, i2};
      return ClippedTriangle(raster, p, index);
    }
    Triangle(raster, vld1q_f32(p.screen[i1]), vld1q_f32(p.screen[i2]), vld1q_f32(p.screen[i0]));
  } else {
    Triangle(raster, vld1q_f32(p.screen[i0]), vld1q_f32(p.screen[i1]), vld1q_f32(p.screen[i2]));
  }
}

FC4_INLINE Raster RasterOf(uint8_t* base, uint32_t context) {
  Raster raster;
  raster.tiles = At<uint8_t>(base, Load32(base, context + 128)) - intptr_t(int32_t(Load32(base, context + 140))) * 2048;
  raster.offsets = LoadF4(At<const uint8_t>(base, 0x842B75C0));
  raster.first = vdupq_n_f32(vminvq_f32(raster.offsets));
  raster.last = vdupq_n_f32(vmaxvq_f32(raster.offsets));
  return raster;
}
// The pixels' places in a tile are set at the game's start; whole or half numbers keep every sum of theirs exact. The
// clipped forms copy two constants to the game's data at the first call (the bits at 0x842B75F0): that call is the game's.
template <bool kClip>
bool Ready(uint8_t* base) {
  static bool ready = false;
  if (__builtin_expect(ready, 1))
    return true;
  for (uint32_t i = 0; i < 4; ++i) {
    const float twice = LoadFloat(base, 0x842B75C0 + i * 4) * 2.0f;
    if (!(twice >= 0.0f && twice < 8.0f) || twice != float(int(twice)))
      return false;
  }
  return ready = !kClip || (Load32(base, 0x842B75F0) & 3) == 3;
}

// A sector: 9x9 vertices, their heights, bytes as indices: the game's own list for a whole one, else the sector's.
struct Sector {
  uint32_t indices, count, heights;
};
FC4_INLINE Sector SectorOf(uint8_t* base, uint32_t at) {
  const uint32_t bytes = Load32(base, at + 24);
  return {bytes ? at + 28 : 0x821D78C8, bytes ? bytes : 384, (bytes + at + 43) & ~15u};
}
template <bool kClip>
bool SectorHandled(PPCContext& ctx, uint8_t* base) {
  const Sector s = SectorOf(base, ctx.r4.u32);
  if (!Ready<kClip>(base) || s.count < 6 || s.count % 3)
    return false;
  const uint8_t* p = At<const uint8_t>(base, s.indices);
  uint8x16_t top = vdupq_n_u8(0);
  uint32_t i = 0;
  for (; i + 16 <= s.count; i += 16)
    top = vmaxq_u8(top, vld1q_u8(p + i));
  uint32_t most = vmaxvq_u8(top);
  for (; i < s.count; ++i)
    most = std::max<uint32_t>(most, p[i]);
  return most <= 80;
}

template <bool kClip>
void NativeSector(PPCContext& ctx, uint8_t* base) {
  const uint32_t context = ctx.r3.u32, at = ctx.r4.u32, constants = ctx.r5.u32;
  const Sector s = SectorOf(base, at);
  Points p;
  const F4 inverse = Splat(base, constants + 112), nine = Splat(base, constants + 144);
  const F4 step = Splat(base, constants + 160), height = Splat(base, constants + 128);
  const F4 left = Splat(base, at), top = Splat(base, at + 4);
  const uint8_t* heights = At<const uint8_t>(base, s.heights);
  static constexpr int32_t kFirst[4] = {0, 1, 2, 3};
  int32x4_t number = vld1q_s32(kFirst);
  for (uint32_t i = 0; i < 84; i += 4) {
    const F4 n = vcvtq_f32_s32(number);
    number = vaddq_s32(number, vdupq_n_s32(4));
    const F4 line = vrndq_f32(vmulq_f32(n, inverse));
    vst1q_f32(p.y + i, vfmaq_f32(top, line, step));
    vst1q_f32(p.x + i, vfmaq_f32(left, vsubq_f32(n, vmulq_f32(nine, line)), step));
    vst1q_f32(p.z + i, vmulq_f32(LoadF4(heights + i * 4), height));
  }
  Transform<kClip>(base, context, p, 81);
  const Raster raster = RasterOf(base, context);
  const uint8_t* index = At<const uint8_t>(base, s.indices);
  for (uint32_t i = 0; i < s.count; i += 3)
    Draw<kClip>(raster, p, index[i], index[i + 1], index[i + 2]);
  rex::memory::MarkStoreCards(Load32(base, context + 128), kDepthBytes);
}

// An occluder: the number of triangles, their indices (words), then the vertices on the next 16 bytes.
template <bool kClip>
bool OccluderHandled(PPCContext& ctx, uint8_t* base) {
  const uint32_t at = ctx.r4.u32, count = Load32(base, at);
  if (!Ready<kClip>(base) || count > 4096)
    return false;
  for (uint32_t i = 0; i < count * 3; ++i)
    if (Load32(base, at + 4 + i * 4) >= kMaxVertices)
      return false;
  return true;
}
template <bool kClip>
void NativeOccluder(PPCContext& ctx, uint8_t* base) {
  const uint32_t context = ctx.r3.u32, at = ctx.r4.u32, count = Load32(base, at);
  if (!count)
    return;
  uint32_t most = 0;
  for (uint32_t i = 0; i < count * 3; ++i)
    most = std::max(most, Load32(base, at + 4 + i * 4));
  Points p;
  const uint32_t vertices = at + ((count * 12 + 19) & ~15u);
  for (uint32_t i = 0; i < ((most + 4) & ~3u); ++i) {
    const uint32_t v = vertices + std::min(i, most) * 16;
    p.x[i] = LoadFloat(base, v);
    p.y[i] = LoadFloat(base, v + 4);
    p.z[i] = LoadFloat(base, v + 8);
  }
  Transform<kClip>(base, context, p, most + 1);
  const Raster raster = RasterOf(base, context);
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t t = at + 4 + i * 12;
    Draw<kClip>(raster, p, Load32(base, t), Load32(base, t + 4), Load32(base, t + 8));
  }
  rex::memory::MarkStoreCards(Load32(base, context + 128), kDepthBytes);
}

// ---------------------------------------------------------------------------------------------------------------------
// The skinning job sub_838A02E8

// A bone of a skeleton, 112 bytes: +0 name, +4 parent, +8 the last bone below it, +12 state (1: the local pose is new, 2:
// it is the model pose already), +16 / +32 the kept local rotation and place, +48 / +64 the local ones, +80 / +96 the
// model ones.
constexpr uint32_t kBone = 112, kMostBones = 1024;
constexpr uint32_t kNoBounds = 0x42569FCC;  // the name of a bone that does not count for the bounds

struct SkinJob {
  uint32_t bones, count, meshes, mesh_count, bounds;
  float scale;
};
// The words after the head of a job's argument block; the head holds how many there are of each kind (sub_824C1D38:
// values, sub_824C1CE8: blocks in and out, sub_824C1D08: blocks out).
FC4_INLINE SkinJob SkinJobOf(uint8_t* base, uint32_t job) {
  const uint32_t block = Load32(base, job), head = Load32(base, block);
  const uint32_t a = (head >> 22) & 31, b = (head >> 17) & 31, c = (head >> 12) & 31, d = head >> 27;
  const auto word = [&](uint32_t i) { return Load32(base, block + (i + 1) * 4); };
  const uint32_t values = a + b + c + d;
  return {word(d + 1), word(values), word(d), word(values + 2), word(a + b + d), std::bit_cast<float>(word(values + 1))};
}

FC4_INLINE void MarkNew(uint8_t* bone) {
  const uint32_t one = __builtin_bswap32(1);
  std::memcpy(bone + 12, &one, 4);
  std::memcpy(bone + 48, bone + 16, 16);
  std::memcpy(bone + 64, bone + 32, 12);
}

// sub_826FCB68: the new poses down the skeleton, and the bounds of all bones.
void Poses(PPCContext& ctx, uint8_t* base, const SkinJob& job) {
  bool moved[kMostBones];
  const F4 most = Splat(base, 0x8204849C), least = Splat(base, 0x820484A0);
  F4 low = most, high = least;
  for (uint32_t i = 0; i < job.count; ++i) {
    const uint32_t at = job.bones + i * kBone;
    uint8_t* bone = At<uint8_t>(base, at);
    uint32_t state = Load32(base, at + 12);
    if (state == 0) {
      const uint32_t parent = Load32(base, at + 4);
      if (parent < i && moved[parent] && int32_t(i) <= int32_t(Load32(base, job.bones + parent * kBone + 8))) {
        MarkNew(bone);
        state = 1;
      }
    }
    moved[i] = state == 1 || state == 2;
    if (moved[i]) {
      ctx.r3.u64 = at;
      ctx.r4.u64 = job.bones;
      ctx.f1.f64 = job.scale;
      __imp__sub_826F67D0(ctx, base);
      const int32_t last = int32_t(Load32(base, at + 8));
      for (int32_t j = int32_t(job.count); j <= last; ++j) {  // bones behind the skeleton's end: the game marks them too
        uint8_t* other = At<uint8_t>(base, job.bones + uint32_t(j) * kBone);
        uint32_t words[4];
        std::memcpy(words, other, 16);
        if (__builtin_bswap32(words[1]) == i && words[3] == 0)
          MarkNew(other);
      }
    }
    if (Load32(base, at) != kNoBounds) {
      const F4 place = LoadF4(bone + 96);
      low = vbslq_f32(vcltq_f32(low, place), low, place);
      high = vbslq_f32(vcgtq_f32(high, place), high, place);
    }
  }
  alignas(16) float f[8];
  vst1q_f32(f, low);
  vst1q_f32(f + 4, high);
  for (uint32_t i = 0; i < 3; ++i) {
    StoreFloat(base, job.bounds + i * 4, f[i]);
    StoreFloat(base, job.bounds + 12 + i * 4, f[4 + i]);
  }
  rex::memory::MarkStoreCards(job.bones, job.count * kBone);
}

// Four rotations to matrix rows (sub_82541BC0), the bones' places as the fourth rows.
FC4_INLINE void Matrices(const uint8_t* const (&bone)[4], F4 (&rows)[4][4]) {
  F4 q[4];
  for (int i = 0; i < 4; ++i)
    q[i] = LoadF4(bone[i] + 80);
  const F4 t0 = vzip1q_f32(q[0], q[2]), t1 = vzip2q_f32(q[0], q[2]), t2 = vzip1q_f32(q[1], q[3]), t3 = vzip2q_f32(q[1], q[3]);
  const F4 x = vzip1q_f32(t0, t2), y = vzip2q_f32(t0, t2), z = vzip1q_f32(t1, t3), w = vzip2q_f32(t1, t3);
  const F4 x2 = vaddq_f32(x, x), y2 = vaddq_f32(y, y), z2 = vaddq_f32(z, z), one = vdupq_n_f32(1.0f), zero = vdupq_n_f32(0.0f);
  const F4 xx = vmulq_f32(x, x2), yy = vmulq_f32(y, y2), zz = vmulq_f32(z, z2);
  const F4 xz = vmulq_f32(x, z2), xy = vmulq_f32(x, y2), yz = vmulq_f32(y, z2);
  const F4 wy = vmulq_f32(w, y2), wz = vmulq_f32(w, z2), wx = vmulq_f32(w, x2);
  const F4 less_x = vsubq_f32(one, xx);
  const F4 m[3][3] = {{vsubq_f32(vsubq_f32(one, yy), zz), vaddq_f32(xy, wz), vsubq_f32(xz, wy)},
                      {vsubq_f32(xy, wz), vsubq_f32(less_x, zz), vaddq_f32(yz, wx)},
                      {vaddq_f32(xz, wy), vsubq_f32(yz, wx), vsubq_f32(less_x, yy)}};
  for (int r = 0; r < 3; ++r) {
    const F4 ac0 = vzip1q_f32(m[r][0], m[r][2]), ac1 = vzip2q_f32(m[r][0], m[r][2]);
    const F4 b0 = vzip1q_f32(m[r][1], zero), b1 = vzip2q_f32(m[r][1], zero);
    rows[0][r] = vzip1q_f32(ac0, b0);
    rows[1][r] = vzip2q_f32(ac0, b0);
    rows[2][r] = vzip1q_f32(ac1, b1);
    rows[3][r] = vzip2q_f32(ac1, b1);
  }
  for (int i = 0; i < 4; ++i)
    rows[i][3] = vsetq_lane_f32(1.0f, LoadF4(bone[i] + 96), 3);
}

// sub_838A0240: a mesh, 48 bytes: +0 bones, +4 their bind matrices, +8 their numbers in the skeleton, +12 the palette to
// write, +16 the bounds to write, +40 the reach around a bone.
void Palette(uint8_t* base, uint32_t mesh, uint32_t bones) {
  const uint32_t count = Load32(base, mesh), palette = Load32(base, mesh + 12);
  const uint8_t* bind = At<const uint8_t>(base, Load32(base, mesh + 4));
  const uint8_t* numbers = At<const uint8_t>(base, Load32(base, mesh + 8));
  uint8_t* out = At<uint8_t>(base, palette);
  const F4 zero = vdupq_n_f32(0.0f);
  F4 low = Splat(base, 0x820060EC), high = Splat(base, 0x82016564);
  for (uint32_t i = 0; i < count; i += 4) {
    const uint32_t n = std::min(count - i, 4u);
    const uint8_t* bone[4];
    for (uint32_t k = 0; k < 4; ++k) {
      uint32_t number;
      std::memcpy(&number, numbers + (i + std::min(k, n - 1)) * 4, 4);
      bone[k] = At<const uint8_t>(base, bones + __builtin_bswap32(number) * kBone);
    }
    F4 rows[4][4];
    Matrices(bone, rows);
    for (uint32_t k = 0; k < n; ++k, bind += 64, out += 64) {
      const F4 r0 = rows[k][0], r1 = rows[k][1], r2 = rows[k][2], r3 = rows[k][3];
      F4 product[4];
      for (int r = 0; r < 4; ++r) {
        const F4 b = LoadF4(bind + r * 16);
        product[r] = vfmaq_laneq_f32(vfmaq_laneq_f32(vfmaq_laneq_f32(vmulq_laneq_f32(r0, b, 0), r1, b, 1), r2, b, 2), r3, b, 3);
      }
      for (int r = 0; r < 4; ++r)
        StoreF4(out + r * 16, product[r]);
      low = vbslq_f32(vcgeq_f32(vsubq_f32(low, r3), zero), r3, low);
      high = vbslq_f32(vcgeq_f32(vsubq_f32(high, r3), zero), high, r3);
    }
  }
  const F4 reach = Splat(base, mesh + 40);
  alignas(16) float f[8];
  vst1q_f32(f, vsubq_f32(low, reach));
  vst1q_f32(f + 4, vaddq_f32(high, reach));
  for (uint32_t i = 0; i < 3; ++i) {
    StoreFloat(base, mesh + 16 + i * 4, f[i]);
    StoreFloat(base, mesh + 28 + i * 4, f[4 + i]);
  }
  rex::memory::MarkStoreCards(palette, count * 64);
}

bool SkinHandled(PPCContext& ctx, uint8_t* base) { return SkinJobOf(base, ctx.r3.u32).count <= kMostBones; }
void NativeSkin(PPCContext& ctx, uint8_t* base) {
  const SkinJob job = SkinJobOf(base, ctx.r3.u32);
  if (!job.count)
    return;
  const uint64_t link = ctx.lr;
  Poses(ctx, base, job);
  ctx.lr = link;
  for (uint32_t i = 0; i < job.mesh_count; ++i)
    if (Load32(base, job.meshes + i * 48))
      Palette(base, job.meshes + i * 48, job.bones);
}
// What the job writes. More than eight meshes are not compared.
Range PaletteRange(uint8_t* base, const SkinJob& job, uint32_t i) {
  if (!job.count || i >= job.mesh_count || !Load32(base, job.meshes + i * 48))
    return {0, 0};
  return {Load32(base, job.meshes + i * 48 + 12), Load32(base, job.meshes + i * 48) * 64};
}

// ---------------------------------------------------------------------------------------------------------------------
// The instance culler sub_838B8C50

constexpr uint32_t kMostPlanes = 16, kMostSets = 32, kMostSetPlanes = 128;

// Planes in groups of four, the last group filled with planes that reject nothing.
struct PlaneGroup {
  F4 a, b, c, d;
  uint32x4_t a_below, b_below, c_below;  // the coefficient is negative: the box's far corner is its smallest value
};
struct Culler {
  uint32_t out_count, out_list, planes, plane_count, eye, spheres, sphere_count, boxes, box_count;
  uint32_t set_planes, set_counts, sets, mask, occlusion;
  bool with_box, occluded;
  float scale;
};
FC4_INLINE Culler CullerOf(PPCContext& ctx, uint8_t* base) {
  const uint32_t stack = ctx.r1.u32, out = ctx.r3.u32;
  return {Load32(base, out), Load32(base, out + 4), ctx.r4.u32, ctx.r5.u32, ctx.r6.u32, ctx.r10.u32, ctx.r8.u32,
          Load32(base, stack + 84), ctx.r9.u32, Load32(base, stack + 100), Load32(base, stack + 108),
          Load32(base, stack + 116), Load32(base, stack + 132), Load32(base, stack + 148),
          Load8(base, stack + 127) != 0, Load8(base, stack + 143) != 0, float(ctx.f1.f64)};
}

FC4_INLINE void Group(uint8_t* base, uint32_t at, uint32_t count, float beyond, PlaneGroup& g) {
  alignas(16) float a[4] = {}, b[4] = {}, c[4] = {}, d[4] = {beyond, beyond, beyond, beyond};
  for (uint32_t i = 0; i < std::min(count, 4u); ++i) {
    a[i] = LoadFloat(base, at + i * 16);
    b[i] = LoadFloat(base, at + i * 16 + 4);
    c[i] = LoadFloat(base, at + i * 16 + 8);
    d[i] = LoadFloat(base, at + i * 16 + 12);
  }
  g.a = vld1q_f32(a);
  g.b = vld1q_f32(b);
  g.c = vld1q_f32(c);
  g.d = vld1q_f32(d);
  g.a_below = vcltzq_f32(g.a);
  g.b_below = vcltzq_f32(g.b);
  g.c_below = vcltzq_f32(g.c);
}
FC4_INLINE bool Any(uint32x4_t v) { return vmaxvq_u32(v) != 0; }

struct Box {
  F4 low_x, low_y, low_z, high_x, high_y, high_z;
};
FC4_INLINE Box BoxAt(uint8_t* base, uint32_t at) {
  const F4 a = LoadF4(At<const uint8_t>(base, at)), b = LoadF4(At<const uint8_t>(base, at + 8));
  return {vdupq_laneq_f32(a, 0), vdupq_laneq_f32(a, 1), vdupq_laneq_f32(a, 2),
          vdupq_laneq_f32(a, 3), vdupq_laneq_f32(b, 2), vdupq_laneq_f32(b, 3)};
}
// -d + a * x + b * y + c * z at the corner nearest to the plane's back.
FC4_INLINE F4 NearCorner(const PlaneGroup& g, const Box& box) {
  F4 f = vfmaq_f32(vnegq_f32(g.d), vbslq_f32(g.a_below, box.high_x, box.low_x), g.a);
  f = vfmaq_f32(f, vbslq_f32(g.b_below, box.high_y, box.low_y), g.b);
  return vfmaq_f32(f, vbslq_f32(g.c_below, box.high_z, box.low_z), g.c);
}

// The hiding volumes, each a set of planes: an instance wholly behind all planes of one is not drawn.
struct Sets {
  uint32_t count = 0;
  bool built = false;
  uint8_t groups[kMostSets];
  PlaneGroup group[kMostSets + kMostSetPlanes / 4];

  void Build(uint8_t* base, const Culler& c) {
    built = true;
    count = c.sets;
    uint32_t at = c.set_planes, next = 0;
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t planes = Load32(base, c.set_counts + i * 4);
      groups[i] = uint8_t((planes + 3) / 4);
      for (uint32_t k = 0; k < planes; k += 4)
        Group(base, at + k * 16, planes - k, -__builtin_inff(), group[next++]);
      at += planes * 16;
    }
  }
  // sub_8291B1A0 for one set: no plane has a part of the box in front.
  FC4_INLINE static bool Hides(const PlaneGroup* g, uint32_t n, const Box& box) {
    for (uint32_t i = 0; i < n; ++i)
      if (Any(vcltzq_f32(NearCorner(g[i], box))))
        return false;
    return true;
  }
  // sub_8291B248
  bool HidesBox(const Box& box) const {
    const PlaneGroup* g = group;
    for (uint32_t i = 0; i < count; g += groups[i], ++i)
      if (Hides(g, groups[i], box))
        return true;
    return false;
  }
  // sub_8291B2B0 with sub_82917680: the sphere, and the box where the sphere is behind the planes in part.
  bool HidesSphere(F4 x, F4 y, F4 z, F4 r, const Box* box) const {
    const PlaneGroup* g = group;
    for (uint32_t i = 0; i < count; g += groups[i], ++i) {
      uint32x4_t less = vdupq_n_u32(0), below = less;
      for (uint32_t k = 0; k < groups[i]; ++k) {
        F4 f = vfmaq_f32(vmulq_f32(z, g[k].c), y, g[k].b);
        f = vsubq_f32(vfmaq_f32(f, x, g[k].a), g[k].d);
        const uint32x4_t l = vcltq_f32(f, r);
        less = vorrq_u32(less, l);
        below = vorrq_u32(below, vandq_u32(l, vcltzq_f32(f)));
      }
      if (!Any(less))
        return true;
      if (box && !Any(below) && Hides(g, groups[i], *box))
        return true;
    }
    return false;
  }
};

// sub_8291AE10: 'depth' lies behind everything drawn on the pixels of the box. The depths: +64 the pixels, +32832 the
// nearest of each tile, +34880 the farthest.
bool BehindDepths(uint8_t* base, uint32_t depths, float x0f, float y0f, float x1f, float y1f, float nearest) {
  const auto clamp = [](uint32_t v, int32_t most) { return std::min(std::max(int32_t(v), 0), most); };
  const auto whole = [](float f) { return uint32_t(vcvts_s32_f32(f)); };
  uint32_t depth = std::bit_cast<uint32_t>(nearest);
  if (depth)
    --depth;
  const int32_t x0 = clamp(whole(x0f) - 1, 128), y0 = clamp(whole(y0f) - 1, 64);
  const int32_t x1 = clamp(whole(x1f + 0.5f) + 1, 128), y1 = clamp(whole(y1f + 0.5f) + 1, 64);
  if (x0 == x1 || y0 == y1)
    return false;
  const int32_t tx0 = x0 / 4, ty0 = y0 / 4, tx1 = std::min(x1 / 4, 31), ty1 = std::min(y1 / 4, 15);
  const uint8_t* all = At<const uint8_t>(base, depths);
  const uint32x4_t limit = vdupq_n_u32(depth);
  const auto word = [](const uint8_t* p) {
    uint32_t v;
    std::memcpy(&v, p, 4);
    return __builtin_bswap32(v);
  };
  for (int32_t ty = ty0; ty <= ty1; ++ty) {
    const uint8_t* row = all + 32832 + ty * 128;
    int32_t tx = tx0;
    for (; tx + 3 <= tx1; tx += 4)
      if (Any(vcgeq_u32(vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(row + tx * 4))), limit)))
        return false;
    for (; tx <= tx1; ++tx)
      if (word(row + tx * 4) >= depth)
        return false;
  }
  for (int32_t ty = ty0; ty <= ty1; ++ty) {
    const int32_t from = std::clamp(y0 - ty * 4, 0, 4), to = std::clamp(y1 - ty * 4, 0, 4);
    for (int32_t tx = tx0; tx <= tx1; ++tx) {
      const uint32_t tile = uint32_t(ty * 32 + tx);
      if (word(all + 34880 + tile * 4) < depth)
        continue;
      const int32_t left = std::clamp(x0 - tx * 4, 0, 4), right = std::clamp(x1 - tx * 4, 0, 4);
      for (int32_t y = from; y < to; ++y)
        for (int32_t x = 0; x < right - left; ++x)  // the game counts the columns from 'left' but reads them from the first
          if (word(all + 64 + tile * 64 + y * 16 + x * 4) >= depth)
            return false;
    }
  }
  return true;
}

// sub_8291F6A0: the box's eight corners on the screen, then the depths there. 0 or 1; -1: a NaN, left to the game's code.
int Occluded(uint8_t* base, uint32_t depths, const F4 (&m)[4], const Box& box) {
  static constexpr float kX[4] = {0, 1, 0, 1}, kY[4] = {0, 0, 1, 1};
  const F4 tx = vld1q_f32(kX), ty = vld1q_f32(kY);
  const F4 x = vfmaq_f32(box.low_x, tx, vsubq_f32(box.high_x, box.low_x));
  const F4 y = vfmaq_f32(box.low_y, ty, vsubq_f32(box.high_y, box.low_y));
  const F4 deep = vsubq_f32(box.high_z, box.low_z);
  const F4 z[2] = {vfmaq_n_f32(box.low_z, deep, 0.0f), vfmaq_n_f32(box.low_z, deep, 1.0f)};
  F4 cx[2], cy[2], cz[2], cw[2];
  for (int i = 0; i < 2; ++i) {
    const F4 start = vfmaq_f32(m[3], m[2], z[i]);
    cx[i] = vfmaq_laneq_f32(vfmaq_laneq_f32(vdupq_laneq_f32(start, 0), y, m[1], 0), x, m[0], 0);
    cy[i] = vfmaq_laneq_f32(vfmaq_laneq_f32(vdupq_laneq_f32(start, 1), y, m[1], 1), x, m[0], 1);
    cz[i] = vfmaq_laneq_f32(vfmaq_laneq_f32(vdupq_laneq_f32(start, 2), y, m[1], 2), x, m[0], 2);
    cw[i] = vfmaq_laneq_f32(vfmaq_laneq_f32(vdupq_laneq_f32(start, 3), y, m[1], 3), x, m[0], 3);
  }
  const float w = vminvq_f32(vminq_f32(cw[0], cw[1]));
  if (w < 1.0f)
    return 0;
  if (w != w)
    return -1;
  F4 sx[2], sy[2], sz[2];
  for (int i = 0; i < 2; ++i) {
    const F4 inverse = Reciprocal(cw[i]);
    sx[i] = vfmaq_n_f32(vdupq_n_f32(64.0f), vmulq_f32(cx[i], inverse), 64.0f);
    sy[i] = vfmaq_n_f32(vdupq_n_f32(32.0f), vmulq_f32(cy[i], inverse), -32.0f);
    sz[i] = vaddq_f32(vmulq_f32(cz[i], inverse), vdupq_n_f32(0.0f));
  }
  const float most = 0x1.fffffep+127f;
  const float x0 = std::min(vminvq_f32(vminq_f32(sx[0], sx[1])), most), x1 = std::max(vmaxvq_f32(vmaxq_f32(sx[0], sx[1])), -most);
  const float y0 = std::min(vminvq_f32(vminq_f32(sy[0], sy[1])), most), y1 = std::max(vmaxvq_f32(vmaxq_f32(sy[0], sy[1])), -most);
  const float z0 = vminvq_f32(vminq_f32(sz[0], sz[1]));
  if (!(x0 <= x1) || !(y0 <= y1) || z0 != z0)
    return -1;
  return BehindDepths(base, depths, x0, y0, x1, y1, std::clamp(z0, 0.0f, 1.0f));
}

bool InstancesHandled(PPCContext& ctx, uint8_t* base) {
  if (ctx.r5.u32 > kMostPlanes)
    return false;
  const Culler c = CullerOf(ctx, base);
  // The game's first depth test copies two constants to its data (the bits at 0x84241A20): that call is the game's.
  if (c.sets > kMostSets || (c.occluded && (Load32(base, 0x84241A20) & 3) != 3))
    return false;
  uint32_t planes = 0;
  for (uint32_t i = 0; i < c.sets; ++i) {
    const uint32_t n = Load32(base, c.set_counts + i * 4);
    if (n > kMostSetPlanes)
      return false;
    planes += n;
  }
  return planes <= kMostSetPlanes;
}

void NativeInstances(PPCContext& ctx, uint8_t* base) {
  const Culler c = CullerOf(ctx, base);
  uint32_t count = Load32(base, c.out_count);
  const auto add = [&](uint32_t flags) {
    Store32(base, c.out_list + count * 4, flags >> 2);
    Store32(base, c.out_count, ++count);
  };
  PlaneGroup frustum[kMostPlanes / 4];
  const uint32_t groups = (c.plane_count + 3) / 4;
  for (uint32_t i = 0; i < groups; ++i)
    Group(base, c.planes + i * 64, c.plane_count - i * 4, __builtin_inff(), frustum[i]);
  // With 6 or 7 planes the game adds the products of planes 5 and 6 in another order.
  const bool usual = c.plane_count == 6 || c.plane_count == 7;
  static constexpr uint32_t kSwapped[4] = {0, ~0u, ~0u, 0};
  const uint32x4_t swapped = vld1q_u32(kSwapped);
  const F4 eye = LoadF4(At<const uint8_t>(base, c.eye));
  const float eye_x = vgetq_lane_f32(eye, 0), eye_y = vgetq_lane_f32(eye, 1), eye_z = vgetq_lane_f32(eye, 2);
  const auto distance = [&](uint32_t at) {
    const float dy = eye_y - LoadFloat(base, at + 4), dx = eye_x - LoadFloat(base, at), dz = eye_z - LoadFloat(base, at + 8);
    return __builtin_sqrtf(__builtin_fmaf(dz, dz, __builtin_fmaf(dx, dx, dy * dy))) * c.scale;
  };
  F4 matrix[4] = {};
  if (c.occluded)
    for (int i = 0; i < 4; ++i)
      matrix[i] = LoadF4(At<const uint8_t>(base, c.occlusion + i * 16));
  Sets sets;
  const auto occluded = [&](const Box& box, uint32_t at, uint32_t sphere) {
    const int result = Occluded(base, c.occlusion, matrix, box);
    if (__builtin_expect(result >= 0, 1))
      return result != 0;
    ctx.r3.u64 = c.occlusion;
    ctx.r4.u64 = at ? at : sphere;
    const uint64_t link = ctx.lr, stack = ctx.r1.u64;
    ctx.r1.u64 = stack - 320;
    at ? __imp__sub_8291F6A0(ctx, base) : __imp__sub_829284A8(ctx, base);
    ctx.r1.u64 = stack;
    ctx.lr = link;
    return ctx.r3.u8 != 0;
  };

  // The spheres, 64 bytes: +0 centre and radius, +16 box, +40 drawing distance, +44 number and flags (1: with a box, 2:
  // large enough for the hiding tests), +48 centre for the distance, +60 the views it belongs to.
  for (uint32_t i = 0, at = c.spheres; i < c.sphere_count; ++i, at += 64) {
    __builtin_prefetch(At<const uint8_t>(base, at + 256));
    const uint32_t views = Load32(base, at + 60);
    if ((views & c.mask) != views)
      continue;
    const F4 sphere = LoadF4(At<const uint8_t>(base, at));
    const F4 x = vdupq_laneq_f32(sphere, 0), y = vdupq_laneq_f32(sphere, 1), z = vdupq_laneq_f32(sphere, 2);
    const F4 r = vdupq_laneq_f32(sphere, 3);
    if (usual) {
      const PlaneGroup &g = frustum[0], &h = frustum[1];
      const F4 f = vfmaq_f32(vfmaq_f32(vmulq_f32(y, g.b), z, g.c), x, g.a);
      const F4 first = vbslq_f32(swapped, vmulq_f32(z, h.c), vmulq_f32(y, h.b));
      const F4 e = vfmaq_f32(vfmaq_f32(first, vbslq_f32(swapped, y, z), vbslq_f32(swapped, h.b, h.c)), x, h.a);
      if (Any(vorrq_u32(vcgezq_f32(vsubq_f32(vsubq_f32(f, g.d), r)), vcgezq_f32(vsubq_f32(vsubq_f32(e, h.d), r)))))
        continue;
    } else {
      bool outside = false;
      for (uint32_t k = 0; k < groups && !outside; ++k) {
        const PlaneGroup& g = frustum[k];
        const F4 f = vfmaq_f32(vfmaq_f32(vmulq_f32(x, g.a), z, g.c), y, g.b);
        outside = Any(vcgezq_f32(vsubq_f32(vsubq_f32(f, g.d), r)));
      }
      if (outside)
        continue;
    }
    if (!(distance(at + 48) < LoadFloat(base, at + 40)))
      continue;
    const uint32_t flags = Load32(base, at + 44);
    if (flags & 2) {
      Box box;
      if (flags & 1)
        box = BoxAt(base, at + 16);
      if (c.sets) {
        if (!sets.built)
          sets.Build(base, c);
        if (sets.HidesSphere(x, y, z, r, c.with_box && (flags & 1) ? &box : nullptr))
          continue;
      }
      if (c.occluded) {
        if (!(flags & 1))
          box = {vsubq_f32(x, r), vsubq_f32(y, r), vsubq_f32(z, r), vaddq_f32(x, r), vaddq_f32(y, r), vaddq_f32(z, r)};
        if (occluded(box, flags & 1 ? at + 16 : 0, at))
          continue;
      }
    }
    add(flags);
  }

  // The boxes, 64 bytes: +16 box, +40 to +60 as above.
  for (uint32_t i = 0, at = c.boxes; i < c.box_count; ++i, at += 64) {
    __builtin_prefetch(At<const uint8_t>(base, at + 256));
    const uint32_t views = Load32(base, at + 60);
    if ((views & c.mask) != views)
      continue;
    const Box box = BoxAt(base, at + 16);
    bool outside = false;
    for (uint32_t k = 0; k < groups && !outside; ++k)
      outside = Any(vcgtzq_f32(NearCorner(frustum[k], box)));
    if (outside || distance(at + 48) > LoadFloat(base, at + 40))
      continue;
    if (c.sets) {
      if (!sets.built)
        sets.Build(base, c);
      if (sets.HidesBox(box))
        continue;
    }
    if (c.occluded && occluded(box, at + 16, 0))
      continue;
    add(Load32(base, at + 44));
  }
}

}  // namespace

namespace {
// The recompiled function where the input is not one the rewrite handles, or where it is switched off.
FC4_INLINE void DrawDepths(uint32_t address, Mode mode, bool handled, PPCContext& ctx, uint8_t* base, Function* native,
                           Function* original) {
  if (mode == Mode::kOriginal || !handled)
    rex::ppc::CallGuest(original, ctx, base);
  else if (mode == Mode::kVerify)
    Compare(address, ctx, base, {{Load32(base, ctx.r3.u32 + 128), kDepthBytes}}, kNone, native, original);
  else
    native(ctx, base);
}
}  // namespace

REX_HOOK_RAW(sub_838A1BF0) {
  static const Mode mode = ModeOf(0x838A1BF0);
  DrawDepths(0x838A1BF0, mode, SectorHandled<false>(ctx, base), ctx, base, NativeSector<false>, __imp__sub_838A1BF0);
}
REX_HOOK_RAW(sub_838A19F0) {
  static const Mode mode = ModeOf(0x838A19F0);
  DrawDepths(0x838A19F0, mode, SectorHandled<true>(ctx, base), ctx, base, NativeSector<true>, __imp__sub_838A19F0);
}
REX_HOOK_RAW(sub_838A1618) {
  static const Mode mode = ModeOf(0x838A1618);
  DrawDepths(0x838A1618, mode, OccluderHandled<false>(ctx, base), ctx, base, NativeOccluder<false>, __imp__sub_838A1618);
}
REX_HOOK_RAW(sub_838A1DC8) {
  static const Mode mode = ModeOf(0x838A1DC8);
  DrawDepths(0x838A1DC8, mode, OccluderHandled<true>(ctx, base), ctx, base, NativeOccluder<true>, __imp__sub_838A1DC8);
}
REX_HOOK_RAW(sub_838A02E8) {
  using namespace fc4::native;
  static const Mode mode = ModeOf(0x838A02E8);
  if (mode == Mode::kOriginal || !SkinHandled(ctx, base))
    return __imp__sub_838A02E8(ctx, base);
  if (mode == Mode::kVerify) {
    const SkinJob job = SkinJobOf(base, ctx.r3.u32);
    if (job.mesh_count > 8)
      return __imp__sub_838A02E8(ctx, base);
    const auto palette = [&](uint32_t i) { return PaletteRange(base, job, i); };
    return Compare(0x838A02E8, ctx, base,
                   {{job.bones, job.count * kBone}, {job.bounds, job.count ? 24u : 0u}, {job.meshes, job.mesh_count * 48},
                    palette(0), palette(1), palette(2), palette(3), palette(4), palette(5), palette(6), palette(7)},
                   kNone, NativeSkin, __imp__sub_838A02E8);
  }
  NativeSkin(ctx, base);
}

REX_HOOK_RAW(sub_838B8C50) {
  using namespace fc4::native;
  static const Mode mode = ModeOf(0x838B8C50);
  if (mode == Mode::kOriginal || !InstancesHandled(ctx, base))
    return __imp__sub_838B8C50(ctx, base);
  if (mode == Mode::kVerify) {
    const Culler c = CullerOf(ctx, base);
    return Compare(0x838B8C50, ctx, base,
                   {{c.out_count, 4}, {c.out_list + Load32(base, c.out_count) * 4, (c.sphere_count + c.box_count) * 4}},
                   kNone, NativeInstances, __imp__sub_838B8C50);
  }
  NativeInstances(ctx, base);
}

#endif  // __aarch64__

// The rasteriser's job. Its machine-made copy (generated/hot/n_838A1E40.h) holds its own copies of 838A1618 and 838A1DC8,
// which would pass the rewrites above by: the recompiled function calls them through their hooks.
REX_EXTERN(__imp__sub_838A1E40);
REX_HOOK_RAW(sub_838A1E40) { __imp__sub_838A1E40(ctx, base); }
