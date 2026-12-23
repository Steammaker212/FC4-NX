// fc4-nx (2026-11-09): Far Cry 4's own D3D hooks for Renut's renderer (not from sa2-nx; tools/fc4_d3d/apply_sa2_d3d.py
// does not touch this file).
//
// sub_83F18B88 (D3D, unnamed: an async resource lock): reserves one of 32 slots in a shift register at device +0x5F60
// (24416; bit 63 = the slot 32 reservations ago is still held), writes GPU waits on the slot's words, returns the slot.
// The game frees it later (sub_838B8598 -> sub_83F18790) once a refcount reaches zero. While bit 63 is set the original
// spins in guest code. renut1-8 hung there at frame ~78: the frees come from work that only runs after the GPU's
// callbacks, which Renut runs on a game thread at its next D3D call (guest/callbacks.h) - and the spinning thread makes
// none. The hook waits here instead, running the callbacks the render thread has reached, then calls the original.
#include <bit>
#include <cmath>
#include <string>
#include <chrono>
#include <vector>
#include <thread>

#include <rex/hook.h>
#include <rex/types.h>

#include "renut_engine/gpu/banjo_renut_select.h"
#include "renut_engine/gpu/backend/render_thread.h"
#include "renut_engine/gpu/guest/callbacks.h"
#include "renut_engine/gpu/guest/command_buffers.h"
#include "renut_engine/gpu/guest/guest_memory.h"
#include "renut_engine/gpu/log.h"
#include "renut_engine/gpu/render/draw.h"
#include "renut_engine/gpu/backend/black_watch.h"

#include <rex/cvar.h>

using namespace renut::gpu;

// The game's async locks (byte 0x84126AF8, static data, nothing writes it; read by sub_827EF948 and five others): on,
// they never free (async2: 32 slots taken by frame ~77, then the hook below waits forever with every GPU callback run).
// Their wait for the GPU is GPU-side packets Renut's renderer does not execute. Off, the game takes its other path
// (sub_827AE6F8 / sub_827AE738 and events).
REXCVAR_DEFINE_BOOL(fc4_renut_async_locks, true, "FC4/Renut",
                    "Renut's renderer: keep Far Cry 4's async resource locks (byte 0x84126AF8). Off: the game's "
                    "synchronous path (the async one hangs at frame ~77)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace fc4::renut {
// renut_app.h OnPostSetup, the XEX loaded and no guest thread started.
void BootPatches() {
  constexpr u32 kAsyncLocks = 0x84126AF8;
  u8 *flag = GuestPtr<u8>(kAsyncLocks);
  if (!flag)
    return;
  const u8 was = *flag;
  if (!REXCVAR_GET(fc4_renut_async_locks))
    *flag = 0;
  RGPU_INFO("[fc4] async locks byte {:08X}: {} -> {}", kAsyncLocks, was, *flag);
}
}  // namespace fc4::renut

BANJO_RENUT_HOOK_RAW(sub_83F18B88) {
  const u32 device = ctx.r3.u32, flags = ctx.r8.u32;
  const volatile u8 *slots = GuestPtr<u8>(device + 24416);  // big-endian qword: byte 0 bit 7 = bit 63
  if (slots && !(flags & 2) && (slots[0] & 0x80)) {
    const auto start = std::chrono::steady_clock::now();
    bool logged = false;
    // trace1: the game frees 18 of 32 and then schedules no more unlock jobs. The ring only orders the GPU (its
    // waits are GPU packets, which Renut's renderer does not execute), so after 2 s the oldest slot is retired here:
    // its late free shifts by 64 or more and clears nothing.
    while (slots[0] & 0x80) {
      RunReadyCallbacks();
      if (std::chrono::steady_clock::now() - start > std::chrono::seconds(2)) {
        auto *word = reinterpret_cast<std::atomic<u8> *>(const_cast<u8 *>(slots));
        word->fetch_and(u8(0x7F));
        static std::atomic<uint32_t> retired{0};
        const uint32_t n = retired.fetch_add(1) + 1;
        if (n <= 3 || (n & (n - 1)) == 0)
          RGPU_WARN("[fc4] async lock 83F18B88: slot ring full, oldest retired (#{}; callbacks inserted {}, reached {})",
                    n, LastCallback(), render_thread::CallbacksReached());
        break;
      }
      std::this_thread::yield();
    }
    (void)logged;
  }
  __imp__sub_83F18B88(ctx, base);
}

// fc4-nx (2026-11-09, debug, fc4_renut_async_trace): counts of the async lock's steps (lock site sub_82831850, unlock
// job sub_838B8998 and its gate sub_824C1D38, unlock body sub_838B8598, slot free sub_83F18790).
#include <atomic>
REXCVAR_DEFINE_BOOL(fc4_renut_async_trace, false, "FC4/Renut", "Debug: log the async lock steps' counts");
namespace {
std::atomic<uint32_t> g_async_counts[5];
void AsyncNote(int i, const char *what, u32 a, u32 b) {
  const uint32_t n = g_async_counts[i].fetch_add(1) + 1;
  if (REXCVAR_GET(fc4_renut_async_trace) && (n <= 4 || (n & (n - 1)) == 0))
    RGPU_INFO("[fc4 async] {} #{} ({:08X} {:08X}) | lock {} job {} body {} free {}", what, n, a, b,
              g_async_counts[0].load(), g_async_counts[1].load(), g_async_counts[2].load(), g_async_counts[3].load());
}
}  // namespace
BANJO_RENUT_HOOK_RAW(sub_82831850) { AsyncNote(0, "lock site", ctx.r3.u32, 0); __imp__sub_82831850(ctx, base); }
BANJO_RENUT_HOOK_RAW(sub_838B8998) {
  const u32 job = ctx.r3.u32;
  __imp__sub_838B8998(ctx, base);
  AsyncNote(1, "unlock job", job, ctx.r3.u32);
}
BANJO_RENUT_HOOK_RAW(sub_838B8598) { AsyncNote(2, "unlock body", ctx.r3.u32, 0); __imp__sub_838B8598(ctx, base); }
// fc4-nx (2026-12-23, the black frames): the job's tile lists go into a buffer all of them share (position [job + 688], end
// [job + 692]). A list that no longer fits is dropped by the game (its count [dest + 72] = 0): those tiles are not lit.
BANJO_RENUT_HOOK_RAW(sub_838B6DE8) {
  const auto word = [](u32 va) { const auto *p = GuestPtr<const be_u32>(va); return p ? u32(*p) : 0u; };
  const u32 job = ctx.r3.u32, count = word(ctx.r4.u32 + 8), dest = ctx.r5.u32, end = word(job + 692);
  const u32 position = word(word(job + 688));
  __imp__sub_838B6DE8(ctx, base);
  const u32 kept = word(dest + 72);
  if (count && !kept) {
    static std::atomic<uint32_t> dropped{0};
    const uint32_t n = dropped.fetch_add(1) + 1;
    if (n <= 40 || (n & (n - 1)) == 0)
      RGPU_WARN("[fc4] tile list dropped (#{}): {} entries at {:08X}, the buffer ends at {:08X}", n, count, position, end);
  }
  if (black_watch::On()) [[unlikely]]
    RGPU_INFO("[trace] tile list {:08X}: {} entries, {} kept; {:08X} of {:08X}, {} KB free", dest, count, kept, position, end,
              int32_t(end - position) >> 10);
}

// fc4-nx (2026-12-23, the loading screen): sub_828ECB20 draws the frame's views, one after the other (renderer + 1184 the
// list, + 1188 its count in the top 18 bits, 224 bytes each: + 4 the view's description, whose word + 76 is 0 for a whole
// scene, + 8 its state, whose word + 3344 is the screen it is swapped to, + 48 / + 52 its size), each through
// sub_828EC960. While KYRAT is up there are two for one screen: two full 3D pipelines, two covers and two layers of mist a
// swap, the second over the first. In play and in the cutscenes there is one.
REXCVAR_DEFINE_BOOL(fc4_skip_hidden_views, true, "Far Cry 4",
                    "A view that a later view of the same frame draws over completely (the loading screen draws two, each "
                    "with the whole 3D pipeline and its mist) is not drawn. Off: as the game asks");
// fc4-nx (2026-12-23, a test): "offset=value" pairs (decimal offset from the renderer's config, [renderer + 16]; the value as
// 0x hex, a float with a point, or an integer), written before each view; the shadow part (1776..1968) is logged when it changes.
REXCVAR_DEFINE_STRING(fc4_diag_config_poke, "", "Banjo/Diagnostics",
                      "Test: values written into the game's render config before each view, \"1908=1,1816=80.0\"; "
                      "\"log\" only logs the shadow part");
static void ConfigPoke(u32 config) {
  static const std::string spec = REXCVAR_GET(fc4_diag_config_poke);
  if (spec.empty() || !config)
    return;
  static const std::vector<std::pair<u32, u32>> pokes = [] {
    std::vector<std::pair<u32, u32>> out;
    for (size_t at = 0; at < spec.size();) {
      const size_t comma = std::min(spec.find(',', at), spec.size()), eq = spec.find('=', at);
      if (eq < comma) {
        const std::string v = spec.substr(eq + 1, comma - eq - 1);
        const u32 word = v.find('.') != std::string::npos ? std::bit_cast<u32>(std::strtof(v.c_str(), nullptr))
                                                          : u32(std::strtoul(v.c_str(), nullptr, 0));
        out.push_back({u32(std::strtoul(spec.substr(at, eq - at).c_str(), nullptr, 0)), word});
      }
      at = comma + 1;
    }
    return out;
  }();
  static u32 last[52] = {};
  static uint32_t logged = 0;
  bool changed = false;
  std::string line;
  for (u32 i = 0; i < 52; ++i) {
    const auto *p = GuestPtr<const be_u32>(config + 1752 + i * 4);
    const u32 w = p ? u32(*p) : 0;
    changed |= w != last[i];
    last[i] = w;
    const float f = std::bit_cast<float>(w);
    line += std::abs(f) > 1e-4f && std::abs(f) < 1e6f ? fmt::format(" +{}:{:g}", i * 4, f) : fmt::format(" +{}:{:X}", i * 4, w);
  }
  if (changed && logged < 12) {
    ++logged;
    REXLOG_INFO("[fc4] render config {:08X}, from 1752:{}", config, line);
  }
  for (const auto &[offset, value] : pokes)
    if (auto *p = GuestPtr<be_u32>(config + offset))
      *p = value;
}
BANJO_RENUT_HOOK_RAW(sub_828EC960) {
  const auto word = [](u32 va) { const auto *p = GuestPtr<const be_u32>(va); return p ? u32(*p) : 0u; };
  static const bool on = REXCVAR_GET(fc4_skip_hidden_views);
  const u32 renderer = ctx.r3.u32, view = ctx.r4.u32;
  ConfigPoke(word(renderer + 16));
  const u32 first = word(renderer + 1184), views = word(renderer + 1188) >> 14, end = first + views * 224;
  bool hidden = false;
  if (on && views > 1 && views < 64 && view >= first && view < end && word(word(view + 4) + 76) == 0) {
    for (u32 later = view + 224; later < end && !hidden; later += 224)
      hidden = word(word(later + 4) + 76) == 0 && word(word(later + 8) + 3344) == word(word(view + 8) + 3344) &&
               word(later + 48) == word(view + 48) && word(later + 52) == word(view + 52);
  }
  static bool was = false;
  static uint32_t logged = 0;
  if (view == first && hidden != was && logged < 40) {
    ++logged;
    was = hidden;
    REXLOG_INFO("[fc4] {} views, the first of {}x{}: {}; {} draws and {} resolves of hidden views left out so far", views,
              word(view + 48), word(view + 52), hidden ? "drawn over by a later one, left out" : "drawn",
              g_hidden_view_draws, g_hidden_view_resolves);
  }
  if (hidden)
    render_thread::Queue([] { g_view_hidden = true; });
  __imp__sub_828EC960(ctx, base);
  if (hidden)
    render_thread::Queue([] { g_view_hidden = false; });
}

BANJO_RENUT_HOOK_RAW(sub_83F18790) { AsyncNote(3, "slot free", ctx.r3.u32, ctx.r4.u32); __imp__sub_83F18790(ctx, base); }

// fc4-nx (2026-11-09, debug, fc4_renut_cb_trace): command buffer creation and Begin, with their callers.
REXCVAR_DEFINE_BOOL(fc4_renut_cb_trace, false, "FC4/Renut", "Debug: log command buffer creation and Begin");
BANJO_RENUT_HOOK_RAW(sub_83F290F0) {
  const u32 lr = u32(ctx.lr), size = ctx.r8.u32, context = ctx.r7.u32;
  __imp__sub_83F290F0(ctx, base);
  if (REXCVAR_GET(fc4_renut_cb_trace))
    RGPU_INFO("[fc4 cb] create -> {:08X} (size {:X}, context {:08X}, lr {:08X})", ctx.r3.u32, size, context, lr);
}
// D3DDevice_BeginCommandBuffer 83F29B28 (device, buffer, flags, ...): FC4's original sets device +13920 (the buffer being
// recorded, Renut's IsRecordingCommandBuffer) and the ring; Renut's recording of that buffer starts over after it
// (command_buffers.h BeginRecording). EndCommandBuffer (83F2AD50) needs nothing: its original clears +13920.
//
// The game's command buffer memory callback (sub_827BAAB0, given at creation, 83F290F0) goes to its allocator
// (sub_827BA8E8), which first drains the GPU-done queue at 0x84239250 (sub_827BA778: pop sub_82476A68, then
// sub_827B8570, which puts the buffer's holder back on its free list 0x8423A3C8). D3D calls that callback when a
// recording runs out of ring; Renut rewinds the ring instead (KickOff / KickOffSegment hooks), so nothing drained the
// queue and the 256 holders ran out (acb1: Begin with a null buffer -> FATAL at 83F29AB0). Drained here, at each Begin.
namespace {
constexpr u32 kGpuDoneQueue = 0x84239250;
}  // namespace
REX_EXTERN(__imp__sub_82476A68);  // lock-free pop: r3 = queue, r4 = where the item goes; returns r3 != 0 when popped
REX_EXTERN(__imp__sub_827B8570);  // a GPU-done holder back to its free list
static void DrainGpuDoneQueue(PPCContext &ctx, uint8_t *base) {
  const PPCContext saved = ctx;
  const u32 out = ctx.r1.u32 - 0x100;  // below the caller's frame; the pop is a leaf
  for (int i = 0; i < 1024; ++i) {
    ctx.r3.u64 = kGpuDoneQueue;
    ctx.r4.u64 = out;
    __imp__sub_82476A68(ctx, base);
    if (!ctx.r3.u8)
      break;
    ctx.r3.u64 = u32(*GuestPtr<const be_u32>(out));
    __imp__sub_827B8570(ctx, base);
  }
  ctx = saved;
}
BANJO_RENUT_HOOK_RAW(sub_83F29B28) {
  const u32 device = ctx.r3.u32, buffer = ctx.r4.u32;
  DrainGpuDoneQueue(ctx, base);
  if (REXCVAR_GET(fc4_renut_cb_trace)) {
    static std::atomic<uint32_t> n{0};
    if (n.fetch_add(1) < 40)
      RGPU_INFO("[fc4 cb] begin device {:08X} cb {:08X} flags {:X} lr {:08X}", device, buffer, ctx.r5.u32,
                u32(ctx.lr));
  }
  __imp__sub_83F29B28(ctx, base);
  if (buffer)
    BeginRecording(device, buffer);
}

// D3DDevice_InsertAsyncCommandBufferCall 83F2A4B0 (device, async call, predication select, flags): from sub_827B4908 on
// the title device. The original's packets go to the ring Renut does not read; the replay waits on the render thread.
BANJO_RENUT_HOOK_RAW(sub_83F2A4B0) {
  const u32 device = ctx.r3.u32, call = ctx.r4.u32;
  if (IsRecordingCommandBuffer(device)) {
    static std::atomic<bool> once{false};
    if (!once.exchange(true))
      RGPU_WARN("[fc4] async command buffer call {:08X} inserted into a recording (not replayed)", call);
  } else {
    QueueAsyncCommandBufferCall(device, call);
  }
  if (REXCVAR_GET(fc4_renut_cb_trace)) {
    static std::atomic<uint32_t> n{0};
    if (n.fetch_add(1) < 20)
      RGPU_INFO("[fc4 cb] insert async call {:08X} on device {:08X} lr {:08X}", call, device, u32(ctx.lr));
  }
  __imp__sub_83F2A4B0(ctx, base);
}

// D3DAsyncCommandBufferCall_FixupAndSignal 83F2AB60 (call, buffers[], predication selects[], count, flags): from
// sub_827EF9C0 after a worker device recorded the buffer.
BANJO_RENUT_HOOK_RAW(sub_83F2AB60) {
  const u32 call = ctx.r3.u32, list = ctx.r4.u32, count = ctx.r6.u32;
  std::vector<u32> buffers;
  if (const be_u32 *p = list ? GuestPtr<const be_u32>(list) : nullptr)
    for (u32 i = 0; i < count && i < 64; ++i)
      buffers.push_back(u32(p[i]));
  if (REXCVAR_GET(fc4_renut_cb_trace)) {
    static std::atomic<uint32_t> n{0};
    if (n.fetch_add(1) < 20)
      RGPU_INFO("[fc4 cb] fixup async call {:08X}: {} buffer(s), first {:08X}", call, buffers.size(),
                buffers.empty() ? 0u : buffers[0]);
  }
  __imp__sub_83F2AB60(ctx, base);
  SignalAsyncCommandBufferCall(call, buffers);
}

// fc4-nx (2026-11-09, debug, fc4_renut_cb_trace): the command buffer holders' way back to their pool (GPU-done callback
// sub_827B34F0 -> queue 0x84239250 -> allocator drain sub_827BA778 -> sub_827B8570).
namespace {
std::atomic<uint32_t> g_pool_counts[3];
void PoolNote(int i, const char *what, u32 a) {
  const uint32_t n = g_pool_counts[i].fetch_add(1) + 1;
  if (REXCVAR_GET(fc4_renut_cb_trace) && (n <= 3 || (n & (n - 1)) == 0))
    RGPU_INFO("[fc4 pool] {} #{} ({:08X}) | callback {} drain {} return {}", what, n, a, g_pool_counts[0].load(),
              g_pool_counts[1].load(), g_pool_counts[2].load());
}
}  // namespace
BANJO_RENUT_HOOK_RAW(sub_827B34F0) { PoolNote(0, "gpu-done callback", ctx.r3.u32); __imp__sub_827B34F0(ctx, base); }
BANJO_RENUT_HOOK_RAW(sub_827BA778) { PoolNote(1, "allocator drain", ctx.r3.u32); __imp__sub_827BA778(ctx, base); }
BANJO_RENUT_HOOK_RAW(sub_827B8570) { PoolNote(2, "returned", ctx.r3.u32); __imp__sub_827B8570(ctx, base); }
