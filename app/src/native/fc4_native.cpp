#include "native/fc4_native.h"

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include <rex/cvar.h>
#include <rex/logging.h>

REXCVAR_DEFINE_STRING(fc4_native_off, "", "FC4/Switch",
                      "Rewritten game functions that run the recompiled code instead: addresses, or \"all\"")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_STRING(fc4_native_verify, "", "FC4/Switch",
                      "Rewritten game functions compared with the recompiled ones at every call (slow): addresses, or "
                      "\"all\"")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace fc4::native {
namespace {

bool Lists(const std::string& list, uint32_t address) {
  if (list == "all")
    return true;
  for (const char* p = list.c_str(); *p;) {
    char* end;
    const uint32_t value = uint32_t(std::strtoul(p, &end, 16));
    if (end == p)
      ++p;
    else if (value == address)
      return true;
    else
      p = end;
  }
  return false;
}

struct Count {
  uint64_t calls = 0, different = 0;
};
std::mutex g_mutex;
std::unordered_map<uint32_t, Count> g_counts;

}  // namespace

Mode ModeOf(uint32_t address) {
  if (Lists(REXCVAR_GET(fc4_native_off), address))
    return Mode::kOriginal;
  return Lists(REXCVAR_GET(fc4_native_verify), address) ? Mode::kVerify : Mode::kNative;
}

void Checked(uint32_t address, bool same, const char* what) {
  std::lock_guard lock(g_mutex);
  Count& c = g_counts[address];
  ++c.calls;
  c.different += !same;
  if (!same && c.different <= 6)
    REXLOG_WARN("[native] {:08X}: DIFFERENT at call {}: {}", address, c.calls, what);
  if (c.calls == 1000 || (c.calls & 0x3FFF) == 0)
    REXLOG_WARN("[native] {:08X}: {} calls compared, {} different", address, c.calls, c.different);
}

void Compare(uint32_t address, PPCContext& ctx, uint8_t* base, std::initializer_list<Range> writes, uint32_t results,
             Function* native, Function* original) {
  std::vector<uint8_t> before, after;  // (its own: a compared function may call another one)
  size_t total = 0;
  for (const Range& r : writes)
    total += r.bytes;
  before.resize(total);
  after.resize(total);
  const auto each = [&](auto&& f) {
    size_t at = 0;
    for (const Range& r : writes) {
      if (r.bytes)
        f(At<uint8_t>(base, r.at), at, r);
      at += r.bytes;
    }
  };
  each([&](uint8_t* p, size_t at, const Range& r) { std::memcpy(&before[at], p, r.bytes); });
  const PPCContext start = ctx;
  native(ctx, base);
  const PPCContext mine = ctx;
  each([&](uint8_t* p, size_t at, const Range& r) {
    std::memcpy(&after[at], p, r.bytes);
    std::memcpy(p, &before[at], r.bytes);
  });
  ctx = start;
  rex::ppc::CallGuest(original, ctx, base);  // (a function's address: x27, rex/ppc/fixed_ctx.h)
  char what[160] = "";
  each([&](uint8_t* p, size_t at, const Range& r) {
    if (what[0] || std::memcmp(p, &after[at], r.bytes) == 0)
      return;
    uint32_t i = 0;
    while (p[i] == after[at + i])
      ++i;
    i &= ~3u;
    uint32_t theirs = 0, ours = 0;
    std::memcpy(&theirs, p + i, r.bytes - i < 4 ? r.bytes - i : 4);
    std::memcpy(&ours, &after[at + i], r.bytes - i < 4 ? r.bytes - i : 4);
    std::snprintf(what, sizeof(what), "range %08X+%X at +%X: recompiled %08X, native %08X", r.at, r.bytes, i,
                  __builtin_bswap32(theirs), __builtin_bswap32(ours));
  });
  const auto result = [&](uint32_t bit, bool same, const char* name) {
    if ((results & bit) && !same && !what[0])
      std::snprintf(what, sizeof(what), "result %s", name);
  };
  result(kR3, mine.r3.u64 == ctx.r3.u64, "r3");
  result(kR4, mine.r4.u64 == ctx.r4.u64, "r4");
  result(kF1, std::memcmp(&mine.f1, &ctx.f1, 8) == 0, "f1");
  result(kV1, std::memcmp(&mine.v1, &ctx.v1, 16) == 0, "v1");
  result(kCr6, std::memcmp(&mine.cr6, &ctx.cr6, sizeof(ctx.cr6)) == 0, "cr6");
  Checked(address, what[0] == 0, what);
}

}  // namespace fc4::native
