// From pgr3-nx's app/src/cpu/hot/pgr3_hand_common.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
// pgr3-nx (2026-12-02): what PGR3's hand-written natives share (app/src/cpu/hot/pgr3_hand_*.h). Included inside
// `namespace banjo::hand` at the end of banjo_hand_natives.h, after the base's helpers (detail::Straight, On); no
// #include lines here (banjo_hand_natives.h has them, and the generated pch's macros are in scope where the copies use
// these templates). Blur's audio natives' helpers (blur-nx app/src/cpu/hot/blur_hand_natives_audio.h, GPL-3.0, the same
// developers' later game) taken as they were.
//
// The rules (docs/hand-and-machine-optimising-guide.md, section 3, with the user's word of 2026-12-02 for audio):
//   - An EXACT native writes every guest byte the original writes and leaves every register the original leaves that
//     a caller can read (hand.txt exact=); the guard compares it with the original's statements.
//   - An INEXACT native (the audio ones: hand.txt `inexact`; the user: "doing non-exact audio changes is permitted")
//     may compute the samples another way (fused, reordered, a block at a time) but never the engine's state: voice
//     positions, gains, counters and every pointer the game follows are written as the original writes them. It
//     declines while the guard runs (Runs<S>()), so the guard compares the copy with the original instead.
//   - A native declines (returns false before writing anything) where its assumptions fail: the copy then runs.
//   - Guest calls from a native: hand.txt calls=, C::sub_X(ctx, base, s), with the arguments in ctx and ctx.r1 at the
//     frame the original allocates; virtual calls through PGR3_CALL_VIRTUAL.

#if defined(__SWITCH__) && !defined(REX_SITE_CACHE_OFF)
#define PGR3_CALL_VIRTUAL(fn) REX_CALL_INDIRECT_FUNC_AT(0, 0, fn)
#else
#define PGR3_CALL_VIRTUAL(fn) REX_CALL_INDIRECT_FUNC(fn)
#endif

namespace pgr3 {

// Big-endian guest memory: loads, and stores that mark their store cards (banjo::hot::Card) as the generated code does.
[[gnu::always_inline]] inline uint32_t LdW(uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline uint32_t LdH(uint8_t* base, uint32_t a) {
  uint16_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 2);
  return __builtin_bswap16(v);
}
[[gnu::always_inline]] inline uint32_t LdB(uint8_t* base, uint32_t a) { return *::banjo::hot::Raw(base, a); }
[[gnu::always_inline]] inline uint64_t LdD(uint8_t* base, uint32_t a) {
  uint64_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 8);
  return __builtin_bswap64(v);
}
[[gnu::always_inline]] inline float Bits(uint32_t b) { return std::bit_cast<float>(b); }
[[gnu::always_inline]] inline uint32_t Word(float f) { return std::bit_cast<uint32_t>(f); }
[[gnu::always_inline]] inline double LdF(uint8_t* base, uint32_t a) { return double(Bits(LdW(base, a))); }  // lfs
[[gnu::always_inline]] inline double LdFD(uint8_t* base, uint32_t a) {                                       // lfd
  return std::bit_cast<double>(LdD(base, a));
}
[[gnu::always_inline]] inline void StW(uint8_t* base, uint32_t a, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 4);
  ::banjo::hot::Card(base, a, 4);
}
[[gnu::always_inline]] inline void StH(uint8_t* base, uint32_t a, uint32_t v) {
  const uint16_t h = __builtin_bswap16(uint16_t(v));
  std::memcpy(::banjo::hot::Raw(base, a), &h, 2);
  ::banjo::hot::Card(base, a, 2);
}
[[gnu::always_inline]] inline void StB(uint8_t* base, uint32_t a, uint32_t v) {
  *::banjo::hot::Raw(base, a) = uint8_t(v);
  ::banjo::hot::Card(base, a, 1);
}
[[gnu::always_inline]] inline void StD(uint8_t* base, uint32_t a, uint64_t v) {
  v = __builtin_bswap64(v);
  std::memcpy(::banjo::hot::Raw(base, a), &v, 8);
  ::banjo::hot::Card(base, a, 8);
}
[[gnu::always_inline]] inline void StF(uint8_t* base, uint32_t a, double v) {  // stfs
  StW(base, a, Word(float(v)));
}
[[gnu::always_inline]] inline void Prefetch(uint8_t* base, uint32_t a) { __builtin_prefetch(::banjo::hot::Raw(base, a)); }

// The running form only, outside the guard: an inexact native's first test (see the top of this file).
template <class S>
[[gnu::always_inline]] inline bool Runs() {
  return std::is_same_v<S, ::banjo::hot::Fast> && !::banjo::hot::GuardBusy();
}

// Four big-endian floats at a guest address (any alignment) as a host vector, and back (each lane byte-reversed once).
#if defined(__aarch64__)
[[gnu::always_inline]] inline float32x4_t Ld4(const uint8_t* p) { return vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(p))); }
[[gnu::always_inline]] inline void St4(uint8_t* p, float32x4_t v) { vst1q_u8(p, vrev32q_u8(vreinterpretq_u8_f32(v))); }
#endif

}  // namespace pgr3
