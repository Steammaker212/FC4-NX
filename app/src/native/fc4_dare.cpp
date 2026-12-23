// fc4-nx (2026-12-23): the game's own sound engine ("Dare"): its effects on XAudio2's thread, rewritten for the Switch.
//
// 1. sub_839134C8: a voice's filter (low pass, high pass, band pass, equaliser: all one biquad) over interleaved channels.
//    3.7 ms a frame, nearly all in sub_838F0168, which was inlined. sub_838EFFF0: the same biquad for one channel by
//    itself (1.6 ms).
//    Removed: channel after channel, one float at a time, with the filter's four past values of each channel loaded from
//    and stored to big-endian memory at every sample. Here all channels at once, the past values in registers.
//    A silent buffer into a filter that has settled costs one step and a fill.
// 2. sub_83913698 (0.8 ms): a filter that is switched off keeps the last two samples of each channel as its past.
//    Removed: a copy of the samples through the stack and two indirect calls a channel.
//
// 3. sub_83915FE0 (1.3 ms, and four calls of sub_838EFFF0): the reverb. A delay, a comb filter, three all-passes, then
//    four delay lines that feed each other through a 4x4 matrix with a low pass each, and a filter on each of the four
//    results.
//    Removed: every sample went through all of it with nine read and nine write places loaded and stored each time. Here
//    each part runs over the whole buffer, four samples at a time where a line's reading and writing places are at least
//    four apart (else one by one), and the four filters run side by side.
// 4. sub_838FBDC0 (1.4 ms): the limiter. It looks ahead: the loudest channel sets the gain, the channels come out of delay
//    lines. Removed: the same reloading; levels and delay lines now go four samples at a time, the gain stays one by one.
//
// Exact: the same operations with the same roundings; what is reordered does not share data (a part reads only what the
// part before it wrote for the same or an earlier sample). In the filters three rearrangements keep every bit:
// - One channel: the filter's result is kept with its sign turned, -y, in the loop. A product's sign is the xor of its
//   factors', so y1 * a1 - n equals (-y1) * (-a1) - n for every value, and the game's own negation is done at the store.
// - Interleaved: c - y1 * a1 for the game's -(y1 * a1 - c). They differ only in the sign of an exact zero, and that
//   sign is lost when b0 * x, which is not zero, is added. Checked: b0 and every x (the sample + 1e-20) not zero.
// - Results are NaN from the first NaN on (y1 feeds the next sample), so the last ones tell whether there was any.
// Where a check fails, the samples are put back and the recompiled code runs. (Reverb and limiter: if two different NaNs
// meet, which of them comes out may differ. Neither calls the recompiled code for that.)
#include "native/fc4_native.h"

#if defined(__aarch64__)
#include <arm_neon.h>

#include <cstring>

REX_EXTERN(__imp__sub_839134C8);
REX_EXTERN(__imp__sub_838EFFF0);
REX_EXTERN(__imp__sub_83913698);
REX_EXTERN(__imp__sub_83915FE0);
REX_EXTERN(__imp__sub_838E7D70);
REX_EXTERN(__imp__sub_838F1DA8);
REX_EXTERN(__imp__sub_838FBDC0);
REX_EXTERN(__imp__sub_838F2858);
REX_EXTERN(__imp__sub_83FBC8F0);

namespace {
using namespace fc4::native;

#define FC4_INLINE [[gnu::always_inline]] inline

constexpr uint32_t kBiquadVtable = 0x821DBDDC;
constexpr uint32_t kIsInterleaved = 0x83FFDA10;  // vtable + 0x68: returns the word at + 0x44
constexpr uint32_t kMaxSamples = 2048;
constexpr uint32_t kStateBytes = 48;  // six channels: two past values each, the last channel first
constexpr float kTiny = 0x1.79ca1p-67f;  // 9.9999997e-21, the game's guard against denormals (flt_821DB450)
static_assert(__builtin_bit_cast(uint32_t, kTiny) == 0x1E3CE508);

FC4_INLINE float Swapped(uint32_t v) { return __builtin_bit_cast(float, __builtin_bswap32(v)); }
FC4_INLINE uint32_t Bits(float v) { return __builtin_bit_cast(uint32_t, v); }
FC4_INLINE float LoadBe(const uint8_t* p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return Swapped(v);
}
FC4_INLINE void StoreBe(uint8_t* p, float f) {
  const uint32_t v = __builtin_bswap32(Bits(f));
  std::memcpy(p, &v, 4);
}
// A single through the game's lfs and stfs: a denormal comes out as zero.
FC4_INLINE float Flushed(float f) {
  const uint32_t v = Bits(f);
  return (v & 0x7F800000u) ? f : __builtin_bit_cast(float, v & 0x80000000u);
}

struct Biquad {
  uint32_t x_at, y_at;
  uint8_t *x, *y;
  float a1, a2, b0, b1, b2;
};
FC4_INLINE Biquad ReadBiquad(uint8_t* base, uint32_t at) {
  Biquad f;
  f.x_at = Load32(base, at + 4);
  f.y_at = Load32(base, at + 8);
  f.x = At<uint8_t>(base, f.x_at);
  f.y = At<uint8_t>(base, f.y_at);
  const uint8_t* a = At<const uint8_t>(base, Load32(base, at + 12));
  const uint8_t* b = At<const uint8_t>(base, Load32(base, at + 16));
  f.a1 = LoadBe(a + 4);
  f.a2 = LoadBe(a + 8);
  f.b0 = LoadBe(b);
  f.b1 = LoadBe(b + 4);
  f.b2 = LoadBe(b + 8);
  return f;
}
FC4_INLINE void MarkState(const Biquad& f) {
  rex::memory::MarkStoreCards(f.x_at, kStateBytes);
  rex::memory::MarkStoreCards(f.y_at, kStateBytes);
}
FC4_INLINE bool AllZero(const uint8_t* p, uint32_t samples) {  // +0 or -0
  uint32_t i = 0;
  for (; i + 16 <= samples; i += 16, p += 64) {
    const uint8x16_t any = vorrq_u8(vorrq_u8(vld1q_u8(p), vld1q_u8(p + 16)), vorrq_u8(vld1q_u8(p + 32), vld1q_u8(p + 48)));
    if (vmaxvq_u32(vbicq_u32(vreinterpretq_u32_u8(any), vdupq_n_u32(0x80))))
      return false;
  }
  for (; i < samples; ++i, p += 4) {
    uint32_t v;
    std::memcpy(&v, p, 4);
    if (v & ~0x80u)
      return false;
  }
  return true;
}

// One channel. False: nothing written.
bool FilterOne(const Biquad& f, uint8_t* data, uint32_t samples, uint32_t channel) {
  if (samples == 0 || samples > kMaxSamples || channel > 5)
    return false;
  const uint32_t older = 20 - 4 * channel, newer = 44 - 4 * channel;
  float x2 = LoadBe(f.x + older), x1 = LoadBe(f.x + newer), s2 = -LoadBe(f.y + older), s1 = -LoadBe(f.y + newer);
  const float na1 = -f.a1, na2 = -f.a2, b0 = f.b0, b1 = f.b1, b2 = f.b2;
  // From the sample x, the two before it (x2 the older) and the two results before it (sign turned): the next result.
  const auto step = [&](float x, float x1, float x2, float s1, float s2) __attribute__((always_inline)) {
    const float m = __builtin_fmaf(x1, b1, __builtin_fmaf(x2, b2, __builtin_fmaf(x, b0, kTiny)));
    return __builtin_fmaf(s1, na1, __builtin_fmaf(s2, na2, -m));
  };
  if (x1 == 0.0f && x2 == 0.0f && Bits(s1) == Bits(s2) && s1 == s1 && Bits(step(0.0f, x1, x2, s1, s2)) == Bits(s1) &&
      AllZero(data, samples)) {
    if (samples > 1)
      x2 = LoadBe(data + 4 * samples - 8);
    else
      x2 = x1;
    x1 = LoadBe(data + 4 * samples - 4);
    const uint32x4_t fill = vdupq_n_u32(__builtin_bswap32(Bits(-s1)));
    uint32_t i = 0;
    for (; i + 4 <= samples; i += 4)
      vst1q_u8(data + 4 * i, vreinterpretq_u8_u32(fill));
    for (; i < samples; ++i)
      StoreBe(data + 4 * i, -s1);
  } else {
    alignas(16) uint8_t kept[4 * kMaxSamples];
    std::memcpy(kept, data, 4 * samples);
    uint32_t i = 0;
    for (; i + 2 <= samples; i += 2) {  // two at a time: the past values change places without being moved
      const float a = LoadBe(kept + 4 * i), b = LoadBe(kept + 4 * i + 4);
      s2 = step(a, x1, x2, s1, s2);
      StoreBe(data + 4 * i, -s2);
      s1 = step(b, a, x1, s2, s1);
      StoreBe(data + 4 * i + 4, -s1);
      x2 = a;
      x1 = b;
    }
    if (i < samples) {
      const float x = LoadBe(kept + 4 * i), s = step(x, x1, x2, s1, s2);
      x2 = x1;
      x1 = x;
      s2 = s1;
      s1 = s;
      StoreBe(data + 4 * i, -s);
    }
    if (s1 != s1) {
      std::memcpy(data, kept, 4 * samples);
      return false;
    }
  }
  StoreBe(f.x + older, Flushed(x2));
  StoreBe(f.x + newer, Flushed(x1));
  StoreBe(f.y + older, -s2);
  StoreBe(f.y + newer, -s1);
  return true;
}

// The channels of one moment: two, four or six floats.
struct Two {
  static constexpr uint32_t kCount = 2;
  float32x2_t v;
  FC4_INLINE static Two Load(const uint8_t* p) { return {vreinterpret_f32_u8(vrev32_u8(vld1_u8(p)))}; }
  FC4_INLINE static Two LoadReversed(const uint8_t* p) { return {vreinterpret_f32_u8(vrev64_u8(vld1_u8(p)))}; }
  FC4_INLINE void Store(uint8_t* p) const { vst1_u8(p, vrev32_u8(vreinterpret_u8_f32(v))); }
  FC4_INLINE void StoreReversed(uint8_t* p) const { vst1_u8(p, vrev64_u8(vreinterpret_u8_f32(v))); }
  FC4_INLINE Two Plus(float c) const { return {vadd_f32(v, vdup_n_f32(c))}; }
  FC4_INLINE Two Times(float c) const { return {vmul_f32(v, vdup_n_f32(c))}; }
  FC4_INLINE Two PlusProduct(Two a, float b) const { return {vfma_f32(v, a.v, vdup_n_f32(b))}; }
  FC4_INLINE Two MinusProduct(Two a, float b) const { return {vfms_f32(v, a.v, vdup_n_f32(b))}; }
  using Mask = uint32x2_t;
  FC4_INLINE static Mask None() { return vdup_n_u32(0); }
  FC4_INLINE Mask OrZero(Mask m) const { return vorr_u32(m, vceqz_f32(v)); }
  FC4_INLINE static bool Any(Mask m) { return vget_lane_u64(vreinterpret_u64_u32(m), 0) != 0; }
  FC4_INLINE bool Same(Two o) const { return !Any(veor_u32(vreinterpret_u32_f32(v), vreinterpret_u32_f32(o.v))); }
  FC4_INLINE bool HasNan() const { return Any(vmvn_u32(vceq_f32(v, v))); }
};
struct Four {
  static constexpr uint32_t kCount = 4;
  float32x4_t v;
  FC4_INLINE static Four Load(const uint8_t* p) { return {vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(p)))}; }
  FC4_INLINE static Four LoadReversed(const uint8_t* p) {
    const uint8x16_t t = vrev64q_u8(vld1q_u8(p));
    return {vreinterpretq_f32_u8(vextq_u8(t, t, 8))};
  }
  FC4_INLINE void Store(uint8_t* p) const { vst1q_u8(p, vrev32q_u8(vreinterpretq_u8_f32(v))); }
  FC4_INLINE void StoreReversed(uint8_t* p) const {
    const uint8x16_t t = vrev64q_u8(vreinterpretq_u8_f32(v));
    vst1q_u8(p, vextq_u8(t, t, 8));
  }
  FC4_INLINE Four Plus(float c) const { return {vaddq_f32(v, vdupq_n_f32(c))}; }
  FC4_INLINE Four Times(float c) const { return {vmulq_f32(v, vdupq_n_f32(c))}; }
  FC4_INLINE Four PlusProduct(Four a, float b) const { return {vfmaq_f32(v, a.v, vdupq_n_f32(b))}; }
  FC4_INLINE Four MinusProduct(Four a, float b) const { return {vfmsq_f32(v, a.v, vdupq_n_f32(b))}; }
  using Mask = uint32x4_t;
  FC4_INLINE static Mask None() { return vdupq_n_u32(0); }
  FC4_INLINE Mask OrZero(Mask m) const { return vorrq_u32(m, vceqzq_f32(v)); }
  FC4_INLINE static bool Any(Mask m) { return vmaxvq_u32(m) != 0; }
  FC4_INLINE bool Same(Four o) const { return !Any(veorq_u32(vreinterpretq_u32_f32(v), vreinterpretq_u32_f32(o.v))); }
  FC4_INLINE bool HasNan() const { return Any(vmvnq_u32(vceqq_f32(v, v))); }
};
struct Six {
  static constexpr uint32_t kCount = 6;
  Four a;
  Two b;
  FC4_INLINE static Six Load(const uint8_t* p) { return {Four::Load(p), Two::Load(p + 16)}; }
  FC4_INLINE static Six LoadReversed(const uint8_t* p) { return {Four::LoadReversed(p + 8), Two::LoadReversed(p)}; }
  FC4_INLINE void Store(uint8_t* p) const { a.Store(p), b.Store(p + 16); }
  FC4_INLINE void StoreReversed(uint8_t* p) const { a.StoreReversed(p + 8), b.StoreReversed(p); }
  FC4_INLINE Six Plus(float c) const { return {a.Plus(c), b.Plus(c)}; }
  FC4_INLINE Six Times(float c) const { return {a.Times(c), b.Times(c)}; }
  FC4_INLINE Six PlusProduct(Six x, float c) const { return {a.PlusProduct(x.a, c), b.PlusProduct(x.b, c)}; }
  FC4_INLINE Six MinusProduct(Six x, float c) const { return {a.MinusProduct(x.a, c), b.MinusProduct(x.b, c)}; }
  struct Mask {
    Four::Mask a;
    Two::Mask b;
  };
  FC4_INLINE static Mask None() { return {Four::None(), Two::None()}; }
  FC4_INLINE Mask OrZero(Mask m) const { return {a.OrZero(m.a), b.OrZero(m.b)}; }
  FC4_INLINE static bool Any(Mask m) { return Four::Any(m.a) || Two::Any(m.b); }
  FC4_INLINE bool Same(Six o) const { return a.Same(o.a) && b.Same(o.b); }
  FC4_INLINE bool HasNan() const { return a.HasNan() || b.HasNan(); }
};

// All channels of an interleaved buffer. False: the buffer is as it was, nothing else written.
template <typename V>
bool FilterAll(const Biquad& f, uint8_t* data, uint32_t moments) {
  constexpr uint32_t kBytes = 4 * V::kCount;
  constexpr uint32_t kOlder = 24 - kBytes, kNewer = 48 - kBytes;
  V x2 = V::LoadReversed(f.x + kOlder), x1 = V::LoadReversed(f.x + kNewer);
  V y2 = V::LoadReversed(f.y + kOlder), y1 = V::LoadReversed(f.y + kNewer);
  const float a1 = f.a1, na2 = -f.a2, b0 = f.b0, b1 = f.b1, b2 = f.b2;
  const auto step = [&](V x, V x1, V x2, V y1, V y2) __attribute__((always_inline)) {
    return y2.Times(na2).PlusProduct(x2, b2).PlusProduct(x1, b1).MinusProduct(y1, a1).PlusProduct(x, b0);
  };
  const uint32_t bytes = moments * kBytes;
  if (x1.Same(x2) && y1.Same(y2) && !y1.HasNan()) {
    const V silence = x1.Times(0.0f).Plus(kTiny);
    if (x1.Same(silence) && step(silence, x1, x2, y1, y2).Same(y1) && AllZero(data, bytes / 4)) {
      for (uint32_t i = 0; i < bytes; i += kBytes)
        y1.Store(data + i);
      return true;
    }
  }
  alignas(16) uint8_t kept[4 * kMaxSamples];
  std::memcpy(kept, data, bytes);
  auto zero = V::None();
  uint32_t i = 0;
  for (; i + 2 * kBytes <= bytes; i += 2 * kBytes) {  // two at a time, as above
    const V a = V::Load(kept + i).Plus(kTiny);
    zero = a.OrZero(zero);
    y2 = step(a, x1, x2, y1, y2);
    y2.Store(data + i);
    const V b = V::Load(kept + i + kBytes).Plus(kTiny);
    zero = b.OrZero(zero);
    y1 = step(b, a, x1, y2, y1);
    y1.Store(data + i + kBytes);
    x2 = a;
    x1 = b;
  }
  if (i < bytes) {
    const V x = V::Load(kept + i).Plus(kTiny);
    zero = x.OrZero(zero);
    const V y = step(x, x1, x2, y1, y2);
    x2 = x1;
    x1 = x;
    y2 = y1;
    y1 = y;
    y.Store(data + i);
  }
  if (V::Any(zero) || y1.HasNan()) {
    std::memcpy(data, kept, bytes);
    return false;
  }
  x2.StoreReversed(f.x + kOlder);
  x1.StoreReversed(f.x + kNewer);
  y2.StoreReversed(f.y + kOlder);
  y1.StoreReversed(f.y + kNewer);
  return true;
}

struct Samples {  // the game's description of a buffer: + 1 channels (a byte), + 8 moments, + 12 the samples
  uint32_t channels, moments, at;
};
FC4_INLINE Samples ReadSamples(uint8_t* base, uint32_t at) {
  return {Load8(base, at + 1), Load32(base, at + 8), Load32(base, at + 12)};
}
FC4_INLINE bool Handled(PPCContext& ctx, uint8_t* base) {
  return Load32(base, ctx.r4.u32) == kBiquadVtable && Load32(base, Load32(base, ctx.r3.u32) + 0x68) == kIsInterleaved;
}

// r3: the effect, r4: its filter, r5: the buffer. False: nothing written.
bool FilterEffect(PPCContext& ctx, uint8_t* base) {
  const Samples s = ReadSamples(base, ctx.r5.u32);
  const uint32_t filter = ctx.r4.u32;
  if (!Handled(ctx, base) || Load32(base, ctx.r3.u32 + 0x44) == 0 || s.moments == 0 || s.moments > kMaxSamples ||
      s.moments * s.channels > kMaxSamples)
    return false;
  const Biquad f = ReadBiquad(base, filter);
  uint8_t* const data = At<uint8_t>(base, s.at);
  bool done = false;
  if (s.channels == 1) {
    done = FilterOne(f, data, s.moments, 0);
  } else if (Load32(base, filter + 28) == s.channels && __builtin_fabsf(f.b0) >= 0x1p-126f) {
    if (s.channels == 2)
      done = FilterAll<Two>(f, data, s.moments);
    else if (s.channels == 4)
      done = FilterAll<Four>(f, data, s.moments);
    else if (s.channels == 6)
      done = FilterAll<Six>(f, data, s.moments);
  }
  if (done) {
    rex::memory::MarkStoreCards(s.at, 4 * s.moments * s.channels);
    MarkState(f);
  }
  return done;
}
void Native839134C8(PPCContext& ctx, uint8_t* base) {
  if (!FilterEffect(ctx, base))
    __imp__sub_839134C8(ctx, base);
}

// r3: the filter, r4: the buffer (+ 0 the samples, + 8 their count), r5: the channel whose past values to use.
void Native838EFFF0(PPCContext& ctx, uint8_t* base) {
  const uint32_t at = Load32(base, ctx.r4.u32), samples = Load32(base, ctx.r4.u32 + 8);
  const Biquad f = ReadBiquad(base, ctx.r3.u32);
  if (!FilterOne(f, At<uint8_t>(base, at), samples, ctx.r5.u32))
    return __imp__sub_838EFFF0(ctx, base);
  rex::memory::MarkStoreCards(at, 4 * samples);
  MarkState(f);
}

// r3: the effect, r4: its filter, r5: the buffer.
void Native83913698(PPCContext& ctx, uint8_t* base) {
  const Samples s = ReadSamples(base, ctx.r5.u32);
  const uint32_t filter = ctx.r4.u32;
  if (!Handled(ctx, base) || Load32(base, filter + 20) != 3 || s.moments < 2 || s.channels > 6)
    return __imp__sub_83913698(ctx, base);
  const uint32_t interleaved = Load32(base, ctx.r3.u32 + 0x44);
  const uint32_t x_at = Load32(base, filter + 4), y_at = Load32(base, filter + 8);
  uint8_t* const x = At<uint8_t>(base, x_at);
  uint8_t* const y = At<uint8_t>(base, y_at);
  const uint8_t* const data = At<const uint8_t>(base, s.at);
  for (uint32_t c = 0; c < s.channels; ++c) {
    const uint8_t* const last =
        data + 4 * size_t(interleaved ? (s.moments - 1) * s.channels + c : s.moments * (c + 1) - 1);
    const uint8_t* const before = last - 4 * (interleaved ? s.channels : 1);
    std::memcpy(x + 20 - 4 * c, before, 4);
    std::memcpy(x + 44 - 4 * c, last, 4);
    std::memcpy(y + 20 - 4 * c, before, 4);
    std::memcpy(y + 44 - 4 * c, last, 4);
  }
  rex::memory::MarkStoreCards(x_at, kStateBytes);
  rex::memory::MarkStoreCards(y_at, kStateBytes);
}

// ---- The reverb (sub_83915FE0) ----

FC4_INLINE void Transpose(float32x4_t& a, float32x4_t& b, float32x4_t& c, float32x4_t& d) {
  const float64x2_t p = vreinterpretq_f64_f32(vtrn1q_f32(a, b)), q = vreinterpretq_f64_f32(vtrn2q_f32(a, b));
  const float64x2_t r = vreinterpretq_f64_f32(vtrn1q_f32(c, d)), s = vreinterpretq_f64_f32(vtrn2q_f32(c, d));
  a = vreinterpretq_f32_f64(vtrn1q_f64(p, r));
  b = vreinterpretq_f32_f64(vtrn1q_f64(q, s));
  c = vreinterpretq_f32_f64(vtrn2q_f64(p, r));
  d = vreinterpretq_f32_f64(vtrn2q_f64(q, s));
}
FC4_INLINE float32x4_t Load4(const uint8_t* p) { return Four::Load(p).v; }
FC4_INLINE void Store4(uint8_t* p, float32x4_t v) { Four{v}.Store(p); }

// A delay line: 'read' is 0 to size - 1, 'write' 1 to size (size: the next one goes to 0).
struct Ring {
  uint8_t* p;
  uint32_t at, size, read, write, first_read, first_write;
  // Where the ring's four words are, from the object that holds them: the samples' address + 0, size + 8, read + 0x20,
  // write + 0x24.
  FC4_INLINE static Ring Read(uint8_t* base, uint32_t object) {
    Ring r;
    r.at = Load32(base, object);
    r.p = At<uint8_t>(base, r.at);
    r.size = Load32(base, object + 8);
    r.read = r.first_read = Load32(base, object + 0x20);
    r.write = Load32(base, object + 0x24);
    r.first_write = r.To();
    return r;
  }
  FC4_INLINE uint32_t To() const { return write == size ? 0 : write; }
  FC4_INLINE uint32_t After(uint32_t place) const { return place + 1 == size ? 0 : place + 1; }
  // Four samples from 'from' and four to 'to' do not touch each other or the ring's end.
  FC4_INLINE bool FourApart(uint32_t from, uint32_t to) const {
    return from + 4 <= size && to + 4 <= size && (to >= from + 4 || from >= to + 4);
  }
  void Mark(uint32_t from, uint32_t samples) const {
    if (from >= size)
      return;
    const uint32_t up = samples < size - from ? samples : size - from;
    rex::memory::MarkStoreCards(at + 4 * from, 4 * up);
    if (up < samples)
      rex::memory::MarkStoreCards(at, 4 * (samples - up < size ? samples - up : size));
  }
  void Write(uint8_t* base, uint32_t object, uint32_t samples, bool at_read) const {
    Store32(base, object + 0x20, read);
    Store32(base, object + 0x24, write);
    Mark(first_write, samples);
    if (at_read)
      Mark(first_read, samples);
  }
};

constexpr uint32_t kMaxReverb = kMaxSamples / 4;

// The delay before the reverb: in -> x.
FC4_INLINE void Predelay(Ring& r, const uint8_t* in, float* x, uint32_t samples) {
  for (uint32_t i = 0; i < samples;) {
    const uint32_t from = r.After(r.read), to = r.To();
    if (i + 4 <= samples && r.FourApart(from, to)) {
      vst1q_u8(r.p + 4 * to, vld1q_u8(in + 4 * i));
      vst1q_f32(x + i, Load4(r.p + 4 * from));
      r.read = from + 3;
      r.write = to + 4;
      i += 4;
    } else {
      std::memcpy(r.p + 4 * size_t(to), in + 4 * i, 4);
      x[i] = LoadBe(r.p + 4 * size_t(from));
      r.read = from;
      r.write = to + 1;
      ++i;
    }
  }
}
// A comb filter, the result plus the sample itself.
FC4_INLINE void Comb(Ring& r, float g, float* x, uint32_t samples) {
  for (uint32_t i = 0; i < samples;) {
    const uint32_t from = r.read, to = r.To();
    if (i + 4 <= samples && r.FourApart(from, to)) {
      const float32x4_t v = vld1q_f32(x + i), old = Load4(r.p + 4 * from);
      Store4(r.p + 4 * to, vaddq_f32(vmulq_n_f32(old, g), v));
      vst1q_f32(x + i, vaddq_f32(old, v));
      r.read = from + 4 == r.size ? 0 : from + 4;
      r.write = to + 4;
      i += 4;
    } else {
      StoreBe(r.p + 4 * size_t(to), LoadBe(r.p + 4 * size_t(from)) * g + x[i]);
      x[i] = LoadBe(r.p + 4 * size_t(from)) + x[i];
      r.read = r.After(from);
      r.write = to + 1;
      ++i;
    }
  }
}
FC4_INLINE void AllPass(Ring& r, float g, float* x, uint32_t samples) {
  for (uint32_t i = 0; i < samples;) {
    const uint32_t from = r.read, to = r.To();
    if (i + 4 <= samples && r.FourApart(from, to)) {
      const float32x4_t v = vld1q_f32(x + i), old = Load4(r.p + 4 * from);
      const float32x4_t out = vsubq_f32(old, vmulq_n_f32(v, g));
      Store4(r.p + 4 * to, vaddq_f32(vmulq_n_f32(old, g), v));
      Store4(r.p + 4 * from, out);
      vst1q_f32(x + i, out);
      r.read = from + 4 == r.size ? 0 : from + 4;
      r.write = to + 4;
      i += 4;
    } else {
      const float v = x[i], old = LoadBe(r.p + 4 * size_t(from)), out = old - g * v;
      StoreBe(r.p + 4 * size_t(to), old * g + v);
      StoreBe(r.p + 4 * size_t(from), out);
      x[i] = out;
      r.read = r.After(from);
      r.write = to + 1;
      ++i;
    }
  }
}

// Four delay lines that feed each other through a matrix, a one-pole low pass in each; their taps are the four results.
FC4_INLINE void Network(uint8_t* base, uint32_t reverb, float wet, const float* x, uint8_t* out, uint32_t samples) {
  Ring line[4];
  for (uint32_t k = 0; k < 4; ++k)
    line[k] = Ring::Read(base, reverb + 48 * k);
  uint8_t* const own = At<uint8_t>(base, reverb);
  const float32x4_t in_gain = Load4(own + 0xC0), m0 = Load4(own + 0xF0), m1 = Load4(own + 0x100),
                    m2 = Load4(own + 0x110), m3 = Load4(own + 0x120), feedback = Load4(own + 0x144),
                    pass = Load4(own + 0x154);
  float32x4_t low = Load4(own + 0x164);
  float tap_gain[4], tap[4] = {}, stop[4];
  for (uint32_t k = 0; k < 4; ++k) {
    tap_gain[k] = LoadBe(own + 0xD0 + 4 * k);
    stop[k] = float(1.0 - double(LoadBe(own + 0x154 + 4 * k)));
  }
  const float32x4_t keep = vld1q_f32(stop);
  const float dry = float(1.0 - double(wet));
  // One moment: the lines' samples (a lane each) and the input; returns what goes into the lines.
  const auto step = [&](float32x4_t v, float in) __attribute__((always_inline)) {
    float32x4_t s = vaddq_f32(vmulq_laneq_f32(m0, v, 0), vmulq_n_f32(in_gain, in));
    s = vaddq_f32(s, vmulq_laneq_f32(m1, v, 1));
    s = vaddq_f32(s, vmulq_laneq_f32(m2, v, 2));
    s = vaddq_f32(s, vmulq_laneq_f32(m3, v, 3));
    low = vaddq_f32(vmulq_f32(keep, low), vmulq_f32(pass, s));
    return vmulq_f32(low, feedback);
  };
  for (uint32_t i = 0; i < samples;) {
    bool four = i + 4 <= samples;
    for (uint32_t k = 0; four && k < 4; ++k) {
      const Ring& r = line[k];
      const uint32_t held = r.write >= r.read ? r.write - r.read : r.write - r.read + r.size;
      four = r.size - held >= 2 && r.FourApart(r.read, r.To());
    }
    if (four) {
      float32x4_t v[4], t[4];
      for (uint32_t k = 0; k < 4; ++k) {
        v[k] = Load4(line[k].p + 4 * line[k].read);
        t[k] = vmulq_n_f32(v[k], tap_gain[k]);
        tap[k] = vgetq_lane_f32(t[k], 3);
      }
      const float32x4_t sum = vaddq_f32(vaddq_f32(vaddq_f32(vaddq_f32(t[0], vdupq_n_f32(0.0f)), t[1]), t[2]), t[3]);
      const float32x4_t all = vmulq_n_f32(sum, dry);
      for (uint32_t k = 0; k < 4; ++k)
        Store4(out + 4 * (i + k * samples), vaddq_f32(vmulq_n_f32(t[k], wet), all));
      Transpose(v[0], v[1], v[2], v[3]);
      for (uint32_t j = 0; j < 4; ++j)
        v[j] = step(v[j], x[i + j]);
      Transpose(v[0], v[1], v[2], v[3]);
      for (uint32_t k = 0; k < 4; ++k) {
        Ring& r = line[k];
        const uint32_t to = r.To();
        Store4(r.p + 4 * to, v[k]);
        r.read = r.read + 4 == r.size ? 0 : r.read + 4;
        r.write = to + 4;
      }
      i += 4;
    } else {
      float v[4];
      for (uint32_t k = 0; k < 4; ++k) {
        Ring& r = line[k];
        v[k] = LoadBe(r.p + 4 * size_t(r.read));
        const uint32_t held = r.write >= r.read ? r.write - r.read : r.write - r.read + r.size;
        if (r.size - held < 2)  // full: the reader is pushed on
          r.read = r.After(r.read);
        tap[k] = v[k] * tap_gain[k];
      }
      const float all = dry * (((tap[0] + 0.0f) + tap[1]) + tap[2] + tap[3]);
      for (uint32_t k = 0; k < 4; ++k)
        StoreBe(out + 4 * (i + k * samples), tap[k] * wet + all);
      vst1q_f32(v, step(vld1q_f32(v), x[i]));
      for (uint32_t k = 0; k < 4; ++k) {
        Ring& r = line[k];
        const uint32_t to = r.To();
        StoreBe(r.p + 4 * size_t(to), v[k]);
        r.read = r.After(r.read);
        r.write = to + 1;
      }
      ++i;
    }
  }
  for (uint32_t k = 0; k < 4; ++k) {
    line[k].Write(base, reverb + 48 * k, samples, false);
    StoreBe(own + 0x130 + 4 * k, tap[k]);
  }
  Store4(own + 0x164, low);
}

// Four one-channel filters of their own, each over its own run of samples in 'data'. False: nothing written.
bool FilterFour(const Biquad* f, uint8_t* data, uint32_t samples) {
  constexpr uint32_t kOlder = 20, kNewer = 44;
  alignas(16) float word[9][4];
  for (uint32_t k = 0; k < 4; ++k) {
    const float w[9] = {LoadBe(f[k].x + kOlder), LoadBe(f[k].x + kNewer), -LoadBe(f[k].y + kOlder),
                        -LoadBe(f[k].y + kNewer), -f[k].a1, -f[k].a2, f[k].b0, f[k].b1, f[k].b2};
    for (uint32_t i = 0; i < 9; ++i)
      word[i][k] = w[i];
  }
  float32x4_t x2 = vld1q_f32(word[0]), x1 = vld1q_f32(word[1]), s2 = vld1q_f32(word[2]), s1 = vld1q_f32(word[3]);
  const float32x4_t na1 = vld1q_f32(word[4]), na2 = vld1q_f32(word[5]), b0 = vld1q_f32(word[6]), b1 = vld1q_f32(word[7]),
                    b2 = vld1q_f32(word[8]), tiny = vdupq_n_f32(kTiny);
  // As in FilterOne.
  const auto step = [&](float32x4_t x, float32x4_t x1, float32x4_t x2, float32x4_t s1, float32x4_t s2)
      __attribute__((always_inline)) {
    const float32x4_t m = vfmaq_f32(vfmaq_f32(vfmaq_f32(tiny, x, b0), x2, b2), x1, b1);
    return vfmaq_f32(vfmaq_f32(vnegq_f32(m), s2, na2), s1, na1);
  };
  alignas(16) uint8_t kept[4 * kMaxSamples];
  std::memcpy(kept, data, 16 * samples);
  const uint32_t run = 4 * samples;
  uint32_t i = 0;
  for (; i + 4 <= samples; i += 4) {
    const uint8_t* const from = kept + 4 * i;
    uint8_t* const to = data + 4 * i;
    float32x4_t a = Load4(from), b = Load4(from + run), c = Load4(from + 2 * run), d = Load4(from + 3 * run);
    Transpose(a, b, c, d);
    s2 = step(a, x1, x2, s1, s2);
    float32x4_t o0 = vnegq_f32(s2);
    s1 = step(b, a, x1, s2, s1);
    float32x4_t o1 = vnegq_f32(s1);
    s2 = step(c, b, a, s1, s2);
    float32x4_t o2 = vnegq_f32(s2);
    s1 = step(d, c, b, s2, s1);
    float32x4_t o3 = vnegq_f32(s1);
    x2 = c;
    x1 = d;
    Transpose(o0, o1, o2, o3);
    Store4(to, o0);
    Store4(to + run, o1);
    Store4(to + 2 * run, o2);
    Store4(to + 3 * run, o3);
  }
  for (; i < samples; ++i) {
    float now[4];
    for (uint32_t k = 0; k < 4; ++k)
      now[k] = LoadBe(kept + 4 * i + k * run);
    const float32x4_t x = vld1q_f32(now), s = step(x, x1, x2, s1, s2);
    x2 = x1;
    x1 = x;
    s2 = s1;
    s1 = s;
    vst1q_f32(now, vnegq_f32(s));
    for (uint32_t k = 0; k < 4; ++k)
      StoreBe(data + 4 * i + k * run, now[k]);
  }
  if (Four{s1}.HasNan()) {
    std::memcpy(data, kept, 16 * samples);
    return false;
  }
  vst1q_f32(word[0], x2);
  vst1q_f32(word[1], x1);
  vst1q_f32(word[2], vnegq_f32(s2));
  vst1q_f32(word[3], vnegq_f32(s1));
  for (uint32_t k = 0; k < 4; ++k) {
    StoreBe(f[k].x + kOlder, Flushed(word[0][k]));
    StoreBe(f[k].x + kNewer, Flushed(word[1][k]));
    StoreBe(f[k].y + kOlder, word[2][k]);
    StoreBe(f[k].y + kNewer, word[3][k]);
    MarkState(f[k]);
  }
  return true;
}

constexpr uint32_t kReverbFilters = 0x300, kReverbFilterBytes = 0x280, kReverbOut = 0x284, kReverbBytes = 0xD00;

bool ReverbHandled(PPCContext& ctx, uint8_t* base) {
  const uint32_t effect = ctx.r3.u32, reverb = ctx.r4.u32, samples = Load32(base, effect + 0x11C);
  if (samples == 0 || samples > kMaxReverb || !(LoadFloat(base, ctx.r5.u32 + 0x14) > -95.0f))
    return false;
  for (uint32_t k = 0; k < 4; ++k)
    if (Load32(base, reverb + kReverbFilters + kReverbFilterBytes * k) != kBiquadVtable)
      return false;
  return true;
}

// r3: the effect (+ 0x11C samples a call, + 0x120 its input), r4: the reverb, r5: its settings. Returns 0.
void Native83915FE0(PPCContext& ctx, uint8_t* base) {
  if (!ReverbHandled(ctx, base))
    return __imp__sub_83915FE0(ctx, base);
  const uint32_t effect = ctx.r3.u32, reverb = ctx.r4.u32, settings = ctx.r5.u32;
  const uint32_t samples = Load32(base, effect + 0x11C);
  // The settings become gains and delays as before: the recompiled function for no samples does that and no more. (Only
  // this thread uses the count: it wrote it just before the call.)
  Store32(base, effect + 0x11C, 0);
  __imp__sub_83915FE0(ctx, base);
  Store32(base, effect + 0x11C, samples);
  if (Load32(base, reverb + kReverbOut + 0x14)) {
    ctx.r3.u64 = reverb + kReverbOut;
    ctx.r4.u64 = 4 * samples;
    __imp__sub_838E7D70(ctx, base);  // room for the results
  } else {
    Store32(base, reverb + kReverbOut + 8, 4 * samples);
  }

  const uint32_t out_at = Load32(base, reverb + kReverbOut);
  uint8_t* const out = At<uint8_t>(base, out_at);
  alignas(16) float x[kMaxReverb];
  Ring before = Ring::Read(base, reverb + 0x174);
  Predelay(before, At<const uint8_t>(base, Load32(base, effect + 0x120)), x, samples);
  before.Write(base, reverb + 0x174, samples, false);
  Ring comb = Ring::Read(base, reverb + 0x250);
  Comb(comb, LoadFloat(base, reverb + 0x280), x, samples);
  comb.Write(base, reverb + 0x250, samples, false);
  for (const uint32_t at : {reverb + 0x1A8, reverb + 0x1E0, reverb + 0x218}) {
    Ring r = Ring::Read(base, at);
    AllPass(r, LoadFloat(base, at + 0x30), x, samples);
    r.Write(base, at, samples, true);
  }
  Network(base, reverb, LoadFloat(base, settings + 0x30), x, out, samples);

  Biquad f[4];
  for (uint32_t k = 0; k < 4; ++k)
    f[k] = ReadBiquad(base, reverb + kReverbFilters + kReverbFilterBytes * k);
  if (!FilterFour(f, out, samples)) {
    const uint32_t stack = ctx.r1.u32;
    ctx.r1.u64 = stack - 0x90;
    for (uint32_t k = 0; k < 4; ++k) {
      Store32(base, stack - 0x20, out_at + 4 * samples * k);
      Store32(base, stack - 0x18, samples);
      ctx.r3.u64 = reverb + kReverbFilters + kReverbFilterBytes * k;
      ctx.r4.u64 = stack - 0x20;
      ctx.r5.u64 = 0;
      __imp__sub_838EFFF0(ctx, base);
    }
    ctx.r1.u64 = stack;
  }
  const float gain = LoadFloat(base, settings + 0x14);
  if (gain != 0.0f) {
    ctx.f1.f64 = 10.0;
    ctx.f2.f64 = double(gain / 20.0f);
    __imp__sub_838F1DA8(ctx, base);  // pow
    const double by = ctx.f1.f64;
    const uint32_t count = Load32(base, reverb + kReverbOut + 8);
    uint32_t i = 0;
    if (double(float(by)) == by)
      for (; i + 4 <= count; i += 4)
        Store4(out + 4 * i, vmulq_n_f32(Load4(out + 4 * i), float(by)));
    for (; i < count; ++i)
      StoreBe(out + 4 * i, float(double(LoadBe(out + 4 * i)) * by));
  }
  rex::memory::MarkStoreCards(out_at, 16 * samples);
  ctx.r3.u64 = 0;
}
// ---- The limiter (sub_838FBDC0) ----

constexpr uint32_t kMaxLimited = 1024;

bool LimiterHandled(PPCContext& ctx, uint8_t* base) {
  const uint32_t moments = Load32(base, ctx.r4.u32 + 8);
  return Load32(base, ctx.r3.u32 + 0x14) == 0 && Load32(base, ctx.r3.u32 + 0x214) == 1 && moments != 0 &&
         moments <= kMaxLimited;
}

// The level of each moment: the loudest channel's.
FC4_INLINE void Loudest(const uint8_t* data, uint32_t channels, uint32_t moments, float* level) {
  // The game's choice: keep the level so far where level - |x| >= 0 (so not where either is a NaN).
  const auto louder = [](float32x4_t so_far, float32x4_t x) __attribute__((always_inline)) {
    const float32x4_t a = vabsq_f32(x);
    return vbslq_f32(vcgezq_f32(vsubq_f32(so_far, a)), so_far, a);
  };
  uint32_t i = 0;
  for (; i + 4 <= moments; i += 4) {
    float32x4_t v = vdupq_n_f32(0.0f);
    for (uint32_t c = 0; c < channels; ++c)
      v = louder(v, Load4(data + 4 * (size_t(c) * moments + i)));
    vst1q_f32(level + i, v);
  }
  for (; i < moments; ++i) {
    float32x4_t v = vdupq_n_f32(0.0f);
    for (uint32_t c = 0; c < channels; ++c)
      v = louder(v, vdupq_n_f32(LoadBe(data + 4 * (size_t(c) * moments + i))));
    level[i] = vgetq_lane_f32(v, 0);
  }
}

// r3: the limiter, r4: the buffer (channel after channel). Returns the result of preparing the channels.
void Native838FBDC0(PPCContext& ctx, uint8_t* base) {
  if (!LimiterHandled(ctx, base))  // changed settings, or the other way to follow the level
    return __imp__sub_838FBDC0(ctx, base);
  const uint32_t limiter = ctx.r3.u32, stack = ctx.r1.u32;
  const Samples s = ReadSamples(base, ctx.r4.u32);
  uint8_t* const own = At<uint8_t>(base, limiter);
  ctx.r1.u64 = stack - 0x120;
  rex::ppc::CallGuest(rex::runtime::ResolveIndirectFunction(Load32(base, Load32(base, limiter) + 0x70)), ctx, base);
  if (ctx.r3.u32 == 0) {  // switched off
    ctx.r1.u64 = stack;
    ctx.r3.u64 = 0;
    return;
  }
  ctx.r3.u64 = limiter;
  ctx.r4.u64 = s.channels;
  __imp__sub_838F2858(ctx, base);
  const uint64_t result = ctx.r3.u64;
  if (ctx.r3.s32 < 0) {
    ctx.r1.u64 = stack;
    return;
  }

  const float threshold = LoadBe(own + 0x1E8);
  const double power = -double(LoadBe(own + 0x1F0));
  ctx.f1.f64 = double((1.0f / LoadBe(own + 0x1F4)) * -2.2f);
  __imp__sub_83FBC8F0(ctx, base);  // exp
  const float hold = float(ctx.f1.f64), fresh = float(1.0 - double(hold));
  ctx.f1.f64 = double(threshold);
  ctx.f2.f64 = power;
  __imp__sub_838F1DA8(ctx, base);  // pow
  const double at_threshold = double(float(1.0 / ctx.f1.f64));

  const uint32_t moments = s.moments;
  uint8_t* const data = At<uint8_t>(base, s.at);
  float gain[kMaxLimited];  // first each moment's level, then what it is multiplied by
  Loudest(data, Load32(base, limiter + 0x1C), moments, gain);

  const bool adapts = Load32(base, limiter + 0x1E4) != 0;
  const float slow = LoadBe(own + 0x5C), least = LoadBe(own + 0x64), most = LoadBe(own + 0x68),
              share = LoadBe(own + 0x6C), volume = LoadBe(own + 0x1EC), rest = float(1.0 - double(share));
  float smooth = LoadBe(own + 0x90), level = LoadBe(own + 0x1F8), rise = LoadBe(own + 0x60);
  uint32_t rising = Load32(base, limiter + 0x70);
  for (uint32_t i = 0; i < moments; ++i) {
    float now = gain[i];
    if (level > now)
      now = level * hold + now * fresh;
    level = now;
    float wanted = 1.0f;
    if (now > threshold) {
      ctx.f1.f64 = double(now);
      ctx.f2.f64 = power;
      __imp__sub_838F1DA8(ctx, base);
      wanted = float(ctx.f1.f64 * at_threshold);
    }
    const float change = float(double(wanted) - double(smooth));
    if (adapts) {
      if (change < 0.0f) {
        if (rising) {
          rising = 0;
          rise = rest * rise + (double(__builtin_fabsf(change)) > 0.01 ? most : least) * share;
        }
      } else {
        if (!rising && double(__builtin_fabsf(change)) < 0.01)
          rise = rest * rise + least * share;
        rising = 1;
      }
      if (rise < least)
        rise = least;
      else if (rise > most)
        rise = most;
    }
    smooth = float(double((change >= 0.0f ? rise : slow) * change) + double(smooth));
    gain[i] = smooth * volume;
  }
  StoreBe(own + 0x1F8, level);
  StoreBe(own + 0x8C, level);
  if (adapts) {
    StoreBe(own + 0x60, rise);
    Store32(base, limiter + 0x70, rising);
  }

  // Each channel comes out of its delay line, so that the gain falls before the peak arrives.
  for (uint32_t c = 0; c < s.channels; ++c) {
    const uint32_t object = limiter + 0xC0 + 48 * c;
    uint8_t* const samples = data + 4 * size_t(c) * moments;
    Ring r = Ring::Read(base, object);
    for (uint32_t i = 0; i < moments;) {
      const uint32_t from = r.After(r.read), to = r.To();
      if (i + 4 <= moments && r.FourApart(from, to)) {
        vst1q_u8(r.p + 4 * to, vld1q_u8(samples + 4 * i));
        Store4(samples + 4 * i, vmulq_f32(Load4(r.p + 4 * from), vld1q_f32(gain + i)));
        r.read = from + 3;
        r.write = to + 4;
        i += 4;
      } else {
        std::memcpy(r.p + 4 * size_t(to), samples + 4 * i, 4);
        StoreBe(samples + 4 * i, LoadBe(r.p + 4 * size_t(from)) * gain[i]);
        r.read = from;
        r.write = to + 1;
        ++i;
      }
    }
    r.Write(base, object, moments, false);
  }
  StoreBe(own + 0x90, smooth);
  rex::memory::MarkStoreCards(limiter + 0x60, 0x1A0);
  rex::memory::MarkStoreCards(s.at, 4 * moments * s.channels);
  ctx.r1.u64 = stack;
  ctx.r3.u64 = result;
}
}  // namespace

REX_HOOK_RAW(sub_839134C8) {
  static const Mode mode = ModeOf(0x839134C8);
  if (mode == Mode::kOriginal)
    return __imp__sub_839134C8(ctx, base);
  if (mode == Mode::kVerify) {
    const Samples s = ReadSamples(base, ctx.r5.u32);
    return Compare(0x839134C8, ctx, base,
                   {{s.at, 4 * s.moments * s.channels},
                    {Load32(base, ctx.r4.u32 + 4), kStateBytes},
                    {Load32(base, ctx.r4.u32 + 8), kStateBytes}},
                   kNone, Native839134C8, __imp__sub_839134C8);
  }
  Native839134C8(ctx, base);
}

REX_HOOK_RAW(sub_838EFFF0) {
  static const Mode mode = ModeOf(0x838EFFF0);
  if (mode == Mode::kOriginal)
    return __imp__sub_838EFFF0(ctx, base);
  if (mode == Mode::kVerify)
    return Compare(0x838EFFF0, ctx, base,
                   {{Load32(base, ctx.r4.u32), 4 * Load32(base, ctx.r4.u32 + 8)},
                    {Load32(base, ctx.r3.u32 + 4), kStateBytes},
                    {Load32(base, ctx.r3.u32 + 8), kStateBytes}},
                   kNone, Native838EFFF0, __imp__sub_838EFFF0);
  Native838EFFF0(ctx, base);
}

REX_HOOK_RAW(sub_83913698) {
  static const Mode mode = ModeOf(0x83913698);
  if (mode == Mode::kOriginal)
    return __imp__sub_83913698(ctx, base);
  if (mode == Mode::kVerify)
    return Compare(0x83913698, ctx, base,
                   {{Load32(base, ctx.r4.u32 + 4), kStateBytes}, {Load32(base, ctx.r4.u32 + 8), kStateBytes}}, kNone,
                   Native83913698, __imp__sub_83913698);
  Native83913698(ctx, base);
}

REX_HOOK_RAW(sub_83915FE0) {
  static const Mode mode = ModeOf(0x83915FE0);
  if (mode == Mode::kOriginal)
    return __imp__sub_83915FE0(ctx, base);
  // (The first call makes room for the results, which moves them: compared from the second on.)
  const uint32_t reverb = ctx.r4.u32, out = reverb + kReverbOut, results = 16 * Load32(base, ctx.r3.u32 + 0x11C);
  if (mode == Mode::kVerify && 4 * Load32(base, out + 0xC) >= results) {
    const auto ring = [&](uint32_t object) { return Range{Load32(base, object), 4 * Load32(base, object + 8)}; };
    return Compare(0x83915FE0, ctx, base,
                   {{reverb, kReverbBytes}, {ctx.r5.u32, 0x50}, {Load32(base, out), results}, ring(reverb),
                    ring(reverb + 48), ring(reverb + 96), ring(reverb + 144), ring(reverb + 0x174),
                    ring(reverb + 0x1A8), ring(reverb + 0x1E0), ring(reverb + 0x218), ring(reverb + 0x250)},
                   kR3, Native83915FE0, __imp__sub_83915FE0);
  }
  Native83915FE0(ctx, base);
}

REX_HOOK_RAW(sub_838FBDC0) {
  static const Mode mode = ModeOf(0x838FBDC0);
  if (mode == Mode::kOriginal)
    return __imp__sub_838FBDC0(ctx, base);
  const Samples s = ReadSamples(base, ctx.r4.u32);
  if (mode == Mode::kVerify && LimiterHandled(ctx, base) && s.channels <= 6) {
    const uint32_t limiter = ctx.r3.u32;
    const auto ring = [&](uint32_t c) {
      const uint32_t object = limiter + 0xC0 + 48 * c;
      return c < s.channels ? Range{Load32(base, object), 4 * Load32(base, object + 8)} : Range{limiter, 0};
    };
    return Compare(0x838FBDC0, ctx, base,
                   {{limiter, 0x218}, {s.at, 4 * s.moments * s.channels}, ring(0), ring(1), ring(2), ring(3), ring(4),
                    ring(5)},
                   kR3, Native838FBDC0, __imp__sub_838FBDC0);
  }
  Native838FBDC0(ctx, base);
}
#endif  // __aarch64__
