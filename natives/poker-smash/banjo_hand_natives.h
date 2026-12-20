// From pokersmash-nx's app/src/cpu/hot/banjo_hand_natives.h: what it holds beyond the base's app/src/cpu/hot/banjo_hand_natives.h
// and the folders read before it (tools of the natives library). Reference code, not built: see
// natives/README.md.
namespace banjo::hand {

// The natives' own keys (banjo_hot_guest.cpp), each read once: 0 not read yet, 1 off, 2 on.
// pokersmash-nx: the base's common natives only (Beautiful Katamari's were taken out with its addresses); kMemset
// serves a game's C runtime memset. N&B's other natives stay for reference: hand.txt does not list them, so they
// never compile.
enum : uint32_t {
  kMemcpy = 0,
  kMemset = 1,
  kConstants = 2,
  kFlush = 3,
  kAudioFilter = 4,
  kXAudioMix = 5,
  // pokersmash-nx (2026-11-25): Poker Smash's natives (end of this file), each with its own key for a console A/B.
  kObjectUpdatePrefetch = 6,  // n_821E5F50
  kSortCompare = 7,           // n_821AA1B8
  kAssignPrefetch = 8,        // n_820E25C0
  kOwnerPrefetch = 9,         // n_821AA498
  kSweepPrefetch = 10,        // n_821AB518
  kReleasePrefetch = 11,      // n_820E1188
  kStepPrefetch = 12,         // n_821A1450
  kStateApplyPrefetch = 13,   // n_82239A28
  kStateCapturePrefetch = 14, // n_82239650
  kDrawWalkPrefetch = 15,     // n_821AEA68
  kDrawSetupPrefetch = 16,    // n_822D9E48
  kDrawObjectPrefetch = 17,   // n_821AAA08
  kMatrixPrefetch = 18,       // n_821E4C60
  kResourcePrefetch = 19,     // n_822D94A8
  kLookupPrefetch = 20,       // n_821B2D10
  kNatives = 21
};
extern uint8_t g_state[kNatives];
uint8_t Init(uint32_t which);
[[gnu::always_inline]] inline bool On(uint32_t which) {
  const uint8_t state = g_state[which];
  if (state == 2) [[likely]] return true;
  return state == 0 && Init(which) == 2;
}

// ---------------------------------------------------------------------------------------------------------------------
// pokersmash-nx (2026-11-25, the user: "hand write the top 15 non-host functions", then "still try and do the 15 hand
// natives"): Poker Smash's natives, from the console rc4 profile (docs/pokersmash-notes.md, "The hand track").
//
// PREFETCH NATIVES. Most of the 15 wait on loads of object fields (tools/hot_pc_classes.py: 65-85 % of their samples
// on loads, one or two fields carrying them). A rewrite of their statements would make the same loads and the same
// stores (the guard compares every byte written, the guest stack too), so it removes nothing. What hand code can remove
// is the WAIT: when the fields' addresses are known at the function's entry (elements of the object's std::vectors),
// a native can ask for all of them at once before the copy walks them one element at a time with long calls between.
// Such a native PREFETCHES AND DECLINES: it writes nothing (no guest byte, no register), returns false, and the copy
// runs as before, so it is exact by construction and the guard has nothing new to compare. It loads only fields of the
// object the function is given (its vectors' begin and end, which the copy reads too); every address derived from
// them is only a prefetch (prfm: never faults, so no guest page is committed by it, even on a torn read of a vector
// another thread is resizing).
namespace detail {

[[gnu::always_inline]] inline uint32_t Ld32(uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, ::banjo::hot::Raw(base, a), 4);
  return __builtin_bswap32(v);
}
[[gnu::always_inline]] inline void Pf(uint8_t* base, uint32_t a) { __builtin_prefetch(::banjo::hot::Raw(base, a), 0, 3); }

// The guest std::vector whose begin and end words are at obj + at and obj + at + 4: for its first `cap` elements of
// `size` bytes, the line of each of the fields in `fields`. Nothing when begin is 0 or end is below begin.
template <uint32_t N>
[[gnu::always_inline]] inline void PrefetchVectorFields(uint8_t* base, uint32_t obj, uint32_t at, uint32_t size,
                                                        const uint32_t (&fields)[N], uint32_t cap) {
  const uint32_t begin = Ld32(base, obj + at), end = Ld32(base, obj + at + 4u);
  if (!begin || end <= begin) return;
  uint32_t n = (end - begin) / size;
  if (n > cap) n = cap;
  for (uint32_t i = 0, e = begin; i < n; ++i, e += size) {
    for (uint32_t f = 0; f < N; ++f) Pf(base, e + fields[f]);
  }
}

}  // namespace detail

// sub_821E5F50 - thread 705's object update (39.5 % of that thread in the rc4 console profile, 1,168 instructions,
// 38 calls). The object (r3) holds three std::vectors it walks with a bounds check (twi) and a divide at every access:
//   at +716 / +720, 608-byte elements: fields 600 and 604 (a pointer, then its double at +80);
//   at +684 / +688, 840-byte elements: fields 552 (a pointer, then its double at +80) and 820 (a pointer, then +224);
//   at +700 / +704, 872-byte elements: field 824 (a pointer: +48, +96, +176 passed on).
// 85 % of its samples are on loads: `ldr w1,[x7,#824]` 14.1 %, `ldr w2,[x24,#552]` 7.1 %, `ldr w10,[x2,#820]` 4.8 %
// (the element fields, each a miss: the elements are 608-872 bytes apart), the pointed-to doubles after them. Before
// its loops the function takes a lock (+728) and makes three calls, time for these lines to arrive. Prefetches the
// element fields of all three (at most 64 elements each) and declines.
namespace n_821E5F50 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kObjectUpdatePrefetch)) [[unlikely]] return false;
  const uint32_t self = ctx.r3.u32;
  static constexpr uint32_t kC[] = {600u, 604u};
  static constexpr uint32_t kA[] = {552u, 820u};
  static constexpr uint32_t kB[] = {824u};
  detail::PrefetchVectorFields(base, self, 716u, 608u, kC, 64u);
  detail::PrefetchVectorFields(base, self, 684u, 840u, kA, 64u);
  detail::PrefetchVectorFields(base, self, 700u, 872u, kB, 64u);
  return false;
}

}  // namespace n_821E5F50

// sub_821AA1B8 - a qsort comparator (r3, r4 = pointers to two object pointers; returns -1, 0 or 1), main thread
// 5.0 % with what it inlines. It answers by calling the strict less-than sub_821AA0B0 twice, less(a, b) and then
// less(b, a), and that walks seven keys each time, the second one through a pointer and a call (sub_821AE4E0: the
// byte at +272 of the object at +20) that it makes twice for each side: up to two passes over the keys and eight
// calls for one answer. For integer keys exactly one of less(a, b) and less(b, a) holds at the first key that
// differs, so ONE pass gives the answer; only the last key (a float compare, where a NaN makes both false) needs
// both compares. Samples: the keys' loads (`ldr w6,[x11,#96]` 10.9 %, +224 4.5 %, +272 3.8 %) twice over.
//
// The original, as this reproduces it (every byte and register it leaves):
//   * its frame: the link-register word at -8 and the zero saves of r30 / r31 at -24 / -16 (the pch's
//     REX_DEAD_LR_SAVE / REX_DEAD_SAVE: stored or not as the generated code is built), its back chain at -112, and
//     sub_821AA0B0's back chain at -224 (each call of it stores the same word there); the link register written back
//     as the generated code does (REX_LR_WRITE);
//   * r3 = -1 when less(a, b), else 1 when less(b, a), else 0; r4 / r5 = a / b after the first call, b / a after the
//     second; r10 = the second argument's last integer key the last call loaded (+96, or the first of +20, +16, +28,
//     +24, +224 that differs; +96 too when the bytes at +272 differ, a path that leaves r10 alone); f13 = the second
//     argument's float at +228 when the last call reached the float compare, else untouched.
// Keys, in sub_821AA0B0's order: +96 (signed), the byte at +272 of the object at +20 (unsigned), +20, +16, +28, +24
// (unsigned), +224 (signed), the single at +228 (the generated compare, REX_COMPARE_SINGLES). Loads only what the
// original loads: up to the first key that differs, on both sides.
namespace n_821AA1B8 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kSortCompare)) [[unlikely]] return false;
  const uint32_t r1 = ctx.r1.u32;
  PPCRegister r12{};
  REX_LR_READ(r12);
  REX_DEAD_LR_SAVE(BANJO_HOT_STORE_D_U32(r1, -8, r12.u32));
  REX_DEAD_SAVE(BANJO_HOT_STORE_D_U64(r1, -24, uint64_t(0)));
  REX_DEAD_SAVE(BANJO_HOT_STORE_D_U64(r1, -16, uint64_t(0)));
  REX_CHAIN_STORE(BANJO_HOT_STORE_U32(r1 - 112u, r1));
  REX_CHAIN_STORE(BANJO_HOT_STORE_U32(r1 - 224u, r1 - 112u));
  const uint32_t a = REX_LOAD_D_U32(ctx.r3.u32, 0), b = REX_LOAD_D_U32(ctx.r4.u32, 0);
  // order: -1 less(a, b); 1 less(b, a) only; 0 neither. key: the offset of the last integer key loaded.
  int order = 0;
  uint32_t key = 96;
  bool floats = false;
  const int32_t a96 = int32_t(REX_LOAD_D_U32(a, 96)), b96 = int32_t(REX_LOAD_D_U32(b, 96));
  if (a96 != b96) {
    order = a96 < b96 ? -1 : 1;
  } else {
    const uint32_t ka = uint32_t(REX_LOAD_D_U8(REX_LOAD_D_U32(a, 20), 272));
    const uint32_t kb = uint32_t(REX_LOAD_D_U8(REX_LOAD_D_U32(b, 20), 272));
    if (ka != kb) {
      order = ka < kb ? -1 : 1;
    } else {
      static constexpr uint32_t kUnsigned[] = {20u, 16u, 28u, 24u};
      for (const uint32_t k : kUnsigned) {
        key = k;
        const uint32_t x = REX_LOAD_D_U32(a, k), y = REX_LOAD_D_U32(b, k);
        if (x != y) {
          order = x < y ? -1 : 1;
          break;
        }
      }
      if (!order) {
        key = 224;
        const int32_t x = int32_t(REX_LOAD_D_U32(a, 224)), y = int32_t(REX_LOAD_D_U32(b, 224));
        if (x != y) {
          order = x < y ? -1 : 1;
        } else {
          floats = true;
          const double fa = REX_LOAD_D_F64ANY(a, 228), fb = REX_LOAD_D_F64ANY(b, 228);
          PPCCRRegister ab{}, ba{};
          REX_COMPARE_SINGLES(ab, fa, fb);
          if (ab.lt) {
            order = -1;
          } else {
            REX_COMPARE_SINGLES(ba, fb, fa);
            if (ba.lt) order = 1;
          }
        }
      }
    }
  }
  // The last call's second argument: b after less(a, b) alone, a after less(b, a).
  const uint32_t y = order < 0 ? b : a;
  ctx.r10.u64 = REX_LOAD_D_U32(y, key);
  if (floats) ctx.f13.f64 = REX_LOAD_D_F64ANY(y, 228);
  if (order < 0) {
    ctx.r3.s64 = -1;
    ctx.r4.u64 = a;
    ctx.r5.u64 = b;
  } else {
    ctx.r3.u64 = order > 0 ? 1u : 0u;
    ctx.r4.u64 = b;
    ctx.r5.u64 = a;
  }
  r12.u64 = r12.u32;
  REX_LR_WRITE(r12);
  return true;
}

}  // namespace n_821AA1B8

// sub_820E25C0 - assignment of a counted reference (r3 = the holder, r4 = the new object): the old one's release
// (sub_820E1188, an interlocked decrement at +4), the holder cleared, then the new one's interlocked try-increment at
// +4 (sub_820E01F0) and the holder set. 30 % of its samples on the `cset` after a store-exclusive: the reference
// counts' lines. The new object's count is not touched until the old one's release is done (its barrier included):
// prefetched for writing at once, it is on its way while that runs. Loads nothing; declines.
namespace n_820E25C0 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kAssignPrefetch)) [[unlikely]] return false;
  const uint32_t fresh = ctx.r4.u32;
  if (fresh) __builtin_prefetch(::banjo::hot::Raw(base, fresh + 4u), 1, 3);
  return false;
}

}  // namespace n_820E25C0

// sub_821AA498 - an object's owner changed (r3 = the object, r4 = the new owner): a counted reference to the new owner
// taken (sub_82150FB8: an interlocked try-increment), then the object's owner word at +8 read; when it differs, a
// reference to the old owner taken the same way, the object removed from the old owner and added to the new, the
// word written and both references released. 28.9 % of its samples on the load of +8 (`ldr w0,[x19,x3]`), which waits
// behind the first increment's barrier; then the old owner's count. Reads the word at +8 (a field of the object it is
// given, read by the original right after its first call), prefetches the old owner's count for writing, declines.
namespace n_821AA498 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kOwnerPrefetch)) [[unlikely]] return false;
  const uint32_t old = detail::Ld32(base, ctx.r3.u32 + 8u);
  if (old && old != ctx.r4.u32) __builtin_prefetch(::banjo::hot::Raw(base, old + 4u), 1, 3);
  return false;
}

}  // namespace n_821AA498

// sub_821AB518 - a sweep of an object's list of weak references (a std::vector of 16-byte entries at +2052 / +2056,
// under the lock at +2020): each entry's reference taken (+4), a virtual "still alive?" call, a dead one erased.
// 74.6 % of its samples on loads, the entries among them, one at a time between atomics and calls. Prefetches the
// entries' lines (at most 64; only the vector's own words are loaded: what the entries point to would need loads
// outside the object before the lock is held) and declines.
namespace n_821AB518 {

template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kSweepPrefetch)) [[unlikely]] return false;
  static constexpr uint32_t kEntry[] = {4u};
  detail::PrefetchVectorFields(base, ctx.r3.u32, 2052u, 16u, kEntry, 64u);
  return false;
}

}  // namespace n_821AB518

// ---------------------------------------------------------------------------------------------------------------------
// pokersmash-nx (2026-11-25, the user: "10 more total since you only did 5"): one native for each of the other ten of
// the console's top 15. All ten are PREFETCH natives (write nothing, decline: see "PREFETCH NATIVES" above): for these
// a rewrite would make the same loads and stores. What each asks for at entry is what tools/entry_fields.py shows it
// reads only AFTER calls: lines of the objects it is given (and of objects whose pointer is a word of its own object
// that it reads at once), which can arrive while those calls run. The line a function reads first gains nothing and is
// left out. Loads: only words of the function's own object that the original reads too; the rest is prefetch.
namespace detail {
[[gnu::always_inline]] inline void PfW(uint8_t* base, uint32_t a) {
  __builtin_prefetch(::banjo::hot::Raw(base, a), 1, 3);
}
}  // namespace detail

// sub_820E1188 - a counted reference's release: an interlocked decrement of the count at +4 (a plain load of it, then
// lwarx / stwcx.), the destructor's calls when it reaches zero. 32 % of its samples on the `cset` after the
// store-exclusive. The plain load brings the count's line in shared, and the store-exclusive then has to upgrade it;
// asked for with intent to write, the line comes in exclusive at once. Main thread and draw submission.
namespace n_820E1188 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kReleasePrefetch)) [[unlikely]] return false;
  detail::PfW(base, ctx.r3.u32 + 4u);
  return false;
}
}  // namespace n_820E1188

// sub_821A1450 - the main thread's object step (6.4 % of main): its object's line at +256 first (+264, the first load:
// 16.5 % of its samples), then after 3 calls the line at +192 (+240 / +242 / +243), and after 19 calls the line at +0
// (+0, +48: the 64-byte copy's source). Prefetches those two lines.
namespace n_821A1450 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kStepPrefetch)) [[unlikely]] return false;
  const uint32_t self = ctx.r3.u32;
  detail::Pf(base, self + 192u);
  detail::Pf(base, self);
  detail::Pf(base, self + 48u);
  return false;
}
}  // namespace n_821A1450

// sub_82239A28 - a Direct3D state block's apply (draw submission, 7.5 %; r3 = the block, its word at +8 the device):
// the block's line at +0 first, its words at +312 / +316 after 2 calls and +320 ... +332 after 11. Prefetches those
// two lines.
namespace n_82239A28 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kStateApplyPrefetch)) [[unlikely]] return false;
  const uint32_t block = ctx.r3.u32;
  detail::Pf(base, block + 256u);
  detail::Pf(base, block + 320u);
  return false;
}
}  // namespace n_82239A28

// sub_82239650 - the state block's capture (draw submission, 7.6 %; r3 = the device, r4 = the block): the device's
// words at +12432 / +12436 after 2 calls, +12648 ... +12696 after 9, +11820 after 10. Prefetches those lines.
namespace n_82239650 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kStateCapturePrefetch)) [[unlikely]] return false;
  const uint32_t device = ctx.r3.u32;
  detail::Pf(base, device + 12416u);
  detail::Pf(base, device + 12608u);
  detail::Pf(base, device + 12672u);
  detail::Pf(base, device + 11776u);
  return false;
}
}  // namespace n_82239650

// sub_821AEA68 - draw submission's largest (8.9 %; 696 instructions, 44 calls through pointers): its object's lines
// at +64 and +128 first, then +192 after 2 calls, +256 after 25, +320 after 27; the second argument's lines at +320 and
// +640 after 40 and 45 calls. Prefetches the five that wait.
namespace n_821AEA68 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kDrawWalkPrefetch)) [[unlikely]] return false;
  const uint32_t self = ctx.r3.u32, other = ctx.r4.u32;
  detail::Pf(base, self + 192u);
  detail::Pf(base, self + 256u);
  detail::Pf(base, self + 320u);
  if (other) {
    detail::Pf(base, other + 320u);
    detail::Pf(base, other + 640u);
  }
  return false;
}
}  // namespace n_821AEA68

// sub_822D9E48 - draw submission (4.0 %): its object's line at +192 (+208) after 11 calls, the second argument's line at
// +64 (+72 ... +104) after 4. Prefetches the two.
namespace n_822D9E48 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kDrawSetupPrefetch)) [[unlikely]] return false;
  detail::Pf(base, ctx.r3.u32 + 192u);
  if (ctx.r4.u32) detail::Pf(base, ctx.r4.u32 + 64u);
  return false;
}
}  // namespace n_822D9E48

// sub_821AAA08 - draw submission (3.7 %): its object's line at +2048 first (+2073 ... +2100), +2176 (+2204) after 2
// calls. Prefetches the second.
namespace n_821AAA08 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kDrawObjectPrefetch)) [[unlikely]] return false;
  detail::Pf(base, ctx.r3.u32 + 2176u);
  return false;
}
}  // namespace n_821AAA08

// sub_821E4C60 - thread 705's matrix update (31.9 % of that thread with its memcpy): its object's line at +64 first
// (+88 ... +112), +128 (+128 ... +140) after the first call (a 64-byte memcpy); then the matrix it writes, at +48 of the
// object at +88 (a 64-byte memcpy into it after 4 calls) and +176 there (read after 5). Reads the word at +88 (a field
// of its own object, the original's first load), prefetches +128 of the object, the matrix's lines for writing, and
// the line at +176.
namespace n_821E4C60 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kMatrixPrefetch)) [[unlikely]] return false;
  const uint32_t self = ctx.r3.u32;
  detail::Pf(base, self + 128u);
  const uint32_t target = detail::Ld32(base, self + 88u);
  if (target) {
    detail::PfW(base, target + 48u);
    detail::PfW(base, target + 111u);
    detail::Pf(base, target + 176u);
  }
  return false;
}
}  // namespace n_821E4C60

// sub_822D94A8 - a resource update on draw submission (4.4 %; r3 = its object, r4 = a handle whose complement is the
// resource, r5 = the source): the object's line at +64 first (+88), +0 (+40, +56) after 3 calls; the resource's words
// at +0 ... +21; when the resource is marked (+21), a memcpy of its size (+16) from r5 into its buffer (+0). Prefetches
// the object's line at +0, the resource's first line and the source's first two lines.
namespace n_822D94A8 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kResourcePrefetch)) [[unlikely]] return false;
  detail::Pf(base, ctx.r3.u32);
  detail::Pf(base, ~ctx.r4.u32);
  if (ctx.r5.u32) {
    detail::Pf(base, ctx.r5.u32);
    detail::Pf(base, ctx.r5.u32 + 64u);
  }
  return false;
}
}  // namespace n_822D94A8

// sub_821B2D10 - a main-thread table lookup (7.0 % of main): its object's words at +360 ... +392 (read at once), then
// through the word at +392 a 16-bit entry (+64 when the kind r4 is 9, else at 2 x r4), and through the word at +384 a
// table of 6-byte entries; calls between. Reads the two words (fields of its own object; the original reads +392 at
// once and +384 after the first test), prefetches the 16-bit entry's line and the table's first line.
namespace n_821B2D10 {
template <class S>
[[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, [[maybe_unused]] S& s) {
  if (!On(kLookupPrefetch)) [[unlikely]] return false;
  const uint32_t self = ctx.r3.u32, kind = ctx.r4.u32 & 0xFFFFu;
  const uint32_t entries = detail::Ld32(base, self + 392u);
  if (entries) detail::Pf(base, entries + (kind == 9u ? 64u : 2u * kind));
  const uint32_t table = detail::Ld32(base, self + 384u);
  if (table) detail::Pf(base, table);
  return false;
}
}  // namespace n_821B2D10

}  // namespace banjo::hand
