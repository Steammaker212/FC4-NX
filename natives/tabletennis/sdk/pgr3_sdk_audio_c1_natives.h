// Beautiful Katamari: SDK library natives ported from Project Gotham Racing 4 (pgr3_sdk_audio_c1_natives.h) by tools/port_natives.py.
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

namespace banjo::hand {

namespace pgr3_sdk_audio_c1 {

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;

[[gnu::always_inline]] inline u32 Ld32(const u8* p) { u32 v; std::memcpy(&v, p, 4); return __builtin_bswap32(v); }
[[gnu::always_inline]] inline void St32(u8* p, u32 v) { v = __builtin_bswap32(v); std::memcpy(p, &v, 4); }
// A float word as lfs then stfs leave it: a signalling NaN comes out quiet (written out so that no compiler may fold the
// double round trip away).
[[gnu::always_inline]] inline u32 QuietBits(u32 w) {
  return ((w & 0x7F800000u) == 0x7F800000u && (w & 0x007FFFFFu)) ? (w | 0x00400000u) : w;
}
[[gnu::always_inline]] inline u32 GetW(u8* base, u32 a) { return Ld32(::banjo::hot::Raw(base, a)); }
[[gnu::always_inline]] inline u32 GetB(u8* base, u32 a) { return *::banjo::hot::Raw(base, a); }
[[gnu::always_inline]] inline double GetFd(u8* base, u32 a) { return double(std::bit_cast<float>(GetW(base, a))); }  // lfs
[[gnu::always_inline]] inline double GetD(u8* base, u32 a) { u64 v; std::memcpy(&v, ::banjo::hot::Raw(base, a), 8); return std::bit_cast<double>(__builtin_bswap64(v)); }  // lfd

// [a, a + n) is one stretch of host memory (no wrap round 4 GB, not across the physical-view boundary). n >= 1.
[[gnu::always_inline]] inline bool Straight(u32 a, u64 n) {
  if (u64(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(u32(a + n - 1u));
}
// [a, a + an) and [b, b + bn) share a byte (both Straight).
[[gnu::always_inline]] inline bool Overlap(u32 a, u64 an, u32 b, u64 bn) { return u64(a) < u64(b) + bn && u64(b) < u64(a) + an; }

// The store cards of `count` consecutive stores of `size` bytes from `a`: each store marks the page of its first byte.
[[gnu::always_inline]] inline void CardStores(u8* base, u32 a, u32 count, u32 size) {
  if (count) ::banjo::hot::Card(base, a, (count - 1) * size + 1);
}

// A decline after the flush mode was switched: put the host's mode back (the original then runs from the state it was called in).
[[gnu::always_inline]] inline bool DeclineFlush(PPCContext& ctx, u32 csr0) {
  if (ctx.fpscr.csr != csr0) [[unlikely]] {
    ctx.fpscr.csr = csr0;
    ctx.fpscr.setcsr(csr0);
  }
  return false;
}

// Compiler fences for the flush-mode switches (ctx.fpscr.enableFlushMode... / disableFlushMode...). The switch is an `msr fpcr` /
// ldmxcsr that the compiler does not order against float arithmetic: it may move an operation across it (seen on GCC 16 -O2: a
// scalar multiply moved below the switch to flush-on), and then a denormal operand gives another result (a flushed zero, the sign
// of a zero) than the original, which runs each operation under the mode its guest instruction order gives. A fence is an empty
// asm volatile that takes the value as an in-out operand: the value must be complete at that point, and every operation that uses
// the fenced value comes after it, in the order of the volatile asms (and so of the switches). Rules used in this file:
//   * a float value that the original computes BEFORE a switch and uses after it is fenced just before the switch;
//   * a float word loaded AFTER a switch (and converted: lfs is a float to double conversion, which a flush mode changes) is
//     fenced as the raw integer word, before the conversion (GetFdF), and the pointer the vector loop loads samples through is
//     fenced after the switch (FenceP), so that no operation on them runs before the switch;
//   * a vector built from a fenced scalar is fenced again after the switch (the vector operations use it).
// With REX_FPCR_ONE_MODE (the Switch build: one flush mode for the whole run, the switches compile to nothing) the fences are nothing.
#if defined(REX_FPCR_ONE_MODE)
#define PGR3_SDK_AUDIO_C1_FENCE(x) ((void)0)
#define PGR3_SDK_AUDIO_C1_FENCE_INT(x) ((void)0)
#elif defined(__aarch64__)
#define PGR3_SDK_AUDIO_C1_FENCE(x) __asm__ volatile("" : "+w"(x))
#define PGR3_SDK_AUDIO_C1_FENCE_INT(x) __asm__ volatile("" : "+r"(x))
#else
#define PGR3_SDK_AUDIO_C1_FENCE(x) __asm__ volatile("" : "+x"(x))
#define PGR3_SDK_AUDIO_C1_FENCE_INT(x) __asm__ volatile("" : "+r"(x))
#endif
[[gnu::always_inline]] inline u32 FenceW(u32 w) { PGR3_SDK_AUDIO_C1_FENCE_INT(w); return w; }
[[gnu::always_inline]] inline const u8* FenceP(const u8* p) { PGR3_SDK_AUDIO_C1_FENCE_INT(p); return p; }
[[gnu::always_inline]] inline double FenceD(double x) { PGR3_SDK_AUDIO_C1_FENCE(x); return x; }
[[gnu::always_inline]] inline float FenceF(float x) { PGR3_SDK_AUDIO_C1_FENCE(x); return x; }
// lfs after a switch: the word is fenced, then converted to a double (the conversion runs under the mode of the switch before it).
[[gnu::always_inline]] inline double GetFdF(u8* base, u32 a) { return double(std::bit_cast<float>(FenceW(GetW(base, a)))); }
// fcfid of a signed integer then frsp (the original's std / lfd / fcfid / frsp): the exact fcfid result is fenced after the switch.
[[gnu::always_inline]] inline double IntToSingle(int64_t v) { return double(float(FenceD(double(v)))); }

// The 8256D580 helper's results for r3 (an unsigned 64-bit integer as a double's bits) and f1 (and the r5 it leaves).
[[gnu::always_inline]] inline void Ultod(PPCContext& ctx, u64 v) {
  if (v == 0) {
    ctx.r3.u64 = 0;
    ctx.f1.f64 = 0.0;
    return;
  }
  const u32 clz = u32(__builtin_clzll(v));
  u64 m = v << clz;
  ctx.r5.u64 = 1086u - clz;
  m = ((m >> 11) & 0xFFFFFFFFFFFFFull) | ((u64(1086u - clz) << 52) & 0x7FF0000000000000ull);
  ctx.r3.u64 = m;
  ctx.f1.u64 = m;
}

// The state block (the voice's source block, r3 of the dispatchers, r7 of the kernels): +0 the data, +4 its frames, +8 the
// frame position, +13 the channels (byte), +20 the output, +24 its samples (per channel), +28 the output position,
// +36 / +40 the gain now / its target (floats), +44 the step, +48 the fraction (floats).
inline constexpr u32 kStateBytes = 56;
// The natives take at most 256 samples (the engine's block) and 8 channels a call: the outputs are made in a local array first.
inline constexpr u32 kMaxSamples = 256;
inline constexpr u32 kMaxChans = 8;

// ---------------------------------------------------------------------------------------------------------------------
// Decoded from the instructions (see notes.md): the sample-rate converting sources at an output that is a multiple of one
// block and 16-byte aligned. A 32.32 fixed-point input position P (fraction word * 2^32, step * 2^32, both fctidz), sample
// m of the call reads the frames i = (P_m >> 32) and i + 1 (P_m = fraction + m step), the fraction f_m = float(low32(P_m) >> 1)
// / 2^31 (vsrw 1, vcfux 31), and makes (b - a) f + a, times the gain g_m. The gain: g_m = g + d (m mod B) where B is the block
// (vector lanes, K = the image's {0,1,2,3} ... vectors), stepped by d B a block (fmuls(d, the image's B as a float)),
// d = (target - g) / float(n) in single precision; the target is stored to the state's gain word first.
//   float  (B = 4 samples a block): a, b = the raw float words (no conversion; a signalling NaN stays as it is, and any NaN in
//          a result is declined); the add is vaddfp of the product (not fused), except channel 3 of the 6-channel kernel
//          (82475858), which uses vmaddfp (b - a, f, a): REX_VMADDFP, fused or not as the tree builds it.
//   uint8  (B = 16 samples a block): a, b = float(signed byte (x + 0x80 as a byte)) / 128 (vaddubm 0x80, vupk, vcfsx 7); the
//          group of samples 4..7 (the second vector of a block) of channel 0 of the 1-channel kernel (8241....) uses vmaddfp.
// Channels are read interleaved (a frame is C samples) and written deinterleaved, a row of 1024 bytes a channel.
// Afterwards position = min((input end - data) / (channels * sample bytes), frames) (divwu, unsigned), outpos = min((output
// end - output) / 4, samples), the gain word = the target (as lfs/stfs leave it), and the fraction word = float(low 32 bits
// of the final P * 2^-32) (8256D580 converts it; r3 leaves as it leaves it; f1 too in the uint8 kernels, in the float kernels
// it then holds that fraction as a double).
// Declined: n not above 0 or above 256 or not a multiple of the block, an output address not 16-aligned (the kernel's
// stvx would mask it), channels 0 (the original's divwu traps), the state's channel count other than... (any is accepted:
// it only scales the position), a step outside [0, 64), a fraction outside [0, 2^20) (NaN included), a float input load
// that would straddle a 16-byte line (lvlx), ranges that are not one stretch of memory, the output over the input or over
// the state block, the input over the state block, and any NaN in the results (which of two NaNs an operation returns
// follows the host's operand order).
//
// One block's group of 4 outputs of one channel.
[[gnu::always_inline]] inline simde__m128 Lin4(bool fused, simde__m128 a, simde__m128 b, simde__m128i fr, simde__m128 g) {
  const simde__m128 q = REX_VCFUX_N(fr, 31);
  const simde__m128 t = simde_mm_sub_ps(b, a);
  simde__m128 r;
  if (fused) r = REX_VMADDFP(t, q, a);
  else r = simde_mm_add_ps(simde_mm_mul_ps(t, q), a);
  return simde_mm_mul_ps(r, g);
}

// FUSE: bit (c * 4 + group) set when the original uses vmaddfp there (float: group is always 0).
template <class S, bool U8, u32 C, u32 FUSE>
[[gnu::always_inline]] inline bool Kernel(PPCContext& ctx, u8* base, S& s, u32 csr0, u32 st, u32 inptr, u32 outptr, u32 nu) {
  constexpr u32 BLK = U8 ? 16 : 4;
  constexpr u32 SZ = U8 ? 1 : 4;
  constexpr u32 NG = BLK / 4;  // groups of 4 samples a block
  constexpr u32 stride = C * SZ;
  const u32 ch = GetB(base, st + 13);
  const u32 frames = GetW(base, st + 4);
  const u32 outbuf = GetW(base, st + 20);
  const u32 cap = GetW(base, st + 24);
  const u32 inbuf = GetW(base, st + 0);
  const int32_t n = int32_t(nu);
  if (n <= 0 || n > int32_t(kMaxSamples) || (nu % BLK) || (outptr & 15u) || ch == 0 || C > kMaxChans) [[unlikely]] return DeclineFlush(ctx, csr0);
  // Fences (see PGR3_SDK_AUDIO_C1_FENCE): the float operands are taken after the switch to flush-off, as fenced words.
  const double fracd = GetFdF(base, st + 48), stepd = GetFdF(base, st + 44);
  const double k32 = GetD(base, 0x82006DB8u);  // 2^32
  const int64_t fixf = rex::ppc::fctidz(fracd * k32), fixs = rex::ppc::fctidz(stepd * k32);
  if (fracd != fracd || stepd != stepd || fixf < 0 || fixf >= (int64_t(1) << 52) || fixs < 0 || fixs >= (int64_t(1) << 38)) [[unlikely]] return DeclineFlush(ctx, csr0);
  const u64 pend = u64(fixf) + u64(n) * u64(fixs);
  const u64 pmax = u64(fixf) + u64(n - 1) * u64(fixs);
  const u64 in_bytes = ((pmax >> 32) + 2u) * stride;
  const u64 out_bytes = u64(C - 1) * 1024 + u64(n) * 4;
  if (!Straight(inptr, in_bytes) || !Straight(outptr, out_bytes)) [[unlikely]] return DeclineFlush(ctx, csr0);
  if (Overlap(outptr, out_bytes, inptr, in_bytes) || Overlap(outptr, out_bytes, st, kStateBytes) || Overlap(inptr, in_bytes, st, kStateBytes)) [[unlikely]] return DeclineFlush(ctx, csr0);
  const u8* ip = ::banjo::hot::Raw(base, inptr);
  const u32 tw = GetW(base, st + 40);
  const u32 gw = GetW(base, st + 36);
  const double g0 = double(std::bit_cast<float>(FenceW(gw)));
  const double d = REX_FDIVS(REX_FSUBS(double(std::bit_cast<float>(FenceW(tw))), g0), IntToSingle(int64_t(n)));
  const double dB = REX_FMULS(d, GetFdF(base, U8 ? 0x82006DE0u : 0x8200590Cu));
  float K[NG][4];
  for (u32 j = 0; j < NG; ++j)
    for (u32 k = 0; k < 4; ++k) K[j][k] = std::bit_cast<float>(GetW(base, 0x82006DC0u + 16u * j + 4u * k));
  // The three scalars the vector part splats are single floats made in the flush-off mode (the original's stfs): fenced before
  // the switch to flush-on (a denormal float converted under the on mode would be flushed), the splats fenced after it.
  const float fd = FenceF(float(d)), fdB = FenceF(float(dB)), fg0 = FenceF(float(g0));
  ctx.fpscr.enableFlushModeUnconditional();
  simde__m128 vd = simde_mm_set1_ps(fd), vdB = simde_mm_set1_ps(fdB), vg0 = simde_mm_set1_ps(fg0);
  PGR3_SDK_AUDIO_C1_FENCE(vd);
  PGR3_SDK_AUDIO_C1_FENCE(vdB);
  PGR3_SDK_AUDIO_C1_FENCE(vg0);
  ip = FenceP(ip);  // the samples are loaded and converted after the switch
  simde__m128 G[NG];
  for (u32 j = 0; j < NG; ++j) G[j] = simde_mm_add_ps(vg0, simde_mm_mul_ps(vd, simde_mm_loadu_ps(K[j])));
  const bool unal = !U8 && (inptr & 3u);
  bool bad = false;
  float w[C * kMaxSamples];
  for (u32 b0 = 0; b0 < u32(n); b0 += BLK) {
    alignas(16) float av[C][BLK], bv[C][BLK];  // float format: the raw words
    alignas(16) int32_t ai[C][BLK], bi[C][BLK];  // uint8 format: the biased signed bytes
    alignas(16) u32 fr[BLK];
    for (u32 k = 0; k < BLK; ++k) {
      const u64 p = u64(fixf) + u64(b0 + k) * u64(fixs);
      fr[k] = u32(p) >> 1;
      const u8* q = ip + stride * u32(p >> 32);
      for (u32 c = 0; c < C; ++c) {
        if constexpr (U8) {
          ai[c][k] = int32_t(int8_t(u8(q[c] + 0x80u)));  // vaddubm 0x80, then vupk to words
          bi[c][k] = int32_t(int8_t(u8(q[stride + c] + 0x80u)));
        } else {
          if (unal) [[unlikely]] {
            const u32 aa = inptr + stride * u32(p >> 32) + 4u * c;
            if (((aa & 15u) > 12u) || (((aa + stride) & 15u) > 12u)) bad = true;
          }
          av[c][k] = std::bit_cast<float>(Ld32(q + 4u * c));
          bv[c][k] = std::bit_cast<float>(Ld32(q + stride + 4u * c));
        }
      }
    }
    for (u32 c = 0; c < C; ++c) {
      for (u32 j = 0; j < NG; ++j) {
        simde__m128 a4, b4;
        if constexpr (U8) {
          // vcfsx 7 of the signed bytes
          a4 = REX_VCFSX_N(simde_mm_loadu_si128((const simde__m128i*)&ai[c][4 * j]), 7);
          b4 = REX_VCFSX_N(simde_mm_loadu_si128((const simde__m128i*)&bi[c][4 * j]), 7);
        } else {
          a4 = simde_mm_loadu_ps(&av[c][4 * j]);
          b4 = simde_mm_loadu_ps(&bv[c][4 * j]);
        }
        const simde__m128 o = Lin4(((FUSE >> (c * 4 + j)) & 1u) != 0, a4, b4, simde_mm_loadu_si128((const simde__m128i*)(fr + 4 * j)), G[j]);
        simde_mm_storeu_ps(&w[c * kMaxSamples + b0 + 4 * j], o);
      }
    }
    for (u32 j = 0; j < NG; ++j) G[j] = simde_mm_add_ps(G[j], vdB);
  }
  u32 nan = bad ? 1u : 0u;
  for (u32 c = 0; c < C; ++c)
    for (u32 i = 0; i < u32(n); ++i) nan |= u32((std::bit_cast<u32>(w[c * kMaxSamples + i]) << 1) > 0xFF000000u);
  if (nan) [[unlikely]] return DeclineFlush(ctx, csr0);
  for (u32 c = 0; c < C; ++c)
    if (!s.Note(outptr + c * 1024u, u32(n) * 4u)) [[unlikely]] return true;
  if (!s.Note(st + 8, 4) || !s.Note(st + 28, 4) || !s.Note(st + 36, 4) || !s.Note(st + 48, 4)) [[unlikely]] return true;
  u8* op = ::banjo::hot::Raw(base, outptr);
  for (u32 c = 0; c < C; ++c) {
    for (u32 i = 0; i < u32(n); ++i) St32(op + c * 1024u + 4u * i, std::bit_cast<u32>(w[c * kMaxSamples + i]));
    CardStores(base, outptr + c * 1024u, u32(n) / 4u, 16);
  }
  const u32 in_end = inptr + stride * u32(pend >> 32);
  const u32 out_end = outptr + u32(n) * 4u;
  const u32 q = (in_end - inbuf) / (ch * SZ);
  const u32 newpos = q < frames ? q : frames;
  const u32 o = (out_end - outbuf) >> 2;
  const u32 newout = o < cap ? o : cap;
  St32(::banjo::hot::Raw(base, st + 36), QuietBits(tw));
  ::banjo::hot::Card(base, st + 36, 4);
  St32(::banjo::hot::Raw(base, st + 8), newpos);
  ::banjo::hot::Card(base, st + 8, 4);
  St32(::banjo::hot::Raw(base, st + 28), newout);
  ::banjo::hot::Card(base, st + 28, 4);
  Ultod(ctx, u64(u32(pend)));
  ctx.fpscr.disableFlushMode();
  // The multiply and frsp run in the flush-off mode again: the value is fenced after the switch, and the vector results above were
  // all complete before this point (the NaN test of w[] decided the branch before it).
  const double f1v = FenceD(ctx.f1.f64);
  const double fs = double(float(f1v * GetD(base, 0x82006DB0u)));  // 2^-32
  if constexpr (!U8) ctx.f1.f64 = fs;  // the float kernels' frsp goes to f1, the uint8 kernels' to f3 (f1 stays 8256D580's result)
  St32(::banjo::hot::Raw(base, st + 48), std::bit_cast<u32>(float(fs)));
  ::banjo::hot::Card(base, st + 48, 4);
  return true;
}

// The kernel as a function of its own: r3 the input pointer, r5 the output pointer, r6 the sample count, r7 the state.
template <class S, bool U8, u32 C, u32 FUSE>
[[gnu::always_inline]] inline bool KernelNative(PPCContext& ctx, u8* base, S& s) {
  const u32 st = ctx.r7.u32;
  if (!Straight(st, kStateBytes)) [[unlikely]] return false;
  const u32 csr0 = ctx.fpscr.csr;
  const u32 nu = ctx.r6.u32;
  const u32 inptr = ctx.r3.u32, outptr = ctx.r5.u32;
  if ((outptr & 15u) || int32_t(nu) <= 0) [[unlikely]] return false;
  ctx.fpscr.disableFlushMode();
  return Kernel<S, U8, C, FUSE>(ctx, base, s, csr0, st, inptr, outptr, nu);
}
}  // namespace pgr3_sdk_audio_c1

// Kill switches: define PGR3_SDK_AUDIO_C1_OFF (all) or PGR3_SDK_AUDIO_C1_OFF_<ADDRESS> (one) to make a native decline always.
namespace pgr3_sdk_audio_c1 {
#if defined(PGR3_SDK_AUDIO_C1_OFF) || defined(PGR3_SDK_AUDIO_C1_OFF_824752D8)
inline constexpr bool kOff_824752D8 = true;
#else
inline constexpr bool kOff_824752D8 = false;
#endif
#if defined(PGR3_SDK_AUDIO_C1_OFF) || defined(PGR3_SDK_AUDIO_C1_OFF_82475558)
inline constexpr bool kOff_82475558 = true;
#else
inline constexpr bool kOff_82475558 = false;
#endif
#if defined(PGR3_SDK_AUDIO_C1_OFF) || defined(PGR3_SDK_AUDIO_C1_OFF_82475858)
inline constexpr bool kOff_82475858 = true;
#else
inline constexpr bool kOff_82475858 = false;
#endif
#if defined(PGR3_SDK_AUDIO_C1_OFF) || defined(PGR3_SDK_AUDIO_C1_OFF_82475F78)
inline constexpr bool kOff_82475F78 = true;
#else
inline constexpr bool kOff_82475F78 = false;
#endif
#if defined(PGR3_SDK_AUDIO_C1_OFF) || defined(PGR3_SDK_AUDIO_C1_OFF_82476400)
inline constexpr bool kOff_82476400 = true;
#else
inline constexpr bool kOff_82476400 = false;
#endif
#if defined(PGR3_SDK_AUDIO_C1_OFF) || defined(PGR3_SDK_AUDIO_C1_OFF_82476A38)
inline constexpr bool kOff_82476A38 = true;
#else
inline constexpr bool kOff_82476A38 = false;
#endif
}  // namespace pgr3_sdk_audio_c1

#define PGR3_SDK_AUDIO_C1_NATIVE(ADDR, FN, U8, C, FUSE)                                                             \
  namespace n_##ADDR {                                                                                              \
  template <class S>                                                                                                \
  [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {                      \
    if constexpr (::banjo::hand::pgr3_sdk_audio_c1::kOff_##ADDR) return false;                                      \
    else return ::banjo::hand::pgr3_sdk_audio_c1::FN<S, U8, C, FUSE>(ctx, base, s);                                 \
  }                                                                                                                 \
  }
// Ported by tools/port_natives.py from PGR4 native 8241F4C8 (same instructions, addresses remapped).
PGR3_SDK_AUDIO_C1_NATIVE(824752D8, KernelNative, false, 2, 0)
// Ported by tools/port_natives.py from PGR4 native 8241F748 (same instructions, addresses remapped).
PGR3_SDK_AUDIO_C1_NATIVE(82475558, KernelNative, false, 4, 0)
// Ported by tools/port_natives.py from PGR4 native 8241FA48 (same instructions, addresses remapped).
PGR3_SDK_AUDIO_C1_NATIVE(82475858, KernelNative, false, 6, 0x1000)
// Ported by tools/port_natives.py from PGR4 native 82420168 (same instructions, addresses remapped).
PGR3_SDK_AUDIO_C1_NATIVE(82475F78, KernelNative, true, 2, 0)
// Ported by tools/port_natives.py from PGR4 native 824205F0 (same instructions, addresses remapped).
PGR3_SDK_AUDIO_C1_NATIVE(82476400, KernelNative, true, 4, 0)
// Ported by tools/port_natives.py from PGR4 native 82420C28 (same instructions, addresses remapped).
PGR3_SDK_AUDIO_C1_NATIVE(82476A38, KernelNative, true, 6, 0)
}  // namespace banjo::hand