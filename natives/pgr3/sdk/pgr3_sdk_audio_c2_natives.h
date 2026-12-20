// Project Gotham Racing 3 (XDK 2.0.2099, title 4D5307D1): hand-written natives of the XAudio library's GENERAL sample-rate
// converter kernels (slice C2): the kernels the converter dispatchers (8242A028 ... 8242A9C8) and the tables at 0x820F2008..
// run when the aligned fast path does not apply. Fifteen kernels, three sample formats by five channel layouts:
//   float  82421890 (1 channel)  82421B98 (2)  82421F10 (4)  824223A0 (6)  82421498 (the channel count of the state block)
//   int16  82422E28 (1)          82423168 (2)  82423558 (4)  82423AC8 (6)  82422990 (the channel count of the state block)
//   uint8  82424668 (1)          824249B8 (2)  82424DF8 (4)  824253E0 (6)  824241E0 (the channel count of the state block)
// Every native here is EXACT: the same output words, the same state words (position, output position, gain, fraction, the
// history words), the same store-card marks and the same flush-mode state as the recompiled original, for every input it
// accepts; where an input is outside what it reproduces exactly it returns false before writing anything (the flush mode
// restored).
//
// Form: banjo_hand_natives.h's (template <class S> bool Native(PPCContext&, uint8_t*, S&); false = declined, nothing
// written; s.Note before the stores). Include it after the generated pch (it has its own includes). Kill switches:
// PGR3_SDK_AUDIO_C2_OFF (all) or PGR3_SDK_AUDIO_C2_OFF_<ADDRESS> make the native decline always; both default to on.
//
// NOT written: the original's own frame below the caller's r1 (register saves, red-zone words, the scratch of the lvlx / stvx
// emulation): dead after the return. Volatile registers the original uses as scratch are not reproduced (exact=r1).
#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <rex/ppc/diet_ops.h>

#include <rex/ppc/context.h>
#include <simde/x86/sse2.h>
#include <simde/x86/sse4.1.h>
#include "cpu/banjo_hot_common.h"

#ifndef PGR3_C2_HIT
#define PGR3_C2_HIT(n) ((void)0)  // the test's branch coverage hook
#endif

namespace banjo::hand {

namespace pgr3_sdk_audio_c2 {

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;

[[gnu::always_inline]] inline u32 Ld32(const u8* p) { u32 v; std::memcpy(&v, p, 4); return __builtin_bswap32(v); }
[[gnu::always_inline]] inline void St32(u8* p, u32 v) { v = __builtin_bswap32(v); std::memcpy(p, &v, 4); }
[[gnu::always_inline]] inline float LdF(const u8* p) { return std::bit_cast<float>(Ld32(p)); }
// A float as lfs then stfs leave it: a signalling NaN comes out quiet.
[[gnu::always_inline]] inline u32 QuietBits(u32 w) {
  return ((w & 0x7F800000u) == 0x7F800000u && (w & 0x007FFFFFu)) ? (w | 0x00400000u) : w;
}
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
// The store cards of `count` consecutive stores of `size` bytes from `a` (each store marks the page of its first byte).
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

// Keeps a vector value where the program computes it: the compiler may not move the operation across the flush-mode switches
// (a switch is not a barrier to arithmetic that has no data dependence on it).
[[gnu::always_inline]] inline void Pin(simde__m128& v) {
#if defined(__x86_64__) || defined(_M_X64)
  __asm__ volatile("" : "+x"(v));
#elif defined(__aarch64__)
  __asm__ volatile("" : "+w"(v));
#endif
}
[[gnu::always_inline]] inline bool Denormal(u32 w) { return (w & 0x7F800000u) == 0 && (w & 0x007FFFFFu) != 0; }

inline constexpr u32 kMaxChans = 8;
inline constexpr u32 kMaxOut = 256;  // output samples a call may make (a row is 1024 bytes: 256 floats)

// ---------------------------------------------------------------------------------------------------------------------
// What the kernels are (decoded from the instructions; one kernel per format and channel layout, the same code shape):
// a sample-rate converter with linear interpolation. The source block (r3): +0 data, +4 frames, +8 frame position, +13 channels
// (byte), +20 output, +24 its samples, +28 its position, +36 gain, +40 target gain, +44 step (float), +48 fraction (float),
// +52 + 4 c the history sample of channel c (a float). A 32.32 fixed position P = fctidz(fraction * 2^32), step S =
// fctidz(step * 2^32). room = samples - outpos (signed word), d = (target - g) * vrefp(float(room)) (vector ops, flush mode on).
// For each output sample (while room > 0), one value per channel c, with g the gain of this sample:
//   a, b = the two neighbouring input samples (while P < 0: a = the history sample, b = the first frame; later a = frame idx,
//          b = frame idx + 1, idx = P >> 32), f = float(rotr32(low32(P), 1)) / 2^31 (the vector right shift by one bit of the
//          splatted word: word 1 of the result), and the value  b (f g) + a (f (-g)) + a g  (vmsum3fp128 = _mm_dp_ps 0xEF of
//          [b, a, a, a] and [f g, f (-g), g, g]), written to row c (1024 bytes apart) of the output; then P += S, g += d.
//   The phase while P < 0 ends when P >= 0 or room = 0; the next ends at the frame before the last (idx >= frames - position - 1)
//   or at room = 0. If room is left: idx = last frame: the history words become that frame (lfs/stfs; the integer formats
//   convert as the SDK does) and idx moves on; idx beyond the frame count: P is moved back by the frames missing.
//   Then gain, fraction (float of P - (idx << 32), times 2^-32), position = min((end of input - data) / (channels * sample
//   bytes), frames) (divwu) and output position = min((end of output - output) / 4, samples) are stored.
// Samples: float: the word at the address, as lvlx makes it (bytes beyond the 16-byte block are zero); int16: the first
//   halfword of the lvlx, sign-extended, vcfsx 15; uint8: the byte + 0x80 as a signed byte, vcfsx 7; the history conversion
//   at the end: float: the word (quiet), int16: fmuls(float(x), k) with k the float at 0x820DFF7C, uint8: fmuls(fsubs(float(x),
//   b), k) with b the float at 0x82011A48 and k the float at 0x820AD4E4.
// Declined (all before anything is written): the state block not 4-aligned or the output not 4-aligned (the lvlx / stvewx forms
//   round the address down), channels = 0 (the original's divwu traps), more than 8 channels, room < 0 (the original then
//   keeps producing), more than 256 output samples (the rows would overlap), a negative step (the original then reads before
//   the data), a fixed position or step too large for the 64-bit sums to be taken as plain, ranges that are not one stretch of
//   memory, the output over the input or the state block, the input over the state block, and any NaN in the results or in
//   the final gain (which of two NaN operands a host operation returns follows its operand order, which the compiler may
//   swap in commutative operations: the original's NaN payload is not reproducible in general, so the original runs).
// Reads that a successful call makes are inside [data position, + max(frames left, 1) frames): the range that is checked.
// ---------------------------------------------------------------------------------------------------------------------

// One sample of one channel as the vector code takes it from address `hp` (guest address `ea`, for the lvlx block edge).
struct FmtFloat {
  static constexpr u32 kShift = 2;
  [[gnu::always_inline]] static float Elt(const u8* hp, u32 ea) {
    const u32 m = ea & 15u;
    if (m <= 12u) return std::bit_cast<float>(Ld32(hp));
    u32 w = 0;
    for (u32 i = 0; i < 4; ++i) w = (w << 8) | (m + i < 16u ? u32(hp[i]) : 0u);
    return std::bit_cast<float>(w);
  }
  struct K {};
  static K Consts(u8*) { return {}; }
  // The history word that the frame at `hp` makes (lfs / stfs).
  [[gnu::always_inline]] static u32 Hist(const u8* hp, const K&) { return QuietBits(Ld32(hp)); }
};
struct FmtS16 {
  static constexpr u32 kShift = 1;
  [[gnu::always_inline]] static float Elt(const u8* hp, u32 ea) {
    const u32 b1 = (ea & 15u) == 15u ? 0u : u32(hp[1]);
    const int32_t v = int16_t(uint16_t((u32(hp[0]) << 8) | b1));
    return float(v) * (1.0f / 32768.0f);
  }
  struct K { double k; };
  static K Consts(u8* base) { return {GetFd(base, 0x820DFF7Cu)}; }
  [[gnu::always_inline]] static u32 Hist(const u8* hp, const K& c) {
    uint16_t h; std::memcpy(&h, hp, 2);
    const int32_t v = int16_t(__builtin_bswap16(h));  // lhzx, extsh
    return std::bit_cast<u32>(float(REX_FMULS(double(float(v)), c.k)));
  }
};
struct FmtU8 {
  static constexpr u32 kShift = 0;
  [[gnu::always_inline]] static float Elt(const u8* hp, u32) {
    return float(int32_t(hp[0]) - 128) * (1.0f / 128.0f);
  }
  struct K { double b, k; };
  static K Consts(u8* base) { return {GetFd(base, 0x82011A48u), GetFd(base, 0x820AD4E4u)}; }
  [[gnu::always_inline]] static u32 Hist(const u8* hp, const K& c) {
    return std::bit_cast<u32>(float(REX_FMULS(REX_FSUBS(double(float(int32_t(*hp))), c.b), c.k)));  // lbzx, fcfid, frsp, fsubs, fmuls
  }
};

template <class F, u32 C, class S>
[[gnu::always_inline]] inline bool General(PPCContext& ctx, u8* base, S& s) {
  const u32 st = ctx.r3.u32;
  if ((st & 3u) != 0) [[unlikely]] return false;
  if (!Straight(st, 52u + 4u * kMaxChans)) [[unlikely]] return false;
  const u32 ch = GetB(base, st + 13);
  constexpr u32 kC = C;
  const u32 chans = kC ? kC : ch;  // the channels the kernel makes; the state's byte decides the position arithmetic
  if (ch == 0 || chans == 0 || chans > kMaxChans) [[unlikely]] return false;
  const u32 data = GetW(base, st + 0);
  const u32 frames = GetW(base, st + 4);
  const u32 pos = GetW(base, st + 8);
  const u32 outbuf = GetW(base, st + 20);
  const u32 cap = GetW(base, st + 24);
  const u32 outpos = GetW(base, st + 28);
  const int32_t room0 = int32_t(cap - outpos);
  if (room0 < 0) [[unlikely]] return false;
  const int32_t avail = int32_t(frames - pos);
  const int32_t last = int32_t(u32(avail) - 1u);
  constexpr u32 sh = F::kShift;
  const u32 inptr = data + ((ch * pos) << sh);
  const u32 outptr = (outpos << 2) + outbuf;
  if ((outptr & 3u) != 0) [[unlikely]] return false;
  const u32 cb = chans << sh;  // the bytes of a frame as the kernel steps through them
  const u64 need = avail >= 1 ? u64(u32(avail)) : 1u;
  const u64 in_bytes = need * cb;
  const u32 emax = room0 < int32_t(kMaxOut) ? u32(room0) : kMaxOut;
  const u64 out_bytes = u64(chans - 1) * 1024u + 4u * (emax ? emax : 1u);
  const u32 state_bytes = 52u + 4u * chans;
  if (!Straight(inptr, in_bytes) || !Straight(outptr, out_bytes)) [[unlikely]] return false;
  if (Overlap(outptr, out_bytes, inptr, in_bytes) || Overlap(outptr, out_bytes, st, state_bytes) || Overlap(inptr, in_bytes, st, state_bytes)) [[unlikely]] return false;
  const u8* ip = ::banjo::hot::Raw(base, inptr);
  // A denormal gain or target: the original's first vsubfp (target - gain) has no data dependence on the flush-mode switch
  // that follows it, so which mode it runs in is up to the compiler of the original; its sign of zero then differs. Declined.
  const u32 tw = GetW(base, st + 40), gw0 = GetW(base, st + 36);
  if (Denormal(tw) || Denormal(gw0)) [[unlikely]] { PGR3_C2_HIT(13); return false; }

  // The set-up, with the flush mode switched where the original switches it.
  const u32 csr0 = ctx.fpscr.csr;
  ctx.fpscr.enableFlushMode();
  const simde__m128 vtarget = simde_mm_set1_ps(std::bit_cast<float>(tw));
  simde__m128 vg = simde_mm_set1_ps(std::bit_cast<float>(gw0));
  simde__m128 vd0 = simde_mm_sub_ps(vtarget, vg);
  Pin(vd0);
  const simde__m128 vroom = simde_mm_cvtepi32_ps(simde_mm_set1_epi32(room0));
  simde__m128 vrec = REX_VREFP(vroom);
  Pin(vrec);
  ctx.fpscr.disableFlushModeUnconditional();
  const double k32 = 4294967296.0;
  const double fracd = GetFd(base, st + 48);
  const double stepd = GetFd(base, st + 44);
  const double f12 = fracd * k32;
  const double f11 = stepd * k32;
  const double inv = GetD(base, 0x82001268u) / k32;
  const int64_t P0 = rex::ppc::fctidz(f12);
  const int64_t S0 = rex::ppc::fctidz(f11);
  ctx.fpscr.enableFlushModeUnconditional();
  simde__m128 vd = simde_mm_mul_ps(vd0, vrec);
  Pin(vd);
  Pin(vg);
  const bool bad = S0 < 0 || S0 > (int64_t(1) << 40) || P0 > (int64_t(1) << 62) || P0 < -(int64_t(1) << 62);
  if (bad) [[unlikely]] { PGR3_C2_HIT(0); return DeclineFlush(ctx, csr0); }

  // One output value (the dot product of the vector code).
  auto Sample = [&](float a, float b, u32 lo) -> u32 {
    const u32 rot = (lo >> 1) | (lo << 31);
    const simde__m128 vF = REX_VCFUX_N(simde_mm_set1_epi32(int32_t(rot)), 31);
    const simde__m128 vneg = simde_mm_sub_ps(simde_mm_castsi128_ps(simde_mm_set1_epi32(0)), vg);
    const simde__m128i t = simde_mm_alignr_epi8(simde_mm_castps_si128(vg), simde_mm_castps_si128(vneg), 12);
    const simde__m128 m = simde_mm_mul_ps(vF, simde_mm_castsi128_ps(t));
    const simde__m128i u = simde_mm_alignr_epi8(simde_mm_castps_si128(m), simde_mm_castps_si128(vg), 8);
    const simde__m128 va = simde_mm_set_ps(b, a, a, a);
    return std::bit_cast<u32>(simde_mm_cvtss_f32(simde_mm_dp_ps(va, simde_mm_castsi128_ps(u), 0xEF)));
  };

  u32 w[kMaxChans * kMaxOut];
  u32 nout = 0, nan = 0;
  bool toomany = false;
  int64_t P = P0;
  const int64_t S1 = S0;
  int32_t room = room0;
  const u8* hist = ::banjo::hot::Raw(base, st + 52);
  const u32 sbytes = 1u << sh;

  // Phase 1: P < 0: between the history sample and the first frame.
  if (P < 0) {
    PGR3_C2_HIT(1);
    for (;;) {
      if (room <= 0) { PGR3_C2_HIT(2); break; }
      if (nout >= kMaxOut) { toomany = true; break; }
      const u32 lo = u32(u64(P));
      for (u32 c = 0; c < chans; ++c) {
        const u32 v = Sample(LdF(hist + 4u * c), F::Elt(ip + c * sbytes, inptr + c * sbytes), lo);
        nan |= u32((v << 1) > 0xFF000000u);
        w[c * kMaxOut + nout] = v;
      }
      ++nout;
      P = int64_t(u64(P) + u64(S1));
      --room;
      vg = simde_mm_add_ps(vg, vd);
      if (!(P < 0)) { PGR3_C2_HIT(3); break; }
    }
  }
  int64_t idx = (P >> 32) - (P >> 63);
  bool skip_tail = false;
  if (!toomany && idx < int64_t(last)) {
    PGR3_C2_HIT(4);
    for (;;) {
      if (room == 0) { PGR3_C2_HIT(5); skip_tail = true; break; }
      if (nout >= kMaxOut) { toomany = true; break; }
      const u32 lo = u32(u64(P));
      const u32 offa = u32(idx) * cb, offb = (u32(idx) + 1u) * cb;
      for (u32 c = 0; c < chans; ++c) {
        const u32 v = Sample(F::Elt(ip + offa + c * sbytes, inptr + offa + c * sbytes), F::Elt(ip + offb + c * sbytes, inptr + offb + c * sbytes), lo);
        nan |= u32((v << 1) > 0xFF000000u);
        w[c * kMaxOut + nout] = v;
      }
      ++nout;
      P = int64_t(u64(P) + u64(S1));
      idx = P >> 32;
      --room;
      vg = simde_mm_add_ps(vg, vd);
      if (!(idx < int64_t(last))) { PGR3_C2_HIT(6); break; }
    }
  }
  if (toomany) [[unlikely]] { PGR3_C2_HIT(7); return DeclineFlush(ctx, csr0); }
  bool copy_hist = false;
  if (!skip_tail && room != 0) {
    if (idx == int64_t(last)) {
      PGR3_C2_HIT(8);
      if (idx < 0) [[unlikely]] return DeclineFlush(ctx, csr0);
      copy_hist = true;
      idx += 1;
    } else if (idx > int64_t(avail)) {
      PGR3_C2_HIT(9);
      P = int64_t(u64(P) + (u64(u32(u64(idx) - u64(int64_t(avail)))) << 32));
    } else {
      PGR3_C2_HIT(10);
    }
  } else {
    PGR3_C2_HIT(11);
  }
  Pin(vg);
  const u32 gw = std::bit_cast<u32>(simde_mm_cvtss_f32(vg));
  if (nan | u32(nout != 0 && (gw << 1) > 0xFF000000u)) [[unlikely]] { PGR3_C2_HIT(12); return DeclineFlush(ctx, csr0); }

  // From here nothing declines.
  u32 hw[kMaxChans];
  if (copy_hist) {
    const typename F::K k = F::Consts(base);
    const u32 off = u32(last) * cb;
    for (u32 c = 0; c < chans; ++c) hw[c] = F::Hist(ip + off + c * sbytes, k);
  }
  P = int64_t(u64(P) - (u64(u32(u64(idx))) << 32));
  ctx.fpscr.disableFlushMode();
  const u32 frac_bits = std::bit_cast<u32>(float(double(P) * inv));
  const u32 ptr_end = inptr + u32(idx) * cb;
  const u32 q = (ptr_end - data) / (ch << sh);
  const u32 newpos = q < frames ? q : frames;
  const u32 o = ((outpos << 2) + 4u * nout) >> 2;
  const u32 newout = o < cap ? o : cap;

  for (u32 c = 0; c < chans && nout; ++c)
    if (!s.Note(outptr + c * 1024u, nout * 4u)) [[unlikely]] return true;
  if (!s.Note(st + 8, 4) || !s.Note(st + 28, 4) || !s.Note(st + 36, 4) || !s.Note(st + 48, 4)) [[unlikely]] return true;
  if (copy_hist && !s.Note(st + 52, 4u * chans)) [[unlikely]] return true;
  u8* op = ::banjo::hot::Raw(base, outptr);
  for (u32 c = 0; c < chans; ++c) {
    for (u32 i = 0; i < nout; ++i) St32(op + c * 1024u + 4u * i, w[c * kMaxOut + i]);
    CardStores(base, outptr + c * 1024u, nout, 4);
  }
  if (copy_hist) {
    u8* hp = ::banjo::hot::Raw(base, st + 52);
    for (u32 c = 0; c < chans; ++c) St32(hp + 4u * c, hw[c]);
    ::banjo::hot::Card(base, st + 52, 4u * chans);
  }
  St32(::banjo::hot::Raw(base, st + 36), gw);
  ::banjo::hot::Card(base, st + 36, 4);
  St32(::banjo::hot::Raw(base, st + 48), frac_bits);
  ::banjo::hot::Card(base, st + 48, 4);
  St32(::banjo::hot::Raw(base, st + 8), newpos);
  ::banjo::hot::Card(base, st + 8, 4);
  St32(::banjo::hot::Raw(base, st + 28), newout);
  ::banjo::hot::Card(base, st + 28, 4);
  return true;
}

}  // namespace pgr3_sdk_audio_c2

#define PGR3_SDK_AUDIO_C2_NATIVE(ADDR, FMT, C)                                                                \
  namespace n_##ADDR {                                                                                        \
  template <class S>                                                                                          \
  [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {                \
    return ::banjo::hand::pgr3_sdk_audio_c2::General<::banjo::hand::pgr3_sdk_audio_c2::FMT, C>(ctx, base, s); \
  }                                                                                                           \
  }
// A switched-off native declines always (the recompiled original runs).
#define PGR3_SDK_AUDIO_C2_NATIVE_OFF(ADDR)                                                                    \
  namespace n_##ADDR {                                                                                        \
  template <class S>                                                                                          \
  [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; }                      \
  }

#if defined(PGR3_SDK_AUDIO_C2_OFF) || defined(PGR3_SDK_AUDIO_C2_OFF_82421890)
PGR3_SDK_AUDIO_C2_NATIVE_OFF(82421890)
#else
PGR3_SDK_AUDIO_C2_NATIVE(82421890, FmtFloat, 1)
#endif
#if defined(PGR3_SDK_AUDIO_C2_OFF) || defined(PGR3_SDK_AUDIO_C2_OFF_82421B98)
PGR3_SDK_AUDIO_C2_NATIVE_OFF(82421B98)
#else
PGR3_SDK_AUDIO_C2_NATIVE(82421B98, FmtFloat, 2)
#endif
#if defined(PGR3_SDK_AUDIO_C2_OFF) || defined(PGR3_SDK_AUDIO_C2_OFF_82421F10)
PGR3_SDK_AUDIO_C2_NATIVE_OFF(82421F10)
#else
PGR3_SDK_AUDIO_C2_NATIVE(82421F10, FmtFloat, 4)
#endif
#if defined(PGR3_SDK_AUDIO_C2_OFF) || defined(PGR3_SDK_AUDIO_C2_OFF_824223A0)
PGR3_SDK_AUDIO_C2_NATIVE_OFF(824223A0)
#else
PGR3_SDK_AUDIO_C2_NATIVE(824223A0, FmtFloat, 6)
#endif
#if defined(PGR3_SDK_AUDIO_C2_OFF) || defined(PGR3_SDK_AUDIO_C2_OFF_82421498)
PGR3_SDK_AUDIO_C2_NATIVE_OFF(82421498)
#else
PGR3_SDK_AUDIO_C2_NATIVE(82421498, FmtFloat, 0)
#endif
#if defined(PGR3_SDK_AUDIO_C2_OFF) || defined(PGR3_SDK_AUDIO_C2_OFF_82422E28)
PGR3_SDK_AUDIO_C2_NATIVE_OFF(82422E28)
#else
PGR3_SDK_AUDIO_C2_NATIVE(82422E28, FmtS16, 1)
#endif
#if defined(PGR3_SDK_AUDIO_C2_OFF) || defined(PGR3_SDK_AUDIO_C2_OFF_82423168)
PGR3_SDK_AUDIO_C2_NATIVE_OFF(82423168)
#else
PGR3_SDK_AUDIO_C2_NATIVE(82423168, FmtS16, 2)
#endif
#if defined(PGR3_SDK_AUDIO_C2_OFF) || defined(PGR3_SDK_AUDIO_C2_OFF_82423558)
PGR3_SDK_AUDIO_C2_NATIVE_OFF(82423558)
#else
PGR3_SDK_AUDIO_C2_NATIVE(82423558, FmtS16, 4)
#endif
#if defined(PGR3_SDK_AUDIO_C2_OFF) || defined(PGR3_SDK_AUDIO_C2_OFF_82423AC8)
PGR3_SDK_AUDIO_C2_NATIVE_OFF(82423AC8)
#else
PGR3_SDK_AUDIO_C2_NATIVE(82423AC8, FmtS16, 6)
#endif
#if defined(PGR3_SDK_AUDIO_C2_OFF) || defined(PGR3_SDK_AUDIO_C2_OFF_82422990)
PGR3_SDK_AUDIO_C2_NATIVE_OFF(82422990)
#else
PGR3_SDK_AUDIO_C2_NATIVE(82422990, FmtS16, 0)
#endif
#if defined(PGR3_SDK_AUDIO_C2_OFF) || defined(PGR3_SDK_AUDIO_C2_OFF_82424668)
PGR3_SDK_AUDIO_C2_NATIVE_OFF(82424668)
#else
PGR3_SDK_AUDIO_C2_NATIVE(82424668, FmtU8, 1)
#endif
#if defined(PGR3_SDK_AUDIO_C2_OFF) || defined(PGR3_SDK_AUDIO_C2_OFF_824249B8)
PGR3_SDK_AUDIO_C2_NATIVE_OFF(824249B8)
#else
PGR3_SDK_AUDIO_C2_NATIVE(824249B8, FmtU8, 2)
#endif
#if defined(PGR3_SDK_AUDIO_C2_OFF) || defined(PGR3_SDK_AUDIO_C2_OFF_82424DF8)
PGR3_SDK_AUDIO_C2_NATIVE_OFF(82424DF8)
#else
PGR3_SDK_AUDIO_C2_NATIVE(82424DF8, FmtU8, 4)
#endif
#if defined(PGR3_SDK_AUDIO_C2_OFF) || defined(PGR3_SDK_AUDIO_C2_OFF_824253E0)
PGR3_SDK_AUDIO_C2_NATIVE_OFF(824253E0)
#else
PGR3_SDK_AUDIO_C2_NATIVE(824253E0, FmtU8, 6)
#endif
#if defined(PGR3_SDK_AUDIO_C2_OFF) || defined(PGR3_SDK_AUDIO_C2_OFF_824241E0)
PGR3_SDK_AUDIO_C2_NATIVE_OFF(824241E0)
#else
PGR3_SDK_AUDIO_C2_NATIVE(824241E0, FmtU8, 0)
#endif

}  // namespace banjo::hand
