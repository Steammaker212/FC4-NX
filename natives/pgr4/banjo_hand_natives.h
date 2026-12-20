// From pgr4-nx-natives's app/src/cpu/hot/banjo_hand_natives.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
#include "cpu/banjo_hot_common.h"
// blur-nx (2026-11-12; port 96): the natives' fmadds / fnmsubs take the generated code's form (tools/fma_single.py
// writes it into the pch; a file without the pch gets the same definition here).
#ifndef REX_FMADDS
#include <rex/ppc/fma_single.h>
#define REX_FMADDS(a, b, c) rex::ppc::FmaddsSingle((a), (b), (c))
#endif
#include <rex/ppc/diet_ops.h>  // katamari-nx: rex::ppc::SingleToDoublePure

namespace banjo::hand {

// The natives' own keys (banjo_hot_guest.cpp), each read once: 0 not read yet, 1 off, 2 on.
// katamari-nx: kMatCopy / kMatMul / kMatTranslation are Beautiful Katamari's (the end of this file); kMemset serves its
// C runtime memset too. N&B's other natives stay for reference: hand.txt does not list them here, so they never compile.
enum : uint32_t {
  kMemcpy = 0,
  kMemset = 1,
  kConstants = 2,
  kFlush = 3,
  kAudioFilter = 4,
  kXAudioMix = 5,
  kMatCopy = 6,
  kMatMul = 7,
  kMatTranslation = 8,
  kMatIdentity = 9,
  kMatCompare = 10,
  kCopyWords = 11,
  kStringHash = 12,
  kVec4Update = 13,
  kMatProduct = 14,
  kVecSet = 15,
  kSphereBox = 16,
  kRotate = 17,
  kTransform = 18,
  kIntegrate = 19,
  kSine = 20,
  kXformChain = 21,  // katamari-nx (2026-11-01, rc10): sub_82277E70
  kBoxTest = 22,     // sub_82265C08
  kXlateMul = 23,    // sub_8223A970
  // pgr4-nx (2026-12-04, the user: "I want 15 natives on the game threads"; app/src/cpu/hot/hand.txt has each one's
  // console evidence): Project Gotham Racing 4's own natives, at the end of this file.
  kP4Fill = 24,           // sub_828D8CA0: byte fill
  kP4ZeroBlocks = 25,     // sub_8280F230: 1 KB blocks cleared by dcbz128
  kP4Copy1K = 26,         // sub_827FF840: 1 KB copy behind eight dcbz
  kP4Deinterleave = 27,   // sub_82929768: four interleaved channels to four planar ones, with a gain ramp
  kP4Planes6 = 28,        // sub_822C2278: a bound against six planes
  kP4Planes12 = 29,       // sub_822C2198: a bound against twelve planes
  kP4ParticlesA = 30,     // sub_82855030: a 112-byte record update
  kP4ParticlesB = 31,     // sub_828550E8: a 112-byte record update with a scalar step
  kP4MatUnaligned = 32,   // sub_826E1EB8: 4x4 product of unaligned matrices
  kP4VecEstimates = 33,   // sub_828551B8
  kP4BitTables = 34,      // sub_823C64A0
  kP4VecAdd1K = 35,      // sub_827E3878: 1 KB of floats, r3 = r4 + r5
  kP4Constraints = 36,    // sub_824B1BC8
  kP4VecMadd1K = 37,     // sub_827E3AC0: 1 KB of floats, r3 = r4 + s * r5
  kP4Constants = 38,     // sub_826C9908 / sub_826C99F0: Direct3D's shader float-constant writers
  // The user's ten more (2026-12-04): kP4Constraints above (sub_824B1BC8) and these.
  kP4Transpose = 39,     // sub_826E2048: unaligned 4x4 transpose
  kP4Filter = 40,        // sub_82817EA0: one-pole audio filter
  kP4TreeNext = 41,      // sub_828CCA40: red-black tree iterator step
  kP4MatConvert = 42,    // sub_822C31D0: 4x4 copy with the w column made (0, 0, 0, 1)
  kP4Sampler = 43,       // sub_82343198 / sub_82343348: a texture stage's two filters
  kP4Memset = 44,        // sub_826A50F0: the game's VMX memset
  kP4Project = 45,       // sub_822BFEA8: world to screen
  kP4FrustumBuild = 46,  // sub_822C18E0: six frustum planes of a matrix
  kP4WordCopy = 47,      // sub_828D8238: the small C runtime memcpy (blur-nx's n_82954218)
  // pgr4-nx (2026-12-08, the user: "15 hand-written natives for the CPU core that is busiest with audio work"):
  // app/src/cpu/hot/pgr4_hand_audio.h.
  kP4Biquad = 48,        // sub_8280B878: the mixer's biquad
  kP4ZeroKBlocks = 49, // sub_827E35D0: r4 kilobytes cleared
  kP4Ramp = 50,       // sub_827E3D10: a 1 KB gain ramp
  kP4Upmix = 51,      // sub_8280DBD8: an XAudio submix effect
  kP4BlockCheck = 52, // sub_8280C500: a 1 KB block finite and in range
  kP4Finite = 53,     // sub_828D8C78: _finite of f1
  // pgr4-nx (2026-12-08, round 2 of the audio natives): app/src/cpu/hot/pgr4_hand_reverb.h, pgr4_hand_audio2.h.
  kP4Reverb = 54,     // XAudio's reverb (banjo-nx's native of the same library routine)
  kP4RampMix = 55,    // XAudio's ramped channel mix (banjo-nx's native of the same routine)
  kP4XMemCpy = 56,    // XMCORE's XMemCpy
  kP4Pcm16 = 57,      // int16 PCM to float (blur-nx's native of the same routine)
  // pgr4-nx (2026-12-08, round 3 of the audio natives): app/src/cpu/hot/pgr4_hand_audio3.h.
  kP4Clear5K = 58,    // a stream buffer's 1 KB copies out and its 5 KB clear
  kP4VoicePos = 59,   // a voice's play position step
  kP4PitchClamp = 60, // a voice's pitch clamp
  kNatives = 61
};
extern uint8_t g_state[kNatives];
uint8_t Init(uint32_t which);
[[gnu::always_inline]] inline bool On(uint32_t which) {
  const uint8_t state = g_state[which];
  if (state == 2) [[likely]] return true;
  return state == 0 && Init(which) == 2;
}

// ---------------------------------------------------------------------------------------------------------------------
// katamari-nx (2026-10-30): Beautiful Katamari's hand-written natives. Chosen from the PC sampling profile of title,
// menus, intro and the first gameplay (docs/katamari-notes.md, "Hot functions"): the hottest guest functions that are
// pure data transforms, whose result can be written exactly from what the generated code does. The tree walkers of
// ranks 3-5 (virtual calls, a scene graph) are left to the localized copies (localized.txt).
//
// Every one reproduces EVERY register its original writes (hand.txt: exact= names all of them), so the guard compares
// everything, and calls the same flush-mode switch at the same point. They decline (the generated copy runs) where
// the generated code's result is not a plain copy: a single-precision signalling NaN (the generated lfs / stfs pair
// widens to double and back, which quiets it on both hosts), a destination ahead of an overlapping source, a range
// that is not one stretch of memory.

// ---------------------------------------------------------------------------------------------------------------------
// katamari-nx (2026-10-30 evening): five more, chosen from the Ryujinx (ARM) profile of the package rc1
// (docs/katamari-notes.md, "Hot functions on ARM").

// ---------------------------------------------------------------------------------------------------------------------
// katamari-nx (2026-10-31): seven more natives, the user's request "hand optimise the top 7 functions of your choice".
// Chosen from the console profile of rc3 (builds/2026-10-31_0030_rc3_dlc_full, handheld clocks, two levels): the
// hottest guest functions that are pure data transforms with no guest call. (The hottest of all either call other
// guest functions, are already natives through their callees, are interlocked reference counts the guard cannot
// compare, or are the movie and audio codecs.) Unlike the first Katamari natives these follow banjo-nx's rule for
// scratch: the volatile registers the original leaves behind are not reproduced (hand.txt names the ones that are),
// so the work is the guest memory, the return value and the host flush mode, which the guard compares as before.

}  // namespace banjo::hand

namespace banjo::hand {

// ---------------------------------------------------------------------------------------------------------------------
// katamari-nx (2026-11-01, the user's request after the rc9 console run: "optimise these two sub_82277E70 and
// sub_822683D0 by hand"). docs/katamari-notes.md, "rc10".

// n_82277E70: left out, its code is the game's own (recompiled) with edits; natives.csv says what it does.

// ====================================================================================================================
// pgr4-nx (2026-12-04, the user: "I want 15 natives on the game threads ... write all 15 natives first please"):
// Project Gotham Racing 4's own hand-written natives. Chosen from the two console profiles of 2026-12-04 (the front
// end, Shanghai and Tokyo at night; out/console_logs/2026-12-04_run1 and _run2): the hottest functions of the game
// threads that call nothing (leaves: no guest call for the guard to stop at), each written from its generated copy
// (app/generated/hot/n_<ADDR>.h) and checked against the original's statements by the guards of the hooks that contain
// it. Every one writes back each register its copy writes back, with the value the copy leaves (hand.txt exact= names
// them all, so the guard compares them all), keeps the flush mode as the copy leaves it, and declines (the copy runs)
// on every input it does not handle exactly as the copy does. hand.txt has each one's console evidence.
namespace pgr4 {

// A guest word / byte stored as the generated code stores it (big-endian), and a guest word / half loaded.
[[gnu::always_inline]] inline void PutW(uint8_t* base, uint32_t a, uint32_t v) {
  const uint32_t be = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &be, 4);
}
[[gnu::always_inline]] inline uint32_t GetW(uint8_t* base, uint32_t a) { return katamari::LoadW(::banjo::hot::Raw(base, a)); }
[[gnu::always_inline]] inline uint16_t GetH(uint8_t* base, uint32_t a) {
  uint16_t h;
  std::memcpy(&h, ::banjo::hot::Raw(base, a), 2);
  return __builtin_bswap16(h);
}
// [a, a + n) and [b, b + m) share a byte (neither wraps: callers have checked detail::Straight).
[[gnu::always_inline]] inline bool Overlap(uint32_t a, uint32_t n, uint32_t b, uint32_t m) {
  return uint32_t(b - a) < n || uint32_t(a - b) < m;
}

}  // namespace pgr4

// sub_828D8CA0 - a byte fill: r3 = destination, the low byte of r4 the value, r5 the count (its 32-bit part). The
// original stores single bytes up to 4-byte alignment (at most r5 of them), then 16-byte blocks of four words, then up
// to three words, then up to three bytes: r5 bytes in all, every store marking its card. Here: one fill and one card
// pass over the same bytes. Registers as the copy leaves them: r4 with its low half the byte four times (rlwimi twice,
// the high half kept), r5 less the head bytes, r6 past the last word (the tail bytes are stored at r6 + 0..2 without
// moving it). Declined: counts over 64 MB (a 32-bit count near 4 GB also wraps the original's ctr) and a range that
// wraps or crosses the PC's physical view.
namespace n_828D8CA0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4Fill)) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, n = ctx.r5.u32;
  if (n > (64u << 20)) [[unlikely]] return false;
  if (n && !detail::Straight(dst, n)) [[unlikely]] return false;
  const uint32_t align = (4u - (dst & 3u)) & 3u;
  const uint32_t head = n < align ? n : align;
  const uint32_t rest = n - head;
  const uint8_t b = ctx.r4.u8;
  s.Hand(kP4Fill, n);
  if (n) {
    if (!s.Note(dst, n)) [[unlikely]] return true;
    std::memset(::banjo::hot::Raw(base, dst), b, n);
    ::banjo::hot::Card(base, dst, n);
  }
  const uint64_t lo16 = uint64_t(b) * 0x0101u;
  ctx.r4.u64 = (ctx.r4.u64 & 0xFFFFFFFF00000000ull) | (lo16 << 16) | lo16;
  ctx.r5.u64 = ctx.r5.u64 - head;
  ctx.r6.u64 = ctx.r3.u64 + head + uint64_t(rest >> 4) * 16u + uint64_t((rest >> 2) & 3u) * 4u;
  return true;
}

}  // namespace n_828D8CA0

// sub_8280F230 - clears an object's buffer in 1 KB blocks: r3 = the object; its word +48 the buffer (0: only the byte
// +13 is cleared), +24 the number of blocks. Each block is eight dcbz128 (each clears the 128-byte line holding its
// address, so block i clears [(buffer & ~127) + 1024 i, + 1024)), the loop's two variables kept in the stack words
// r1 - 12 (the next block's number, stored 0 first) and r1 - 16 (the block's address), the base, the count and those
// words read again after every clear. Here: one clear of the whole range and one card pass, the two stack words as the
// loop leaves them, then the byte +13. r9 = 0 and r10 = the count, as the copy leaves them (neither when the buffer is
// 0). Declined: over 4096 blocks, ranges that wrap or cross the physical view, and a cleared range that covers the
// words the loop reads again (+24, +48, r1 - 16 .. r1 - 9): the original would then read the cleared values.
namespace n_8280F230 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4ZeroBlocks)) [[unlikely]] return false;
  const uint32_t obj = ctx.r3.u32, sp = ctx.r1.u32;
  if (!detail::Straight(obj, 52) || !detail::Straight(sp - 16u, 8)) [[unlikely]] return false;
  const uint32_t buf = pgr4::GetW(base, obj + 48);
  if (buf == 0) {
    s.Hand(kP4ZeroBlocks, 0);
    if (!s.Note(obj + 13, 1)) [[unlikely]] return true;
    *::banjo::hot::Raw(base, obj + 13) = 0;
    ::banjo::hot::Card(base, obj + 13, 1);
    return true;
  }
  const uint32_t count = pgr4::GetW(base, obj + 24);
  if (count > 4096u) [[unlikely]] return false;
  const uint32_t z0 = buf & ~127u, zlen = count * 1024u;
  if (count) {
    if (!detail::Straight(z0, zlen)) [[unlikely]] return false;
    if (pgr4::Overlap(z0, zlen, obj + 48, 4) || pgr4::Overlap(z0, zlen, obj + 24, 4) ||
        pgr4::Overlap(z0, zlen, sp - 16u, 8)) [[unlikely]]
      return false;
  }
  s.Hand(kP4ZeroBlocks, zlen);
  if (!s.Note(sp - 12u, 4)) [[unlikely]] return true;
  pgr4::PutW(base, sp - 12u, count);  // 0 stored first, then each block's next number: the count stays
  if (count) {
    if (!s.Note(sp - 16u, 4)) [[unlikely]] return true;
    pgr4::PutW(base, sp - 16u, buf + (count - 1u) * 1024u);
    if (!s.Note(z0, zlen)) [[unlikely]] return true;
    std::memset(::banjo::hot::Raw(base, z0), 0, zlen);
    ::banjo::hot::Card(base, z0, zlen);
  }
  if (!s.Note(obj + 13, 1)) [[unlikely]] return true;
  *::banjo::hot::Raw(base, obj + 13) = 0;
  ::banjo::hot::Card(base, obj + 13, 1);
  ctx.r9.s64 = 0;
  ctx.r10.u64 = count;
  return true;
}

}  // namespace n_8280F230

// sub_827FF840 - copies 1 KB: r3 = destination, r4 = source, both 16-byte aligned in every call seen. The original
// first clears the eight 32-byte lines at (r3 + 128 k) & ~31 (dcbz; prefetches of the source beside them), then copies
// four 256-byte rounds of sixteen vectors (all sixteen loaded, then stored). With r3 16 bytes past a 32-byte line the
// first clear also takes the 16 bytes below r3; every other cleared byte is copied over after. Here: those 16 bytes,
// then one copy and one card pass. Registers as the copy leaves them: r3 and r4 1024 further, r6-r9 its last offsets,
// v0-v13 the last round's first fourteen vectors (v30 / v31, the other two, are its locals). Declined: an address not
// 16-byte aligned, ranges that wrap or cross the physical view, a source overlapping what is written.
namespace n_827FF840 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4Copy1K)) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, src = ctx.r4.u32;
  if (((dst | src) & 15u) != 0) [[unlikely]] return false;
  const uint32_t w0 = dst & ~31u, wlen = dst + 1024u - w0;
  if (!detail::Straight(w0, wlen) || !detail::Straight(src, 1024)) [[unlikely]] return false;
  if (pgr4::Overlap(w0, wlen, src, 1024)) [[unlikely]] return false;
  s.Hand(kP4Copy1K, 1024);
  if (!s.Note(w0, wlen)) [[unlikely]] return true;
  const uint8_t* const p = ::banjo::hot::Raw(base, src);
  if (w0 != dst) std::memset(::banjo::hot::Raw(base, w0), 0, dst - w0);
  std::memcpy(::banjo::hot::Raw(base, dst), p, 1024);
  ::banjo::hot::Card(base, w0, wlen);
  ctx.r3.s64 = ctx.r3.s64 + 1024;
  ctx.r4.s64 = ctx.r4.s64 + 1024;
  ctx.r6.s64 = 176;
  ctx.r7.s64 = 192;
  ctx.r8.s64 = 208;
  ctx.r9.s64 = 224;
  using katamari::LoadV;
  using katamari::PutV;
  const uint8_t* const q = p + 768;
  PutV(ctx.v0, LoadV(q));
  PutV(ctx.v13, LoadV(q + 16));
  PutV(ctx.v12, LoadV(q + 32));
  PutV(ctx.v11, LoadV(q + 48));
  PutV(ctx.v10, LoadV(q + 64));
  PutV(ctx.v9, LoadV(q + 80));
  PutV(ctx.v8, LoadV(q + 96));
  PutV(ctx.v7, LoadV(q + 112));
  PutV(ctx.v6, LoadV(q + 128));
  PutV(ctx.v5, LoadV(q + 144));
  PutV(ctx.v4, LoadV(q + 160));
  PutV(ctx.v3, LoadV(q + 176));
  PutV(ctx.v2, LoadV(q + 192));
  PutV(ctx.v1, LoadV(q + 208));
  return true;
}

}  // namespace n_827FF840

// sub_82929768 - the audio thread's deinterleave with a gain ramp: r3 = a stream object. Its source is n frames of
// four floats from +0 + 4 * (byte +13 * word +8), its destination four planar channels 1 KB apart from +20 + 4 * word
// +28, n = min(+4 - +8, +24 - +28) (a signed compare). Each frame's four samples are multiplied by the gain f0 (from
// +36) and the gain steps by (float(+40) - gain) / float(+24 - +28) after every frame (fdivs, fmuls, fadds as the
// generated code computes them, with the flush mode off as the original sets it). Then +8 = min((source end - +0) /
// (4 * byte +13), +4), +28 = min((destination end - +20) / 4, +24), +36 = the gain; the stack doubleword r1 - 16
// keeps the sign-extended frame count (the original's fcfid goes through it). No register is written back (the copy
// writes none: all dead). Declined: a zero byte +13 (the original's divide; trap), n < 1 (the original's do-while would
// run 2^32 times) or over 2^20, ranges that wrap or cross the physical view, and any overlap between the destination,
// the source, the object's 44 bytes and the stack doubleword (the original reads the object and the source between its
// stores).
namespace n_82929768 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4Deinterleave)) [[unlikely]] return false;
  const uint32_t obj = ctx.r3.u32, sp = ctx.r1.u32;
  if (!detail::Straight(obj, 44) || !detail::Straight(sp - 16u, 8)) [[unlikely]] return false;
  if (pgr4::Overlap(obj, 44, sp - 16u, 8)) [[unlikely]] return false;
  const uint32_t w0 = pgr4::GetW(base, obj), w4 = pgr4::GetW(base, obj + 4), w8 = pgr4::GetW(base, obj + 8);
  const uint8_t b13 = *::banjo::hot::Raw(base, obj + 13);
  const uint32_t w20 = pgr4::GetW(base, obj + 20), w24 = pgr4::GetW(base, obj + 24), w28 = pgr4::GetW(base, obj + 28);
  if (b13 == 0) [[unlikely]] return false;
  const uint64_t avail = uint64_t(w4) - uint64_t(w8), room = uint64_t(w24) - uint64_t(w28);
  const uint64_t cnt = int32_t(uint32_t(avail)) < int32_t(uint32_t(room)) ? avail : room;
  const int32_t n = int32_t(uint32_t(cnt));
  if (n < 1 || n > (1 << 20)) [[unlikely]] return false;
  const uint32_t in0 = (uint32_t(int64_t(int32_t(uint32_t(b13))) * int64_t(int32_t(w8))) << 2) + w0;
  const uint32_t out0 = (w28 << 2) + w20;
  const uint32_t in_len = uint32_t(n) * 16u, out_len = 3072u + uint32_t(n) * 4u;
  if (!detail::Straight(in0, in_len) || !detail::Straight(out0, out_len)) [[unlikely]] return false;
  if (pgr4::Overlap(out0, out_len, in0, in_len) || pgr4::Overlap(out0, out_len, obj, 44) ||
      pgr4::Overlap(out0, out_len, sp - 16u, 8) || pgr4::Overlap(in0, in_len, sp - 16u, 8)) [[unlikely]]
    return false;
  s.Hand(kP4Deinterleave, uint32_t(n));
  auto f32 = [&](uint32_t a) {
    const uint32_t w = pgr4::GetW(base, a);
    float f;
    std::memcpy(&f, &w, 4);
    return f;
  };
  auto put = [&](uint32_t a, double v) {
    const float f = float(v);
    uint32_t w;
    std::memcpy(&w, &f, 4);
    pgr4::PutW(base, a, w);
  };
  ctx.fpscr.disableFlushMode();
  double f0 = double(f32(obj + 36));
  const int64_t frames = int64_t(int32_t(uint32_t(room)));
  double f13 = double(f32(obj + 40));
  f13 = REX_FSUBS(f13, f0);
  if (!s.Note(sp - 16u, 8)) [[unlikely]] return true;
  pgr4::PutW(base, sp - 16u, uint32_t(uint64_t(frames) >> 32));
  pgr4::PutW(base, sp - 12u, uint32_t(uint64_t(frames)));
  double f12 = double(frames);
  f12 = double(float(f12));
  f13 = REX_FDIVS(f13, f12);
  for (uint32_t k = 0; k < 4; ++k)
    if (!s.Note(out0 + 1024u * k, uint32_t(n) * 4u)) [[unlikely]] return true;
  uint32_t ip = in0, op = out0;
  for (int32_t i = 0; i < n; ++i) {
    double v = REX_FMULS(double(f32(ip + 12)), f0);
    put(op + 3072, v);
    v = REX_FMULS(double(f32(ip + 8)), f0);
    put(op + 2048, v);
    v = REX_FMULS(double(f32(ip + 4)), f0);
    put(op + 1024, v);
    v = REX_FMULS(double(f32(ip)), f0);
    put(op, v);
    ip += 16;
    op += 4;
    f0 = REX_FADDS(f13, f0);
  }
  ::banjo::hot::Card(base, out0, out_len);
  const uint32_t used = rex::ppc::divwu(ip - w0, uint32_t(b13) << 2);
  const uint32_t new8 = used < w4 ? used : w4;
  const uint32_t filled = (op - w20) >> 2;
  const uint32_t new28 = filled < w24 ? filled : w24;
  if (!s.Note(obj + 8, 4)) [[unlikely]] return true;
  pgr4::PutW(base, obj + 8, new8);
  if (!s.Note(obj + 36, 4)) [[unlikely]] return true;
  put(obj + 36, f0);
  if (!s.Note(obj + 28, 4)) [[unlikely]] return true;
  pgr4::PutW(base, obj + 28, new28);
  ::banjo::hot::Card(base, obj + 8, 32);
  return true;
}

}  // namespace n_82929768

namespace pgr4 {

// A guest vector at a 16-byte aligned address as the generated code holds it (lvx: REX_BSWAP128), as floats.
[[gnu::always_inline]] inline simde__m128 LoadPs(uint8_t* base, uint32_t a) {
  return simde_mm_castsi128_ps(katamari::LoadV(::banjo::hot::Raw(base, a & ~15u)));
}
[[gnu::always_inline]] inline void PutPs(PPCVRegister& r, simde__m128 v) { simde_mm_store_ps(r.f32, v); }
// cr6 of a record-form vector compare (as the generated code sets it) to the bit the copies take: r3 = 1 unless every
// lane of v is all ones ((~((lt << 7) | (gt << 6) | (eq << 5) | (so << 4)) >> 7) & 1).
[[gnu::always_inline]] inline uint64_t NotAllTrue(simde__m128 v) {
  PPCCRRegister cr6{};
  cr6.setFromMask(v, 0xF);
  const uint64_t r11 = ~((uint64_t(cr6.lt) << 7) | (uint64_t(cr6.gt) << 6) | (uint64_t(cr6.eq) << 5) |
                         (uint64_t(cr6.so) << 4));
  return (uint32_t(r11) >> 7) & 0x1u;
}

}  // namespace pgr4

// sub_822C2278 - a bound against the six planes of two global tables (0x82A80FE0: six vectors dotted with v1 over all
// four lanes, 0x82A80F80: six dotted with v2 over three, vmsum4fp128 / vmsum3fp128 as the generated code computes them,
// simde_mm_dp_ps 0xFF / 0xEF, with the flush mode on as the original sets it), merged by vrlimi, compared (vcmpgtfp)
// and reduced: r3 = 1 unless every plane passes. The statements of the copy in its order on locals (no register file
// traffic); the zero word the original stores at r1 - 16 between its loads, the registers it leaves (r9, r10, v0,
// v3-v13). Declined: a stack word inside the tables (the loads after it would read it).
namespace n_822C2278 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4Planes6)) [[unlikely]] return false;
  const uint32_t sp = ctx.r1.u32;
  if (!detail::Straight(sp - 16u, 4) || pgr4::Overlap(sp - 16u, 4, 0x82A80F80u, 0xC0u)) [[unlikely]] return false;
  s.Hand(kP4Planes6, 0);
  using pgr4::LoadPs;
  constexpr uint32_t t1 = 0x82A80FE0u, t2 = 0x82A80F80u;
  const simde__m128 a1 = simde_mm_load_ps(ctx.v1.f32), a2 = simde_mm_load_ps(ctx.v2.f32);
  const simde__m128 l48 = LoadPs(base, t1 + 48), l0 = LoadPs(base, t1);
  ctx.fpscr.enableFlushMode();
  const simde__m128 v10 = simde_mm_dp_ps(l48, a1, 0xFF);
  simde__m128 v7 = simde_mm_dp_ps(l0, a1, 0xFF);
  if (!s.Note(sp - 16u, 4)) [[unlikely]] return true;
  pgr4::PutW(base, sp - 16u, 0);
  simde__m128 v9 = simde_mm_dp_ps(LoadPs(base, t1 + 32), a1, 0xFF);
  const simde__m128 v8 = simde_mm_dp_ps(LoadPs(base, t1 + 16), a1, 0xFF);
  const simde__m128 v6 = simde_mm_dp_ps(LoadPs(base, t2 + 48), a2, 0xEF);
  simde__m128 v3 = simde_mm_dp_ps(LoadPs(base, t2), a2, 0xEF);
  simde__m128 v5 = simde_mm_dp_ps(LoadPs(base, t2 + 32), a2, 0xEF);
  v9 = simde_mm_blend_ps(v9, simde_mm_permute_ps(v10, 57), 4);
  const simde__m128 v4 = simde_mm_dp_ps(LoadPs(base, t2 + 16), a2, 0xEF);
  v7 = simde_mm_blend_ps(v7, simde_mm_permute_ps(v8, 57), 4);
  const simde__m128 v31 = simde_mm_dp_ps(LoadPs(base, t1 + 80), a1, 0xFF);
  v7 = simde_mm_blend_ps(v7, simde_mm_permute_ps(v9, 78), 3);
  simde__m128 v13 = simde_mm_dp_ps(LoadPs(base, t1 + 64), a1, 0xFF);
  v5 = simde_mm_blend_ps(v5, simde_mm_permute_ps(v6, 57), 4);
  const simde__m128 v12 = simde_mm_dp_ps(LoadPs(base, t2 + 80), a2, 0xEF);
  v3 = simde_mm_blend_ps(v3, simde_mm_permute_ps(v4, 57), 4);
  simde__m128 v0 = simde_mm_dp_ps(LoadPs(base, t2 + 64), a2, 0xEF);
  v3 = simde_mm_blend_ps(v3, simde_mm_permute_ps(v5, 78), 3);
  v13 = simde_mm_blend_ps(v13, simde_mm_permute_ps(v31, 57), 4);
  v0 = simde_mm_blend_ps(v0, simde_mm_permute_ps(v12, 57), 4);
  v0 = simde_mm_cmpgt_ps(v0, v13);
  v13 = simde_mm_cmpgt_ps(v3, v7);
  v0 = simde_mm_castsi128_ps(simde_mm_or_si128(simde_mm_castps_si128(v13), simde_mm_castps_si128(v0)));
  const simde__m128 v11 = simde_mm_castsi128_ps(simde_mm_set1_epi32(0));
  v0 = simde_mm_cmpeq_ps(v0, v11);
  ctx.r3.u64 = pgr4::NotAllTrue(v0);
  ctx.r9.s64 = 64;
  ctx.r10.s64 = int64_t(-2102919168) + 3968;
  using pgr4::PutPs;
  PutPs(ctx.v0, v0);
  PutPs(ctx.v3, v3);
  PutPs(ctx.v4, v4);
  PutPs(ctx.v5, v5);
  PutPs(ctx.v6, v6);
  PutPs(ctx.v7, v7);
  PutPs(ctx.v8, v8);
  PutPs(ctx.v9, v9);
  PutPs(ctx.v10, v10);
  PutPs(ctx.v11, v11);
  PutPs(ctx.v12, v12);
  PutPs(ctx.v13, v13);
  return true;
}

}  // namespace n_822C2278

// sub_822C2198 - the same test against an object's own twelve vectors (r3 + 80 .. + 256, six dotted with v1 over all
// lanes, six with v2 over three), the statements of the copy in its order on locals; the zero word at r1 - 16 after
// the last load; r4-r9 the offsets it leaves, v0-v13 its vectors. Declined: ranges that wrap or cross the physical view.
namespace n_822C2198 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4Planes12)) [[unlikely]] return false;
  const uint32_t o = ctx.r3.u32, sp = ctx.r1.u32;
  const uint32_t lo = (o + 80u) & ~15u, hi = ((o + 256u) & ~15u) + 16u;
  if (!detail::Straight(lo, hi - lo) || !detail::Straight(sp - 16u, 4)) [[unlikely]] return false;
  s.Hand(kP4Planes12, 0);
  using pgr4::LoadPs;
  const simde__m128 a1 = simde_mm_load_ps(ctx.v1.f32), a2 = simde_mm_load_ps(ctx.v2.f32);
  simde__m128 v0 = LoadPs(base, o + 128), v13 = LoadPs(base, o + 112), v12 = LoadPs(base, o + 96);
  simde__m128 v11 = LoadPs(base, o + 80), v10 = LoadPs(base, o + 224), v9 = LoadPs(base, o + 208);
  simde__m128 v8 = LoadPs(base, o + 192), v7 = LoadPs(base, o + 176);
  ctx.fpscr.enableFlushMode();
  v0 = simde_mm_dp_ps(v0, a1, 0xFF);
  simde__m128 v6 = LoadPs(base, o + 160);
  v7 = simde_mm_dp_ps(v7, a2, 0xEF);
  simde__m128 v4 = LoadPs(base, o + 144);
  v13 = simde_mm_dp_ps(v13, a1, 0xFF);
  v11 = simde_mm_dp_ps(v11, a1, 0xFF);
  simde__m128 v3 = LoadPs(base, o + 256);
  v10 = simde_mm_dp_ps(v10, a2, 0xEF);
  v9 = simde_mm_dp_ps(v9, a2, 0xEF);
  v8 = simde_mm_dp_ps(v8, a2, 0xEF);
  v12 = simde_mm_dp_ps(v12, a1, 0xFF);
  v6 = simde_mm_dp_ps(v6, a1, 0xFF);
  v4 = simde_mm_dp_ps(v4, a1, 0xFF);
  const simde__m128 v1 = LoadPs(base, o + 240);
  v3 = simde_mm_dp_ps(v3, a2, 0xEF);
  if (!s.Note(sp - 16u, 4)) [[unlikely]] return true;
  pgr4::PutW(base, sp - 16u, 0);
  simde__m128 v2 = simde_mm_dp_ps(v1, a2, 0xEF);
  v13 = simde_mm_blend_ps(v13, simde_mm_permute_ps(v0, 57), 4);
  v9 = simde_mm_blend_ps(v9, simde_mm_permute_ps(v10, 57), 4);
  v7 = simde_mm_blend_ps(v7, simde_mm_permute_ps(v8, 57), 4);
  v11 = simde_mm_blend_ps(v11, simde_mm_permute_ps(v12, 57), 4);
  v4 = simde_mm_blend_ps(v4, simde_mm_permute_ps(v6, 57), 4);
  v7 = simde_mm_blend_ps(v7, simde_mm_permute_ps(v9, 78), 3);
  v11 = simde_mm_blend_ps(v11, simde_mm_permute_ps(v13, 78), 3);
  v2 = simde_mm_blend_ps(v2, simde_mm_permute_ps(v3, 57), 4);
  v13 = simde_mm_cmpgt_ps(v7, v11);
  v0 = simde_mm_cmpgt_ps(v2, v4);
  v0 = simde_mm_castsi128_ps(simde_mm_or_si128(simde_mm_castps_si128(v13), simde_mm_castps_si128(v0)));
  const simde__m128 v5 = simde_mm_castsi128_ps(simde_mm_set1_epi32(0));
  v0 = simde_mm_cmpeq_ps(v0, v5);
  ctx.r3.u64 = pgr4::NotAllTrue(v0);
  ctx.r4.s64 = 176;
  ctx.r5.s64 = 192;
  ctx.r6.s64 = 208;
  ctx.r7.s64 = 224;
  ctx.r8.s64 = 240;
  ctx.r9.s64 = 256;
  using pgr4::PutPs;
  PutPs(ctx.v0, v0);
  PutPs(ctx.v1, v1);
  PutPs(ctx.v2, v2);
  PutPs(ctx.v3, v3);
  PutPs(ctx.v4, v4);
  PutPs(ctx.v5, v5);
  PutPs(ctx.v6, v6);
  PutPs(ctx.v7, v7);
  PutPs(ctx.v8, v8);
  PutPs(ctx.v9, v9);
  PutPs(ctx.v10, v10);
  PutPs(ctx.v11, v11);
  PutPs(ctx.v12, v12);
  PutPs(ctx.v13, v13);
  return true;
}

}  // namespace n_822C2198

namespace pgr4 {

// lvlx (the generated code's REX_SHUFFLE_TABLE form) then vspltw 0 (shuffle 0xFF): the word at a in all four lanes.
#define PGR4_LVLX_SPLAT(t)                                                                                          \
  simde_mm_castsi128_ps(simde_mm_shuffle_epi32(                                                                     \
      REX_SHUFFLE_TABLE(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR((t) & ~0xFu)),                             \
                        &::rex::ppc::VectorMaskL[((t) & 0xFu) * 16]),                                               \
      0xFF))
#define PGR4_LVLX(t)                                                                                                \
  REX_SHUFFLE_TABLE(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR((t) & ~0xFu)),                                 \
                    &::rex::ppc::VectorMaskL[((t) & 0xFu) * 16])
[[gnu::always_inline]] inline void StorePs(uint8_t* base, uint32_t a, simde__m128 v) {
  katamari::StoreV(::banjo::hot::Raw(base, a & ~15u), simde_mm_castps_si128(v));
}
[[gnu::always_inline]] inline simde__m128 SignMask() { return simde_mm_castsi128_ps(simde_mm_set1_epi32(int(0x80000000u))); }
[[gnu::always_inline]] inline simde__m128 Zero() { return simde_mm_castsi128_ps(simde_mm_set1_epi32(0)); }

}  // namespace pgr4

// sub_82855030 - updates n 112-byte records (r3 = the owner: n at +16, the records at the word +8, read again for
// every record; its vectors +192, +208, +224): for each record the vector at +80 = select(v12 = 0, -(+208) in lane 2,
// splat(+96) > 0) + (+32) * dot3((+224 - +48) * +192, +32) * splat(+96) (vsubfp, vmulfp, vmsum3fp128, vmaddfp as the
// generated code computes them, flush on as the original sets it in the loop). The copy's statements in order on
// locals; registers as it leaves them (r5-r9, v7-v13; with n = 0 r8, r9, v7-v9, v11-v13 and no flush change).
// Declined: over 65536 records, ranges that wrap or cross the physical view, records over the owner's word +8.
namespace n_82855030 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4ParticlesA)) [[unlikely]] return false;
  const uint32_t o = ctx.r3.u32;
  if (!detail::Straight(o + 8u, 4) || !detail::Straight(o + 16u, 4) || !detail::Straight((o + 192u) & ~15u, 48))
    [[unlikely]]
    return false;
  const uint32_t n = pgr4::GetW(base, o + 16);
  const uint32_t recs = pgr4::GetW(base, o + 8);
  if (n > 65536u) [[unlikely]] return false;
  if (n) {
    const uint32_t lo = recs & ~15u, len = 112u * (n - 1u) + 112u + 16u;
    if (!detail::Straight(lo, len) || pgr4::Overlap(lo, len, o + 8u, 4)) [[unlikely]] return false;
  }
  s.Hand(kP4ParticlesA, n);
  using pgr4::LoadPs;
  const simde__m128 v12 = pgr4::Zero();
  const simde__m128 neg = simde_mm_xor_ps(LoadPs(base, o + 208), pgr4::SignMask());
  const simde__m128 v9 = LoadPs(base, o + 224), v8 = LoadPs(base, o + 192);
  const simde__m128 v7 = simde_mm_blend_ps(v12, simde_mm_permute_ps(neg, 228), 4);
  using pgr4::PutPs;
  if (n == 0) {
    ctx.r8.s64 = 192;
    ctx.r9.s64 = 224;
    PutPs(ctx.v7, v7);
    PutPs(ctx.v8, v8);
    PutPs(ctx.v9, v9);
    PutPs(ctx.v11, v7);
    PutPs(ctx.v12, v12);
    PutPs(ctx.v13, v12);
    return true;
  }
  simde__m128 v10{}, v11{}, v13{};
  ctx.fpscr.enableFlushMode();
  uint32_t rec = recs;
  for (uint32_t i = 0; i < n; ++i, rec += 112u) {
    v11 = simde_mm_sub_ps(v9, LoadPs(base, rec + 48));
    simde__m128 v0 = LoadPs(base, rec + 32);
    const uint32_t t = rec + 96u;
    v13 = PGR4_LVLX_SPLAT(t);
    v10 = simde_mm_cmpgt_ps(v13, v12);
    v11 = simde_mm_mul_ps(v11, v8);
    v10 = simde_mm_castsi128_ps(simde_mm_or_si128(
        simde_mm_andnot_si128(simde_mm_castps_si128(v10), simde_mm_castps_si128(v12)),
        simde_mm_and_si128(simde_mm_castps_si128(v10), simde_mm_castps_si128(v7))));
    v11 = simde_mm_dp_ps(v11, v0, 0xEF);
    v0 = simde_mm_mul_ps(v0, v11);
    v0 = simde_mm_mul_ps(v0, v13);
    v0 = simde_mm_add_ps(v10, v0);
    const uint32_t ea = (rec + 80u) & ~15u;
    if (!s.Note(ea, 16)) [[unlikely]] return true;
    pgr4::StorePs(base, ea, v0);
    ::banjo::hot::Card(base, ea, 16);
  }
  ctx.r5.s64 = 48;
  ctx.r6.s64 = 32;
  ctx.r7.s64 = 96;
  ctx.r8.s64 = 80;
  ctx.r9.s64 = int64_t(112) * int64_t(n);
  PutPs(ctx.v7, v7);
  PutPs(ctx.v8, v8);
  PutPs(ctx.v9, v9);
  PutPs(ctx.v10, v10);
  PutPs(ctx.v11, v11);
  PutPs(ctx.v12, v12);
  PutPs(ctx.v13, v13);
  return true;
}

}  // namespace n_82855030

// sub_828550E8 - the integration step of the same records: f1 = the step. The original moves three floats into vectors
// through the stack word r1 - 16 (stfs then lvlx + vspltw: (+32 of the table 0x82C97E48) + 1, f1 * f1, 1 / f1; fadds /
// fmuls / fdivs as the generated code computes them, flush off as the original sets it), then for each of n records
// (n at +16 of r3, the records at the word +8, read again for every record): +16 = the old +0, +0 = +80 * (f1 * f1) +
// (+16 * c - +0 * k) (vmulfp, vnmsubfp, vxor, vmaddfp as the generated code computes them, flush on), +48 = (+0 new -
// +0 old) * (1 / f1). The copy's statements in order on locals; the stack word left as the last stfs left it; registers
// as the copy leaves them (f13, r6-r9, v0, v7-v13; with n = 0 f13, r6-r9, v0, v8-v13). Declined: over 65536 records,
// ranges that wrap or cross the physical view, records over the owner's word +8 or the stack word.
namespace n_828550E8 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4ParticlesB)) [[unlikely]] return false;
  const uint32_t o = ctx.r3.u32, sp = ctx.r1.u32;
  const uint32_t w = sp - 16u;
  if (!detail::Straight(o + 8u, 12) || !detail::Straight(w & ~15u, 16)) [[unlikely]] return false;
  if (pgr4::Overlap(w & ~15u, 16, 0x82C97E60u, 16u)) [[unlikely]] return false;  // the table word's line (+32)
  const uint32_t n = pgr4::GetW(base, o + 16);
  const uint32_t recs = pgr4::GetW(base, o + 8);
  if (n > 65536u) [[unlikely]] return false;
  if (n) {
    const uint32_t lo = recs & ~15u, len = 112u * n + 16u;
    if (!detail::Straight(lo, len) || pgr4::Overlap(lo, len, o + 8u, 4) || pgr4::Overlap(lo, len, w & ~15u, 16))
      [[unlikely]]
      return false;
  }
  s.Hand(kP4ParticlesB, n);
  auto stfs = [&](double v) {
    const float f = float(v);
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    pgr4::PutW(base, w, bits);
  };
  if (!s.Note(w, 4)) [[unlikely]] return true;
  const uint32_t a = 0x82C97E48u;
  ctx.fpscr.disableFlushMode();
  PPCRegister temp{};
  temp.u32 = REX_RO_U32(0x82258A24, 0x3F800000);
  double f0 = double(temp.f32);
  double f13 = double(REX_LOAD_D_F32(a, 32));
  f13 = REX_FADDS(f13, f0);
  stfs(f13);
  const simde__m128 v11 = PGR4_LVLX_SPLAT(w);
  const double f1 = ctx.f1.f64;
  f13 = REX_FMULS_L(f1, f1);
  f0 = REX_FDIVS_L(f0, f1);
  const simde__m128i raw_v0 = PGR4_LVLX(a + 32u);
  const simde__m128 v10 = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(raw_v0, 0xFF));
  stfs(f13);
  const simde__m128i raw_v13 = PGR4_LVLX(w);
  const simde__m128 v9 = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(raw_v13, 0xFF));
  stfs(f0);
  const simde__m128i raw_v12 = PGR4_LVLX(w);
  const simde__m128 v8 = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(raw_v12, 0xFF));
  ctx.f13.f64 = f13;
  ctx.r6.s64 = ctx.r1.s64 + -16;
  ctx.r7.s64 = ctx.r1.s64 + -16;
  using pgr4::PutPs;
  using katamari::PutV;
  if (n == 0) {
    ctx.r8.s64 = ctx.r1.s64 + -16;
    ctx.r9.s64 = 32;
    PutV(ctx.v0, raw_v0);
    PutPs(ctx.v8, v8);
    PutPs(ctx.v9, v9);
    PutPs(ctx.v10, v10);
    PutPs(ctx.v11, v11);
    PutV(ctx.v12, raw_v12);
    PutV(ctx.v13, raw_v13);
    return true;
  }
  const simde__m128 v7 = pgr4::SignMask();
  simde__m128 v0{}, v12{}, v13{};
  uint64_t r8 = 0;
  for (uint32_t i = 0; i < n; ++i) {
    const uint64_t r11 = uint64_t(pgr4::GetW(base, o + 8)) + uint64_t(112) * i;
    r8 = r11 + 16;
    const uint32_t e = uint32_t(r11);
    const simde__m128i raw = simde_mm_loadu_si128((const simde__m128i*)::banjo::hot::Raw(base, e & ~15u));
    v0 = simde_mm_castsi128_ps(katamari::Reverse16(raw));
    v13 = pgr4::LoadPs(base, e + 80u);
    v12 = pgr4::LoadPs(base, uint32_t(r8));
    ctx.fpscr.enableFlushMode();
    v12 = simde_mm_mul_ps(v12, v10);
    if (!s.Note(uint32_t(r8) & ~15u, 16)) [[unlikely]] return true;
    simde_mm_storeu_si128((simde__m128i*)::banjo::hot::Raw(base, uint32_t(r8) & ~15u), raw);
    ::banjo::hot::Card(base, uint32_t(r8) & ~15u, 16);
    v12 = REX_VNMSUBFP(v0, v11, v12);
    v12 = simde_mm_castsi128_ps(simde_mm_xor_si128(simde_mm_castps_si128(v12), simde_mm_castps_si128(v7)));
    v13 = REX_VMADDFP(v13, v9, v12);
    v0 = simde_mm_sub_ps(v13, v0);
    if (!s.Note(e & ~15u, 16)) [[unlikely]] return true;
    pgr4::StorePs(base, e, v13);
    ::banjo::hot::Card(base, e & ~15u, 16);
    v0 = simde_mm_mul_ps(v0, v8);
    if (!s.Note((e + 48u) & ~15u, 16)) [[unlikely]] return true;
    pgr4::StorePs(base, e + 48u, v0);
    ::banjo::hot::Card(base, (e + 48u) & ~15u, 16);
  }
  ctx.r6.s64 = 80;
  ctx.r7.s64 = 48;
  ctx.r8.u64 = r8;
  ctx.r9.s64 = int64_t(112) * int64_t(n);
  PutPs(ctx.v0, v0);
  PutPs(ctx.v7, v7);
  PutPs(ctx.v8, v8);
  PutPs(ctx.v9, v9);
  PutPs(ctx.v10, v10);
  PutPs(ctx.v11, v11);
  PutPs(ctx.v12, v12);
  PutPs(ctx.v13, v13);
  return true;
}

}  // namespace n_828550E8

// sub_826E1EB8 - a 4x4 float product of two matrices at any alignment, stored at any alignment: r3 = destination,
// r4 = the first operand, r5 = the second (each read with lvx / lvsl / vperm, the last line at +63; transposed with
// vmrghw / vmrglw; sixteen vmsum4fp128, simde_mm_dp_ps 0xFF as the generated code computes them, flush on as the
// original sets it; merged with vmrghw; stored with lvsr / vperm and sixteen stvewx). Every load comes before the first
// store, as in the original. The copy's statements in its order on locals (the permutes and lanes through its own
// macros, so every alignment is the original's); registers as it leaves them (r4-r10, v0-v13). Declined: ranges that
// wrap or cross the physical view.
namespace n_826E1EB8 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4MatUnaligned)) [[unlikely]] return false;
  const uint32_t d = ctx.r3.u32, a = ctx.r4.u32, b = ctx.r5.u32;
  if (!detail::Straight(a & ~15u, ((a + 63u) & ~15u) + 16u - (a & ~15u)) ||
      !detail::Straight(b & ~15u, ((b + 63u) & ~15u) + 16u - (b & ~15u)) ||
      !detail::Straight(d & ~3u, ((d + 60u) & ~3u) + 4u - (d & ~3u))) [[unlikely]]
    return false;
  s.Hand(kP4MatUnaligned, 64);
  using vi = simde__m128i;
  auto L = [&](uint32_t x) { return REX_BSWAP128(simde_mm_load_si128((const vi*)REX_RAW_ADDR(x & ~0xFu))); };
  auto P = [](vi x, vi y, vi c) { return rex::ppc::simde_mm_perm_epi8_(x, y, c); };
  using katamari::Dp;
  vi v6 = L(b);
  vi v0 = simde_mm_load_si128((const vi*)&::rex::ppc::VectorShiftTableL[(b & 0xFu) * 16]);
  vi v7 = simde_mm_load_si128((const vi*)&::rex::ppc::VectorShiftTableL[(a & 0xFu) * 16]);
  vi v2 = L(a);
  vi v13 = L(b + 16u);
  vi v12 = L(b + 32u);
  v6 = P(v6, v13, v0);
  vi v11 = L(b + 48u);
  vi v5 = P(v13, v12, v0);
  vi v3 = L(b + 63u);
  vi v4 = P(v12, v11, v0);
  v3 = P(v11, v3, v0);
  vi v10 = L(a + 16u);
  vi v9 = L(a + 32u);
  v0 = P(v2, v10, v7);
  vi v8 = L(a + 48u);
  v13 = P(v10, v9, v7);
  vi v1 = L(a + 63u);
  v12 = P(v9, v8, v7);
  v11 = P(v8, v1, v7);
  v9 = simde_mm_unpackhi_epi32(v4, v6);
  v8 = simde_mm_unpackhi_epi32(v3, v5);
  v7 = simde_mm_unpacklo_epi32(v4, v6);
  v6 = simde_mm_unpacklo_epi32(v3, v5);
  v10 = simde_mm_unpackhi_epi32(v8, v9);
  v9 = simde_mm_unpacklo_epi32(v8, v9);
  v8 = simde_mm_unpackhi_epi32(v6, v7);
  v7 = simde_mm_unpacklo_epi32(v6, v7);
  ctx.fpscr.enableFlushMode();
  v6 = Dp(v0, v10);
  v3 = Dp(v0, v9);
  const vi v31 = Dp(v0, v8);
  v0 = Dp(v0, v7);
  v5 = Dp(v13, v10);
  v2 = Dp(v13, v9);
  const vi v30 = Dp(v13, v7);
  v13 = Dp(v13, v8);
  v4 = Dp(v12, v10);
  v1 = Dp(v12, v9);
  const vi v29 = Dp(v12, v7);
  v10 = Dp(v11, v10);
  v9 = Dp(v11, v9);
  v12 = Dp(v12, v8);
  v7 = Dp(v11, v7);
  v11 = Dp(v11, v8);
  v8 = simde_mm_unpackhi_epi32(v31, v6);
  v0 = simde_mm_unpackhi_epi32(v0, v3);
  v6 = simde_mm_unpackhi_epi32(v30, v2);
  v5 = simde_mm_unpackhi_epi32(v13, v5);
  v13 = simde_mm_unpackhi_epi32(v0, v8);
  v0 = simde_mm_load_si128((const vi*)&::rex::ppc::VectorShiftTableR[(d & 0xFu) * 16]);
  v3 = simde_mm_unpackhi_epi32(v29, v1);
  v13 = REX_VPERM1(v13, v0);
  v4 = simde_mm_unpackhi_epi32(v12, v4);
  v9 = simde_mm_unpackhi_epi32(v7, v9);
  v10 = simde_mm_unpackhi_epi32(v11, v10);
  v12 = simde_mm_unpackhi_epi32(v6, v5);
  v11 = simde_mm_unpackhi_epi32(v3, v4);
  v10 = simde_mm_unpackhi_epi32(v9, v10);
  v12 = REX_VPERM1(v12, v0);
  v11 = REX_VPERM1(v11, v0);
  v0 = REX_VPERM1(v10, v0);
  PPCVRegister q13, q12, q11, q0;
  katamari::PutV(q13, v13);
  katamari::PutV(q12, v12);
  katamari::PutV(q11, v11);
  katamari::PutV(q0, v0);
  const PPCVRegister* const src[4] = {&q13, &q12, &q11, &q0};
  for (uint32_t k = 0; k < 16; ++k) {
    const uint32_t ea = (d + 4u * k) & ~0x3u;
    if (!s.Note(ea, 4)) [[unlikely]] return true;
    pgr4::PutW(base, ea, REX_LANE_U32(*src[k >> 2], 3 - ((ea & 0xF) >> 2)));
    ::banjo::hot::Card(base, ea, 4);
  }
  ctx.r4.s64 = ctx.r3.s64 + 32;
  ctx.r5.s64 = ctx.r3.s64 + 28;
  ctx.r6.s64 = ctx.r3.s64 + 24;
  ctx.r7.s64 = ctx.r3.s64 + 20;
  ctx.r8.s64 = ctx.r3.s64 + 16;
  ctx.r9.s64 = ctx.r3.s64 + 12;
  ctx.r10.s64 = ctx.r3.s64 + 8;
  using katamari::PutV;
  PutV(ctx.v0, v0);
  PutV(ctx.v1, v1);
  PutV(ctx.v2, v2);
  PutV(ctx.v3, v3);
  PutV(ctx.v4, v4);
  PutV(ctx.v5, v5);
  PutV(ctx.v6, v6);
  PutV(ctx.v7, v7);
  PutV(ctx.v8, v8);
  PutV(ctx.v9, v9);
  PutV(ctx.v10, v10);
  PutV(ctx.v11, v11);
  PutV(ctx.v12, v12);
  PutV(ctx.v13, v13);
  return true;
}

}  // namespace n_826E1EB8

namespace pgr4 {
[[gnu::always_inline]] inline simde__m128 F(simde__m128i v) { return simde_mm_castsi128_ps(v); }
[[gnu::always_inline]] inline simde__m128i I(simde__m128 v) { return simde_mm_castps_si128(v); }
// vsel(a, b, m): b where m, a elsewhere (the generated code's or(andnot(m, a), and(m, b))).
[[gnu::always_inline]] inline simde__m128 Sel(simde__m128 a, simde__m128 b, simde__m128 m) {
  return F(simde_mm_or_si128(simde_mm_andnot_si128(I(m), I(a)), simde_mm_and_si128(I(m), I(b))));
}
// lvx at a 16-byte aligned address, through the generated code's own address macro (every alignment and the physical
// view as the copy has them).
#define PGR4_LVX(t) REX_BSWAP128(simde_mm_load_si128((const simde__m128i*)REX_RAW_ADDR((t) & ~0xFu)))
#define PGR4_STVX(t, v)                                                                                             \
  do {                                                                                                              \
    const uint32_t pgr4_ea_ = (t) & ~0xFu;                                                                          \
    if (!s.Note(pgr4_ea_, 16)) [[unlikely]] return true;                                                           \
    ::banjo::hot::Card(base, pgr4_ea_, 16);                                                                         \
    simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(pgr4_ea_), REX_BSWAP128(v));                                  \
  } while (0)
}  // namespace pgr4

// sub_828551B8 - the main thread's distance constraints: r4 passes over the r3 + 248 constraints (12 bytes each at the
// word +240: two 16-bit particle numbers, the rest length, the stiffness; particles 112 bytes each at the word +8, their
// inverse mass at +96). Each constraint moves its two particles' positions along their difference by the stiffness
// times the error over the distance (vrsqrtefp and vrefp with one Newton step each, vmsum3fp128, the selects against
// the two thresholds of 0x8224F350 / 0x8224F360), every position read after the previous constraint's stores, as in
// the original. The copy's statements in its order on locals; every access through the copy's own address macros (no
// range to decline); registers as it leaves them (r4-r9, v0-v13; nothing when r4 is 0).
namespace n_828551B8 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4VecEstimates)) [[unlikely]] return false;
  if (ctx.r4.u32 == 0) return true;
  s.Hand(kP4VecEstimates, ctx.r4.u32);
  using pgr4::F;
  using pgr4::I;
  using pgr4::Sel;
  const uint32_t o = ctx.r3.u32;
  uint64_t passes = ctx.r4.u64;
  const uint32_t lim_hi = uint32_t(int32_t(-2111504384 - 3232)), lim_lo = uint32_t(int32_t(-2111504384 - 3248));
  // The registers the copy leaves; those the loops do not reach keep what they came with.
  PPCRegister r6 = ctx.r6, r7 = ctx.r7, r8 = ctx.r8, r9 = ctx.r9;
  simde__m128i v0 = simde_mm_load_si128((const simde__m128i*)ctx.v0.u8);
  simde__m128i v1 = simde_mm_load_si128((const simde__m128i*)ctx.v1.u8);
  simde__m128i v2 = simde_mm_load_si128((const simde__m128i*)ctx.v2.u8);
  simde__m128i v3 = simde_mm_load_si128((const simde__m128i*)ctx.v3.u8);
  simde__m128i v4 = simde_mm_load_si128((const simde__m128i*)ctx.v4.u8);
  simde__m128i v5 = simde_mm_load_si128((const simde__m128i*)ctx.v5.u8);
  simde__m128i v6 = simde_mm_load_si128((const simde__m128i*)ctx.v6.u8);
  simde__m128i v7 = simde_mm_load_si128((const simde__m128i*)ctx.v7.u8);
  simde__m128i v8 = simde_mm_load_si128((const simde__m128i*)ctx.v8.u8);
  simde__m128i v9 = simde_mm_load_si128((const simde__m128i*)ctx.v9.u8);
  simde__m128i v10 = simde_mm_load_si128((const simde__m128i*)ctx.v10.u8);
  simde__m128i v11 = simde_mm_load_si128((const simde__m128i*)ctx.v11.u8);
  simde__m128i v12 = simde_mm_load_si128((const simde__m128i*)ctx.v12.u8);
  simde__m128i v13 = simde_mm_load_si128((const simde__m128i*)ctx.v13.u8);
  do {
    r8.u64 = pgr4::GetW(base, o + 248);
    if (r8.u32 != 0) {
      v0 = simde_mm_set1_epi32(0x1);
      r7.s64 = 0;
      v13 = simde_mm_set1_epi32(0x0);
      v12 = simde_mm_set1_epi32(int(0xFFFFFFFF));
      v1 = simde_mm_set1_epi32(0x3F000000);
      v6 = simde_mm_set1_epi32(0x3F800000);
      v3 = simde_mm_set1_epi32(0x7FFFFFFF);  // vsrw of all ones by 1
      do {
        const uint64_t r11 = r7.u64 + uint64_t(pgr4::GetW(base, o + 240));
        v9 = PGR4_LVX(lim_hi);
        r9.u64 = pgr4::GetW(base, o + 8);
        v2 = PGR4_LVX(lim_lo);
        r8.s64 = r8.s64 + -1;
        r7.s64 = r7.s64 + 12;
        uint64_t r10 = pgr4::GetH(base, uint32_t(r11));
        const uint32_t t31 = uint32_t(r11) + 4u;
        simde__m128i v31 = simde_mm_shuffle_epi32(PGR4_LVLX(t31), 0xFF);
        r6.u64 = pgr4::GetH(base, uint32_t(r11) + 2u);
        r10 = r10 * 112u;
        r6.u64 = r6.u64 * 112u;
        r10 = r10 + r9.u64;
        r9.u64 = r6.u64 + r9.u64;
        v5 = PGR4_LVX(uint32_t(r10));
        v4 = PGR4_LVX(r9.u32);
        ctx.fpscr.enableFlushMode();
        v8 = I(simde_mm_sub_ps(F(v4), F(v5)));
        const uint32_t t0 = uint32_t(r10) + 96u, t11 = r9.u32 + 96u;
        v0 = PGR4_LVLX(t0);
        v11 = PGR4_LVLX(t11);
        v12 = simde_mm_shuffle_epi32(v0, 0xFF);
        v11 = simde_mm_shuffle_epi32(v11, 0xFF);
        v10 = I(simde_mm_add_ps(F(v12), F(v11)));
        v12 = I(simde_mm_blend_ps(F(v12), simde_mm_permute_ps(F(v13), 228), 1));
        v11 = I(simde_mm_blend_ps(F(v11), simde_mm_permute_ps(F(v13), 228), 1));
        v0 = I(simde_mm_dp_ps(F(v8), F(v8), 0xEF));
        v7 = I(REX_VREFP(F(v10)));
        simde__m128i v29 = v10;
        v10 = simde_mm_and_si128(v10, v3);
        simde__m128i v28 = I(simde_mm_cmpgt_ps(F(v10), F(v9)));
        v10 = I(REX_VRSQRTEFP(F(v0)));
        v2 = I(simde_mm_cmpgt_ps(F(v2), F(v0)));
        v29 = I(REX_VNMSUBFP(F(v7), F(v29), F(v6)));
        const simde__m128i v25 = I(simde_mm_cmpgt_ps(F(v0), F(v9)));
        simde__m128i v30 = I(simde_mm_mul_ps(F(v10), F(v10)));
        v7 = I(REX_VMADDFP(F(v7), F(v29), F(v7)));
        v29 = I(simde_mm_mul_ps(F(v10), F(v1)));
        v2 = simde_mm_and_si128(v25, v2);
        v30 = I(REX_VNMSUBFP(F(v0), F(v30), F(v6)));
        v7 = I(Sel(F(v13), F(v7), F(v28)));
        v10 = I(REX_VMADDFP(F(v30), F(v29), F(v10)));
        const uint32_t t30 = uint32_t(r11) + 8u;
        v30 = simde_mm_shuffle_epi32(PGR4_LVLX(t30), 0xFF);
        v10 = I(Sel(F(v13), F(v10), F(v2)));
        v0 = I(simde_mm_mul_ps(F(v0), F(v10)));
        v2 = I(REX_VREFP(F(v0)));
        v10 = v0;
        v28 = simde_mm_and_si128(v0, v3);
        v31 = I(simde_mm_sub_ps(F(v0), F(v31)));
        v9 = I(simde_mm_cmpgt_ps(F(v28), F(v9)));
        v0 = v2;
        v2 = I(simde_mm_mul_ps(F(v30), F(v31)));
        v10 = I(REX_VNMSUBFP(F(v0), F(v10), F(v6)));
        v0 = I(REX_VMADDFP(F(v0), F(v10), F(v0)));
        v0 = I(Sel(F(v13), F(v0), F(v9)));
        v0 = I(simde_mm_mul_ps(F(v2), F(v0)));
        v0 = I(simde_mm_mul_ps(F(v8), F(v0)));
        v12 = I(simde_mm_mul_ps(F(v0), F(v12)));
        v0 = I(simde_mm_mul_ps(F(v0), F(v11)));
        v12 = I(simde_mm_mul_ps(F(v12), F(v7)));
        v0 = I(simde_mm_mul_ps(F(v0), F(v7)));
        v12 = I(simde_mm_add_ps(F(v5), F(v12)));
        v0 = I(simde_mm_sub_ps(F(v4), F(v0)));
        PGR4_STVX(uint32_t(r10), v12);
        PGR4_STVX(r9.u32, v0);
      } while (r8.u32 != 0);
    }
    passes = passes - 1;
  } while (uint32_t(passes) != 0);
  ctx.r4.s64 = int64_t(-2111504384) + -3248;
  ctx.r5.s64 = 96;
  ctx.r6 = r6;
  ctx.r7 = r7;
  ctx.r8 = r8;
  ctx.r9 = r9;
  using katamari::PutV;
  PutV(ctx.v0, v0);
  PutV(ctx.v1, v1);
  PutV(ctx.v2, v2);
  PutV(ctx.v3, v3);
  PutV(ctx.v4, v4);
  PutV(ctx.v5, v5);
  PutV(ctx.v6, v6);
  PutV(ctx.v7, v7);
  PutV(ctx.v8, v8);
  PutV(ctx.v9, v9);
  PutV(ctx.v10, v10);
  PutV(ctx.v11, v11);
  PutV(ctx.v12, v12);
  PutV(ctx.v13, v13);
  return true;
}

}  // namespace n_828551B8

// n_823C64A0: left out, its code is the game's own (recompiled) with edits; natives.csv says what it does.

// sub_827E3AC0 - 256 floats: r3[i] = r4[i] + s * r5[i], s the float at r6 (lvlx + vspltw), vmaddfp as the generated
// code computes it (flush on as the original sets it). When r3 is neither source the original first clears the eight
// 32-byte lines at (r3 + 128 k) & ~31 (dcbz), so with r3 16 bytes past a line the 16 bytes below it end cleared; then
// four 256-byte rounds, each loading all its sources before its stores (in place, element by element). Here: those 16
// bytes, then the 64 vectors and one card pass. Registers as the copy leaves them (r3-r5 1024 further, r6-r9 its last
// offsets, v0 = s, v1-v13 the last round's results as it holds them). Declined: an address not 16-byte aligned, ranges
// that wrap or cross the physical view, a source that overlaps the destination without being it, s inside what is
// written (the original reads it after its clears).
namespace n_827E3AC0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4VecMadd1K)) [[unlikely]] return false;
  const uint32_t d = ctx.r3.u32, a = ctx.r4.u32, b = ctx.r5.u32, sv = ctx.r6.u32;
  if (((d | a | b) & 15u) != 0) [[unlikely]] return false;
  const bool clear = a != d && b != d;
  const uint32_t w0 = clear ? (d & ~31u) : d, wlen = d + 1024u - w0;
  if (!detail::Straight(w0, wlen) || !detail::Straight(a, 1024) || !detail::Straight(b, 1024)) [[unlikely]]
    return false;
  if ((a != d && pgr4::Overlap(w0, wlen, a, 1024)) || (b != d && pgr4::Overlap(w0, wlen, b, 1024)) ||
      pgr4::Overlap(w0, wlen, sv & ~15u, 16)) [[unlikely]]
    return false;
  s.Hand(kP4VecMadd1K, 1024);
  if (!s.Note(w0, wlen)) [[unlikely]] return true;
  if (w0 != d) std::memset(::banjo::hot::Raw(base, w0), 0, d - w0);
  const simde__m128 sp = PGR4_LVLX_SPLAT(sv);
  ctx.fpscr.enableFlushMode();
  const uint8_t* const pa = ::banjo::hot::Raw(base, a);
  const uint8_t* const pb = ::banjo::hot::Raw(base, b);
  uint8_t* const pd = ::banjo::hot::Raw(base, d);
  simde__m128 last[16];
  for (uint32_t round = 0; round < 4; ++round) {
    simde__m128 r[16];
    for (uint32_t j = 0; j < 16; ++j) {
      const uint32_t off = round * 256u + j * 16u;
      const simde__m128 va = simde_mm_castsi128_ps(katamari::LoadV(pa + off));
      const simde__m128 vb = simde_mm_castsi128_ps(katamari::LoadV(pb + off));
      r[j] = REX_VMADDFP(sp, vb, va);
    }
    for (uint32_t j = 0; j < 16; ++j) katamari::StoreV(pd + round * 256u + j * 16u, simde_mm_castps_si128(r[j]));
    if (round == 3)
      for (uint32_t j = 0; j < 16; ++j) last[j] = r[j];
  }
  ::banjo::hot::Card(base, w0, wlen);
  ctx.r3.s64 = ctx.r3.s64 + 1024;
  ctx.r4.s64 = ctx.r4.s64 + 1024;
  ctx.r5.s64 = ctx.r5.s64 + 1024;
  ctx.r6.s64 = 160;
  ctx.r7.s64 = 176;
  ctx.r8.s64 = 192;
  ctx.r9.s64 = 208;
  using pgr4::PutPs;
  // The copy's registers after its last round: v1 = +208, v2 = +176, v3 = +160, v4 = +144, v5 = +128, v6 = +112,
  // v7 = +96, v8 = +80, v9 = +64, v10 = +48, v11 = +32, v12 = +224, v13 = +192 (v15 / v16 / v31 its locals).
  PutPs(ctx.v0, sp);
  PutPs(ctx.v1, last[13]);
  PutPs(ctx.v2, last[11]);
  PutPs(ctx.v3, last[10]);
  PutPs(ctx.v4, last[9]);
  PutPs(ctx.v5, last[8]);
  PutPs(ctx.v6, last[7]);
  PutPs(ctx.v7, last[6]);
  PutPs(ctx.v8, last[5]);
  PutPs(ctx.v9, last[4]);
  PutPs(ctx.v10, last[3]);
  PutPs(ctx.v11, last[2]);
  PutPs(ctx.v12, last[14]);
  PutPs(ctx.v13, last[12]);
  return true;
}

}  // namespace n_827E3AC0

// sub_827E3878 - 256 floats: r3[i] = r4[i] + r5[i] (vaddfp, flush on as the original sets it), the same frame as
// sub_827E3AC0 above: the eight dcbz when r3 is neither source (the 16 bytes below a destination 16 bytes past a line
// end cleared), four rounds that load their sources before their stores. Registers as the copy leaves them (r3-r5 1024
// further, r6-r10 its last offsets, v0-v13 the last round's first fourteen results as it holds them: v0 = +0,
// v13 = +16, v12 = +32 ... v1 = +208). Declined as sub_827E3AC0.
namespace n_827E3878 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4VecAdd1K)) [[unlikely]] return false;
  const uint32_t d = ctx.r3.u32, a = ctx.r4.u32, b = ctx.r5.u32;
  if (((d | a | b) & 15u) != 0) [[unlikely]] return false;
  const bool clear = a != d && b != d;
  const uint32_t w0 = clear ? (d & ~31u) : d, wlen = d + 1024u - w0;
  if (!detail::Straight(w0, wlen) || !detail::Straight(a, 1024) || !detail::Straight(b, 1024)) [[unlikely]]
    return false;
  if ((a != d && pgr4::Overlap(w0, wlen, a, 1024)) || (b != d && pgr4::Overlap(w0, wlen, b, 1024))) [[unlikely]]
    return false;
  s.Hand(kP4VecAdd1K, 1024);
  if (!s.Note(w0, wlen)) [[unlikely]] return true;
  if (w0 != d) std::memset(::banjo::hot::Raw(base, w0), 0, d - w0);
  ctx.fpscr.enableFlushMode();
  const uint8_t* const pa = ::banjo::hot::Raw(base, a);
  const uint8_t* const pb = ::banjo::hot::Raw(base, b);
  uint8_t* const pd = ::banjo::hot::Raw(base, d);
  simde__m128 last[16];
  for (uint32_t round = 0; round < 4; ++round) {
    simde__m128 r[16];
    for (uint32_t j = 0; j < 16; ++j) {
      const uint32_t off = round * 256u + j * 16u;
      r[j] = simde_mm_add_ps(simde_mm_castsi128_ps(katamari::LoadV(pa + off)),
                             simde_mm_castsi128_ps(katamari::LoadV(pb + off)));
    }
    for (uint32_t j = 0; j < 16; ++j) katamari::StoreV(pd + round * 256u + j * 16u, simde_mm_castps_si128(r[j]));
    if (round == 3)
      for (uint32_t j = 0; j < 16; ++j) last[j] = r[j];
  }
  ::banjo::hot::Card(base, w0, wlen);
  ctx.r3.s64 = ctx.r3.s64 + 1024;
  ctx.r4.s64 = ctx.r4.s64 + 1024;
  ctx.r5.s64 = ctx.r5.s64 + 1024;
  ctx.r6.s64 = 160;
  ctx.r7.s64 = 176;
  ctx.r8.s64 = 192;
  ctx.r9.s64 = 208;
  ctx.r10.s64 = 224;
  using pgr4::PutPs;
  PutPs(ctx.v0, last[0]);
  PutPs(ctx.v13, last[1]);
  PutPs(ctx.v12, last[2]);
  PutPs(ctx.v11, last[3]);
  PutPs(ctx.v10, last[4]);
  PutPs(ctx.v9, last[5]);
  PutPs(ctx.v8, last[6]);
  PutPs(ctx.v7, last[7]);
  PutPs(ctx.v6, last[8]);
  PutPs(ctx.v5, last[9]);
  PutPs(ctx.v4, last[10]);
  PutPs(ctx.v3, last[11]);
  PutPs(ctx.v2, last[12]);
  PutPs(ctx.v1, last[13]);
  return true;
}

}  // namespace n_827E3878

// sub_826C9908 / sub_826C99F0 - Project Gotham Racing 4's Direct3D shader float-constant writers: the same shape as
// banjo-nx's (constants::Upload above: r3 = device, r4 = first constant, r5 = source at any alignment, r6 = count, r7
// = dirty bits; destination ((r3 + (r4 + 120 or 376) * 16) & ~15), dirty mask at r3 + 0 or + 8; four vectors a turn,
// then one at a time; then ld / or / std). This compile saves r31 at r1 - 8 first (its local: eight zero bytes), made
// here with the copy's own macro (REX_DEAD_SAVE, which the build may elide in both). The registers the original leaves
// are not reproduced (banjo-nx's natives of the same routines: r4-r6, r8-r10, v0, v7-v13 are scratch the callers do not
// read; hand.txt leaves them out of exact=, so the guard does not compare them). Declined as constants::Upload.
namespace n_826C9908 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4Constants)) [[unlikely]] return false;
  REX_DEAD_SAVE(BANJO_HOT_STORE_D_U64(ctx.r1.u32, -8, uint64_t(0)));
  return constants::Upload(ctx, base, s, 120, 0);
}

}  // namespace n_826C9908

namespace n_826C99F0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4Constants)) [[unlikely]] return false;
  REX_DEAD_SAVE(BANJO_HOT_STORE_D_U64(ctx.r1.u32, -8, uint64_t(0)));
  return constants::Upload(ctx, base, s, 376, 8);
}

}  // namespace n_826C99F0

// ---- pgr4-nx: the user's ten more (2026-12-04, "after you finish the first 15 natives please write another 10") ----

// sub_826E2048 - transposes a 4x4 matrix at any alignment into another at any alignment: r3 = destination, r4 = source
// (lvx / lvsl / vperm reads with the last line at +63; vmrghw / vmrglw; lvsr / vperm and sixteen stvewx stores, all
// loads before the first store). The copy's statements in its order on locals; registers as it leaves them (r4-r10 its
// last store addresses, v0, v7, v9-v13). Declined: ranges that wrap or cross the physical view.
namespace n_826E2048 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4Transpose)) [[unlikely]] return false;
  const uint32_t d = ctx.r3.u32, a = ctx.r4.u32;
  if (!detail::Straight(a & ~15u, ((a + 63u) & ~15u) + 16u - (a & ~15u)) ||
      !detail::Straight(d & ~3u, ((d + 60u) & ~3u) + 4u - (d & ~3u))) [[unlikely]]
    return false;
  s.Hand(kP4Transpose, 64);
  using vi = simde__m128i;
  auto L = [&](uint32_t x) { return REX_BSWAP128(simde_mm_load_si128((const vi*)REX_RAW_ADDR(x & ~0xFu))); };
  auto P = [](vi x, vi y, vi c) { return rex::ppc::simde_mm_perm_epi8_(x, y, c); };
  vi v10 = L(a);
  vi v0 = simde_mm_load_si128((const vi*)&::rex::ppc::VectorShiftTableL[(a & 0xFu) * 16]);
  const vi v7 = simde_mm_load_si128((const vi*)&::rex::ppc::VectorShiftTableR[(d & 0xFu) * 16]);
  vi v13 = L(a + 16u);
  vi v12 = L(a + 32u);
  v10 = P(v10, v13, v0);
  vi v11 = L(a + 48u);
  v13 = P(v13, v12, v0);
  vi v9 = L(a + 63u);
  v12 = P(v12, v11, v0);
  v0 = P(v11, v9, v0);
  v11 = simde_mm_unpackhi_epi32(v12, v10);
  v12 = simde_mm_unpacklo_epi32(v12, v10);
  v10 = simde_mm_unpackhi_epi32(v0, v13);
  v0 = simde_mm_unpacklo_epi32(v0, v13);
  v13 = simde_mm_unpackhi_epi32(v10, v11);
  v11 = simde_mm_unpacklo_epi32(v10, v11);
  v9 = simde_mm_unpacklo_epi32(v0, v12);
  v10 = simde_mm_unpackhi_epi32(v0, v12);
  v0 = REX_VPERM1(v13, v7);
  v13 = REX_VPERM1(v11, v7);
  v11 = REX_VPERM1(v9, v7);
  v12 = REX_VPERM1(v10, v7);
  PPCVRegister q0, q13, q12, q11;
  katamari::PutV(q0, v0);
  katamari::PutV(q13, v13);
  katamari::PutV(q12, v12);
  katamari::PutV(q11, v11);
  const PPCVRegister* const src[4] = {&q0, &q13, &q12, &q11};
  for (uint32_t k = 0; k < 16; ++k) {
    const uint32_t ea = (d + 4u * k) & ~0x3u;
    if (!s.Note(ea, 4)) [[unlikely]] return true;
    pgr4::PutW(base, ea, REX_LANE_U32(*src[k >> 2], 3 - ((ea & 0xF) >> 2)));
    ::banjo::hot::Card(base, ea, 4);
  }
  ctx.r4.s64 = ctx.r3.s64 + 60;
  ctx.r5.s64 = ctx.r3.s64 + 56;
  ctx.r6.s64 = ctx.r3.s64 + 32;
  ctx.r7.s64 = ctx.r3.s64 + 52;
  ctx.r8.s64 = ctx.r3.s64 + 36;
  ctx.r9.s64 = ctx.r3.s64 + 40;
  ctx.r10.s64 = ctx.r3.s64 + 44;
  using katamari::PutV;
  PutV(ctx.v0, v0);
  PutV(ctx.v7, v7);
  PutV(ctx.v9, v9);
  PutV(ctx.v10, v10);
  PutV(ctx.v11, v11);
  PutV(ctx.v12, v12);
  PutV(ctx.v13, v13);
  return true;
}

}  // namespace n_826E2048

// sub_82817EA0 - a one-pole audio filter over r4 floats at r6, in place: y = (x + x_prev) * f1 + y_prev * f2 (fadds,
// fmuls, fmadds as the generated code computes them, flush off as the original sets it), the state (x_prev at r5 + 4,
// y_prev at r5 + 8) read first; four samples a turn while four remain, then one at a time; then the sample at r6 + 4 r4
// gets one more step and the state and that result are stored at r5 + 8 / + 4 / + 0. Every load before the store that
// replaces it, as in the original. Registers as the copy leaves them (f10-f13, r9; f10 / f11 only where its loops
// reach them). Declined: counts over 2^20 or below 0, ranges that wrap or cross the physical view, a state that
// overlaps the samples.
namespace n_82817EA0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4Filter)) [[unlikely]] return false;
  const int32_t n = ctx.r4.s32;
  const uint32_t st = ctx.r5.u32, x = ctx.r6.u32;
  if (n < 0 || n > (1 << 20)) [[unlikely]] return false;
  const uint32_t xlen = uint32_t(n) * 4u + 4u;
  if (!detail::Straight(x, xlen) || !detail::Straight(st, 12) || pgr4::Overlap(x, xlen, st, 12)) [[unlikely]]
    return false;
  s.Hand(kP4Filter, uint32_t(n));
  if (!s.Note(x, xlen) || !s.Note(st, 12)) [[unlikely]] return true;
  auto ld = [&](uint32_t a) {
    const uint32_t w = pgr4::GetW(base, a);
    float f;
    std::memcpy(&f, &w, 4);
    return double(f);
  };
  auto stf = [&](uint32_t a, double v) {
    const float f = float(v);
    uint32_t w;
    std::memcpy(&w, &f, 4);
    pgr4::PutW(base, a, w);
  };
  const double f1 = ctx.f1.f64, f2 = ctx.f2.f64;
  double f10 = ctx.f10.f64, f11 = ctx.f11.f64, f12, f13;
  ctx.fpscr.disableFlushMode();
  double f0 = ld(st + 4);
  uint64_t r9 = 0;
  f13 = ld(st + 8);
  if (n >= 4) {
    uint32_t turns = ((uint32_t(n) - 4u) >> 2) + 1u;
    r9 = uint32_t(turns << 2);
    uint32_t p = x + 8u;
    do {
      f12 = ld(p - 8);
      f13 = REX_FMULS_L(f13, f2);
      f11 = REX_FADDS(f12, f0);
      f0 = ld(p - 4);
      f13 = REX_FMADDS(f11, f1, f13);
      stf(p - 8, f13);
      f11 = REX_FADDS(f0, f12);
      f12 = ld(p);
      f10 = REX_FMULS_L(f13, f2);
      f13 = REX_FMADDS(f11, f1, f10);
      stf(p - 4, f13);
      f11 = REX_FADDS(f12, f0);
      f0 = ld(p + 4);
      f12 = REX_FADDS(f0, f12);
      f10 = REX_FMULS_L(f13, f2);
      f13 = REX_FMADDS(f11, f1, f10);
      stf(p, f13);
      f11 = REX_FMULS_L(f13, f2);
      f13 = REX_FMADDS(f12, f1, f11);
      stf(p + 4, f13);
      p += 16u;
    } while (--turns != 0);
  }
  if (uint32_t(r9) < uint32_t(n)) {
    uint32_t p = uint32_t(uint32_t(r9) << 2) + x;
    uint32_t left = uint32_t(n) - uint32_t(r9);
    do {
      f12 = ld(p);
      f13 = REX_FMULS_L(f13, f2);
      f11 = REX_FADDS(f12, f0);
      f0 = f12;
      f13 = REX_FMADDS(f11, f1, f13);
      stf(p, f13);
      p += 4u;
    } while (--left != 0);
  }
  const uint32_t last = uint32_t(uint32_t(n) << 2) + x;
  f12 = REX_FMULS_L(f13, f2);
  stf(st + 8, f13);
  stf(st + 4, f0);
  f13 = ld(last);
  f0 = REX_FADDS(f13, f0);
  f0 = REX_FMADDS(f0, f1, f12);
  stf(last, f0);
  stf(st, f0);
  ::banjo::hot::Card(base, x, xlen);
  ::banjo::hot::Card(base, st, 12);
  ctx.f10.f64 = f10;
  ctx.f11.f64 = f11;
  ctx.f12.f64 = f12;
  ctx.f13.f64 = f13;
  ctx.r9.u64 = r9;
  return true;
}

}  // namespace n_82817EA0

// sub_828CCA40 - a red-black tree iterator's step to the next node (r3 = the iterator: +0 the tree, +4 the node; a
// node's +0 left, +4 parent, +8 right, its byte +49 nonzero for the sentinel): into the right subtree's leftmost node,
// or up while the node is its parent's right child. The same loads, compares and stores (the iterator's node word at
// each step up, as the original). Registers as the copy leaves them (r9, r10). Declined (the copy traps): an iterator
// with no tree, or already at the sentinel.
namespace n_828CCA40 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4TreeNext)) [[unlikely]] return false;
  const uint32_t it = ctx.r3.u32;
  if (REX_LOAD_D_U32(it, 0) == 0) [[unlikely]] return false;
  uint32_t r11 = REX_LOAD_D_U32(it, 4);
  if (REX_LOAD_D_U8(r11, 49) != 0) [[unlikely]] return false;
  s.Hand(kP4TreeNext, 0);
  PPCRegister r9 = ctx.r9, r10 = ctx.r10;
  r10.u64 = REX_LOAD_D_U32(r11, 8);
  r9.u64 = REX_LOAD_D_U8(r10.u32, 49);
  if (r9.u32 == 0) {
    r11 = REX_LOAD_D_U32(r10.u32, 0);
    r9.u64 = REX_LOAD_D_U8(r11, 49);
    while (r9.u32 == 0) {
      r10.u64 = r11;
      r11 = REX_LOAD_D_U32(r10.u32, 0);
      r9.u64 = REX_LOAD_D_U8(r11, 49);
    }
    BANJO_HOT_STORE_D_U32_C(it, 4, r10.u32);
    if (s.Stopped()) [[unlikely]] return true;
  } else {
    r11 = REX_LOAD_D_U32(r11, 4);
    r10.u64 = REX_LOAD_D_U8(r11, 49);
    while (r10.u32 == 0) {
      r10.u64 = REX_LOAD_D_U32(it, 4);
      r9.u64 = REX_LOAD_D_U32(r11, 8);
      if (r10.u32 != r9.u32) break;
      BANJO_HOT_STORE_D_U32_C(it, 4, r11);
      if (s.Stopped()) [[unlikely]] return true;
      r11 = REX_LOAD_D_U32(r11, 4);
      r10.u64 = REX_LOAD_D_U8(r11, 49);
    }
    BANJO_HOT_STORE_D_U32_C(it, 4, r11);
    if (s.Stopped()) [[unlikely]] return true;
  }
  ctx.r9 = r9;
  ctx.r10 = r10;
  return true;
}

}  // namespace n_828CCA40

// sub_822C31D0 - copies a 4x4 float matrix (r4) to r3 with its w column made (0, 0, 0, 1): the first three rows'
// words through vector lanes (lvx, vspltw) that the original stores to six 16-byte stack slots below r1 and reads back
// as single floats (lfs / stfs: a signalling NaN quieted), the last row word by word, the 0 and the 1 from the image's
// constants (0x82258A0C / 0x82258A24, through the copy's own read-only macro). Here: the same words without the stack
// round trips, the six stack slots written with what the original leaves in them, the same quieting. Registers as the
// copy leaves them (f12, f13, r9, r10, v0, v9-v13). Declined: ranges that wrap or cross the physical view, and a
// destination over the source or the stack slots, or the source over the slots (the original interleaves them).
namespace n_822C31D0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4MatConvert)) [[unlikely]] return false;
  const uint32_t d = ctx.r3.u32, a = ctx.r4.u32, sp = ctx.r1.u32;
  const uint32_t alo = a & ~15u, ahi = ((a + 56u) & ~15u) + 16u, slo = (sp - 96u) & ~15u, shi = ((sp - 16u) & ~15u) + 16u;
  if (!detail::Straight(alo, ahi - alo) || !detail::Straight(d, 64) || !detail::Straight(slo, shi - slo)) [[unlikely]]
    return false;
  if (pgr4::Overlap(d, 64, alo, ahi - alo) || pgr4::Overlap(d, 64, slo, shi - slo) ||
      pgr4::Overlap(alo, ahi - alo, slo, shi - slo)) [[unlikely]]
    return false;
  s.Hand(kP4MatConvert, 64);
  using vi = simde__m128i;
  const vi row0 = PGR4_LVX(a), row1 = PGR4_LVX(a + 16u), row2 = PGR4_LVX(a + 32u);
  const vi r0y = simde_mm_shuffle_epi32(row0, 0x55), r0z = simde_mm_shuffle_epi32(row0, 0xAA),
           r0w = simde_mm_shuffle_epi32(row0, 0xFF);
  const vi r1y = simde_mm_shuffle_epi32(row1, 0x55), r1z = simde_mm_shuffle_epi32(row1, 0xAA),
           r1w = simde_mm_shuffle_epi32(row1, 0xFF);
  const vi r2y = simde_mm_shuffle_epi32(row2, 0x55), r2z = simde_mm_shuffle_epi32(row2, 0xAA),
           r2w = simde_mm_shuffle_epi32(row2, 0xFF);
  auto lane = [](vi v) { return uint32_t(simde_mm_cvtsi128_si32(v)); };  // every lane of a splat is the same word
  const uint32_t c0 = REX_RO_CFG_U32(0x82258A0C, 0x0u, REX_LOAD_D_U32(uint32_t(int32_t(-2111438848)), -30196));
  const uint32_t c1 = REX_RO_CFG_U32(0x82258A24, 0x3F800000u, REX_LOAD_D_U32(uint32_t(int32_t(-2111438848)), -30172));
  using rex::ppc::QuietSingleBits;
  const uint32_t words[16] = {QuietSingleBits(lane(r0w)), QuietSingleBits(lane(r0z)), QuietSingleBits(lane(r0y)),
                              QuietSingleBits(c0),        QuietSingleBits(lane(r1w)), QuietSingleBits(lane(r1z)),
                              QuietSingleBits(lane(r1y)), QuietSingleBits(c0),        QuietSingleBits(lane(r2w)),
                              QuietSingleBits(lane(r2z)), QuietSingleBits(lane(r2y)), QuietSingleBits(c0),
                              QuietSingleBits(REX_LOAD_D_U32(a, 48)), QuietSingleBits(REX_LOAD_D_U32(a, 52)),
                              QuietSingleBits(REX_LOAD_D_U32(a, 56)), QuietSingleBits(c1)};
  const uint32_t fb12 = lane(r0w), fb13 = lane(r0z);
  if (!s.Note(d, 64) || !s.Note(slo, shi - slo)) [[unlikely]] return true;
  for (uint32_t k = 0; k < 16; ++k) pgr4::PutW(base, d + 4u * k, words[k]);
  ::banjo::hot::Card(base, d, 64);
  auto slot = [&](uint32_t off, vi v) {
    simde_mm_store_si128((vi*)REX_RAW_ADDR((sp - off) & ~0xFu), REX_BSWAP128(v));
  };
  slot(96, r2w);
  slot(80, r1z);
  slot(64, r1w);
  slot(48, r1y);
  slot(32, r2y);
  slot(16, r2z);
  ctx.f12.f64 = rex::ppc::SingleToDoublePure(fb12);
  ctx.f13.f64 = rex::ppc::SingleToDoublePure(fb13);
  ctx.r9.s64 = -2111438848;
  ctx.r10.s64 = ctx.r4.s64 + 32;
  using katamari::PutV;
  PutV(ctx.v0, r1w);
  PutV(ctx.v9, r1z);
  PutV(ctx.v10, r2z);
  PutV(ctx.v11, r2y);
  PutV(ctx.v12, r2w);
  PutV(ctx.v13, row1);
  return true;
}

}  // namespace n_822C31D0

// sub_82343198 - sets a texture stage's filter: r3 = the device, r4 = the stage, r5 = the mode (5: the stage's own
// default from its +756). Nothing when the stage's +752 holds the mode already; else the fetch constant's 3-bit field
// (bits 10-12 of the word ((r4 + 48) * 24) of the constants at the device's +2008) gets {0, 2, 1, 6}[mode] (above 3:
// 0x7FFFFFFF's bits), the constant's dirty bit (0x8000000000000000 >> (r4 + 32)) is set in the doubleword +24, and +752
// takes the mode. The same loads and stores (the jump table's word is a load the native leaves out: no state). The
// registers as the copy leaves them (r6-r10; r7 alone when nothing changes).
namespace n_82343198 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4Sampler)) [[unlikely]] return false;
  s.Hand(kP4Sampler, 0);
  PPCRegister r4 = ctx.r4, r5 = ctx.r5, r6{}, r7{}, r8{}, r9{}, r10{}, r11{};
  const PPCRegister r3 = ctx.r3;
  if (r5.s32 == 5) {
    r11.u64 = uint32_t(r4.u32 << 3);
    r11.u64 = r4.u64 + r11.u64;
    r11.u64 = uint32_t(r11.u32 << 3);
    r11.u64 = r11.u64 + r3.u64;
    r5.u64 = REX_LOAD_D_U32(r11.u32, 756);
  }
  r11.u64 = uint32_t(r4.u32 << 3);
  r11.u64 = r4.u64 + r11.u64;
  r11.u64 = uint32_t(r11.u32 << 3);
  r7.u64 = r11.u64 + r3.u64;
  r11.u64 = REX_LOAD_D_U32(r7.u32, 752);
  if (r5.s32 == r11.s32) {
    ctx.r7 = r7;
    return true;
  }
  if (r5.u32 > 3) {
    r8.s64 = 2147418112;
    r8.u64 = r8.u64 | 65535;
  } else {
    static constexpr int64_t kField[4] = {0, 2, 1, 6};
    r8.s64 = kField[r5.u32];
  }
  r9.s64 = r4.s64 + 32;
  r11.u64 = REX_LOAD_D_U32(r3.u32, 2008);
  r6.s64 = 1;
  r9.u64 = r9.u64 & 0xFFFFFFFF;
  r6.u64 = __builtin_rotateleft64(r6.u64, 63);
  r10.s64 = r4.s64 + 48;
  r6.u64 = r9.u8 & 0x40 ? 0 : (r6.u64 >> (r9.u8 & 0x7F));
  r9.u64 = uint32_t(r10.u32 << 1);
  r10.u64 = r10.u64 + r9.u64;
  r10.u64 = uint32_t(r10.u32 << 3);
  r9.u64 = REX_LOAD_U32(r10.u32 + r11.u32);
  r9.u64 = (uint32_t(r8.u32 << 10) & 0x1C00u) | (r9.u64 & 0xFFFFFFFFFFFFE3FFull);
  BANJO_HOT_STORE_U32_C(r10.u32 + r11.u32, r9.u32);
  r10.u64 = REX_LOAD_D_U64(r11.u32, 24);
  r10.u64 = r6.u64 | r10.u64;
  BANJO_HOT_STORE_D_U64_C(r11.u32, 24, r10.u64);
  BANJO_HOT_STORE_D_U32_C(r7.u32, 752, r5.u32);
  if (s.Stopped()) [[unlikely]] return true;
  ctx.r6 = r6;
  ctx.r7 = r7;
  ctx.r8 = r8;
  ctx.r9 = r9;
  ctx.r10 = r10;
  return true;
}

}  // namespace n_82343198

// n_824B1BC8: left out, its code is the game's own (recompiled) with edits; natives.csv says what it does.

// sub_82343348 - sub_82343198's sibling for the stage's other filter: the default from +772, the current mode at
// +768, the fetch constant's field in bits 16-18. The same statements with those offsets; registers as the copy leaves
// them (r5-r10; r5 and r7 when nothing changes).
namespace n_82343348 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4Sampler)) [[unlikely]] return false;
  s.Hand(kP4Sampler, 1);
  PPCRegister r4 = ctx.r4, r5 = ctx.r5, r6{}, r7{}, r8{}, r9{}, r10{}, r11{};
  const PPCRegister r3 = ctx.r3;
  if (r5.s32 == 5) {
    r11.u64 = uint32_t(r4.u32 << 3);
    r11.u64 = r4.u64 + r11.u64;
    r11.u64 = uint32_t(r11.u32 << 3);
    r11.u64 = r11.u64 + r3.u64;
    r5.u64 = REX_LOAD_D_U32(r11.u32, 772);
  }
  r11.u64 = uint32_t(r4.u32 << 3);
  r11.u64 = r4.u64 + r11.u64;
  r11.u64 = uint32_t(r11.u32 << 3);
  r7.u64 = r11.u64 + r3.u64;
  r11.u64 = REX_LOAD_D_U32(r7.u32, 768);
  if (r5.s32 == r11.s32) {
    ctx.r5 = r5;
    ctx.r7 = r7;
    return true;
  }
  if (r5.u32 > 3) {
    r8.s64 = 2147418112;
    r8.u64 = r8.u64 | 65535;
  } else {
    static constexpr int64_t kField[4] = {0, 2, 1, 6};
    r8.s64 = kField[r5.u32];
  }
  r9.s64 = r4.s64 + 32;
  r11.u64 = REX_LOAD_D_U32(r3.u32, 2008);
  r6.s64 = 1;
  r9.u64 = r9.u64 & 0xFFFFFFFF;
  r6.u64 = __builtin_rotateleft64(r6.u64, 63);
  r10.s64 = r4.s64 + 48;
  r6.u64 = r9.u8 & 0x40 ? 0 : (r6.u64 >> (r9.u8 & 0x7F));
  r9.u64 = uint32_t(r10.u32 << 1);
  r10.u64 = r10.u64 + r9.u64;
  r10.u64 = uint32_t(r10.u32 << 3);
  r9.u64 = REX_LOAD_U32(r10.u32 + r11.u32);
  r9.u64 = (uint32_t(r8.u32 << 16) & 0x70000u) | (r9.u64 & 0xFFFFFFFFFFF8FFFFull);
  BANJO_HOT_STORE_U32_C(r10.u32 + r11.u32, r9.u32);
  r10.u64 = REX_LOAD_D_U64(r11.u32, 24);
  r10.u64 = r6.u64 | r10.u64;
  BANJO_HOT_STORE_D_U64_C(r11.u32, 24, r10.u64);
  BANJO_HOT_STORE_D_U32_C(r7.u32, 768, r5.u32);
  if (s.Stopped()) [[unlikely]] return true;
  ctx.r5 = r5;
  ctx.r6 = r6;
  ctx.r7 = r7;
  ctx.r8 = r8;
  ctx.r9 = r9;
  ctx.r10 = r10;
  return true;
}

}  // namespace n_82343348

// sub_826A50F0 - the game's VMX memset: r3 = destination, the low byte of r4 the value (rebuilt from its two nibbles
// with lvsl / vslb / vperm for the vector path), r5 = count (its 32-bit part). Under 16 bytes, byte stores; else
// stvlx to 16-byte alignment, 16-byte stores to 128, then 128-byte lines (dcbz128 alone for a zero value; dcbz128 four
// lines ahead and eight 16-byte stores otherwise), 16-byte stores and a closing stvrx: every store inside [r3, r3 +
// r5), every byte the value. Here: one fill and one card pass, as banjo-nx's memset native (n_82C116F0 above). The
// registers it leaves (r4-r10, v0, v12, v13) are C runtime scratch the callers do not read: not reproduced (hand.txt
// leaves them out of exact=, as banjo-nx's memset). Declined: a count with its upper half set, over 64 MB, a range that
// wraps or crosses the physical view.
namespace n_826A50F0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4Memset)) [[unlikely]] return false;
  if (ctx.r5.u64 >> 32) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, n = ctx.r5.u32;
  if (n > (64u << 20)) [[unlikely]] return false;
  s.Hand(kP4Memset, n);
  if (n == 0) return true;
  if (!detail::Straight(dst, n)) [[unlikely]] return false;
  if (!s.Note(dst, n)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, n);
  uint8_t* const d = ::banjo::hot::Raw(base, dst);
  if (n <= 64)
    detail::FillSmall(d, ctx.r4.u8, n);
  else
    std::memset(d, int(ctx.r4.u8), n);
  return true;
}

}  // namespace n_826A50F0

// n_822BFEA8: left out, its code is the game's own (recompiled) with edits; natives.csv says what it does.

// sub_822C18E0 - builds the six frustum planes of a 4x4 matrix (r4) at r3: plane words from sums and differences of
// its columns (fadds / fsubs as the generated code computes them, each with its operands in the original's order, flush
// off as the original sets it; the near plane's three words copied through lfs / stfs, a signalling NaN quieted), then
// each plane's xyz normalised in place (vmsum3fp128, vrsqrtefp with one Newton step, flush on; a zero length keeps the
// plane as it is). Registers as the copy leaves them (f13, r10, v0, v7-v13). Declined: ranges that wrap or cross the
// physical view, a destination over the matrix (the original reads the matrix between its stores).
namespace n_822C18E0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4FrustumBuild)) [[unlikely]] return false;
  const uint32_t d = ctx.r3.u32, m = ctx.r4.u32;
  if (!detail::Straight(d & ~15u, ((d + 80u) & ~15u) + 16u - (d & ~15u)) || !detail::Straight(m, 64) ||
      pgr4::Overlap(d & ~15u, ((d + 80u) & ~15u) + 16u - (d & ~15u), m, 64)) [[unlikely]]
    return false;
  s.Hand(kP4FrustumBuild, 0);
  auto f = [&](uint32_t off) { return double(REX_LOAD_D_F32(m, off)); };
  ctx.fpscr.disableFlushMode();
  // {destination offset, the first operand's offset, the second's, 1 = add / 0 = subtract}: OP(F(b), F(a)) as the
  // original's "f13 = F(a); f0 = F(b); f0 = OP(f0, f13)".
  static constexpr uint8_t kOps[20][4] = {
      {0, 0, 12, 1},   {4, 28, 16, 1},  {8, 32, 44, 1},  {12, 48, 60, 1}, {16, 12, 0, 0},  {20, 28, 16, 0},
      {24, 44, 32, 0}, {28, 60, 48, 0}, {32, 4, 12, 1},  {36, 28, 20, 1}, {40, 36, 44, 1}, {44, 60, 52, 1},
      {48, 12, 4, 0},  {52, 28, 20, 0}, {56, 44, 36, 0}, {60, 60, 52, 0}, {80, 12, 8, 0},  {84, 28, 24, 0},
      {88, 44, 40, 0}, {92, 60, 56, 0}};
  if (!s.Note(d, 96)) [[unlikely]] return true;
  for (uint32_t k = 0; k < 16; ++k) {
    const double b = f(kOps[k][1]), a = f(kOps[k][2]);
    PPCRegister t{};
    t.f32 = float(kOps[k][3] ? REX_FADDS(b, a) : REX_FSUBS(b, a));
    pgr4::PutW(base, d + kOps[k][0], t.u32);
  }
  for (uint32_t k = 0; k < 4; ++k)
    pgr4::PutW(base, d + 64u + 4u * k, rex::ppc::QuietSingleBits(uint32_t(REX_LOAD_D_U32(m, 8u + 16u * k))));
  for (uint32_t k = 16; k < 20; ++k) {
    const double b = f(kOps[k][1]), a = f(kOps[k][2]);
    PPCRegister t{};
    t.f32 = float(REX_FSUBS(b, a));
    pgr4::PutW(base, d + kOps[k][0], t.u32);
  }
  ::banjo::hot::Card(base, d, 96);
  const double f13 = f(56);
  using pgr4::F;
  using pgr4::I;
  const simde__m128 v10 = pgr4::Zero(), v11 = F(simde_mm_set1_epi32(0x3F000000));
  simde__m128 v0{}, v7{}, v8{}, v9{}, v12{}, v13{};
  for (uint32_t k = 0; k < 6; ++k) {
    const uint32_t p = d + 16u * k;
    v12 = F(PGR4_LVX(p));
    ctx.fpscr.enableFlushMode();
    v0 = simde_mm_dp_ps(v12, v12, 0xEF);
    v13 = REX_VRSQRTEFP(v0);
    v9 = v0;
    v8 = simde_mm_mul_ps(v0, v11);
    v0 = simde_mm_cmpeq_ps(v0, v10);
    v7 = simde_mm_mul_ps(v13, v13);
    v8 = REX_VNMSUBFP(v8, v7, v11);
    v13 = REX_VMADDFP(v13, v8, v13);
    v13 = simde_mm_mul_ps(v12, v13);
    v0 = pgr4::Sel(v13, v9, v0);
    PGR4_STVX(p, I(v0));
  }
  ctx.f13.f64 = f13;
  ctx.r10.s64 = 0;
  using pgr4::PutPs;
  PutPs(ctx.v0, v0);
  PutPs(ctx.v7, v7);
  PutPs(ctx.v8, v8);
  PutPs(ctx.v9, v9);
  PutPs(ctx.v10, v10);
  PutPs(ctx.v11, v11);
  PutPs(ctx.v12, v12);
  PutPs(ctx.v13, v13);
  return true;
}

}  // namespace n_822C18E0

// sub_828D7DB0 - Project Gotham Racing 4's XDK C runtime memcpy (the user, 2026-12-04: "Please make a native for
// memcpy"). tools/crt_signatures.py finds it as sa2-nx's sub_827F05C0 (290 words, a unique match with bangaio-nx's,
// nights-nx's and bejeweled3-nx's databases), the routine banjo-nx's native n_82C111C0 above was written from: the
// same instructions (r3 stored as a doubleword at r1 - 8 first and reloaded at every return; a byte head to 8-byte
// alignment, then 128-byte blocks / doublewords / words / bytes by the source's alignment, forward). So the same
// native: one copy (memmove for an overlap below the destination, the forward copy's result), one card pass, the saved
// r3 written; declined: a destination that overlaps the source above it (the forward copy smears), ranges that wrap or
// cross the physical view, a destination over the save slot. Its key is banjo_hand_memcpy; r3 is left as the original
// leaves it (hand.txt exact=r3), r0 and r4-r12 are the routine's scratch (banjo-nx's, sa2-nx's natives of it).
namespace n_828D7DB0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return n_82C111C0::Native(ctx, base, s);
}

}  // namespace n_828D7DB0

// The user, 2026-12-04: "See if you can reuse any natives from n and b or other ports". Every other port's hand.txt
// functions signed in its own image the way tools/crt_signatures.py signs (185 functions of 24 ports) and looked for in
// PGR4's: five matches besides the memcpy above. Two are wired here; the memset sub_828D8CA0 (blur-nx's sub_82953880)
// already has PGR4's own native (kP4Fill); not reused: katamari-nx's sine (the same 63 words as sub_826D8988, but its
// native reads Katamari's constant addresses; 0 console samples here) and Peggle's _stricmp / strstr natives (another
// native system; 4 and 0 samples).

// sub_828D8238 - memcpy(r3 = dst, r4 = src, r5 = n), the C runtime's small forward copy: bytes until dst is
// word-aligned (at most n), then words (lwz / stw, or four lbz merged by rlwimi when the source is not word-aligned),
// the last 0-3 bytes. blur-nx's sub_82954218 (a unique 42-word match), so its native (blur_hand_natives_crt.h): the
// host's moves (the overlapping 16/8/4/2-byte forms up to 128 bytes, memmove above, out of line), one range check and
// one card range a call. Profiles: 129 console samples of its own (localized_bulk.txt), and inlined in the copies of
// sub_82806450 (147 samples, 5 calls) and sub_826A4B88 (78, 1 call) on XT@827FF688.
// Registers: r4 = src + n, r6 = dst + n, r5 = n - the head bytes; with any words: r7 = the last word (big-endian, its
// upper word zero), and when the source after the head is not word-aligned r8 / r9 / r10 = that word's bytes 2 / 1 / 0.
// A forward copy is a memmove unless dst lies inside (src, src + n) (then it repeats what it already copied): declined.
// Declined too: n >= 2^31, ranges that wrap 4 GB or cross the physical-view boundary.
namespace pgr4_crt {
// Above 128 bytes, out of line: many copies inline the native.
[[gnu::noinline]] inline void MoveLarge(uint8_t* d, const uint8_t* s, uint32_t n) { std::memmove(d, s, n); }
}  // namespace pgr4_crt

namespace n_828D8238 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!katamari::KOn(kP4WordCopy)) [[unlikely]] return false;
  const uint64_t d64 = ctx.r3.u64, s64 = ctx.r4.u64, n64 = ctx.r5.u64;
  if (n64 >= 0x80000000ull) [[unlikely]] return false;
  const uint32_t d = uint32_t(d64), src = uint32_t(s64), n = uint32_t(n64);
  if (n != 0) {
    if (!detail::Straight(d, n) || !detail::Straight(src, n)) [[unlikely]] return false;
    if (uint32_t(d - src) - 1u < n - 1u) [[unlikely]] return false;  // src < d < src + n: a forward smear
  }
  const uint32_t mis = d & 3u;
  const uint32_t head = mis ? (n < 4u - mis ? n : 4u - mis) : 0u;
  const uint32_t words = (n - head) >> 2;
  s.Hand(kP4WordCopy, n);
  // The last word's source bytes, read before the copy (the copy may overwrite them when dst < src).
  uint32_t last = 0;
  if (words != 0) {
    const uint8_t* q = ::banjo::hot::Raw(base, src + head + 4u * (words - 1u));
    last = uint32_t(q[0]) << 24 | uint32_t(q[1]) << 16 | uint32_t(q[2]) << 8 | uint32_t(q[3]);
  }
  if (n != 0) {
    if (!s.Note(d, n)) [[unlikely]] return true;
    ::banjo::hot::Card(base, d, n);
    uint8_t* dp = ::banjo::hot::Raw(base, d);
    const uint8_t* sp = ::banjo::hot::Raw(base, src);
    if (n <= 64u)
      detail::CopySmall(dp, sp, n);
    else if (n <= 128u)
      detail::CopyMedium(dp, sp, n);
    else
      pgr4_crt::MoveLarge(dp, sp, n);
  }
  ctx.r4.u64 = s64 + n64;
  ctx.r5.u64 = n64 - head;
  ctx.r6.u64 = d64 + n64;
  if (words != 0) {
    ctx.r7.u64 = last;
    if ((src + head) & 3u) {
      ctx.r8.u64 = (last >> 8) & 0xFFu;
      ctx.r9.u64 = (last >> 16) & 0xFFu;
      ctx.r10.u64 = last >> 24;
    }
  }
  return true;
}

}  // namespace n_828D8238

// sub_828DB5F0 - the XDK C runtime's memmove (r3 = dst, r4 = src, r5 = n, r3 returned): bangaio-nx's sub_82424250 and
// sa2-nx's sub_827EF8B0 (a unique 47-word match). The original: `cmpw cr0,r3,r4; beqlr` (dst == src: nothing, not
// even a store), `bge` to its own backward byte / word copy (dst > src, SIGNED), else a tail call of the memcpy
// sub_828D7DB0 with the same r1 (so memcpy's `std r3,-8(r1)` is in the same slot). So bangaio-nx's native: equal returns
// at once; signed dst < src is the memcpy native exactly (its declines run the generated copy, which tail-calls memcpy
// as the original does); every other call is DECLINED (the backward copy's own order). Key banjo_hand_memcpy (as there).
namespace n_828DB5F0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!On(kMemcpy)) [[unlikely]] return false;
  const int32_t dst = ctx.r3.s32, src = ctx.r4.s32;
  if (dst == src) return true;
  if (dst > src) return false;
  return n_82C111C0::Native(ctx, base, s);
}

}  // namespace n_828DB5F0

// pgr4-nx (2026-12-08): the audio threads' natives.
#include "cpu/hot/pgr4_hand_audio.h"
// pgr4-nx (2026-12-08, round 2): XAudio's reverb.
#include "cpu/hot/pgr4_hand_reverb.h"
#include "cpu/hot/pgr4_hand_audio2.h"
// pgr4-nx (2026-12-08, round 3).
#include "cpu/hot/pgr4_hand_audio3.h"

// PGR4_NATIVES_NEXT

}  // namespace banjo::hand

// ---- pgr4-nx

// katamari-nx: the in-run A/B's target in its off half (renut_engine/gpu/banjo_renut_tuning.cpp).
#if defined(SSASR_NO_AB)
#include "renut_engine/gpu/ssasr_no_ab.h"
#else
#include <atomic>
#include <rex/latched_switch.h>  // port 459
namespace banjo::renut_gpu {
extern std::atomic<int> g_ab_off;
}  // namespace banjo::renut_gpu
#endif
// pgr4-nx (2026-12-16): the SDK library natives' groups, a bit each: set, off (cpu/hot/sdk/pgr4_sdk_natives.h).
namespace banjo::renut_gpu {
extern int g_pgr4_sdk_off;
int Pgr4SdkInit();
// pgr4-nx (2026-12-16): the faster library natives (cpu/hot/fast/), a bit each: set, off. Bit 63: not read yet.
extern uint64_t g_pgr4_fast_off;
uint64_t Pgr4FastInit();
// pgr4-nx (2026-12-16): bytes the LZX decoder was asked for so far (the in-run A/B reads the loaders' time per decoded KB)
extern uint64_t g_pgr4_lzx_bytes;
}  // namespace banjo::renut_gpu

namespace banjo::hand {

// ---------------------------------------------------------------------------------------------------------------------
// katamari-nx (2026-10-30): Beautiful Katamari's hand-written natives. Chosen from the PC sampling profile of title,
// menus, intro and the first gameplay (docs/katamari-notes.md, "Hot functions"): the hottest guest functions that are
// pure data transforms, whose result can be written exactly from what the generated code does. The tree walkers of
// ranks 3-5 (virtual calls, a scene graph) are left to the localized copies (localized.txt).
//
// Every one reproduces EVERY register its original writes (hand.txt: exact= names all of them), so the guard compares
// everything, and calls the same flush-mode switch at the same point. They decline (the generated copy runs) where
// the generated code's result is not a plain copy: a single-precision signalling NaN (the generated lfs / stfs pair
// widens to double and back, which quiets it on both hosts), a destination ahead of an overlapping source, a range
// that is not one stretch of memory.

// ---------------------------------------------------------------------------------------------------------------------
// katamari-nx (2026-10-30 evening): five more, chosen from the Ryujinx (ARM) profile of the package rc1
// (docs/katamari-notes.md, "Hot functions on ARM").

// ---------------------------------------------------------------------------------------------------------------------
// katamari-nx (2026-10-31): seven more natives, the user's request "hand optimise the top 7 functions of your choice".
// Chosen from the console profile of rc3 (builds/2026-10-31_0030_rc3_dlc_full, handheld clocks, two levels): the
// hottest guest functions that are pure data transforms with no guest call. (The hottest of all either call other
// guest functions, are already natives through their callees, are interlocked reference counts the guard cannot
// compare, or are the movie and audio codecs.) Unlike the first Katamari natives these follow banjo-nx's rule for
// scratch: the volatile registers the original leaves behind are not reproduced (hand.txt names the ones that are),
// so the work is the guest memory, the return value and the host flush mode, which the guard compares as before.

}  // namespace banjo::hand

namespace banjo::hand {

// ---------------------------------------------------------------------------------------------------------------------
// katamari-nx (2026-11-01, the user's request after the rc9 console run: "optimise these two sub_82277E70 and
// sub_822683D0 by hand"). docs/katamari-notes.md, "rc10".

// n_82277E70: left out, its code is the game's own (recompiled) with edits; natives.csv says what it does.

// n_823C64A0: left out, its code is the game's own (recompiled) with edits; natives.csv says what it does.

// ---- pgr4-nx: the user's ten more (2026-12-04, "after you finish the first 15 natives please write another 10") ----

// n_824B1BC8: left out, its code is the game's own (recompiled) with edits; natives.csv says what it does.

// n_822BFEA8: left out, its code is the game's own (recompiled) with edits; natives.csv says what it does.

// The user, 2026-12-04: "See if you can reuse any natives from n and b or other ports". Every other port's hand.txt
// functions signed in its own image the way tools/crt_signatures.py signs (185 functions of 24 ports) and looked for in
// PGR4's: five matches besides the memcpy above. Two are wired here; the memset sub_828D8CA0 (blur-nx's sub_82953880)
// already has PGR4's own native (kP4Fill); not reused: katamari-nx's sine (the same 63 words as sub_826D8988, but its
// native reads Katamari's constant addresses; 0 console samples here) and Peggle's _stricmp / strstr natives (another
// native system; 4 and 0 samples).

// PGR4_NATIVES_NEXT

}  // namespace banjo::hand

// pgr4-nx (2026-12-16): the SDK library natives (C runtime, maths, printf, XAudio, the C++ runtime beside it, Direct3D-side
// maths), cpu/hot/sdk/. Their group switch first: a set bit of g_pgr4_sdk_off turns a group off.
namespace banjo::hand {
[[gnu::always_inline]] inline bool SdkOn(unsigned group) {
  int word = ::banjo::renut_gpu::g_pgr4_sdk_off;
  if (word < 0) [[unlikely]] word = ::banjo::renut_gpu::Pgr4SdkInit();
  return ((unsigned(word) >> group) & 1u) == 0u;
}
// pgr4-nx (2026-12-16): the faster library natives (cpu/hot/fast/): a bit each of g_pgr4_fast_off, set = off; and their
// counters (calls taken, declines, fast-path refusals: the numbers each header's notes list), printed with the [hot] report.
[[gnu::always_inline]] inline bool FastOn(unsigned bit) {
  uint64_t word = ::banjo::renut_gpu::g_pgr4_fast_off;
  if (word >> 63) [[unlikely]] word = ::banjo::renut_gpu::Pgr4FastInit();
  return ((word >> bit) & 1u) == 0u;
}
inline constexpr unsigned kFastStats = 6400;
inline uint64_t g_pgr4_fast_stat[kFastStats];
}  // namespace banjo::hand
#define PGR4_FAST_ON(bit) (::banjo::hand::FastOn(bit))
#define PGR4_FAST_STAT(k) (++::banjo::hand::g_pgr4_fast_stat[(k)])
#include "cpu/hot/sdk/pgr4_sdk_natives.h"
