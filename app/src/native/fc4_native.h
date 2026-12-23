#pragma once
// fc4-nx (2026-12-22): the game's hot functions rewritten for the Switch. A rewrite does exactly what the recompiled
// function does: the same guest memory, the same results. Each can be switched off or compared on the console:
//   fc4_native_off = "83F5EEB8 8389A888"     these run the recompiled code ("all": every one)
//   fc4_native_verify = "83F5EEB8"           these run both on the same input, keep the recompiled one's result and log
//                                            every difference and a count ("all": every one)
#include <cstdint>
#include <initializer_list>

#include <rex/hook.h>
#include <rex/memory.h>
#include <rex/ppc/context.h>
#include <rex/ppc/function.h>
#include <rex/system/xmemory.h>

namespace fc4::native {

enum class Mode : uint8_t { kNative, kOriginal, kVerify };
Mode ModeOf(uint32_t address);  // keep it: static const Mode mode = ModeOf(0x...);

struct Range {
  uint32_t at, bytes;  // guest memory
};
enum Results : uint32_t { kNone = 0, kR3 = 1, kF1 = 2, kV1 = 4, kR4 = 8, kCr6 = 16 };

using Function = void(PPCContext& ctx, uint8_t* base);

// 'writes': every guest range either of them may write (the ranges as they are before the call). Only for functions
// without other effects: no locks, allocations, handles or waits inside.
void Compare(uint32_t address, PPCContext& ctx, uint8_t* base, std::initializer_list<Range> writes, uint32_t results,
             Function* native, Function* original);

// For a rewrite with a check of its own: counts one comparison, logs the first differences.
void Checked(uint32_t address, bool same, const char* what = "");

template <typename T>
[[gnu::always_inline]] inline T* At(uint8_t* base, uint32_t guest) {
  return rex::memory::GuestPtr<T*>(base, guest);
}
[[gnu::always_inline]] inline uint32_t Load32(uint8_t* base, uint32_t at) {
  return __builtin_bswap32(*At<const uint32_t>(base, at));
}
[[gnu::always_inline]] inline uint16_t Load16(uint8_t* base, uint32_t at) {
  return __builtin_bswap16(*At<const uint16_t>(base, at));
}
[[gnu::always_inline]] inline uint8_t Load8(uint8_t* base, uint32_t at) { return *At<const uint8_t>(base, at); }
[[gnu::always_inline]] inline float LoadFloat(uint8_t* base, uint32_t at) {
  return __builtin_bit_cast(float, Load32(base, at));
}
// The stores mark the page's store card (the renderer keeps copies of vertices, indices and textures by them). A loop
// over a block: plain stores, then one rex::memory::MarkStoreCards(at, bytes).
[[gnu::always_inline]] inline void Store32(uint8_t* base, uint32_t at, uint32_t value) {
  *At<uint32_t>(base, at) = __builtin_bswap32(value);
  rex::memory::MarkStoreCards(at, 4);
}
[[gnu::always_inline]] inline void Store16(uint8_t* base, uint32_t at, uint16_t value) {
  *At<uint16_t>(base, at) = __builtin_bswap16(value);
  rex::memory::MarkStoreCards(at, 2);
}
[[gnu::always_inline]] inline void Store8(uint8_t* base, uint32_t at, uint8_t value) {
  *At<uint8_t>(base, at) = value;
  rex::memory::MarkStoreCards(at, 1);
}
[[gnu::always_inline]] inline void StoreFloat(uint8_t* base, uint32_t at, float value) {
  Store32(base, at, __builtin_bit_cast(uint32_t, value));
}

}  // namespace fc4::native
