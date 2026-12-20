// Beautiful Katamari: SDK library natives ported from Project Gotham Racing 4 (pgr3_sdk_audio_c3_natives.h) by tools/port_natives.py.
// Written by that tool: do not edit. Only the natives whose function is the same instruction sequence in both
// games are here, with every guest address replaced by Katamari's; helpers come along when all their addresses map.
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
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_824808B8)
#define PGR3_C3_ON_824808B8 0
#else
#define PGR3_C3_ON_824808B8 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_82480A98)
#define PGR3_C3_ON_82480A98 0
#else
#define PGR3_C3_ON_82480A98 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_82480CC8)
#define PGR3_C3_ON_82480CC8 0
#else
#define PGR3_C3_ON_82480CC8 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_82481010)
#define PGR3_C3_ON_82481010 0
#else
#define PGR3_C3_ON_82481010 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_82481248)
#define PGR3_C3_ON_82481248 0
#else
#define PGR3_C3_ON_82481248 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_82481498)
#define PGR3_C3_ON_82481498 0
#else
#define PGR3_C3_ON_82481498 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_82481818)
#define PGR3_C3_ON_82481818 0
#else
#define PGR3_C3_ON_82481818 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_82481B08)
#define PGR3_C3_ON_82481B08 0
#else
#define PGR3_C3_ON_82481B08 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_82481D90)
#define PGR3_C3_ON_82481D90 0
#else
#define PGR3_C3_ON_82481D90 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_82482058)
#define PGR3_C3_ON_82482058 0
#else
#define PGR3_C3_ON_82482058 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_82442C10)
#define PGR3_C3_ON_82442C10 0
#else
#define PGR3_C3_ON_82442C10 1
#endif
#if defined(PGR3_SDK_AUDIO_C3_OFF) || defined(PGR3_SDK_AUDIO_C3_OFF_82570F10)
#define PGR3_C3_ON_82570F10 0
#else
#define PGR3_C3_ON_82570F10 1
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
// The vector dispatchers. Each is the head of one source kernel (the kernels 8247BB40 ... 8247F128 of the first audio
// slice): it takes n = min(frames - position, room) (room = samples - outpos; for the 2x kernels room / 2 truncating),
// and when the output and the input are 16-byte aligned and n is a multiple of the block (8, 16 or 32 frames; 4, 8 or 16
// for the 2x ones) runs a vector loop of its own; otherwise it calls the scalar kernel, which these natives leave to the
// recompiled dispatcher (they decline). Callers: none direct (the function-pointer tables at 0x820F.... / 0x820F....).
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

// The multiples of d: 0..31 as the image's tables at 0x82006DC0.. hold them (vectors of four floats, in element order).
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
    F2c = simde_mm_setr_ps(0.5f, 1.0f, 0.5f, 1.0f);  // the image's 0x82006A58 (0.5) and 0x82003DAC (1.0)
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
// Ported by tools/port_natives.py from PGR4 native 8242AAA8 (same instructions, addresses remapped).
PGR3_SDK_AUDIO_C3_VEC(824808B8, F32, 1, false, 8, K4, 2, 0x8200590Cu, 0x40800000u)
// Ported by tools/port_natives.py from PGR4 native 8242AC88 (same instructions, addresses remapped).
PGR3_SDK_AUDIO_C3_VEC(82480A98, F32, 2, false, 8, K4, 2, 0x8200590Cu, 0x40800000u)
// Ported by tools/port_natives.py from PGR4 native 8242AEB8 (same instructions, addresses remapped).
PGR3_SDK_AUDIO_C3_VEC(82480CC8, F32, 6, false, 8, K4, 2, 0x8200590Cu, 0x40800000u)
// Ported by tools/port_natives.py from PGR4 native 8242B200 (same instructions, addresses remapped).
PGR3_SDK_AUDIO_C3_VEC(82481010, S16, 1, false, 16, K8x2, 4, 0x820058BCu, 0x41000000u)
// Ported by tools/port_natives.py from PGR4 native 8242B438 (same instructions, addresses remapped).
PGR3_SDK_AUDIO_C3_VEC(82481248, S16, 2, false, 8, K4, 2, 0x8200590Cu, 0x40800000u)
// Ported by tools/port_natives.py from PGR4 native 8242B688 (same instructions, addresses remapped).
PGR3_SDK_AUDIO_C3_VEC(82481498, S16, 6, false, 8, K4, 2, 0x8200590Cu, 0x40800000u)
// Ported by tools/port_natives.py from PGR4 native 8242BA08 (same instructions, addresses remapped).
PGR3_SDK_AUDIO_C3_VEC(82481818, U8, 1, false, 32, K16x2, 8, 0x82006DE0u, 0x41800000u)
// Ported by tools/port_natives.py from PGR4 native 8242BCF8 (same instructions, addresses remapped).
PGR3_SDK_AUDIO_C3_VEC(82481B08, F32, 1, true, 4, F2x, 2, 0x820058BCu, 0x41000000u)
// Ported by tools/port_natives.py from PGR4 native 8242BF80 (same instructions, addresses remapped).
PGR3_SDK_AUDIO_C3_VEC(82481D90, S16, 1, true, 8, G, 4, 0x82006DE0u, 0x41800000u)
// Ported by tools/port_natives.py from PGR4 native 8242C248 (same instructions, addresses remapped).
PGR3_SDK_AUDIO_C3_VEC(82482058, U8, 1, true, 16, G, 8, 0x82079F10u, 0x42000000u)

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
constexpr u32 kLock = 0x825F7C50u;        // the library's spin lock: +4 the nesting depth, +8 the owning thread (r13), +12 the IRQL to go back to
constexpr u64 kEInvalidArg = 0xFFFFFFFF80070057ull;
[[gnu::always_inline]] constexpr u64 SX(u32 v) { return u64(int64_t(int32_t(v))); }
[[gnu::always_inline]] inline u64 GetQ(u8* base, u32 a) { u64 v; std::memcpy(&v, ::banjo::hot::Raw(base, a), 8); return __builtin_bswap64(v); }
[[gnu::always_inline]] inline u32 GetH(u8* base, u32 a) { return Ld16(::banjo::hot::Raw(base, a)); }
[[gnu::always_inline]] inline double DoubleValue(u64 bits) { return std::bit_cast<double>(bits); }
[[gnu::always_inline]] inline u32 SingleBits(double v) { return std::bit_cast<u32>(float(v)); }

// A guest store through the framework (recorded first; outside the stack the card is marked), then out when the guard's logged run has ended.
#define C3_ST(store) do { store; if (s.Stopped()) [[unlikely]] return true; } while (0)
#define C3_ST_B(store) do { store; if (s.Stopped()) [[unlikely]] return false; } while (0)
#define C3_CALL(x) do { x; if (s.Stopped()) [[unlikely]] return true; } while (0)
#define C3_CALL_B(x) do { x; if (s.Stopped()) [[unlikely]] return false; } while (0)
}  // namespace pgr3_sdk_audio_c3

// sub_82570F10: the engine's timing estimator (this), run once a period. It keeps a smoothed share of late blocks for each of 25 lead
// settings (doubles at this+80) and moves the lead by one step when the neighbouring setting is nearer the target.
//   * The period's share = the late count this[312] over the block count this[304] (at most 1), blended into the entry of the current
//     setting (the half word this[64] less this[68]) with the weight this[288] x blocks (at most 1, kept at this[296]); both counts
//     are cleared.
//   * Entry below the target this[280]: unless the setting is the lowest, and when the entry below is nearer the target, the lead
//     this[40] goes down by 20 (this[64] = lead / 20). Then, if a block is waiting in the list at this+372, the time base this[16]
//     goes up by 20 and the list is serviced (sub_825707A8); when the time base has passed the first block's time, a block that is
//     due exactly 20 later makes the first block move from the waiting list to the list at this+364, else the first block's time
//     moves on by 20.
//   * Entry at or above the target: unless the setting is the highest, and when the entry above is nearer the target, the time base
//     goes down by 20 (not below zero) and the lead up by 20.
// Ported by tools/port_natives.py from PGR4 native 824384E0 (same instructions, addresses remapped).
namespace n_82570F10 {
template <class C, class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::pgr3_sdk_audio_c3;
  if (!PGR3_C3_ON_82570F10) [[unlikely]] return false;
  const u64 self64 = ctx.r3.u64;
  const u32 self = u32(self64);
  const u32 sp0 = ctx.r1.u32;
  ctx.r1.u32 = sp0 - 160u;
  const auto Abs = [](double v) { PPCRegister a{}, b{}; b.f64 = v; REX_FABS(a, b); return a.f64; };
  const auto EntryOf = [&](u32 setting, u32 shift) { return u32((setting + shift) << 3) + self; };   // the entries start at +80
  const double late = double(i64(u64(GetW(base, self + 312u))));
  const double blocks = double(i64(u64(GetW(base, self + 304u))));
  const u32 setting = GetH(base, self + 64u) - GetH(base, self + 68u);
  const double one = DoubleValue(REX_RO_U64(0x82079F28, 0x3FF0000000000000ull));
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
          C3_CALL(C::sub_825707A8(ctx, base, s));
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
}  // namespace n_82570F10

// sub_82471F28: the reverb's parameter set-up (this: the effect's state; r4: the 84-byte parameter block, kept as a copy at this+4).
// Everything in the network is derived from the block and the sample rate this[88]:
//   * the room's size (the float at +80) gives two scales, `size` and `scale` (twice it), held to 0.3 .. 1; the float at +76 (0 .. 100)
//     opens the network's four sections one after the other (`q1` .. `q4`, each 0 .. 1 over a quarter of its range);
//   * every delay line's length is a table size near scale x a base length (sub_82484938 finds it; some may not be 0), stored at the
//     head of its record, with length - 1 beside it where the line is read at its end;
//   * the decay time (the float at +72) over the mean loop length gives the feedback gain: the root (sub_8247....) of half of
//     10 ^ (-3 / (time / (half the sum of the lengths / rate))), the power by the C runtime's pow (sub_824354D8); half of it is the
//     cross-feed gain;
//   * the diffusion, density and filter settings (the words at +8 .. +44) index the library's coefficient tables;
//   * the four output levels are 10 ^ (dB / 20) of the float at +68 times a table gain, and this[96] that of the float at +64;
//   * the two shelving filters at this+131240 / +131272 are designed again (sub_82471AC8) after each of their three settings;
//   * the pre-delay (the word at +0) and the rear delay (+48), in milliseconds, become sample counts for two delay lines each; a
//     line that is at rest (read and write positions equal) starts at the new length with a gain of 1.
// Every multiply, divide and rounding is the tree's form of the original instruction, in the original's order; a comparison with a
// NaN goes the way the original's branches send it. Returns with r3 as the original leaves it (the rear delay's word when that is
// not zero, else what the last call returned).
#define C3_SIZE(whole) do { ctx.r3.u64 = (whole); C3_CALL(C::__imp__sub_82484938(ctx, base, s)); } while (0)
#define C3_POW10(exponent) do { ctx.f1.u64 = GetQ(base, 0x82079F88u); ctx.f2.f64 = (exponent); C3_CALL(C::sub_824354D8(ctx, base, s)); } while (0)
#define C3_F(address, value) C3_ST(BANJO_HOT_STORE_U32_C((address), SingleBits(value)))
#define C3_W(address, value) C3_ST(BANJO_HOT_STORE_U32_C((address), u32(value)))
#undef C3_SIZE
#undef C3_POW10
#undef C3_F
#undef C3_W

// sub_82472DA0: the reverb effect's default state (this: the effect's state). It is one long list of stores with no decisions in it:
// the vtable word, the public parameters (delay counts, the 48000 Hz rate, the levels), and then, record by record, every delay
// line, all-pass and filter stage of the reverb network: its length in samples, its coefficients and a cleared position, each record
// finished by the library's routine that clears that kind of delay line (sub_82471C30 / F70 / FD8 / 82471D68 / A8 / 82471E38 / 78)
// or, for the two shelving filters, by sub_82471AC8, which derives their coefficients from half the sample rate. Four feedback gains
// are 10^0 (the C runtime's pow, as the original calls it) times a constant. The values are the image's own constants, read from the
// image at run time; the list gives each store in the original's order (tabulated from the listing by
// natives-work/pgr3/real/c3/sym3.py and gen6098.py). Returns this.
//   W: a word.  K: a single taken over bit for bit.  D: a single stored from a double.  Wide / SingleValue: a single's bits as a double.
#define W(off, v) C3_ST(BANJO_HOT_STORE_U32_C(self + (off), u32(v)))
#define K(off, single_bits) C3_ST(BANJO_HOT_STORE_U32_C(self + (off), QuietBits(single_bits)))
#define D(off, value) C3_ST(BANJO_HOT_STORE_U32_C(self + (off), SingleBits(value)))
#define Wide(single_bits) rex::ppc::SingleToDoublePure(single_bits)
#undef W
#undef K
#undef D
#undef Wide

// sub_82442C10: the block copy the texture tiling routines use (dst r3, src r4, bytes r5), forward. It is not a full memcpy:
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
// Ported by tools/port_natives.py from PGR4 native 82430B10 (same instructions, addresses remapped).
namespace n_82442C10 {
template <class S>
inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  using namespace ::banjo::hand::pgr3_sdk_audio_c3;
  if (!PGR3_C3_ON_82442C10) [[unlikely]] return false;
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
}  // namespace n_82442C10
}  // namespace banjo::hand