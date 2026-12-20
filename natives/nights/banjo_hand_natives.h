// From nights-nx-ult's app/src/cpu/hot/banjo_hand_natives.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
#include <rex/ppc/context.h>
#include <rex/ppc/diet_ops.h>

namespace banjo::hand {

// The natives' own keys (banjo_hot_guest.cpp), each read once: 0 not read yet, 1 off, 2 on.
// katamari-nx: kMatCopy / kMatMul / kMatTranslation are Beautiful Katamari's (the end of this file); kMemset serves its
// C runtime memset too. N&B's other natives stay for reference: hand.txt does not list them here, so they never compile.
// nights-nx (2026-11-22): NiGHTS's hand.txt lists its memcpy / memset (n_824FBC50 / n_824FBB50: N&B's natives at
// NiGHTS's addresses) and its own kTransforms / kBufferReset; Katamari's stay unlisted, as N&B's did for Katamari.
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
  kTransforms = 24,  // nights-nx (2026-10-29): NiGHTS's matrix-stack transforms, sub_822D9CB0 / sub_822D9DD8
  kBufferReset = 25,  // nights-nx (2026-10-29): NiGHTS's float-buffer reset, sub_823EAFD8
  kNatives = 26
};
extern uint8_t g_state[kNatives];
uint8_t Init(uint32_t which);
[[gnu::always_inline]] inline bool On(uint32_t which) {
  const uint8_t state = g_state[which];
  if (state == 2) [[likely]] return true;
  return state == 0 && Init(which) == 2;
}

// sub_824FBC50 - XDK C runtime memcpy: r3 = dst, r4 = src, r5 = n (its 32-bit part); returns r3 as it came.
//
// The original stores r3 at -8(r1) first (a real store: it reloads r3 from there at every return), then copies
// FORWARD: a byte head up to 8-byte dst alignment, then 128-byte blocks / doublewords / words / bytes chosen by the
// alignment of src; dcbt / dcbtst are hints. Facts used:
//   * every size and address is the 32-bit part (cmplw, rlwinm, ea = u32 + u32);
//   * no loop reads past src + n or writes past dst + n;
//   * within each unit all loads precede its stores and units run upward: for dst <= src the result is memmove's,
//     for ranges that do not overlap a plain copy. For dst > src with dst - src < n the forward copy smears bytes it
//     already copied: DECLINED;
//   * n == 0 copies nothing (the save of r3 still happens).
// Also declined: ranges that wrap around 4 GB, and a destination that covers the save slot (the original would then
// return what was copied over it).
// Scratch the original leaves and this does not reproduce (hand.txt): r0, r4-r12.
namespace n_824FBC50 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kMemcpy)) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, src = ctx.r4.u32, n = ctx.r5.u32, slot = ctx.r1.u32 - 8u;
  s.Hand(kMemcpy, n);
  if (n) {
    if (uint32_t(dst - src - 1u) < n - 1u) [[unlikely]] return false;  // dst > src, dst - src < n
    if (!detail::Straight(dst, n) || !detail::Straight(src, n)) [[unlikely]] return false;
    if (uint64_t(uint32_t(slot + 7u - dst)) < uint64_t(n) + 7u) [[unlikely]] return false;  // dst covers the slot
  }
  if (!s.Note(slot, 8)) [[unlikely]] return true;
  const uint64_t saved = __builtin_bswap64(ctx.r3.u64);
  std::memcpy(::banjo::hot::Raw(base, slot), &saved, 8);
  if (n == 0) return true;
  if (!s.Note(dst, n)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, n);
  uint8_t* d = ::banjo::hot::Raw(base, dst);
  const uint8_t* p = ::banjo::hot::Raw(base, src);
  if (n <= 64) {
    detail::CopySmall(d, p, n);
  } else if (n <= 128) {
    detail::CopyMedium(d, p, n);
  } else if (uint32_t(src - dst) < n) {
    std::memmove(d, p, n);  // dst < src (or equal), overlapping: the forward copy is memmove
  } else {
    std::memcpy(d, p, n);
  }
  return true;
}

}  // namespace n_824FBC50

// sub_824FBB50 - XDK C runtime memset: r3 = dst, r4 = value (its low byte), r5 = n; r3 is not written.
//
// The original (ori r6,r3,0; ctr = n + 1): single bytes until r6 is 4-aligned or n is used up, the low byte of r4
// replicated into a word, 16-byte blocks of four stw, up to three stw, up to three stb. Every store writes that byte,
// each byte of [dst, dst + n) exactly once, nothing outside, and nothing is read. Facts used:
//   * ctr = r5 + 1 is 64-bit: with anything in the upper half of r5 the head loop could run past n: DECLINED;
//   * ranges that wrap around 4 GB are declined.
// Scratch not reproduced (hand.txt): r0, r4, r5, r6.
namespace n_824FBB50 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kMemset)) [[unlikely]] return false;
  if (ctx.r5.u64 >> 32) [[unlikely]] return false;
  const uint32_t dst = ctx.r3.u32, n = ctx.r5.u32;
  s.Hand(kMemset, n);
  if (n == 0) return true;
  if (!detail::Straight(dst, n)) [[unlikely]] return false;
  if (!s.Note(dst, n)) [[unlikely]] return true;
  ::banjo::hot::Card(base, dst, n);
  uint8_t* d = ::banjo::hot::Raw(base, dst);
  if (n <= 64) {
    detail::FillSmall(d, ctx.r4.u8, n);
  } else {
    std::memset(d, int(ctx.r4.u8), n);
  }
  return true;
}

}  // namespace n_824FBB50

// nights-nx (2026-10-29): NiGHTS's two matrix-stack transforms, called for every point and direction the game
// projects on the main thread (emulator ARM profile, gameplay: 4.0 % and 1.9 % of its samples, ranks 3 and 6):
//   sub_822D9CB0: r3 = object, r4 = float3 in, r5 = float3 out. The matrix stack is the word at r3 + 4 (64-byte
//                 matrices, the top's index at stack + 4096; an index of 63 or more means guest address 0). The point
//                 (x, y, z, 1) times the top matrix, rows summed as x m0 + (y m1 + (z m2 + m3)), then divided by its
//                 w: vrefp (here, as in the generated code, 1 / w exactly) and two Newton-Raphson steps
//                 r' = r e + r with e = -(w r - 1), the first estimate kept when the refined one is a NaN (vsel).
//   sub_822D9DD8: the same object and arguments; the direction x m0 + (y m1 + z m2) (no translation, no divide).
// Both load the float3 with lvlx/lvrx (its fourth element is never used), the rows with lvlx/lvrx pairs inside
// [matrix, matrix + 64) (48 for the direction), store the three results with stvewx at r1 - 16, -12, -8, load them
// back as words and store those at r5 + 8, + 4, + 0. Facts used:
//   * the generated code computes lane by lane with separate multiplies and adds (-ffp-contract=off on the whole
//     target) after fpscr.enableFlushMode(); the same scalar operations in the same order and operand order give the
//     same bits (the host flushes denormals for scalar and vector single precision alike: FPCR.FZ, MXCSR FTZ/DAZ);
//     the negation is a sign flip in both (vxor with the sign bit);
//   * all loads precede all stores; the result reaches the stack slot and the destination, so a destination that
//     overlaps the slot is DECLINED, as are the early returns (r4, r5 or the stack 0), an index of 63 or more, a
//     stack pointer that is not word-aligned and addresses from 0xE0000000 (the physical views);
//   * the integer registers the original leaves in ctx are set as it leaves them (hand.txt exact=); its vector
//     registers (v0, v7-v13, v45-v63: volatile in the Xbox 360 calling convention) are scratch this does not reproduce.
//     r11 is not written: with non_argument_as_local the generated original keeps it in a C++ local, not in ctx.
namespace transforms {

[[gnu::always_inline]] inline uint32_t Word(const uint8_t* p) {
  uint32_t w;
  std::memcpy(&w, p, 4);
  return __builtin_bswap32(w);
}
[[gnu::always_inline]] inline float Float(const uint8_t* p) {
  const uint32_t w = Word(p);
  float f;
  std::memcpy(&f, &w, 4);
  return f;
}
[[gnu::always_inline]] inline uint32_t Bits(float f) {
  uint32_t w;
  std::memcpy(&w, &f, 4);
  return w;
}
[[gnu::always_inline]] inline void PutWord(uint8_t* p, uint32_t w) {
  w = __builtin_bswap32(w);
  std::memcpy(p, &w, 4);
}
[[gnu::always_inline]] inline bool Low(uint32_t a, uint32_t n) { return uint64_t(a) + n <= 0xE0000000ull; }

// The top matrix of the stack the object names, or 0 for a call this does not cover.
[[gnu::always_inline]] inline uint32_t Top(PPCContext& __restrict ctx, uint8_t* base) {
  const uint32_t src = ctx.r4.u32, dst = ctx.r5.u32, slot = ctx.r1.u32 - 16u;
  if (!src || !dst || (slot & 3u) || !Low(ctx.r3.u32 + 4u, 4)) [[unlikely]] return 0;
  const uint32_t stack = Word(base + uint32_t(ctx.r3.u32 + 4u));
  if (!stack || !Low(stack + 4096u, 4)) [[unlikely]] return 0;
  const int32_t index = int32_t(Word(base + uint32_t(stack + 4096u)));
  if (index >= 63 || index < 0) [[unlikely]] return 0;  // 63 or more: guest address 0; below 0: never seen
  const uint32_t matrix = stack + (uint32_t(index) << 6);
  if (!matrix || !Low(matrix, 64) || !Low(src, 12) || !Low(dst, 12) || !Low(slot, 12)) [[unlikely]] return 0;
  if (uint32_t(dst - slot + 11u) < 23u) [[unlikely]] return 0;  // [dst, dst + 12) meets [slot, slot + 12)
  return matrix;
}

// The three results to the stack slot and the destination, as the original's stvewx / lwz / stw leave them.
template <class S>
[[gnu::always_inline]] inline void Store(PPCContext& __restrict ctx, uint8_t* base, S& s, uint32_t x, uint32_t y,
                                         uint32_t z) {
  const uint32_t slot = ctx.r1.u32 - 16u, dst = ctx.r5.u32;
  if (!s.Note(slot, 12)) [[unlikely]] return;
  ::banjo::hot::Card(base, slot, 12);
  PutWord(base + slot, x);
  PutWord(base + slot + 4u, y);
  PutWord(base + slot + 8u, z);
  if (!s.Note(dst, 12)) [[unlikely]] return;
  ::banjo::hot::Card(base, dst, 12);
  PutWord(base + dst + 8u, z);
  PutWord(base + dst + 4u, y);
  PutWord(base + dst, x);
}

}  // namespace transforms

namespace n_822D9CB0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kTransforms)) [[unlikely]] return false;
  const uint32_t matrix = transforms::Top(ctx, base);
  if (!matrix) [[unlikely]] return false;
  s.Hand(kTransforms, 0);
  const uint8_t* p = base + ctx.r4.u32;
  const uint8_t* m = base + matrix;
  ctx.fpscr.enableFlushMode();
  const float x = transforms::Float(p), y = transforms::Float(p + 4), z = transforms::Float(p + 8);
  float v[4];
  for (int c = 0; c < 4; ++c) {
    float a = transforms::Float(m + 32 + 4 * c) * z + transforms::Float(m + 48 + 4 * c);
    a = y * transforms::Float(m + 16 + 4 * c) + a;
    v[c] = x * transforms::Float(m + 4 * c) + a;
  }
  const float w = v[3];
  const float r0 = 1.0f / w;
  const float e0 = -(w * r0 - 1.0f);
  const float r1 = r0 * e0 + r0;
  const float e1 = -(w * r1 - 1.0f);
  const float r2 = r1 * e1 + r1;
  const float r = r1 == r1 ? r2 : r0;
  const uint32_t rx = transforms::Bits(v[0] * r), ry = transforms::Bits(v[1] * r), rz = transforms::Bits(v[2] * r);
  transforms::Store(ctx, base, s, rx, ry, rz);
  ctx.r3.u64 = ctx.r1.u64 - 16;
  ctx.r4.u64 = ctx.r1.u64 - 16;
  ctx.r10.u64 = ctx.r1.u64 - 16;
  ctx.r6.u64 = ry;
  ctx.r7.u64 = rx;
  ctx.r8.u64 = rz;
  ctx.r9.u64 = 8;
  return true;
}

}  // namespace n_822D9CB0

namespace n_822D9DD8 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kTransforms)) [[unlikely]] return false;
  const uint32_t matrix = transforms::Top(ctx, base);
  if (!matrix) [[unlikely]] return false;
  s.Hand(kTransforms, 1);
  const uint8_t* p = base + ctx.r4.u32;
  const uint8_t* m = base + matrix;
  ctx.fpscr.enableFlushMode();
  const float x = transforms::Float(p), y = transforms::Float(p + 4), z = transforms::Float(p + 8);
  uint32_t v[3];
  for (int c = 0; c < 3; ++c) {
    float a = z * transforms::Float(m + 32 + 4 * c);
    a = y * transforms::Float(m + 16 + 4 * c) + a;
    v[c] = transforms::Bits(x * transforms::Float(m + 4 * c) + a);
  }
  transforms::Store(ctx, base, s, v[0], v[1], v[2]);
  ctx.r3.u64 = 4;
  ctx.r4.u64 = v[1];
  ctx.r6.u64 = v[0];
  ctx.r7.u64 = v[2];
  ctx.r8.u64 = 8;
  ctx.r9.u64 = ctx.r1.u64 - 16;
  ctx.r10.u64 = 16;
  return true;
}

}  // namespace n_822D9DD8

// sub_823EAFD8 - nights-nx (2026-10-29): resets up to 16 float buffers of a block (the second game thread's hottest
// function in the emulator ARM profile: 26 % of its samples). r3 = block: count at +64, the buffers' length in floats
// at +72, buffer pointers at +0 + 4 i, a flag byte per buffer at +80 + i. For i < min(count, 16): length at +72
// stored back as it was, buffer[0] = the float at 0x82035340, buffer[1 .. length) = the float at 0x820007CC (lfs /
// stfs through the double registers f13 / f0), flag i = 0 (r7). Facts used:
//   * the length and the count are loaded again after every store: a buffer that meets [block, block + 96) (pointers,
//     count, length, flags) is DECLINED, so both stay what they were and the loop is the plain fill here;
//   * a buffer is filled before the next one's pointer is read: buffers that overlap each other end as here (the
//     same order);
//   * the floats are converted as the generated code converts them (rex::ppc::SingleToDoubleAnyMode and back);
//   * a count of 0 (the early return) is declined; every register the original writes in ctx is set as it leaves it
//     (r11 and f0 are C++ locals of the generated code under non_argument_as_local: not written here either).
namespace n_823EAFD8 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kBufferReset)) [[unlikely]] return false;
  const uint32_t block = ctx.r3.u32;
  if (!transforms::Low(block, 96) || (block & 3u)) [[unlikely]] return false;
  const uint8_t* b = base + block;
  const uint32_t count = transforms::Word(b + 64), length = transforms::Word(b + 72);
  if (count == 0) [[unlikely]] return false;
  const uint32_t buffers = count < 16 ? count : 16;
  const uint32_t stores = length > 1 ? length : 1;
  if (stores > 0x04000000u) [[unlikely]] return false;
  for (uint32_t i = 0; i < buffers; ++i) {
    const uint32_t p = transforms::Word(b + 4 * i);
    if (!transforms::Low(p, 4 * stores)) [[unlikely]] return false;
    if (uint64_t(p) + 4 * stores > block && p < block + 96u) [[unlikely]] return false;
  }
  s.Hand(kBufferReset, length);
  const double f13 = rex::ppc::SingleToDoubleAnyMode(transforms::Word(base + 0x82035340u));
  const double f0 = rex::ppc::SingleToDoubleAnyMode(transforms::Word(base + 0x820007CCu));
  const uint32_t first = __builtin_bswap32(transforms::Bits(rex::ppc::DoubleToSingleAnyMode(f13)));
  const uint32_t rest = __builtin_bswap32(transforms::Bits(rex::ppc::DoubleToSingleAnyMode(f0)));
  uint32_t last = 0;
  for (uint32_t i = 0; i < buffers; ++i) {
    if (!s.Note(block + 72u, 4)) [[unlikely]] return true;
    ::banjo::hot::Card(base, block + 72u, 4);  // the length stored back unchanged
    const uint32_t p = transforms::Word(b + 4 * i);
    if (!s.Note(p, 4 * stores)) [[unlikely]] return true;
    ::banjo::hot::Card(base, p, 4 * stores);
    uint8_t* d = base + p;
    std::memcpy(d, &first, 4);
    uint32_t k = 1;
#if defined(__aarch64__)
    const uint32x4_t r4 = vdupq_n_u32(rest);
    for (; k + 4 <= stores; k += 4) vst1q_u8(d + 4 * k, vreinterpretq_u8_u32(r4));
#endif
    for (; k < stores; ++k) std::memcpy(d + 4 * k, &rest, 4);
    if (!s.Note(block + 80u + i, 1)) [[unlikely]] return true;
    ::banjo::hot::Card(base, block + 80u + i, 1);
    base[block + 80u + i] = 0;
    last = p + 4 * (stores - 1);
  }
  ctx.f13.f64 = f13;
  ctx.r6.u64 = length;
  ctx.r7.u64 = 0;
  ctx.r8.u64 = ctx.r3.u64 + 4ull * count;
  ctx.r9.u64 = count;
  ctx.r10.u64 = last;
  return true;
}

}  // namespace n_823EAFD8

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

// sub_827E7A40 - Beautiful Katamari's XDK C runtime memset: the same 40 instructions as banjo-nx's sub_82C116F0
// (compared word for word, 2026-10-30), so the same native (n_82C116F0 above) under the banjo_hand_memset key.
namespace n_827E7A40 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return n_824FBB50::Native(ctx, base, s);  // nights-nx: N&B's native, at NiGHTS's address
}

}  // namespace n_827E7A40

// ---------------------------------------------------------------------------------------------------------------------
// katamari-nx (2026-10-30 evening): five more, chosen from the Ryujinx (ARM) profile of the package rc1
// (docs/katamari-notes.md, "Hot functions on ARM").

// sub_827E6F50 - Beautiful Katamari's XDK C runtime memcpy. Another XDK build than N&B's sub_82C111C0 (the block loops
// are scheduled differently), with the same contract, read from its 278 instructions: `std r3,-8(r1)` first and
// `ld r3,-8(r1)` at each of its four returns; a byte or word head up to 8-byte destination alignment, then 128-byte
// blocks, doublewords, words or bytes by the source's alignment, every unit's loads ahead of its stores and the units
// upward (for dst <= src the result is memmove's); sizes and addresses their 32-bit parts. So banjo-nx's native
// (n_82C111C0, sa2-nx's) under the banjo_hand_memcpy key: it declines a forward overlap, ranges that wrap and a
// destination over the save slot, writes the slot as the original does and leaves r3 as the original returns it.
namespace n_827E6F50 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return n_824FBC50::Native(ctx, base, s);  // nights-nx: N&B's native, at NiGHTS's address
}

}  // namespace n_827E6F50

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

}  // namespace banjo::hand

// ---- nights-nx

namespace banjo::hand {

// The natives' own keys (banjo_hot_guest.cpp), each read once: 0 not read yet, 1 off, 2 on.
enum : uint32_t {
  kMemcpy = 0, kMemset = 1, kConstants = 2, kFlush = 3, kAudioFilter = 4, kXAudioMix = 5, kTransforms = 6, kBufferReset = 7,
  kNatives = 8
};
extern uint8_t g_state[kNatives];
uint8_t Init(uint32_t which);
[[gnu::always_inline]] inline bool On(uint32_t which) {
  const uint8_t state = g_state[which];
  if (state == 2) [[likely]] return true;
  return state == 0 && Init(which) == 2;
}

namespace n_8222CB90 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) {
  return flush::Runs<S, 4, 144>(ctx, base, s);
}
}  // namespace n_8222CB90

}  // namespace banjo::hand
