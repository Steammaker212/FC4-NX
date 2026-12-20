// Project Gotham Racing 3 (XDK 2.0.2099, title 4D5307D1): hand-written natives of the SDK's XAudio library code that runs
// as guest code (sample sources, unity-rate converters). Every native here is EXACT: the same output samples, the same
// state words, the same store-card marks and the same flush-mode state as the recompiled original, for every input it
// accepts; where an input is outside what it reproduces exactly it returns false before writing anything.
//
// Form: banjo_hand_natives.h's (template <class S> bool Native(PPCContext&, uint8_t*, S&); false = declined, nothing
// written; s.Note before the stores). Put at the end of banjo_hand_natives.h inside namespace banjo::hand, or include
// it after the generated pch (it has its own includes). A kill switch macro per native: PGR3_SDK_AUDIO_OFF_<ADDRESS>
// (or PGR3_SDK_AUDIO_OFF for all); all default to on.
//
// What is NOT written, by design: the original's own frame below the caller's r1 (red-zone words, register saves,
// scratch for lvlx / stvx emulation): dead after the return. Volatile registers the original uses as scratch are not
// reproduced (the hand_lines.txt exact= list names those that are).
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

namespace pgr3_sdk_audio {

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;

[[gnu::always_inline]] inline u32 Ld32(const u8* p) { u32 v; std::memcpy(&v, p, 4); return __builtin_bswap32(v); }
[[gnu::always_inline]] inline void St32(u8* p, u32 v) { v = __builtin_bswap32(v); std::memcpy(p, &v, 4); }
[[gnu::always_inline]] inline float LdF(const u8* p) { return std::bit_cast<float>(Ld32(p)); }
// A float as lfs then stfs leave it: a signalling NaN comes out quiet (the double conversions in between set the quiet bit;
// written out so that no compiler may fold the round trip away).
[[gnu::always_inline]] inline u32 QuietBits(u32 w) {
  return ((w & 0x7F800000u) == 0x7F800000u && (w & 0x007FFFFFu)) ? (w | 0x00400000u) : w;
}
[[gnu::always_inline]] inline float LdFQ(const u8* p) { return std::bit_cast<float>(QuietBits(Ld32(p))); }
[[gnu::always_inline]] inline void StF(u8* p, float f) { St32(p, std::bit_cast<u32>(f)); }
[[gnu::always_inline]] inline u32 GetW(u8* base, u32 a) { return Ld32(::banjo::hot::Raw(base, a)); }
[[gnu::always_inline]] inline u32 GetB(u8* base, u32 a) { return *::banjo::hot::Raw(base, a); }
[[gnu::always_inline]] inline double GetFd(u8* base, u32 a) { return double(LdF(::banjo::hot::Raw(base, a))); }  // lfs
[[gnu::always_inline]] inline double GetD(u8* base, u32 a) { u64 v; std::memcpy(&v, ::banjo::hot::Raw(base, a), 8); return std::bit_cast<double>(__builtin_bswap64(v)); }  // lfd

// [a, a + n) is one stretch of host memory (no wrap round 4 GB, not across the physical-view boundary). n >= 1.
[[gnu::always_inline]] inline bool Straight(u32 a, u64 n) {
  if (u64(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(u32(a + n - 1u));
}
// [a, a + an) and [b, b + bn) share a byte (both Straight).
[[gnu::always_inline]] inline bool Overlap(u32 a, u64 an, u32 b, u64 bn) { return u64(a) < u64(b) + bn && u64(b) < u64(a) + an; }

// The store cards of `count` consecutive stores of `size` bytes from `a`: each store marks the page of its first byte
// (a store running into the next page marks only its first), as the generated REX_CARD does.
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
//     fenced as the raw integer word, before the conversion (GetFdF), and a pointer the loop loads samples through is fenced
//     after the switch (FenceP), so that no operation on it runs before the switch;
//   * a vector built from a fenced scalar is fenced again after the switch (the vector operations use it).
// With REX_FPCR_ONE_MODE (the Switch build: one flush mode for the whole run, the switches compile to nothing) the fences are nothing.
#if defined(REX_FPCR_ONE_MODE)
#define PGR3_SDK_AUDIO_FENCE(x) ((void)0)
#define PGR3_SDK_AUDIO_FENCE_INT(x) ((void)0)
#elif defined(__aarch64__)
#define PGR3_SDK_AUDIO_FENCE(x) __asm__ volatile("" : "+w"(x))
#define PGR3_SDK_AUDIO_FENCE_INT(x) __asm__ volatile("" : "+r"(x))
#else
#define PGR3_SDK_AUDIO_FENCE(x) __asm__ volatile("" : "+x"(x))
#define PGR3_SDK_AUDIO_FENCE_INT(x) __asm__ volatile("" : "+r"(x))
#endif
[[gnu::always_inline]] inline u32 FenceW(u32 w) { PGR3_SDK_AUDIO_FENCE_INT(w); return w; }
[[gnu::always_inline]] inline const u8* FenceP(const u8* p) { PGR3_SDK_AUDIO_FENCE_INT(p); return p; }
[[gnu::always_inline]] inline double FenceD(double x) { PGR3_SDK_AUDIO_FENCE(x); return x; }
[[gnu::always_inline]] inline float FenceF(float x) { PGR3_SDK_AUDIO_FENCE(x); return x; }
// lfs after a switch: the word is fenced, then converted to a double (the conversion runs under the mode of the switch before it).
[[gnu::always_inline]] inline double GetFdF(u8* base, u32 a) { return double(std::bit_cast<float>(FenceW(GetW(base, a)))); }
// fcfid of a signed integer then frsp (the original's std / lfd / fcfid / frsp): the exact fcfid result is fenced after the switch.
[[gnu::always_inline]] inline double IntToSingle(int64_t v) { return double(float(FenceD(double(v)))); }

// The state word the dispatchers and kernels read (the voice's source block, r3): +0 the data, +4 its frames, +8 the
// frame position, +13 the channels (byte), +20 the output, +24 its samples (per channel), +28 the output position,
// +36 / +40 the gain now / its target (floats), +44 the step, +48 the fraction.
inline constexpr u32 kStateBytes = 56;
// The natives take at most 256 frames (the engine's block) and 8 channels a call: the outputs are made in a local array first.
inline constexpr u32 kMaxFrames = 256;
inline constexpr u32 kMaxChans = 8;


// ---------------------------------------------------------------------------------------------------------------------
// The unity-rate sources (XAudio's source voice at the output rate: no sample-rate conversion): for each of three sample
// formats (32-bit float, 16-bit signed, 8-bit unsigned PCM) five kernels, any channel count (the first), 1, 2, 4 and 6
// channels:
//   float  82425BA0, 82425D30, 82425E40, 82425F60, 82426098
//   s16    824261E8, 82426400, 82426530, 82426688, 82426828
//   u8     82426A18, 82426C10, 82426D40, 82426E98, 82427038
// They have no direct caller (the tables at 0x820F2058 and 0x820F2148: the dispatchers 8242AAA8 / 8242AC88 / 8242AEB8 / ...
// call the 1- and 2-channel float ones, and the kernels of the other formats, when their vector path does not apply).
// Each multiplies the interleaved input frames by a gain that ramps toward the target and writes the channels
// deinterleaved, 1024 bytes apart (256 floats a channel), advancing the voice's position words:
//   n = min(frames - position, samples - outpos) (signed words); the ramp step d = (target - g) / float(samples - outpos)
//   (fsubs, fdivs; the divisor is the room, not n); for each of n frames, for each channel c:
//     float: out = fmuls(in, g);  s16: out = fmuls(fmuls(float(in), k), g);  u8: out = fmuls(fmuls(fsubs(float(in), b), k), g)
//   then g = fadds(d, g). Afterwards position = min((in end - data) / (bytes of a frame), frames) (divwu, unsigned min),
//   gain = g, outpos = min((out end - output) / 4, samples) (unsigned min).
//   The constants are read from the image as the original reads them: k = the float at 0x820DFF7C (s16: 1/32768), and for u8
//   b = the float at 0x82011A48 and k = the float at 0x820AD4E4.
// Declined: n <= 0 (the original counts down from n and never stops), channels = 0 (the original's divwu traps), n above
// 65,536, more than 256 frames with more than one output channel (the channels' ranges would overlap), ranges that are
// not one stretch of memory, the output over the input or over the state block.
// The kernels leave r3 as it came; scratch registers and the stack below r1 are not reproduced. Flush mode: off (the
// scalar float unit, as the original's first lfs sets it).
struct FmtFloat {
  static constexpr u32 kShift = 2;
  struct K {};
  static K Consts(u8*) { return {}; }
  [[gnu::always_inline]] static double In(const u8* p, const K&) { return double(LdFQ(p)); }
  [[gnu::always_inline]] static float History(const u8* p, const K&) { return LdFQ(p); }
  [[gnu::always_inline]] static void Finish(u8* p, float h, const K&) { St32(p, QuietBits(std::bit_cast<u32>(h))); }
  [[gnu::always_inline]] static u32 Out(const u8* p, const K& k, double g) { return std::bit_cast<u32>(float(REX_FMULS(In(p, k), g))); }
};
struct FmtS16 {
  static constexpr u32 kShift = 1;
  struct K { double k, k16; };
  static K Consts(u8* base) { return {GetFdF(base, 0x820DFF7Cu), GetFdF(base, 0x82002A08u)}; }
  [[gnu::always_inline]] static double Raw(const u8* p, const K& c) {
    uint16_t h; std::memcpy(&h, p, 2);
    const int32_t v = int16_t(__builtin_bswap16(h));
    return REX_FMULS(double(float(v)), c.k);
  }
  [[gnu::always_inline]] static double In(const u8* p, const K& c) { return Raw(p, c); }
  [[gnu::always_inline]] static float History(const u8* p, const K& c) { return float(Raw(p, c)); }
  // The history leaves as the int16 in the word's first halfword (the low halfword keeps the float's): clamped to 32767 and,
  // as the SDK has it, to -32738 (not -32768) at the bottom.
  [[gnu::always_inline]] static void Finish(u8* p, float h, const K& c) {
    St32(p, std::bit_cast<u32>(h));
    const int32_t v = int32_t(uint32_t(rex::ppc::fctiwz(REX_FMULS(double(h), c.k16))));
    const uint16_t w = v >= 32767 ? uint16_t(32767) : (v > -32768 ? uint16_t(v) : uint16_t(-32738));
    const uint16_t be = __builtin_bswap16(w);
    std::memcpy(p, &be, 2);
  }
  [[gnu::always_inline]] static u32 Out(const u8* p, const K& c, double g) { return std::bit_cast<u32>(float(REX_FMULS(Raw(p, c), g))); }
};
struct FmtU8 {
  static constexpr u32 kShift = 0;
  struct K { double b, k, k8; };
  static K Consts(u8* base) { return {GetFdF(base, 0x82011A48u), GetFdF(base, 0x820AD4E4u), GetFdF(base, 0x820D21B8u)}; }
  [[gnu::always_inline]] static double In(const u8* p, const K& c) { return REX_FMULS(REX_FSUBS(double(float(int32_t(*p))), c.b), c.k); }
  [[gnu::always_inline]] static float History(const u8* p, const K& c) { return float(In(p, c)); }
  // The history leaves as a byte in the word's first byte: 128 - the scaled value, clamped to 0..255.
  [[gnu::always_inline]] static void Finish(u8* p, float h, const K& c) {
    St32(p, std::bit_cast<u32>(h));
    const int32_t v = int32_t(uint32_t(rex::ppc::fctiwz(REX_FMULS(double(h), c.k8))));
    const int32_t r = int32_t(128u - uint32_t(v));
    *p = r >= 255 ? u8(255) : (r > 0 ? u8(r) : u8(0));
  }
  [[gnu::always_inline]] static u32 Out(const u8* p, const K& c, double g) { return std::bit_cast<u32>(float(REX_FMULS(In(p, c), g))); }
};

template <class F, u32 C, class S>
[[gnu::always_inline]] inline bool Unity(PPCContext& ctx, u8* base, S& s) {
  const u32 st = ctx.r3.u32;
  if (!Straight(st, kStateBytes)) [[unlikely]] return false;
  const u32 pos = GetW(base, st + 8);
  const u32 ch = GetB(base, st + 13);
  const u32 outpos = GetW(base, st + 28);
  const u32 cap = GetW(base, st + 24);
  const u32 frames = GetW(base, st + 4);
  const u32 outbuf = GetW(base, st + 20);
  const u32 inbuf = GetW(base, st + 0);
  const int32_t avail = int32_t(frames - pos), room = int32_t(cap - outpos);
  const int32_t n = avail < room ? avail : room;
  constexpr u32 kC = C;
  const u32 chans = kC ? kC : ch;  // the frame stride in samples; the output channels
  if (n <= 0 || n > int32_t(kMaxFrames) || ch == 0 || chans > kMaxChans) [[unlikely]] return false;
  constexpr u32 sh = F::kShift;
  const u32 inptr = u32(u32(int32_t(ch) * int32_t(pos)) << sh) + inbuf;
  const u32 outptr = (outpos << 2) + outbuf;
  const u64 in_bytes = (u64(n) * chans) << sh;
  const u64 out_bytes = u64(chans - 1) * 1024 + u64(n) * 4;
  if (!Straight(inptr, in_bytes) || !Straight(outptr, out_bytes)) [[unlikely]] return false;
  if (Overlap(outptr, out_bytes, inptr, in_bytes) || Overlap(outptr, out_bytes, st, kStateBytes)) [[unlikely]] return false;
  const u8* ip = ::banjo::hot::Raw(base, inptr);
  const u32 csr0 = ctx.fpscr.csr;
  ctx.fpscr.disableFlushMode();
  // Fences (see PGR3_SDK_AUDIO_FENCE): every float operand is taken after the switch; the constants, the gain and the target as
  // fenced words, the sample pointer fenced so that the sample conversions of the loop cannot run before the switch.
  ip = FenceP(ip);
  const typename F::K k = F::Consts(base);
  double g = GetFdF(base, st + 36);
  const double target = GetFdF(base, st + 40);
  const double d = REX_FDIVS(REX_FSUBS(target, g), IntToSingle(int64_t(room)));
  // The outputs first (a NaN anywhere declines: which NaN a two-NaN operation returns follows the host's operand order).
  u32 w[kMaxChans * kMaxFrames];
  u32 nan = 0;
  constexpr u32 step = 1u << sh;
  for (int32_t i = 0; i < n; ++i) {
    for (u32 c = 0; c < chans; ++c) {
      const u32 v = F::Out(ip + step * c, k, g);
      nan |= u32((v << 1) > 0xFF000000u);
      w[c * kMaxFrames + u32(i)] = v;
    }
    ip += step * chans;
    g = REX_FADDS(d, g);
  }
  const u32 gw = std::bit_cast<u32>(float(g));
  if (nan | u32((gw << 1) > 0xFF000000u)) [[unlikely]] return DeclineFlush(ctx, csr0);
  for (u32 c = 0; c < chans; ++c)
    if (!s.Note(outptr + c * 1024u, u32(n) * 4u)) [[unlikely]] return true;
  if (!s.Note(st + 8, 4) || !s.Note(st + 28, 4) || !s.Note(st + 36, 4)) [[unlikely]] return true;
  u8* op = ::banjo::hot::Raw(base, outptr);
  for (u32 c = 0; c < chans; ++c) {
    for (u32 i = 0; i < u32(n); ++i) St32(op + c * 1024u + 4u * i, w[c * kMaxFrames + i]);
    CardStores(base, outptr + c * 1024u, u32(n), 4);
  }
  const u32 in_end = inptr + u32(in_bytes);
  const u32 out_end = outptr + u32(n) * 4u;
  const u32 q = (in_end - inbuf) / (ch << sh);
  const u32 newpos = q < frames ? q : frames;
  const u32 o = (out_end - outbuf) >> 2;
  const u32 newout = o < cap ? o : cap;
  St32(::banjo::hot::Raw(base, st + 8), newpos);
  ::banjo::hot::Card(base, st + 8, 4);
  St32(::banjo::hot::Raw(base, st + 36), gw);
  ::banjo::hot::Card(base, st + 36, 4);
  St32(::banjo::hot::Raw(base, st + 28), newout);
  ::banjo::hot::Card(base, st + 28, 4);
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// The doubling sources (XAudio's source voice with the output at twice the input rate: every input sample makes two output
// samples, the midpoint with the sample before it and the sample itself), the same three formats and five channel counts:
//   float  82427228 (any channel count), 82427518 (1), 82427660 (2), 824277D0 (4), 82427988 (6)
//   s16    82427B98, 824280F0, 824282C8, 82428538, 824288D8
//   u8     82428DC0, 82429318, 824294F0, 82429768, 82429B18
// (the tables at 0x820F20A8..: the dispatchers 8242BCF8 / 8242BF80 / 8242C248 call the 1-channel ones when their vector path
// does not apply). The state block holds a history word per channel at +52 + 4 c (the previous sample, a float).
//   The integer formats first convert each channel's history word as they find it: an int16 (s16) or a byte (u8) in the
//   word's first (big-endian high) halfword / byte, converted as the samples are and stored back as a float.
//   room = samples - outpos, half = room / 2 (truncating), n = min(frames - position, half) (signed); the step
//   d = (target - g) / float(half) (fsubs, fdivs), dd = fmuls(d, c0) with c0 the float at 0x82000F64; for each of n frames:
//   gm = fadds(d, g); for each channel c: x = the converted input sample, p = the history float (lfs), history = x,
//     out[2 i] = fmuls(fmuls(fadds(x, p), g), c2) (c2 the float at 0x82001090), out[2 i + 1] = fmuls(gm, x),
//   then g = fadds(dd, g). Then position, gain and outpos as the unity kernels (outpos counts the doubled samples).
// Declined: n <= 0, channels = 0, n above 65,536, more than 128 frames with more than one output channel, ranges that are
// not one stretch of memory, the output over the input or over the state block (including the history words).
template <class F, u32 C, class S>
[[gnu::always_inline]] inline bool Double(PPCContext& ctx, u8* base, S& s) {
  const u32 st = ctx.r3.u32;
  const u32 ch = GetB(base, st + 13);
  constexpr u32 kC = C;
  const u32 chans = kC ? kC : ch;
  if (ch == 0 || chans == 0 || chans > kMaxChans) [[unlikely]] return false;
  if (!Straight(st, 52u + 4u * chans)) [[unlikely]] return false;
  const u32 pos = GetW(base, st + 8);
  const u32 outpos = GetW(base, st + 28);
  const u32 cap = GetW(base, st + 24);
  const u32 frames = GetW(base, st + 4);
  const u32 outbuf = GetW(base, st + 20);
  const u32 inbuf = GetW(base, st + 0);
  const int32_t avail = int32_t(frames - pos), room = int32_t(cap - outpos);
  const int32_t half = room / 2;  // srawi 1 + addze: truncating
  const int32_t n = avail < half ? avail : half;
  if (n <= 0 || n > int32_t(kMaxFrames / 2)) [[unlikely]] return false;
  constexpr u32 sh = F::kShift;
  const u32 inptr = u32(u32(int32_t(ch) * int32_t(pos)) << sh) + inbuf;
  const u32 outptr = (outpos << 2) + outbuf;
  const u64 in_bytes = (u64(n) * chans) << sh;
  const u64 out_bytes = u64(chans - 1) * 1024 + u64(n) * 8;
  const u32 state_bytes = 52u + 4u * chans;
  if (!Straight(inptr, in_bytes) || !Straight(outptr, out_bytes)) [[unlikely]] return false;
  if (Overlap(outptr, out_bytes, inptr, in_bytes) || Overlap(outptr, out_bytes, st, state_bytes) || Overlap(inptr, in_bytes, st, state_bytes)) [[unlikely]] return false;
  const u8* ip = ::banjo::hot::Raw(base, inptr);
  u8* hist = ::banjo::hot::Raw(base, st + 52);
  const u32 csr0 = ctx.fpscr.csr;
  ctx.fpscr.disableFlushMode();
  // Fences (see PGR3_SDK_AUDIO_FENCE): the operands of every float operation are taken after the switch (constants, gain, target
  // as fenced words; the sample pointer and the history pointer fenced).
  ip = FenceP(ip);
  const u8* hist_r = FenceP(hist);
  const typename F::K k = F::Consts(base);
  const double c0 = GetFdF(base, 0x82000F64u), c2 = GetFdF(base, 0x82001090u);
  double g = GetFdF(base, st + 36);
  const double target = GetFdF(base, st + 40);
  const double d = REX_FDIVS(REX_FSUBS(target, g), IntToSingle(int64_t(half)));
  const double dd = REX_FMULS(d, c0);
  float h[kMaxChans];
  for (u32 c = 0; c < chans; ++c) h[c] = F::History(hist_r + 4u * c, k);
  u32 w[kMaxChans * kMaxFrames];
  u32 nan = 0;
  constexpr u32 step = 1u << sh;
  for (int32_t i = 0; i < n; ++i) {
    const double gm = REX_FADDS(d, g);
    for (u32 c = 0; c < chans; ++c) {
      const double x = F::In(ip + step * c, k);
      const double p = double(h[c]);
      h[c] = float(x);
      const u32 v0 = std::bit_cast<u32>(float(REX_FMULS(REX_FMULS(REX_FADDS(x, p), g), c2)));
      const u32 v1 = std::bit_cast<u32>(float(REX_FMULS(gm, x)));
      nan |= u32((v0 << 1) > 0xFF000000u) | u32((v1 << 1) > 0xFF000000u);
      w[c * kMaxFrames + 2u * u32(i)] = v0;
      w[c * kMaxFrames + 2u * u32(i) + 1u] = v1;
    }
    ip += step * chans;
    g = REX_FADDS(dd, g);
  }
  const u32 gw = std::bit_cast<u32>(float(g));
  nan |= u32((gw << 1) > 0xFF000000u);
  if (nan) [[unlikely]] return DeclineFlush(ctx, csr0);
  for (u32 c = 0; c < chans; ++c)
    if (!s.Note(outptr + c * 1024u, u32(n) * 8u)) [[unlikely]] return true;
  if (!s.Note(st + 8, 4) || !s.Note(st + 28, 4) || !s.Note(st + 36, 4) || !s.Note(st + 52, 4u * chans)) [[unlikely]] return true;
  u8* op = ::banjo::hot::Raw(base, outptr);
  for (u32 c = 0; c < chans; ++c) {
    for (u32 i = 0; i < 2u * u32(n); ++i) St32(op + c * 1024u + 4u * i, w[c * kMaxFrames + i]);
    CardStores(base, outptr + c * 1024u, u32(n) * 2u, 4);
  }
  for (u32 c = 0; c < chans; ++c) F::Finish(hist + 4u * c, h[c], k);
  ::banjo::hot::Card(base, st + 52, 4u * chans);
  const u32 in_end = inptr + u32(in_bytes);
  const u32 out_end = outptr + u32(n) * 8u;
  const u32 q = (in_end - inbuf) / (ch << sh);
  const u32 newpos = q < frames ? q : frames;
  const u32 o = (out_end - outbuf) >> 2;
  const u32 newout = o < cap ? o : cap;
  St32(::banjo::hot::Raw(base, st + 8), newpos);
  ::banjo::hot::Card(base, st + 8, 4);
  St32(::banjo::hot::Raw(base, st + 36), gw);
  ::banjo::hot::Card(base, st + 36, 4);
  St32(::banjo::hot::Raw(base, st + 28), newout);
  ::banjo::hot::Card(base, st + 28, 4);
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// The sample-rate-converting sources, aligned path (XAudio's source voice with linear interpolation: a 32.32 fixed-point
// position, the output a multiple of one block of samples and 16-byte aligned). The dispatchers (no direct caller; the
// table at 0x820F2110 / 0x820F2008 are indexed by format and channels) pick the aligned kernel or the general one:
//   16-bit signed PCM:  8242A3A8 (1 channel, kernel 8241E190), 8242A488 (2, 8241E450), 8242A568 (4, 8241E780),
//                       8242A648 (6, 8241EB90)             (blocks of 8 samples)
// The natives here are the DISPATCHERS with their aligned kernels inlined; the general kernels (82422E28, 82423168,
// 82423558, 82423AC8: any alignment and count, with the history sample) stay with the copy: the native declines when the
// dispatcher would take them. The two for 1 and 2 channels (8242A3A8, 8242A488) already have inexact natives in the tree
// (pgr3_hand_audio_fx.h): these are their exact versions, off unless PGR3_SDK_AUDIO_EXACT_MONO_STEREO is defined.
//   Dispatcher: n = samples - outpos, out = output + 4 outpos, in = data + 2 channels position, avail = frames - position;
//   takes the aligned kernel when n % 8 == 0, out % 16 == 0, float(avail - 1) > fmadds(step, float(n), fraction) (or
//   unordered), and fraction >= 0 (or unordered); else the general kernel.
//   Kernel: gain = target (stored first); d = (target - g) / float(n) (fsubs, fdivs); fixed-point fraction and step
//   (fctidz of x * 2^32); for every block of 8 samples: sample m reads frames i = P_m >> 32 and i + 1 (P_m = fraction + m
//   step), fraction f = float((P_m mod 2^32) >> 1) / 2^31, gain g_m = (g + d * (m mod 8), kept as two vectors and stepped
//   by fmuls(d, 8) a block), and makes  a g + (b - a) (f g)  with a, b the int16 samples / 32768 and the last add the
//   original's vmaddfp (REX_VMADDFP: fused or not as the tree builds it). Each channel to its own 1024-byte row.
//   Then position = min((in end - data) / (2 channels), frames), outpos = min((out end - output) / 4, samples), and the
//   fraction word = float(low 32 bits of the final P / 2^32) (82480E90 converts it; r3 and f1 leave as it leaves them).
// Declined: the general-kernel cases, n above 256 or not above 0, an odd input address, a step outside [0, 64) or a
// fraction outside [0, 2^20) (NaN included), ranges that are not one stretch of memory, the output over the input or over
// the state block, and any NaN in the results (which of two NaNs an operation returns follows the host's operand order).
// One channel's block of 8 outputs for the 16-bit format: lanes 0..3 with gl, lanes 4..7 with gh.
[[gnu::always_inline]] inline void S16Block(float* out8, const int32_t* a8, const int32_t* b8, const u32* fr8, simde__m128 gl, simde__m128 gh) {
  const simde__m128i ai0 = simde_mm_loadu_si128((const simde__m128i*)a8), ai1 = simde_mm_loadu_si128((const simde__m128i*)(a8 + 4));
  const simde__m128i bi0 = simde_mm_loadu_si128((const simde__m128i*)b8), bi1 = simde_mm_loadu_si128((const simde__m128i*)(b8 + 4));
  const simde__m128i f0 = simde_mm_loadu_si128((const simde__m128i*)fr8), f1 = simde_mm_loadu_si128((const simde__m128i*)(fr8 + 4));
  const simde__m128 a0 = REX_VCFSX_N(ai0, 15), a1 = REX_VCFSX_N(ai1, 15);
  const simde__m128 b0 = REX_VCFSX_N(bi0, 15), b1 = REX_VCFSX_N(bi1, 15);
  const simde__m128 q0 = REX_VCFUX_N(f0, 31), q1 = REX_VCFUX_N(f1, 31);
  const simde__m128 o0 = REX_VMADDFP(simde_mm_sub_ps(b0, a0), simde_mm_mul_ps(q0, gl), simde_mm_mul_ps(a0, gl));
  const simde__m128 o1 = REX_VMADDFP(simde_mm_sub_ps(b1, a1), simde_mm_mul_ps(q1, gh), simde_mm_mul_ps(a1, gh));
  simde_mm_storeu_ps(out8, o0);
  simde_mm_storeu_ps(out8 + 4, o1);
}

// The 82480E90 helper's results for r3 (an unsigned 64-bit integer as a double's bits) and f1.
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

template <class S>
[[gnu::always_inline]] inline bool SrcS16Aligned(PPCContext& ctx, u8* base, S& s, u32 C) {
  const u32 st = ctx.r3.u32;
  if (!Straight(st, kStateBytes)) [[unlikely]] return false;
  const u32 csr0 = ctx.fpscr.csr;
  const u32 pos = GetW(base, st + 8);
  const u32 ch = GetB(base, st + 13);
  const u32 outpos = GetW(base, st + 28);
  const u32 cap = GetW(base, st + 24);
  const u32 frames = GetW(base, st + 4);
  const u32 outbuf = GetW(base, st + 20);
  const u32 inbuf = GetW(base, st + 0);
  const u32 nu = cap - outpos;
  const u32 outptr = (outpos << 2) + outbuf;
  const u32 inptr = u32(u32(int32_t(ch) * int32_t(pos)) << 1) + inbuf;
  const u32 availu = frames - pos;
  if (((nu & 7u) | outptr) & 15u) [[unlikely]] return false;  // the general kernel
  ctx.fpscr.disableFlushMode();
  // Fences (see PGR3_SDK_AUDIO_FENCE): fraction, step and the constants as fenced words, the integer to float conversions fenced.
  const double fracd = GetFdF(base, st + 48), stepd = GetFdF(base, st + 44);
  const double fn = IntToSingle(int64_t(int32_t(nu)));
  const double favail = IntToSingle(int64_t(int32_t(availu - 1u)));
  const double lim = REX_FMADDS_KNOWN(stepd, fn, fracd);
  const bool unordered = (favail != favail) || (lim != lim);
  if (!unordered && !(favail > lim)) [[unlikely]] return DeclineFlush(ctx, csr0);
  const double zero = GetFdF(base, 0x82000850u);
  if (fracd < zero) [[unlikely]] return DeclineFlush(ctx, csr0);
  // The kernel.
  const int32_t n = int32_t(nu);
  if (n <= 0 || n > int32_t(kMaxFrames) || ch == 0 || C > kMaxChans || (inptr & 1u)) [[unlikely]] return DeclineFlush(ctx, csr0);
  const double k32 = 4294967296.0;
  const int64_t fixf = rex::ppc::fctidz(fracd * k32), fixs = rex::ppc::fctidz(stepd * k32);
  if (fracd != fracd || stepd != stepd || fixf < 0 || fixf >= (int64_t(1) << 52) || fixs < 0 || fixs >= (int64_t(1) << 38)) [[unlikely]] return DeclineFlush(ctx, csr0);
  const u64 pend = u64(fixf) + u64(n) * u64(fixs);
  const u64 pmax = u64(fixf) + u64(n - 1) * u64(fixs);
  const u32 stride = 2u * C;
  const u64 in_bytes = ((pmax >> 32) + 2u) * stride;
  const u64 out_bytes = u64(C - 1) * 1024 + u64(n) * 4;
  if (!Straight(inptr, in_bytes) || !Straight(outptr, out_bytes)) [[unlikely]] return DeclineFlush(ctx, csr0);
  if (Overlap(outptr, out_bytes, inptr, in_bytes) || Overlap(outptr, out_bytes, st, kStateBytes)) [[unlikely]] return DeclineFlush(ctx, csr0);
  const u8* ip = ::banjo::hot::Raw(base, inptr);
  const u32 tw = GetW(base, st + 40);
  const double g0 = GetFdF(base, st + 36);
  const double d = REX_FDIVS(REX_FSUBS(double(std::bit_cast<float>(FenceW(tw))), g0), fn);
  const double d8 = REX_FMULS(d, GetFdF(base, 0x82000EA8u));
  // The three scalars the vector part splats are single floats made in the flush-off mode (the original's stfs): fenced before
  // the switch to flush-on (a denormal float converted under the on mode would be flushed), the splats fenced after it.
  const float fd = FenceF(float(d)), fd8 = FenceF(float(d8)), fg0 = FenceF(float(g0));
  ctx.fpscr.enableFlushModeUnconditional();
  simde__m128 vd = simde_mm_set1_ps(fd), vd8 = simde_mm_set1_ps(fd8), vg0 = simde_mm_set1_ps(fg0);
  PGR3_SDK_AUDIO_FENCE(vd);
  PGR3_SDK_AUDIO_FENCE(vd8);
  PGR3_SDK_AUDIO_FENCE(vg0);
  ip = FenceP(ip);  // the samples are loaded and converted after the switch
  simde__m128 gl = simde_mm_add_ps(vg0, simde_mm_mul_ps(vd, simde_mm_setr_ps(0.f, 1.f, 2.f, 3.f)));
  simde__m128 gh = simde_mm_add_ps(vg0, simde_mm_mul_ps(vd, simde_mm_setr_ps(4.f, 5.f, 6.f, 7.f)));
  float w[kMaxChans * kMaxFrames];
  u32 nan = 0;
  for (u32 b0 = 0; b0 < u32(n); b0 += 8) {
    alignas(16) int32_t a[kMaxChans][8], bb[kMaxChans][8];
    alignas(16) u32 fr[8];
    for (u32 k = 0; k < 8; ++k) {
      const u64 p = u64(fixf) + u64(b0 + k) * u64(fixs);
      fr[k] = u32(p) >> 1;
      const u8* q = ip + stride * u32(p >> 32);
      for (u32 c = 0; c < C; ++c) {
        uint16_t h0, h1;
        std::memcpy(&h0, q + 2u * c, 2);
        std::memcpy(&h1, q + stride + 2u * c, 2);
        a[c][k] = int16_t(__builtin_bswap16(h0));
        bb[c][k] = int16_t(__builtin_bswap16(h1));
      }
    }
    for (u32 c = 0; c < C; ++c) S16Block(&w[c * kMaxFrames + b0], a[c], bb[c], fr, gl, gh);
    gl = simde_mm_add_ps(gl, vd8);
    gh = simde_mm_add_ps(gh, vd8);
  }
  for (u32 i = 0; i < C * kMaxFrames; ++i) {
    if (i % kMaxFrames >= u32(n)) continue;
    nan |= u32((std::bit_cast<u32>(w[i]) << 1) > 0xFF000000u);
  }
  if (nan) [[unlikely]] return DeclineFlush(ctx, csr0);
  for (u32 c = 0; c < C; ++c)
    if (!s.Note(outptr + c * 1024u, u32(n) * 4u)) [[unlikely]] return true;
  if (!s.Note(st + 8, 4) || !s.Note(st + 28, 4) || !s.Note(st + 36, 4) || !s.Note(st + 48, 4)) [[unlikely]] return true;
  u8* op = ::banjo::hot::Raw(base, outptr);
  for (u32 c = 0; c < C; ++c) {
    for (u32 i = 0; i < u32(n); ++i) St32(op + c * 1024u + 4u * i, std::bit_cast<u32>(w[c * kMaxFrames + i]));
    CardStores(base, outptr + c * 1024u, u32(n) / 4u, 16);
  }
  const u32 in_end = inptr + stride * u32(pend >> 32);
  const u32 out_end = outptr + u32(n) * 4u;
  const u32 q = (in_end - inbuf) / (ch << 1);
  const u32 newpos = q < frames ? q : frames;
  const u32 o = (out_end - outbuf) >> 2;
  const u32 newout = o < cap ? o : cap;
  St32(::banjo::hot::Raw(base, st + 36), QuietBits(tw));
  ::banjo::hot::Card(base, st + 36, 4);
  St32(::banjo::hot::Raw(base, st + 8), newpos);
  ::banjo::hot::Card(base, st + 8, 4);
  St32(::banjo::hot::Raw(base, st + 28), newout);
  ::banjo::hot::Card(base, st + 28, 4);
  const u64 low = u64(u32(pend));
  Ultod(ctx, low);
  ctx.fpscr.disableFlushMode();
  // The multiply and frsp run in the flush-off mode again: the value is fenced after the switch, and the vector results above were
  // all complete before this point (the NaN test of w[] decided the branch before it).
  const double f1v = FenceD(ctx.f1.f64);
  ctx.f1.f64 = double(float(f1v * GetD(base, 0x820F22A0u)));  // 2^-32, a double constant
  St32(::banjo::hot::Raw(base, st + 48), std::bit_cast<u32>(float(ctx.f1.f64)));
  ::banjo::hot::Card(base, st + 48, 4);
  return true;
}

}  // namespace pgr3_sdk_audio

// Kill switches: define PGR3_SDK_AUDIO_OFF (all) or PGR3_SDK_AUDIO_OFF_<ADDRESS> (one) to make a native decline always; all default to on.
namespace pgr3_sdk_audio {
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82425BA0)
inline constexpr bool kOff_82425BA0 = true;
#else
inline constexpr bool kOff_82425BA0 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82425D30)
inline constexpr bool kOff_82425D30 = true;
#else
inline constexpr bool kOff_82425D30 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82425E40)
inline constexpr bool kOff_82425E40 = true;
#else
inline constexpr bool kOff_82425E40 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82425F60)
inline constexpr bool kOff_82425F60 = true;
#else
inline constexpr bool kOff_82425F60 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82426098)
inline constexpr bool kOff_82426098 = true;
#else
inline constexpr bool kOff_82426098 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_824261E8)
inline constexpr bool kOff_824261E8 = true;
#else
inline constexpr bool kOff_824261E8 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82426400)
inline constexpr bool kOff_82426400 = true;
#else
inline constexpr bool kOff_82426400 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82426530)
inline constexpr bool kOff_82426530 = true;
#else
inline constexpr bool kOff_82426530 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82426688)
inline constexpr bool kOff_82426688 = true;
#else
inline constexpr bool kOff_82426688 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82426828)
inline constexpr bool kOff_82426828 = true;
#else
inline constexpr bool kOff_82426828 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82426A18)
inline constexpr bool kOff_82426A18 = true;
#else
inline constexpr bool kOff_82426A18 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82426C10)
inline constexpr bool kOff_82426C10 = true;
#else
inline constexpr bool kOff_82426C10 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82426D40)
inline constexpr bool kOff_82426D40 = true;
#else
inline constexpr bool kOff_82426D40 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82426E98)
inline constexpr bool kOff_82426E98 = true;
#else
inline constexpr bool kOff_82426E98 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82427038)
inline constexpr bool kOff_82427038 = true;
#else
inline constexpr bool kOff_82427038 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82427228)
inline constexpr bool kOff_82427228 = true;
#else
inline constexpr bool kOff_82427228 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82427518)
inline constexpr bool kOff_82427518 = true;
#else
inline constexpr bool kOff_82427518 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82427660)
inline constexpr bool kOff_82427660 = true;
#else
inline constexpr bool kOff_82427660 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_824277D0)
inline constexpr bool kOff_824277D0 = true;
#else
inline constexpr bool kOff_824277D0 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82427988)
inline constexpr bool kOff_82427988 = true;
#else
inline constexpr bool kOff_82427988 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82427B98)
inline constexpr bool kOff_82427B98 = true;
#else
inline constexpr bool kOff_82427B98 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_824280F0)
inline constexpr bool kOff_824280F0 = true;
#else
inline constexpr bool kOff_824280F0 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_824282C8)
inline constexpr bool kOff_824282C8 = true;
#else
inline constexpr bool kOff_824282C8 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82428538)
inline constexpr bool kOff_82428538 = true;
#else
inline constexpr bool kOff_82428538 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_824288D8)
inline constexpr bool kOff_824288D8 = true;
#else
inline constexpr bool kOff_824288D8 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82428DC0)
inline constexpr bool kOff_82428DC0 = true;
#else
inline constexpr bool kOff_82428DC0 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82429318)
inline constexpr bool kOff_82429318 = true;
#else
inline constexpr bool kOff_82429318 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_824294F0)
inline constexpr bool kOff_824294F0 = true;
#else
inline constexpr bool kOff_824294F0 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82429768)
inline constexpr bool kOff_82429768 = true;
#else
inline constexpr bool kOff_82429768 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_82429B18)
inline constexpr bool kOff_82429B18 = true;
#else
inline constexpr bool kOff_82429B18 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_8242A3A8)
inline constexpr bool kOff_8242A3A8 = true;
#else
inline constexpr bool kOff_8242A3A8 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_8242A488)
inline constexpr bool kOff_8242A488 = true;
#else
inline constexpr bool kOff_8242A488 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_8242A568)
inline constexpr bool kOff_8242A568 = true;
#else
inline constexpr bool kOff_8242A568 = false;
#endif
#if defined(PGR3_SDK_AUDIO_OFF) || defined(PGR3_SDK_AUDIO_OFF_8242A648)
inline constexpr bool kOff_8242A648 = true;
#else
inline constexpr bool kOff_8242A648 = false;
#endif
}  // namespace pgr3_sdk_audio

#define PGR3_SDK_AUDIO_NATIVE_UNITY(ADDR, FMT, C)                                                          \
  namespace n_##ADDR {                                                                                     \
  template <class S>                                                                                       \
  [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {             \
    if constexpr (::banjo::hand::pgr3_sdk_audio::kOff_##ADDR) return false;                                 \
    else return ::banjo::hand::pgr3_sdk_audio::Unity<::banjo::hand::pgr3_sdk_audio::FMT, C>(ctx, base, s); \
  }                                                                                                        \
  }
PGR3_SDK_AUDIO_NATIVE_UNITY(82425BA0, FmtFloat, 0)
PGR3_SDK_AUDIO_NATIVE_UNITY(82425D30, FmtFloat, 1)
PGR3_SDK_AUDIO_NATIVE_UNITY(82425E40, FmtFloat, 2)
PGR3_SDK_AUDIO_NATIVE_UNITY(82425F60, FmtFloat, 4)
PGR3_SDK_AUDIO_NATIVE_UNITY(82426098, FmtFloat, 6)
PGR3_SDK_AUDIO_NATIVE_UNITY(824261E8, FmtS16, 0)
PGR3_SDK_AUDIO_NATIVE_UNITY(82426400, FmtS16, 1)
PGR3_SDK_AUDIO_NATIVE_UNITY(82426530, FmtS16, 2)
PGR3_SDK_AUDIO_NATIVE_UNITY(82426688, FmtS16, 4)
PGR3_SDK_AUDIO_NATIVE_UNITY(82426828, FmtS16, 6)
PGR3_SDK_AUDIO_NATIVE_UNITY(82426A18, FmtU8, 0)
PGR3_SDK_AUDIO_NATIVE_UNITY(82426C10, FmtU8, 1)
PGR3_SDK_AUDIO_NATIVE_UNITY(82426D40, FmtU8, 2)
PGR3_SDK_AUDIO_NATIVE_UNITY(82426E98, FmtU8, 4)
PGR3_SDK_AUDIO_NATIVE_UNITY(82427038, FmtU8, 6)

#define PGR3_SDK_AUDIO_NATIVE_DOUBLE(ADDR, FMT, C)                                                         \
  namespace n_##ADDR {                                                                                     \
  template <class S>                                                                                       \
  [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {             \
    if constexpr (::banjo::hand::pgr3_sdk_audio::kOff_##ADDR) return false;                                 \
    else return ::banjo::hand::pgr3_sdk_audio::Double<::banjo::hand::pgr3_sdk_audio::FMT, C>(ctx, base, s); \
  }                                                                                                        \
  }
PGR3_SDK_AUDIO_NATIVE_DOUBLE(82427228, FmtFloat, 0)
PGR3_SDK_AUDIO_NATIVE_DOUBLE(82427518, FmtFloat, 1)
PGR3_SDK_AUDIO_NATIVE_DOUBLE(82427660, FmtFloat, 2)
PGR3_SDK_AUDIO_NATIVE_DOUBLE(824277D0, FmtFloat, 4)
PGR3_SDK_AUDIO_NATIVE_DOUBLE(82427988, FmtFloat, 6)
PGR3_SDK_AUDIO_NATIVE_DOUBLE(82427B98, FmtS16, 0)
PGR3_SDK_AUDIO_NATIVE_DOUBLE(824280F0, FmtS16, 1)
PGR3_SDK_AUDIO_NATIVE_DOUBLE(824282C8, FmtS16, 2)
PGR3_SDK_AUDIO_NATIVE_DOUBLE(82428538, FmtS16, 4)
PGR3_SDK_AUDIO_NATIVE_DOUBLE(824288D8, FmtS16, 6)
PGR3_SDK_AUDIO_NATIVE_DOUBLE(82428DC0, FmtU8, 0)
PGR3_SDK_AUDIO_NATIVE_DOUBLE(82429318, FmtU8, 1)
PGR3_SDK_AUDIO_NATIVE_DOUBLE(824294F0, FmtU8, 2)
PGR3_SDK_AUDIO_NATIVE_DOUBLE(82429768, FmtU8, 4)
PGR3_SDK_AUDIO_NATIVE_DOUBLE(82429B18, FmtU8, 6)

#define PGR3_SDK_AUDIO_NATIVE_SRC_S16(ADDR, C)                                                             \
  namespace n_##ADDR {                                                                                     \
  template <class S>                                                                                       \
  [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {             \
    if constexpr (::banjo::hand::pgr3_sdk_audio::kOff_##ADDR) return false;                                 \
    else return ::banjo::hand::pgr3_sdk_audio::SrcS16Aligned(ctx, base, s, C); \
  }                                                                                                        \
  }
#if defined(PGR3_SDK_AUDIO_EXACT_MONO_STEREO)
PGR3_SDK_AUDIO_NATIVE_SRC_S16(8242A3A8, 1)
PGR3_SDK_AUDIO_NATIVE_SRC_S16(8242A488, 2)
#endif
PGR3_SDK_AUDIO_NATIVE_SRC_S16(8242A568, 4)
PGR3_SDK_AUDIO_NATIVE_SRC_S16(8242A648, 6)

}  // namespace banjo::hand
