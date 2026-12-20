// From blacklight_reswitch's app/src/cpu/hot/prototype_constlist.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). From blacklight_reswitch by lemasterxar5 (GPL-3.0). Reference code, not built: see
// natives/README.md.
// prototype-nx (2026-12-08, the goal of 30 fps at 50 % crowd): a hand-written native of sub_82A21230 / sub_82A21438,
// a draw's vertex / pixel shader constant list (called twice each by sub_82A229D0, the hottest game function of "main":
// 7.1 % of its samples in run209 with these two inlined). The copy runs the guest's VMX128 schedule: lvlx / lvrx
// table shuffles, a byte reversal on every load and store, a 3-row case that shuffles its rows through a dozen
// permutes and blends and puts them back where they were.
//
// The list: words at the cursor *cursor_at; each word w:
//   low nibble not 5, 6 or 7 ((w << 28) as signed < 0x50000000): one float4, the 16 bytes at
//     src + ((w >> 15) & 0x1FFFC) (unaligned: lvlx | lvrx) to (dst + ((w >> 3) & 0x3FF0)) & ~15;
//   then low nibble 5: (w & 0x70) == 64: four rows, == 48: three rows (the guest's shuffles give each row back as
//     loaded), each 16 bytes from (src + ((w >> 15) & 0x1FFFC) + 16 k) & ~15 to (dst + ((w >> 3) & 0x3FF0) + 16 k) & ~15;
//     other sizes: nothing;
//   then low nibble 6: a boolean, bit (w >> 17) & 63 of the word at src (0 for a shift of 32 or more): with w & 0x8000
//     the float4 0x820E63F0 + 16 b to (dst + ((w >> 3) & 0xFF0)) & ~15, else sub_82A733E0 / sub_82A73440
//     (device, (w >> 7) & 0x3FF, &b, 1): bit i & 31 of the device word (i >> 5) + 2528 / 2532 takes b and the
//     64-bit word at device + 32 takes bit 56;
// and the cursor ends one word past the list's end word. Byte for byte the original's stores (a float4 load and store
// both reversed is a plain copy) with the same store cards; the registers the callers read after the call (none of
// the volatile ones; r27-r31 and r1 restored) are untouched.
#pragma once
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace prototype::constlist {
bool NativeOn();   // prototype_native_constlist (app/src/cpu/prototype_natives.cpp), latched at the first call
bool PreciseOn();  // prototype_constlist_precise (same file)

// prototype-nx (2026-12-08, r95): the precise pending marks. Before each list sub_82A229D0 ORs a fixed range into the
// device's pending groups (m_Pending word 0 |= 0xFFFF << 48: vertex shader groups 0-15; word 1 |= 0xFFFFFF << 40:
// pixel shader groups 0-23), whether or not the list changes them; Renut copies every pending group at the draw's
// capture (CaptureDelta) and its layout guard counted 131072 marked groups over its looks with 2729 changed (run214).
// With the precise marks the copy leaves that range out (Broad<S>() is 0) and the native marks the groups whose
// bytes its stores change. Exact under the invariant the layout guard checks (every changed group is marked: the 360's
// own D3D uploads only marked groups); a group changed with no mark trips the guard, which turns the marked deltas and
// group copies off for the run (the whole constants copied again).
template <class S>
[[gnu::always_inline]] inline uint64_t Broad() {
  if constexpr (std::is_same_v<S, ::banjo::hot::Fast>) {
    static const bool precise = NativeOn() && PreciseOn();
    return precise ? 0ull : ~0ull;
  } else {
    return ~0ull;
  }
}

// kBoolWord: 2528 (vertex shader, sub_82A733E0) or 2532 (pixel shader, sub_82A73440). Raw(a): the host address of
// guest address a; card(a): the store card of a store at a. precise: mark the groups the stores change (see Broad).
template <uint32_t kBoolWord, class Raw, class Card>
[[gnu::always_inline]] inline void Run(uint32_t dev, uint32_t cursor_at, uint32_t src, uint32_t dst, bool precise,
                                       Raw&& raw, Card&& card) {
  const auto L32 = [&](uint32_t a) {
    uint32_t v;
    std::memcpy(&v, raw(a), 4);
    return __builtin_bswap32(v);
  };
  const auto S32 = [&](uint32_t a, uint32_t v) {
    v = __builtin_bswap32(v);
    std::memcpy(raw(a), &v, 4);
    card(a);
  };
  uint64_t marks = 0;
  bool wide = false;  // a store outside the stage's 4 KB: the fixed range as before
  // A float4 store into the stage's constants: the group's mark when its bytes change.
  const auto Put = [&](uint32_t d, const uint8_t* v) {
    void* const at = raw(d);
    if (precise) {
      const uint32_t off = d - dst;
      if (off >= 4096u)
        wide = true;
      else if (std::memcmp(at, v, 16) != 0)
        marks |= uint64_t(1) << (63 - (off >> 6));
    }
    std::memcpy(at, v, 16);
    card(d);
  };
  uint32_t cur = L32(cursor_at);
  const uint32_t bits = L32(src);
  uint32_t w = L32(cur);
  while (int32_t(w << 28) < 0x50000000) {
    const uint32_t s = src + ((w >> 15) & 0x1FFFCu);
    const uint32_t d = (dst + ((w >> 3) & 0x3FF0u)) & ~0xFu;
    uint8_t t[16];
    std::memcpy(t, raw(s), 16);
    cur += 4;
    w = L32(cur);  // the original reads the next word before its store
    Put(d, t);
  }
  while ((w & 0xFu) == 5) {
    const uint32_t s = src + ((w >> 15) & 0x1FFFCu);
    const uint32_t d = dst + ((w >> 3) & 0x3FF0u);
    const uint32_t k = w & 0x70u;
    if (k == 64 || k == 48) {
      const uint32_t rows = k == 64 ? 4 : 3;
      uint8_t t[64];
      for (uint32_t r = 0; r < rows; ++r)
        std::memcpy(t + 16 * r, raw((s + 16 * r) & ~0xFu), 16);
      for (uint32_t r = 0; r < rows; ++r)
        Put((d + 16 * r) & ~0xFu, t + 16 * r);
    }
    cur += 4;
    w = L32(cur);
  }
  while ((w & 0xFu) == 6) {
    const uint32_t sh = (w >> 17) & 0x3Fu;
    const uint32_t b = (sh & 0x20u) ? 0u : ((bits >> sh) & 1u);
    if (w & 0x8000u) {
      uint8_t t[16];
      std::memcpy(t, raw((0x820E63F0u + (b << 4)) & ~0xFu), 16);
      Put((dst + ((w >> 3) & 0xFF0u)) & ~0xFu, t);
    } else {
      const uint32_t i = (w >> 7) & 0x3FFu;
      const uint32_t a = dev + (((i >> 5) + kBoolWord) << 2);
      const uint32_t bit = i & 31u;
      S32(a, (L32(a) & ~(1u << bit)) | (b << bit));
      // The 64-bit word at device + 32 |= 1 << 56: its first (most significant) byte |= 1.
      uint8_t* const f = static_cast<uint8_t*>(raw(dev + 32));
      *f |= 1u;
      card(dev + 32);
    }
    cur += 4;
    w = L32(cur);
  }
  S32(cursor_at, cur + 4);
  if (precise) {
    if (wide)
      marks |= kBoolWord == 2528u ? 0xFFFF000000000000ull : 0xFFFFFF0000000000ull;
    if (marks) {
      const uint32_t pa = dev + (kBoolWord == 2528u ? 0u : 8u);  // m_Pending[0] / [1]
      uint64_t m;
      std::memcpy(&m, raw(pa), 8);
      m = __builtin_bswap64(__builtin_bswap64(m) | marks);
      std::memcpy(raw(pa), &m, 8);
      card(pa);
    }
  }
}
}  // namespace prototype::constlist
