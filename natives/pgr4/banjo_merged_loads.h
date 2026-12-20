// From pgr4-nx-natives's app/src/cpu/hot/banjo_merged_loads.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
#include <cstdint>

namespace banjo::hot::merged_loads {

// In a vector register's host byte order (host byte i is guest byte 15 - i), the bytes an lvrx at a brings: host bytes
// 0 .. (a & 15) - 1 set, the rest clear (none when a is 16-aligned). The lvlx at a - 16 brings the complement. So with
// w the 16 bytes at e1 in register order, the lvlx at e1 is w without these bytes and the lvrx at e1 + 16 is w with
// only these (tools/tests/merge_loads_test.py checks both against the generated statements' tables, byte for byte,
// for every misalignment).
[[gnu::always_inline]] inline simde__m128i RightBytesMask(uint32_t a) {
  return simde_mm_cmpgt_epi8(simde_mm_set1_epi8(int8_t(a & 0xFu)),
                             simde_mm_setr_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15));
}

#if defined(RENUT_HOT_MERGED_LOADS_VERIFY)
bool VerifyKey();                     // cpu/banjo_hot_guest.cpp: banjo_hot_merged_loads_verify, read once
void Checked(bool same, uint32_t e1);  // counted; the first differences logged
#endif

// The PC test of a merged load (Theft4-NX's MergedLoadCheck): w, the 16 bytes at e1 in register order, against the
// original statements' lvlx at e1 and lvrx at e1 + 16 (the same tables, the same addresses): their OR, and each half
// from w's masks. Compiled in only with RENUT_HOT_MERGED_LOADS_VERIFY (CMake, on the files that compile copies) and
// then run only with the key; without the define this is nothing, not even a call (Theft4 called an out-of-line key
// function from every merged load).
[[gnu::always_inline]] inline void Check([[maybe_unused]] uint8_t* base, [[maybe_unused]] uint32_t e1,
                                         [[maybe_unused]] simde__m128i w) {
#if defined(RENUT_HOT_MERGED_LOADS_VERIFY)
  if (!VerifyKey()) [[likely]]
    return;
  const uint32_t e2 = e1 + 16u;
  const simde__m128i l = REX_SHUFFLE_TABLE(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(e1 & ~0xFu)),
                                           &VectorMaskL[(e1 & 0xFu) * 16]);
  const simde__m128i r = (e2 & 0xFu) ? REX_SHUFFLE_TABLE(simde_mm_load_si128((simde__m128i*)REX_RAW_ADDR(e2 & ~0xFu)),
                                                         &VectorMaskR[(e2 & 0xFu) * 16])
                                     : simde_mm_setzero_si128();
  const simde__m128i m = RightBytesMask(e1);
  auto same = [](simde__m128i a, simde__m128i b) {
    return simde_mm_movemask_epi8(simde_mm_cmpeq_epi8(a, b)) == 0xFFFF;
  };
  Checked(same(simde_mm_or_si128(l, r), w) && same(l, simde_mm_andnot_si128(m, w)) &&
              same(r, simde_mm_and_si128(m, w)),
          e1);
#endif
}

}  // namespace banjo::hot::merged_loads
