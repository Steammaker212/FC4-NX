// From sasrt-nx's app/src/cpu/hot/banjo_hand_natives.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

REX_EXTERN(__imp__sub_82C92CC8);  // the stack cookie check (its failure path)
REX_EXTERN(sub_82C92CC8);         // ... through its hook (the copies inside the natives below call it so)

// The natives: X(index, key, name, unit of the size histogram, description). The keys are defined in
// app/src/cpu/banjo_hot_guest.cpp; the code of each is below, in namespace banjo::hand::n_<address>.
#define SASRT_HAND_NATIVES(X)                                                                                    \
  X(0, sasrt_hand_cookie_check, "stack cookie check", "calls",                                                   \
    "Hand-written native of the C runtime's stack cookie check (sub_82C92CC8, at the end of every function with "  \
    "a stack buffer): the equal path inside each localized copy instead of a real call that stored and loaded "     \
    "all of its registers (and that kept the guard from comparing those copies); the failure path declines")       \
  X(1, sasrt_hand_water_table, "water table lookup", "calls",                                                    \
    "Hand-written native of the water thread's table lookup (sub_82872180): no host flush-mode switch (two msr "  \
    "fpcr a call), no stack round trips; declines denormal or tiny lanes and the original's other paths; checked "  \
    "by the guards of the hooks that contain it")                                                               \
  X(2, sasrt_hand_sphere_fit, "bounding sphere fit", "calls",                                                    \
    "Hand-written native of the renderer thread's bounding sphere of a point list (sub_8279A888): the flush mode "  \
    "stays on through its distance loop, the square root and add of each point computed mode-free (two msr fpcr "  \
    "a point before); otherwise the machine copy's statements; checked by the guards of its hooks") \
  X(3, sasrt_hand_resampler, "audio resampler", "calls", \
    "Hand-written native of the audio resampler (sub_82720840): the unaligned vector store of each step " \
    "as one 16-byte store instead of the stvlx / stvrx byte-piece helpers; otherwise the machine copy's " \
    "statements; checked by the guards of its hooks") \
  X(4, sasrt_hand_water_step, "water simulation step", "calls", \
    "Hand-written native of the water surface simulation step (sub_8286C230, the hottest guest function): each " \
    "misaligned vector store (four stvewx of one vector) as one 16-byte store instead of four lane extractions, " \
    "byte swaps, stores and card marks; otherwise the machine copy's statements; checked by the guards of its hooks")

namespace banjo::hand {

enum : uint32_t {
#define SASRT_HAND_ENUM(ID, KEY, NAME, UNIT, DESC) k_##KEY = ID,
  SASRT_HAND_NATIVES(SASRT_HAND_ENUM)
#undef SASRT_HAND_ENUM
#define SASRT_HAND_ONE(ID, KEY, NAME, UNIT, DESC) +1
  kNatives = 0 SASRT_HAND_NATIVES(SASRT_HAND_ONE)
#undef SASRT_HAND_ONE
};
// The natives' own keys (banjo_hot_guest.cpp), each read once: 0 not read yet, 1 off, 2 on.
extern uint8_t g_state[kNatives + 1];
extern const char* const kNames[kNatives + 1];
extern const char* const kKeys[kNatives + 1];
extern const char* const kUnits[kNatives + 1];
uint8_t Init(uint32_t which);
[[gnu::always_inline]] inline bool On(uint32_t which) {
  const uint8_t state = g_state[which];
  if (state == 2) [[likely]] return true;
  return state == 0 && Init(which) == 2;
}

namespace detail {

// 16 bytes through a register (any alignment; one NEON load or store on the A57).
struct B16 {
  uint8_t b[16];
};
[[gnu::always_inline]] inline B16 L16(const uint8_t* p) {
  B16 v;
  std::memcpy(v.b, p, 16);
  return v;
}
[[gnu::always_inline]] inline void S16(uint8_t* p, const B16& v) { std::memcpy(p, v.b, 16); }

// 1 <= n <= 64; all loads before all stores (memmove semantics for dst <= src overlap).
[[gnu::always_inline]] inline void CopySmall(uint8_t* d, const uint8_t* s, uint32_t n) {
  if (n >= 16) {
    if (n > 32) {
      const B16 a = L16(s), b = L16(s + 16), c = L16(s + n - 32), e = L16(s + n - 16);
      S16(d, a);
      S16(d + 16, b);
      S16(d + n - 32, c);
      S16(d + n - 16, e);
    } else {
      const B16 a = L16(s), e = L16(s + n - 16);
      S16(d, a);
      S16(d + n - 16, e);
    }
  } else if (n >= 8) {
    uint64_t a, e;
    std::memcpy(&a, s, 8);
    std::memcpy(&e, s + n - 8, 8);
    std::memcpy(d, &a, 8);
    std::memcpy(d + n - 8, &e, 8);
  } else if (n >= 4) {
    uint32_t a, e;
    std::memcpy(&a, s, 4);
    std::memcpy(&e, s + n - 4, 4);
    std::memcpy(d, &a, 4);
    std::memcpy(d + n - 4, &e, 4);
  } else if (n >= 2) {
    uint16_t a, e;
    std::memcpy(&a, s, 2);
    std::memcpy(&e, s + n - 2, 2);
    std::memcpy(d, &a, 2);
    std::memcpy(d + n - 2, &e, 2);
  } else {
    *d = *s;
  }
}

// 64 < n <= 128; all loads before all stores. (Banjo's calls: a fifth are 64 to 127 bytes.)
[[gnu::always_inline]] inline void CopyMedium(uint8_t* d, const uint8_t* s, uint32_t n) {
  const B16 a = L16(s), b = L16(s + 16), c = L16(s + 32), e = L16(s + 48);
  const B16 f = L16(s + n - 64), g = L16(s + n - 48), h = L16(s + n - 32), i = L16(s + n - 16);
  S16(d, a);
  S16(d + 16, b);
  S16(d + 32, c);
  S16(d + 48, e);
  S16(d + n - 64, f);
  S16(d + n - 48, g);
  S16(d + n - 32, h);
  S16(d + n - 16, i);
}

// 1 <= n <= 64, every byte = v.
[[gnu::always_inline]] inline void FillSmall(uint8_t* d, uint8_t v, uint32_t n) {
  if (n >= 16) {
    B16 x;
    std::memset(x.b, v, 16);
    S16(d, x);
    S16(d + n - 16, x);
    if (n > 32) {
      S16(d + 16, x);
      S16(d + n - 32, x);
    }
  } else {
    const uint64_t x = uint64_t(v) * 0x0101010101010101ull;
    if (n >= 8) {
      std::memcpy(d, &x, 8);
      std::memcpy(d + n - 8, &x, 8);
    } else if (n >= 4) {
      std::memcpy(d, &x, 4);
      std::memcpy(d + n - 4, &x, 4);
    } else if (n >= 2) {
      std::memcpy(d, &x, 2);
      std::memcpy(d + n - 2, &x, 2);
    } else {
      *d = v;
    }
  }
}

// [a, a + n) is one stretch of host memory: it does not wrap around 4 GB and (on hosts with the physical-view
// offset) does not cross its boundary. n >= 1.
[[gnu::always_inline]] inline bool Straight(uint32_t a, uint32_t n) {
  if (uint64_t(a) + n > 0x100000000ull) return false;
  return ::banjo::hot::PhysOff(a) == ::banjo::hot::PhysOff(a + n - 1u);
}

// Guest (big-endian) loads and stores through the host's view of guest memory.
[[gnu::always_inline]] inline uint8_t Load8(uint8_t* base, uint32_t a) { return *::banjo::hot::Raw(base, a); }
[[gnu::always_inline]] inline uint32_t Load32(uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline void Store32(uint8_t* base, uint32_t a, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 4);
}
[[gnu::always_inline]] inline void Store64(uint8_t* base, uint32_t a, uint64_t v) {
  v = __builtin_bswap64(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 8);
}

// sasrt-nx (2026-11-08): single-precision steps of the FPU (flush mode off) computed in either mode. 0 < |d| < 2^-126:
// the doubles whose conversion to single the flush mode can change (rex::ppc::DoubleToSingleAnyMode's test).
[[gnu::always_inline]] inline bool SingleTiny(double d) {
  const uint64_t a = std::bit_cast<uint64_t>(d) & 0x7FFFFFFFFFFFFFFFull;
  return a - 1u < 0x3810000000000000ull - 1u;
}
#if defined(__aarch64__)
#define SASRT_HAND_FP_BARRIER(x) __asm__ __volatile__("" : "+w"(x))
#elif defined(__x86_64__) || defined(_M_X64)
#define SASRT_HAND_FP_BARRIER(x) __asm__ __volatile__("" : "+x"(x))
#else
#define SASRT_HAND_FP_BARRIER(x) ((void)0)
#endif
[[gnu::noinline, gnu::cold]] inline double SqrtsOff(double a) noexcept {
  using P = rex::platform::FPSCRPlatform;
  const auto saved = P::getcsr();
  P::setcsr(decltype(saved)(saved & ~decltype(saved)(P::FlushMask)));
  SASRT_HAND_FP_BARRIER(a);
  double r = REX_FSQRTS(a);
  SASRT_HAND_FP_BARRIER(r);
  P::setcsr(saved);
  return r;
}
[[gnu::noinline, gnu::cold]] inline double FaddsOff(double a, double b) noexcept {
  using P = rex::platform::FPSCRPlatform;
  const auto saved = P::getcsr();
  P::setcsr(decltype(saved)(saved & ~decltype(saved)(P::FlushMask)));
  SASRT_HAND_FP_BARRIER(a);
  SASRT_HAND_FP_BARRIER(b);
  double r = REX_FADDS(a, b);
  SASRT_HAND_FP_BARRIER(r);
  P::setcsr(saved);
  return r;
}
#undef SASRT_HAND_FP_BARRIER
// fsqrts: an operand outside the single denormal range converts and roots the same in either mode (a root of a
// normal single is normal).
[[gnu::always_inline]] inline double Sqrts(double a) {
  if (SingleTiny(a)) [[unlikely]] return SqrtsOff(a);
  return REX_FSQRTS(a);
}
// fadds (REX_FADDS: float(a) + float(b)): operands outside the single denormal range convert the same; the sum can
// differ only where it is tiny (the vector mode flushes it to zero; tininess before rounding on AArch64: a sum that
// rounds to FLT_MIN too), so a result of magnitude FLT_MIN or less takes the cold path unless it is an exact
// cancellation (x + -x: +0 in either mode).
[[gnu::always_inline]] inline double Fadds(double a, double b) {
  if (SingleTiny(a) || SingleTiny(b)) [[unlikely]] return FaddsOff(a, b);
  const float fa = float(a), fb = float(b);
  const float r = fa + fb;
  if ((std::bit_cast<uint32_t>(r) & 0x7FFFFFFFu) <= 0x00800000u && !(fa == -fb)) [[unlikely]] return FaddsOff(a, b);
  return double(r);
}

// sasrt-nx (2026-11-08): the four stvewx of one vector at e0, e0 + 4, e0 + 8, e0 + 12 (e0 4-aligned): word j of
// [e0, e0 + 16) gets the vector's lane 3 - (((e0 >> 2) + j) & 3) (the generated code's lane-by-address form); with the
// host's lane order that is the vector rotated by (e0 >> 2) & 3 lanes, then one byte-swapped 16-byte store, and the
// four card marks of the four stores. false: the logged form's run is over (nothing written).
template <class S>
[[gnu::always_inline]] inline bool StoreWordsOfVector(uint8_t* base, S& s, uint32_t e0, const PPCVRegister& v) {
  if (!s.Note(e0, 16u)) return false;
  simde__m128i h = simde_mm_load_si128((const simde__m128i*)v.u8);
  switch ((e0 >> 2) & 3u) {
    case 1:
      h = simde_mm_shuffle_epi32(h, 0x93);  // lanes (3, 0, 1, 2)
      break;
    case 2:
      h = simde_mm_shuffle_epi32(h, 0x4E);  // lanes (2, 3, 0, 1)
      break;
    case 3:
      h = simde_mm_shuffle_epi32(h, 0x39);  // lanes (1, 2, 3, 0)
      break;
    default:
      break;
  }
  simde_mm_storeu_si128((simde__m128i*)REX_RAW_ADDR(e0), REX_BSWAP128(h));
  REX_CARD(e0);
  REX_CARD(e0 + 4u);
  REX_CARD(e0 + 8u);
  REX_CARD(e0 + 12u);
  return true;
}

}  // namespace detail

// ---------------------------------------------------------------------------------------------------------------
// sub_82C92CC8 - the C runtime's stack cookie check (__security_check_cookie): r3 = the cookie the caller saved at its
// entry. The processed original (sasrt_recomp.124.cpp): r11 = the global cookie (0x8316E980), cr6 = compare(r3, r11);
// equal: return; not equal: the failure report (sub_82C9A6A0, which reaches an app hook). r11 and cr6 are locals of
// the generated function (the register diet), so the equal path writes no register and no memory.
//
// Why by hand (2026-11-08): it ends every function with a stack buffer, 73 of the 713 localized copies among them.
// Its failure path reaches an app hook, so tools/localize_native.py could not take it into a copy: every one of those
// copies made a REAL call at its end (all of its registers stored before and loaded after it) and the guard could
// never compare them (a real call cannot be repeated). This native answers the equal path in the copy itself and
// declines the other (the generated copy then makes the real call, as before).
namespace n_82C92CC8 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(k_sasrt_hand_cookie_check)) [[unlikely]] return false;
  return ctx.r3.u32 == detail::Load32(base, 0x8316E980u);
}

}  // namespace n_82C92CC8

// ---------------------------------------------------------------------------------------------------------------
// sub_82872180 - WaterThread's table lookup (the second-hottest guest function of the stock-clock console profile,
// rex_profile_008: 1.9 % of all guest samples). r3 = out A, r4 = out B, r5 = an input vector: each lane times a scale
// (the float at 0x820C6308, splatted), truncated to an int, (i & 0xFF) indexes a table of 8-byte entries at 0x831C8DD0;
// A gets the entries' second floats, B their first. In between the processed original switches the host's flush mode
// off (one scalar float load) and on again (one vector multiply), stores the product to the stack and loads its lanes
// back, stores the four conversions as doublewords and loads their low words back, and puts the table values on the
// stack to load them as a vector.
//
// The samples (tools/switch_hot_pcs.py, 143 in the function): 22 on the two `msr fpcr` and the branch after them;
// the rest spread over the stack round trips. This native has no mode switch: it leaves the mode ON at the end as the
// original does (enableFlushMode: nothing when it already was), and computes the multiply in whatever mode the call
// came with, which gives the original's lanes exactly when no input lane is a denormal and no product is in or next to
// the denormal range (|p| <= 2^-126, where the original's flush to zero could differ): those calls DECLINE, and so do
// the original's other two paths (the flag byte at 0x831C95D0 set: a call; the table not built yet: its builder) and
// outputs that overlap the new stack frame or the table (the original's order of loads and stores would then matter).
// Every register the original writes back is written with the same value (the 64-bit images included: r5-r8 are the
// sign-extended table address + 4, as the original's addi leaves them), every byte it leaves in memory is left (the
// stack temporaries with their final values, once), and the cookie check at the end is the native above.
namespace n_82872180 {

[[gnu::always_inline]] inline bool Tiny(uint32_t b) {
  return (b & 0x7F800000u) <= 0x00800000u && (b & 0x7FFFFFFFu) != 0u;  // denormal, or the smallest normal
}
[[gnu::always_inline]] inline bool Denormal(uint32_t b) { return (b & 0x7F800000u) == 0u && (b & 0x007FFFFFu) != 0u; }

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(k_sasrt_hand_water_table)) [[unlikely]] return false;
  constexpr uint32_t kTable = 0x831C8DD0u, kFlag = 0x831C95D0u, kScale = 0x820C6308u, kCookie = 0x8316E980u;
  if (detail::Load8(base, kFlag) != 0) return false;                      // the original's other path (a call)
  if ((detail::Load32(base, kTable) & 0x7FFFFFFFu) == 0) return false;    // the table is not built yet
  // The new frame (the original's r1 arithmetic: the low word moves, the high word stays).
  PPCRegister r1n = ctx.r1;
  r1n.u32 = ctx.r1.u32 - 176u;
  const uint32_t fr = r1n.u32;
  const uint32_t out_a = ctx.r3.u32 & ~0xFu, out_b = ctx.r4.u32 & ~0xFu, in = ctx.r5.u32 & ~0xFu;
  auto overlaps = [](uint32_t a, uint32_t lo, uint32_t hi) { return a + 16u > lo && a < hi; };
  if (overlaps(out_a, fr, fr + 176u) || overlaps(out_b, fr, fr + 176u) || overlaps(out_a, kTable, kTable + 0x800u))
    [[unlikely]] return false;
  // v63 = the input, v62 = the scale's lvlx, v61 = its lane 0 splatted, v60 = the product (the original's statements).
  PPCVRegister v63, v62, v61, v60;
  simde_mm_store_si128((simde__m128i*)v63.u8, REX_BSWAP128(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(in))));
  {
    const uint32_t t = kScale;
    simde_mm_store_si128((simde__m128i*)v62.u8, REX_SHUFFLE_TABLE(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(t & ~0xF)), &VectorMaskL[(t & 0xF) * 16]));
  }
  simde_mm_store_si128((simde__m128i*)v61.u32, simde_mm_shuffle_epi32(simde_mm_load_si128((simde__m128i*)v62.u32), 0xFF));
  if (Denormal(v61.u32[0]) || Denormal(v63.u32[0]) || Denormal(v63.u32[1]) || Denormal(v63.u32[2]) ||
      Denormal(v63.u32[3])) [[unlikely]]
    return false;
  simde_mm_store_ps(v60.f32, simde_mm_mul_ps(simde_mm_load_ps(v63.f32), simde_mm_load_ps(v61.f32)));
  if (Tiny(v60.u32[0]) || Tiny(v60.u32[1]) || Tiny(v60.u32[2]) || Tiny(v60.u32[3])) [[unlikely]] return false;

  // Accepted. The lanes in guest order (host lane 3 is guest element 0).
  const uint32_t e0 = v60.u32[3], e1 = v60.u32[2], e2 = v60.u32[1], e3 = v60.u32[0];
  PPCRegister f7, f8, f9, f10, f11, f12;
  f8.f64 = rex::ppc::SingleToDoublePure(e1);
  f12.f64 = rex::ppc::SingleToDoublePure(e2);
  f9.s64 = rex::ppc::fctiwz(rex::ppc::SingleToDoublePure(e0));
  f10.s64 = rex::ppc::fctiwz(rex::ppc::SingleToDoublePure(e3));
  f11.s64 = rex::ppc::fctiwz(f12.f64);
  f7.s64 = rex::ppc::fctiwz(f8.f64);
  const uint32_t i0 = (uint32_t(f9.u64) << 3) & 0x7F8u, i1 = (uint32_t(f7.u64) << 3) & 0x7F8u;
  const uint32_t i2 = (uint32_t(f11.u64) << 3) & 0x7F8u, i3 = (uint32_t(f10.u64) << 3) & 0x7F8u;
  const uint32_t a0 = detail::Load32(base, kTable + 4u + i0), a1 = detail::Load32(base, kTable + 4u + i1);
  const uint32_t a2 = detail::Load32(base, kTable + 4u + i2), a3 = detail::Load32(base, kTable + 4u + i3);
  const uint32_t b0 = detail::Load32(base, kTable + i0), b1 = detail::Load32(base, kTable + i1);
  const uint32_t b2 = detail::Load32(base, kTable + i2), b3 = detail::Load32(base, kTable + i3);
  const uint32_t cookie = detail::Load32(base, kCookie);

  // Memory: the back chain, the saved cookie, the conversions' doublewords (+80 holds the last one, f7), the vector
  // temporary at +112 (its last contents: B), out A, out B.
  if (!s.Note(fr, 4)) [[unlikely]] return true;
  detail::Store32(base, fr, ctx.r1.u32);
  if (!s.Note(fr + 128u, 4)) [[unlikely]] return true;
  detail::Store32(base, fr + 128u, cookie);
  if (!s.Note(fr + 80u, 24)) [[unlikely]] return true;
  detail::Store64(base, fr + 80u, f7.u64);
  detail::Store64(base, fr + 88u, f10.u64);
  detail::Store64(base, fr + 96u, f11.u64);
  const uint32_t qa0 = rex::ppc::QuietSingleBits(a0), qa1 = rex::ppc::QuietSingleBits(a1);
  const uint32_t qa2 = rex::ppc::QuietSingleBits(a2), qa3 = rex::ppc::QuietSingleBits(a3);
  const uint32_t qb0 = rex::ppc::QuietSingleBits(b0), qb1 = rex::ppc::QuietSingleBits(b1);
  const uint32_t qb2 = rex::ppc::QuietSingleBits(b2), qb3 = rex::ppc::QuietSingleBits(b3);
  if (!s.Note(fr + 112u, 16)) [[unlikely]] return true;
  REX_CARD(fr + 112u);
  detail::Store32(base, fr + 112u, qb0);
  detail::Store32(base, fr + 116u, qb1);
  detail::Store32(base, fr + 120u, qb2);
  detail::Store32(base, fr + 124u, qb3);
  if (!s.Note(out_a, 16)) [[unlikely]] return true;
  REX_CARD(out_a);
  detail::Store32(base, out_a, qa0);
  detail::Store32(base, out_a + 4u, qa1);
  detail::Store32(base, out_a + 8u, qa2);
  detail::Store32(base, out_a + 12u, qa3);
  if (!s.Note(out_b, 16)) [[unlikely]] return true;
  REX_CARD(out_b);
  detail::Store32(base, out_b, qb0);
  detail::Store32(base, out_b + 4u, qb1);
  detail::Store32(base, out_b + 8u, qb2);
  detail::Store32(base, out_b + 12u, qb3);

  // Registers, as the original leaves them.
  PPCRegister t5;
  t5.s64 = int64_t(-2095251456) + -29232 + 4;  // r31 + 4, sign-extended as the original's addi leaves it
  ctx.r3.u64 = cookie;
  ctx.r4.s64 = r1n.s64 + 112;
  ctx.r5 = t5;
  ctx.r6 = t5;
  ctx.r7 = t5;
  ctx.r8 = t5;
  ctx.r9.u64 = i0;
  ctx.r10.u64 = i3;
  ctx.f1.f64 = rex::ppc::SingleToDoublePure(b1);
  ctx.f2.f64 = rex::ppc::SingleToDoublePure(b0);
  ctx.f3.f64 = rex::ppc::SingleToDoublePure(a3);
  ctx.f4.f64 = rex::ppc::SingleToDoublePure(a2);
  ctx.f5.f64 = rex::ppc::SingleToDoublePure(a1);
  ctx.f6.f64 = rex::ppc::SingleToDoublePure(a0);
  ctx.f7 = f7;
  ctx.f8 = f8;
  ctx.f9 = f9;
  ctx.f10 = f10;
  ctx.f11 = f11;
  ctx.f12 = f12;
  ctx.f13.f64 = rex::ppc::SingleToDoublePure(b3);
  ctx.v63 = v63;
  ctx.v62 = v62;
  ctx.v61 = v61;
  ctx.v60 = v60;
  // v59 / v58: the vector loads of the temporary (A, then B) as the original's lvx leaves them.
  ctx.v59.u32[3] = qa0;
  ctx.v59.u32[2] = qa1;
  ctx.v59.u32[1] = qa2;
  ctx.v59.u32[0] = qa3;
  ctx.v58.u32[3] = qb0;
  ctx.v58.u32[2] = qb1;
  ctx.v58.u32[1] = qb2;
  ctx.v58.u32[0] = qb3;
  ctx.fpscr.enableFlushMode();  // the original's last mode change (nothing when it was on already)
  // The cookie check (its native: equal, nothing to do). Unequal only if another thread rewrote the global: the
  // original's real call, which a guarded run cannot repeat.
  if (detail::Load32(base, kCookie) != cookie) [[unlikely]] {
    if (s.Open()) return true;
    ctx.r1 = r1n;
    __imp__sub_82C92CC8(ctx, base);
    ctx.r1.s64 = ctx.r1.s64 + 176;
    return true;
  }
  ctx.r1.s64 = r1n.s64 + 176;
  return true;
}

}  // namespace n_82872180

// n_8279A888: left out, its code is the game's own (recompiled) with edits; natives.csv says what it does.

// n_82720840: left out, its code is the game's own (recompiled) with edits; natives.csv says what it does.

// n_8286C230: left out, its code is the game's own (recompiled) with edits; natives.csv says what it does.

}  // namespace banjo::hand
