// Project Gotham Racing 3 (XDK 2.0.2099, title 4D5307D1): natives of the SDK's XAudio library code, slice C3 (19 functions).
//
//   1. The ten vector dispatchers of the unity-rate and 2x-rate sample sources, hand-written (this first part):
//        8242AAA8 8242AC88 8242AEB8 (float 1 / 2 / 6 channels)  8242B200 8242B438 8242B688 (int16 1 / 2 / 6)  8242BA08 (uint8 1)
//        8242BCF8 (float 2x rate 1)  8242BF80 (int16 2x 1)  8242C248 (uint8 2x 1)
//   2. More: 82414DA0 82416CC0 824384E0 8240FEE8 82415200 82416098 82430B10 82432408. Written from what each function
//      does (see the comment above them).
//
// Every native here is EXACT for the inputs it accepts: the same output samples, state words, store-card marks and flush-mode state as
// the recompiled original; for any input outside what it reproduces it returns false before writing anything (the flush mode put
// back as it was found) and the recompiled function runs instead (the dispatchers' scalar path; the others decline nothing).
//
// Form: banjo_hand_natives.h's: template <class S> bool Native(PPCContext&, uint8_t*, S&) (the ones that make guest calls: template
// <class C, class S>, calls as C::sub_X(ctx, base, s) / C::__imp__X(ctx, base, s) then `if (s.Stopped()) return true;`; false =
// declined, nothing written; s.Note before the stores. Kill switches: -DPGR3_SDK_AUDIO_C3_OFF (all) or -DPGR3_SDK_AUDIO_C3_OFF_<ADDRESS>
// (one); all default to on. Include after the generated pch (the macros of the recompiled statements: REX_LOAD_*, REX_RO_*, REX_FMULS,
// REX_FMADDS_KNOWN, ... in scope), inside namespace banjo::hand's file scope as the tree's hot natives are.
#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <rex/ppc/diet_ops.h>

#include <rex/ppc/context.h>
#include <simde/x86/sse2.h>
#include "cpu/banjo_hot_common.h"

// Kill switches: -DPGR3_SDK_AUDIO_C3_OFF turns every native of this header off, -DPGR3_SDK_AUDIO_C3_OFF_<ADDRESS> one of them (the native
// then returns false and the recompiled function runs); all default to on.
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_8242AAA8)
#define PGR3_C3_ON_8242AAA8 0
#else
#define PGR3_C3_ON_8242AAA8 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_8242AC88)
#define PGR3_C3_ON_8242AC88 0
#else
#define PGR3_C3_ON_8242AC88 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_8242AEB8)
#define PGR3_C3_ON_8242AEB8 0
#else
#define PGR3_C3_ON_8242AEB8 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_8242B200)
#define PGR3_C3_ON_8242B200 0
#else
#define PGR3_C3_ON_8242B200 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_8242B438)
#define PGR3_C3_ON_8242B438 0
#else
#define PGR3_C3_ON_8242B438 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_8242B688)
#define PGR3_C3_ON_8242B688 0
#else
#define PGR3_C3_ON_8242B688 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_8242BA08)
#define PGR3_C3_ON_8242BA08 0
#else
#define PGR3_C3_ON_8242BA08 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_8242BCF8)
#define PGR3_C3_ON_8242BCF8 0
#else
#define PGR3_C3_ON_8242BCF8 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_8242BF80)
#define PGR3_C3_ON_8242BF80 0
#else
#define PGR3_C3_ON_8242BF80 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_8242C248)
#define PGR3_C3_ON_8242C248 0
#else
#define PGR3_C3_ON_8242C248 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_8240FEE8)
#define PGR3_C3_ON_8240FEE8 0
#else
#define PGR3_C3_ON_8240FEE8 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_82414DA0)
#define PGR3_C3_ON_82414DA0 0
#else
#define PGR3_C3_ON_82414DA0 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_82415200)
#define PGR3_C3_ON_82415200 0
#else
#define PGR3_C3_ON_82415200 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_82416098)
#define PGR3_C3_ON_82416098 0
#else
#define PGR3_C3_ON_82416098 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_82416CC0)
#define PGR3_C3_ON_82416CC0 0
#else
#define PGR3_C3_ON_82416CC0 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_82430B10)
#define PGR3_C3_ON_82430B10 0
#else
#define PGR3_C3_ON_82430B10 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_824320B0)
#define PGR3_C3_ON_824320B0 0
#else
#define PGR3_C3_ON_824320B0 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_82432408)
#define PGR3_C3_ON_82432408 0
#else
#define PGR3_C3_ON_82432408 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_824384E0)
#define PGR3_C3_ON_824384E0 0
#else
#define PGR3_C3_ON_824384E0 1
#endif

namespace banjo::hand {

namespace pgr3_sdk_audio_c3 {

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;

[[gnu::always_inline]] inline u32 Ld32(const u8* p) { u32 v; std::memcpy(&v, p, 4); return __builtin_bswap32(v); }
[[gnu::always_inline]] inline void St32(u8* p, u32 v) { v = __builtin_bswap32(v); std::memcpy(p, &v, 4); }
[[gnu::always_inline]] inline u32 Ld16(const u8* p) { uint16_t v; std::memcpy(&v, p, 2); return __builtin_bswap16(v); }
[[gnu::always_inline]] inline void St16(u8* p, u32 v) { uint16_t w = __builtin_bswap16(uint16_t(v)); std::memcpy(p, &w, 2); }
[[gnu::always_inline]] inline float LdF(const u8* p) { return std::bit_cast<float>(Ld32(p)); }
// lfs then stfs: a signalling NaN comes out quiet.
[[gnu::always_inline]] inline u32 QuietBits(u32 w) {
  return ((w & 0x7F800000u) == 0x7F800000u && (w & 0x007FFFFFu)) ? (w | 0x00400000u) : w;
}
[[gnu::always_inline]] inline u32 GetW(u8* base, u32 a) { return Ld32(::banjo::hot::Raw(base, a)); }
[[gnu::always_inline]] inline u32 GetB(u8* base, u32 a) { return *::banjo::hot::Raw(base, a); }
[[gnu::always_inline]] inline double GetFd(u8* base, u32 a) { return double(LdF(::banjo::hot::Raw(base, a))); }

// [a, a + n) is one stretch of host memory (no wrap round 4 GB, not across the physical-view boundary). n >= 1.
[[gnu::always_inline]] inline bool Straight(u32 a, u64 n) {
  if (u64(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(u32(a + n - 1u));
}
[[gnu::always_inline]] inline bool Overlap(u32 a, u64 an, u32 b, u64 bn) { return u64(a) < u64(b) + bn && u64(b) < u64(a) + an; }
[[gnu::always_inline]] inline void CardStores(u8* base, u32 a, u32 count, u32 size) {
  if (count) ::banjo::hot::Card(base, a, (count - 1) * size + 1);
}
[[gnu::always_inline]] inline bool DeclineFlush(PPCContext& ctx, u32 csr0) {
  if (ctx.fpscr.csr != csr0) [[unlikely]] {
    ctx.fpscr.csr = csr0;
    ctx.fpscr.setcsr(csr0);
  }
  return false;
}
// A compiler fence on a floating-point value: the value is computed before it and used after it. The flush-mode switch (an
// asm volatile / ldmxcsr) is not an ordering point for the compiler's arithmetic, which it may hoist or sink across it (seen:
// GCC 16 -O2 moved a scalar multiply below the switch to flush-on); the generated code is safe because its values pass through
// the context. Every value that crosses a switch goes through one of these.
#if defined(__aarch64__)
#define PGR3_C3_FENCE(x) __asm__ volatile("" : "+w"(x))
#else
#define PGR3_C3_FENCE(x) __asm__ volatile("" : "+x"(x))
#endif
[[gnu::always_inline]] inline bool IsNanBits(u32 v) { return (v << 1) > 0xFF000000u; }

// The voice's source block (r3): +0 the data, +4 its frames, +8 the frame position, +13 the channels (byte), +20 the output,
// +24 its samples per channel, +28 the output position, +36 / +40 the gain now / its target (floats), +52 the history word of
// the 2x kernels.
inline constexpr u32 kStateBytes = 56;

// ---------------------------------------------------------------------------------------------------------------------
// The vector dispatchers. Each is the head of one source kernel (the kernels 82425D30 ... 82429318 of the first audio
// slice): it takes n = min(frames - position, room) (room = samples - outpos; for the 2x kernels room / 2 truncating),
// and when the output and the input are 16-byte aligned and n is a multiple of the block (8, 16 or 32 frames; 4, 8 or 16
// for the 2x ones) runs a vector loop of its own; otherwise it calls the scalar kernel, which these natives leave to the
// recompiled dispatcher (they decline). Callers: none direct (the function-pointer tables at 0x820F2058 / 0x820F20A8).
//
//   gain: g = float at +36, target at +40, d = fdivs(target - g, float(samples - outpos)) (the full room, also for 2x);
//         the gain written back to +36 is fmadds(float(2 n), d, g) (the SDK's, not the gain after n samples);
//         the vector gain lanes are g + d k (k the sample's place in the block, the multiply first) and step by vector
//         adds of the block's d multiples (see GainMode), which differ from the scalar kernels' running gain.
//   data: sample = in * 2^-15 (int16) / ((in + 0x80) as int8) * 2^-7 (uint8) / the float; out = sample * lane gain;
//         channels deinterleaved, 1024 bytes apart; the 2x ones (mono) write two floats a frame: (x + previous) (float),
//         avg(x, previous) (int16 vavgsh, uint8 vavgsb: (a + b + 1) >> 1) first, x second, each times its lane gain, and
//         keep the last input sample in the history word (+52: a float, the halfword, the byte).
//   then position = min((in end - data) / (channels * sample bytes), frames), outpos = min((out end - output) / 4, samples).
// Declined: the scalar path, channels = 0 (the original traps), more than 256 frames (1x, several channels; 1024 mono, 512
// the 2x ones), ranges that are not one stretch of memory, the output over the input or the state block, the input over the
// state block, and any NaN in the results or in the gain written back (which of two NaNs an operation returns follows the
// host's operand order). Flush mode: on afterwards, as the first vector operation of the original leaves it.
enum class Fmt { F32, S16, U8 };
enum class GainMode { K4, K8x2, K16x2, F2x, G };

struct Gains {
  simde__m128 g[8];
};

// The multiples of d: 0..31 as the image's tables at 0x820F22B0.. hold them (vectors of four floats, in element order).
[[gnu::always_inline]] inline simde__m128 KVec(u32 k) {
  return simde_mm_setr_ps(float(4 * k), float(4 * k + 1), float(4 * k + 2), float(4 * k + 3));
}

template <Fmt F, u32 C, bool X2, u32 BS, GainMode M, u32 NG, u32 MulAddr, u32 MulBits, class S>
[[gnu::always_inline]] inline bool VecDispatch(PPCContext& ctx, u8* base, S& s) {
  constexpr u32 sh = F == Fmt::F32 ? 2u : (F == Fmt::S16 ? 1u : 0u);  // log2 of the sample bytes
  constexpr u32 outPerIter = X2 ? 2 * BS : BS;                         // floats a channel an iteration
  constexpr u32 maxN = X2 ? 512u : (C > 1 ? 256u : 1024u);
  const u32 st = ctx.r3.u32;
  if (!Straight(st, kStateBytes)) [[unlikely]] return false;
  const u32 pos = GetW(base, st + 8);
  const u32 ch = GetB(base, st + 13);
  const u32 outpos = GetW(base, st + 28);
  const u32 cap = GetW(base, st + 24);
  const u32 frames = GetW(base, st + 4);
  const u32 outbuf = GetW(base, st + 20);
  const u32 inbuf = GetW(base, st + 0);
  const int32_t avail = int32_t(frames - pos);
  const int32_t room = int32_t(cap - outpos);
  int32_t lim = room;
  if constexpr (X2) lim = (room + int32_t(u32(room) >> 31)) >> 1;  // srawi 1 + addze: truncating
  const int32_t n = avail < lim ? avail : lim;
  const u32 inptr = u32(u32(int32_t(ch) * int32_t(pos)) << sh) + inbuf;
  const u32 outptr = (outpos << 2) + outbuf;
  if ((u32(n) & (BS - 1u)) != 0 || ((inptr | outptr) & 15u) != 0) [[unlikely]] return false;  // the scalar kernel
  if (ch == 0 || (n > 0 && u32(n) > maxN)) [[unlikely]] return false;
  const u32 iters = n > 0 ? u32(n) / BS : 0u;
  const u64 in_bytes = u64(iters) * BS * C << sh;
  const u64 row_bytes = u64(iters) * outPerIter * 4u;
  const u64 out_bytes = row_bytes ? u64(C - 1) * 1024u + row_bytes : 0;
  if (in_bytes && !Straight(inptr, in_bytes)) [[unlikely]] return false;
  if (out_bytes && !Straight(outptr, out_bytes)) [[unlikely]] return false;
  if (out_bytes && (Overlap(outptr, out_bytes, st, kStateBytes) || (in_bytes && Overlap(outptr, out_bytes, inptr, in_bytes)))) [[unlikely]] return false;
  if (in_bytes && Overlap(inptr, in_bytes, st, kStateBytes)) [[unlikely]] return false;
  // 2x: the history sample is read from the word before the input when no frame is made (and from the state).
  const u32 csr0 = ctx.fpscr.csr;
  ctx.fpscr.disableFlushMode();
  const double g = GetFd(base, st + 36);
  const double target = GetFd(base, st + 40);
  const double f6 = REX_FSUBS(target, g);
  const double d = REX_FDIVS(f6, double(float(double(int64_t(room)))));
  const double f7 = double(float(double(int64_t(int32_t(u32(n) << 1)))));
  const double f5 = REX_FMADDS_KNOWN(f7, d, g);
  const u32 mulw = REX_RO_U32(MulAddr, MulBits);
  const double dm = REX_FMULS(d, double(std::bit_cast<float>(mulw)));
  float gf5 = float(f5);
  PGR3_C3_FENCE(gf5);
  if (IsNanBits(std::bit_cast<u32>(gf5))) [[unlikely]] return DeclineFlush(ctx, csr0);
  u32 hist_word = 0;  // the 2x history: the word at +52
  if constexpr (X2) hist_word = GetW(base, st + 52);
  // ---- the vector part: flush mode on
  float gfq = std::bit_cast<float>(QuietBits(std::bit_cast<u32>(float(g)))), df = float(d), dmf = float(dm);
  PGR3_C3_FENCE(gfq);
  PGR3_C3_FENCE(df);
  PGR3_C3_FENCE(dmf);
  ctx.fpscr.enableFlushModeUnconditional();
  simde__m128 vg = simde_mm_set1_ps(gfq), vd = simde_mm_set1_ps(df), vm = simde_mm_set1_ps(dmf);
  PGR3_C3_FENCE(vg);
  PGR3_C3_FENCE(vd);
  PGR3_C3_FENCE(vm);
  Gains G;       // the gain groups of the iteration
  Gains base_g;  // the running vectors
  simde__m128 s2 = vm, s2b = vm, F2c = vm, F2s = vm;
  if constexpr (M == GainMode::K4) {
    base_g.g[0] = simde_mm_add_ps(vg, simde_mm_mul_ps(vd, KVec(0)));
    s2b = simde_mm_add_ps(vm, vm);
  } else if constexpr (M == GainMode::K8x2) {
    base_g.g[0] = simde_mm_add_ps(vg, simde_mm_mul_ps(vd, KVec(0)));
    base_g.g[1] = simde_mm_add_ps(vg, simde_mm_mul_ps(vd, KVec(1)));
    s2b = simde_mm_add_ps(vm, vm);
  } else if constexpr (M == GainMode::K16x2) {
    for (u32 k = 0; k < 4; ++k) base_g.g[k] = simde_mm_add_ps(vg, simde_mm_mul_ps(vd, KVec(k)));
    s2b = simde_mm_add_ps(vm, vm);
  } else if constexpr (M == GainMode::F2x) {
    F2c = simde_mm_setr_ps(0.5f, 1.0f, 0.5f, 1.0f);  // the image's 0x82001090 (0.5) and 0x8200084C (1.0)
    const simde__m128 dc = simde_mm_mul_ps(vd, F2c), gc = simde_mm_mul_ps(vg, F2c);
    F2s = simde_mm_mul_ps(vm, F2c);
    base_g.g[0] = simde_mm_add_ps(gc, simde_mm_mul_ps(dc, KVec(0)));
    base_g.g[1] = simde_mm_add_ps(gc, simde_mm_mul_ps(dc, KVec(1)));
  } else {
    for (u32 k = 0; k < NG; ++k) base_g.g[k] = simde_mm_add_ps(vg, simde_mm_mul_ps(vd, KVec(k)));
  }
  (void)s2;
  // The outputs (a local array: nothing is written before the NaN test).
  float w[C * outPerIter * (maxN / BS > 0 ? (maxN / BS) : 1) + 16];
  const u8* ip = in_bytes ? ::banjo::hot::Raw(base, inptr) : nullptr;
  u32 nan = 0;
  // 2x: the previous sample (float / int) of the first frame
  float prevf = 0.0f;
  int32_t previ = 0;
  if constexpr (X2) {
    if constexpr (F == Fmt::F32) prevf = std::bit_cast<float>(QuietBits(hist_word));
    else if constexpr (F == Fmt::S16) previ = int16_t(hist_word >> 16);
    else previ = int8_t(u8(hist_word >> 24) ^ 0x80u);
  }
  for (u32 it = 0; it < iters; ++it) {
    // the gains of this iteration
    if constexpr (M == GainMode::K4) {
      G.g[0] = base_g.g[0];
      G.g[1] = simde_mm_add_ps(base_g.g[0], vm);
      base_g.g[0] = simde_mm_add_ps(base_g.g[0], s2b);
    } else if constexpr (M == GainMode::K8x2) {
      G.g[0] = base_g.g[0];
      G.g[1] = base_g.g[1];
      G.g[2] = simde_mm_add_ps(base_g.g[0], vm);
      G.g[3] = simde_mm_add_ps(base_g.g[1], vm);
      base_g.g[0] = simde_mm_add_ps(base_g.g[0], s2b);
      base_g.g[1] = simde_mm_add_ps(base_g.g[1], s2b);
    } else if constexpr (M == GainMode::K16x2) {
      for (u32 k = 0; k < 4; ++k) {
        G.g[k] = base_g.g[k];
        G.g[4 + k] = simde_mm_add_ps(base_g.g[k], vm);
        base_g.g[k] = simde_mm_add_ps(base_g.g[k], s2b);
      }
    } else if constexpr (M == GainMode::F2x) {
      G.g[0] = base_g.g[0];
      G.g[1] = base_g.g[1];
      base_g.g[0] = simde_mm_add_ps(base_g.g[0], F2s);
      base_g.g[1] = simde_mm_add_ps(base_g.g[1], F2s);
    } else {
      for (u32 k = 0; k < NG; ++k) {
        G.g[k] = base_g.g[k];
        base_g.g[k] = simde_mm_add_ps(base_g.g[k], vm);
      }
    }
    float* wo = w + it * outPerIter;  // channel c's row is at w + c * (iters * outPerIter)
    const u32 rowstride = iters * outPerIter;
    if constexpr (!X2) {
      for (u32 c = 0; c < C; ++c) {
        alignas(16) float x[BS];
        for (u32 e = 0; e < BS; ++e) {
          const u8* p = ip + (u64(e) * C + c) * (1u << sh);
          if constexpr (F == Fmt::F32) x[e] = LdF(p);
          else if constexpr (F == Fmt::S16) x[e] = float(int32_t(int16_t(Ld16(p)))) * 0x1p-15f;
          else x[e] = float(int32_t(int8_t(*p ^ 0x80u))) * 0x1p-7f;
        }
        for (u32 k = 0; k < BS / 4; ++k) {
          alignas(16) float y[4];
          simde_mm_store_ps(y, simde_mm_mul_ps(simde_mm_load_ps(x + 4 * k), G.g[k]));
          std::memcpy(wo + c * rowstride + 4 * k, y, 16);
        }
      }
      ip += (u64(BS) * C) << sh;
    } else {
      alignas(16) float x[BS], a[BS];
      for (u32 e = 0; e < BS; ++e) {
        const u8* p = ip + (u64(e) << sh);
        if constexpr (F == Fmt::F32) {
          x[e] = LdF(p);
          a[e] = 0;
        } else if constexpr (F == Fmt::S16) {
          const int32_t cur = int16_t(Ld16(p));
          const int32_t av = (cur + previ + 1) >> 1;
          previ = cur;
          x[e] = float(cur) * 0x1p-15f;
          a[e] = float(av) * 0x1p-15f;
        } else {
          const int32_t cur = int8_t(*p ^ 0x80u);
          const int32_t av = (cur + previ + 1) >> 1;
          previ = cur;
          x[e] = float(cur) * 0x1p-7f;
          a[e] = float(av) * 0x1p-7f;
        }
      }
      if constexpr (F == Fmt::F32) {
        // vaddfp(x shifted by one with the previous sample in front, x)
        alignas(16) float sx[BS];
        for (u32 e = 0; e < BS; ++e) sx[e] = e == 0 ? prevf : x[e - 1];
        for (u32 e = 0; e < BS; e += 4) simde_mm_store_ps(a + e, simde_mm_add_ps(simde_mm_load_ps(sx + e), simde_mm_load_ps(x + e)));
        prevf = x[BS - 1];
      }
      for (u32 k = 0; k < outPerIter / 4; ++k) {
        alignas(16) float t[4];
        const u32 e0 = 2 * k;
        t[0] = a[e0];
        t[1] = x[e0];
        t[2] = a[e0 + 1];
        t[3] = x[e0 + 1];
        alignas(16) float y[4];
        simde_mm_store_ps(y, simde_mm_mul_ps(simde_mm_load_ps(t), G.g[k]));
        std::memcpy(wo + 4 * k, y, 16);
      }
      ip += u64(BS) << sh;
    }
  }
  {
    const u32 total = C * iters * outPerIter;
    for (u32 i = 0; i < total; ++i) nan |= u32(IsNanBits(std::bit_cast<u32>(w[i])));
  }
  if (nan) [[unlikely]] return DeclineFlush(ctx, csr0);
  // ---- the stores
  const u32 rowstride = iters * outPerIter;
  for (u32 c = 0; row_bytes && c < C; ++c)
    if (!s.Note(outptr + c * 1024u, u32(row_bytes))) [[unlikely]] return true;
  if (!s.Note(st + 8, 4) || !s.Note(st + 28, 4) || !s.Note(st + 36, 4)) [[unlikely]] return true;
  u32 hist_new = 0;
  if constexpr (X2) {
    // lfs / lhz / lbz of the last input sample (the word, halfword, byte before the input pointer after the loop)
    const u32 in_end0 = inptr + u32(in_bytes);
    if constexpr (F == Fmt::F32) hist_new = QuietBits(GetW(base, in_end0 - 4u));
    else if constexpr (F == Fmt::S16) hist_new = Ld16(::banjo::hot::Raw(base, in_end0 - 2u));
    else hist_new = GetB(base, in_end0 - 1u);
    if (!s.Note(st + 52, F == Fmt::F32 ? 4u : (F == Fmt::S16 ? 2u : 1u))) [[unlikely]] return true;
  }
  u8* op = ::banjo::hot::Raw(base, outptr);
  for (u32 c = 0; row_bytes && c < C; ++c) {
    for (u32 i = 0; i < rowstride; ++i) St32(op + c * 1024u + 4u * i, std::bit_cast<u32>(w[c * rowstride + i]));
    CardStores(base, outptr + c * 1024u, rowstride / 4u, 16);
  }
  St32(::banjo::hot::Raw(base, st + 36), std::bit_cast<u32>(gf5));
  ::banjo::hot::Card(base, st + 36, 4);
  if constexpr (X2) {
    if constexpr (F == Fmt::F32) {
      St32(::banjo::hot::Raw(base, st + 52), hist_new);
      ::banjo::hot::Card(base, st + 52, 4);
    } else if constexpr (F == Fmt::S16) {
      St16(::banjo::hot::Raw(base, st + 52), hist_new);
      ::banjo::hot::Card(base, st + 52, 2);
    } else {
      *::banjo::hot::Raw(base, st + 52) = u8(hist_new);
      ::banjo::hot::Card(base, st + 52, 1);
    }
  }
  const u32 in_end = inptr + u32(in_bytes);
  const u32 out_end = outptr + u32(row_bytes);
  const u32 q = (in_end - inbuf) / (ch << sh);
  const u32 newpos = q < frames ? q : frames;
  const u32 o = (out_end - outbuf) >> 2;
  const u32 newout = o < cap ? o : cap;
  St32(::banjo::hot::Raw(base, st + 8), newpos);
  ::banjo::hot::Card(base, st + 8, 4);
  St32(::banjo::hot::Raw(base, st + 28), newout);
  ::banjo::hot::Card(base, st + 28, 4);
  return true;
}

}  // namespace pgr3_sdk_audio_c3

#define PGR3_SDK_AUDIO_C3_VEC(ADDR, F, C, X2, BS, M, NG, MA, MB)                                                         \
  namespace n_##ADDR {                                                                                                    \
  template <class S>                                                                                                      \
  [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {                            \
    if (!PGR3_C3_ON_##ADDR) [[unlikely]] return false;                                                                    \
    return ::banjo::hand::pgr3_sdk_audio_c3::VecDispatch<::banjo::hand::pgr3_sdk_audio_c3::Fmt::F, C, X2, BS,             \
        ::banjo::hand::pgr3_sdk_audio_c3::GainMode::M, NG, MA, MB>(ctx, base, s);                                         \
  }                                                                                                                       \
  }
// address, format, channels, 2x rate, frames a block, gain mode, gain groups, the multiplier constant (address, bits)
PGR3_SDK_AUDIO_C3_VEC(8242AAA8, F32, 1, false, 8, K4, 2, 0x82001190u, 0x40800000u)
PGR3_SDK_AUDIO_C3_VEC(8242AC88, F32, 2, false, 8, K4, 2, 0x82001190u, 0x40800000u)
PGR3_SDK_AUDIO_C3_VEC(8242AEB8, F32, 6, false, 8, K4, 2, 0x82001190u, 0x40800000u)
PGR3_SDK_AUDIO_C3_VEC(8242B200, S16, 1, false, 16, K8x2, 4, 0x82000EA8u, 0x41000000u)
PGR3_SDK_AUDIO_C3_VEC(8242B438, S16, 2, false, 8, K4, 2, 0x82001190u, 0x40800000u)
PGR3_SDK_AUDIO_C3_VEC(8242B688, S16, 6, false, 8, K4, 2, 0x82001190u, 0x40800000u)
PGR3_SDK_AUDIO_C3_VEC(8242BA08, U8, 1, false, 32, K16x2, 8, 0x82000BF8u, 0x41800000u)
PGR3_SDK_AUDIO_C3_VEC(8242BCF8, F32, 1, true, 4, F2x, 2, 0x82000EA8u, 0x41000000u)
PGR3_SDK_AUDIO_C3_VEC(8242BF80, S16, 1, true, 8, G, 4, 0x82000BF8u, 0x41800000u)
PGR3_SDK_AUDIO_C3_VEC(8242C248, U8, 1, true, 16, G, 8, 0x820048FCu, 0x42000000u)

// ---------------------------------------------------------------------------------------------------------------------
// The nine other functions of this slice (the reverb's filter design, parameter conversion, set-up and default state, the
// engine's performance query and timing estimator, a block copy and the sample buffers' byte-order conversion). Each is
// written from what the function does (2026-12-17): the fields it reads, the calls it makes and the order of its loads and
// stores; the arithmetic uses the tree's own forms of the original instructions (REX_FMULS and the like), so the results are
// the same bits in every build. As before, the original's frame bookkeeping (register and link saves, the back chain) is
// left out; r1 is moved to the original's frame while a callee runs.
// ---------------------------------------------------------------------------------------------------------------------
namespace pgr3_sdk_audio_c3 {
using s32 = int32_t;
using i64 = int64_t;
constexpr u32 kLock = 0x82949C80u;        // the library's spin lock: +4 the nesting depth, +8 the owning thread (r13), +12 the IRQL to go back to
constexpr u64 kEInvalidArg = 0xFFFFFFFF80070057ull;
[[gnu::always_inline]] constexpr u64 SX(u32 v) { return u64(int64_t(int32_t(v))); }
[[gnu::always_inline]] inline u64 GetQ(u8* base, u32 a) { u64 v; std::memcpy(&v, ::banjo::hot::Raw(base, a), 8); return __builtin_bswap64(v); }
[[gnu::always_inline]] inline u32 GetH(u8* base, u32 a) { return Ld16(::banjo::hot::Raw(base, a)); }
// a single's bits as the double the generated code computes with, and an image double
[[gnu::always_inline]] inline double SingleValue(u32 bits) { return double(std::bit_cast<float>(bits)); }
[[gnu::always_inline]] inline double DoubleValue(u64 bits) { return std::bit_cast<double>(bits); }
[[gnu::always_inline]] inline u32 SingleBits(double v) { return std::bit_cast<u32>(float(v)); }

// A guest store through the framework (recorded first; outside the stack the card is marked), then out when the guard's logged run has ended.
#define C3_ST(store) do { store; if (s.Stopped()) [[unlikely]] return true; } while (0)
#define C3_ST_B(store) do { store; if (s.Stopped()) [[unlikely]] return false; } while (0)
#define C3_CALL(x) do { x; if (s.Stopped()) [[unlikely]] return true; } while (0)
#define C3_CALL_B(x) do { x; if (s.Stopped()) [[unlikely]] return false; } while (0)

// The spin lock, as the original inlines it at every use. SpinEnter: KeRaiseIrqlToDpcLevel; unless this thread owns the lock already:
// KeAcquireSpinLockAtRaisedIrql, the owner and the IRQL byte stored, the depth read again; then depth + 1 stored. `irql` is the level a
// release that follows at once lowers to: the raise's result when the lock was taken here, else the stored byte. The helpers return
// false when the guard's logged run has ended (the native then returns true at once).
template <class C, class S>
[[gnu::always_inline]] inline bool SpinEnter(PPCContext& __restrict ctx, u8* base, S& s, u32& depth, u64& irql) {
  C3_CALL_B(C::__imp__KeRaiseIrqlToDpcLevel(ctx, base, s));
  const u64 raised = ctx.r3.u64;
  const u32 me = ctx.r13.u32;
  u32 d = GetW(base, kLock + 4u);
  if (d != 0 && me == GetW(base, kLock + 8u)) {
    irql = GetB(base, kLock + 12u);
  } else {
    ctx.r3.u64 = SX(kLock);
    C3_CALL_B(C::__imp__KeAcquireSpinLockAtRaisedIrql(ctx, base, s));
    C3_ST_B(BANJO_HOT_STORE_U32_C(kLock + 8u, me));
    C3_ST_B(BANJO_HOT_STORE_U8_C(kLock + 12u, u8(raised)));
    d = GetW(base, kLock + 4u);
    irql = raised;
  }
  d += 1u;
  C3_ST_B(BANJO_HOT_STORE_U32_C(kLock + 4u, d));
  depth = d;
  return true;
}
template <class C, class S>
[[gnu::always_inline]] inline bool SpinRelease(PPCContext& __restrict ctx, u8* base, S& s, u64 irql) {
  ctx.r3.u64 = SX(kLock);
  C3_ST_B(BANJO_HOT_STORE_U8_C(kLock + 12u, u8(0)));
  C3_ST_B(BANJO_HOT_STORE_U32_C(kLock + 8u, 0u));
  C3_CALL_B(C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s));
  ctx.r3.u64 = irql;
  C3_CALL_B(C::__imp__KfLowerIrql(ctx, base, s));
  return true;
}
// The usual leave: the depth and the owner are read now; nothing at depth zero or when another thread owns the lock.
template <class C, class S>
[[gnu::always_inline]] inline bool SpinLeaveNow(PPCContext& __restrict ctx, u8* base, S& s) {
  const u32 depth = GetW(base, kLock + 4u);
  if (depth == 0 || ctx.r13.u32 != GetW(base, kLock + 8u)) return true;
  C3_ST_B(BANJO_HOT_STORE_U32_C(kLock + 4u, depth - 1u));
  if (depth != 1u) return true;
  const u64 irql = GetB(base, kLock + 12u);
  return SpinRelease<C>(ctx, base, s, irql);
}
// The leave right after an enter, nothing in between: the depth, the owner (this thread) and the IRQL are still in registers.
template <class C, class S>
[[gnu::always_inline]] inline bool SpinLeaveHeld(PPCContext& __restrict ctx, u8* base, S& s, u32 depth, u64 irql) {
  if (depth == 0) return true;
  C3_ST_B(BANJO_HOT_STORE_U32_C(kLock + 4u, depth - 1u));
  if (depth != 1u) return true;
  return SpinRelease<C>(ctx, base, s, irql);
}
}  // namespace pgr3_sdk_audio_c3

// sub_82414DA0: the design of one of the reverb's shelving filters (r3: a record of floats; 0 the sample rate, 4 the corner frequency,
// 8 and 12 two gains in dB; the results go to 24 and 28). With total = gain12 + gain8 and share = gain8 / total for a negative total
// (else 1):
//   g      = sqrt(10 ^ ((1 - share) * total / 10))          (the gain the filter itself applies, as an amplitude)
//   [24]   = sqrt(10 ^ (share * total / 20))                (the level that goes with it; the original stores the power first)
//   [28]   = 0 for g >= 0.995, else with c = the C runtime's sub_82479728 of 2 pi * corner / rate:
//            (1 - c g - sqrt(2 g (1 - c) - g^2 (1 - c^2))) / (1 - g)      (the one-pole coefficient; the root by sub_82479358)
// The powers are the C runtime's pow (sub_8247A498), called as the original calls it.
namespace n_82414DA0 {
template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::pgr3_sdk_audio_c3;
  if (!PGR3_C3_ON_82414DA0) [[unlikely]] return false;
  const u32 self = ctx.r3.u32;
  const u32 sp0 = ctx.r1.u32;
  ctx.r1.u32 = sp0 - 144u;
  ctx.fpscr.disableFlushMode();
  const double gain12 = double(REX_LOAD_D_F32(self, 12));
  const double gain8 = double(REX_LOAD_D_F32(self, 8));
  const double total = REX_FADDS(gain12, gain8);
  const double zero = SingleValue(REX_RO_U32(0x820EFC5C, 0x00000000));
  const double one = SingleValue(REX_RO_U32(0x820EFC60, 0x3F800000));
  const double share = total < zero ? REX_FDIVS(gain8, total) : one;
  const double rest = REX_FSUBS(one, share);
  const double corner = double(REX_LOAD_D_F32(self, 4));
  const double rate = double(REX_LOAD_D_F32(self, 0));
  const double turns = corner * DoubleValue(REX_RO_U64(0x820F08F8, 0x401921FB54524550ull));
  const double filter_db = REX_FMULS(rest, total);
  const u64 ten = REX_RO_U64(0x820D3788, 0x4024000000000000ull);
  const u64 half = REX_RO_U64(0x8200C0B0, 0x3FE0000000000000ull);
  ctx.f1.u64 = ten;
  const double ratio = turns / rate;
  ctx.f2.f64 = REX_FMULS(filter_db, SingleValue(REX_RO_U32(0x82000CC0, 0x3DCCCCCD)));
  const double angle = double(float(ratio));
  C3_CALL(C::sub_8247A498(ctx, base, s));
  ctx.fpscr.disableFlushMode();
  ctx.f1.f64 = double(float(ctx.f1.f64));
  ctx.f2.u64 = half;
  C3_CALL(C::sub_8247A498(ctx, base, s));
  const double root = ctx.f1.f64;
  ctx.fpscr.disableFlushMode();
  const double level_db = REX_FMULS_L(share, total);
  ctx.f1.u64 = ten;
  const double twentieth = SingleValue(REX_RO_U32(0x82000CBC, 0x3D4CCCCD));
  const double g = double(float(root));
  ctx.f2.f64 = REX_FMULS(level_db, twentieth);
  C3_CALL(C::sub_8247A498(ctx, base, s));
  ctx.fpscr.disableFlushMode();
  ctx.f1.f64 = double(float(ctx.f1.f64));
  C3_ST(BANJO_HOT_STORE_D_U32_C(self, 24, SingleBits(ctx.f1.f64)));
  ctx.f2.u64 = half;
  C3_CALL(C::sub_8247A498(ctx, base, s));
  ctx.fpscr.disableFlushMode();
  const double level = double(float(ctx.f1.f64));
  C3_ST(BANJO_HOT_STORE_D_U32_C(self, 24, SingleBits(level)));
  if (g < SingleValue(REX_RO_U32(0x820012E8, 0x3F7EB852))) {
    ctx.f1.f64 = angle;
    C3_CALL(C::sub_82479728(ctx, base, s));
    ctx.fpscr.disableFlushMode();
    const double c = double(float(ctx.f1.f64));
    const double gg = REX_FMULS_L(g, g);
    const double two = DoubleValue(REX_RO_U64(0x8200C0A0, 0x4000000000000000ull));
    const double cc = REX_FMULS(c, c);
    const double unit = DoubleValue(REX_RO_U64(0x82001268, 0x3FF0000000000000ull));
    const double reach = (unit - c) * g;
    const double spread = (unit - cc) * gg;
    ctx.f1.f64 = std::fma(reach, two, -spread);
    C3_CALL(C::sub_82479358(ctx, base, s));
    const double cg = REX_FMULS_L(c, g);
    const double below = double(float(unit - g));
    const double above = unit - cg;
    const double top = double(float(above - ctx.f1.f64));
    C3_ST(BANJO_HOT_STORE_D_U32_C(self, 28, SingleBits(REX_FDIVS(top, below))));
  } else {
    C3_ST(BANJO_HOT_STORE_D_U32_C(self, 28, SingleBits(zero)));
  }
  ctx.r1.u32 = sp0;
  return true;
}
}  // namespace n_82414DA0

// sub_82416CC0: the reverb's parameters from the caller's form (r4) to the engine's block (r5).
//   * fixed words from the image: 5 at +48, 6 at +8 / +12, 27 at +16 / +20, 4 at +36, 6 at +44, and the float 100 at +80;
//   * the integer levels at +0, +4, +20 and +28 of the caller's block, in hundredths, become floats at +56, +60, +64 and +68;
//   * the ratio at +16 decides the pair of step counts at +32 / +40: the one is 8, the other 8 less four steps for every decade the
//     ratio is away from 1 (the C runtime's log10, sub_8247DA50), held to 0 .. 8; the float at +72 is the level at +12, times the
//     ratio when that is 1 or more;
//   * the times at +24 and +32 (seconds) become whole milliseconds at +0 and +4, held below the image's limits (300 and 85) and,
//     for the first, to at least 1;
//   * the float at +36 times 0.15, cut to a whole number, goes to +24 and +28; the floats at +40 and +44 are taken over at +76, +52.
// Returns with r3 = the word at +28 of the caller's block, as the original leaves it.
namespace n_82416CC0 {
template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::pgr3_sdk_audio_c3;
  if (!PGR3_C3_ON_82416CC0) [[unlikely]] return false;
  const u32 in = ctx.r4.u32, out = ctx.r5.u32;
  const u32 sp0 = ctx.r1.u32;
  ctx.r1.u32 = sp0 - 128u;
  const auto Hundredths = [](u32 word) { return double(float(double(i64(s32(word))))); };
  const auto Steps = [](double decades) -> u32 {      // 8 less the steps away, held to 0 .. 8
    const s32 n = s32(u32(u64(rex::ppc::fctiwz(decades))));
    return n < -8 ? 0u : n < 0 ? u32(n + 8) : 8u;
  };
  const auto Unordered = [](double a, double b) { return a != a || b != b; };
  C3_ST(BANJO_HOT_STORE_D_U32_C(out, 48, u32(REX_RO_U32(0x820EFC54, 0x5u))));
  C3_ST(BANJO_HOT_STORE_D_U32_C(out, 8, u32(REX_RO_U32(0x820EFC4C, 0x6u))));
  C3_ST(BANJO_HOT_STORE_D_U32_C(out, 12, u32(REX_RO_U32(0x820EFC4C, 0x6u))));
  C3_ST(BANJO_HOT_STORE_D_U32_C(out, 16, u32(REX_RO_U32(0x820EFC50, 0x1Bu))));
  C3_ST(BANJO_HOT_STORE_D_U32_C(out, 20, u32(REX_RO_U32(0x820EFC50, 0x1Bu))));
  C3_ST(BANJO_HOT_STORE_D_U32_C(out, 80, QuietBits(GetW(base, 0x820EFC64u))));
  const u32 level0 = GetW(base, in);
  ctx.fpscr.disableFlushMode();
  const double hundredth = SingleValue(REX_RO_U32(0x820011E0, 0x3C23D70A));
  const double one = SingleValue(REX_RO_U32(0x8200084C, 0x3F800000));
  C3_ST(BANJO_HOT_STORE_D_U32_C(out, 56, SingleBits(REX_FMULS(Hundredths(level0), hundredth))));
  const u32 level4 = GetW(base, in + 4u);
  C3_ST(BANJO_HOT_STORE_D_U32_C(out, 36, 4u));
  C3_ST(BANJO_HOT_STORE_D_U32_C(out, 44, 6u));
  C3_ST(BANJO_HOT_STORE_D_U32_C(out, 60, SingleBits(REX_FMULS(Hundredths(level4), hundredth))));
  const double ratio = double(REX_LOAD_D_F32(in, 16));
  if (ratio < one || Unordered(ratio, one)) {
    C3_ST(BANJO_HOT_STORE_D_U32_C(out, 32, 8u));
    ctx.f1.f64 = double(REX_LOAD_D_F32(in, 16));
    C3_CALL(C::__imp__sub_8247DA50(ctx, base, s));
    ctx.fpscr.disableFlushMode();
    const double decades = double(float(ctx.f1.f64)) * DoubleValue(REX_RO_U64(0x820D7950, 0x4010000000000000ull));
    C3_ST(BANJO_HOT_STORE_D_U32_C(out, 40, Steps(decades)));
    C3_ST(BANJO_HOT_STORE_D_U32_C(out, 72, QuietBits(GetW(base, in + 12u))));
  } else {
    ctx.r3.s64 = 8;
    C3_ST(BANJO_HOT_STORE_D_U32_C(out, 40, 8u));
    ctx.f1.f64 = double(REX_LOAD_D_F32(in, 16));
    C3_CALL(C::__imp__sub_8247DA50(ctx, base, s));
    ctx.fpscr.disableFlushMode();
    const double decades = double(float(ctx.f1.f64)) * DoubleValue(REX_RO_U64(0x820F0970, 0xC010000000000000ull));
    C3_ST(BANJO_HOT_STORE_D_U32_C(out, 32, Steps(decades)));
    const double level12 = double(REX_LOAD_D_F32(in, 12));
    C3_ST(BANJO_HOT_STORE_D_U32_C(out, 72, SingleBits(REX_FMULS(level12, double(REX_LOAD_D_F32(in, 16))))));
  }
  const u32 level20 = GetW(base, in + 20u);
  C3_ST(BANJO_HOT_STORE_D_U32_C(out, 64, SingleBits(REX_FMULS_L(Hundredths(level20), hundredth))));
  const u32 most_a = u32(REX_RO_U32(0x820EFC44, 0x12Cu));
  const double thousand = SingleValue(REX_RO_U32(0x82001194, 0x447A0000));
  double ms_a = REX_FMULS(double(REX_LOAD_D_F32(in, 24)), thousand);
  const double limit_a = double(float(double(i64(u64(most_a)))));
  if (!(ms_a < limit_a) && !Unordered(ms_a, limit_a)) ms_a = REX_FSUBS_L(limit_a, one);
  if (!(ms_a > one) && !Unordered(ms_a, one)) ms_a = one;
  C3_ST(BANJO_HOT_STORE_D_U32_C(out, 0, u32(u64(rex::ppc::fctidz(ms_a)))));
  const u32 level28 = GetW(base, in + 28u);
  ctx.r3.s64 = i64(s32(level28));
  C3_ST(BANJO_HOT_STORE_D_U32_C(out, 68, SingleBits(REX_FMULS_L(Hundredths(level28), hundredth))));
  const u32 most_b = u32(REX_RO_U32(0x820EFC48, 0x55u));
  double ms_b = REX_FMULS(double(REX_LOAD_D_F32(in, 32)), thousand);
  const double limit_b = double(float(double(i64(u64(most_b)))));
  if (!(ms_b < limit_b) && !Unordered(ms_b, limit_b)) ms_b = REX_FSUBS_L(limit_b, one);
  C3_ST(BANJO_HOT_STORE_D_U32_C(out, 4, u32(u64(rex::ppc::fctidz(ms_b)))));
  const double density = REX_FMULS(double(REX_LOAD_D_F32(in, 36)), SingleValue(REX_RO_U32(0x82001170, 0x3E19999A)));
  const u32 whole = u32(u64(rex::ppc::fctidz(density)));
  C3_ST(BANJO_HOT_STORE_D_U32_C(out, 24, whole));
  C3_ST(BANJO_HOT_STORE_D_U32_C(out, 28, whole));
  C3_ST(BANJO_HOT_STORE_D_U32_C(out, 76, QuietBits(GetW(base, in + 40u))));
  C3_ST(BANJO_HOT_STORE_D_U32_C(out, 52, QuietBits(GetW(base, in + 44u))));
  ctx.r1.u32 = sp0;
  return true;
}
}  // namespace n_82416CC0

// sub_824384E0: the engine's timing estimator (this), run once a period. It keeps a smoothed share of late blocks for each of 25 lead
// settings (doubles at this+80) and moves the lead by one step when the neighbouring setting is nearer the target.
//   * The period's share = the late count this[312] over the block count this[304] (at most 1), blended into the entry of the current
//     setting (the half word this[64] less this[68]) with the weight this[288] x blocks (at most 1, kept at this[296]); both counts
//     are cleared.
//   * Entry below the target this[280]: unless the setting is the lowest, and when the entry below is nearer the target, the lead
//     this[40] goes down by 20 (this[64] = lead / 20). Then, if a block is waiting in the list at this+372, the time base this[16]
//     goes up by 20 and the list is serviced (sub_82437D78); when the time base has passed the first block's time, a block that is
//     due exactly 20 later makes the first block move from the waiting list to the list at this+364, else the first block's time
//     moves on by 20.
//   * Entry at or above the target: unless the setting is the highest, and when the entry above is nearer the target, the time base
//     goes down by 20 (not below zero) and the lead up by 20.
namespace n_824384E0 {
template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::pgr3_sdk_audio_c3;
  if (!PGR3_C3_ON_824384E0) [[unlikely]] return false;
  const u64 self64 = ctx.r3.u64;
  const u32 self = u32(self64);
  const u32 sp0 = ctx.r1.u32;
  ctx.r1.u32 = sp0 - 160u;
  const auto Abs = [](double v) { PPCRegister a{}, b{}; b.f64 = v; REX_FABS(a, b); return a.f64; };
  const auto EntryOf = [&](u32 setting, u32 shift) { return u32((setting + shift) << 3) + self; };   // the entries start at +80
  const double late = double(i64(u64(GetW(base, self + 312u))));
  const double blocks = double(i64(u64(GetW(base, self + 304u))));
  const u32 setting = GetH(base, self + 64u) - GetH(base, self + 68u);
  const double one = DoubleValue(REX_RO_U64(0x82001268, 0x3FF0000000000000ull));
  ctx.fpscr.disableFlushMode();
  const double share = (late / blocks) < one ? late / blocks : one;
  double weight = REX_LOAD_D_F64(self, 288) * blocks;
  if (!(weight < one)) weight = one;
  const double keep = one - weight;
  const double add = weight * share;
  const u32 entry = EntryOf(setting, 10u);
  C3_ST(BANJO_HOT_STORE_D_U64_C(self, 296, std::bit_cast<u64>(weight)));
  const double blended = std::fma(keep, REX_LOAD_F64(entry), add);
  C3_ST(BANJO_HOT_STORE_U64_C(entry, std::bit_cast<u64>(blended)));
  C3_ST(BANJO_HOT_STORE_D_U32_C(self, 304, 0u));
  const double target = REX_LOAD_D_F64(self, 280);
  C3_ST(BANJO_HOT_STORE_D_U32_C(self, 312, 0u));
  const double now = DoubleValue(REX_LOAD_U64(entry));
  if (now < target) {
    if (setting != 0) {
      const double off_now = now - target;
      const double off_below = DoubleValue(REX_LOAD_U64(EntryOf(setting, 9u))) - target;
      if (Abs(off_below) < Abs(off_now)) {
        const u32 waiting = self + 372u;
        const u64 lead = GetQ(base, self + 40u) - 20u;
        const u32 head = GetW(base, waiting);
        C3_ST(BANJO_HOT_STORE_D_U64_C(self, 40, lead));
        C3_ST(BANJO_HOT_STORE_D_U16_C(self, 64, uint16_t(rex::ppc::divdu(lead, u64(20)))));
        if (head != 0) {
          const u64 time_base = GetQ(base, self + 16u) + 20u;
          ctx.r3.u64 = self64 + 372u;
          const u32 first = GetW(base, head);
          const u64 first_time = GetQ(base, first + 24u);
          C3_ST(BANJO_HOT_STORE_D_U64_C(self, 16, time_base));
          C3_CALL(C::sub_82437D78(ctx, base, s));
          if (ctx.r3.u32 != 0 && GetQ(base, self + 16u) > first_time) {
            bool due = false;
            for (u32 node = GetW(base, waiting); node != 0; node = GetW(base, node + 4u)) {
              const u64 time = GetQ(base, GetW(base, node) + 24u);
              if (time > first_time + 20u) break;
              if (time == first_time + 20u) due = true;
            }
            if (due) {
              const u32 front = GetW(base, waiting);
              if (front != 0) {
                if (front == GetW(base, waiting + 4u)) C3_ST(BANJO_HOT_STORE_D_U32_C(waiting, 4, 0u));
                C3_ST(BANJO_HOT_STORE_D_U32_C(waiting, 0, GetW(base, front + 4u)));
                C3_ST(BANJO_HOT_STORE_D_U32_C(front, 4, 0u));
              }
              const u32 ready = self + 364u;
              C3_ST(BANJO_HOT_STORE_D_U32_C(head, 4, 0u));
              const u32 last = GetW(base, ready + 4u);
              if (last != 0) C3_ST(BANJO_HOT_STORE_D_U32_C(last, 4, head));
              else C3_ST(BANJO_HOT_STORE_D_U32_C(ready, 0, head));
              C3_ST(BANJO_HOT_STORE_D_U32_C(ready, 4, head));
            } else {
              C3_ST(BANJO_HOT_STORE_D_U64_C(first, 24, GetQ(base, first + 24u) + 20u));
            }
          }
        }
      }
    }
  } else if (setting + 1u < 25u) {
    const double off_now = now - target;
    const double off_above = REX_LOAD_F64(EntryOf(setting, 11u)) - target;
    if (Abs(off_above) < Abs(off_now)) {
      const u64 time_base = GetQ(base, self + 16u);
      if (time_base != 0) {
        C3_ST(BANJO_HOT_STORE_D_U64_C(self, 16, time_base - 20u));
        const u64 lead = GetQ(base, self + 40u) + 20u;
        C3_ST(BANJO_HOT_STORE_D_U64_C(self, 40, lead));
        C3_ST(BANJO_HOT_STORE_D_U16_C(self, 64, uint16_t(rex::ppc::divdu(lead, u64(20)))));
      }
    }
  }
  ctx.r1.u32 = sp0;
  return true;
}
}  // namespace n_824384E0

// sub_8240FEE8: a read-out of the reverb object (this, what r4, out r6), under the spin lock.
//   what 2: *out = the room's level, the float at this + this[16][4] + 108, as it is shown (times 100, then times 0.01).
//   what 3: *out = the share of the processor the effect used since the last call: the time counter at this+313928 over the time
//           now (sub_823C1C40 into the frame), over the block counter at this+313936 times the block's length (1 / 187.5 s). Both
//           counters are cleared.
//   Anything else: E_INVALIDARG. Returns 0 otherwise.
namespace n_8240FEE8 {
template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::pgr3_sdk_audio_c3;
  if (!PGR3_C3_ON_8240FEE8) [[unlikely]] return false;
  const u32 self = ctx.r3.u32, out = ctx.r6.u32;
  const u32 what = ctx.r4.u32 & 0xFFu;
  if (what != 2u && what != 3u) {
    ctx.r3.u64 = kEInvalidArg;
    return true;
  }
  const u32 sp0 = ctx.r1.u32, frame = sp0 - 176u;
  ctx.r1.u32 = frame;
  u32 depth = 0;
  u64 irql = 0;
  if (what == 2u) {
    if (!SpinEnter<C>(ctx, base, s, depth, irql)) [[unlikely]] return true;
    const u32 room = GetW(base, GetW(base, self + 16u) + 4u) + self;
    ctx.fpscr.disableFlushMode();
    const double percent = REX_FMULS(double(REX_LOAD_D_F32(room, 108)), SingleValue(REX_RO_U32(0x82001180, 0x42C80000)));
    if (!SpinLeaveHeld<C>(ctx, base, s, depth, irql)) [[unlikely]] return true;
    ctx.fpscr.disableFlushMode();
    C3_ST(BANJO_HOT_STORE_D_U32_C(out, 0, SingleBits(REX_FMULS_L(percent, SingleValue(REX_RO_U32(0x820011E0, 0x3C23D70A))))));
  } else {
    const u32 used_time = self + 313928u, block_count = self + 313936u;
    ctx.r3.s64 = i64(frame) + 80;
    C3_CALL(C::__imp__sub_823C1C40(ctx, base, s));
    if (!SpinEnter<C>(ctx, base, s, depth, irql)) [[unlikely]] return true;
    const double now = double(i64(GetQ(base, frame + 80u)));
    const double used = double(i64(GetQ(base, used_time)));
    const double blocks = double(i64(GetQ(base, block_count)));
    ctx.fpscr.disableFlushMode();
    const double share = used / now;
    const double span = blocks * DoubleValue(REX_RO_U64(0x820EF9C8, 0x3F75D867C3ECE2A5ull));
    const double load = double(float(share / span));
    C3_ST(BANJO_HOT_STORE_D_U32_C(out, 0, SingleBits(load)));
    C3_ST(BANJO_HOT_STORE_D_U64_C(used_time, 0, u64(0)));
    C3_ST(BANJO_HOT_STORE_D_U64_C(block_count, 0, u64(0)));
    if (!SpinLeaveNow<C>(ctx, base, s)) [[unlikely]] return true;
  }
  ctx.r3.u64 = 0;
  ctx.r1.u32 = sp0;
  return true;
}
}  // namespace n_8240FEE8

// sub_82415200: the reverb's parameter set-up (this: the effect's state; r4: the 84-byte parameter block, kept as a copy at this+4).
// Everything in the network is derived from the block and the sample rate this[88]:
//   * the room's size (the float at +80) gives two scales, `size` and `scale` (twice it), held to 0.3 .. 1; the float at +76 (0 .. 100)
//     opens the network's four sections one after the other (`q1` .. `q4`, each 0 .. 1 over a quarter of its range);
//   * every delay line's length is a table size near scale x a base length (sub_8241DF70 finds it; some may not be 0), stored at the
//     head of its record, with length - 1 beside it where the line is read at its end;
//   * the decay time (the float at +72) over the mean loop length gives the feedback gain: the root (sub_82479358) of half of
//     10 ^ (-3 / (time / (half the sum of the lengths / rate))), the power by the C runtime's pow (sub_8247A498); half of it is the
//     cross-feed gain;
//   * the diffusion, density and filter settings (the words at +8 .. +44) index the library's coefficient tables;
//   * the four output levels are 10 ^ (dB / 20) of the float at +68 times a table gain, and this[96] that of the float at +64;
//   * the two shelving filters at this+131240 / +131272 are designed again (sub_82414DA0) after each of their three settings;
//   * the pre-delay (the word at +0) and the rear delay (+48), in milliseconds, become sample counts for two delay lines each; a
//     line that is at rest (read and write positions equal) starts at the new length with a gain of 1.
// Every multiply, divide and rounding is the tree's form of the original instruction, in the original's order; a comparison with a
// NaN goes the way the original's branches send it. Returns with r3 as the original leaves it (the rear delay's word when that is
// not zero, else what the last call returned).
#define C3_SIZE(whole) do { ctx.r3.u64 = (whole); C3_CALL(C::__imp__sub_8241DF70(ctx, base, s)); } while (0)
#define C3_POW10(exponent) do { ctx.f1.u64 = GetQ(base, 0x820D3788u); ctx.f2.f64 = (exponent); C3_CALL(C::sub_8247A498(ctx, base, s)); } while (0)
#define C3_F(address, value) C3_ST(BANJO_HOT_STORE_U32_C((address), SingleBits(value)))
#define C3_W(address, value) C3_ST(BANJO_HOT_STORE_U32_C((address), u32(value)))
namespace n_82415200 {
template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::pgr3_sdk_audio_c3;
  if (!PGR3_C3_ON_82415200) [[unlikely]] return false;
  // the image's constants, by address
  constexpr u32 kMilli = 0x82001218u, kOne = 0x820EFC60u, kZero = 0x820EFC5Cu, kFifty = 0x82001370u, kSeventyFive = 0x820F0958u,
                kTwentyFive = 0x82003A20u, kHundredth = 0x820011E0u, kRoomSlope = 0x820EFC74u, kRoomBase = 0x82001E9Cu,
                kPerRate = 0x820F095Cu, kLeast = 0x82001258u, kTwo = 0x82000F64u, kQuarter = 0x82001288u, kHalf = 0x82001090u,
                kEighth = 0x82003B98u, kCross = 0x820F0900u, kCrossBase = 0x82001338u, kFifth = 0x820EFC70u, kTwoFifths = 0x820EFC74u,
                kThreeFifths = 0x820EFC84u;
  constexpr u32 kMinusThree = 0x820F0908u, kHalfD = 0x8200C0B0u, kTwentieth = 0x820EC220u;
  const u64 self64 = ctx.r3.u64;
  const u32 self = u32(self64), par = ctx.r4.u32;
  const auto KS = [&](u32 address) { return SingleValue(GetW(base, address)); };
  const auto KD = [&](u32 address) { return DoubleValue(GetQ(base, address)); };
  const auto At = [&](u32 address) { return double(REX_LOAD_F32(address)); };
  const auto Whole = [](double v) { return u64(u32(u64(rex::ppc::fctidz(v)))); };
  const auto Count = [](u32 n) { return double(float(double(i64(u64(n))))); };
  const auto Neg = [](double v) { PPCRegister a{}, b{}; b.f64 = v; REX_FNEG(a, b); return a.f64; };
  const auto Less = [](double a, double b) { return !(a >= b); };      // the original's "less or unordered"
  const u32 sp0 = ctx.r1.u32;
  ctx.r1.u32 = sp0 - 432u;

  for (u32 i = 0; i < 21u; ++i) C3_W(self + 4u + 4u * i, GetW(base, par + 4u * i));

  // the decay lines' common length, from the word at +4 (milliseconds)
  const u32 decay_ms = GetW(base, par + 4u);
  u64 whole = 1;
  if (decay_ms != 0) {
    ctx.fpscr.disableFlushMode();
    const double rate = double(REX_LOAD_D_F32(self, 88));
    whole = Whole(REX_FMULS(REX_FMULS(rate, Count(decay_ms)), KS(kMilli)));
  }
  C3_SIZE(whole);
  const u32 common = ctx.r3.u32 > 4095u ? 4095u : ctx.r3.u32;
  C3_W(self + 192452u, common);
  C3_W(self + 171784u, common);
  C3_W(self + 237664u, common);
  ctx.fpscr.disableFlushMode();
  C3_W(self + 282880u, common);

  // the room's size and the four sections
  const double room = double(REX_LOAD_D_F32(par, 80));
  double per_rate;
  if (Less(room, KS(kFifty))) {
    const double rate = double(REX_LOAD_D_F32(self, 88));
    per_rate = REX_FMULS(REX_FMULS(REX_FMULS(REX_FMADDS_KNOWN(room, KS(kRoomSlope), KS(kRoomBase)), KS(kHundredth)), rate), KS(kPerRate));
  } else {
    const double rate = double(REX_LOAD_D_F32(self, 88));
    per_rate = REX_FMULS(REX_FMULS(REX_FMULS(room, KS(kHundredth)), rate), KS(kPerRate));
  }
  const double size = per_rate < KS(kLeast) ? KS(kLeast) : per_rate;
  const double doubled = REX_FMULS(size, KS(kTwo));
  const double scale = doubled < KS(kLeast) ? KS(kLeast) : doubled > KS(kOne) ? KS(kOne) : doubled;
  const double opening = double(REX_LOAD_D_F32(par, 76));
  double q1 = KS(kOne), q2 = KS(kOne), q3 = KS(kOne), q4 = KS(kZero);
  if (Less(opening, KS(kSeventyFive))) {
    if (Less(opening, KS(kFifty))) {
      if (Less(opening, KS(kTwentyFive))) {
        q1 = REX_FMULS(opening, KS(kQuarter));
        q2 = KS(kZero);
      } else {
        q2 = REX_FMULS(REX_FSUBS(opening, KS(kTwentyFive)), KS(kQuarter));
      }
      q3 = KS(kZero);
    } else {
      q3 = REX_FMULS(REX_FSUBS(opening, KS(kFifty)), KS(kQuarter));
    }
  } else {
    q4 = REX_FMULS(REX_FSUBS(opening, KS(kSeventyFive)), KS(kQuarter));
  }

  // the delay lines' lengths
  const u64 early_a = Whole(REX_FMULS(scale, KS(0x820F0954u)));
  C3_SIZE(early_a);
  const u32 line1 = ctx.r3.u32;
  const double early_b = REX_FMULS_L(scale, KS(0x820F0950u));
  C3_W(self + 131312u, line1);
  C3_W(self + 131324u, line1 - 1u);
  C3_SIZE(Whole(early_b));
  const u32 line2 = ctx.r3.u32;
  C3_W(self + 133940u, line2);
  C3_W(self + 133952u, line2 - 1u);
  const double spread = Count(GetW(base, par + 4u) != 0 ? 9u : 1020u);
  const u64 early_c = Whole(REX_FMULS_L(spread, scale));
  C3_SIZE(early_c);
  C3_W(self + 145296u, ctx.r3.u32);
  C3_SIZE(early_a);
  const u32 line4 = ctx.r3.u32;
  const double early_d = REX_FMULS_L(scale, KS(0x820F094Cu));
  C3_W(self + 149444u, line4 - 1u);
  C3_W(self + 149432u, line4);
  C3_SIZE(Whole(early_d));
  const u32 line5 = ctx.r3.u32;
  C3_W(self + 152060u, line5);
  C3_W(self + 152072u, line5 - 1u);
  C3_SIZE(early_c);
  const u32 line6 = ctx.r3.u32;
  const double fourth = REX_FMULS_L(q4, scale);
  C3_W(self + 163416u, line6);
  C3_SIZE(Whole(REX_FMULS(fourth, KS(0x820F0948u))));
  const u32 line7 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  const double len8 = REX_FMULS_L(scale, KS(0x820F0944u));
  C3_W(self + 167544u, line7);
  C3_SIZE(Whole(len8));
  const u32 line8 = ctx.r3.u32;
  const double fourth_size = REX_FMULS_L(q4, size);
  C3_W(self + 169616u, line8);
  C3_SIZE(Whole(REX_FMULS(fourth_size, KS(0x820F0940u))));
  const u32 line9 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  const double len10 = REX_FMULS_L(fourth, KS(0x820F093Cu));
  C3_W(self + 171772u, line9);
  C3_SIZE(Whole(len10));
  const u32 line10 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  const double len11 = REX_FMULS_L(scale, KS(0x82042A64u));
  C3_W(self + 188212u, line10);
  C3_SIZE(Whole(len11));
  const u32 line11 = ctx.r3.u32;
  const double third_size = REX_FMULS_L(q3, size);
  C3_W(self + 190284u, line11);
  C3_SIZE(Whole(REX_FMULS(third_size, KS(0x820F0938u))));
  const u32 line12 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  const double second = REX_FMULS_L(q2, scale);
  C3_W(self + 192440u, line12);
  C3_SIZE(Whole(REX_FMULS(second, KS(0x820F0934u))));
  const u32 line13 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  const double third = REX_FMULS_L(q3, scale);
  C3_W(self + 208880u, line13);
  C3_SIZE(Whole(REX_FMULS(third, KS(0x820F0930u))));
  const u32 line14 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  const double len15 = REX_FMULS_L(scale, KS(0x820F092Cu));
  C3_W(self + 217096u, line14 - 1u);
  C3_SIZE(Whole(len15));
  C3_W(self + 225316u, ctx.r3.u32);
  C3_SIZE(Whole(REX_FMULS_L(fourth, KS(0x820F0928u))));
  const u32 line16 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  const double first_size = REX_FMULS_L(q1, size);
  C3_W(self + 233532u, line16);
  C3_SIZE(Whole(REX_FMULS(first_size, KS(0x820F0924u))));
  const u32 line17 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  const double len18 = REX_FMULS_L(second, KS(0x820F0920u));
  C3_W(self + 237652u, line17);
  C3_SIZE(Whole(len18));
  const u32 line18 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  const double len19 = REX_FMULS_L(third, KS(0x820F091Cu));
  C3_W(self + 254096u, line18);
  C3_SIZE(Whole(len19));
  const u32 line19 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  const double len20 = REX_FMULS_L(fourth, KS(0x820F0918u));
  C3_W(self + 262312u, line19);
  C3_SIZE(Whole(len20));
  const u32 line20 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;
  const double len21 = REX_FMULS_L(fourth, KS(0x820F0914u));
  C3_W(self + 270532u, line20);
  C3_SIZE(Whole(len21));
  C3_W(self + 278748u, ctx.r3.u32);
  C3_SIZE(Whole(REX_FMULS_L(size, KS(0x820F0910u))));
  const u32 line22 = ctx.r3.u32 != 0 ? ctx.r3.u32 : 1u;

  // the feedback gain from the decay time over the mean loop
  u32 loop = GetW(base, self + 278748u) + GetW(base, self + 270532u);
  loop += GetW(base, self + 254096u);
  loop += GetW(base, self + 233532u);
  loop += GetW(base, self + 225316u);
  const double rate = double(REX_LOAD_D_F32(self, 88));
  loop += GetW(base, self + 217096u);
  loop += GetW(base, self + 237652u);
  loop += GetW(base, self + 262312u);
  loop += GetW(base, self + 208880u);
  loop += GetW(base, self + 192440u);
  loop += GetW(base, self + 190284u);
  loop += GetW(base, self + 188212u);
  loop += GetW(base, self + 171772u);
  loop += GetW(base, self + 169616u);
  loop += GetW(base, self + 167544u);
  loop += line22;
  C3_W(self + 282868u, line22);
  const double decay_time = double(REX_LOAD_D_F32(par, 72));
  const double loop_time = REX_FDIVS(Count(loop >> 1), rate);
  const double loops = decay_time / loop_time;
  C3_POW10(KD(kMinusThree) / loops);
  ctx.fpscr.disableFlushMode();
  ctx.f1.f64 = ctx.f1.f64 * KD(kHalfD);
  C3_CALL(C::sub_82479358(ctx, base, s));

  // the coefficient tables
  const u32 set16 = GetW(base, par + 16u);
  const double feedback = double(float(ctx.f1.f64));
  const u32 set8 = GetW(base, par + 8u), set12 = GetW(base, par + 12u);
  const double in_gain = At((set8 << 2) + 0x820EFE68u);
  const double level_a = At((set16 << 2) + 0x820EFFE8u);
  const double damp_a = At((set16 << 2) + 0x820EFD30u);
  const double tap_l = At((set12 << 2) + 0x820EFEE8u);
  const double tap_r = At((set8 << 2) + 0x820EFF68u);
  const double cross = REX_FMULS(feedback, KS(kHalf));
  const double tone_a = At((set16 << 2) + 0x820EFDE8u);
  const u32 set28 = GetW(base, par + 28u), set24 = GetW(base, par + 24u), set32 = GetW(base, par + 32u), set20 = GetW(base, par + 20u);
  const double absorb = REX_FNEG_FUSED(REX_FMADDS_KNOWN(feedback, KS(kCross), -KS(kCrossBase)));
  const double in_gain2 = At((set12 << 2) + 0x820EFE68u);
  const double tap_l2 = At((set8 << 2) + 0x820EFEE8u);
  const double tap_r2 = At((set12 << 2) + 0x820EFF68u);
  const u32 set40 = GetW(base, par + 40u), set36 = GetW(base, par + 36u), set44 = GetW(base, par + 44u);
  const double diffuse_a = At((set24 << 2) + 0x820F08B8u);
  const u32 pre_ms = GetW(base, par);
  const double tone_b = At((set20 << 2) + 0x820EFDE8u);
  const double level_a8 = REX_FMULS(level_a, KS(kEighth));
  const double tone_b_out = REX_FMULS(tone_b, absorb);
  const double diffuse_b = At((set28 << 2) + 0x820F08B8u);
  const double tone_a_out = REX_FMULS(tone_a, absorb);
  const double cross_back = Neg(cross);
  const double damp_a_out = REX_FMULS(damp_a, absorb);
  const double damp_b = At((set20 << 2) + 0x820EFD30u);
  const double level_b = At((set20 << 2) + 0x820EFFE8u);
  const double damp_b_out = REX_FMULS(damp_b, absorb);
  const double tone_a8 = REX_FMULS(tone_a_out, KS(kEighth));
  const double level_b8 = REX_FMULS(level_b, KS(kEighth));
  const u32 by_density = (set32 * 10u + set36) << 2, by_shape = (set40 * 15u + set44) << 2;
  const double late_a = At(by_density + 0x820F0068u);
  const double late_b = At((set44 << 2) + 0x820EFDACu);
  const double late_c = At(by_density + 0x820F0270u);
  const double tone_b8 = REX_FMULS(tone_b_out, KS(kEighth));
  const double late_d = At(by_shape + 0x820F0478u);
  const double late_e = At(by_shape + 0x820F0698u);
  const double late_f = At((set44 << 2) + 0x820EFCF4u);

  // the pre-delay: two lines take the new length; one at rest starts at it with a gain of 1
  u32 pre = 1u;
  if (pre_ms != 0) {
    const double rate_now = double(REX_LOAD_D_F32(self, 88));
    pre = u32(Whole(REX_FMULS(REX_FMULS(Count(pre_ms), rate_now), SingleValue(QuietBits(GetW(base, kMilli))))));
  }
  for (const u32 line : {self + 104u, self + 65672u}) {
    const u32 reading = GetW(base, line + 12u), writing = GetW(base, line + 8u);
    C3_W(line + 16u, pre);
    if (reading == writing) {
      C3_W(line + 8u, pre);
      C3_W(line + 4u, QuietBits(GetW(base, kOne)));
    }
  }

  // the coefficients into their records
  const double diffuse_a_back = Neg(diffuse_a);
  C3_W(self + 131316u, QuietBits(GetW(base, kFifth)));
  C3_W(self + 131328u, QuietBits(GetW(base, kTwoFifths)));
  C3_F(self + 131340u, in_gain);
  C3_F(self + 133412u, diffuse_a);
  C3_F(self + 133408u, diffuse_a_back);
  C3_W(self + 133944u, QuietBits(GetW(base, kFifth)));
  C3_W(self + 133956u, QuietBits(GetW(base, kThreeFifths)));
  C3_F(self + 133968u, level_a8);
  C3_F(self + 142184u, diffuse_a);
  C3_F(self + 142180u, diffuse_a_back);
  C3_F(self + 143232u, diffuse_a);
  C3_F(self + 143228u, diffuse_a_back);
  C3_F(self + 131304u, tap_l);
  C3_F(self + 145300u, damp_a_out);
  C3_W(self + 149436u, QuietBits(GetW(base, kFifth)));
  C3_F(self + 131308u, tap_r);
  C3_F(self + 145312u, tone_a_out);
  C3_W(self + 149448u, QuietBits(GetW(base, kTwoFifths)));
  C3_F(self + 149460u, in_gain2);
  C3_F(self + 151532u, diffuse_a);
  C3_F(self + 151528u, diffuse_a_back);
  C3_F(self + 152064u, rex::ppc::SingleToDoublePure(GetW(base, kFifth)));
  C3_F(self + 152076u, rex::ppc::SingleToDoublePure(GetW(base, kThreeFifths)));
  const double diffuse_b_back = Neg(diffuse_b);
  C3_F(self + 152088u, level_b8);
  C3_F(self + 160304u, diffuse_a);
  C3_F(self + 160300u, diffuse_a_back);
  C3_F(self + 161352u, diffuse_a);
  C3_F(self + 161348u, diffuse_a_back);
  C3_F(self + 163432u, tone_b_out);
  C3_F(self + 163420u, damp_b_out);
  C3_F(self + 149424u, tap_l2);
  C3_F(self + 149428u, tap_r2);
  C3_F(self + 167552u, diffuse_b);
  C3_F(self + 167548u, diffuse_b_back);
  C3_F(self + 169624u, diffuse_b);
  C3_F(self + 169620u, diffuse_b_back);
  C3_F(self + 171756u, late_f);
  C3_F(self + 171692u, late_a);
  C3_F(self + 171716u, late_b);
  C3_F(self + 171720u, late_c);
  C3_F(self + 171724u, late_d);
  C3_F(self + 171752u, late_e);
  C3_F(self + 188192u, feedback);
  C3_F(self + 188220u, diffuse_b);
  C3_F(self + 188216u, diffuse_b_back);
  C3_F(self + 190292u, diffuse_b);
  C3_F(self + 190288u, diffuse_b_back);
  C3_F(self + 192360u, late_a);
  C3_F(self + 192424u, late_f);
  C3_F(self + 192384u, late_b);
  C3_F(self + 192388u, late_c);
  C3_F(self + 192392u, late_d);
  C3_F(self + 192420u, late_e);
  C3_F(self + 208860u, feedback);
  C3_F(self + 233540u, diffuse_b);
  C3_F(self + 233536u, diffuse_b_back);
  C3_F(self + 254076u, cross);
  C3_F(self + 254080u, cross);
  C3_F(self + 278756u, diffuse_b);
  C3_F(self + 278752u, diffuse_b_back);
  C3_F(self + 299292u, cross_back);
  C3_F(self + 299296u, cross_back);

  // the output levels
  C3_POW10(double(REX_LOAD_D_F32(par, 68)) * KD(kTwentieth));
  ctx.fpscr.disableFlushMode();
  C3_F(self + 171788u, REX_FMULS_L(double(float(ctx.f1.f64)), level_a));
  C3_POW10(double(REX_LOAD_D_F32(par, 68)) * KD(kTwentieth));
  ctx.fpscr.disableFlushMode();
  C3_F(self + 192456u, REX_FMULS_L(double(float(ctx.f1.f64)), level_b));
  C3_POW10(double(REX_LOAD_D_F32(par, 68)) * KD(kTwentieth));
  ctx.fpscr.disableFlushMode();
  C3_F(self + 237668u, REX_FMULS_L(double(float(ctx.f1.f64)), tone_a8));
  C3_POW10(double(REX_LOAD_D_F32(par, 68)) * KD(kTwentieth));
  ctx.fpscr.disableFlushMode();
  C3_F(self + 282884u, REX_FMULS_L(double(float(ctx.f1.f64)), tone_b8));
  C3_POW10(double(REX_LOAD_D_F32(par, 64)) * KD(kTwentieth));
  ctx.fpscr.disableFlushMode();
  const double out_diffuse = REX_FMULS_L(diffuse_b, KS(kThreeFifths));
  C3_F(self + 96u, double(float(ctx.f1.f64)));
  const double out_diffuse_back = Neg(out_diffuse);
  for (const u32 stage : {299316u, 301388u, 303460u, 305532u, 307604u, 309676u}) {
    C3_F(self + stage + 4u, out_diffuse);
    C3_F(self + stage, out_diffuse_back);
  }

  // the two shelving filters: each of three settings, then the design
  for (const u32 filter : {131240u, 131272u}) {
    for (const u32 field : {4u, 8u, 12u}) {
      C3_W(self + filter + field, QuietBits(GetW(base, par + 48u + field)));
      ctx.r3.u64 = self64 + filter;
      C3_CALL(C::sub_82414DA0(ctx, base, s));
    }
  }

  // the rear delay, as the pre-delay
  const u32 rear_ms = GetW(base, par + 48u);
  u32 rear = 1u;
  if (rear_ms != 0) {
    ctx.fpscr.disableFlushMode();
    const double rate_now = double(REX_LOAD_D_F32(self, 88));
    ctx.r3.u64 = rear_ms;
    rear = u32(Whole(REX_FMULS(REX_FMULS(Count(rear_ms), rate_now), SingleValue(QuietBits(GetW(base, kMilli))))));
  }
  for (const u32 line : {self + 311744u, self + 312800u}) {
    const u32 reading = GetW(base, line + 12u), writing = GetW(base, line + 8u);
    C3_W(line + 16u, rear);
    if (reading == writing) {
      C3_W(line + 8u, rear);
      C3_W(line + 4u, QuietBits(GetW(base, kOne)));
    }
  }
  ctx.r1.u32 = sp0;
  return true;
}
}  // namespace n_82415200
#undef C3_SIZE
#undef C3_POW10
#undef C3_F
#undef C3_W

// sub_82416098: the reverb effect's default state (this: the effect's state). It is one long list of stores with no decisions in it:
// the vtable word, the public parameters (delay counts, the 48000 Hz rate, the levels), and then, record by record, every delay
// line, all-pass and filter stage of the reverb network: its length in samples, its coefficients and a cleared position, each record
// finished by the library's routine that clears that kind of delay line (sub_82414F08 / F70 / FD8 / 82415040 / A8 / 82415110 / 78)
// or, for the two shelving filters, by sub_82414DA0, which derives their coefficients from half the sample rate. Four feedback gains
// are 10^0 (the C runtime's pow, as the original calls it) times a constant. The values are the image's own constants, read from the
// image at run time; the list gives each store in the original's order (tabulated from the listing by
// natives-work/pgr3/real/c3/sym3.py and gen6098.py). Returns this.
//   W: a word.  K: a single taken over bit for bit.  D: a single stored from a double.  Wide / SingleValue: a single's bits as a double.
#define W(off, v) C3_ST(BANJO_HOT_STORE_U32_C(self + (off), u32(v)))
#define K(off, single_bits) C3_ST(BANJO_HOT_STORE_U32_C(self + (off), QuietBits(single_bits)))
#define D(off, value) C3_ST(BANJO_HOT_STORE_U32_C(self + (off), SingleBits(value)))
#define Wide(single_bits) rex::ppc::SingleToDoublePure(single_bits)
namespace n_82416098 {
template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::pgr3_sdk_audio_c3;
  if (!PGR3_C3_ON_82416098) [[unlikely]] return false;
  // the image's single-precision constants this function reads, named by their values
  constexpr u32 k0_05 = 0x82000CBCu;
  constexpr u32 kMinus0_5 = 0x8200108Cu;
  constexpr u32 k0_5 = 0x82001090u;
  constexpr u32 k0_3 = 0x82001258u;
  constexpr u32 k5000 = 0x820EFC58u;
  constexpr u32 k0 = 0x820EFC5Cu;
  constexpr u32 k1 = 0x820EFC60u;
  constexpr u32 k100 = 0x820EFC64u;
  constexpr u32 k48000 = 0x820EFC68u;
  constexpr u32 k0_2 = 0x820EFC70u;
  constexpr u32 k0_4 = 0x820EFC74u;
  constexpr u32 kMinus0_001 = 0x820EFC78u;
  constexpr u32 k0_375 = 0x820EFC7Cu;
  constexpr u32 k0_6 = 0x820EFC84u;
  constexpr u32 kMinus0_7 = 0x820EFC94u;
  constexpr u32 k0_04375 = 0x820EFC98u;
  constexpr u32 kMinus0_0125 = 0x820EFC9Cu;
  constexpr u32 kMinus0_0675 = 0x820EFCA0u;
  constexpr u32 kMinus0_99845 = 0x820EFCA4u;
  constexpr u32 k0_23906 = 0x820EFCA8u;
  constexpr u32 k0_98453 = 0x820EFCACu;
  constexpr u32 kMinus0_0901 = 0x820EFCB0u;
  constexpr u32 k0_2006 = 0x820EFCB4u;
  constexpr u32 k0_76094 = 0x820EFCB8u;
  constexpr u32 k0_618 = 0x820EFCBCu;
  constexpr u32 k0_9999 = 0x820EFCC4u;
  constexpr u32 kMinus0_3 = 0x820EFCE8u;
  constexpr u32 k0_309 = 0x820EFCECu;
  constexpr u32 kMinus0_309 = 0x820F0964u;
  constexpr u32 kMinus0_618 = 0x820F0968u;
  constexpr u32 kMinus0_375 = 0x820F096Cu;
  const u64 self64 = ctx.r3.u64;
  const u32 self = u32(self64);
  const u32 sp0 = ctx.r1.u32;
  ctx.r1.u32 = sp0 - 304u;
  W(0, 0x820EFC40u);
  K(56, GetW(base, k5000));
  W(4, 5u);
  W(8, 5u);
  K(60, GetW(base, k0));
  W(12, 6u);
  K(64, GetW(base, k0));
  W(16, 6u);
  K(68, GetW(base, k0));
  W(28, 8u);
  K(72, GetW(base, k0));
  W(32, 8u);
  K(76, GetW(base, k1));
  W(36, 8u);
  W(40, 4u);
  K(80, GetW(base, k100));
  W(44, 8u);
  K(84, GetW(base, k100));
  W(48, 4u);
  W(52, 5u);
  K(88, GetW(base, k48000));
  ctx.fpscr.disableFlushMode();
  D(92, Wide(GetW(base, k1)));
  ctx.f2.u64 = GetQ(base, 0x82003090u);
  ctx.f1.u64 = GetQ(base, 0x820D3788u);
  C3_CALL(C::sub_8247A498(ctx, base, s));
  ctx.fpscr.disableFlushMode();
  const double level = double(float(ctx.f1.f64));
  D(96, level);
  W(100, 0u);
  K(104, GetW(base, k48000));
  K(108, GetW(base, k0));
  W(112, 40u);
  K(124, GetW(base, k0));
  W(116, 40u);
  W(120, 40u);
  K(132, GetW(base, k0));
  W(128, 0u);
  ctx.r3.u64 = self64 + 128u;
  C3_CALL(C::__imp__sub_82414F08(ctx, base, s));

  K(65672, GetW(base, k48000));
  K(65676, GetW(base, k0));
  W(65680, 40u);
  D(65692, Wide(GetW(base, k0)));
  W(65684, 40u);
  W(65688, 40u);
  D(65700, Wide(GetW(base, k0)));
  W(65696, 0u);
  ctx.r3.u64 = self64 + 65696u;
  C3_CALL(C::__imp__sub_82414F08(ctx, base, s));

  const u32 rate_a = GetW(base, self + 88u);
  const double half_rate_a = REX_FMULS(Wide(rate_a), SingleValue(GetW(base, k0_5)));
  K(131240, rate_a);
  D(131244, half_rate_a);
  K(131248, GetW(base, k0));
  K(131252, GetW(base, k0));
  K(131264, GetW(base, k0));
  K(131268, GetW(base, k0));
  ctx.r3.u64 = self64 + 131240u;
  C3_CALL(C::sub_82414DA0(ctx, base, s));

  const u32 rate_b = GetW(base, self + 88u);
  ctx.fpscr.disableFlushMode();
  const double half_rate_b = REX_FMULS(Wide(rate_b), SingleValue(GetW(base, k0_5)));
  K(131272, rate_b);
  D(131276, half_rate_b);
  K(131280, GetW(base, k0));
  K(131284, GetW(base, k0));
  K(131296, GetW(base, k0));
  K(131300, GetW(base, k0));
  ctx.r3.u64 = self64 + 131272u;
  C3_CALL(C::sub_82414DA0(ctx, base, s));

  K(131308, GetW(base, kMinus0_0675));
  K(131304, GetW(base, kMinus0_0125));
  W(131312, 509u);
  K(131316, GetW(base, k0_2));
  W(131324, 508u);
  ctx.fpscr.disableFlushMode();
  D(131320, Wide(GetW(base, k0)));
  W(131336, 1u);
  K(131328, GetW(base, k0_4));
  D(131332, Wide(GetW(base, k0)));
  K(131340, GetW(base, kMinus0_001));
  K(131344, GetW(base, k0));
  W(131348, 0u);
  K(131352, GetW(base, k0));
  ctx.r3.u64 = self64 + 131348u;
  C3_CALL(C::__imp__sub_82414F70(ctx, base, s));

  K(133408, GetW(base, kMinus0_375));
  W(133404, 83u);
  K(133412, GetW(base, k0_375));
  K(133416, GetW(base, k0));
  W(133420, 0u);
  K(133424, GetW(base, k0));
  ctx.r3.u64 = self64 + 133420u;
  C3_CALL(C::__imp__sub_82414FD8(ctx, base, s));

  D(133944, Wide(GetW(base, k0_2)));
  K(133948, GetW(base, k0));
  K(133956, GetW(base, k0_6));
  K(133960, GetW(base, k0));
  W(133940, 2039u);
  K(133972, GetW(base, k0));
  W(133952, 2038u);
  K(133968, GetW(base, k0_05));
  W(133964, 600u);
  K(133980, GetW(base, k0));
  W(133976, 0u);
  ctx.r3.u64 = self64 + 133976u;
  C3_CALL(C::__imp__sub_82415040(ctx, base, s));

  K(142180, GetW(base, kMinus0_5));
  W(142176, 211u);
  K(142184, GetW(base, k0_5));
  K(142188, GetW(base, k0));
  W(142192, 0u);
  K(142196, GetW(base, k0));
  ctx.r3.u64 = self64 + 142192u;
  C3_CALL(C::__imp__sub_824150A8(ctx, base, s));

  D(143228, Wide(GetW(base, kMinus0_5)));
  W(143224, 311u);
  D(143232, Wide(GetW(base, k0_5)));
  K(143236, GetW(base, k0));
  W(143240, 0u);
  K(143244, GetW(base, k0));
  ctx.r3.u64 = self64 + 143240u;
  C3_CALL(C::__imp__sub_82414F70(ctx, base, s));

  K(145300, GetW(base, kMinus0_7));
  W(145296, 1020u);
  D(145304, Wide(GetW(base, k0)));
  W(145308, 1u);
  K(145312, GetW(base, k0_04375));
  D(145316, Wide(GetW(base, k0)));
  W(145320, 0u);
  K(145324, GetW(base, k0));
  ctx.r3.u64 = self64 + 145320u;
  C3_CALL(C::__imp__sub_82415110(ctx, base, s));

  D(149424, Wide(GetW(base, kMinus0_0125)));
  D(149428, Wide(GetW(base, kMinus0_0675)));
  D(149436, Wide(GetW(base, k0_2)));
  W(149432, 509u);
  K(149440, GetW(base, k0));
  W(149444, 508u);
  D(149448, Wide(GetW(base, k0_4)));
  W(149456, 1u);
  D(149452, Wide(GetW(base, k0)));
  D(149460, Wide(GetW(base, kMinus0_001)));
  D(149464, Wide(GetW(base, k0)));
  W(149468, 0u);
  D(149472, Wide(GetW(base, k0)));
  ctx.r3.u64 = self64 + 149468u;
  C3_CALL(C::__imp__sub_82414F70(ctx, base, s));

  D(151528, Wide(GetW(base, kMinus0_375)));
  W(151524, 97u);
  D(151532, Wide(GetW(base, k0_375)));
  K(151536, GetW(base, k0));
  W(151540, 0u);
  K(151544, GetW(base, k0));
  ctx.r3.u64 = self64 + 151540u;
  C3_CALL(C::__imp__sub_82414FD8(ctx, base, s));

  D(152064, Wide(GetW(base, k0_2)));
  W(152060, 1297u);
  K(152068, GetW(base, k0));
  W(152072, 1296u);
  D(152076, Wide(GetW(base, k0_6)));
  W(152084, 600u);
  K(152080, GetW(base, k0));
  D(152088, Wide(GetW(base, k0_05)));
  D(152092, Wide(GetW(base, k0)));
  W(152096, 0u);
  K(152100, GetW(base, k0));
  ctx.r3.u64 = self64 + 152096u;
  C3_CALL(C::__imp__sub_82415040(ctx, base, s));

  D(160300, Wide(GetW(base, kMinus0_5)));
  W(160296, 223u);
  D(160304, Wide(GetW(base, k0_5)));
  K(160308, GetW(base, k0));
  W(160312, 0u);
  K(160316, GetW(base, k0));
  ctx.r3.u64 = self64 + 160312u;
  C3_CALL(C::__imp__sub_824150A8(ctx, base, s));

  D(161348, Wide(GetW(base, kMinus0_5)));
  W(161344, 293u);
  D(161352, Wide(GetW(base, k0_5)));
  K(161356, GetW(base, k0));
  W(161360, 0u);
  K(161364, GetW(base, k0));
  ctx.r3.u64 = self64 + 161360u;
  C3_CALL(C::__imp__sub_82414F70(ctx, base, s));

  D(163420, Wide(GetW(base, kMinus0_7)));
  W(163416, 1020u);
  K(163424, GetW(base, k0));
  W(163428, 1u);
  D(163432, Wide(GetW(base, k0_04375)));
  K(163436, GetW(base, k0));
  W(163440, 0u);
  K(163444, GetW(base, k0));
  ctx.r3.u64 = self64 + 163440u;
  C3_CALL(C::__imp__sub_82415110(ctx, base, s));

  K(167548, GetW(base, kMinus0_618));
  W(167544, 409u);
  K(167552, GetW(base, k0_618));
  K(167556, GetW(base, k0));
  D(167564, Wide(GetW(base, k0)));
  W(167560, 0u);
  ctx.r3.u64 = self64 + 167560u;
  C3_CALL(C::__imp__sub_82414F70(ctx, base, s));

  D(169620, Wide(GetW(base, kMinus0_5)));
  W(169616, 257u);
  D(169624, Wide(GetW(base, k0_5)));
  K(169628, GetW(base, k0));
  W(169632, 0u);
  K(169636, GetW(base, k0));
  ctx.r3.u64 = self64 + 169632u;
  C3_CALL(C::__imp__sub_82414F70(ctx, base, s));

  K(171692, GetW(base, kMinus0_99845));
  W(171688, 1u);
  K(171696, GetW(base, k0));
  K(171700, GetW(base, k0));
  K(171704, GetW(base, k0));
  K(171708, GetW(base, k0));
  W(171712, 1u);
  K(171716, GetW(base, k0_23906));
  K(171720, GetW(base, k0_98453));
  K(171724, GetW(base, kMinus0_0901));
  K(171728, GetW(base, k0));
  K(171732, GetW(base, k0));
  K(171736, GetW(base, k0));
  K(171740, GetW(base, k0));
  W(171744, 1u);
  K(171748, GetW(base, k0));
  K(171752, GetW(base, k0_2006));
  K(171756, GetW(base, k0_76094));
  K(171760, GetW(base, k0));
  K(171764, GetW(base, k0));
  K(171768, GetW(base, k0));
  ctx.f2.u64 = GetQ(base, 0x82003090u);
  ctx.f1.u64 = GetQ(base, 0x820D3788u);
  C3_CALL(C::sub_8247A498(ctx, base, s));
  ctx.fpscr.disableFlushMode();
  const double level_a = double(float(ctx.f1.f64));
  K(171776, GetW(base, k1));
  W(171772, 3432u);
  W(171784, 3432u);
  K(171780, GetW(base, k0));
  const double feedback_a = REX_FMULS(level_a, SingleValue(GetW(base, k0_9999)));
  K(171792, GetW(base, k0));
  D(171788, feedback_a);
  W(171796, 0u);
  K(171800, GetW(base, k0));
  ctx.r3.u64 = self64 + 171796u;
  C3_CALL(C::__imp__sub_82415178(ctx, base, s));

  D(188192, Wide(GetW(base, k0_6)));
  K(188196, GetW(base, k0));
  W(188188, 1u);
  K(188200, GetW(base, k0));
  K(188204, GetW(base, k0));
  K(188208, GetW(base, k0));
  W(188212, 383u);
  D(188216, Wide(GetW(base, kMinus0_618)));
  K(188220, GetW(base, k0_618));
  K(188224, GetW(base, k0));
  W(188228, 0u);
  K(188232, GetW(base, k0));
  ctx.r3.u64 = self64 + 188228u;
  C3_CALL(C::__imp__sub_82414F70(ctx, base, s));

  D(190288, Wide(GetW(base, kMinus0_5)));
  W(190284, 233u);
  D(190292, Wide(GetW(base, k0_5)));
  K(190296, GetW(base, k0));
  W(190300, 0u);
  K(190304, GetW(base, k0));
  ctx.r3.u64 = self64 + 190300u;
  C3_CALL(C::__imp__sub_82414F70(ctx, base, s));

  K(192360, GetW(base, kMinus0_99845));
  W(192356, 1u);
  K(192364, GetW(base, k0));
  K(192368, GetW(base, k0));
  K(192372, GetW(base, k0));
  K(192376, GetW(base, k0));
  K(192384, GetW(base, k0_23906));
  W(192380, 1u);
  K(192388, GetW(base, k0_98453));
  K(192392, GetW(base, kMinus0_0901));
  K(192396, GetW(base, k0));
  K(192400, GetW(base, k0));
  K(192404, GetW(base, k0));
  K(192408, GetW(base, k0));
  W(192412, 1u);
  K(192416, GetW(base, k0));
  K(192420, GetW(base, k0_2006));
  K(192424, GetW(base, k0_76094));
  K(192428, GetW(base, k0));
  K(192432, GetW(base, k0));
  K(192436, GetW(base, k0));
  ctx.f2.u64 = GetQ(base, 0x82003090u);
  ctx.f1.u64 = GetQ(base, 0x820D3788u);
  C3_CALL(C::sub_8247A498(ctx, base, s));
  ctx.fpscr.disableFlushMode();
  const double level_b = double(float(ctx.f1.f64));
  K(192444, GetW(base, k1));
  W(192440, 3820u);
  W(192452, 3820u);
  K(192448, GetW(base, k0));
  const double feedback_b = REX_FMULS(level_b, SingleValue(GetW(base, k0_9999)));
  K(192460, GetW(base, k0));
  D(192456, feedback_b);
  K(192468, GetW(base, k0));
  W(192464, 0u);
  ctx.r3.u64 = self64 + 192464u;
  C3_CALL(C::__imp__sub_82415178(ctx, base, s));

  D(208860, Wide(GetW(base, k0_6)));
  W(208856, 1u);
  K(208864, GetW(base, k0));
  K(208868, GetW(base, k0));
  K(208872, GetW(base, k0));
  K(208876, GetW(base, k0));
  W(208880, 1511u);
  D(208884, Wide(GetW(base, kMinus0_618)));
  K(208888, GetW(base, k0_618));
  D(208892, Wide(GetW(base, k0)));
  W(208896, 0u);
  K(208900, GetW(base, k0));
  ctx.r3.u64 = self64 + 208896u;
  C3_CALL(C::__imp__sub_82415040(ctx, base, s));

  D(217100, Wide(GetW(base, k0_618)));
  W(217096, 1061u);
  D(217104, Wide(GetW(base, k0_618)));
  D(217108, Wide(GetW(base, kMinus0_618)));
  K(217112, GetW(base, k0));
  W(217116, 0u);
  K(217120, GetW(base, k0));
  ctx.r3.u64 = self64 + 217116u;
  C3_CALL(C::__imp__sub_82415040(ctx, base, s));

  D(225320, Wide(GetW(base, kMinus0_618)));
  W(225316, 853u);
  D(225324, Wide(GetW(base, k0_618)));
  K(225328, GetW(base, k0));
  W(225332, 0u);
  K(225336, GetW(base, k0));
  ctx.r3.u64 = self64 + 225332u;
  C3_CALL(C::__imp__sub_82415040(ctx, base, s));

  D(233536, Wide(GetW(base, kMinus0_5)));
  W(233532, 541u);
  K(233540, GetW(base, k0_5));
  K(233544, GetW(base, k0));
  W(233548, 0u);
  K(233552, GetW(base, k0));
  ctx.r3.u64 = self64 + 233548u;
  C3_CALL(C::__imp__sub_82415110(ctx, base, s));

  ctx.f2.u64 = GetQ(base, 0x82003090u);
  ctx.f1.u64 = GetQ(base, 0x820D3788u);
  C3_CALL(C::sub_8247A498(ctx, base, s));
  ctx.fpscr.disableFlushMode();
  const double level_c = double(float(ctx.f1.f64));
  K(237656, GetW(base, k1));
  K(237660, GetW(base, k0));
  W(237652, 1510u);
  W(237664, 1510u);
  D(237672, Wide(GetW(base, k0)));
  const double feedback_c = REX_FMULS(level_c, SingleValue(GetW(base, k0_9999)));
  D(237668, feedback_c);
  W(237676, 0u);
  D(237680, Wide(GetW(base, k0)));
  ctx.r3.u64 = self64 + 237676u;
  C3_CALL(C::__imp__sub_82415178(ctx, base, s));

  K(254072, GetW(base, k0));
  W(254068, 1u);
  K(254076, GetW(base, k0_3));
  K(254080, GetW(base, k0_3));
  K(254084, GetW(base, k0));
  K(254088, GetW(base, k0));
  K(254092, GetW(base, k0));
  W(254096, 1657u);
  D(254100, Wide(GetW(base, kMinus0_618)));
  D(254104, Wide(GetW(base, k0_618)));
  K(254108, GetW(base, k0));
  W(254112, 0u);
  K(254116, GetW(base, k0));
  ctx.r3.u64 = self64 + 254112u;
  C3_CALL(C::__imp__sub_82415040(ctx, base, s));

  D(262316, Wide(GetW(base, k0_618)));
  W(262312, 1103u);
  D(262320, Wide(GetW(base, k0_618)));
  D(262324, Wide(GetW(base, kMinus0_618)));
  K(262328, GetW(base, k0));
  W(262332, 0u);
  K(262336, GetW(base, k0));
  ctx.r3.u64 = self64 + 262332u;
  C3_CALL(C::__imp__sub_82415040(ctx, base, s));

  D(270536, Wide(GetW(base, kMinus0_618)));
  W(270532, 887u);
  D(270540, Wide(GetW(base, k0_618)));
  K(270544, GetW(base, k0));
  W(270548, 0u);
  K(270552, GetW(base, k0));
  ctx.r3.u64 = self64 + 270548u;
  C3_CALL(C::__imp__sub_82415040(ctx, base, s));

  D(278752, Wide(GetW(base, kMinus0_5)));
  W(278748, 491u);
  K(278756, GetW(base, k0_5));
  K(278760, GetW(base, k0));
  W(278764, 0u);
  K(278768, GetW(base, k0));
  ctx.r3.u64 = self64 + 278764u;
  C3_CALL(C::__imp__sub_82415110(ctx, base, s));

  ctx.f2.u64 = GetQ(base, 0x82003090u);
  ctx.f1.u64 = GetQ(base, 0x820D3788u);
  C3_CALL(C::sub_8247A498(ctx, base, s));
  ctx.fpscr.disableFlushMode();
  const double level_d = double(float(ctx.f1.f64));
  K(282872, GetW(base, k1));
  W(282868, 1438u);
  W(282880, 1438u);
  K(282876, GetW(base, k0));
  K(282888, GetW(base, k0));
  const double feedback_d = REX_FMULS(level_d, SingleValue(GetW(base, k0_9999)));
  D(282884, feedback_d);
  K(282896, GetW(base, k0));
  W(282892, 0u);
  ctx.r3.u64 = self64 + 282892u;
  C3_CALL(C::__imp__sub_82415178(ctx, base, s));

  K(299288, GetW(base, k0));
  W(299284, 1u);
  K(299292, GetW(base, kMinus0_3));
  K(299296, GetW(base, kMinus0_3));
  K(299300, GetW(base, k0));
  K(299304, GetW(base, k0));
  K(299308, GetW(base, k0));
  W(299312, 131u);
  K(299316, GetW(base, kMinus0_309));
  K(299320, GetW(base, k0_309));
  K(299324, GetW(base, k0));
  W(299328, 0u);
  K(299332, GetW(base, k0));
  ctx.r3.u64 = self64 + 299328u;
  C3_CALL(C::__imp__sub_82414F70(ctx, base, s));

  D(301388, Wide(GetW(base, kMinus0_309)));
  W(301384, 113u);
  D(301392, Wide(GetW(base, k0_309)));
  K(301396, GetW(base, k0));
  W(301400, 0u);
  D(301404, Wide(GetW(base, k0)));
  ctx.r3.u64 = self64 + 301400u;
  C3_CALL(C::__imp__sub_82414F70(ctx, base, s));

  D(303460, Wide(GetW(base, kMinus0_309)));
  W(303456, 107u);
  D(303464, Wide(GetW(base, k0_309)));
  K(303468, GetW(base, k0));
  W(303472, 0u);
  K(303476, GetW(base, k0));
  ctx.r3.u64 = self64 + 303472u;
  C3_CALL(C::__imp__sub_82414F70(ctx, base, s));

  D(305532, Wide(GetW(base, kMinus0_309)));
  W(305528, 127u);
  D(305536, Wide(GetW(base, k0_309)));
  K(305540, GetW(base, k0));
  W(305544, 0u);
  K(305548, GetW(base, k0));
  ctx.r3.u64 = self64 + 305544u;
  C3_CALL(C::__imp__sub_82414F70(ctx, base, s));

  D(307604, Wide(GetW(base, kMinus0_309)));
  W(307600, 103u);
  D(307608, Wide(GetW(base, k0_309)));
  K(307612, GetW(base, k0));
  W(307616, 0u);
  K(307620, GetW(base, k0));
  ctx.r3.u64 = self64 + 307616u;
  C3_CALL(C::__imp__sub_82414F70(ctx, base, s));

  D(309676, Wide(GetW(base, kMinus0_309)));
  W(309672, 97u);
  D(309680, Wide(GetW(base, k0_309)));
  K(309684, GetW(base, k0));
  K(309692, GetW(base, k0));
  W(309688, 0u);
  ctx.r3.u64 = self64 + 309688u;
  C3_CALL(C::__imp__sub_82414F70(ctx, base, s));

  K(311744, GetW(base, k48000));
  W(311752, 20u);
  K(311748, GetW(base, k0));
  W(311756, 20u);
  K(311764, GetW(base, k0));
  W(311760, 20u);
  K(311772, GetW(base, k0));
  W(311768, 0u);
  ctx.r3.u64 = self64 + 311768u;
  C3_CALL(C::__imp__sub_824150A8(ctx, base, s));

  K(312800, GetW(base, k48000));
  W(312808, 20u);
  K(312804, GetW(base, k0));
  W(312812, 20u);
  K(312820, GetW(base, k0));
  W(312816, 20u);
  K(312828, GetW(base, k0));
  W(312824, 0u);
  ctx.r3.u64 = self64 + 312824u;
  C3_CALL(C::__imp__sub_824150A8(ctx, base, s));
  REX_DEAD_DEF(r3, ctx.r3.u64 = self64);
  ctx.r1.u32 = sp0;
  return true;
}
}  // namespace n_82416098
#undef W
#undef K
#undef D
#undef Wide

// sub_82430B10: the block copy the texture tiling routines use (dst r3, src r4, bytes r5), forward. It is not a full memcpy:
//   head    while the source is not a multiple of 4 a byte, then (to a multiple of 8) words, then (to a multiple of 16) doublewords,
//           each as long as that many bytes are left;
//   blocks  16 bytes at a time until the destination is on a 128-byte line or within 15 bytes below one; then, while 143 or more
//           bytes are left, the destination's next line is zeroed (dcbzl) and 128 bytes are copied, 64 read and then written, twice;
//           then 16 bytes at a time;
//   tail    only while the source is not a multiple of 16 / 8 / 4: doublewords, words, bytes. A source that is a multiple of 16 here
//           leaves the last 1 to 15 bytes uncopied (after a line step up to 15 of them zeroed): the callers' sizes are whole pages.
// The count that is left is kept at 36(r1), the caller's home of r5, up to the tail. r3 is 16 after a line step and the destination
// otherwise. Store cards as the original marks them: the page of each store's address (a 16-byte piece: of its start and of its end).
// Not written: the routine's own words below r1 (two pointers, a counter and four vectors in the red zone).
// Declines, and the recompiled code runs: ranges that wrap or leave their view, or that touch those stack words.
namespace n_82430B10 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::pgr3_sdk_audio_c3;
  if (!PGR3_C3_ON_82430B10) [[unlikely]] return false;
  const u32 dst0 = ctx.r3.u32, src0 = ctx.r4.u32, n0 = ctx.r5.u32, sp = ctx.r1.u32;
  if (n0 != 0) {
    if (!Straight(dst0, n0) || !Straight(src0, n0)) [[unlikely]] return false;
    if (Overlap(dst0, n0, sp - 128u, 168u) || Overlap(src0, n0, sp - 128u, 168u)) [[unlikely]] return false;
    if (!s.Note(dst0, n0)) [[unlikely]] return true;
  }
  if (!s.Note(sp + 36u, 4u)) [[unlikely]] return true;
  u8* const to = n0 ? ::banjo::hot::Raw(base, dst0) : nullptr;
  const u8* const from = n0 ? ::banjo::hot::Raw(base, src0) : nullptr;
  u32 at = 0, left = n0;   // both pointers move together
  const auto page = [&](u32 address) { ::banjo::hot::Card(base, address, 1u); };
  const auto piece = [&](u32 bytes) {   // read, then written: the same whatever the overlap
    u8 held[16];
    std::memcpy(held, from + at, bytes);
    std::memcpy(to + at, held, bytes);
    page(dst0 + at);
    if (bytes == 16u) page(dst0 + at + 16u);
    at += bytes;
    left -= bytes;
  };
  const auto source_low = [&](u32 mask) { return (src0 + at) & mask; };

  while (source_low(3u) != 0 && left >= 1u) piece(1u);
  if (source_low(7u) != 0)
    while (left >= 4u) {
      piece(4u);
      if (source_low(7u) == 0) break;
    }
  if (source_low(15u) != 0)
    while (left >= 8u) {
      piece(8u);
      if (source_low(15u) == 0) break;
    }

  while (((dst0 + at + 15u) & 127u) >= 16u && left >= 16u) piece(16u);
  bool lines = false;
  while (left >= 143u) {
    const u32 line = (dst0 + at + 15u) & ~127u;
    std::memset(to + (line - dst0), 0, 128);
    page(line);
    for (u32 half = 0; half < 2u; ++half) {
      u8 held[64];
      std::memcpy(held, from + at, 64);
      std::memcpy(to + at, held, 64);
      for (u32 k = 0; k < 64u; k += 16u) {
        page(dst0 + at + k);
        page(dst0 + at + k + 16u);
      }
      at += 64u;
      left -= 64u;
    }
    lines = true;
  }
  while (left >= 16u) piece(16u);
  const u32 kept = left;

  if (source_low(15u) != 0)
    while (left >= 8u) {
      piece(8u);
      if (source_low(15u) == 0) break;
    }
  if (source_low(7u) != 0)
    while (left >= 4u) {
      piece(4u);
      if (source_low(7u) == 0) break;
    }
  if (source_low(3u) != 0)
    while (left >= 1u) {
      piece(1u);
      if (source_low(3u) == 0) break;
    }

  St32(::banjo::hot::Raw(base, sp + 36u), kept);
  if (lines) ctx.r3.u64 = 16;
  return true;
}
}  // namespace n_82430B10

// sub_82432408: the byte-order conversion of a buffer in place (buffer r3, format r4, stride r5, count r6): `count` elements of
// (format >> 16) bytes, the units of (format & 0xFFFF) bytes inside each element reversed. What one element becomes is sub_82431F58's
// to say: the routine has it convert the bytes 00 .. 0F in its frame, 16 >> log2 of the element size times, and uses the result as
// the order of the bytes of every 16-byte piece. The log2 is of the size rounded up to a power of two, and so is the byte count
// (count times that power).
//   start   a negative stride: the buffer is taken from its lowest element and walked upwards;
//   head    elements through sub_82431F58, a stride apart, until the address is a multiple of 16;
//   pieces  16 bytes at a time to a multiple of 128, then 128 at a time while more than 128 are left, then 16 at a time;
//   tail    elements through sub_82431F58 until the count is used up.
// The caller's homes of r4 and r5 are written (28 and 36 above r1; the stride as it is walked). Store cards: the page of each 16-byte
// piece. Not written: the frame's own words (the two counters, the pointer, the table of offsets); the 16 pattern bytes are, sub_82431F58
// converts them there.
namespace n_82432408 {
template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::pgr3_sdk_audio_c3;
  if (!PGR3_C3_ON_82432408) [[unlikely]] return false;
  const u32 sp0 = ctx.r1.u32, frame = sp0 - 240u;
  const u64 format64 = ctx.r4.u64;
  const u32 format = u32(format64), size = format >> 16;
  u32 stride = ctx.r5.u32;
  const u32 count = ctx.r6.u32;
  u32 at = ctx.r3.u32;
  ctx.r1.u32 = frame;

  // the pattern, converted element by element
  const u32 pattern = frame + 96u;
  C3_ST(BANJO_HOT_STORE_D_U32(frame, 276, stride));
  C3_ST(BANJO_HOT_STORE_D_U32(frame, 96, 0x00010203u));
  C3_ST(BANJO_HOT_STORE_D_U32(frame, 268, format));
  C3_ST(BANJO_HOT_STORE_D_U32(frame, 100, 0x04050607u));
  C3_ST(BANJO_HOT_STORE_D_U32(frame, 104, 0x08090A0Bu));
  C3_ST(BANJO_HOT_STORE_D_U32(frame, 108, 0x0C0D0E0Fu));
  const u32 bits = 32u - u32(std::countl_zero(size - 1u));   // log2 of the size rounded up; 32 for a size of 0
  const u32 in_sixteen = bits < 32u ? 16u >> bits : 0u;
  for (u32 k = 0; k < in_sixteen; ++k) {
    ctx.r5.u64 = format64;
    ctx.r4.u64 = pattern + k * size;
    ctx.r3.u64 = pattern + k * size;
    C3_CALL(C::__imp__sub_82431F58(ctx, base, s));
  }
  const u32 step = bits < 32u ? 1u << bits : 0u;
  u32 left = bits < 32u ? count << bits : 0u;
  if (int32_t(stride) < 0) {
    at += (count - 1u) * stride;
    stride = 0u - stride;
    C3_ST(BANJO_HOT_STORE_D_U32(frame, 276, stride));
  }
  const auto element = [&]() {
    ctx.r5.u64 = format64;
    ctx.r4.u64 = at;
    ctx.r3.u64 = at;
    C::__imp__sub_82431F58(ctx, base, s);
  };

  while ((at & 15u) != 0 && left != 0) {
    element();
    if (s.Stopped()) [[unlikely]] return true;
    at += stride;
    left -= step;
  }
  u8 order[16];
  std::memcpy(order, ::banjo::hot::Raw(base, pattern), 16);
  const auto piece = [&](u32 address) -> bool {   // the 16 bytes at a multiple of 16, each taken from where the pattern says
    if (!s.Note(address, 16u)) [[unlikely]] return false;
    u8* const p = ::banjo::hot::Raw(base, address);
    u8 held[16], made[16];
    std::memcpy(held, p, 16);
    for (u32 i = 0; i < 16u; ++i) made[i] = held[order[i] & 15u];
    ::banjo::hot::Card(base, address, 1u);
    std::memcpy(p, made, 16);
    return true;
  };
  if ((at & 127u) != 0) {
    while (left >= 16u) {
      if (!piece(at & ~15u)) [[unlikely]] return true;
      at += 16u;
      left -= 16u;
      if ((at & 127u) == 0) break;
    }
  }
  while (left > 128u) {
    // (the original orders the eight pieces 1 0 2 3 4 5 6 7 in its stores; each is read and written on its own)
    static constexpr u32 kOrder[8] = {16u, 0u, 32u, 48u, 64u, 80u, 96u, 112u};
    for (const u32 offset : kOrder)
      if (!piece((at + offset) & ~15u)) [[unlikely]] return true;
    at += 128u;
    left -= 128u;
  }
  while (left >= 16u) {
    if (!piece(at & ~15u)) [[unlikely]] return true;
    at += 16u;
    left -= 16u;
  }
  while (left != 0) {
    element();
    if (s.Stopped()) [[unlikely]] return true;
    at += stride;
    left -= step;
  }
  ctx.r1.u32 = sp0;
  return true;
}
}  // namespace n_82432408


}  // namespace banjo::hand
