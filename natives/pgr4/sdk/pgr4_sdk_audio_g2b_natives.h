// Project Gotham Racing 4 (XDK 2.0.6132, title 4D5307F9): hand-written natives of the XAudio library's glue code (slice G2 remainder (G2b), 0x82916000
// to 0x8291E000: accessors and setters, adjustor thunks, the effect parameter code, the voice / context lock wrappers, the worker
// thread's helpers and the voice category volume entry). Sample loops are not here.
//
// EXACT natives: the same guest bytes written (stores recorded first with s.Note, store cards marked), the same result
// registers (hand_lines.txt: exact=), the same calls: guest callees through C::sub_X / C::__imp__sub_X / C::__imp__<kernel
// import>, in the original's order and with its arguments (r1 is moved to the original's frame while a callee runs, the
// words the callee reads from that frame are written), indirect calls (bctr / bctrl) at the original's point with the
// target read at that moment. A native for a function that makes calls is `template <class C, class S> Native(ctx, base, s)`,
// the others `template <class S>`. A native returns false (declines, nothing written, nothing called) only where it says so;
// returning true with s.Stopped() means the guard's logged run was ended at a call (the tree's convention).
//
// Not reproduced (dead after the return): the scratch registers the original leaves behind (hand_lines.txt lists the registers
// a caller can read), the original's own frame below the caller's r1 (saved registers, the link register word, scratch).
//
// Kill switches, all default on: -DPGR4_SDK_AUDIO_G2B_OFF=1 (every native here) or -DPGR4_SDK_AUDIO_G2B_OFF_<ADDRESS>=1.
#pragma once

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <rex/ppc/diet_ops.h>

#include <rex/ppc/context.h>
#include <simde/x86/sse2.h>
#include "cpu/banjo_hot_common.h"

#ifndef PGR4_SDK_AUDIO_G2B_OFF
#define PGR4_SDK_AUDIO_G2B_OFF 0
#endif

#ifdef PGR4_CALL_VIRTUAL
#define G2B_CALL_VIRTUAL(fn) PGR4_CALL_VIRTUAL(fn)
#else
#define G2B_CALL_VIRTUAL(fn) REX_CALL_INDIRECT_FUNC(fn)
#endif

namespace banjo::hand {

namespace pgr4_sdk_audio_g2b {

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;
using s32 = int32_t;
using i64 = int64_t;

[[gnu::always_inline]] inline u32 LdW(u8* base, u32 a) { u32 v; std::memcpy(&v, ::banjo::hot::Raw(base, a), 4); return __builtin_bswap32(v); }
[[gnu::always_inline]] inline u32 LdH(u8* base, u32 a) { uint16_t v; std::memcpy(&v, ::banjo::hot::Raw(base, a), 2); return __builtin_bswap16(v); }
[[gnu::always_inline]] inline u32 LdB(u8* base, u32 a) { return *::banjo::hot::Raw(base, a); }
// A guest store: recorded first (false = the guard's run is over: the native returns true at once), then made, then the
// page's store card marked (the generated code's REX_STORE_*_C). The S forms are the stack's: no card (REX_STORE_D_U32).
template <class S> [[gnu::always_inline]] inline bool StW(S& s, u8* base, u32 a, u32 v) {
  if (!s.Note(a, 4)) [[unlikely]] return false;
  v = __builtin_bswap32(v); std::memcpy(::banjo::hot::Raw(base, a), &v, 4); ::banjo::hot::Card(base, a, 1); return true;
}
template <class S> [[gnu::always_inline]] inline bool StH(S& s, u8* base, u32 a, u32 v) {
  if (!s.Note(a, 2)) [[unlikely]] return false;
  const uint16_t h = __builtin_bswap16(uint16_t(v)); std::memcpy(::banjo::hot::Raw(base, a), &h, 2); ::banjo::hot::Card(base, a, 1); return true;
}
template <class S> [[gnu::always_inline]] inline bool StB(S& s, u8* base, u32 a, u32 v) {
  if (!s.Note(a, 1)) [[unlikely]] return false;
  *::banjo::hot::Raw(base, a) = u8(v); ::banjo::hot::Card(base, a, 1); return true;
}
template <class S> [[gnu::always_inline]] inline bool StD(S& s, u8* base, u32 a, u64 v) {
  if (!s.Note(a, 8)) [[unlikely]] return false;
  v = __builtin_bswap64(v); std::memcpy(::banjo::hot::Raw(base, a), &v, 8); ::banjo::hot::Card(base, a, 1); return true;
}
template <class S> [[gnu::always_inline]] inline bool StWs(S& s, u8* base, u32 a, u32 v) {
  if (!s.Note(a, 4)) [[unlikely]] return false;
  v = __builtin_bswap32(v); std::memcpy(::banjo::hot::Raw(base, a), &v, 4); return true;
}
template <class S> [[gnu::always_inline]] inline bool StBs(S& s, u8* base, u32 a, u32 v) {
  if (!s.Note(a, 1)) [[unlikely]] return false;
  *::banjo::hot::Raw(base, a) = u8(v); return true;
}
template <class S> [[gnu::always_inline]] inline bool StDs(S& s, u8* base, u32 a, u64 v) {
  if (!s.Note(a, 8)) [[unlikely]] return false;
  v = __builtin_bswap64(v); std::memcpy(::banjo::hot::Raw(base, a), &v, 8); return true;
}
[[gnu::always_inline]] inline u64 LdD(u8* base, u32 a) { u64 v; std::memcpy(&v, ::banjo::hot::Raw(base, a), 8); return __builtin_bswap64(v); }
// stfs of a loaded single's bits (lfs then stfs: a signalling NaN is quieted), and the float load as the generated code makes it
[[gnu::always_inline]] inline u32 QuietBits(u32 w) { return rex::ppc::QuietSingleBits(w); }

// a `lis` constant in a register: sign-extended to 64 bits as the generated code has it
[[gnu::always_inline]] constexpr u64 SX(u32 v) { return u64(int64_t(int32_t(v))); }

#define G2B_ST(call) do { if (!(call)) [[unlikely]] return true; } while (0)


// rlwinm-style helpers (IBM bit numbering: bit 0 is the most significant of 32)
[[gnu::always_inline]] constexpr u32 Rotl(u32 x, unsigned n) { n &= 31u; return n ? (x << n) | (x >> (32u - n)) : x; }
[[gnu::always_inline]] constexpr u32 MaskBits(unsigned mb, unsigned me) {  // mb <= me (no wrap)
  const u32 hi = 0xFFFFFFFFu >> mb;
  const u32 lo = 0xFFFFFFFFu << (31u - me);
  return hi & lo;
}
[[gnu::always_inline]] constexpr u32 Rlwinm(u32 x, unsigned sh, unsigned mb, unsigned me) { return Rotl(x, sh) & MaskBits(mb, me); }

// the 96-byte entry of the voice / context array: obj + 8 holds the array, the index is the low 32 bits of r4 (idx * 96 as
// the original's three shifts and adds make it)
[[gnu::always_inline]] inline u32 EntAddr(u8* base, u32 obj, u32 idx) { return idx * 96u + LdW(base, obj + 8u); }

#define G2B_ENTER(N) \
  const u32 sp0 = ctx.r1.u32, sp1 = sp0 - (N); \
  { bool ok_ = true; REX_CHAIN_STORE(ok_ = StWs(s, base, sp1, sp0)); if (!ok_) [[unlikely]] return true; } \
  ctx.r1.u32 = sp1
#define G2B_LEAVE() ctx.r1.u32 = sp0
#define G2B_CALL(x) do { x; if (s.Stopped()) [[unlikely]] return true; } while (0)
#define G2B_VCALL(t) do { if (s.Open()) [[unlikely]] return true; G2B_CALL_VIRTUAL(t); } while (0)

constexpr u64 kEFail = 0xFFFFFFFF80004005ull;      // lis r3,-32768; ori r3,r3,16389
constexpr u64 kENotImpl = 0xFFFFFFFF80004001ull;   // ... 16385
constexpr u64 kEAbort = 0xFFFFFFFF80004004ull;     // ... 16388
constexpr u64 kEInvalidArg = 0xFFFFFFFF80070057ull;  // lis r3,-32761; ori r3,r3,87 (sign-extended)
constexpr u64 kEOutOfMemory = 0xFFFFFFFF8007000Eull; // ... 14
constexpr u64 kEAccessDenied = 0xFFFFFFFF80070005ull; // lis r3,-32761; ori r3,r3,5

#define G2B_MEMSET_CONST(n, call) do { if (s.Open()) [[unlikely]] return true; REX_MEMSET_CONST(n, call); if (s.Stopped()) [[unlikely]] return true; } while (0)
// A constant-size memcpy / memset call as the generated code makes it: REX_MEMCPY_CONST copies inline when it can (and writes the stack slot r1-8
// the original's memcpy saves r3 in), else makes the call. A guarded (Logged) run ends before it (the inline copy is not recorded).
#define G2B_MEMCPY_CONST(n, call) do { if (s.Open()) [[unlikely]] return true; REX_MEMCPY_CONST(n, call); if (s.Stopped()) [[unlikely]] return true; } while (0)
// ---------------------------------------------------------------------------------------------------------------------
// The longer functions of this slice: the voice object's constructor and descriptor set-up, the reverb's parameter
// set-up, the two voice update passes and the engine's shutdown pass. Each is written from what the function does
// (2026-12-17): the fields it reads, the calls it makes and the order of its loads and stores. A load is repeated where
// the original reads a word again after a store or a call, because a callee or another thread may have changed it.
// ---------------------------------------------------------------------------------------------------------------------
constexpr u32 kEngine = 0x82CAD284u;    // the word that holds the engine object
constexpr u32 kLock = 0x82CAD214u;      // the library's spin lock: +4 the nesting depth, +8 the owning thread (r13), +12 the IRQL to go back to
// stfs of a computed single to a heap object: recorded, stored big-endian, the card marked (the generated code's REX_STORE_D_F32BE_C)
#define G2B_STF(a, v) do { const u32 a_ = u32(a); if (!s.Note(a_, 4)) [[unlikely]] return true; REX_STORE_D_F32BE(a_, 0, v); ::banjo::hot::Card(base, a_, 1); } while (0)
#define G2B_CALL_B(x) do { x; if (s.Stopped()) [[unlikely]] return false; } while (0)

// lvlx: the sixteen bytes from `a` to the end of its 16-byte block, left-justified (the code generator's form).
[[gnu::always_inline]] inline simde__m128i LoadLeft(u8* base, u32 a) {
  return REX_SHUFFLE_TABLE(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(a & ~0xFu)), &VectorMaskL[(a & 0xFu) * 16]);
}
// vexptefp as the code generator writes it out: 2^x as a fifth-degree polynomial of x's fraction times 2^floor(x).
[[gnu::always_inline]] inline simde__m128 Pow2Estimate(simde__m128 x) {
  const simde__m128 whole = simde_mm_round_ps(x, SIMDE_MM_FROUND_TO_NEG_INF | SIMDE_MM_FROUND_NO_EXC);
  const simde__m128 f = simde_mm_sub_ps(x, whole);
  simde__m128 p = simde_mm_set1_ps(1.8775767e-3f);
  p = REX_VMADDFP(p, f, simde_mm_set1_ps(8.9893397e-3f));
  p = REX_VMADDFP(p, f, simde_mm_set1_ps(5.5826318e-2f));
  p = REX_VMADDFP(p, f, simde_mm_set1_ps(2.4015361e-1f));
  p = REX_VMADDFP(p, f, simde_mm_set1_ps(6.9315308e-1f));
  p = REX_VMADDFP(p, f, simde_mm_set1_ps(1.0f));
  const simde__m128i scale = simde_mm_slli_epi32(simde_mm_add_epi32(simde_mm_cvttps_epi32(whole), simde_mm_set1_epi32(127)), 23);
  return simde_mm_mul_ps(p, simde_mm_castsi128_ps(scale));
}

// The library's spin locks (the global one at kLock and one in each voice object): +4 the nesting depth, +8 the owning thread (r13), +12
// the IRQL to go back to. `lock` is the register value the original passes to the kernel (its low word is the address).
// SpinEnterAt: KeRaiseIrqlToDpcLevel; unless this thread owns the lock already: KeAcquireSpinLockAtRaisedIrql, the owner and the IRQL byte
// stored, the depth read again; then depth + 1 stored. `depth` is the stored depth. `irql` is the level a release that follows at once
// lowers to without reading the byte again: the raise's result when the lock was taken here, else the stored byte.
// These helpers return false when the guard's logged run has ended (the native then returns true at once).
template <class C, class S>
[[gnu::always_inline]] inline bool SpinEnterAt(PPCContext& __restrict ctx, u8* base, S& s, u64 lock, u32& depth, u64& irql) {
  const u32 at = u32(lock);
  G2B_CALL_B(C::__imp__KeRaiseIrqlToDpcLevel(ctx, base, s));
  const u64 raised = ctx.r3.u64;
  const u32 me = ctx.r13.u32;
  u32 d = LdW(base, at + 4u);
  if (d != 0 && me == LdW(base, at + 8u)) {
    irql = LdB(base, at + 12u);
  } else {
    ctx.r3.u64 = lock;
    G2B_CALL_B(C::__imp__KeAcquireSpinLockAtRaisedIrql(ctx, base, s));
    if (!StW(s, base, at + 8u, me)) return false;
    if (!StB(s, base, at + 12u, u32(raised))) return false;
    d = LdW(base, at + 4u);
    irql = raised;
  }
  d += 1u;
  if (!StW(s, base, at + 4u, d)) return false;
  depth = d;
  return true;
}
// The release at depth zero: the IRQL byte and the owner cleared, KeReleaseSpinLockFromRaisedIrql, KfLowerIrql(irql).
template <class C, class S>
[[gnu::always_inline]] inline bool SpinReleaseAt(PPCContext& __restrict ctx, u8* base, S& s, u64 lock, u64 irql) {
  const u32 at = u32(lock);
  ctx.r3.u64 = lock;
  if (!StB(s, base, at + 12u, 0)) return false;
  if (!StW(s, base, at + 8u, 0)) return false;
  G2B_CALL_B(C::__imp__KeReleaseSpinLockFromRaisedIrql(ctx, base, s));
  ctx.r3.u64 = irql;
  G2B_CALL_B(C::__imp__KfLowerIrql(ctx, base, s));
  return true;
}
// Leave with the depth and the owner the original has in hand at that point (`depth` becomes what its register holds afterwards): nothing
// at depth zero or when another thread owns the lock; else depth - 1 stored and, at zero, the release with the IRQL byte read now.
// `reread`: the original reads the depth word again after a release.
template <class C, class S>
[[gnu::always_inline]] inline bool SpinLeaveWithAt(PPCContext& __restrict ctx, u8* base, S& s, u64 lock, u32& depth, u32 owner, bool reread) {
  const u32 at = u32(lock);
  if (depth == 0 || ctx.r13.u32 != owner) return true;
  depth -= 1u;
  if (!StW(s, base, at + 4u, depth)) return false;
  if (depth != 0) return true;
  const u64 irql = LdB(base, at + 12u);
  if (!SpinReleaseAt<C>(ctx, base, s, lock, irql)) return false;
  if (reread) depth = LdW(base, at + 4u);
  return true;
}
// The usual leave: the depth and the owner are read now.
template <class C, class S>
[[gnu::always_inline]] inline bool SpinLeaveNowAt(PPCContext& __restrict ctx, u8* base, S& s, u64 lock) {
  u32 depth = LdW(base, u32(lock) + 4u);
  return SpinLeaveWithAt<C>(ctx, base, s, lock, depth, LdW(base, u32(lock) + 8u), false);
}
// The leave right after an enter, nothing in between: the depth, the owner (this thread) and the IRQL are still in registers.
template <class C, class S>
[[gnu::always_inline]] inline bool SpinLeaveHeldAt(PPCContext& __restrict ctx, u8* base, S& s, u64 lock, u32 depth, u64 irql) {
  if (depth == 0) return true;
  depth -= 1u;
  if (!StW(s, base, u32(lock) + 4u, depth)) return false;
  if (depth != 0) return true;
  return SpinReleaseAt<C>(ctx, base, s, lock, irql);
}
// The same for the global lock.
template <class C, class S>
[[gnu::always_inline]] inline bool SpinEnter(PPCContext& __restrict ctx, u8* base, S& s, u32& depth, u64& irql) {
  return SpinEnterAt<C>(ctx, base, s, SX(kLock), depth, irql);
}
template <class C, class S>
[[gnu::always_inline]] inline bool SpinLeaveWith(PPCContext& __restrict ctx, u8* base, S& s, u32& depth, u32 owner, bool reread) {
  return SpinLeaveWithAt<C>(ctx, base, s, SX(kLock), depth, owner, reread);
}
template <class C, class S>
[[gnu::always_inline]] inline bool SpinLeave(PPCContext& __restrict ctx, u8* base, S& s, u32& depth, bool reread) {
  return SpinLeaveWithAt<C>(ctx, base, s, SX(kLock), depth, LdW(base, kLock + 8u), reread);
}
template <class C, class S>
[[gnu::always_inline]] inline bool SpinLeaveHeld(PPCContext& __restrict ctx, u8* base, S& s, u32 depth, u64 irql) {
  return SpinLeaveHeldAt<C>(ctx, base, s, SX(kLock), depth, irql);
}
// Empties a work list under the spin lock: sub_82913490(list, 0, 1) takes the next item with the lock held; the lock is given back before the
// item's slot 3 (offset 12) is called and taken again before the next one is asked for.
template <class C, class S>
[[gnu::always_inline]] inline bool DrainList(PPCContext& __restrict ctx, u8* base, S& s, u64 list) {
  for (;;) {
    u32 depth = 0;
    u64 irql = 0;
    if (!SpinEnter<C>(ctx, base, s, depth, irql)) return false;
    ctx.r5.s64 = 1;
    ctx.r4.s64 = 0;
    ctx.r3.u64 = list;
    G2B_CALL_B(C::__imp__sub_82913490(ctx, base, s));
    const u64 item = ctx.r3.u64;
    if (!SpinLeaveHeld<C>(ctx, base, s, depth, irql)) return false;
    if (u32(item) == 0) return true;
    ctx.r3.u64 = item;
    if (s.Open()) [[unlikely]] return false;
    G2B_CALL_VIRTUAL(LdW(base, LdW(base, u32(item)) + 12u));
  }
}
// The rest of a source step's output block is silenced: the step record at `step` has the output pointer at +20, the block's frames at +24,
// the frames made so far at +28 and the channel count byte at +13; each channel's 1024-byte row gets the unfilled frames zeroed
// (sub_828D8CA0, the C runtime's memset). `rest` receives the unfilled frames.
template <class C, class S>
[[gnu::always_inline]] inline bool SilenceRest(PPCContext& __restrict ctx, u8* base, S& s, u32 step, u32& rest) {
  const u32 made = LdW(base, step + 28u);
  const u32 frames = LdW(base, step + 24u);
  u32 channels = LdB(base, step + 13u);
  rest = frames - made;
  if (rest == 0 || channels == 0) return true;
  u64 row = u32(made << 2);
  do {
    ctx.r5.u64 = u32(rest << 2);
    ctx.r4.s64 = 0;
    ctx.r3.u64 = row + LdW(base, step + 20u);
    G2B_CALL_B(C::sub_828D8CA0(ctx, base, s));
    channels -= 1u;
    row += 1024u;
  } while (channels != 0);
  return true;
}

// sub_82916E20: the reverb effect's default set-up (this: the effect's state, about 290 KB). It is one long list of stores with no
// decisions in it: the vtable word, the public parameters (delay counts, the 48000 Hz rate, the levels), and then, record by record,
// every delay line, all-pass and filter stage of the reverb network: its length in samples, its coefficients and a cleared position,
// each record finished by the library's routine that clears that kind of delay line (sub_82915CF8 / D60 / DC8 / E30 / E98 / F00 /
// F68) or, for the two shelving filters, by sub_82915B90, which derives their coefficients from half the sample rate. Four feedback
// gains are 10^0 (the C runtime's pow, as the original calls it) times 0.9999. The values are the image's own constants, read from
// the image at run time; the list below gives each store in the original's order (the steps were tabulated from the listing by
// natives-work/pgr4/real/g2b/sym.py and gen6E20.py). Returns this.
//   W: a word.  K: a single taken over bit for bit.  D: a single stored from a double.  Wide / Single: a single's bits as a double.
#define W(off, v) G2B_ST(StW(s, base, self + (off), (v)))
#define K(off, single_bits) G2B_ST(StW(s, base, self + (off), QuietBits(single_bits)))
#define D(off, value) G2B_STF(self + (off), (value))
#define Wide(single_bits) rex::ppc::SingleToDoublePure(single_bits)
#define Single(single_bits) double(std::bit_cast<float>(u32(single_bits)))
namespace n_82916E20 {

#if PGR4_SDK_AUDIO_G2B_OFF || defined(PGR4_SDK_AUDIO_G2B_OFF_82916E20)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  // the image's single-precision constants this function reads, named by their values
  constexpr u32 kMinus0_5 = 0x82001088u;
  constexpr u32 k0_3 = 0x82001260u;
  constexpr u32 k0_05 = 0x82001290u;
  constexpr u32 kMinus0_375 = 0x821F792Cu;
  constexpr u32 k5000 = 0x8224562Cu;
  constexpr u32 k0 = 0x82245630u;
  constexpr u32 k1 = 0x82245634u;
  constexpr u32 k100 = 0x82245638u;
  constexpr u32 k48000 = 0x8224563Cu;
  constexpr u32 k0_2 = 0x82245640u;
  constexpr u32 k0_4 = 0x82245644u;
  constexpr u32 kMinus0_001 = 0x82245648u;
  constexpr u32 k0_375 = 0x8224564Cu;
  constexpr u32 k0_6 = 0x82245654u;
  constexpr u32 kMinus0_7 = 0x82245664u;
  constexpr u32 k0_04375 = 0x82245668u;
  constexpr u32 kMinus0_0125 = 0x8224566Cu;
  constexpr u32 kMinus0_0675 = 0x82245670u;
  constexpr u32 kMinus0_99845 = 0x82245674u;
  constexpr u32 k0_23906 = 0x82245678u;
  constexpr u32 k0_98453 = 0x8224567Cu;
  constexpr u32 kMinus0_0901 = 0x82245680u;
  constexpr u32 k0_2006 = 0x82245684u;
  constexpr u32 k0_76094 = 0x82245688u;
  constexpr u32 k0_618 = 0x8224568Cu;
  constexpr u32 k0_9999 = 0x82245694u;
  constexpr u32 kMinus0_3 = 0x822456B8u;
  constexpr u32 k0_309 = 0x822456BCu;
  constexpr u32 kMinus0_309 = 0x82246330u;
  constexpr u32 kMinus0_618 = 0x82246334u;
  constexpr u32 k0_5 = 0x82258A18u;
  const u64 self64 = ctx.r3.u64;
  const u32 self = u32(self64);
  G2B_ENTER(304);
  W(0, 0x82245614u);
  K(56, LdW(base, k5000));
  W(4, 5u);
  W(8, 5u);
  K(60, LdW(base, k0));
  W(12, 6u);
  K(64, LdW(base, k0));
  W(16, 6u);
  K(68, LdW(base, k0));
  W(28, 8u);
  K(72, LdW(base, k0));
  W(32, 8u);
  K(76, LdW(base, k1));
  W(36, 8u);
  W(40, 4u);
  K(80, LdW(base, k100));
  W(44, 8u);
  K(84, LdW(base, k100));
  W(48, 4u);
  W(52, 5u);
  K(88, LdW(base, k48000));
  ctx.fpscr.disableFlushMode();
  D(92, Wide(LdW(base, k1)));
  ctx.f2.u64 = LdD(base, 0x820012A8u);
  ctx.f1.u64 = LdD(base, 0x821E4220u);
  G2B_CALL(C::sub_828D92F0(ctx, base, s));
  ctx.fpscr.disableFlushMode();
  const double level = double(float(ctx.f1.f64));
  D(96, level);
  W(100, 0u);
  K(104, LdW(base, k48000));
  K(108, LdW(base, k0));
  W(112, 40u);
  K(124, LdW(base, k0));
  W(116, 40u);
  W(120, 40u);
  K(132, LdW(base, k0));
  W(128, 0u);
  ctx.r3.u64 = self64 + 128u;
  G2B_CALL(C::__imp__sub_82915CF8(ctx, base, s));

  K(65672, LdW(base, k48000));
  K(65676, LdW(base, k0));
  W(65680, 40u);
  ctx.fpscr.disableFlushMode();
  D(65692, Wide(LdW(base, k0)));
  W(65684, 40u);
  W(65688, 40u);
  D(65700, Wide(LdW(base, k0)));
  W(65696, 0u);
  ctx.r3.u64 = self64 + 65696u;
  G2B_CALL(C::__imp__sub_82915CF8(ctx, base, s));

  const u32 rate_a = LdW(base, self + 88u);
  ctx.fpscr.disableFlushMode();
  const double half_rate_a = REX_FMULS(Wide(rate_a), Single(LdW(base, k0_5)));
  K(131240, rate_a);
  D(131244, half_rate_a);
  K(131248, LdW(base, k0));
  K(131252, LdW(base, k0));
  K(131264, LdW(base, k0));
  K(131268, LdW(base, k0));
  ctx.r3.u64 = self64 + 131240u;
  G2B_CALL(C::sub_82915B90(ctx, base, s));

  const u32 rate_b = LdW(base, self + 88u);
  ctx.fpscr.disableFlushMode();
  const double half_rate_b = REX_FMULS(Wide(rate_b), Single(LdW(base, k0_5)));
  K(131272, rate_b);
  D(131276, half_rate_b);
  K(131280, LdW(base, k0));
  K(131284, LdW(base, k0));
  K(131296, LdW(base, k0));
  K(131300, LdW(base, k0));
  ctx.r3.u64 = self64 + 131272u;
  G2B_CALL(C::sub_82915B90(ctx, base, s));

  K(131308, LdW(base, kMinus0_0675));
  K(131304, LdW(base, kMinus0_0125));
  W(131312, 509u);
  K(131316, LdW(base, k0_2));
  W(131324, 508u);
  ctx.fpscr.disableFlushMode();
  D(131320, Wide(LdW(base, k0)));
  W(131336, 1u);
  K(131328, LdW(base, k0_4));
  D(131332, Wide(LdW(base, k0)));
  K(131340, LdW(base, kMinus0_001));
  K(131344, LdW(base, k0));
  W(131348, 0u);
  K(131352, LdW(base, k0));
  ctx.r3.u64 = self64 + 131348u;
  G2B_CALL(C::__imp__sub_82915D60(ctx, base, s));

  K(133408, LdW(base, kMinus0_375));
  W(133404, 83u);
  K(133412, LdW(base, k0_375));
  K(133416, LdW(base, k0));
  W(133420, 0u);
  K(133424, LdW(base, k0));
  ctx.r3.u64 = self64 + 133420u;
  G2B_CALL(C::__imp__sub_82915DC8(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(133944, Wide(LdW(base, k0_2)));
  K(133948, LdW(base, k0));
  K(133956, LdW(base, k0_6));
  K(133960, LdW(base, k0));
  W(133940, 2039u);
  K(133972, LdW(base, k0));
  W(133952, 2038u);
  K(133968, LdW(base, k0_05));
  W(133964, 600u);
  K(133980, LdW(base, k0));
  W(133976, 0u);
  ctx.r3.u64 = self64 + 133976u;
  G2B_CALL(C::__imp__sub_82915E30(ctx, base, s));

  K(142180, LdW(base, kMinus0_5));
  W(142176, 211u);
  K(142184, LdW(base, k0_5));
  K(142188, LdW(base, k0));
  W(142192, 0u);
  K(142196, LdW(base, k0));
  ctx.r3.u64 = self64 + 142192u;
  G2B_CALL(C::__imp__sub_82915E98(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(143228, Wide(LdW(base, kMinus0_5)));
  W(143224, 311u);
  D(143232, Wide(LdW(base, k0_5)));
  K(143236, LdW(base, k0));
  W(143240, 0u);
  K(143244, LdW(base, k0));
  ctx.r3.u64 = self64 + 143240u;
  G2B_CALL(C::__imp__sub_82915D60(ctx, base, s));

  K(145300, LdW(base, kMinus0_7));
  W(145296, 1020u);
  ctx.fpscr.disableFlushMode();
  D(145304, Wide(LdW(base, k0)));
  W(145308, 1u);
  K(145312, LdW(base, k0_04375));
  D(145316, Wide(LdW(base, k0)));
  W(145320, 0u);
  K(145324, LdW(base, k0));
  ctx.r3.u64 = self64 + 145320u;
  G2B_CALL(C::__imp__sub_82915F00(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(149424, Wide(LdW(base, kMinus0_0125)));
  D(149428, Wide(LdW(base, kMinus0_0675)));
  D(149436, Wide(LdW(base, k0_2)));
  W(149432, 509u);
  K(149440, LdW(base, k0));
  W(149444, 508u);
  D(149448, Wide(LdW(base, k0_4)));
  W(149456, 1u);
  D(149452, Wide(LdW(base, k0)));
  D(149460, Wide(LdW(base, kMinus0_001)));
  D(149464, Wide(LdW(base, k0)));
  W(149468, 0u);
  D(149472, Wide(LdW(base, k0)));
  ctx.r3.u64 = self64 + 149468u;
  G2B_CALL(C::__imp__sub_82915D60(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(151528, Wide(LdW(base, kMinus0_375)));
  W(151524, 97u);
  D(151532, Wide(LdW(base, k0_375)));
  K(151536, LdW(base, k0));
  W(151540, 0u);
  K(151544, LdW(base, k0));
  ctx.r3.u64 = self64 + 151540u;
  G2B_CALL(C::__imp__sub_82915DC8(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(152064, Wide(LdW(base, k0_2)));
  W(152060, 1297u);
  K(152068, LdW(base, k0));
  W(152072, 1296u);
  D(152076, Wide(LdW(base, k0_6)));
  W(152084, 600u);
  K(152080, LdW(base, k0));
  D(152088, Wide(LdW(base, k0_05)));
  D(152092, Wide(LdW(base, k0)));
  W(152096, 0u);
  K(152100, LdW(base, k0));
  ctx.r3.u64 = self64 + 152096u;
  G2B_CALL(C::__imp__sub_82915E30(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(160300, Wide(LdW(base, kMinus0_5)));
  W(160296, 223u);
  D(160304, Wide(LdW(base, k0_5)));
  K(160308, LdW(base, k0));
  W(160312, 0u);
  K(160316, LdW(base, k0));
  ctx.r3.u64 = self64 + 160312u;
  G2B_CALL(C::__imp__sub_82915E98(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(161348, Wide(LdW(base, kMinus0_5)));
  W(161344, 293u);
  D(161352, Wide(LdW(base, k0_5)));
  K(161356, LdW(base, k0));
  W(161360, 0u);
  K(161364, LdW(base, k0));
  ctx.r3.u64 = self64 + 161360u;
  G2B_CALL(C::__imp__sub_82915D60(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(163420, Wide(LdW(base, kMinus0_7)));
  W(163416, 1020u);
  K(163424, LdW(base, k0));
  W(163428, 1u);
  D(163432, Wide(LdW(base, k0_04375)));
  K(163436, LdW(base, k0));
  W(163440, 0u);
  K(163444, LdW(base, k0));
  ctx.r3.u64 = self64 + 163440u;
  G2B_CALL(C::__imp__sub_82915F00(ctx, base, s));

  K(167548, LdW(base, kMinus0_618));
  W(167544, 409u);
  K(167552, LdW(base, k0_618));
  K(167556, LdW(base, k0));
  ctx.fpscr.disableFlushMode();
  D(167564, Wide(LdW(base, k0)));
  W(167560, 0u);
  ctx.r3.u64 = self64 + 167560u;
  G2B_CALL(C::__imp__sub_82915D60(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(169620, Wide(LdW(base, kMinus0_5)));
  W(169616, 257u);
  D(169624, Wide(LdW(base, k0_5)));
  K(169628, LdW(base, k0));
  W(169632, 0u);
  K(169636, LdW(base, k0));
  ctx.r3.u64 = self64 + 169632u;
  G2B_CALL(C::__imp__sub_82915D60(ctx, base, s));

  K(171692, LdW(base, kMinus0_99845));
  W(171688, 1u);
  K(171696, LdW(base, k0));
  K(171700, LdW(base, k0));
  K(171704, LdW(base, k0));
  K(171708, LdW(base, k0));
  W(171712, 1u);
  K(171716, LdW(base, k0_23906));
  K(171720, LdW(base, k0_98453));
  K(171724, LdW(base, kMinus0_0901));
  K(171728, LdW(base, k0));
  K(171732, LdW(base, k0));
  K(171736, LdW(base, k0));
  K(171740, LdW(base, k0));
  W(171744, 1u);
  K(171748, LdW(base, k0));
  K(171752, LdW(base, k0_2006));
  K(171756, LdW(base, k0_76094));
  K(171760, LdW(base, k0));
  K(171764, LdW(base, k0));
  K(171768, LdW(base, k0));
  ctx.f2.u64 = LdD(base, 0x820012A8u);
  ctx.f1.u64 = LdD(base, 0x821E4220u);
  G2B_CALL(C::sub_828D92F0(ctx, base, s));
  ctx.fpscr.disableFlushMode();
  const double level_a = double(float(ctx.f1.f64));
  K(171776, LdW(base, k1));
  W(171772, 3432u);
  W(171784, 3432u);
  const double feedback_a = REX_FMULS(level_a, Single(LdW(base, k0_9999)));
  K(171780, LdW(base, k0));
  D(171788, feedback_a);
  K(171792, LdW(base, k0));
  W(171796, 0u);
  K(171800, LdW(base, k0));
  ctx.r3.u64 = self64 + 171796u;
  G2B_CALL(C::__imp__sub_82915F68(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(188192, Wide(LdW(base, k0_6)));
  K(188196, LdW(base, k0));
  W(188188, 1u);
  K(188200, LdW(base, k0));
  K(188204, LdW(base, k0));
  K(188208, LdW(base, k0));
  W(188212, 383u);
  D(188216, Wide(LdW(base, kMinus0_618)));
  K(188220, LdW(base, k0_618));
  K(188224, LdW(base, k0));
  W(188228, 0u);
  K(188232, LdW(base, k0));
  ctx.r3.u64 = self64 + 188228u;
  G2B_CALL(C::__imp__sub_82915D60(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(190288, Wide(LdW(base, kMinus0_5)));
  W(190284, 233u);
  D(190292, Wide(LdW(base, k0_5)));
  K(190296, LdW(base, k0));
  W(190300, 0u);
  K(190304, LdW(base, k0));
  ctx.r3.u64 = self64 + 190300u;
  G2B_CALL(C::__imp__sub_82915D60(ctx, base, s));

  K(192360, LdW(base, kMinus0_99845));
  W(192356, 1u);
  K(192364, LdW(base, k0));
  ctx.fpscr.disableFlushMode();
  D(192372, Wide(LdW(base, k0)));
  K(192368, LdW(base, k0));
  K(192376, LdW(base, k0));
  W(192380, 1u);
  K(192384, LdW(base, k0_23906));
  K(192388, LdW(base, k0_98453));
  K(192392, LdW(base, kMinus0_0901));
  K(192396, LdW(base, k0));
  K(192400, LdW(base, k0));
  K(192404, LdW(base, k0));
  K(192408, LdW(base, k0));
  W(192412, 1u);
  K(192416, LdW(base, k0));
  K(192420, LdW(base, k0_2006));
  K(192424, LdW(base, k0_76094));
  K(192428, LdW(base, k0));
  K(192432, LdW(base, k0));
  K(192436, LdW(base, k0));
  ctx.f2.u64 = LdD(base, 0x820012A8u);
  ctx.f1.u64 = LdD(base, 0x821E4220u);
  G2B_CALL(C::sub_828D92F0(ctx, base, s));
  ctx.fpscr.disableFlushMode();
  const double level_b = double(float(ctx.f1.f64));
  K(192444, LdW(base, k1));
  W(192440, 3820u);
  K(192448, LdW(base, k0));
  W(192452, 3820u);
  K(192460, LdW(base, k0));
  const double feedback_b = REX_FMULS(level_b, Single(LdW(base, k0_9999)));
  D(192456, feedback_b);
  K(192468, LdW(base, k0));
  W(192464, 0u);
  ctx.r3.u64 = self64 + 192464u;
  G2B_CALL(C::__imp__sub_82915F68(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(208860, Wide(LdW(base, k0_6)));
  W(208856, 1u);
  K(208864, LdW(base, k0));
  K(208868, LdW(base, k0));
  K(208872, LdW(base, k0));
  K(208876, LdW(base, k0));
  D(208884, Wide(LdW(base, kMinus0_618)));
  W(208880, 1511u);
  K(208888, LdW(base, k0_618));
  K(208892, LdW(base, k0));
  W(208896, 0u);
  K(208900, LdW(base, k0));
  ctx.r3.u64 = self64 + 208896u;
  G2B_CALL(C::__imp__sub_82915E30(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(217100, Wide(LdW(base, k0_618)));
  W(217096, 1061u);
  D(217104, Wide(LdW(base, k0_618)));
  D(217108, Wide(LdW(base, kMinus0_618)));
  K(217112, LdW(base, k0));
  W(217116, 0u);
  K(217120, LdW(base, k0));
  ctx.r3.u64 = self64 + 217116u;
  G2B_CALL(C::__imp__sub_82915E30(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(225320, Wide(LdW(base, kMinus0_618)));
  W(225316, 853u);
  D(225324, Wide(LdW(base, k0_618)));
  K(225328, LdW(base, k0));
  W(225332, 0u);
  K(225336, LdW(base, k0));
  ctx.r3.u64 = self64 + 225332u;
  G2B_CALL(C::__imp__sub_82915E30(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(233536, Wide(LdW(base, kMinus0_5)));
  W(233532, 541u);
  K(233540, LdW(base, k0_5));
  K(233544, LdW(base, k0));
  W(233548, 0u);
  K(233552, LdW(base, k0));
  ctx.r3.u64 = self64 + 233548u;
  G2B_CALL(C::__imp__sub_82915F00(ctx, base, s));

  ctx.f2.u64 = LdD(base, 0x820012A8u);
  ctx.f1.u64 = LdD(base, 0x821E4220u);
  G2B_CALL(C::sub_828D92F0(ctx, base, s));
  ctx.fpscr.disableFlushMode();
  const double level_c = double(float(ctx.f1.f64));
  K(237656, LdW(base, k1));
  W(237652, 1510u);
  const double feedback_c = REX_FMULS(level_c, Single(LdW(base, k0_9999)));
  D(237668, feedback_c);
  D(237660, Wide(LdW(base, k0)));
  D(237672, Wide(LdW(base, k0)));
  W(237664, 1510u);
  K(237680, LdW(base, k0));
  W(237676, 0u);
  ctx.r3.u64 = self64 + 237676u;
  G2B_CALL(C::__imp__sub_82915F68(ctx, base, s));

  K(254072, LdW(base, k0));
  W(254068, 1u);
  K(254076, LdW(base, k0_3));
  K(254080, LdW(base, k0_3));
  K(254084, LdW(base, k0));
  K(254088, LdW(base, k0));
  K(254092, LdW(base, k0));
  W(254096, 1657u);
  ctx.fpscr.disableFlushMode();
  D(254100, Wide(LdW(base, kMinus0_618)));
  D(254104, Wide(LdW(base, k0_618)));
  K(254108, LdW(base, k0));
  W(254112, 0u);
  K(254116, LdW(base, k0));
  ctx.r3.u64 = self64 + 254112u;
  G2B_CALL(C::__imp__sub_82915E30(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(262316, Wide(LdW(base, k0_618)));
  W(262312, 1103u);
  D(262320, Wide(LdW(base, k0_618)));
  D(262324, Wide(LdW(base, kMinus0_618)));
  K(262328, LdW(base, k0));
  W(262332, 0u);
  K(262336, LdW(base, k0));
  ctx.r3.u64 = self64 + 262332u;
  G2B_CALL(C::__imp__sub_82915E30(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(270536, Wide(LdW(base, kMinus0_618)));
  W(270532, 887u);
  D(270540, Wide(LdW(base, k0_618)));
  K(270544, LdW(base, k0));
  W(270548, 0u);
  K(270552, LdW(base, k0));
  ctx.r3.u64 = self64 + 270548u;
  G2B_CALL(C::__imp__sub_82915E30(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(278752, Wide(LdW(base, kMinus0_5)));
  W(278748, 491u);
  K(278756, LdW(base, k0_5));
  K(278760, LdW(base, k0));
  W(278764, 0u);
  K(278768, LdW(base, k0));
  ctx.r3.u64 = self64 + 278764u;
  G2B_CALL(C::__imp__sub_82915F00(ctx, base, s));

  ctx.f2.u64 = LdD(base, 0x820012A8u);
  ctx.f1.u64 = LdD(base, 0x821E4220u);
  G2B_CALL(C::sub_828D92F0(ctx, base, s));
  ctx.fpscr.disableFlushMode();
  const double level_d = double(float(ctx.f1.f64));
  K(282872, LdW(base, k1));
  W(282868, 1438u);
  K(282876, LdW(base, k0));
  const double feedback_d = REX_FMULS(level_d, Single(LdW(base, k0_9999)));
  K(282888, LdW(base, k0));
  W(282880, 1438u);
  D(282884, feedback_d);
  W(282892, 0u);
  K(282896, LdW(base, k0));
  ctx.r3.u64 = self64 + 282892u;
  G2B_CALL(C::__imp__sub_82915F68(ctx, base, s));

  K(299288, LdW(base, k0));
  W(299284, 1u);
  K(299292, LdW(base, kMinus0_3));
  K(299296, LdW(base, kMinus0_3));
  K(299300, LdW(base, k0));
  K(299304, LdW(base, k0));
  K(299308, LdW(base, k0));
  W(299312, 131u);
  K(299316, LdW(base, kMinus0_309));
  K(299320, LdW(base, k0_309));
  K(299324, LdW(base, k0));
  W(299328, 0u);
  K(299332, LdW(base, k0));
  ctx.r3.u64 = self64 + 299328u;
  G2B_CALL(C::__imp__sub_82915D60(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(301388, Wide(LdW(base, kMinus0_309)));
  W(301384, 113u);
  D(301392, Wide(LdW(base, k0_309)));
  K(301396, LdW(base, k0));
  W(301400, 0u);
  K(301404, LdW(base, k0));
  ctx.r3.u64 = self64 + 301400u;
  G2B_CALL(C::__imp__sub_82915D60(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(303460, Wide(LdW(base, kMinus0_309)));
  W(303456, 107u);
  D(303464, Wide(LdW(base, k0_309)));
  K(303468, LdW(base, k0));
  W(303472, 0u);
  K(303476, LdW(base, k0));
  ctx.r3.u64 = self64 + 303472u;
  G2B_CALL(C::__imp__sub_82915D60(ctx, base, s));

  ctx.fpscr.disableFlushMode();
  D(305532, Wide(LdW(base, kMinus0_309)));
  W(305528, 127u);
  D(305536, Wide(LdW(base, k0_309)));
  K(305540, LdW(base, k0));
  W(305544, 0u);
  K(305548, LdW(base, k0));
  ctx.r3.u64 = self64 + 305544u;
  G2B_CALL(C::__imp__sub_82915D60(ctx, base, s));

  K(307600, LdW(base, k48000));
  W(307608, 20u);
  K(307604, LdW(base, k0));
  W(307612, 20u);
  K(307620, LdW(base, k0));
  W(307616, 20u);
  K(307628, LdW(base, k0));
  W(307624, 0u);
  ctx.r3.u64 = self64 + 307624u;
  G2B_CALL(C::__imp__sub_82915E98(ctx, base, s));

  K(308656, LdW(base, k48000));
  K(308660, LdW(base, k0));
  W(308664, 20u);
  ctx.fpscr.disableFlushMode();
  D(308676, Wide(LdW(base, k0)));
  W(308668, 20u);
  W(308672, 20u);
  D(308684, Wide(LdW(base, k0)));
  W(308680, 0u);
  ctx.r3.u64 = self64 + 308680u;
  G2B_CALL(C::__imp__sub_82915E98(ctx, base, s));
  ctx.r3.u64 = self64;
  G2B_LEAVE();
  return true;
}
}
#undef W
#undef K
#undef D
#undef Wide
#undef Single

// sub_829195F0: the per-voice set-up of the voice object (this; the voice count is the byte this[56]). A 12-byte descriptor for each
// voice is built on the stack (the frame grows by the array's size, rounded up to 16, after the stack probe sub_828DC334) from the
// voice's 8-byte format entry at this+60 (rate word, format byte, quality byte):
//   * this[276 + 2i] (half word) = 16 + the frames of one block, this[204] * rate * 256 / 48000 / 1024 by a multiply-high;
//   * the descriptor: the rate, a buffer size and a step count. Quality 0: 8 steps and the largest size (3968 for format 1, else
//     1920). Else the steps are the block's 128-frame packets rounded up to a power of two and held to 2..8, and the size is
//     128 * (steps + packets + quality) (quality 255 adds nothing), at most the largest size;
//   * the voice's 88-byte context at this[200]: word 84 = the kind byte this[264], bytes 12 / 13 = 1 / the format, word 16 = the rate
//     times the float this[116] cut to a whole number, word 32 = 48000, bits 0 and 1 of word 80 set.
// Then sub_829143B0(count, descriptors, bit 1 of this[264], this+184, 0, 0), whose result is returned.
namespace n_829195F0 {

#if PGR4_SDK_AUDIO_G2B_OFF || defined(PGR4_SDK_AUDIO_G2B_OFF_829195F0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self64 = ctx.r3.u64;
  const u32 self = u32(self64);
  const u64 r1_in = ctx.r1.u64;
  const u32 sp0 = u32(r1_in), frame = sp0 - 160u;
  G2B_ST(StWs(s, base, frame, sp0));
  ctx.r1.u64 = frame;
  ctx.r3.u64 = LdB(base, self + 56u);
  const u32 room = (0u - ctx.r3.u32 * 12u) & 0xFFFFFFF0u;      // minus the array's size, down to a multiple of 16
  {
    const PPCRegister r11 = ctx.r11, r12 = ctx.r12;
    ctx.r12.u64 = room;
    G2B_CALL(C::sub_828DC334(ctx, base, s));
    ctx.r11 = r11;
    ctx.r12 = r12;
  }
  const u32 chain = LdW(base, frame);
  const u32 sp = frame + room;
  G2B_ST(StWs(s, base, sp, chain));
  ctx.r1.u64 = sp;
  const u32 descriptors = sp + 80u;
  ctx.r4.u64 = descriptors;
  u32 left = ctx.r3.u32;
  for (u32 i = 0; left != 0; ++i) {
    const u32 format = self + 60u + 8u * i;         // rate word, format byte, quality byte
    const u32 descriptor = descriptors + 12u * i;
    const u32 context_offset = 88u * i;
    const u32 block = u32((u64(u32(LdW(base, self + 204u) * LdW(base, format)) << 8) * 0x057619F1ull) >> 32) >> 10;
    G2B_ST(StH(s, base, self + 276u + 2u * i, block + 16u));
    const u32 largest = LdB(base, format + 4u) == 1u ? 3968u : 1920u;
    const u32 quality = LdB(base, format + 5u);
    u32 steps = 8u, size = largest;
    if (quality != 0) {
      const u32 packets = (block + 127u) >> 7;
      steps = packets;
      if ((steps & (steps - 1u)) != 0) {
        const u32 bits = 32u - u32(__builtin_clz(steps));
        steps = bits >= 32u ? 0u : 1u << bits;
      }
      steps = steps < 2u ? 2u : steps > 8u ? 8u : steps;
      size = (steps << 7) + (packets << 7);
      if (quality != 255u) size += quality << 7;
      if (size > largest) size = largest;
    }
    const u32 rate = LdW(base, format);
    left -= 1u;
    G2B_ST(StW(s, base, descriptor, rate));
    const u32 format_byte = LdB(base, format + 4u);
    G2B_ST(StB(s, base, descriptor + 9u, steps));
    G2B_ST(StW(s, base, descriptor + 4u, size));
    G2B_ST(StB(s, base, descriptor + 8u, format_byte));
    G2B_ST(StW(s, base, LdW(base, self + 200u) + context_offset + 84u, LdB(base, self + 264u)));
    ctx.fpscr.disableFlushMode();
    const double scale = double(REX_LOAD_D_F32(self, 116));
    const u32 rate_again = LdW(base, format);
    const u32 context = LdW(base, self + 200u) + context_offset;
    const u32 format_again = LdB(base, format + 4u);
    G2B_ST(StDs(s, base, frame + 80u, rate_again));
    const u32 flags = LdW(base, context + 80u);
    G2B_ST(StB(s, base, context + 12u, 1));
    G2B_ST(StB(s, base, context + 13u, format_again));
    G2B_ST(StW(s, base, context + 80u, flags | 1u));
    const double scaled = REX_FMULS(double(float(double(i64(rate_again)))), scale);
    G2B_ST(StW(s, base, context + 16u, u32(u64(rex::ppc::fctidz(scaled)))));
    const u32 context_again = LdW(base, self + 200u) + context_offset;
    const u32 flags_again = LdW(base, context_again + 80u);
    G2B_ST(StW(s, base, context_again + 32u, 48000u));
    G2B_ST(StW(s, base, context_again + 80u, flags_again | 2u));
  }
  ctx.r5.u64 = (LdB(base, self + 264u) & 2u) != 0 ? 1u : 0u;
  ctx.r8.s64 = 0;
  ctx.r7.s64 = 0;
  ctx.r6.u64 = self64 + 184u;
  G2B_CALL(C::sub_829143B0(ctx, base, s));
  ctx.r1.u64 = r1_in;
  return true;
}
}

// sub_82919C78: the buffer bookkeeping of the voice class with decoder contexts (this; called with the voice's own spin lock at this+296
// held). The decoder object is this[184], the voice count the byte this[56], the buffer list hangs at this+20 (a buffer's link is at
// the offset this[28] inside it), a buffer's state byte is at +116 (0 queued, 3 given to the decoder, 4 played out).
//   1. Every voice's context must be enabled (sub_82914840), else 1 is returned; `all_free` notes whether every one is idle
//      (sub_82914890).
//   2. Under the global lock, when there is a buffer: a loop that has come round (the play point this[168] has reached this[268] and
//      the count this[272] is not zero) is counted down (-1 loops for ever), the loop end moved on by the loop's length and the
//      callback this[180] told with both locks' order kept (the voice's lock is given back for the call). A pending loop restart
//      (this[288]) hands the loop record at this+188 to every context again (sub_82914DA0).
//   3. Each started buffer whose contexts have all left it (sub_829147C0 / sub_82914D30 bit 3) becomes state 4; a state 4 buffer is
//      handed back through slot 23 of the object at this+16 (both locks given back for the call) unless it is the last one of a
//      running voice. A queued buffer sets `start_pending`.
//   4. With `start_pending` (not for the mode byte this[292] == 2 with a context still busy), each queued buffer is given to every
//      context: its data (sub_829146E8), where a context is idle its start position (sub_82918BD0 for mode 2, else a fixed one)
//      through sub_82914F00, and its loop: for mode 2 the end and start positions from sub_82918BD0 (a loop start inside the first
//      four frames of a 512-frame packet is moved back), else the per-voice table at buffer + 40 + 12 * voice. The buffer becomes
//      state 3; the walk stops at the first buffer a context could not take.
//   5. A pending seek (this[120]) is sent to every context (sub_82914F00) and cleared.
//   6. Returns 1 when a context is idle without having finished its data, else 0.
namespace n_82919C78 {

#if PGR4_SDK_AUDIO_G2B_OFF || defined(PGR4_SDK_AUDIO_G2B_OFF_82919C78)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self64 = ctx.r3.u64;
  const u32 self = u32(self64), head = self + 20u, loop = self + 188u;
  const u64 own = self64 + 296u;       // the voice's own lock
  G2B_ENTER(224);
  u32 depth = 0;
  u64 unused = 0;

  bool all_free = true;
  if (LdB(base, self + 56u) != 0) {
    u32 i = 0;
    do {
      ctx.r4.u64 = i;
      ctx.r3.u64 = LdW(base, self + 184u);
      G2B_CALL(C::__imp__sub_82914840(ctx, base, s));
      if (ctx.r3.s32 == 0) { ctx.r3.u64 = 1; G2B_LEAVE(); return true; }
      ctx.r4.u64 = i;
      ctx.r3.u64 = LdW(base, self + 184u);
      G2B_CALL(C::__imp__sub_82914890(ctx, base, s));
      if (ctx.r3.s32 == 0) all_free = false;
      i = (i + 1u) & 0xFFu;
    } while (i < LdB(base, self + 56u));
  }

  bool start_pending = false;
  G2B_ST(SpinEnter<C>(ctx, base, s, depth, unused));
  const u32 first = LdW(base, head);
  u64 buffer = first != head ? u64(first) - u64(LdW(base, head + 8u)) : 0;    // a borrow from the offset stays in the high word
  if (u32(buffer) != 0) {
    const u32 loops = LdW(base, self + 272u);
    if (loops != 0) {
      const u32 loop_end = LdW(base, self + 268u);
      if (!(LdW(base, self + 168u) < loop_end)) {
        const u32 left = loops == 0xFFFFFFFFu ? loops : loops - 1u;
        if (loops != 0xFFFFFFFFu) G2B_ST(StW(s, base, self + 272u, left));     // the original stores the new count twice
        G2B_ST(StW(s, base, self + 272u, left));
        G2B_ST(StW(s, base, self + 268u, LdW(base, u32(buffer) + 24u) - LdW(base, u32(buffer) + 20u) + loop_end));
        G2B_ST(SpinLeaveNowAt<C>(ctx, base, s, own));
        const u32 callback = LdW(base, self + 180u);
        if (callback != 0) {
          const u32 context = LdW(base, self + 12u);
          ctx.r3.s64 = i64(sp1) + 88;
          G2B_ST(StWs(s, base, sp1 + 96u, 0));
          G2B_ST(StWs(s, base, sp1 + 88u, context));
          G2B_ST(StWs(s, base, sp1 + 92u, LdW(base, u32(buffer) + 36u)));
          G2B_VCALL(callback);
        }
        G2B_ST(SpinEnterAt<C>(ctx, base, s, own, depth, unused));
      }
    }
    if (LdW(base, self + 288u) != 0) {
      const u32 count = LdB(base, self + 198u);
      const u32 voices = LdB(base, self + 56u);
      G2B_ST(StW(s, base, self + 288u, 0));
      G2B_ST(StW(s, base, self + 272u, count));
      if (voices != 0) {
        u32 i = 0;
        do {
          ctx.r5.u64 = self64 + 188u;
          ctx.r3.u64 = LdW(base, self + 184u);
          ctx.r4.u64 = i;
          G2B_CALL(C::__imp__sub_82914DA0(ctx, base, s));
          i = (i + 1u) & 0xFFu;
        } while (i < LdB(base, self + 56u));
      }
    }
    for (;;) {
      const u32 b = u32(buffer);
      if (LdW(base, b) == b) break;
      const u32 link_offset = LdW(base, head + 8u);
      const u32 link = LdW(base, link_offset + b);
      const u64 following = link != head ? u64(link) - u64(link_offset) : 0;
      if (LdB(base, b + 116u) == 0) {
        start_pending = true;
      } else {
        bool in_use = false;
        if (LdB(base, self + 56u) != 0) {
          u32 i = 0;
          do {
            ctx.r4.u64 = i;
            ctx.r5.u64 = LdW(base, b + 8u);
            ctx.r3.u64 = LdW(base, self + 184u);
            G2B_CALL(C::__imp__sub_829147C0(ctx, base, s));
            if (ctx.r3.s32 != 0) {
              ctx.r4.u64 = i;
              ctx.r3.u64 = LdW(base, self + 184u);
              G2B_CALL(C::__imp__sub_82914D30(ctx, base, s));
              if ((ctx.r3.u32 & 8u) == 0) { in_use = true; break; }
            }
            i = (i + 1u) & 0xFFu;
          } while (i < LdB(base, self + 56u));
        }
        if (!in_use) G2B_ST(StB(s, base, b + 116u, 4));
      }
      if (LdB(base, b + 116u) == 4u) {
        bool hand_back = u32(following) != 0;
        if (!hand_back) {
          const u32 state = LdB(base, self + 172u);
          hand_back = (state & 1u) == 0 || (state & 0x10u) != 0;
        }
        if (hand_back) {
          G2B_ST(SpinLeaveNowAt<C>(ctx, base, s, SX(kLock)));
          G2B_ST(SpinLeaveNowAt<C>(ctx, base, s, own));
          ctx.r3.u64 = self64 + 16u;
          ctx.r5.s64 = 0;
          ctx.r4.u64 = buffer;
          { const u32 fn = LdW(base, LdW(base, self + 16u) + 92u); G2B_VCALL(fn); }
          G2B_ST(SpinEnterAt<C>(ctx, base, s, own, depth, unused));
          G2B_ST(SpinEnter<C>(ctx, base, s, depth, unused));
        }
      }
      buffer = following;
      if (u32(buffer) == 0) break;
    }
  }
  if (LdB(base, self + 292u) == 2u && !all_free) start_pending = false;
  G2B_ST(SpinLeaveNowAt<C>(ctx, base, s, SX(kLock)));

  if (start_pending) {
    G2B_ST(SpinEnter<C>(ctx, base, s, depth, unused));
    u32 owner = ctx.r13.u32;
    const u32 first_queued = LdW(base, head);
    u64 queued = first_queued != head ? u64(first_queued) - u64(LdW(base, head + 8u)) : 0;
    if (u32(queued) != 0) {
      for (;;) {
        const u32 b = u32(queued);
        if (LdW(base, b) == b) break;
        const u32 link_offset = LdW(base, head + 8u);
        const u32 link = LdW(base, link_offset + b);
        const u64 following = link != head ? u64(link) - u64(link_offset) : 0;
        if (LdB(base, b + 116u) == 0) {
          bool taken = true;
          if (LdB(base, self + 56u) != 0) {
            u32 i = 0;
            do {
              u64 idle = 0;
              if (LdB(base, self + 292u) == 2u) {
                idle = 1;
              } else if (i != 0) {
                ctx.r4.u64 = i;
                ctx.r3.u64 = LdW(base, self + 184u);
                G2B_CALL(C::__imp__sub_82914890(ctx, base, s));
                idle = ctx.r3.u64;
              }
              ctx.r4.u64 = i;
              ctx.r6.u64 = LdW(base, b + 12u);
              ctx.r5.u64 = LdW(base, b + 8u);
              ctx.r3.u64 = LdW(base, self + 184u);
              G2B_CALL(C::sub_829146E8(ctx, base, s));
              if (s32(idle) != 0) {
                if (LdB(base, self + 292u) == 2u) {
                  ctx.r7.s64 = 0;
                  ctx.r6.u64 = LdW(base, b + 28u);
                  ctx.r5.u64 = i;
                  ctx.r4.u64 = LdW(base, b + 12u);
                  ctx.r3.u64 = LdW(base, b + 8u);
                  G2B_CALL(C::sub_82918BD0(ctx, base, s));
                  const u32 start = LdW(base, b + 28u);
                  ctx.r5.u64 = ctx.r3.u64;
                  ctx.r6.u64 = (start >> 7) & 3u;
                } else {
                  ctx.r6.s64 = 0;
                  ctx.r5.u64 = u64(u32(i << 14)) + 32u;
                }
                ctx.r4.u64 = i;
                ctx.r3.u64 = LdW(base, self + 184u);
                G2B_CALL(C::__imp__sub_82914F00(ctx, base, s));
              }
              bool loop_changed = false;
              if (LdW(base, b + 16u) != 0) {
                G2B_ST(StW(s, base, loop, 0));
                G2B_ST(StW(s, base, loop + 4u, 0));
                G2B_ST(StW(s, base, loop + 8u, 0));
                const u32 loop_count = LdW(base, b + 16u);
                const u32 mode = LdB(base, self + 292u);
                G2B_ST(StB(s, base, self + 198u, loop_count));
                if (mode == 2u) {
                  const u64 loop_end = u64(LdW(base, b + 24u)) - 128u;
                  ctx.r7.s64 = 0;
                  ctx.r5.u64 = i;
                  ctx.r4.u64 = LdW(base, b + 12u);
                  ctx.r3.u64 = LdW(base, b + 8u);
                  ctx.r6.u64 = loop_end;
                  G2B_CALL(C::sub_82918BD0(ctx, base, s));
                  const u32 end_position = ctx.r3.u32;
                  ctx.r7.s64 = i64(sp1) + 80;
                  ctx.r5.u64 = i;
                  ctx.r6.u64 = LdW(base, b + 20u);
                  ctx.r4.u64 = LdW(base, b + 12u);
                  ctx.r3.u64 = LdW(base, b + 8u);
                  G2B_ST(StWs(s, base, sp1 + 80u, 0));
                  G2B_CALL(C::sub_82918BD0(ctx, base, s));
                  const u32 loop_start = LdW(base, b + 20u);
                  ctx.r6.u64 = loop_start;
                  u32 skip = (loop_start >> 7) & 3u;
                  if (skip != 0) {
                    ctx.r7.s64 = 0;
                    ctx.r4.u64 = LdW(base, b + 12u);
                    ctx.r5.u64 = i;
                    ctx.r3.u64 = LdW(base, b + 8u);
                    G2B_CALL(C::sub_82918BD0(ctx, base, s));
                  } else if (loop_start < 512u) {
                    ctx.r7.s64 = 0;
                    ctx.r4.u64 = LdW(base, b + 12u);
                    ctx.r6.s64 = 0;
                    ctx.r3.u64 = LdW(base, b + 8u);
                    ctx.r5.u64 = i;
                    G2B_CALL(C::sub_82918BD0(ctx, base, s));
                  } else if (LdW(base, sp1 + 80u) == 0) {
                    ctx.r6.u64 = loop_start - 512u;
                    ctx.r4.u64 = LdW(base, b + 12u);
                    ctx.r7.s64 = 0;
                    ctx.r3.u64 = LdW(base, b + 8u);
                    ctx.r5.u64 = i;
                    G2B_CALL(C::sub_82918BD0(ctx, base, s));
                    skip = 4u;
                  }
                  G2B_ST(StW(s, base, loop, ctx.r3.u32));
                  G2B_ST(StW(s, base, self + 192u, end_position));
                  G2B_ST(StB(s, base, self + 197u, skip));
                  G2B_ST(StB(s, base, self + 196u, (u32(loop_end) >> 7) & 3u));
                } else {
                  const u32 entry = b + 12u * i;
                  G2B_ST(StW(s, base, loop, LdW(base, entry + 40u)));
                  G2B_ST(StW(s, base, self + 192u, LdW(base, entry + 44u)));
                  G2B_ST(StB(s, base, self + 196u, LdB(base, entry + 48u)));
                  G2B_ST(StB(s, base, self + 197u, LdB(base, entry + 49u)));
                }
                loop_changed = true;
              } else if (LdB(base, self + 292u) == 2u) {
                G2B_ST(StW(s, base, loop, 0));
                G2B_ST(StW(s, base, loop + 4u, 0));
                G2B_ST(StW(s, base, loop + 8u, 0));
                loop_changed = true;
              }
              if (loop_changed) {
                ctx.r5.u64 = self64 + 188u;
                ctx.r4.u64 = i;
                ctx.r3.u64 = LdW(base, self + 184u);
                G2B_CALL(C::__imp__sub_82914DA0(ctx, base, s));
              }
              if (LdB(base, self + 292u) == 2u) {
                taken = false;
              } else {
                ctx.r4.u64 = i;
                ctx.r3.u64 = LdW(base, self + 184u);
                G2B_CALL(C::__imp__sub_82914840(ctx, base, s));
                if (ctx.r3.s32 == 0) taken = false;
              }
              i = (i + 1u) & 0xFFu;
            } while (i < LdB(base, self + 56u));
          }
          G2B_ST(StB(s, base, b + 116u, 3));
          if (!taken) break;
        }
        queued = following;
        if (u32(queued) == 0) break;
      }
      owner = LdW(base, kLock + 8u);
      depth = LdW(base, kLock + 4u);
    }
    G2B_ST(SpinLeaveWith<C>(ctx, base, s, depth, owner, false));
  }

  if (LdW(base, self + 120u) != 0) {
    if (LdB(base, self + 56u) != 0) {
      u32 i = 0;
      do {
        ctx.r3.u64 = LdW(base, self + 184u);
        ctx.r4.u64 = i;
        const u32 packed = LdH(base, self + 124u + 8u * i);
        ctx.r5.u64 = LdW(base, self + 120u + 8u * i);
        ctx.r6.u64 = packed >> 7;
        G2B_CALL(C::__imp__sub_82914F00(ctx, base, s));
        i = (i + 1u) & 0xFFu;
      } while (i < LdB(base, self + 56u));
    }
    G2B_ST(StW(s, base, self + 120u, 0));
  }

  if (LdB(base, self + 56u) != 0) {
    u32 i = 0;
    do {
      ctx.r4.u64 = i;
      ctx.r3.u64 = LdW(base, self + 184u);
      G2B_CALL(C::__imp__sub_82914890(ctx, base, s));
      if (ctx.r3.s32 == 0) {
        ctx.r4.u64 = i;
        ctx.r3.u64 = LdW(base, self + 184u);
        G2B_CALL(C::__imp__sub_82914D30(ctx, base, s));
        if ((ctx.r3.u32 & 8u) == 0) { ctx.r3.u64 = 1; G2B_LEAVE(); return true; }
      }
      i = (i + 1u) & 0xFFu;
    } while (i < LdB(base, self + 56u));
  }
  ctx.r3.u64 = 0;
  G2B_LEAVE();
  return true;
}
}

// sub_8291ABA0: the constructor of the 312-byte voice object (this, description r4, allocator r5). The base part at this+4 is made by
// sub_829131E8 and set up by sub_82912F78(this+4, description, allocator); the three vtable words, the kind byte (description[69]) and
// the cleared state words are stored in between. The allocator's slot 5 gives the context array (88 bytes for each of the this[56]
// voices), each context cleared over its first 76 bytes and its word 76. this[204] is the description's first gain as a whole number:
// 2^gain (the vector estimate) in sixteenths, rounded up, at least 1. this+208 takes a 56-byte copy of this+52. Returns this.
namespace n_8291ABA0 {

#if PGR4_SDK_AUDIO_G2B_OFF || defined(PGR4_SDK_AUDIO_G2B_OFF_8291ABA0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self64 = ctx.r3.u64, desc64 = ctx.r4.u64, alloc64 = ctx.r5.u64;
  const u32 self = u32(self64), desc = u32(desc64);
  G2B_ENTER(144);
  ctx.r3.u64 = self64 + 4u;
  G2B_CALL(C::__imp__sub_829131E8(ctx, base, s));
  G2B_ST(StW(s, base, self + 184u, 0));
  G2B_ST(StW(s, base, self, 0x82246438u));
  G2B_ST(StW(s, base, self + 4u, 0x82246410u));
  G2B_ST(StW(s, base, self + 16u, 0x822463B0u));
  const u32 kind = LdB(base, desc + 69u);
  G2B_ST(StW(s, base, self + 268u, 0));
  G2B_ST(StW(s, base, self + 272u, 0));
  G2B_ST(StW(s, base, self + 288u, 0));
  G2B_ST(StB(s, base, self + 292u, 0));
  G2B_ST(StB(s, base, self + 264u, kind));
  G2B_ST(StW(s, base, self + 300u, 0));
  G2B_ST(StW(s, base, self + 304u, 0));
  G2B_ST(StB(s, base, self + 308u, 0));
  G2B_ST(StW(s, base, self + 296u, 0));
  ctx.r5.u64 = alloc64;
  ctx.r4.u64 = desc64;
  ctx.r3.u64 = self64 + 4u;
  G2B_CALL(C::__imp__sub_82912F78(ctx, base, s));
  const u32 voices = LdB(base, self + 56u);
  ctx.r4.u64 = voices * 88u;
  ctx.r3.u64 = alloc64;
  { const u32 fn = LdW(base, LdW(base, u32(alloc64)) + 20u); G2B_VCALL(fn); }
  const u64 contexts = ctx.r3.u64;
  if (u32(contexts) != 0) {
    for (u32 i = 0; i < voices; ++i) {
      const u64 one = contexts + 88u * i;
      ctx.r5.s64 = 76;
      ctx.r4.s64 = 0;
      ctx.r3.u64 = one;
      G2B_MEMSET_CONST(76, C::sub_828D8CA0(ctx, base, s));
      G2B_ST(StW(s, base, u32(one) + 76u, 0));
    }
  }
  G2B_ST(StW(s, base, self + 200u, u32(contexts)));
  ctx.fpscr.enableFlushMode();
  simde__m128i gain = rex::ppc::simde_mm_vctsxs(simde_mm_mul_ps(Pow2Estimate(simde_mm_castsi128_ps(LoadLeft(base, desc + 64u))), simde_mm_set1_ps(16)));
  gain = rex::ppc::simde_mm_adds_epu32(gain, simde_mm_set1_epi32(15));
  gain = simde_mm_max_epi32(simde_mm_srai_epi32(gain, 4), simde_mm_set1_epi32(1));
  G2B_ST(StW(s, base, (self + 204u) & ~3u, u32(simde_mm_cvtsi128_si32(simde_mm_shuffle_epi32(gain, 0xFF)))));   // the vector's first word
  ctx.r3.u64 = self64 + 208u;
  ctx.r4.u64 = self64 + 52u;
  ctx.r5.s64 = 56;
  G2B_MEMCPY_CONST(56, C::sub_828D7DB0(ctx, base, s));
  G2B_ST(StW(s, base, self + 188u, 0));
  G2B_ST(StW(s, base, self + 192u, 0));
  G2B_ST(StW(s, base, self + 196u, 0));
  G2B_ST(StH(s, base, self + 108u, 1));
  G2B_ST(StH(s, base, self + 110u, 1));
  ctx.r3.u64 = self64;
  G2B_LEAVE();
  return true;
}
}

// sub_8291AD10: one audio block of the voice class with decoder contexts (this, r5 = the submitted buffer's link). The voice's own spin
// lock (this+296) is held for the whole call and given back at every exit; the global lock is taken for the parts that touch the
// engine. The decoder object is this[184]; each of the this[56] voices has an 88-byte context at this[200] whose step record starts it
// (source pointer, frames, position; +20 the output pointer, +24 the block's frames, +28 the frames made, +36 / +40 the gain's last and
// current value) and an 8-byte format entry at this+60 (its channel count is the byte at +4).
//   * Nothing to do (0) while the decoder is not ready (sub_829146D8); a failed sub_82915028 is returned.
//   * A render target is asked for (sub_82915428 into the frame, sub_829156B0 with the channel total); a failure is returned. Every
//     context gets its part of the target's buffer (1024 bytes a channel) and 256 frames.
//   * A voice that is not running (bit 0 of this[172] clear, or bit 4 set) has every context's block silenced and returns 1.
//   * A pending restart (bit 1) resets every context's gain to this[112] and its filter state and calls slot 21 of the object at
//     this+16 with 2, 0; a pending fade (bit 2) counts this[174] down and halves every gain (zero when the count runs out).
//   * sub_829150A8(decoder), for mode 2 (this[292]) sub_8291A560(this). Then each voice: while the decoder has decoded frames
//     (sub_829148E8, sub_82914B28 into the frame) the context's step converts them (sub_82920F50) and the decoder is told how many
//     were used (sub_82914978), until the block is full. A voice left with no more than its threshold this[276 + 2 * voice] of
//     decoded frames sets `need_more`. The counts go to the trace (sub_8291FEF0 4, 5 and, for the first voice, 3), this[168] takes
//     the decoder's position (sub_82914E58) and the rest of the block is silenced.
//   * sub_82919C78(this) does the buffer bookkeeping. Under the global lock again: every gain's last value follows its current one;
//     when a block was cut short, an empty or played-out buffer list is reported (slot 21 with 16, 16; with bit 3 set, slot 13 of
//     this with 1 unless the bookkeeping asked to wait or bit 4 is set); a fade that has run out or is forced reports through slot 13
//     too; a voice that is no longer running hands back every played-out buffer (slot 23, both locks given back for the call).
//   * With `need_more` and the decoder ready, sub_829152C0(decoder) starts the next decode; its failure is returned. Else 0.
#define G2B_AD10_EXIT(value) do { G2B_ST(SpinLeaveNowAt<C>(ctx, base, s, own)); ctx.r3.u64 = (value); G2B_LEAVE(); return true; } while (0)
namespace n_8291AD10 {

#if PGR4_SDK_AUDIO_G2B_OFF || defined(PGR4_SDK_AUDIO_G2B_OFF_8291AD10)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self64 = ctx.r3.u64, submitted = ctx.r5.u64;
  const u32 self = u32(self64), head = self + 20u;
  const u64 own = self64 + 296u;
  G2B_ENTER(208);
  const u32 target = sp1 + 88u, packet = sp1 + 80u;
  u32 depth = 0, rest = 0;
  u64 unused = 0;
  bool silenced = false, need_more = false;

  G2B_ST(SpinEnterAt<C>(ctx, base, s, own, depth, unused));
  ctx.r3.u64 = LdW(base, self + 184u);
  G2B_CALL(C::sub_829146D8(ctx, base, s));
  if (ctx.r3.s32 == 0) G2B_AD10_EXIT(0);
  ctx.r3.u64 = LdW(base, self + 184u);
  G2B_CALL(C::__imp__sub_82915028(ctx, base, s));
  if (ctx.r3.s32 < 0) { const u64 failed = ctx.r3.u64; G2B_AD10_EXIT(failed); }

  G2B_ST(SpinEnter<C>(ctx, base, s, depth, unused));
  ctx.r4.s64 = i64(target);
  ctx.r3.u64 = submitted;
  G2B_CALL(C::sub_82915428(ctx, base, s));
  u64 status = ctx.r3.u64;
  if (s32(status) >= 0) {
    u32 channels = 0;
    const u32 voices = LdB(base, self + 56u);
    if (voices != 0) {
      u32 i = 0;
      do {
        channels += LdB(base, self + 64u + 8u * i);
        i = (i + 1u) & 0xFFu;
      } while (i < voices);
    }
    ctx.r5.s64 = 1;
    G2B_ST(StBs(s, base, target + 1u, channels));
    ctx.r4.s64 = i64(target);
    ctx.r3.u64 = submitted;
    G2B_CALL(C::__imp__sub_829156B0(ctx, base, s));
    status = ctx.r3.u64;
  }
  if (s32(status) < 0) {
    depth = LdW(base, kLock + 4u);
    G2B_ST(SpinLeave<C>(ctx, base, s, depth, false));
    G2B_AD10_EXIT(status);
  }
  if (LdB(base, self + 56u) != 0) {
    u32 output = LdW(base, target + 8u);
    u32 i = 0, voices;
    do {
      const u32 c = 88u * i + LdW(base, self + 200u);
      G2B_ST(StW(s, base, c + 20u, output));
      G2B_ST(StW(s, base, c + 24u, 256u));
      G2B_ST(StW(s, base, c + 28u, 0));
      const u32 rows = LdB(base, self + 64u + 8u * i);
      output = (rows << 10) + LdW(base, target + 8u);
      voices = LdB(base, self + 56u);
      i = (i + 1u) & 0xFFu;
      G2B_ST(StWs(s, base, target + 8u, output));
    } while (i < voices);
  }

  const u32 state = LdB(base, self + 172u);
  if ((state & 1u) == 0 || (state & 0x10u) != 0) {
    if (LdB(base, self + 56u) != 0) {
      u32 v = 0;
      do {
        const u32 c = 88u * v + LdW(base, self + 200u);
        const u32 frames = LdW(base, c + 24u);
        u32 rows = LdB(base, c + 13u);
        if (frames != 0 && rows != 0) {
          u64 row = 0;
          do {
            ctx.r5.u64 = u32(frames << 2);
            ctx.r4.s64 = 0;
            ctx.r3.u64 = u64(LdW(base, c + 20u)) + row;
            G2B_CALL(C::sub_828D8CA0(ctx, base, s));
            rows -= 1u;
            row += 1024u;
          } while (rows != 0);
        }
        v = (v + 1u) & 0xFFu;
      } while (v < LdB(base, self + 56u));
    }
    depth = LdW(base, kLock + 4u);
    G2B_ST(SpinLeave<C>(ctx, base, s, depth, false));
    G2B_AD10_EXIT(1);
  }

  ctx.fpscr.disableFlushMode();
  const double silent = double(std::bit_cast<float>(u32(REX_RO_U32(0x82258A0C, 0x00000000))));
  if ((state & 2u) != 0) {
    if (LdB(base, self + 56u) != 0) {
      u32 v = 0;
      do {
        const u32 offset = 88u * v;
        const u32 c = offset + LdW(base, self + 200u);
        G2B_ST(StW(s, base, c + 40u, QuietBits(LdW(base, self + 112u))));
        const u32 c1 = offset + LdW(base, self + 200u);
        G2B_ST(StW(s, base, c1 + 36u, QuietBits(LdW(base, c1 + 40u))));
        const u32 c2 = offset + LdW(base, self + 200u);
        for (u32 k = 0; k < 6u; ++k) G2B_ST(StW(s, base, c2 + 52u + 4u * k, 0));
        G2B_STF(c2 + 48u, silent);
        v = (v + 1u) & 0xFFu;
      } while (v < LdB(base, self + 56u));
    }
    ctx.r3.u64 = self64 + 16u;
    ctx.r5.s64 = 0;
    ctx.r4.s64 = 2;
    const u32 fn = LdW(base, LdW(base, self + 16u) + 84u);
    G2B_VCALL(fn);
  }
  if ((LdB(base, self + 172u) & 4u) != 0) {
    const u32 first_context = LdW(base, self + 200u);
    ctx.fpscr.disableFlushMode();
    const double gain = double(REX_LOAD_D_F32(first_context, 40));
    const u32 fade = (LdH(base, self + 174u) - 1u) & 0xFFFFu;
    G2B_ST(StH(s, base, self + 174u, fade));
    const double faded = fade != 0 ? REX_FMULS(gain, double(std::bit_cast<float>(u32(REX_RO_U32(0x8224634C, 0x3F000000))))) : silent;
    if (LdB(base, self + 56u) != 0) {
      u32 i = 0;
      do {
        G2B_STF(88u * i + LdW(base, self + 200u) + 40u, faded);
        i = (i + 1u) & 0xFFu;
      } while (i < LdB(base, self + 56u));
    }
  }
  depth = LdW(base, kLock + 4u);
  G2B_ST(SpinLeave<C>(ctx, base, s, depth, false));

  ctx.r3.u64 = LdW(base, self + 184u);
  G2B_CALL(C::__imp__sub_829150A8(ctx, base, s));
  if (LdB(base, self + 292u) == 2u) {
    ctx.r3.u64 = self64;
    G2B_CALL(C::sub_8291A560(ctx, base, s));
  }
  if (LdB(base, self + 56u) != 0) {
    u32 v = 0;
    do {
      ctx.r4.u64 = v;
      ctx.r3.u64 = LdW(base, self + 184u);
      G2B_CALL(C::__imp__sub_829148E8(ctx, base, s));
      const u64 available = ctx.r3.u64;
      u64 used = 0;
      if (u32(available) != 0) {
        ctx.r5.s64 = i64(packet);
        ctx.r3.u64 = LdW(base, self + 184u);
        ctx.r4.u64 = v;
        G2B_CALL(C::sub_82914B28(ctx, base, s));
        while (ctx.r3.u32 != 0) {
          const u32 frames = ctx.r3.u32;
          const u32 c = 88u * v + LdW(base, self + 200u);
          G2B_ST(StW(s, base, c, LdW(base, packet)));
          G2B_ST(StW(s, base, c + 4u, frames));
          G2B_ST(StW(s, base, c + 8u, 0));
          ctx.r3.u64 = u64(88u * v) + LdW(base, self + 200u);
          G2B_CALL(C::sub_82920F50(ctx, base, s));
          ctx.r5.u64 = ctx.r3.u64;
          ctx.r6.s64 = i64(packet);
          ctx.r3.u64 = LdW(base, self + 184u);
          ctx.r4.u64 = v;
          used += ctx.r5.u64;
          G2B_CALL(C::sub_82914978(ctx, base, s));
          const u32 after = 88u * v + LdW(base, self + 200u);
          if (LdW(base, after + 24u) == LdW(base, after + 28u)) break;
          ctx.r5.s64 = i64(packet);
          ctx.r3.u64 = LdW(base, self + 184u);
          ctx.r4.u64 = v;
          G2B_CALL(C::sub_82914B28(ctx, base, s));
        }
      }
      if (!(u32(available - used) > LdH(base, self + 276u + 2u * v))) need_more = true;
      ctx.r4.u64 = available;
      ctx.r3.s64 = 4;
      G2B_CALL(C::__imp__sub_8291FEF0(ctx, base, s));
      ctx.r4.u64 = used;
      ctx.r3.s64 = 5;
      G2B_CALL(C::__imp__sub_8291FEF0(ctx, base, s));
      ctx.r4.s64 = 0;
      ctx.r3.u64 = LdW(base, self + 184u);
      G2B_CALL(C::sub_82914E58(ctx, base, s));
      const u32 c = 88u * v + LdW(base, self + 200u);
      G2B_ST(StW(s, base, self + 168u, ctx.r3.u32));
      G2B_ST(SilenceRest<C>(ctx, base, s, c, rest));
      if (rest != 0) silenced = true;
      if (v == 0) {
        ctx.r4.s64 = 1;
        ctx.r3.s64 = 3;
        G2B_CALL(C::__imp__sub_8291FEF0(ctx, base, s));
      }
      v = (v + 1u) & 0xFFu;
    } while (v < LdB(base, self + 56u));
  }

  ctx.r3.u64 = self64;
  G2B_CALL(C::sub_82919C78(ctx, base, s));
  const u32 wait = ctx.r3.u32;
  G2B_ST(SpinEnter<C>(ctx, base, s, depth, unused));
  if (LdB(base, self + 56u) != 0) {
    u32 i = 0;
    do {
      const u32 c = 88u * i + LdW(base, self + 200u);
      G2B_ST(StW(s, base, c + 36u, QuietBits(LdW(base, c + 40u))));
      i = (i + 1u) & 0xFFu;
    } while (i < LdB(base, self + 56u));
    depth = LdW(base, kLock + 4u);
  }
  if (silenced) {
    const u32 ending = LdB(base, self + 172u);
    if ((ending & 8u) == 0) {
      bool unplayed = false;
      u32 b = 0;
      for (;;) {
        const u32 link = LdW(base, b != 0 ? LdW(base, head + 8u) + b : head);
        b = link != head ? link - LdW(base, head + 8u) : 0;
        if (b == 0) break;
        if (LdB(base, b + 116u) != 4u) unplayed = true;
      }
      if (!unplayed) {
        ctx.r3.u64 = self64 + 16u;
        ctx.r5.s64 = 16;
        ctx.r4.s64 = 16;
        const u32 fn = LdW(base, LdW(base, self + 16u) + 84u);
        G2B_VCALL(fn);
        depth = LdW(base, kLock + 4u);
      }
    } else if (wait == 0 && (ending & 0x10u) == 0) {
      ctx.r4.s64 = 1;
      ctx.r3.u64 = self64;
      const u32 fn = LdW(base, LdW(base, self) + 52u);
      G2B_VCALL(fn);
      depth = LdW(base, kLock + 4u);
    }
  }
  const u32 fading = LdB(base, self + 172u);
  if ((fading & 4u) != 0 && (LdH(base, self + 174u) == 0 || (fading & 0x10u) != 0)) {
    ctx.r4.s64 = 1;
    ctx.r3.u64 = self64;
    const u32 fn = LdW(base, LdW(base, self) + 52u);
    G2B_VCALL(fn);
    depth = LdW(base, kLock + 4u);
  }
  const u32 running = LdB(base, self + 172u);
  if ((running & 1u) == 0 || (running & 0x10u) != 0) {
    const u32 first = LdW(base, head);
    u64 next = first != head ? u64(first) - u64(LdW(base, head + 8u)) : 0;
    while (u32(next) != 0) {
      const u64 buffer = next;
      const u32 link = LdW(base, LdW(base, head + 8u) + u32(buffer));
      next = link != head ? u64(link) - u64(LdW(base, head + 8u)) : 0;
      if (LdB(base, u32(buffer) + 116u) != 4u) continue;
      G2B_ST(SpinLeaveWith<C>(ctx, base, s, depth, LdW(base, kLock + 8u), false));
      G2B_ST(SpinLeaveNowAt<C>(ctx, base, s, own));
      ctx.r3.u64 = self64 + 16u;
      ctx.r5.s64 = 0;
      ctx.r4.u64 = buffer;
      const u32 fn = LdW(base, LdW(base, self + 16u) + 92u);
      G2B_VCALL(fn);
      G2B_ST(SpinEnterAt<C>(ctx, base, s, own, depth, unused));
      G2B_ST(SpinEnter<C>(ctx, base, s, depth, unused));
    }
  }
  G2B_ST(SpinLeaveWith<C>(ctx, base, s, depth, LdW(base, kLock + 8u), false));

  if (need_more) {
    ctx.r3.u64 = LdW(base, self + 184u);
    G2B_CALL(C::sub_829146D8(ctx, base, s));
    if (ctx.r3.s32 != 0) {
      ctx.r3.u64 = LdW(base, self + 184u);
      G2B_CALL(C::__imp__sub_829152C0(ctx, base, s));
      if (ctx.r3.s32 < 0) { const u64 failed = ctx.r3.u64; G2B_AD10_EXIT(failed); }
    }
  }
  G2B_AD10_EXIT(0);
}
}
#undef G2B_AD10_EXIT

// sub_8291C1A0: one audio block of the voice class that decodes PCM itself (this, r5 = the submitted buffer's link or 0). Under the spin
// lock a render target is asked for (sub_82915400 into the frame, sub_82915588 with the voice count); a failure is returned. The step
// record at this+184 gets the target's buffer and 256 frames. A voice that is not running (bit 0 of this[172] clear, or bit 4 set) has
// its block silenced and returns 1. A running voice first takes a pending restart (bit 1: the gain this[224] back to this[112], the
// step's filter state cleared, slot 21 of the object at this+16 with 2, 0) and a pending fade (bit 2: the count this[174] down by one
// and the gain halved, or zeroed when the count runs out). Then, after sub_8291FEF0(6, 1), source buffers are consumed until the block
// is full or no buffer is left: a finished buffer either loops (its count at +16, -1 for ever; the position back to its word 20 and
// the callback this[180] told) or is handed back through slot 23 of the object at this+16; the next buffer is the first of the list at
// this+20, marked started (byte 117); sub_82920F50(step) converts, and the position this[120] and the total this[168] move on. At the
// end the rest of the block is silenced, an empty list is reported (slot 21 with 16, 16, or slot 13 of this with 1 when bit 3 is
// set), and a fade that has run out or is forced (bit 4) is reported through slot 13 too. Returns 0.
namespace n_8291C1A0 {

#if PGR4_SDK_AUDIO_G2B_OFF || defined(PGR4_SDK_AUDIO_G2B_OFF_8291C1A0)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  const u64 self64 = ctx.r3.u64;
  const u32 self = u32(self64), step = self + 184u;
  const u64 submitted = ctx.r5.u32 != 0 ? ctx.r5.u64 - 8u : 0;
  G2B_ENTER(192);
  const u32 target = sp1 + 80u;
  u32 depth = 0, rest = 0;
  u64 unused = 0;
  G2B_ST(SpinEnter<C>(ctx, base, s, depth, unused));
  ctx.r4.s64 = i64(target);
  ctx.r3.u64 = submitted;
  G2B_CALL(C::sub_82915400(ctx, base, s));
  u64 result = ctx.r3.u64;
  if (s32(result) >= 0) {
    const u32 voices = LdB(base, self + 56u);
    ctx.r5.s64 = 1;
    ctx.r4.s64 = i64(target);
    ctx.r3.u64 = submitted;
    G2B_ST(StBs(s, base, target + 1u, voices));
    G2B_CALL(C::sub_82915588(ctx, base, s));
    result = ctx.r3.u64;
  }
  if (s32(result) < 0) {
    depth = LdW(base, kLock + 4u);
    G2B_ST(SpinLeave<C>(ctx, base, s, depth, false));
    ctx.r3.u64 = result;
    G2B_LEAVE();
    return true;
  }
  G2B_ST(StW(s, base, step + 20u, LdW(base, target + 8u)));
  G2B_ST(StW(s, base, step + 24u, 256u));
  G2B_ST(StW(s, base, step + 28u, 0));
  const u32 state = LdB(base, self + 172u);
  if ((state & 1u) == 0 || (state & 0x10u) != 0) {
    G2B_ST(SilenceRest<C>(ctx, base, s, step, rest));
    depth = LdW(base, kLock + 4u);
    G2B_ST(SpinLeave<C>(ctx, base, s, depth, false));
    ctx.r3.u64 = 1;
    G2B_LEAVE();
    return true;
  }
  ctx.fpscr.disableFlushMode();
  const double silent = double(std::bit_cast<float>(u32(REX_RO_U32(0x82258A0C, 0x00000000))));
  if ((state & 2u) != 0) {
    G2B_ST(StW(s, base, self + 224u, QuietBits(LdW(base, self + 112u))));
    G2B_ST(StW(s, base, step + 36u, QuietBits(LdW(base, step + 40u))));
    for (u32 i = 0; i < 6u; ++i) G2B_ST(StW(s, base, step + 52u + 4u * i, 0));
    G2B_STF(step + 48u, silent);
    ctx.r3.u64 = self64 + 16u;
    ctx.r5.s64 = 0;
    ctx.r4.s64 = 2;
    const u32 fn = LdW(base, LdW(base, self + 16u) + 84u);
    G2B_VCALL(fn);
  }
  if ((LdB(base, self + 172u) & 4u) != 0) {
    const u32 fade = (LdH(base, self + 174u) - 1u) & 0xFFFFu;
    ctx.fpscr.disableFlushMode();
    const double gain = double(REX_LOAD_D_F32(self, 224));
    G2B_ST(StH(s, base, self + 174u, fade));
    const double faded = fade != 0 ? REX_FMULS(gain, double(std::bit_cast<float>(u32(REX_RO_U32(0x8224634C, 0x3F000000))))) : silent;
    G2B_STF(self + 224u, faded);
  }
  depth = LdW(base, kLock + 4u);
  G2B_ST(SpinLeave<C>(ctx, base, s, depth, false));
  ctx.r4.s64 = 1;
  ctx.r3.s64 = 6;
  G2B_CALL(C::__imp__sub_8291FEF0(ctx, base, s));

  u64 buffer = 0;       // the source buffer in use (its address may carry a borrow from the list's offset in its high word)
  for (;;) {
    u64 next = buffer;
    if (u32(buffer) != 0 && LdW(base, self + 188u) == LdW(base, self + 192u)) {
      const u32 loops = LdW(base, u32(buffer) + 16u);
      if (loops == 0) {
        ctx.r3.u64 = self64 + 16u;
        ctx.r5.s64 = 0;
        ctx.r4.u64 = buffer;
        const u32 fn = LdW(base, LdW(base, self + 16u) + 92u);
        G2B_VCALL(fn);
        next = 0;
      } else {
        if (loops != 0xFFFFFFFFu) G2B_ST(StW(s, base, u32(buffer) + 16u, loops - 1u));
        G2B_ST(StW(s, base, self + 120u, LdW(base, u32(buffer) + 20u)));
        const u32 callback = LdW(base, self + 180u);
        if (callback != 0) {
          const u32 context = LdW(base, self + 12u);
          ctx.r3.s64 = i64(target);
          G2B_ST(StWs(s, base, target + 8u, 0));
          G2B_ST(StWs(s, base, target, context));
          G2B_ST(StWs(s, base, target + 4u, LdW(base, u32(buffer) + 36u)));
          G2B_VCALL(callback);
        }
      }
    }
    if (LdW(base, step + 24u) == LdW(base, step + 28u)) break;
    if (u32(next) == 0) {
      G2B_ST(SpinEnter<C>(ctx, base, s, depth, unused));
      u32 owner = ctx.r13.u32;
      const u32 first = LdW(base, self + 20u);
      next = first != self + 20u ? u64(first) - u64(LdW(base, self + 28u)) : 0;
      if (u32(next) != 0 && LdB(base, u32(next) + 117u) == 0) {
        if (LdW(base, self + 272u) != 0) G2B_ST(StW(s, base, self + 272u, 0));
        else G2B_ST(StW(s, base, self + 120u, LdW(base, u32(next) + 28u)));
        G2B_ST(StB(s, base, u32(next) + 117u, 1));
        owner = LdW(base, kLock + 8u);
        depth = LdW(base, kLock + 4u);
      }
      G2B_ST(SpinLeaveWith<C>(ctx, base, s, depth, owner, false));
    }
    buffer = next;
    if (u32(buffer) == 0) break;
    const u32 length = LdW(base, u32(buffer) + 16u) != 0 ? LdW(base, u32(buffer) + 24u) : LdW(base, u32(buffer) + 32u);
    const u32 data = LdW(base, u32(buffer) + 8u);
    const u32 position = LdW(base, self + 120u);
    G2B_ST(StW(s, base, step + 4u, length));
    G2B_ST(StW(s, base, step, data));
    G2B_ST(StW(s, base, step + 8u, position < length ? position : length));
    ctx.r3.u64 = self64 + 184u;
    G2B_CALL(C::sub_82920F50(ctx, base, s));
    const u32 consumed = ctx.r3.u32;
    G2B_ST(SpinEnter<C>(ctx, base, s, depth, unused));
    if (LdW(base, self + 120u) == position) G2B_ST(StW(s, base, self + 120u, consumed + position));
    G2B_ST(StW(s, base, self + 168u, LdW(base, self + 168u) + consumed));
    depth = LdW(base, kLock + 4u);
    G2B_ST(SpinLeave<C>(ctx, base, s, depth, false));
  }

  G2B_ST(SpinEnter<C>(ctx, base, s, depth, unused));
  G2B_ST(StW(s, base, step + 36u, QuietBits(LdW(base, step + 40u))));
  G2B_ST(SilenceRest<C>(ctx, base, s, step, rest));
  if (rest != 0) {
    if ((LdB(base, self + 172u) & 8u) != 0) {
      ctx.r4.s64 = 1;
      ctx.r3.u64 = self64;
      const u32 fn = LdW(base, LdW(base, self) + 52u);
      G2B_VCALL(fn);
    } else {
      const u32 first = LdW(base, self + 20u);
      if (first == self + 20u || first == LdW(base, self + 28u)) {
        ctx.r3.u64 = self64 + 16u;
        ctx.r5.s64 = 16;
        ctx.r4.s64 = 16;
        const u32 fn = LdW(base, LdW(base, self + 16u) + 84u);
        G2B_VCALL(fn);
      }
    }
  }
  const u32 ending = LdB(base, self + 172u);
  if ((ending & 4u) != 0 && (LdH(base, self + 174u) == 0 || (ending & 0x10u) != 0)) {
    ctx.r4.s64 = 1;
    ctx.r3.u64 = self64;
    const u32 fn = LdW(base, LdW(base, self) + 52u);
    G2B_VCALL(fn);
  }
  depth = LdW(base, kLock + 4u);
  G2B_ST(SpinLeave<C>(ctx, base, s, depth, false));
  ctx.r3.u64 = 0;
  G2B_LEAVE();
  return true;
}
}

// sub_8291D558: the engine object's shutdown (the body of its destructor; this). In order: the vtable word 0x822465DC; sub_8291FE98(this);
// the object at this[64]'s member at +68 gets its slot 7 called with 0; when the worker threads run (this[304]), the event at 0x82CAD274
// is set and each of the six thread handles at this+308 is waited for (sub_826A4890(handle, -1)), closed (sub_826A5678) and cleared;
// under the critical section 0x82A7FF10 the title-terminate notification at 0x82CAD230 is taken out and its first word cleared; the
// work list at this+80 and those of the this[128] 44-byte entries at this[124] are emptied (DrainList); the objects at this[64], this[60]
// and the twelve words at this+12 are released and cleared, as is the engine's global word; four lists are closed (sub_8291FFD8); the
// vtable word becomes 0x822465C8, the object at this[8] is released through its slot 1, and the vtable word becomes 0x82245350.
namespace n_8291D558 {

#if PGR4_SDK_AUDIO_G2B_OFF || defined(PGR4_SDK_AUDIO_G2B_OFF_8291D558)
inline constexpr bool kOff = true;
#else
inline constexpr bool kOff = false;
#endif
template <class C, class S> inline bool Native(PPCContext& __restrict ctx, u8* base, S& s) {
  if (kOff) return false;
  constexpr u32 kStopEvent = 0x82CAD274u, kNotification = 0x82CAD230u, kSection = 0x82A7FF10u;
  const u64 self64 = ctx.r3.u64;
  const u32 self = u32(self64);
  G2B_ENTER(176);
  G2B_ST(StW(s, base, self, 0x822465DCu));
  G2B_CALL(C::__imp__sub_8291FE98(ctx, base, s));
  const u32 mixer = LdW(base, self + 64u);
  if (mixer != 0) {
    ctx.r3.u64 = LdW(base, mixer + 68u);
    ctx.r4.s64 = 0;
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 28u);
    G2B_VCALL(fn);
  }
  if (LdW(base, self + 304u) != 0) {
    ctx.r5.s64 = 0;
    ctx.r3.u64 = SX(kStopEvent);
    ctx.r4.s64 = 1;
    G2B_CALL(C::__imp__KeSetEvent(ctx, base, s));
    for (u32 thread = self + 308u; thread != self + 332u; thread += 4u) {
      ctx.r3.u64 = LdW(base, thread);
      if (ctx.r3.u32 == 0) continue;
      ctx.r4.s64 = -1;
      G2B_CALL(C::__imp__sub_826A4890(ctx, base, s));
      ctx.r3.u64 = LdW(base, thread);
      G2B_CALL(C::__imp__sub_826A5678(ctx, base, s));
      G2B_ST(StW(s, base, thread, 0));
    }
  }
  ctx.r3.u64 = SX(kSection);
  G2B_CALL(C::__imp__RtlEnterCriticalSection(ctx, base, s));
  if (LdW(base, kNotification) != 0) {
    ctx.r4.s64 = 0;
    ctx.r3.u64 = SX(kNotification);
    G2B_CALL(C::__imp__ExRegisterTitleTerminateNotification(ctx, base, s));
    G2B_ST(StW(s, base, kNotification, 0));
  }
  ctx.r3.u64 = SX(kSection);
  G2B_CALL(C::__imp__RtlLeaveCriticalSection(ctx, base, s));
  G2B_ST(DrainList<C>(ctx, base, s, self64 + 80u));
  if (LdB(base, self + 128u) != 0) {
    u32 i = 0;
    do {
      G2B_ST(DrainList<C>(ctx, base, s, u64(44u * i) + LdW(base, self + 124u)));
      i += 1u;
    } while (i < LdB(base, self + 128u));
  }
  ctx.r3.u64 = LdW(base, self + 64u);
  if (ctx.r3.u32 != 0) {
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 12u);
    G2B_VCALL(fn);
    G2B_ST(StW(s, base, self + 64u, 0));
  }
  G2B_ST(StW(s, base, kEngine, 0));
  ctx.r3.u64 = LdW(base, self + 60u);
  if (ctx.r3.u32 != 0) {
    G2B_CALL(C::sub_8291E250(ctx, base, s));
    G2B_ST(StW(s, base, self + 60u, 0));
  }
  for (u32 slot = self + 12u; slot != self + 60u; slot += 4u) {
    ctx.r3.u64 = LdW(base, slot);
    if (ctx.r3.u32 == 0) continue;
    G2B_CALL(C::sub_8291E250(ctx, base, s));
    G2B_ST(StW(s, base, slot, 0));
  }
  ctx.r3.u64 = self64 + 104u;
  G2B_CALL(C::__imp__sub_8291FFD8(ctx, base, s));
  ctx.r3.u64 = self64 + 92u;
  G2B_CALL(C::__imp__sub_8291FFD8(ctx, base, s));
  ctx.r3.u64 = self64 + 80u;
  G2B_CALL(C::__imp__sub_8291FFD8(ctx, base, s));
  ctx.r3.u64 = self64 + 68u;
  G2B_CALL(C::__imp__sub_8291FFD8(ctx, base, s));
  ctx.r3.u64 = LdW(base, self + 8u);
  G2B_ST(StW(s, base, self, 0x822465C8u));
  if (ctx.r3.u32 != 0) {
    const u32 fn = LdW(base, LdW(base, ctx.r3.u32) + 4u);
    G2B_VCALL(fn);
    G2B_ST(StW(s, base, self + 8u, 0));
  }
  G2B_ST(StW(s, base, self, 0x82245350u));
  G2B_LEAVE();
  return true;
}
}

}  // namespace pgr4_sdk_audio_g2b

namespace n_82916E20 = pgr4_sdk_audio_g2b::n_82916E20;
namespace n_829195F0 = pgr4_sdk_audio_g2b::n_829195F0;
namespace n_82919C78 = pgr4_sdk_audio_g2b::n_82919C78;
namespace n_8291ABA0 = pgr4_sdk_audio_g2b::n_8291ABA0;
namespace n_8291AD10 = pgr4_sdk_audio_g2b::n_8291AD10;
namespace n_8291C1A0 = pgr4_sdk_audio_g2b::n_8291C1A0;
namespace n_8291D558 = pgr4_sdk_audio_g2b::n_8291D558;

}  // namespace banjo::hand
