// tabletennis-nx (2026-12-12): this game's hand-written natives, from the natives library of the ultimate base
// (renut-ultimate/natives-library: the natives of the other ports, GPL-3.0, the same project family). Each function's
// original here was compared with the original of the native's own game (tools/natives_match.py: the instruction words
// with link addresses masked); docs/tabletennis-natives.md has the table. Included inside `namespace banjo::hand` at the
// end of banjo_hand_natives.h; no #include lines.
//
// The rules (pgr3-nx's, with this port's word on exactness): every native here gives the original's bytes.
//   - EXACT (hand.txt without `inexact`): also the original's stack stores, so the PC guard compares every call.
//   - hand.txt `inexact`: the original's dead stack frame is not written, or it takes a kernel lock the guard cannot
//     follow. It declines while the guard runs (the guard then compares the machine copy), and the PC check
//     (tabletennis_hand_check, cpu/tabletennis_hand_check.cpp) runs the game's own code beside it and compares every
//     byte it leaves outside the dead frame.
//   - A native declines (returns false before writing anything) where its assumptions fail: the copy then runs.
// The scratch registers the natives leave alone are dead at every call site (tools/natives_live_check.py).

#if !defined(TT_HAND_CHECK)  // app/CMakeLists.txt: 1 in the Switch's guard build
#if defined(_WIN32)
#define TT_HAND_CHECK 1
#else
#define TT_HAND_CHECK 0
#endif
#endif

namespace tt {

#if TT_HAND_CHECK
// cpu/tabletennis_hand_check.cpp. NativesOff: this thread is running the game's own code as the reference.
bool NativesOff() noexcept;
bool CheckWanted(uint32_t which) noexcept;
// One call checked: the game's own code and the native from the same state, every byte they may write compared. True: the
// call is answered (a difference is logged and the game's own result kept).
using Plain = bool (*)(PPCContext& ctx, uint8_t* base);
bool CheckFormat(PPCContext& ctx, uint8_t* base, Plain native);
bool CheckRouter(PPCContext& ctx, uint8_t* base, Plain native);
bool CheckReverb(PPCContext& ctx, uint8_t* base, Plain native);
bool CheckPcm(PPCContext& ctx, uint8_t* base, uint32_t which, Plain native);
// The self-test (tabletennis_hand_selftest), once, on a guest thread: called by the memset native.
void SelfTestTick(PPCContext& ctx, uint8_t* base);
#else
[[gnu::always_inline]] constexpr bool NativesOff() noexcept { return false; }
[[gnu::always_inline]] constexpr bool CheckWanted(uint32_t) noexcept { return false; }
#endif

[[gnu::always_inline]] inline bool On(uint32_t which) { return ::banjo::hand::On(which) && !NativesOff(); }

// The running form only, outside the guard: an `inexact` native's first test.
template <class S>
[[gnu::always_inline]] inline bool Runs() {
  return std::is_same_v<S, ::banjo::hot::Fast> && !::banjo::hot::GuardBusy();
}

[[gnu::always_inline]] inline uint32_t Be32(const uint8_t* p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline void Be32(uint8_t* p, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(p, &v, 4);
}
[[gnu::always_inline]] inline float BeF(const uint8_t* p) { return std::bit_cast<float>(Be32(p)); }
[[gnu::always_inline]] inline void BeF(uint8_t* p, float f) { Be32(p, std::bit_cast<uint32_t>(f)); }

[[gnu::always_inline]] inline uint32_t LdW(uint8_t* base, uint32_t a) { return Be32(::banjo::hot::Raw(base, a)); }
[[gnu::always_inline]] inline uint32_t LdB(uint8_t* base, uint32_t a) { return *::banjo::hot::Raw(base, a); }
[[gnu::always_inline]] inline float LdF(uint8_t* base, uint32_t a) { return BeF(::banjo::hot::Raw(base, a)); }
// Stores that mark their cards; StkW a stack store (no card: the generated code marks none for the stack either).
[[gnu::always_inline]] inline void StW(uint8_t* base, uint32_t a, uint32_t v) {
  Be32(::banjo::hot::Raw(base, a), v);
  ::banjo::hot::Card(base, a, 4);
}
[[gnu::always_inline]] inline void StB(uint8_t* base, uint32_t a, uint32_t v) {
  *::banjo::hot::Raw(base, a) = uint8_t(v);
  ::banjo::hot::Card(base, a, 1);
}
[[gnu::always_inline]] inline void StkW(uint8_t* base, uint32_t a, uint32_t v) { Be32(::banjo::hot::Raw(base, a), v); }

// [a, a + n) and [b, b + m) share a byte.
[[gnu::always_inline]] inline bool Overlap(uint32_t a, uint32_t n, uint32_t b, uint32_t m) {
  return n != 0 && m != 0 && uint64_t(a) < uint64_t(b) + m && uint64_t(b) < uint64_t(a) + n;
}

// Four big-endian words of guest memory as a host vector (lane k = word k), and back: one byte reversal a lane.
using F4 = float __attribute__((vector_size(16)));
using B16 = uint8_t __attribute__((vector_size(16)));
[[gnu::always_inline]] inline F4 Splat(float f) { return F4{f, f, f, f}; }
[[gnu::always_inline]] inline B16 Swap32(B16 b) {
#if defined(__aarch64__)
  return B16(vrev32q_u8(uint8x16_t(b)));
#else
  return __builtin_shufflevector(b, b, 3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12);
#endif
}
[[gnu::always_inline]] inline F4 Ld4(const uint8_t* p) {
  B16 b;
  std::memcpy(&b, p, 16);
  return F4(Swap32(b));
}
[[gnu::always_inline]] inline void St4(uint8_t* p, F4 v) {
  const B16 b = Swap32(B16(v));
  std::memcpy(p, &b, 16);
}

[[gnu::always_inline]] inline void Move(uint8_t* d, const uint8_t* p, uint32_t n) {
  if (n <= 64u)
    detail::CopySmall(d, p, n);
  else if (n <= 128u)
    detail::CopyMedium(d, p, n);
  else
    std::memmove(d, p, n);
}

}  // namespace tt

// ---------------------------------------------------------------------------------------------------------------------
// The C runtime.

// sub_824382D0 - memcpy, sub_824340A0 - memset: the same instructions as the base's n_82C111C0 and n_82C116F0 (264 and 40
// words; also Hexic HD's, Kameo's, PGR3's, Zuma's, Ridge Racer 6's, Feeding Frenzy's). Keys: banjo_hand_memcpy / _memset.
namespace n_824382D0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (tt::NativesOff()) [[unlikely]] return false;
  return n_82C111C0::Native(ctx, base, s);
}
}  // namespace n_824382D0

namespace n_824340A0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (tt::NativesOff()) [[unlikely]] return false;
#if TT_HAND_CHECK
  if (tt::Runs<S>()) tt::SelfTestTick(ctx, base);
#endif
  return n_82C116F0::Native(ctx, base, s);
}
}  // namespace n_824340A0

// sub_824386F0 - the small forward copy (r3 = dst, r4 = src, r5 = n): pgr4-nx's native of sub_828D8238 (blur-nx's
// sub_82954218, katamari-nx's sub_827E73A8: the same 42 words). Bytes until dst is word-aligned, then words (lwz / stw, or
// four lbz merged when the source is not word-aligned), the last 0-3 bytes. Every register it leaves is written: r4 = src
// + n, r6 = dst + n, r5 = n - the head, with any words r7 = the last word, and for a misaligned source r8 / r9 / r10 =
// that word's bytes 2 / 1 / 0. Declined: dst inside (src, src + n) (the forward copy repeats what it copied), n >= 2^31,
// ranges that wrap 4 GB or cross the physical-view boundary.
namespace n_824386F0 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!tt::On(kN824386F0)) [[unlikely]] return false;
  const uint64_t d64 = ctx.r3.u64, s64 = ctx.r4.u64, n64 = ctx.r5.u64;
  if (n64 >= 0x80000000ull) [[unlikely]] return false;
  const uint32_t d = uint32_t(d64), src = uint32_t(s64), n = uint32_t(n64);
  if (n != 0) {
    if (!detail::Straight(d, n) || !detail::Straight(src, n)) [[unlikely]] return false;
    if (uint32_t(d - src) - 1u < n - 1u) [[unlikely]] return false;
  }
  const uint32_t mis = d & 3u;
  const uint32_t head = mis ? (n < 4u - mis ? n : 4u - mis) : 0u;
  const uint32_t words = (n - head) >> 2;
  s.Hand(kN824386F0, n);
  // The last word, read before the copy (which may overwrite it when dst < src).
  const uint32_t last = words ? tt::Be32(::banjo::hot::Raw(base, src + head + 4u * (words - 1u))) : 0u;
  if (n != 0) {
    if (!s.Note(d, n)) [[unlikely]] return true;
    ::banjo::hot::Card(base, d, n);
    tt::Move(::banjo::hot::Raw(base, d), ::banjo::hot::Raw(base, src), n);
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
}  // namespace n_824386F0

// sub_82434140 - memmove (r3 = dst, r4 = src, r5 = n, r3 returned): feedingfrenzy-nx's native of sub_822CEDF0 (the same 47
// words). Equal addresses: nothing. dst < src (a SIGNED compare): a tail call of memcpy with the same r1, so the memcpy
// native exactly (its save slot at r1 - 8 too). Otherwise bytes and words from the end down: memmove's result, unless the
// two ranges overlap across 0x80000000, where the signed compare picks the smearing direction (declined). Declined too:
// anything in r5's upper half (ctr is 64-bit), ranges that wrap. Scratch left alone: r0, r4, r5, r7-r10.
namespace n_82434140 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!tt::On(kN82434140)) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, src = ctx.r4.u32;
  if (dst == src) return true;
  if (int32_t(dst) < int32_t(src)) return n_82C111C0::Native(ctx, base, s);
  if (ctx.r5.u64 >> 32) [[unlikely]] return false;
  const uint32_t n = ctx.r5.u32;
  s.Hand(kN82434140, n);
  if (n == 0) return true;
  if (!detail::Straight(dst, n) || !detail::Straight(src, n)) [[unlikely]] return false;
  if (((dst ^ src) & 0x80000000u) && (uint32_t(dst - src) < n || uint32_t(src - dst) < n)) [[unlikely]] return false;
  if (!s.Note(dst, n)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, n);
  tt::Move(::banjo::hot::Raw(base, dst), ::banjo::hot::Raw(base, src), n);
  return true;
}
}  // namespace n_82434140

// sub_82437C10 - _stricmp (r3 = a, r4 = b, returns r3): feedingfrenzy-nx's native of sub_822CFFE0 (the same 21 words). At
// each byte r3 = a[i] - b[i]; the end of b returns it as it is (a's byte NOT lower-cased: "A" against "" gives 65, which a
// host _stricmp would not); equal bytes go on; otherwise both are lower-cased (A-Z) and a difference is returned. The
// 64-bit difference. Scratch left alone: r4-r6, r9.
namespace n_82437C10 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!tt::On(kN82437C10)) [[unlikely]] return false;
  const uint32_t a = ctx.r3.u32, b = ctx.r4.u32;
  if (a - 0xDFF00000u < 0x00100000u || b - 0xDFF00000u < 0x00100000u || a > 0xFFF00000u || b > 0xFFF00000u)
    [[unlikely]] return false;  // near the physical view's seam or the top of the 4 GB
  const uint8_t* const pa = ::banjo::hot::Raw(base, a);
  const uint8_t* const pb = ::banjo::hot::Raw(base, b);
  for (uint32_t i = 0; i < 0x00100000u; ++i) {
    int64_t ca = pa[i], cb = pb[i];
    if (cb == 0) {
      ctx.r3.s64 = ca;
      return true;
    }
    if (ca == cb) continue;
    if (cb >= 'A' && cb <= 'Z') cb |= 0x20;
    if (ca >= 'A' && ca <= 'Z') ca |= 0x20;
    if (ca != cb) {
      ctx.r3.s64 = ca - cb;
      return true;
    }
  }
  return false;  // (nothing written: a string of over 1 MB is the copy's)
}
}  // namespace n_82437C10

// sub_82436300 - strstr (r3 = haystack, r4 = needle, returns r3): feedingfrenzy-nx's native of sub_822CCD58 (the same 31
// words). An empty needle returns r3 as it came (64 bits), an empty haystack 0, else the first position where the whole
// needle matches, as r3 + offset, or 0: C's strstr. Scratch left alone: r8-r11.
namespace n_82436300 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!tt::On(kN82436300)) [[unlikely]] return false;
  const uint32_t h = ctx.r3.u32, n = ctx.r4.u32;
  if (h - 0xDFF00000u < 0x00100000u || n - 0xDFF00000u < 0x00100000u || h > 0xFFF00000u || n > 0xFFF00000u)
    [[unlikely]] return false;
  const char* const needle = reinterpret_cast<const char*>(::banjo::hot::Raw(base, n));
  if (!needle[0]) return true;
  const char* const haystack = reinterpret_cast<const char*>(::banjo::hot::Raw(base, h));
  const char* const found = std::strstr(haystack, needle);
  ctx.r3.u64 = found ? ctx.r3.u64 + uint64_t(found - haystack) : 0;
  return true;
}
}  // namespace n_82436300

// sub_8256AA58 - the XDK's vector memset (r3 = dst, r4 = the byte, r5 = n; r3 as it came): kameo-nx's native of
// sub_82554238 (the same 107 words). Under 16 bytes single stb; from 16 the byte splatted, stvlx to 16-byte alignment,
// 16-byte stores to 128, blocks of 128 (dcbzl alone for zero), 16-byte stores, stvrx for the rest. Every byte of [dst,
// dst + n) ends as the value, nothing outside changes, nothing is read. The 16-byte step is a data word (0x825CD570: 16 in
// the image): anything else there is declined, as are r5's upper half and ranges that wrap. Scratch left alone: r4-r10,
// v0, v12, v13.
namespace n_8256AA58 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!tt::On(kN8256AA58)) [[unlikely]] return false;
  if (ctx.r5.u64 >> 32) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, n = ctx.r5.u32;
  s.Hand(kN8256AA58, n);
  if (n == 0) return true;
  if (!detail::Straight(dst, n)) [[unlikely]] return false;
  if (n >= 16 && tt::LdW(base, 0x825CD570u) != 16u) [[unlikely]] return false;
  if (!s.Note(dst, n)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, n);
  uint8_t* const d = ::banjo::hot::Raw(base, dst);
  if (n <= 64)
    detail::FillSmall(d, ctx.r4.u8, n);
  else
    std::memset(d, int(ctx.r4.u8), n);
  return true;
}
}  // namespace n_8256AA58

// sub_8256C840 - XMemCpy (li r6,1; b sub_8256C4A0): r3 = dst, r4 = src, r5 = n, r3 returned. pgr4-nx's native of XMemCpy
// (sub_826A4B88), written again for this older build of the routine (232 words against 198: other prefetches and
// dcbz distances, its 128-byte loops for a misaligned source in two functions of their own, no stack words but one). Under
// 16 bytes a doubleword, words (the small copy above) and bytes; from 16 an unaligned head to 16-byte alignment, lines of
// 128, 16-byte vectors, the unaligned tail: every byte of [dst, dst + n) once, nothing outside (the dcbzl lines lie inside
// what is copied next). Stack as the original leaves it: the back chain at r1 - 176 and, from 16 bytes, the lvsl vector of
// the source after the head at (r1 - 176 + 96) & ~15. The byte loop's step is a data word (0x825CD5C8: 1). Declined: n == 0,
// ranges that overlap each other or the frame, ranges that wrap. Scratch left alone: r4-r11, v0-v13.
namespace n_8256C840 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!tt::On(kN8256C840)) [[unlikely]] return false;
  if (ctx.r5.u64 >> 32) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, src = ctx.r4.u32, n = ctx.r5.u32, sp = ctx.r1.u32;
  const uint32_t frame = sp - 176u;
  if (!n || !detail::Straight(dst, n) || !detail::Straight(src, n) || tt::Overlap(dst, n, src, n) ||
      !detail::Straight(frame, 176) || tt::Overlap(dst, n, frame, 176) || tt::Overlap(src, n, frame, 176)) [[unlikely]]
    return false;
  if (n < 16 && tt::LdW(base, 0x825CD5C8u) != 1u) [[unlikely]] return false;
  if (n >= 16 && tt::LdW(base, 0x825CD570u) != 16u) [[unlikely]] return false;
  s.Hand(kN8256C840, n);
#if !defined(REX_BACK_CHAIN_ELIDE)
  if (!s.Note(frame, 4)) [[unlikely]] return true;
  tt::StkW(base, frame, sp);  // stwu r1,-176(r1)
#endif
  if (n >= 16) {
    const uint32_t from = src + ((0u - dst) & 15u), slot = (frame + 96u) & ~15u;
    if (!s.Note(slot, 16)) [[unlikely]] return true;
    uint8_t* const v = ::banjo::hot::Raw(base, slot);
    for (uint32_t k = 0; k < 16; ++k) v[k] = uint8_t((from & 15u) + k);  // lvsl v0,r0,r31; stvx v0
  }
  if (!s.Note(dst, n)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, n);
  tt::Move(::banjo::hot::Raw(base, dst), ::banjo::hot::Raw(base, src), n);
  return true;
}
}  // namespace n_8256C840

// ---------------------------------------------------------------------------------------------------------------------
// Direct3D (XDK 2.0.2417, the link-time-code-generation build).

// sub_82357E08 - the vertex shader float constants' writer (r3 = device, r4 = the first register, r5 = the source at any
// alignment, r6 = the count): kameo-nx's native of sub_820C9C38 (the same 82 words). Destination ((r3 + (r4 + 120) * 16) &
// ~15), dirty mask at r3 + 16: the blocks of four registers from r4 >> 2 to (r4 + r6 - 1) >> 2. r4, r6 and r3 go to the
// stack first (r1 + 28, + 44, - 32) and come back after the copy.
// sub_82357F50 - the pixel shader float constants' writer, which link-time code generation specialised here for registers
// 0 to 19: r4 and r6 are stored and then overwritten with 0 and 20, the destination is r3 + 6016 (376 * 16) and the mask
// r3 + 24. The same native with those two values (kameo-nx's sub_820C9D80 is the general form).
// Declined: counts over 2^28, source and destination overlapping (four vectors are loaded before they are stored), ranges
// that wrap, a destination over the three stack words. Scratch left alone: r4-r11, v0, v7-v13.
namespace tt {
template <class S>
[[gnu::always_inline]] inline bool Constants(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s,
                                             uint32_t which, uint64_t start, uint64_t count64, uint32_t first,
                                             uint32_t mask_offset) {
  if (count64 >> 32) [[unlikely]] return false;
  const uint32_t count = uint32_t(count64), src = ctx.r5.u32, device = ctx.r3.u32, sp = ctx.r1.u32;
  const uint32_t mask = device + mask_offset;
  const uint32_t dst = (((uint32_t(start) + first) << 4) + device) & ~15u;
  s.Hand(which, count);
  if (mask > 0xFFFFFFF7u || count > 0x0FFFFFFFu) [[unlikely]] return false;
  const uint32_t bytes = count << 4;
  if (count) {
    if (!detail::Straight(dst, bytes) || !detail::Straight(src, bytes)) [[unlikely]] return false;
    if (uint32_t(src - dst) < bytes || uint32_t(dst - src) < bytes) [[unlikely]] return false;
    if (uint32_t(sp - 32u - dst) < bytes || uint32_t(dst - (sp - 32u)) < 80u) [[unlikely]] return false;
  }
  if (!s.Note(sp + 28u, 4)) [[unlikely]] return true;
  StkW(base, sp + 28u, uint32_t(start));
  if (!s.Note(sp + 44u, 4)) [[unlikely]] return true;
  StkW(base, sp + 44u, count);
  if (!s.Note(sp - 32u, 4)) [[unlikely]] return true;
  StkW(base, sp - 32u, device);
  if (count) {
    if (!s.Note(dst, bytes)) [[unlikely]] return true;
    ::banjo::hot::Card(base, dst, bytes);
    uint8_t* d = ::banjo::hot::Raw(base, dst);
    const uint8_t* p = ::banjo::hot::Raw(base, src);
    if (count <= 8) {
      const uint8_t* const end = p + bytes;
      do {
        detail::S16(d, detail::L16<false>(p));  // (port 909: the memcpy form, as the base's natives by default)
        d += 16;
        p += 16;
      } while (p != end);
    } else {
      std::memcpy(d, p, bytes);
    }
  }
  const uint64_t low = uint32_t(start) >> 2;
  const uint32_t last = uint32_t(start + count64 - 1u);
  const uint64_t blocks = ((uint64_t(last >> 2) - low) & 0xFFFFFFFFull) & 0x7F;
  const uint64_t run = uint64_t(int64_t(INT64_MIN) >> (blocks > 0x3F ? 0x3F : blocks));
  const uint64_t bits = (low & 0x40) ? 0 : (run >> (low & 0x7F));
  if (!s.Note(mask, 8)) [[unlikely]] return true;
  ::banjo::hot::Card(base, mask, 8);
  uint64_t m;
  std::memcpy(&m, ::banjo::hot::Raw(base, mask), 8);
  m |= __builtin_bswap64(bits);
  std::memcpy(::banjo::hot::Raw(base, mask), &m, 8);
  return true;
}
}  // namespace tt

namespace n_82357E08 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!tt::On(kN82357E08)) [[unlikely]] return false;
  return tt::Constants(ctx, base, s, kN82357E08, ctx.r4.u64, ctx.r6.u64, 120, 16);
}
}  // namespace n_82357E08

namespace n_82357F50 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!tt::On(kN82357F50)) [[unlikely]] return false;
  return tt::Constants(ctx, base, s, kN82357F50, 0, 20, 376, 24);
}
}  // namespace n_82357F50

// sub_82363B38 - the state flush's register words into packets (r3 = the packet writer: +0 the write pointer, +4 its limit;
// r4 = 64 dirty bits, bit 63 first; r5 = the register of the first bit; r6 = the shadow words): the base's flush::Runs
// (banjo-nx's sub_821FBC70, keflings-nx's sub_821ED780: 48 words, the same but for three moves' order and the two
// pointers, at +48 / +52 of the device there). For every run of set bits a type-0 header and the run's words after the
// write pointer. Declined: no dirty bit, a call in which a run might not fit (the original then asks for space: a real
// call), the buffer's window over the shadow words or the two pointers. Scratch left alone: r4-r12.
namespace n_82363B38 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!tt::On(kN82363B38)) [[unlikely]] return false;
  uint64_t m = ctx.r4.u64;
  if (m == 0) [[unlikely]] return false;
  const uint32_t writer = ctx.r3.u32, reg0 = ctx.r5.u32, src = ctx.r6.u32, frame = ctx.r1.u32 - 144u;
  if (writer > 0xFFFFE000u || frame > 0xFFFFE000u || src > 0xFFFFE000u) [[unlikely]] return false;
  const uint32_t start = tt::LdW(base, writer), limit = tt::LdW(base, writer + 4);
  const uint32_t bits = uint32_t(__builtin_popcountll(m));
  if (uint64_t(start) + 20u * bits + 12u >= limit || limit > 0xFFFFFFE0u) [[unlikely]] return false;
  const uint32_t window = limit - start + 8u;
  if (tt::Overlap(start, window, src, 256) || tt::Overlap(start, window, writer, 8) ||
      tt::Overlap(start, window, frame, 144) || !detail::Straight(start, window) || !detail::Straight(src, 256))
    [[unlikely]] return false;
  s.Hand(kN82363B38, bits);
#if !defined(REX_BACK_CHAIN_ELIDE)
  if (!s.Note(frame, 4)) [[unlikely]] return true;
  tt::StkW(base, frame, ctx.r1.u32);  // stwu r1,-144(r1)
#endif
  const uint8_t* const shadow = ::banjo::hot::Raw(base, src);
  uint8_t* d = ::banjo::hot::Raw(base, start) + 4;
  uint32_t wp = start, bit = 0;
  do {
    const uint32_t zeros = uint32_t(__builtin_clzll(m));
    m <<= zeros;
    bit += zeros;
    const uint32_t length = ~m ? uint32_t(__builtin_clzll(~m)) : 64u;
    const uint32_t bytes = length * 4u;
    if (!s.Note(wp + 4u, 4u + bytes)) [[unlikely]] return true;
    ::banjo::hot::Card(base, wp + 4u, 4u + bytes);
    tt::Be32(d, ((length - 1u) << 16) | (reg0 + bit));
    tt::Move(d + 4, shadow + size_t(bit) * 4u, bytes);
    d += 4u + bytes;
    wp += 4u + bytes;
    bit += length;
    m = length == 64 ? 0 : m << length;
  } while (m);
  if (!s.Note(writer, 4)) [[unlikely]] return true;
  tt::StW(base, writer, wp);
  return true;
}
}  // namespace n_82363B38

// sub_823659D8 - sine (f1 = sin(f1)): the base's native of katamari-nx's sub_824E97F0 (63 words: the same routine, seven
// instructions scheduled elsewhere, its constants at this game's addresses). The angle reduced by a multiple of 2 pi (its
// sign copied onto pi by rlwimi, the turns by fctiwz through the stack, fnmsubs), then the odd powers to the 23rd in three
// vectors and three vmsum4fp128 with the coefficient vectors at 0x82027380, 0x82027390 and 0x820273A0. The flush-mode
// switches and every rounding as there; the stack's three vectors (r1 - 48, - 32, - 16) are written once, as they end.
// Declined: a stack pointer that is not 16-aligned. Scratch left alone: r9-r11, f0, f12, f13, v0, v9-v13.
namespace n_823659D8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!tt::On(kN823659D8)) [[unlikely]] return false;
  const uint32_t sp = ctx.r1.u32;
  if ((sp & 15u) || !detail::Straight(sp - 48u, 48)) [[unlikely]] return false;
  s.Hand(kN823659D8, 48);
  const uint32_t angle_bits = std::bit_cast<uint32_t>(::rex::ppc::DoubleToSingleAnyMode(ctx.f1.f64));
  const uint32_t pi_bits = (angle_bits & 0x80000000u) | 0x40490FDBu;
  const double two_pi = ::rex::ppc::SingleToDoubleAnyMode(REX_RO_U32(0x8202BFDC, 0x40C90FDB));
  ctx.fpscr.disableFlushMode();
  katamari::Fence();
  const double angle = ctx.f1.f64;
  const double signed_pi = double(std::bit_cast<float>(pi_bits));
  const double shifted = double(float(signed_pi + angle));
  const double turns = REX_FMULS(shifted, double(std::bit_cast<float>(uint32_t(REX_RO_U32(0x82079F04, 0x3E22F983)))));
  const double whole = double(float(double(int64_t(int32_t(::rex::ppc::fctiwz(turns))))));
  const double r = (-REX_FMADDS(whole, two_pi, -angle));  // fnmsubs
  const double r2 = REX_FMULS(r, r);
  const double r3 = REX_FMULS(r2, r);
  uint32_t w1 = katamari::FloatBits(r), w2 = katamari::FloatBits(r2), w3 = katamari::FloatBits(r3);
  katamari::PinW(w1);
  katamari::PinW(w2);
  katamari::PinW(w3);
  alignas(16) uint8_t pw[16];
  katamari::StoreW(pw, 0x3F800000u);  // the 1.0f at 0x8202D0BC
  katamari::StoreW(pw + 4, w1);
  katamari::StoreW(pw + 8, w2);
  katamari::StoreW(pw + 12, w3);
  const auto coefficients = [&](uint32_t a) {
    return simde_mm_castsi128_ps(katamari::LoadV(::banjo::hot::Raw(base, a)));
  };
  const simde__m128 c0 = coefficients(0x82027380u), c1 = coefficients(0x82027390u), c2 = coefficients(0x820273A0u);
  simde__m128 v0 = simde_mm_castsi128_ps(katamari::LoadV(pw));
  ctx.fpscr.enableFlushModeUnconditional();
  katamari::Pin(v0);  // the vector arithmetic below after the switch
  simde__m128 v13 = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(v0), 0xAA));
  v0 = simde_mm_mul_ps(v0, v0);
  v0 = simde_mm_mul_ps(v0, v13);
  const simde__m128 v9 = simde_mm_castsi128_ps(simde_mm_shuffle_epi32(simde_mm_castps_si128(v0), 0x0));
  const simde__m128 v10 = simde_mm_dp_ps(v0, c0, 0xFF);
  v13 = simde_mm_mul_ps(v9, v13);
  v0 = simde_mm_mul_ps(v0, v13);
  v13 = simde_mm_mul_ps(v0, v13);
  v0 = simde_mm_dp_ps(v0, c1, 0xFF);
  v13 = simde_mm_dp_ps(v13, c2, 0xFF);
  alignas(16) uint8_t out[48];
  katamari::StoreV(out, simde_mm_castps_si128(v13));
  katamari::StoreV(out + 16, simde_mm_castps_si128(v0));
  katamari::StoreV(out + 32, simde_mm_castps_si128(v10));
  const double a = ::rex::ppc::SingleToDoublePure(katamari::LoadW(out + 16));
  const double b = ::rex::ppc::SingleToDoublePure(katamari::LoadW(out));
  const double c = ::rex::ppc::SingleToDoublePure(katamari::LoadW(out + 32));
  if (!s.Note(sp - 48u, 48)) [[unlikely]] return true;
  ctx.f1.f64 = ::rex::ppc::AddSingleAnyMode(::rex::ppc::AddSingleAnyMode(b, a), c);
  ::banjo::hot::Card(base, sp - 48u, 48);
  std::memcpy(::banjo::hot::Raw(base, sp - 48u), out, 48);
  return true;
}
}  // namespace n_823659D8

// ---------------------------------------------------------------------------------------------------------------------
// sub_820DECA8 - a 3x4 matrix product (r3 = out, r4 = A, r5 = B, four rows of 16 bytes each) and sub_820C3AD8, the same in
// place (r3 = A and out, r4 = B). kameo-nx's native of its 4x4 product (sub_820E0CE0; hexic2-nx's is the same idea), for
// this engine's matrices: the fourth word of a row is not part of the matrix. The original transposes B, takes twelve dot
// products (vmsum3fp128 for rows 0-2, vmsum4fp128 for row 3 with its fourth word made 1.0 by a mask and an or from
// 0x82629FC0 / 0x82629FB0) and shuffles them back. Here the same products and the same additions in the same pairs, a row
// at a time without the transpose or the shuffles:
//     row i, i < 3: out = (B2 * Ai.z + 0) + (B1 * Ai.y + B0 * Ai.x)
//     row 3:        out = (B3 * w   + B2 * A3.z) + (B1 * A3.y + B0 * A3.x)     w = (A3.w & mask.w) | one.w
// (vmsum3fp's fourth product is +0, and it is added: it turns a -0 into +0.) The fourth word of each output row is the
// row's OLD FIRST word of out, as the original's merges leave it. Every load comes before the first result's store; the
// in-place form first stores A3 with its w replaced, which only its own later loads could see, and they do not use a w.
// Flush mode on before the multiplies, as there. Declined: ranges that wrap. Scratch left alone: r5-r10, v0-v13.
namespace tt {
template <class S>
[[gnu::always_inline]] inline bool Product34(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s,
                                             uint32_t which, uint32_t out, uint32_t a, uint32_t b) {
  out &= ~15u;
  a &= ~15u;
  b &= ~15u;
  if (!detail::Straight(out, 64) || !detail::Straight(a, 64) || !detail::Straight(b, 64)) [[unlikely]] return false;
  s.Hand(which, 64);
  const uint8_t* const pa = ::banjo::hot::Raw(base, a);
  const uint8_t* const pb = ::banjo::hot::Raw(base, b);
  uint8_t* const d = ::banjo::hot::Raw(base, out);
  const uint32_t w_bits = (Be32(pa + 60) & LdW(base, 0x82629FCCu)) | LdW(base, 0x82629FBCu);
  const F4 a0 = Ld4(pa), a1 = Ld4(pa + 16), a2 = Ld4(pa + 32), a3 = Ld4(pa + 48);
  const F4 b0 = Ld4(pb), b1 = Ld4(pb + 16), b2 = Ld4(pb + 32), b3 = Ld4(pb + 48);
  const F4 o0 = Ld4(d), o1 = Ld4(d + 16), o2 = Ld4(d + 32), o3 = Ld4(d + 48);
  ctx.fpscr.enableFlushMode();
  const F4 zero = Splat(0.0f);
  const auto row3 = [&](F4 v) { return ((b2 * Splat(v[2])) + zero) + ((b1 * Splat(v[1])) + (b0 * Splat(v[0]))); };
  // The old first word goes in as bits: it may be anything.
  const auto with = [](F4 r, F4 old) {
    using U4 = uint32_t __attribute__((vector_size(16)));
    return F4(__builtin_shufflevector(U4(r), U4(old), 0, 1, 2, 4));
  };
  const F4 r0 = with(row3(a0), o0), r1 = with(row3(a1), o1), r2 = with(row3(a2), o2);
  const F4 r3 = with(((b3 * Splat(std::bit_cast<float>(w_bits))) + (b2 * Splat(a3[2]))) +
                         ((b1 * Splat(a3[1])) + (b0 * Splat(a3[0]))),
                     o3);
  if (!s.Note(out, 64)) [[unlikely]] return true;
  ::banjo::hot::Card(base, out, 64);
  St4(d, r0);
  St4(d + 16, r1);
  St4(d + 32, r2);
  St4(d + 48, r3);
  return true;
}
}  // namespace tt

namespace n_820DECA8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!tt::On(kN820DECA8)) [[unlikely]] return false;
  return tt::Product34(ctx, base, s, kN820DECA8, ctx.r3.u32, ctx.r4.u32, ctx.r5.u32);
}
}  // namespace n_820DECA8

namespace n_820C3AD8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  if (!tt::On(kN820C3AD8)) [[unlikely]] return false;
  return tt::Product34(ctx, base, s, kN820C3AD8, ctx.r3.u32, ctx.r3.u32, ctx.r4.u32);
}
}  // namespace n_820C3AD8
