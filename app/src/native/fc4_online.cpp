// fc4-nx (2026-12-24): Far Cry 4's co-op without the services it was made for. The campaign played online is hosted by one
// player's console, the other joins it; around that the game wants Xbox Live (xam_live_direct answers for it) and Ubisoft's
// two servers. Here: what of Ubisoft's part has to be answered for the consoles to find each other directly.
#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <string_view>
#include <thread>
#include <unordered_map>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/xmemory.h>

#include "fc4_options.h"

extern "C" size_t RexGuestCallChains(char* out, size_t cap);  // system/xthread.cpp

REXCVAR_DECLARE(bool, xam_live_direct);  // kernel/xam/xam_user.cpp
REXCVAR_DEFINE_BOOL(fc4_diag_online, false, "FC4/Debug",
                    "Each of the game's online operations with its result, in the log");

REX_EXTERN(__imp__sub_829A5738);  // the sign-in: an event for its two parts, the web service and then the game server
REX_EXTERN(__imp__sub_82945458);  // an operation ends (it, its result: 0 is success)
REX_EXTERN(__imp__sub_829B29B8);  // the connection to Ubisoft's game server; 0 without one
REX_EXTERN(__imp__sub_834DD658);  // the "VIP" service's three requests: 0 when sent, 1 when not
REX_EXTERN(__imp__sub_834DD728);
REX_EXTERN(__imp__sub_834DD7A0);
REX_EXTERN(__imp__sub_83D24310);  // a request's protocol goes into the connection's list (the list, the protocol)
REX_EXTERN(__imp__sub_82C29270);  // a player's login goes on to another state (the logins, the player, the state)
REX_EXTERN(__imp__sub_8294E448);  // an operation's update, once a frame while it runs
REX_EXTERN(__imp__sub_8372F848);  // a step of the game's flow: its update (it, the time in f1)

namespace {
uint32_t Load(uint8_t* base, uint32_t at) {
  return __builtin_bswap32(*rex::memory::GuestPtr<uint32_t*>(base, at));
}
void Store(uint8_t* base, uint32_t at, uint32_t value) {
  *rex::memory::GuestPtr<uint32_t*>(base, at) = __builtin_bswap32(value);
}

// Whether there is a connection to Ubisoft's game server.
bool Connected(const PPCContext& ctx, uint8_t* base) {
  PPCContext c = ctx;
  __imp__sub_829B29B8(c, base);
  return c.r3.u32 != 0;
}

// Logs a step (an object with a class) when it first runs, when its state changes, and every 5 s it goes on.
void Watch(const char* kind, uint8_t* base, uint32_t step, uint32_t state) {
  using Clock = std::chrono::steady_clock;
  struct Seen {
    uint32_t type, state;
    Clock::time_point since, logged;
  };
  static std::mutex mutex;
  static std::unordered_map<uint32_t, Seen> seen;
  const uint32_t type = Load(base, step);
  const auto now = Clock::now();
  std::lock_guard<std::mutex> lock(mutex);
  auto [it, fresh] = seen.try_emplace(step, Seen{type, state, now, now});
  Seen& s = it->second;
  if (!fresh && (s.type != type || now - s.logged > std::chrono::seconds(12))) {  // another object there, or run again
    s = {type, state, now, now};
    fresh = true;
  }
  if (!fresh && s.state == state && now - s.logged < std::chrono::seconds(5))
    return;
  s.state = state;
  s.logged = now;
  REXLOG_INFO("[online] {} {:08X} (class {:08X}): state {}, {:.1f} s", kind, step, type, state,
              std::chrono::duration<double>(now - s.since).count());
}

std::atomic<uint32_t> g_frames{0};

// No frame for 5 s: where each of the game's threads is, once a stall.
void WatchFrames() {
  static char chains[32768];
  uint32_t last = 0;
  int still = 0;
  for (;;) {
    std::this_thread::sleep_for(std::chrono::seconds(1));
    const uint32_t frames = g_frames.load(std::memory_order_relaxed);
    still = frames == last ? still + 1 : 0;
    last = frames;
    if (still != 5)
      continue;
    std::string_view text(chains, RexGuestCallChains(chains, sizeof(chains)));
    while (!text.empty()) {
      const size_t end = text.find(char(10));
      REXLOG_WARN("[online] no frame for 5 s: {}", text.substr(0, end));
      text.remove_prefix(end == text.npos ? text.size() : end + 1);
    }
  }
}
}  // namespace

// Once a frame (fc4_options.cpp's frame hook).
void fc4::OnlineFrame() {
  g_frames.fetch_add(1, std::memory_order_relaxed);
  static const auto* watcher = REXCVAR_GET(fc4_diag_online) ? new std::thread(WatchFrames) : nullptr;  // libnx has no detach
  (void)watcher;
}

// True when the sign-in is over; its result is at 12. The web service comes first and its failure ends it. Neither server is
// asked for anything a direct game needs.
REX_HOOK_RAW(sub_829A5738) {
  const uint32_t login = ctx.r3.u32;
  __imp__sub_829A5738(ctx, base);
  if (!REXCVAR_GET(xam_live_direct) || !(ctx.r3.u32 & 0xFF))
    return;
  if (const uint32_t result = Load(base, login + 12)) {
    REXLOG_INFO("[online] Ubisoft's sign-in ended with {:08X}: taken as done, the game is played directly", result);
    Store(base, login + 12, 0);
  }
}

// The requests that follow a sign-in reach for the connection the sign-in made. Without one the game's own functions go on
// with address 0 and its low memory: they read a list's address there, and hung or crashed as the bytes there were. The
// three requests of the "VIP" service (made after every sign-in) fail at once instead, with the result they have for a
// server that does not take them.
REX_HOOK_RAW(sub_834DD658) {
  if (Connected(ctx, base))
    __imp__sub_834DD658(ctx, base);
  else
    ctx.r3.u64 = 1;
}
REX_HOOK_RAW(sub_834DD728) {
  if (Connected(ctx, base))
    __imp__sub_834DD728(ctx, base);
  else
    ctx.r3.u64 = 1;
}
REX_HOOK_RAW(sub_834DD7A0) {
  if (Connected(ctx, base))
    __imp__sub_834DD7A0(ctx, base);
  else
    ctx.r3.u64 = 1;
}

// And for any other request: no connection, no list to put the protocol in. (r4, the protocol, comes from the connection's
// memory too: none was made.)
REX_HOOK_RAW(sub_83D24310) {
  if (Connected(ctx, base))
    __imp__sub_83D24310(ctx, base);
}

REX_HOOK_RAW(sub_82945458) {
  if (REXCVAR_GET(fc4_diag_online))
    REXLOG_INFO("[online] operation {:08X} (class {:08X}) ends: {:08X}", ctx.r3.u32, ctx.r3.u32 ? Load(base, ctx.r3.u32) : 0,
                ctx.r4.u32);
  __imp__sub_82945458(ctx, base);
}

REX_HOOK_RAW(sub_8294E448) {
  if (REXCVAR_GET(fc4_diag_online))
    Watch("operation", base, ctx.r3.u32, 0);
  __imp__sub_8294E448(ctx, base);
}

REX_HOOK_RAW(sub_8372F848) {
  const uint32_t step = ctx.r3.u32;
  if (REXCVAR_GET(fc4_diag_online))
    Watch("step", base, step, Load(base, step + 0x1C));
  __imp__sub_8372F848(ctx, base);
  if (REXCVAR_GET(fc4_diag_online) && Load(base, step + 0x1C) != 1)
    Watch("step", base, step, Load(base, step + 0x1C));
}

// ELoginStatus, as the game's own names have it.
REX_HOOK_RAW(sub_82C29270) {
  static constexpr const char* kStates[] = {
      "Invalid", "NotLoggedIn", "NotLoggedInAborted", "LoggingInRdy", "LoggingIn", "LoggingInFinalizeRdy",
      "LoggingInFinalizing", "LoggedIn", "LoggedInUplayServicesWaiting", "LoggedInUplayServicesExecutingRdy",
      "LoggedInUplayServicesExecuting", "LoggedInRdy", "LogOut", "LoggingOut", "LoggedOut", "Error"};
  if (REXCVAR_GET(fc4_diag_online))
    REXLOG_INFO("[online] login of player {}: {} (from {:08X})", ctx.r4.u32 & 0xFF,
                ctx.r5.u32 < 16 ? kStates[ctx.r5.u32] : "?", uint32_t(ctx.lr));
  __imp__sub_82C29270(ctx, base);
}
