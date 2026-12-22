// fc4-nx (2026-12-22): the logo videos at the start, a stable 30 fps at the stock 1020 MHz.
//
// They ran at 20 to 25 fps. The renderer's job (one thread) decodes the Bink 2 picture, up to 27 ms a frame, and in the
// same seconds finds the textures of every material that loads (sub_827BD528, a quarter of that thread), while two cores
// are nearly idle.
//
// 1. Bink. sub_840BF350(bink, flags) decodes a range of the frame's slices: flags bits 0-3 the first, 4-7 how many, 0x100
//    begin the frame, 0x200 end it. A slice is a set of picture rows with its own part of the bitstream; the decoder's
//    work memory is its own stack, and a range that ends inside the picture gets a pass of its own for the border row
//    (840D9A84), so ranges may run at the same time, as RAD's BinkDoFrameAsync does. FC4 links only BinkDoFrame
//    (sub_840BF8C0): all slices, one thread. Here that call shares them with two helper threads. Same picture.
// 2. Material loads. Each parameter of a material is looked for in every shader parameter layout (177 hash tables, filled
//    by static constructors): 168,000 searches in the first logo's eight seconds, 18 us each, 3.0 s of that thread, and
//    1.5 % of the tables have the parameter. Here one index over all of them answers with the tables that have it.
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <iterator>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ppc/function.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>
#include <rex/system/xthread.h>

REXCVAR_DEFINE_INT32(fc4_bink_helpers, 2, "FC4/Switch",
                     "Threads that help the renderer's to decode a video's slices (0: it decodes them all, as the game does)")
    .range(0, 3)
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(fc4_parameter_index, true, "FC4/Switch",
                    "A material's parameters are found through one index over all shader parameter layouts (false: each "
                    "layout is searched, as the game does)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REX_EXTERN(__imp__sub_840BF8C0);  // BinkDoFrame(bink)
REX_EXTERN(__imp__sub_840BF350);  // (bink, flags): a range of slices
REX_EXTERN(__imp__sub_840BF1D0);  // (bink, time): begins the frame; 0 when there is nothing to decode
REX_EXTERN(__imp__sub_838B94E8);  // (slices, part, parts): claims slices, as flags bits 0-7; 0 when none is left
REX_EXTERN(__imp__sub_827BDA10);  // a material's two lists made (calls sub_827BD528 for each parameter)
REX_EXTERN(__imp__sub_827BD528);
REX_EXTERN(__imp__sub_827B3080);  // (list, size, capacity): room for more
REX_EXTERN(__imp__sub_827BD3F8);  // (list, size)
REX_EXTERN(__imp__sub_8268C2E0);  // (list, value): appends a value (two halfwords)

namespace {

uint32_t Word(uint8_t* base, uint32_t at) { return __builtin_bswap32(*rex::memory::GuestPtr<const uint32_t*>(base, at)); }

// ---- Bink ----

constexpr uint32_t kBegin = 0x100, kEnd = 0x200, kOne = 0x10;

struct Frame {
  std::mutex mutex;
  std::condition_variable work, done;
  uint32_t bink = 0;
  uint32_t open_seq = 0;       // counts the frames given to the helpers
  int helpers = 0;             // inside the current frame
  std::atomic<uint32_t> next{0}, count{0};
  bool begun = false;          // sub_840BF1D0 found a frame to decode
};
Frame g_frame;
std::atomic<bool> g_decoding{false};
std::atomic<uint32_t> g_beginning{0};  // the video whose frame the renderer's thread is about to begin
rex::system::object_ref<rex::system::XHostThread> g_helpers[3];

template <typename Decode>
void DecodeSlices(Frame& f, Decode&& decode) {
  for (uint32_t i; (i = f.next.fetch_add(1, std::memory_order_acq_rel)) < f.count.load(std::memory_order_acquire);)
    decode(i | kOne);
}

int Helper() {
  Frame& f = g_frame;
  uint32_t seen = 0;
  for (;;) {
    uint32_t bink;
    {
      std::unique_lock lock(f.mutex);
      f.work.wait(lock, [&] { return f.open_seq != seen; });
      seen = f.open_seq;
      if (!f.bink)
        continue;  // that frame is over already
      bink = f.bink;
      ++f.helpers;
    }
    DecodeSlices(f, [bink](uint32_t flags) { rex::ppc::GuestToHostFunction<void>(__imp__sub_840BF350, bink, flags); });
    {
      std::lock_guard lock(f.mutex);
      --f.helpers;
    }
    f.done.notify_one();
  }
  return 0;
}

int StartHelpers() {
  static const int started = [] {
    auto* kernel = rex::system::kernel_state();
    const int wanted = kernel ? REXCVAR_GET(fc4_bink_helpers) : 0;
    for (int i = 0; i < wanted; ++i) {
      g_helpers[i] = rex::system::object_ref<rex::system::XHostThread>(
          new rex::system::XHostThread(kernel, 256 * 1024, 0, Helper));
      g_helpers[i]->set_name("Bink slices");
      g_helpers[i]->Create();
    }
    return wanted;
  }();
  return started;
}

}  // namespace

REX_HOOK_RAW(sub_840BF1D0) {
  const uint32_t bink = ctx.r3.u32;
  __imp__sub_840BF1D0(ctx, base);
  if (bink && ctx.r3.u32 && g_beginning.load(std::memory_order_acquire) == bink) {
    g_beginning.store(0, std::memory_order_relaxed);
    Frame& f = g_frame;
    {
      std::lock_guard lock(f.mutex);
      f.bink = bink;
      f.begun = true;
      ++f.open_seq;
    }
    f.work.notify_all();
  }
}

REX_HOOK_RAW(sub_840BF8C0) {
  const uint32_t bink = ctx.r3.u32;
  const uint32_t slices = Word(base, bink + 324);
  if (slices < 2 || slices > 15 || StartHelpers() == 0 || g_decoding.exchange(true, std::memory_order_acquire)) {
    __imp__sub_840BF8C0(ctx, base);
    return;
  }
  static bool logged = false;
  if (!logged) {
    logged = true;
    REXLOG_INFO("[fc4] video of {} slices: decoded by {} threads", slices, StartHelpers() + 1);
  }
  ctx.r3.u64 = bink + 320;
  ctx.r4.u64 = 1;
  ctx.r5.u64 = 1;
  __imp__sub_838B94E8(ctx, base);
  const uint32_t claimed = ctx.r3.u32;
  if (claimed == slices * kOne) {
    Frame& f = g_frame;
    f.next.store(0, std::memory_order_relaxed);
    f.count.store(slices - 1, std::memory_order_relaxed);
    f.begun = false;
    g_beginning.store(bink, std::memory_order_release);
    // The last slice (the sound goes with it) on this thread; the helpers start as soon as the frame is begun.
    ctx.r3.u64 = bink;
    ctx.r4.u64 = kBegin | kOne | (slices - 1);
    __imp__sub_840BF350(ctx, base);
    g_beginning.store(0, std::memory_order_relaxed);
    if (f.begun) {
      DecodeSlices(f, [&](uint32_t flags) {
        ctx.r3.u64 = bink;
        ctx.r4.u64 = flags;
        __imp__sub_840BF350(ctx, base);
      });
      {
        std::unique_lock lock(f.mutex);
        f.bink = 0;
        f.done.wait(lock, [&] { return f.helpers == 0; });
      }
      ctx.r3.u64 = bink;
      ctx.r4.u64 = kEnd;
      __imp__sub_840BF350(ctx, base);
    }
  } else if (claimed) {
    ctx.r3.u64 = bink;
    ctx.r4.u64 = claimed | kBegin | kEnd;
    __imp__sub_840BF350(ctx, base);
  }
  g_decoding.store(false, std::memory_order_release);
}

// ---- the parameter index ----

namespace {

constexpr uint32_t kLayouts = 0x8423AFD8u;  // the list: tables at 4, their number << 14 at 8

// Parameter id -> the layouts that have it, in the list's order, each with its hash table's node (next, id, register,
// rows, columns, type).
class ParameterIndex {
 public:
  struct Found {
    uint32_t layout, node;
  };

  ParameterIndex(uint8_t* base, uint32_t tables, uint32_t count) : signature_(Signature(base, tables, count)) {
    struct Entry {
      uint32_t id, layout, node;
    };
    std::vector<Entry> all;
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t buckets = signature_[kWords * i + 3];
      for (uint32_t b = 0; buckets && b < signature_[kWords * i + 2]; ++b)
        for (uint32_t node = Word(base, buckets + 4 * b); node; node = Word(base, node))
          all.push_back({Word(base, node + 4), i, node});
    }
    // Stable: of two nodes with one id in a chain, the first is the one a search finds.
    std::stable_sort(all.begin(), all.end(),
                     [](const Entry& a, const Entry& b) { return a.id != b.id ? a.id < b.id : a.layout < b.layout; });
    uint32_t bits = 6;
    while ((1u << bits) < 4 * all.size())
      ++bits;
    shift_ = 32 - bits;
    slots_.resize(size_t(1) << bits);
    for (size_t k = 0; k < all.size(); ++k) {
      const Entry& e = all[k];
      if (k && all[k - 1].id == e.id && all[k - 1].layout == e.layout)
        continue;
      if (!k || all[k - 1].id != e.id) {
        last_ = Free(e.id);
        slots_[last_] = {e.id, uint32_t(found_.size()), 0};
      }
      ++slots_[last_].count;
      found_.push_back({e.layout, e.node});
    }
  }

  bool Matches(uint8_t* base, uint32_t tables, uint32_t count) const {
    if (signature_.size() != size_t(kWords) * count)
      return false;
    for (uint32_t i = 0; i < count; ++i)
      __builtin_prefetch(rex::memory::GuestPtr<const uint32_t*>(base, signature_[kWords * i] + 4));
    return Signature(base, tables, count) == signature_;
  }

  std::pair<const Found*, uint32_t> Find(uint32_t id) const {
    for (uint32_t s = Slot(id);; s = (s + 1) & uint32_t(slots_.size() - 1)) {
      if (!slots_[s].count)
        return {nullptr, 0};
      if (slots_[s].id == id)
        return {&found_[slots_[s].first], slots_[s].count};
    }
  }
  size_t size() const { return found_.size(); }

 private:
  struct SlotEntry {
    uint32_t id = 0, first = 0, count = 0;
  };
  // Of each table its address, entries, buckets, bucket array and the word with its count of parameters (the byte at 28,
  // raised by sub_827DF468 with every one it adds): no change of a table leaves them all as they were.
  static constexpr uint32_t kFields[] = {4, 8, 12, 28}, kWords = 1 + uint32_t(std::size(kFields));
  static std::vector<uint32_t> Signature(uint8_t* base, uint32_t tables, uint32_t count) {
    std::vector<uint32_t> s(size_t(kWords) * count);
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t table = Word(base, tables + 4 * i);
      s[kWords * i] = table;
      for (uint32_t k = 1; k < kWords; ++k)
        s[kWords * i + k] = Word(base, table + kFields[k - 1]);
    }
    return s;
  }
  uint32_t Slot(uint32_t id) const { return (id * 0x9E3779B1u) >> shift_; }
  uint32_t Free(uint32_t id) const {
    uint32_t s = Slot(id);
    while (slots_[s].count)
      s = (s + 1) & uint32_t(slots_.size() - 1);
    return s;
  }

  std::vector<uint32_t> signature_;
  std::vector<SlotEntry> slots_;
  std::vector<Found> found_;
  uint32_t shift_ = 0, last_ = 0;
};

std::mutex g_index_mutex;
std::shared_ptr<const ParameterIndex> g_index;
thread_local const ParameterIndex* t_index = nullptr;  // during sub_827BDA10

std::shared_ptr<const ParameterIndex> CurrentIndex(uint8_t* base) {
  const uint32_t layouts = Word(base, kLayouts);
  if (!layouts)
    return nullptr;
  const uint32_t tables = Word(base, layouts + 4), count = Word(base, layouts + 8) >> 14;
  std::shared_ptr<const ParameterIndex> index;
  {
    std::lock_guard lock(g_index_mutex);
    index = g_index;
  }
  if (!index || !index->Matches(base, tables, count)) {
    index = std::make_shared<const ParameterIndex>(base, tables, count);
    REXLOG_INFO("[fc4] shader parameter index: {} layouts, {} parameters", count, index->size());
    std::lock_guard lock(g_index_mutex);
    g_index = index;
  }
  return index;
}

}  // namespace

REX_HOOK_RAW(sub_827BDA10) {
  static const bool on = REXCVAR_GET(fc4_parameter_index);
  const std::shared_ptr<const ParameterIndex> index = on ? CurrentIndex(base) : nullptr;
  const ParameterIndex* const outer = std::exchange(t_index, index.get());
  __imp__sub_827BDA10(ctx, base);
  t_index = outer;
}

// (r4 a material's lists, r5 the parameter's id, r6 the value (two bytes: where, how many), r7 the kind): for each layout
// that has the parameter, its register and the value are appended to list 7 * layout + kind.
REX_HOOK_RAW(sub_827BD528) {
  if (!t_index) {
    __imp__sub_827BD528(ctx, base);
    return;
  }
  const uint32_t lists = ctx.r4.u32, value = ctx.r6.u32, kind = ctx.r7.u32;
  const auto [found, matches] = t_index->Find(Word(base, ctx.r5.u32));
  const uint32_t count = Word(base, Word(base, kLayouts) + 8) >> 14;
  const uint64_t r1 = ctx.r1.u64;
  ctx.r1.u64 = ctx.r1.u32 - 0xC0;
  if (const uint32_t size = Word(base, lists + 4); count > (size & 0x1FF) << ((size >> 9) & 0xF)) {
    ctx.r3.u64 = lists;
    ctx.r4.u64 = size >> 14;
    ctx.r5.u64 = count;
    __imp__sub_827B3080(ctx, base);
  }
  for (uint32_t i = 0; i < matches; ++i) {
    const uint32_t layout = found[i].layout, node = found[i].node;
    if (layout >= Word(base, lists + 4) >> 14) {
      ctx.r3.u64 = lists;
      ctx.r4.u64 = layout + 1;
      __imp__sub_827BD3F8(ctx, base);
    }
    const uint8_t* const parameter = rex::memory::GuestPtr<const uint8_t*>(base, node);
    const uint8_t* const own = rex::memory::GuestPtr<const uint8_t*>(base, value);
    const uint32_t most = uint32_t((parameter[10] + 3) / 4) * parameter[11];
    const uint32_t type = Word(base, node + 12);
    const uint32_t place = type == 5 ? 3 : type == 3 ? 4 : type == 4 ? 5 : type == 6 ? 6 : kind;
    const uint8_t appended[4] = {parameter[8], parameter[9], own[0], uint8_t(std::min<uint32_t>(own[1], most))};
    ctx.r3.u64 = Word(base, lists) + 8 * (7 * layout + place);
    ctx.r4.u64 = ctx.r1.u32 + 0x54;
    __builtin_memcpy(rex::memory::GuestPtr<uint8_t*>(base, ctx.r4.u32), appended, sizeof(appended));
    __imp__sub_8268C2E0(ctx, base);
  }
  ctx.r1.u64 = r1;
}
