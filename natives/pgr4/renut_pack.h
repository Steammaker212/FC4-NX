// From pgr4-nx's app/src/cpu/hot/renut_pack.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
#include <bit>
#include <cstdint>

#if defined(__aarch64__) && !defined(REX_PACK2101010_SCALAR)
#include <arm_neon.h>
#endif

namespace renut::pack {

// f points at the four floats of the source vector as the context holds them (f[3] goes to bit 0, f[0] to bit 30).
[[gnu::always_inline]] inline uint32_t Pack2101010(const float* f) {
#if defined(__aarch64__) && !defined(REX_PACK2101010_SCALAR)
  const float32x4_t x = vld1q_f32(f);
  const float32x4_t lo = {kPack2101010_Min2, kPack2101010_Min10, kPack2101010_Min10, kPack2101010_Min10};
  const float32x4_t hi = {kPack2101010_Max2, kPack2101010_Max10, kPack2101010_Max10, kPack2101010_Max10};
  float32x4_t t = vbslq_f32(vcgtq_f32(x, hi), hi, x);  // x > hi ? hi : x
  t = vbslq_f32(vcltq_f32(x, lo), lo, t);              // x < lo ? lo : (that)
  const uint32x4_t mask = {0x3u, 0x3FFu, 0x3FFu, 0x3FFu};
  const int32x4_t shift = {30, 20, 10, 0};
  return vaddvq_u32(vshlq_u32(vandq_u32(vreinterpretq_u32_f32(t), mask), shift));
#else
  auto clamp = [](float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); };
  auto bits = [](float v) { return std::bit_cast<uint32_t>(v); };
  uint32_t w = bits(clamp(f[3], kPack2101010_Min10, kPack2101010_Max10)) & 0x3FF;
  w |= (bits(clamp(f[2], kPack2101010_Min10, kPack2101010_Max10)) & 0x3FF) << 10;
  w |= (bits(clamp(f[1], kPack2101010_Min10, kPack2101010_Max10)) & 0x3FF) << 20;
  w |= (bits(clamp(f[0], kPack2101010_Min2, kPack2101010_Max2)) & 0x3) << 30;
  return w;
#endif
}

}  // namespace renut::pack
