// Project Gotham Racing 4 (XDK 2.0.6132, title 4D5307F9): hand-written natives of the SDK's XAudio library code that runs
// as guest code (the sample sources: unity-rate and 2x-rate kernels and the sample-rate converters). Every native here is
// EXACT: the same output samples, the same state words, the same store-card marks and the same flush-mode state as the
// recompiled original, for every input it accepts; where an input is outside what it reproduces exactly it returns false
// before writing anything.
//
// Form: banjo_hand_natives.h's (template <class S> bool Native(PPCContext&, uint8_t*, S&); false = declined, nothing
// written; s.Note before the stores). Include it after the generated pch (it has its own includes). A kill switch macro per
// native: PGR4_SDK_AUDIO_OFF_<ADDRESS> (or PGR4_SDK_AUDIO_OFF for all); all default to on.
//
// What is NOT written, by design: the original's own frame below the caller's r1 (the doubleword at r1-16 / r1-48 its
// fcfid goes through, the millicode register saves of the any-channel kernels): dead after the return. Volatile registers the
// original uses as scratch are not reproduced (the hand_lines.txt exact= list names those that are). The one native of this
// library that was in the tree before (82929768, a 4-channel float unity kernel) writes that doubleword; the natives here
// leave it, as the PGR3 audio natives did.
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

namespace pgr4_sdk_audio {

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
#define PGR4_SDK_AUDIO_FENCE(x) ((void)0)
#define PGR4_SDK_AUDIO_FENCE_INT(x) ((void)0)
#elif defined(__aarch64__)
#define PGR4_SDK_AUDIO_FENCE(x) __asm__ volatile("" : "+w"(x))
#define PGR4_SDK_AUDIO_FENCE_INT(x) __asm__ volatile("" : "+r"(x))
#else
#define PGR4_SDK_AUDIO_FENCE(x) __asm__ volatile("" : "+x"(x))
#define PGR4_SDK_AUDIO_FENCE_INT(x) __asm__ volatile("" : "+r"(x))
#endif
[[gnu::always_inline]] inline u32 FenceW(u32 w) { PGR4_SDK_AUDIO_FENCE_INT(w); return w; }
[[gnu::always_inline]] inline const u8* FenceP(const u8* p) { PGR4_SDK_AUDIO_FENCE_INT(p); return p; }
[[gnu::always_inline]] inline double FenceD(double x) { PGR4_SDK_AUDIO_FENCE(x); return x; }
[[gnu::always_inline]] inline float FenceF(float x) { PGR4_SDK_AUDIO_FENCE(x); return x; }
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
//   The constants are read from the image as the original reads them: k = the float at 0x82223400 (s16: 2^-15), and for u8
//   b = the float at 0x8218CEA0 (128) and k = the float at 0x821B50D0 (1/128).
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
  static K Consts(u8* base) { return {GetFdF(base, 0x82223400u), GetFdF(base, 0x821BECE4u)}; }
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
// 16-bit signed little-endian samples (the "int16 little-endian" format of the tables: the original swaps the loaded
// halfword's bytes): the value is the int16 in the file's byte order, and the history leaves as the clamped int16 in the
// same order (32767 and, unlike the big-endian format, -32768 at the bottom).
struct FmtS16LE {
  static constexpr u32 kShift = 1;
  struct K { double k, k16; };
  static K Consts(u8* base) { return {GetFdF(base, 0x82223400u), GetFdF(base, 0x821BECE4u)}; }
  [[gnu::always_inline]] static double Raw(const u8* p, const K& c) {
    int16_t h; std::memcpy(&h, p, 2);
    return REX_FMULS(double(float(int32_t(h))), c.k);
  }
  [[gnu::always_inline]] static double In(const u8* p, const K& c) { return Raw(p, c); }
  [[gnu::always_inline]] static float History(const u8* p, const K& c) { return float(Raw(p, c)); }
  [[gnu::always_inline]] static void Finish(u8* p, float h, const K& c) {
    St32(p, std::bit_cast<u32>(h));
    const int32_t v = int32_t(uint32_t(rex::ppc::fctiwz(REX_FMULS(double(h), c.k16))));
    const int16_t w = v >= 32767 ? int16_t(32767) : (v > -32768 ? int16_t(v) : int16_t(-32768));
    std::memcpy(p, &w, 2);
  }
  [[gnu::always_inline]] static u32 Out(const u8* p, const K& c, double g) { return std::bit_cast<u32>(float(REX_FMULS(Raw(p, c), g))); }
};
struct FmtU8 {
  static constexpr u32 kShift = 0;
  struct K { double b, k, k8; };
  static K Consts(u8* base) { return {GetFdF(base, 0x8218CEA0u), GetFdF(base, 0x821B50D0u), GetFdF(base, 0x82247C68u)}; }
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
  // Fences (see PGR4_SDK_AUDIO_FENCE): every float operand is taken after the switch; the constants, the gain and the target as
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
//   d = (target - g) / float(half) (fsubs, fdivs), dd = fmuls(d, c0) with c0 the float at 0x821B5D88 (2.0); for each of n frames:
//   gm = fadds(d, g); for each channel c: x = the converted input sample, p = the history float (lfs), history = x,
//     out[2 i] = fmuls(fmuls(fadds(x, p), g), c2) (c2 the float at 0x82258A18, 0.5), out[2 i + 1] = fmuls(gm, x),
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
  // Fences (see PGR4_SDK_AUDIO_FENCE): the operands of every float operation are taken after the switch (constants, gain, target
  // as fenced words; the sample pointer and the history pointer fenced).
  ip = FenceP(ip);
  const u8* hist_r = FenceP(hist);
  const typename F::K k = F::Consts(base);
  const double c0 = GetFdF(base, 0x821B5D88u), c2 = GetFdF(base, 0x82258A18u);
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
// position, the output a multiple of one block of samples and 16-byte aligned). The dispatchers (table 4 at 82247B3C:
// no direct caller, indexed by format and channels) pick the aligned vector kernel or the general one (table 1):
//   float:           8292DE78 (1 channel, kernel 82921110), 8292DF50 (2, 82921320), 8292E028 (4, 82921560), 8292E100 (6, 82921808)
//   int16 big-endian: 8292E1D8 (1, 82920180), 8292E2B0 (2, 82920400), 8292E388 (4, 829206D8), 8292E460 (6, 82920A88)
//   uint8:           8292E538 (1, 82921B30), 8292E618 (2, 82921E60), 8292E6F8 (4, 82922260), 8292E7D8 (6, 829227F8)
//   int16 little-endian: 8292E8B8 (1, 82922FA8), 8292E990 (2, 82923240), 8292EA68 (4, 82923538), 8292EB40 (6, 82923900)
// The natives are the DISPATCHERS with their aligned kernels inlined; the general kernels (table 1: any alignment and count,
// with the history sample) stay with the copy: the native declines when the dispatcher would take them.
//   Dispatcher: n = samples - outpos, out = output + 4 outpos, in = data + bytes * channels * position, avail = frames -
//   position; takes the aligned kernel when ((n mod B) | out) mod 16 = 0 (B = 4 float, 8 int16, 16 uint8: the block of
//   output samples), float(avail - 1) > fmadds(step, float(n), fraction) (not when unordered) and not fraction < 0 (a NaN
//   fraction goes on to the kernel); else the general kernel.
//   Kernel: gain = target (stored first); d = (target - g) / float(n) (fsubs, fdivs); fixed-point fraction and step (fctidz
//   of x * 2^32); every block of B samples: sample m reads the frames i = P_m >> 32 and i + 1 (P_m = fraction + m step),
//   f = float((P_m mod 2^32) >> 1) / 2^31, the lane gain g_m = vmaddfp(d, m mod B, g) (kept as vectors of four, stepped by
//   fmuls(d, B) a block with vaddfp). With a, b the two samples as floats (float; int16 / 32768; (uint8 - 128) / 128):
//   float and uint8:  out = vmulfp(vmaddfp(b - a, f, a), g);   int16 (both orders):  out = vmaddfp(b - a, f g, a g)
//   (vmaddfp as REX_VMADDFP builds it: fused or not). Each channel to its own 1024-byte row.
//   Then position = min((in end - data) / (bytes * channels), frames), outpos = min((out end - output) / 4, samples), and the
//   fraction word = float(float(low 32 bits of the final P) * 2^-32 (828E1270 converts the integer: r3 and f1 leave as it
//   leaves them).
// Declined: the general-kernel cases, an input address not a multiple of the sample size (the original's lvlx loads cut a
// sample that crosses a 16-byte line), n above 256 or not above 0, a step outside [0, 64) or a fraction outside [0, 2^20)
// (NaN included), ranges that are not one stretch of memory, the output over the input or over the state block, and any NaN
// in the results (which of two NaNs an operation returns follows the host's operand order).
// The 828E1270 helper's results for r3 (an unsigned 64-bit integer as a double's bits) and f1.
[[gnu::always_inline]] inline void Ultod(PPCContext& ctx, u64 v) {
  if (v == 0) {
    ctx.r3.u64 = 0;
    ctx.f1.f64 = 0.0;
    return;
  }
  const u32 clz = u32(__builtin_clzll(v));
  u64 m = v << clz;
  m = ((m >> 11) & 0xFFFFFFFFFFFFFull) | ((u64(1086u - clz) << 52) & 0x7FF0000000000000ull);
  ctx.r3.u64 = m;
  ctx.f1.u64 = m;
}

struct SrcFloat {
  static constexpr u32 kBytes = 4, kBlock = 4, kBlockConst = 0x82000FC4u, kMask = 3;
  static constexpr bool kFusedForm = false;  // out = vmulfp(vmaddfp(b - a, f, a), g)
  [[gnu::always_inline]] static float Sample(const u8* p) { return LdF(p); }
};
struct SrcS16 {
  static constexpr u32 kBytes = 2, kBlock = 8, kBlockConst = 0x82000FA0u, kMask = 7;
  static constexpr bool kFusedForm = true;  // out = vmaddfp(b - a, f g, a g)
  [[gnu::always_inline]] static float Sample(const u8* p) {
    uint16_t h; std::memcpy(&h, p, 2);
    return float(int32_t(int16_t(__builtin_bswap16(h)))) * 3.0517578125e-05f;
  }
};
struct SrcS16Le {
  static constexpr u32 kBytes = 2, kBlock = 8, kBlockConst = 0x82000FA0u, kMask = 7;
  static constexpr bool kFusedForm = true;
  [[gnu::always_inline]] static float Sample(const u8* p) {
    int16_t h; std::memcpy(&h, p, 2);
    return float(int32_t(h)) * 3.0517578125e-05f;
  }
};
struct SrcU8 {
  static constexpr u32 kBytes = 1, kBlock = 16, kBlockConst = 0x82000F78u, kMask = 15;
  static constexpr bool kFusedForm = false;
  [[gnu::always_inline]] static float Sample(const u8* p) { return float(int32_t(*p) - 128) * 0.0078125f; }
};

[[gnu::always_inline]] inline simde__m128 LdV(u8* base, u32 a) {
  return simde_mm_setr_ps(LdF(::banjo::hot::Raw(base, a)), LdF(::banjo::hot::Raw(base, a + 4)), LdF(::banjo::hot::Raw(base, a + 8)),
                          LdF(::banjo::hot::Raw(base, a + 12)));
}

template <class F, u32 C, class S>
[[gnu::always_inline]] inline bool SrcAligned(PPCContext& ctx, u8* base, S& s) {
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
  const u32 inptr = u32(ch * pos * F::kBytes) + inbuf;  // mullw, then the shift: low 32 bits
  const u32 availu = frames - pos;
  if (((nu & F::kMask) | outptr) & 15u) [[unlikely]] return false;  // the general kernel
  ctx.fpscr.disableFlushMode();
  // Fences (see PGR4_SDK_AUDIO_FENCE): fraction, step and the constants as fenced words, the integer to float conversions fenced.
  const double fracd = GetFdF(base, st + 48), stepd = GetFdF(base, st + 44);
  const double fn = IntToSingle(int64_t(int32_t(nu)));
  const double favail = IntToSingle(int64_t(int32_t(availu - 1u)));
  const double lim = REX_FMADDS_KNOWN(stepd, fn, fracd);
  if (!(favail > lim)) [[unlikely]] return DeclineFlush(ctx, csr0);  // not greater, or unordered: the general kernel
  const double zero = GetFdF(base, 0x82258A0Cu);
  if (fracd < zero) [[unlikely]] return DeclineFlush(ctx, csr0);
  // The kernel.
  const int32_t n = int32_t(nu);
  if (n <= 0 || n > int32_t(kMaxFrames) || ch == 0 || C > kMaxChans || (nu % F::kBlock) || (inptr & (F::kBytes - 1u))) [[unlikely]] return DeclineFlush(ctx, csr0);
  const double k32 = GetD(base, 0x82247D40u);
  const int64_t fixf = rex::ppc::fctidz(fracd * k32), fixs = rex::ppc::fctidz(stepd * k32);
  if (fracd != fracd || stepd != stepd || fixf < 0 || fixf >= (int64_t(1) << 52) || fixs < 0 || fixs >= (int64_t(1) << 38)) [[unlikely]]
    return DeclineFlush(ctx, csr0);
  const u64 pend = u64(fixf) + u64(n) * u64(fixs);
  const u64 pmax = u64(fixf) + u64(n - 1) * u64(fixs);
  const u32 stride = F::kBytes * C;
  const u64 in_bytes = ((pmax >> 32) + 2u) * stride;
  const u64 out_bytes = u64(C - 1) * 1024 + u64(n) * 4;
  if (!Straight(inptr, in_bytes) || !Straight(outptr, out_bytes)) [[unlikely]] return DeclineFlush(ctx, csr0);
  if (Overlap(outptr, out_bytes, inptr, in_bytes) || Overlap(outptr, out_bytes, st, kStateBytes)) [[unlikely]] return DeclineFlush(ctx, csr0);
  const u8* ip = ::banjo::hot::Raw(base, inptr);
  const u32 tw = GetW(base, st + 40);
  const double g0 = GetFdF(base, st + 36);
  const double d = REX_FDIVS(REX_FSUBS(double(std::bit_cast<float>(FenceW(tw))), g0), fn);
  const double dB = REX_FMULS(d, GetFdF(base, F::kBlockConst));
  // The three scalars the vector part splats are single floats made in the flush-off mode (the original's stfs): fenced before
  // the switch to flush-on (a denormal float converted under the on mode would be flushed), the splats fenced after it.
  const float fd = FenceF(float(d)), fdB = FenceF(float(dB)), fg0 = FenceF(float(g0));
  ctx.fpscr.enableFlushModeUnconditional();
  simde__m128 vd = simde_mm_set1_ps(fd), vdB = simde_mm_set1_ps(fdB), vg0 = simde_mm_set1_ps(fg0);
  PGR4_SDK_AUDIO_FENCE(vd);
  PGR4_SDK_AUDIO_FENCE(vdB);
  PGR4_SDK_AUDIO_FENCE(vg0);
  ip = FenceP(ip);  // the samples are loaded and converted after the switch
  constexpr u32 kQ = F::kBlock / 4;  // vectors of four lanes in a block
  // The lane constants {0,1,2,3}, {4,5,6,7}, {8..11}, {12..15} are read from the image (82247D50, 82247D80, 82247D60, 82247D70).
  static constexpr u32 kLaneAddr[4] = {0x82247D50u, 0x82247D80u, 0x82247D60u, 0x82247D70u};
  simde__m128 gq[kQ];
  for (u32 j = 0; j < kQ; ++j) gq[j] = REX_VMADDFP(vd, LdV(base, kLaneAddr[j]), vg0);
  float w[kMaxChans * kMaxFrames];
  u32 nan = 0;
  for (u32 b0 = 0; b0 < u32(n); b0 += F::kBlock) {
    alignas(16) float a[C][F::kBlock], bb[C][F::kBlock];
    alignas(16) u32 fr[F::kBlock];
    for (u32 k = 0; k < F::kBlock; ++k) {
      const u64 p = u64(fixf) + u64(b0 + k) * u64(fixs);
      fr[k] = u32(p) >> 1;
      const u8* q = ip + stride * u32(p >> 32);
      for (u32 c = 0; c < C; ++c) {
        a[c][k] = F::Sample(q + F::kBytes * c);
        bb[c][k] = F::Sample(q + stride + F::kBytes * c);
      }
    }
    for (u32 c = 0; c < C; ++c) {
      for (u32 j = 0; j < kQ; ++j) {
        const simde__m128 av = simde_mm_load_ps(&a[c][4 * j]), bv = simde_mm_load_ps(&bb[c][4 * j]);
        const simde__m128 qv = REX_VCFUX_N(simde_mm_loadu_si128((const simde__m128i*)&fr[4 * j]), 31);
        simde__m128 o;
        if constexpr (F::kFusedForm) o = REX_VMADDFP(simde_mm_sub_ps(bv, av), simde_mm_mul_ps(qv, gq[j]), simde_mm_mul_ps(av, gq[j]));
        else o = simde_mm_mul_ps(REX_VMADDFP(simde_mm_sub_ps(bv, av), qv, av), gq[j]);
        simde_mm_storeu_ps(&w[c * kMaxFrames + b0 + 4 * j], o);
      }
    }
    for (u32 j = 0; j < kQ; ++j) gq[j] = simde_mm_add_ps(gq[j], vdB);
  }
  for (u32 c = 0; c < C; ++c)
    for (u32 i = 0; i < u32(n); ++i) nan |= u32((std::bit_cast<u32>(w[c * kMaxFrames + i]) << 1) > 0xFF000000u);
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
  const u32 q = (in_end - inbuf) / (ch * F::kBytes);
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
  const double f0 = double(float(f1v * GetD(base, 0x8221DC00u)));  // 2^-32, a double constant
  St32(::banjo::hot::Raw(base, st + 48), std::bit_cast<u32>(float(f0)));
  ::banjo::hot::Card(base, st + 48, 4);
  return true;
}


}  // namespace pgr4_sdk_audio

// Kill switches: PGR4_SDK_AUDIO_OFF (all) or PGR4_SDK_AUDIO_OFF_<ADDRESS> (one) make the native decline always.
#define PGR4_SDK_AUDIO_NATIVE_UNITY(ADDR, FMT, C)                                                          \
  namespace n_##ADDR {                                                                                     \
  template <class S>                                                                                       \
  [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {             \
    if constexpr (PGR4_K_##ADDR) return ::banjo::hand::pgr4_sdk_audio::Unity<::banjo::hand::pgr4_sdk_audio::FMT, C>(ctx, base, s); \
    else return false;                                                                                     \
  }                                                                                                        \
  }
#define PGR4_SDK_AUDIO_NATIVE_DOUBLE(ADDR, FMT, C)                                                         \
  namespace n_##ADDR {                                                                                     \
  template <class S>                                                                                       \
  [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {             \
    if constexpr (PGR4_K_##ADDR) return ::banjo::hand::pgr4_sdk_audio::Double<::banjo::hand::pgr4_sdk_audio::FMT, C>(ctx, base, s); \
    else return false;                                                                                     \
  }                                                                                                        \
  }
#define PGR4_SDK_AUDIO_NATIVE_SRC(ADDR, FMT, C)                                                            \
  namespace n_##ADDR {                                                                                     \
  template <class S>                                                                                       \
  [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {             \
    if constexpr (PGR4_K_##ADDR) return ::banjo::hand::pgr4_sdk_audio::SrcAligned<::banjo::hand::pgr4_sdk_audio::FMT, C>(ctx, base, s); \
    else return false;                                                                                     \
  }                                                                                                        \
  }

#if defined(PGR4_SDK_AUDIO_OFF)
#define PGR4_SDK_AUDIO_ALL_ON false
#else
#define PGR4_SDK_AUDIO_ALL_ON true
#endif

#if defined(PGR4_SDK_AUDIO_OFF_82929420)
#define PGR4_K_82929420 false
#else
#define PGR4_K_82929420 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_82929538)
#define PGR4_K_82929538 false
#else
#define PGR4_K_82929538 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_82929648)
#define PGR4_K_82929648 false
#else
#define PGR4_K_82929648 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_829298A0)
#define PGR4_K_829298A0 false
#else
#define PGR4_K_829298A0 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_829299F0)
#define PGR4_K_829299F0 false
#else
#define PGR4_K_829299F0 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_82929B30)
#define PGR4_K_82929B30 false
#else
#define PGR4_K_82929B30 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_82929C60)
#define PGR4_K_82929C60 false
#else
#define PGR4_K_82929C60 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_82929DB8)
#define PGR4_K_82929DB8 false
#else
#define PGR4_K_82929DB8 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_82929F58)
#define PGR4_K_82929F58 false
#else
#define PGR4_K_82929F58 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292A148)
#define PGR4_K_8292A148 false
#else
#define PGR4_K_8292A148 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292A270)
#define PGR4_K_8292A270 false
#else
#define PGR4_K_8292A270 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292A3A0)
#define PGR4_K_8292A3A0 false
#else
#define PGR4_K_8292A3A0 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292A4F8)
#define PGR4_K_8292A4F8 false
#else
#define PGR4_K_8292A4F8 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292A698)
#define PGR4_K_8292A698 false
#else
#define PGR4_K_8292A698 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292A888)
#define PGR4_K_8292A888 false
#else
#define PGR4_K_8292A888 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292A9D8)
#define PGR4_K_8292A9D8 false
#else
#define PGR4_K_8292A9D8 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292AB10)
#define PGR4_K_8292AB10 false
#else
#define PGR4_K_8292AB10 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292AC70)
#define PGR4_K_8292AC70 false
#else
#define PGR4_K_8292AC70 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292AE28)
#define PGR4_K_8292AE28 false
#else
#define PGR4_K_8292AE28 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292B040)
#define PGR4_K_8292B040 false
#else
#define PGR4_K_8292B040 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292B1E8)
#define PGR4_K_8292B1E8 false
#else
#define PGR4_K_8292B1E8 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292B330)
#define PGR4_K_8292B330 false
#else
#define PGR4_K_8292B330 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292B4C8)
#define PGR4_K_8292B4C8 false
#else
#define PGR4_K_8292B4C8 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292B6A8)
#define PGR4_K_8292B6A8 false
#else
#define PGR4_K_8292B6A8 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292B8D8)
#define PGR4_K_8292B8D8 false
#else
#define PGR4_K_8292B8D8 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292BB00)
#define PGR4_K_8292BB00 false
#else
#define PGR4_K_8292BB00 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292BCD0)
#define PGR4_K_8292BCD0 false
#else
#define PGR4_K_8292BCD0 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292BF18)
#define PGR4_K_8292BF18 false
#else
#define PGR4_K_8292BF18 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292C1D0)
#define PGR4_K_8292C1D0 false
#else
#define PGR4_K_8292C1D0 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292C508)
#define PGR4_K_8292C508 false
#else
#define PGR4_K_8292C508 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292C730)
#define PGR4_K_8292C730 false
#else
#define PGR4_K_8292C730 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292C900)
#define PGR4_K_8292C900 false
#else
#define PGR4_K_8292C900 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292CB50)
#define PGR4_K_8292CB50 false
#else
#define PGR4_K_8292CB50 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292CE10)
#define PGR4_K_8292CE10 false
#else
#define PGR4_K_8292CE10 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292D150)
#define PGR4_K_8292D150 false
#else
#define PGR4_K_8292D150 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292D398)
#define PGR4_K_8292D398 false
#else
#define PGR4_K_8292D398 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292D590)
#define PGR4_K_8292D590 false
#else
#define PGR4_K_8292D590 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292D7F8)
#define PGR4_K_8292D7F8 false
#else
#define PGR4_K_8292D7F8 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292DAF0)
#define PGR4_K_8292DAF0 false
#else
#define PGR4_K_8292DAF0 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292DE78)
#define PGR4_K_8292DE78 false
#else
#define PGR4_K_8292DE78 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292DF50)
#define PGR4_K_8292DF50 false
#else
#define PGR4_K_8292DF50 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292E028)
#define PGR4_K_8292E028 false
#else
#define PGR4_K_8292E028 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292E100)
#define PGR4_K_8292E100 false
#else
#define PGR4_K_8292E100 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292E1D8)
#define PGR4_K_8292E1D8 false
#else
#define PGR4_K_8292E1D8 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292E2B0)
#define PGR4_K_8292E2B0 false
#else
#define PGR4_K_8292E2B0 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292E388)
#define PGR4_K_8292E388 false
#else
#define PGR4_K_8292E388 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292E460)
#define PGR4_K_8292E460 false
#else
#define PGR4_K_8292E460 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292E538)
#define PGR4_K_8292E538 false
#else
#define PGR4_K_8292E538 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292E618)
#define PGR4_K_8292E618 false
#else
#define PGR4_K_8292E618 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292E6F8)
#define PGR4_K_8292E6F8 false
#else
#define PGR4_K_8292E6F8 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292E7D8)
#define PGR4_K_8292E7D8 false
#else
#define PGR4_K_8292E7D8 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292E8B8)
#define PGR4_K_8292E8B8 false
#else
#define PGR4_K_8292E8B8 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292E990)
#define PGR4_K_8292E990 false
#else
#define PGR4_K_8292E990 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292EA68)
#define PGR4_K_8292EA68 false
#else
#define PGR4_K_8292EA68 PGR4_SDK_AUDIO_ALL_ON
#endif
#if defined(PGR4_SDK_AUDIO_OFF_8292EB40)
#define PGR4_K_8292EB40 false
#else
#define PGR4_K_8292EB40 PGR4_SDK_AUDIO_ALL_ON
#endif
PGR4_SDK_AUDIO_NATIVE_UNITY(82929420, FmtFloat, 0)
PGR4_SDK_AUDIO_NATIVE_UNITY(82929538, FmtFloat, 1)
PGR4_SDK_AUDIO_NATIVE_UNITY(82929648, FmtFloat, 2)
PGR4_SDK_AUDIO_NATIVE_UNITY(829298A0, FmtFloat, 6)
PGR4_SDK_AUDIO_NATIVE_UNITY(829299F0, FmtS16, 0)
PGR4_SDK_AUDIO_NATIVE_UNITY(82929B30, FmtS16, 1)
PGR4_SDK_AUDIO_NATIVE_UNITY(82929C60, FmtS16, 2)
PGR4_SDK_AUDIO_NATIVE_UNITY(82929DB8, FmtS16, 4)
PGR4_SDK_AUDIO_NATIVE_UNITY(82929F58, FmtS16, 6)
PGR4_SDK_AUDIO_NATIVE_UNITY(8292A148, FmtU8, 0)
PGR4_SDK_AUDIO_NATIVE_UNITY(8292A270, FmtU8, 1)
PGR4_SDK_AUDIO_NATIVE_UNITY(8292A3A0, FmtU8, 2)
PGR4_SDK_AUDIO_NATIVE_UNITY(8292A4F8, FmtU8, 4)
PGR4_SDK_AUDIO_NATIVE_UNITY(8292A698, FmtU8, 6)
PGR4_SDK_AUDIO_NATIVE_UNITY(8292A888, FmtS16LE, 0)
PGR4_SDK_AUDIO_NATIVE_UNITY(8292A9D8, FmtS16LE, 1)
PGR4_SDK_AUDIO_NATIVE_UNITY(8292AB10, FmtS16LE, 2)
PGR4_SDK_AUDIO_NATIVE_UNITY(8292AC70, FmtS16LE, 4)
PGR4_SDK_AUDIO_NATIVE_UNITY(8292AE28, FmtS16LE, 6)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292B040, FmtFloat, 0)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292B1E8, FmtFloat, 1)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292B330, FmtFloat, 2)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292B4C8, FmtFloat, 4)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292B6A8, FmtFloat, 6)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292B8D8, FmtS16, 0)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292BB00, FmtS16, 1)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292BCD0, FmtS16, 2)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292BF18, FmtS16, 4)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292C1D0, FmtS16, 6)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292C508, FmtU8, 0)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292C730, FmtU8, 1)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292C900, FmtU8, 2)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292CB50, FmtU8, 4)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292CE10, FmtU8, 6)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292D150, FmtS16LE, 0)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292D398, FmtS16LE, 1)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292D590, FmtS16LE, 2)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292D7F8, FmtS16LE, 4)
PGR4_SDK_AUDIO_NATIVE_DOUBLE(8292DAF0, FmtS16LE, 6)
PGR4_SDK_AUDIO_NATIVE_SRC(8292DE78, SrcFloat, 1)
PGR4_SDK_AUDIO_NATIVE_SRC(8292DF50, SrcFloat, 2)
PGR4_SDK_AUDIO_NATIVE_SRC(8292E028, SrcFloat, 4)
PGR4_SDK_AUDIO_NATIVE_SRC(8292E100, SrcFloat, 6)
PGR4_SDK_AUDIO_NATIVE_SRC(8292E1D8, SrcS16, 1)
PGR4_SDK_AUDIO_NATIVE_SRC(8292E2B0, SrcS16, 2)
PGR4_SDK_AUDIO_NATIVE_SRC(8292E388, SrcS16, 4)
PGR4_SDK_AUDIO_NATIVE_SRC(8292E460, SrcS16, 6)
PGR4_SDK_AUDIO_NATIVE_SRC(8292E538, SrcU8, 1)
PGR4_SDK_AUDIO_NATIVE_SRC(8292E618, SrcU8, 2)
PGR4_SDK_AUDIO_NATIVE_SRC(8292E6F8, SrcU8, 4)
PGR4_SDK_AUDIO_NATIVE_SRC(8292E7D8, SrcU8, 6)
PGR4_SDK_AUDIO_NATIVE_SRC(8292E8B8, SrcS16Le, 1)
PGR4_SDK_AUDIO_NATIVE_SRC(8292E990, SrcS16Le, 2)
PGR4_SDK_AUDIO_NATIVE_SRC(8292EA68, SrcS16Le, 4)
PGR4_SDK_AUDIO_NATIVE_SRC(8292EB40, SrcS16Le, 6)

}  // namespace banjo::hand
