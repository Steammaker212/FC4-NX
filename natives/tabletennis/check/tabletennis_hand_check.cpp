// tabletennis-nx (2026-12-12, the user: "verify on pc of course"): the PC's checks of the hand-written natives
// (cpu/hot/tabletennis_hand_*.h) beyond the guard. Also in the Switch's guard build (TT_HAND_CHECK, app/CMakeLists.txt),
// for their ARM forms; the everyday and release NROs compile none of it.
//
//   tabletennis_hand_check     in the game: every call of the natives the guard cannot follow (the reverb, the router, the
//                              buffer format change, inflate) also runs the game's own recompiled code from the same state
//                              and compares every byte either may write outside the dead stack frame.
//   tabletennis_hand_selftest  N: once, on the first busy guest thread, N random calls of each native against the game's own
//                              code (inputs the route through the game may never give: every alignment, overlaps, -0,
//                              denormals, NaNs in the words a matrix does not use, every zlib block type), comparing the
//                              whole scratch memory and the registers a caller may read.
//
// The game's own code is the generated original (__imp__sub_X) with every native switched off on this thread
// (tt::NativesOff), so what it calls runs generated code too.
#if defined(_WIN32) || (defined(TT_HAND_CHECK) && TT_HAND_CHECK)

#include "cpu/banjo_hot_prelude.h"

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#if defined(__SWITCH__)
#include <zlib.h>
#else
#define MINIZ_HEADER_FILE_ONLY
#define MINIZ_NO_STDIO
#define MINIZ_NO_TIME
#define MINIZ_NO_ARCHIVE_APIS
#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#include "../../thirdparty/reblue-XenosRecomp/thirdparty/smol-v/testing/external/miniz/miniz.c"
#endif

REXCVAR_DEFINE_BOOL(tabletennis_hand_check, false, "TableTennis",
                    "PC check: the hand-written natives the guard cannot follow (the reverb, the router, the buffer "
                    "format change, inflate) run beside the game's own code on every call and are compared byte for byte")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(tabletennis_hand_check_control, false, "TableTennis",
                    "PC check: tabletennis_hand_check compares the game's own code with itself: what differs then is "
                    "the game's other threads writing during the check, not a native")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_INT32(tabletennis_hand_selftest, 0, "TableTennis",
                     "PC check: once, this many random calls of every hand-written native against the game's own code")
    .range(0, 10000000)
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

#define TT_ORIGINALS(X)                                                                                            \
  X(824382D0) X(824340A0) X(824386F0) X(8256AA58) X(8256C840) X(82434140) X(82437C10) X(82436300) X(82357E08)      \
  X(82357F50) X(82363B38) X(823659D8) X(820DECA8) X(820C3AD8) X(8247BB40) X(8247BC50) X(8247BD70) X(8247BEA8)      \
  X(8246A0E8) X(824696F8) X(82467370) X(823F8240) X(823F7FB8)                                    \
  X(824801B8) X(82480298)
#define TT_EXTERN(ID) REX_EXTERN(__imp__sub_##ID);
TT_ORIGINALS(TT_EXTERN)
#undef TT_EXTERN
REX_EXTERN(__imp__KeRaiseIrqlToDpcLevel);
REX_EXTERN(__imp__KeAcquireSpinLockAtRaisedIrql);
REX_EXTERN(__imp__KeReleaseSpinLockFromRaisedIrql);
REX_EXTERN(__imp__KfLowerIrql);

namespace banjo::hand {

namespace tt {

thread_local uint32_t t_off = 0;
thread_local bool t_in_test = false;
bool NativesOff() noexcept { return t_off != 0; }
bool CheckWanted(uint32_t) noexcept {
  static const bool on = REXCVAR_GET(tabletennis_hand_check);
  return on && !t_in_test;
}

namespace {

using Original = void (*)(PPCContext&, uint8_t*);

struct Span {
  uint32_t addr, len;
};

struct Tally {
  std::atomic<uint64_t> checked{0}, differ{0}, declined{0};
  std::atomic<uint64_t> moved{0};  // differed once, then agreed from the same state: another thread wrote in between
};
Tally g_tally[kTtEnd - kTtFirst];

// The host's floating-point mode and the context's word for it, as a call found them (the guard's way).
struct Mode {
  uint32_t hw, word;
  explicit Mode(PPCContext& c) : hw(c.fpscr.getcsr()), word(c.fpscr.csr) {}
  void Put(PPCContext& c) const {
    c.fpscr.setcsr(hw);
    c.fpscr.csr = word;
  }
};

std::vector<uint8_t> Save(uint8_t* base, const std::vector<Span>& spans) {
  std::vector<uint8_t> out;
  for (const Span& s : spans) {
    const uint8_t* p = ::banjo::hot::Raw(base, s.addr);
    out.insert(out.end(), p, p + s.len);
  }
  return out;
}
void Restore(uint8_t* base, const std::vector<Span>& spans, const std::vector<uint8_t>& from) {
  size_t at = 0;
  for (const Span& s : spans) {
    std::memcpy(::banjo::hot::Raw(base, s.addr), from.data() + at, s.len);
    at += s.len;
  }
}

// "" or where two results differ first, and how much.
std::string Differs(const std::vector<Span>& spans, const std::vector<uint8_t>& game, const std::vector<uint8_t>& mine) {
  if (std::memcmp(game.data(), mine.data(), game.size()) == 0) return {};
  size_t at = 0, bytes = 0;
  std::string first;
  for (const Span& s : spans) {
    for (uint32_t k = 0; k < s.len; ++k)
      if (game[at + k] != mine[at + k]) {
        if (!bytes) {
          const uint32_t w = k & ~3u;
          const auto word = [&](const std::vector<uint8_t>& v) { return w + 4 <= s.len ? Be32(v.data() + at + w) : 0u; };
          first = fmt::format("first at {:08X} (+{:#x} of the range at {:08X}): game {:08X}, native {:08X}", s.addr + w, w,
                              s.addr, word(game), word(mine));
        }
        ++bytes;
      }
    at += s.len;
  }
  return fmt::format("{} bytes, {}", bytes, first);
}

// The game's code, then the native, from the same state; the native's result stays unless it differs.
// The game's other threads run on meanwhile and write some of what these functions read (the router's target gains, a
// buffer's reference count), so one difference proves nothing. A referee settles it: both run again from the same saved
// state, up to three times; a native that is wrong differs every time. With tabletennis_hand_check_control the "native"
// is the game's own code: what that run finds is the other threads' doing alone.
bool CheckCall(PPCContext& ctx, uint8_t* base, uint32_t which, const std::vector<Span>& spans, Original original,
               Plain native) {
  Tally& t = g_tally[which - kTtFirst];
  const Mode mode(ctx);
  const PPCContext in = ctx;
  const std::vector<uint8_t> before = Save(base, spans);
  ++t_off;
  rex::ppc::CallGuest(original, ctx, base);  // port 778: x27 set for the call
  --t_off;
  const Mode mode_game(ctx);
  const PPCContext game = ctx;
  const std::vector<uint8_t> after = Save(base, spans);
  Restore(base, spans, before);
  ctx = in;
  mode.Put(ctx);
  static const bool control = REXCVAR_GET(tabletennis_hand_check_control);
  const auto mine = [&](PPCContext& c) {
    if (!control) return native(c, base);
    ++t_off;
    rex::ppc::CallGuest(original, c, base);
    --t_off;
    return true;
  };
  const bool answered = mine(ctx);
  const uint64_t n = t.checked.fetch_add(1) + 1;
  std::string why;
  if (!answered) {
    t.declined.fetch_add(1);
  } else {
    why = Differs(spans, after, Save(base, spans));
    if (ctx.r3.u32 != game.r3.u32 && which != kN82467370) why += fmt::format(" r3 game {:08X} native {:08X}", game.r3.u32, ctx.r3.u32);
    if (ctx.r1.u32 != game.r1.u32) why += " r1";
  }
  if (answered && !why.empty()) {
    for (int round = 0; round < 3; ++round) {
      Restore(base, spans, before);
      PPCContext again = in;
      mode.Put(again);
      ++t_off;
      rex::ppc::CallGuest(original, again, base);
      --t_off;
      const std::vector<uint8_t> game2 = Save(base, spans);
      const uint32_t r3 = again.r3.u32;
      Restore(base, spans, before);
      again = in;
      mode.Put(again);
      const bool ok = mine(again);
      const std::vector<uint8_t> mine2 = Save(base, spans);
      if (ok && game2 == mine2 && (again.r3.u32 == r3 || which == kN82467370)) {
        if (t.moved.fetch_add(1) < 16)
          REXLOG_INFO("[natives] check sub_{:08X} call {}: memory changed under the check ({}); from the same state again "
                      "both agree (round {}; the game's code {} its first result)",
                      kTtAddress[which - kTtFirst], n, why, round + 1, game2 == after ? "repeated" : "changed");
        why.clear();
        break;
      }
    }
    if (why.empty()) {  // the game's first result stands
      Restore(base, spans, after);
      ctx = game;
      mode_game.Put(ctx);
    }
  }
  if (!answered || !why.empty()) {  // the game's result stands
    Restore(base, spans, after);
    ctx = game;
    mode_game.Put(ctx);
  }
  if (!why.empty() && t.differ.fetch_add(1) < 16)
    REXLOG_ERROR("[natives] DIFFERENCE sub_{:08X} call {}: {}", kTtAddress[which - kTtFirst], n, why);
  if ((n & (n - 1)) == 0 || n % 5000 == 0)
    REXLOG_INFO("[natives] check sub_{:08X}: {} calls compared{}, {} differ, {} declined, {} where memory changed under the check",
                kTtAddress[which - kTtFirst], n, control ? " (CONTROL: the game's code with itself)" : "", t.differ.load(),
                t.declined.load(), t.moved.load());
  return true;
}

}  // namespace

bool CheckFormat(PPCContext& ctx, uint8_t* base, Plain native) {
  const uint32_t buf = ctx.r3.u32;
  const uint32_t samples = LdW(base, buf + 28), bytes = LdB(base, buf + 13) * 1024u;
  return CheckCall(ctx, base, kN8246A0E8, {{buf, 32}, {samples, bytes}}, &__imp__sub_8246A0E8, native);
}

bool CheckRouter(PPCContext& ctx, uint8_t* base, Plain native) {
  const uint32_t router = ctx.r3.u32, dst = ctx.r5.u32 - 8u;
  if (!ctx.r4.u32 || !ctx.r5.u32) return false;
  const uint32_t channels = std::max(LdB(base, dst + 21), LdB(base, dst + 13));
  std::vector<Span> spans = {{dst, 32}, {LdW(base, dst + 28), std::min(channels, 8u) * 1024u}};
  if (const uint32_t n = LdB(base, router + 16)) spans.push_back({LdW(base, router + 20), 12u * n});
  return CheckCall(ctx, base, kN824696F8, spans, &__imp__sub_824696F8, native);
}

bool CheckReverb(PPCContext& ctx, uint8_t* base, Plain native) {
  const uint32_t out = ctx.r5.u32;
  std::vector<Span> spans = {{ctx.r3.u32, ttrv::kRoom}, {ctx.r1.u32 + 20u, 4}};
  for (uint32_t k : {0u, 4u, 12u, 16u}) spans.push_back({LdW(base, out + k) & ~15u, 1024});
  return CheckCall(ctx, base, kN82467370, spans, &__imp__sub_82467370, native);
}

bool CheckPcm(PPCContext& ctx, uint8_t* base, uint32_t which, Plain native) {
  const uint32_t st = ctx.r3.u32, opos = LdW(base, st + 28), out = LdW(base, st + 20) + 4u * opos;
  const uint32_t bytes = 4u * std::min(LdW(base, st + 24) - opos, 256u);
  std::vector<Span> spans = {{st, 52}, {out, bytes}};
  if (which == kN82480298) spans.push_back({out + 1024u, bytes});
  return CheckCall(ctx, base, which, spans, which == kN82480298 ? &__imp__sub_82480298 : &__imp__sub_824801B8, native);
}

}  // namespace tt

// ---------------------------------------------------------------------------------------------------------------------
// inflate in the game: the bytes the host used go to the game's own inflate() on a guest stream of its own, which must make
// the bytes the host made.
namespace tt_inflate {
namespace {

constexpr uint32_t kState = 7080, kWindow = 32768, kChunk = 65536;

struct Shadow {
  uint32_t strm = 0, state = 0, window = 0, in = 0, out = 0;  // guest memory
  std::deque<uint8_t> pending;
  bool broken = false;
};
std::mutex g_mutex;
std::unordered_map<uint32_t, Shadow> g_shadows;

uint32_t Alloc(uint32_t n) { return rex::system::kernel_state()->memory()->SystemHeapAlloc(n, 0x40); }

// A fresh raw stream, as inflateInit2(-15) leaves it, with its window already there (no guest allocation).
void Fresh(PPCContext& ctx, uint8_t* base, uint32_t strm, uint32_t state, uint32_t window) {
  std::memset(::banjo::hot::Raw(base, strm), 0, 56);
  std::memset(::banjo::hot::Raw(base, state), 0, kState);
  tt::StW(base, strm + 28, state);
  tt::StW(base, state + 28, 15);
  tt::StW(base, state + 44, window);
  PPCContext c = ctx;
  c.r3.u64 = strm;
  ++tt::t_off;
  __imp__sub_823F7FB8(c, base);
  --tt::t_off;
}

}  // namespace

void Check(PPCContext& ctx, uint8_t* base, uint32_t strm, bool fresh, const uint8_t* in, uint32_t used,
           const uint8_t* out, uint32_t made) {
  static std::atomic<uint64_t> calls{0}, bytes{0}, streams{0}, differ{0};
  std::lock_guard lock(g_mutex);
  Shadow& s = g_shadows[strm];
  if (!s.strm) {
    s.strm = Alloc(64);
    s.state = Alloc(kState);
    s.window = Alloc(kWindow);
    s.in = Alloc(kChunk);
    s.out = Alloc(kChunk);
  }
  if (fresh) {
    Fresh(ctx, base, s.strm, s.state, s.window);
    s.pending.clear();
    s.broken = false;
    ++streams;
  }
  if (s.broken) return;
  s.pending.insert(s.pending.end(), in, in + used);
  const tt::Mode mode(ctx);
  uint32_t left = made, at = 0;
  std::string why;
  while (left) {
    const uint32_t want = std::min(left, kChunk), give = uint32_t(std::min<size_t>(s.pending.size(), kChunk));
    uint8_t* const gi = ::banjo::hot::Raw(base, s.in);
    for (uint32_t k = 0; k < give; ++k) gi[k] = s.pending[k];
    tt::StW(base, s.strm, s.in);
    tt::StW(base, s.strm + 4, give);
    tt::StW(base, s.strm + 12, s.out);
    tt::StW(base, s.strm + 16, want);
    PPCContext c = ctx;
    c.r3.u64 = s.strm;
    c.r4.u64 = 2;
    ++tt::t_off;
    __imp__sub_823F8240(c, base);
    --tt::t_off;
    const uint32_t took = give - tt::LdW(base, s.strm + 4), got = want - tt::LdW(base, s.strm + 16);
    s.pending.erase(s.pending.begin(), s.pending.begin() + took);
    if (std::memcmp(::banjo::hot::Raw(base, s.out), out + at, got) != 0) {
      why = fmt::format("decoded bytes differ within {} at {}", got, at);
      break;
    }
    if (!got && !took) {
      why = fmt::format("the game's inflate stopped (returned {}) with {} bytes to go", c.r3.s32, left);
      break;
    }
    at += got;
    left -= got;
  }
  mode.Put(ctx);
  if (!why.empty()) {
    s.broken = true;
    if (differ.fetch_add(1) < 16) REXLOG_ERROR("[natives] DIFFERENCE inflate (stream {:08X}): {}", strm, why);
  }
  bytes += made;
  const uint64_t n = ++calls;
  if ((n & (n - 1)) == 0 || n % 20000 == 0)
    REXLOG_INFO("[natives] check sub_823F8240 (inflate): {} calls of {} streams, {} MB decoded, {} streams differ", n,
                streams.load(), bytes.load() >> 20, differ.load());
}

}  // namespace tt_inflate

// ---------------------------------------------------------------------------------------------------------------------
// The self-test.
namespace {

using tt::Be32;
using tt::LdW;
using tt::StW;

struct Rng {
  uint64_t s = 0x9E3779B97F4A7C15ull;
  uint32_t U() {
    s ^= s << 13;
    s ^= s >> 7;
    s ^= s << 17;
    return uint32_t(s >> 16);
  }
  uint32_t Below(uint32_t n) { return n ? U() % n : 0; }
  bool One(uint32_t in) { return Below(in) == 0; }
  float F(float lo, float hi) { return lo + (hi - lo) * (float(U() & 0xFFFFFF) / float(0x1000000)); }
  uint32_t Bits() {  // a single: mostly plain, some special
    switch (Below(24)) {
      case 0: return 0x80000000u;
      case 1: return 0u;
      case 2: return U() & 0x807FFFFFu;  // a denormal
      case 3: return std::bit_cast<uint32_t>(F(-1e30f, 1e30f));
      case 4: return 0x3F800000u;
      default: return std::bit_cast<uint32_t>(F(-4.0f, 4.0f));
    }
  }
};

constexpr uint32_t kData = 0x00100000u, kStack = 0x00010000u;

struct Env {
  uint8_t* base;
  uint32_t data;   // kData bytes
  uint32_t stack;  // kStack bytes below the test's r1, 4 KB above it
  uint32_t sp;
  Rng rng;
  uint8_t* P(uint32_t a) const { return ::banjo::hot::Raw(base, a); }
  void Noise(uint32_t a, uint32_t n) {
    uint8_t* p = P(a);
    for (uint32_t k = 0; k + 4 <= n; k += 4) {
      const uint32_t v = rng.U();
      std::memcpy(p + k, &v, 4);
    }
  }
  void Floats(uint32_t a, uint32_t n) {
    for (uint32_t k = 0; k < n; ++k) Be32(P(a + 4 * k), rng.Bits());
  }
  void Plain(uint32_t a, uint32_t n, float lim) {
    for (uint32_t k = 0; k < n; ++k) Be32(P(a + 4 * k), std::bit_cast<uint32_t>(rng.F(-lim, lim)));
  }
};

struct Test {
  const char* name;
  uint32_t address;
  tt::Original original;
  tt::Plain native;
  void (*make)(Env& e, PPCContext& c);  // fills the inputs
  uint32_t touched;                     // bytes of e.data the test uses (compared)
  bool frame;                           // the native writes the original's stack words too: the stack is compared
  std::string (*regs)(const PPCContext& game, const PPCContext& mine);
  uint32_t divide;                      // N / divide calls
};

std::string R3(const PPCContext& g, const PPCContext& m) {
  return g.r3.u64 == m.r3.u64 ? "" : fmt::format(" r3 game {:016X} native {:016X}", g.r3.u64, m.r3.u64);
}
std::string R4to10(const PPCContext& g, const PPCContext& m) {
  std::string s = R3(g, m);
  const uint64_t a[] = {g.r4.u64, g.r5.u64, g.r6.u64, g.r7.u64, g.r8.u64, g.r9.u64, g.r10.u64};
  const uint64_t b[] = {m.r4.u64, m.r5.u64, m.r6.u64, m.r7.u64, m.r8.u64, m.r9.u64, m.r10.u64};
  for (int k = 0; k < 7; ++k)
    if (a[k] != b[k]) s += fmt::format(" r{} game {:016X} native {:016X}", k + 4, a[k], b[k]);
  return s;
}
std::string F1(const PPCContext& g, const PPCContext& m) {
  return std::bit_cast<uint64_t>(g.f1.f64) == std::bit_cast<uint64_t>(m.f1.f64)
             ? ""
             : fmt::format(" f1 game {} native {}", g.f1.f64, m.f1.f64);
}
std::string None(const PPCContext&, const PPCContext&) { return ""; }

uint32_t Size(Rng& r) {
  switch (r.Below(5)) {
    case 0: return r.Below(16);
    case 1: return r.Below(64);
    case 2: return r.Below(300);
    case 3: return r.Below(2048);
    default: return r.Below(9000);
  }
}
void MakeCopy(Env& e, PPCContext& c, bool overlap) {
  const uint32_t n = Size(e.rng);
  e.Noise(e.data, 0x8000);
  c.r3.u64 = e.data + 0x1000 + e.rng.Below(300);
  c.r4.u64 = overlap && e.rng.One(3) ? c.r3.u32 + e.rng.Below(400) - 200 : e.data + 0x4000 + e.rng.Below(300);
  c.r5.u64 = n;
}
void MakeFill(Env& e, PPCContext& c) {
  e.Noise(e.data, 0x8000);
  c.r3.u64 = e.data + 0x1000 + e.rng.Below(300);
  c.r4.u64 = e.rng.One(2) ? 0 : e.rng.U();
  c.r5.u64 = Size(e.rng);
}
void MakeStrings(Env& e, PPCContext& c) {
  static const char kSet[] = "aAbBzZ@[`{_09.";
  const uint32_t a = e.data + e.rng.Below(64), b = e.data + 0x1000 + e.rng.Below(64), n = e.rng.Below(40);
  for (uint32_t k = 0; k < n; ++k) {
    const uint8_t ch = e.rng.One(40) ? uint8_t(e.rng.U() | 1) : uint8_t(kSet[e.rng.Below(sizeof(kSet) - 1)]);
    *e.P(a + k) = ch;
    *e.P(b + k) = e.rng.One(3) && ch >= 'A' ? uint8_t(ch ^ 0x20) : ch;
  }
  *e.P(a + n) = 0;
  *e.P(b + (e.rng.One(3) ? e.rng.Below(n + 1) : n)) = 0;
  *e.P(b + n) = 0;
  if (n && e.rng.One(3)) *e.P(b + e.rng.Below(n)) = uint8_t(e.rng.U() | 1);
  c.r3.u64 = a;
  c.r4.u64 = b;
}
void MakeSearch(Env& e, PPCContext& c) {
  const uint32_t a = e.data + e.rng.Below(64), b = e.data + 0x1000 + e.rng.Below(64);
  const uint32_t n = e.rng.Below(120), m = e.rng.Below(6);
  for (uint32_t k = 0; k < n; ++k) *e.P(a + k) = e.rng.One(30) ? uint8_t(e.rng.U() | 0x80) : uint8_t('a' + e.rng.Below(3));
  *e.P(a + n) = 0;
  for (uint32_t k = 0; k < m; ++k) *e.P(b + k) = n && e.rng.One(6) ? *e.P(a + e.rng.Below(n)) : uint8_t('a' + e.rng.Below(3));
  *e.P(b + m) = 0;
  c.r3.u64 = a;
  c.r4.u64 = b;
}
void MakeConstants(Env& e, PPCContext& c) {
  e.Noise(e.data, 0x4000);
  c.r3.u64 = e.data + 16 * e.rng.Below(16);  // the device: constants at +1920 .. +10112
  c.r4.u64 = e.rng.Below(256);
  c.r5.u64 = e.data + 0x3000 + e.rng.Below(64);
  c.r6.u64 = e.rng.Below(std::min(256 - c.r4.u32, 40u) + 1);
}
void MakeFlush(Env& e, PPCContext& c) {
  e.Noise(e.data, 0x2000);
  const uint32_t writer = e.data + 4 * e.rng.Below(16), buffer = e.data + 0x400 + 4 * e.rng.Below(64);
  StW(e.base, writer, buffer);
  StW(e.base, writer + 4, buffer + (e.rng.One(8) ? 4 * e.rng.Below(300) : 4096));
  c.r3.u64 = writer;
  uint64_t bits = 0;
  for (uint32_t k = 0, n = 1 + e.rng.Below(5); k < n; ++k) {
    const uint32_t at = e.rng.Below(64), len = 1 + e.rng.Below(e.rng.One(4) ? 64 : 8);
    for (uint32_t j = at; j < std::min(at + len, 64u); ++j) bits |= 1ull << (63 - j);
  }
  c.r4.u64 = bits;
  c.r5.u64 = 0x2000 + e.rng.Below(0x400);
  c.r6.u64 = e.data + 0x1C00 + 4 * e.rng.Below(16);
}
void MakeAngle(Env& e, PPCContext& c) {
  switch (e.rng.Below(6)) {
    case 0: c.f1.f64 = e.rng.F(-1e-3f, 1e-3f); break;
    case 1: c.f1.f64 = e.rng.F(-1e5f, 1e5f); break;
    case 2: c.f1.f64 = std::bit_cast<float>(e.rng.U() & 0x80FFFFFFu); break;  // tiny, denormal, 0
    default: c.f1.f64 = e.rng.F(-7.0f, 7.0f); break;
  }
}
void Matrix(Env& e, uint32_t a) {
  e.Floats(a, 16);
  static constexpr uint32_t kJunk[] = {0xFFC00001u, 0x7FC00001u, 0x7F800001u, 0x7F800000u, 0u, 0x3F800000u};
  for (uint32_t r = 0; r < 4; ++r)
    if (!e.rng.One(3)) Be32(e.P(a + 16 * r + 12), kJunk[e.rng.Below(6)]);  // the word this engine leaves anything in
}
void MakeProduct(Env& e, PPCContext& c) {
  const uint32_t m[3] = {e.data, e.data + 0x100, e.data + 0x200};
  for (uint32_t a : m) Matrix(e, a);
  c.r3.u64 = m[0] + e.rng.Below(e.rng.One(4) ? 16 : 1);
  c.r4.u64 = e.rng.One(5) ? c.r3.u32 : m[1];
  c.r5.u64 = e.rng.One(5) ? c.r3.u32 : m[2];
}
void MakeProductInPlace(Env& e, PPCContext& c) {
  MakeProduct(e, c);
}
template <uint32_t kCh>
void MakeDeinterleave(Env& e, PPCContext& c) {
  const uint32_t obj = e.data, in = e.data + 0x1000 + 4 * e.rng.Below(8), out = e.data + 0x8000 + 4 * e.rng.Below(8);
  e.Noise(e.data, 64);
  e.Floats(in, 256 * kCh + 64);
  e.Noise(out, 1024 * kCh + 64);
  const uint32_t have = 1 + e.rng.Below(256), done = e.rng.Below(have), space = 1 + e.rng.Below(256), filled = e.rng.Below(space);
  StW(e.base, obj, in);
  StW(e.base, obj + 4, have);
  StW(e.base, obj + 8, done);
  *e.P(obj + 13) = uint8_t(kCh);
  StW(e.base, obj + 20, out);
  StW(e.base, obj + 24, space);
  StW(e.base, obj + 28, filled);
  StW(e.base, obj + 36, e.rng.Bits());
  StW(e.base, obj + 40, e.rng.One(3) ? LdW(e.base, obj + 36) : e.rng.Bits());
  c.r3.u64 = obj;
}
uint32_t Buffer(Env& e, uint32_t at, uint32_t samples, uint32_t capacity, uint32_t channels) {
  static constexpr uint32_t kRate[] = {48000, 48000, 48000, 24000, 12000};
  e.Noise(at, 32);
  *e.P(at + 13) = uint8_t(capacity);
  StW(e.base, at + 16, 48000);
  *e.P(at + 21) = uint8_t(channels);
  StW(e.base, at + 24, kRate[e.rng.Below(5)]);
  StW(e.base, at + 28, samples);
  return at;
}
void MakeFormat(Env& e, PPCContext& c) {
  e.Noise(e.data, 0x3000);
  const uint32_t buf = Buffer(e, e.data, e.data + 0x1000, 1 + e.rng.Below(6), e.rng.Below(7)), fmt = e.data + 0x40;
  static constexpr uint32_t kRate[] = {48000, 48000, 24000, 8000, 16000, 44100};
  *e.P(fmt + 1) = uint8_t(e.rng.Below(8));
  StW(e.base, fmt + 4, kRate[e.rng.Below(6)]);
  *e.P(buf + 12 + 1) = uint8_t(1 + e.rng.Below(6));
  c.r3.u64 = buf;
  c.r4.u64 = e.rng.One(4) ? 0 : fmt;
  c.r5.u64 = e.rng.Below(4);
}
void MakeRouter(Env& e, PPCContext& c) {
  const uint32_t src = e.data + 0x100, dst = e.data + 0x200, router = e.data, entries = e.data + 0x300;
  e.Noise(e.data, 0x400);
  e.Floats(e.data + 0x1000, 6 * 256);
  e.Floats(e.data + 0x4000, 6 * 256);
  Buffer(e, src, e.data + 0x1000, 6, 1 + e.rng.Below(6));
  Buffer(e, dst, e.data + 0x4000, 6, 1 + e.rng.Below(6));
  StW(e.base, dst + 24, 48000);
  const uint32_t n = e.rng.One(5) ? 0 : 1 + e.rng.Below(8);
  *e.P(router + 16) = uint8_t(n);
  StW(e.base, router + 20, entries);
  *e.P(router + 25) = uint8_t(1 + e.rng.Below(6));
  *e.P(router + 26) = uint8_t(e.rng.Below(3));
  for (uint32_t k = 0; k < n; ++k) {
    *e.P(entries + 12 * k) = uint8_t(e.rng.Below(7));
    *e.P(entries + 12 * k + 1) = uint8_t(e.rng.Below(7));
    StW(e.base, entries + 12 * k + 4, e.rng.One(4) ? 0 : std::bit_cast<uint32_t>(e.rng.F(0, 1.5f)));
    StW(e.base, entries + 12 * k + 8, e.rng.One(4) ? 0 : std::bit_cast<uint32_t>(e.rng.F(0, 1.5f)));
  }
  c.r3.u64 = router;
  c.r4.u64 = src + 8;
  c.r5.u64 = dst + 8;
}
// A room as the game's own setup could leave it, with random taps, gains and fades; kept from call to call so its lines
// fill and its indices move (a new one now and then).
void MakeRoom(Env& e, PPCContext& c) {
  static uint32_t calls = 0;
  const uint32_t room = e.data, in = e.data + 0x4C000, out = e.data + 0x4D000, ptrs = e.data + 0x4FE00;
  auto word = [&](uint32_t off, uint32_t v) { StW(e.base, room + off, v); };
  auto real = [&](uint32_t off, float v) { StW(e.base, room + off, std::bit_cast<uint32_t>(v)); };
  if (calls++ % 40 == 0) {
    std::memset(e.P(room), 0, ttrv::kRoom);
    real(92, e.rng.F(0, 1));
    real(96, e.rng.F(0, 1));
    word(100, e.rng.One(4) ? 1 + e.rng.Below(2) : 0);
    for (uint32_t o : {104u, 65672u, 307600u, 308656u}) {
      const uint32_t mask = o > 300000 ? 255 : 16383;
      real(o + 4, e.rng.One(2) ? 0.0f : e.rng.F(0, 1));
      word(o + 8, e.rng.Below(mask + 1));
      word(o + 12, e.rng.One(2) ? LdW(e.base, room + o + 8) : e.rng.Below(mask + 1));
      word(o + 16, e.rng.One(2) ? LdW(e.base, room + o + 8) : e.rng.Below(mask + 1));
      word(o + 24, mask == 255 ? 0 : 256 * e.rng.Below(64));
    }
    for (uint32_t o : {131240u, 131272u}) real(o + 24, e.rng.F(0, 1)), real(o + 28, e.rng.F(0, 1));
    for (uint32_t o : {131304u, 131308u, 149424u, 149428u}) real(o, e.rng.F(-1, 1));
    for (uint32_t o : {131312u, 149432u, 133940u, 152060u}) {
      const uint32_t n = o == 131312u || o == 149432u ? 512 : 2048;
      for (uint32_t k : {0u, 12u, 24u}) word(o + k, e.rng.Below(n)), real(o + k + 4, e.rng.F(-1, 1));
      word(o + 36, 256 * e.rng.Below(n / 256));
    }
    auto allpass = [&](uint32_t o, uint32_t n, bool any) {
      word(o, e.rng.One(6) ? e.rng.Below(8) : e.rng.Below(n));
      real(o + 4, e.rng.F(-0.7f, 0.7f));
      real(o + 8, e.rng.F(-0.7f, 0.7f));
      word(o + 16, any ? e.rng.Below(n) : n <= 256 ? 0 : 256 * e.rng.Below(n / 256));
    };
    for (uint32_t o : {133404u, 151524u}) allpass(o, 128, false);
    for (uint32_t o : {142176u, 160296u}) allpass(o, 256, false);
    for (uint32_t o : {143224u, 161344u, 299312u, 301384u, 303456u, 305528u}) allpass(o, 512, false);
    for (uint32_t o : {167544u, 169616u, 188212u, 190284u}) allpass(o, 512, true);
    for (uint32_t o : {208880u, 225316u, 254096u, 270532u}) allpass(o, 2048, true);
    for (uint32_t o : {233532u, 278748u}) allpass(o, 1024, true);
    for (uint32_t o : {217096u, 262312u}) {
      word(o, e.rng.Below(2048));
      for (uint32_t k : {4u, 8u, 12u}) real(o + k, e.rng.F(-0.7f, 0.7f));
      word(o + 20, e.rng.Below(2048));
    }
    for (uint32_t o : {145296u, 163416u, 171772u, 192440u, 237652u, 282868u}) {
      const uint32_t n = o == 145296u || o == 163416u ? 1024 : 4096;
      for (uint32_t k : {0u, 12u}) word(o + k, e.rng.One(5) ? e.rng.Below(300) : e.rng.Below(n)), real(o + k + 4, e.rng.F(-0.6f, 0.6f));
      word(o + 24, n == 1024 ? 256 * e.rng.Below(4) : e.rng.Below(n));
    }
    for (uint32_t o : {171688u, 188188u, 192356u, 208856u}) word(o, e.rng.Below(4)), real(o + 4, e.rng.F(-0.6f, 0.6f));
    for (uint32_t o : {171712u, 192380u}) {
      word(o, e.rng.Below(4));
      for (uint32_t k : {4u, 8u, 12u}) real(o + k, e.rng.F(-0.6f, 0.6f));
    }
    for (uint32_t o : {171744u, 192412u, 254068u, 299284u}) {
      word(o, e.rng.Below(4));
      for (uint32_t k : {8u, 12u}) real(o + k, e.rng.F(-0.6f, 0.6f));
    }
  }
  e.Plain(in, 2 * 264, e.rng.One(8) ? 1e-30f : 1.0f);
  if (e.rng.One(6)) std::memset(e.P(in), 0, 2 * 1056);
  StW(e.base, ptrs, in);
  StW(e.base, ptrs + 4, in + 1056);
  for (uint32_t k = 0; k < 5; ++k) StW(e.base, ptrs + 16 + 4 * k, out + 1024 * k);
  c.r3.u64 = room;
  c.r4.u64 = ptrs;
  c.r5.u64 = ptrs + 16;
  c.r6.u64 = 256;
}

// A PCM source in the middle of a sound: the game's rates and odd ones, its 256 samples a pass and others (the general
// kernel's cases too, which the native declines), a gain that stands or ramps.
template <uint32_t kCh>
void MakePcm(Env& e, PPCContext& c) {
  const uint32_t st = e.data, pcm = e.data + 0x1000 + 2 * e.rng.Below(8), out = e.data + 0x9000;
  e.Noise(e.data, 0x100);
  e.Noise(e.data + 0x1000, 0x7000);
  e.Noise(out, 0x1000);
  const uint32_t frames = 300 + e.rng.Below(5000), fpos = e.rng.One(6) ? 0 : e.rng.Below(frames);
  const uint32_t samples = e.rng.One(6) ? 8 * (1 + e.rng.Below(32)) : 256;
  const uint32_t opos = e.rng.One(3) ? (e.rng.One(5) ? e.rng.Below(samples) : 8 * e.rng.Below(samples / 8)) : 0;
  const float steps[] = {1.0f, 0.5f, 0.91875f, 2.0f, 0.459375f, 0.6666667f, e.rng.F(0, 4), e.rng.F(0.9f, 1.1f)};
  const auto gain = [&] { return e.rng.One(6) ? (e.rng.One(3) ? 1e-39f : 0.0f) : e.rng.F(-0.2f, 1.5f); };
  const float g0 = gain();
  StW(e.base, st, pcm);
  StW(e.base, st + 4, frames);
  StW(e.base, st + 8, fpos);
  *e.P(st + 13) = uint8_t(kCh);
  StW(e.base, st + 20, out);
  StW(e.base, st + 24, samples);
  StW(e.base, st + 28, opos);
  StW(e.base, st + 36, std::bit_cast<uint32_t>(g0));
  StW(e.base, st + 40, std::bit_cast<uint32_t>(e.rng.One(2) ? g0 : gain()));
  StW(e.base, st + 44, std::bit_cast<uint32_t>(steps[e.rng.Below(8)]));
  StW(e.base, st + 48, std::bit_cast<uint32_t>(e.rng.One(4) ? 0.0f : e.rng.F(0, 1)));
  c.r3.u64 = st;
}
std::string R3F1(const PPCContext& g, const PPCContext& m) { return R3(g, m) + F1(g, m); }

struct RouterCalls {
#define TT_CALL(NAME)                                                                                    \
  template <class S>                                                                                     \
  static void NAME(PPCContext& __restrict ctx, uint8_t* base, S&) {                                      \
    ::NAME(ctx, base);                                                                                   \
  }
  TT_CALL(__imp__KeRaiseIrqlToDpcLevel)
  TT_CALL(__imp__KeAcquireSpinLockAtRaisedIrql)
  TT_CALL(__imp__KeReleaseSpinLockFromRaisedIrql)
  TT_CALL(__imp__KfLowerIrql)
#undef TT_CALL
};

#define TT_NATIVE(ID)                           \
  [](PPCContext& c, uint8_t* b) -> bool {       \
    ::banjo::hot::Fast s;                       \
    return n_##ID::Native(c, b, s);             \
  }
#define TT_TEST(ID, NAME, MAKE, BYTES, FRAME, REGS, DIV) \
  {NAME, 0x##ID##u, &__imp__sub_##ID, TT_NATIVE(ID), MAKE, BYTES, FRAME, REGS, DIV}

const Test kTests[] = {
    TT_TEST(824382D0, "memcpy", [](Env& e, PPCContext& c) { MakeCopy(e, c, true); }, 0x8000, true, R3, 1),
    TT_TEST(824340A0, "memset", MakeFill, 0x8000, true, R3, 1),
    TT_TEST(824386F0, "small copy", [](Env& e, PPCContext& c) { MakeCopy(e, c, true); }, 0x8000, true, R4to10, 1),
    TT_TEST(8256AA58, "XMemSet", MakeFill, 0x8000, true, R3, 1),
    TT_TEST(8256C840, "XMemCpy", [](Env& e, PPCContext& c) { MakeCopy(e, c, false); }, 0x8000, true, R3, 1),
    TT_TEST(82434140, "memmove", [](Env& e, PPCContext& c) { MakeCopy(e, c, true); }, 0x8000, true, R3, 1),
    TT_TEST(82437C10, "_stricmp", MakeStrings, 0x2000, true, R3, 1),
    TT_TEST(82436300, "strstr", MakeSearch, 0x2000, true, R3, 1),
    TT_TEST(82357E08, "vertex constants", MakeConstants, 0x4000, true, R3, 1),
    TT_TEST(82357F50, "pixel constants", MakeConstants, 0x4000, true, R3, 1),
    TT_TEST(82363B38, "state flush", MakeFlush, 0x2000, true, R3, 1),
    TT_TEST(823659D8, "sine", MakeAngle, 0x10, true, F1, 1),
    TT_TEST(820DECA8, "matrix product", MakeProduct, 0x400, true, None, 1),
    TT_TEST(820C3AD8, "matrix product in place", MakeProductInPlace, 0x400, true, R3, 1),
    TT_TEST(8247BB40, "deinterleave 1", MakeDeinterleave<1>, 0xC000, true, R3, 1),
    TT_TEST(8247BC50, "deinterleave 2", MakeDeinterleave<2>, 0xC000, true, R3, 1),
    TT_TEST(8247BD70, "deinterleave 4", MakeDeinterleave<4>, 0xC000, true, R3, 1),
    TT_TEST(8247BEA8, "deinterleave 6", MakeDeinterleave<6>, 0xC000, true, R3, 1),
    TT_TEST(8246A0E8, "buffer format", MakeFormat, 0x3000, false, R3, 1),
    {"router", 0x824696F8u, &__imp__sub_824696F8,
     [](PPCContext& c, uint8_t* b) -> bool {
       ::banjo::hot::Fast s;
       return n_824696F8::Native<RouterCalls>(c, b, s);
     },
     MakeRouter, 0x8000, false, R3, 4},
    TT_TEST(82467370, "reverb", MakeRoom, 0x50000, false, None, 10),
    TT_TEST(824801B8, "PCM source, mono", MakePcm<1>, 0xA000, false, R3F1, 1),
    TT_TEST(82480298, "PCM source, stereo", MakePcm<2>, 0xA000, false, R3F1, 1),
};

void RunTest(const Test& t, Env& e, const PPCContext& start, uint32_t calls) {
  const uint32_t above = 0x1000;
  const std::vector<tt::Span> spans = {{e.data, t.touched}, {e.sp, above}};
  uint32_t differ = 0, declined = 0, acted = 0;
  for (uint32_t n = 0; n < calls; ++n) {
    PPCContext in = start;
    in.r1.u64 = e.sp;
    t.make(e, in);
    if (t.frame) e.Noise(e.sp - 512, 512);
    const std::vector<uint8_t> before = tt::Save(e.base, spans);
    const std::vector<tt::Span> near_stack = {{e.sp - 512, 512}};
    const std::vector<uint8_t> stack_before = tt::Save(e.base, near_stack);
    const tt::Mode mode(in);
    PPCContext game = in;
    ++tt::t_off;
    rex::ppc::CallGuest(t.original, game, e.base);
    --tt::t_off;
    const std::vector<uint8_t> after = tt::Save(e.base, spans);
    const std::vector<uint8_t> stack_after = tt::Save(e.base, near_stack);
    // The game's code did something: it changed memory, or r3 or f1 (a test whose calls do nothing would prove nothing).
    acted += after != before || game.r3.u64 != in.r3.u64 ||
             std::bit_cast<uint64_t>(game.f1.f64) != std::bit_cast<uint64_t>(in.f1.f64);
    tt::Restore(e.base, spans, before);
    tt::Restore(e.base, near_stack, stack_before);
    PPCContext mine = in;
    mode.Put(mine);
    const bool answered = t.native(mine, e.base);
    if (!answered) {
      ++declined;
      // It must not have written anything.
      const std::string wrote = tt::Differs(spans, before, tt::Save(e.base, spans));
      if (!wrote.empty() && differ++ < 8) REXLOG_ERROR("[natives] self-test {}: declined but wrote: {}", t.name, wrote);
    } else {
      std::string why = tt::Differs(spans, after, tt::Save(e.base, spans));
      if (t.frame) {
        const std::string s = tt::Differs(near_stack, stack_after, tt::Save(e.base, near_stack));
        if (!s.empty()) why += " stack: " + s;
      }
      why += t.regs(game, mine);
      if (game.r1.u64 != mine.r1.u64) why += " r1";
      if (!why.empty() && differ++ < 8)
        REXLOG_ERROR("[natives] self-test DIFFERENCE {} (sub_{:08X}) call {}: {} (r3 {:08X} r4 {:08X} r5 {:08X} r6 {:08X})",
                     t.name, t.address, n, why, in.r3.u32, in.r4.u32, in.r5.u32, in.r6.u32);
    }
    tt::Restore(e.base, spans, after);  // (the room goes on from the game's own state)
    mode.Put(mine);
  }
  REXLOG_INFO("[natives] self-test {} (sub_{:08X}): {} calls ({} changed something), {} differ, {} declined", t.name,
              t.address, calls, acted, differ, declined);
}

// inflate: random data of several kinds, deflated raw at every level, read back as the game's archive reader does (4 KB of
// input at a time, the reader's buffer of any size, the rest of the input dropped and read again), by the native and by
// the game's own code.
void TestInflate(Env& e, const PPCContext& start, uint32_t streams) {
  uint32_t differ = 0, declined = 0, refused = 0;
  uint64_t bytes = 0;
  const uint32_t strm = e.data, state = e.data + 0x100, window = e.data + 0x2000, in = e.data + 0xB000, out = e.data + 0x10000;
  for (uint32_t n = 0; n < streams; ++n) {
    std::vector<uint8_t> data(1 + e.rng.Below(e.rng.One(4) ? 400000 : 30000));
    const uint32_t kind = e.rng.Below(4);
    for (size_t k = 0; k < data.size(); ++k)
      data[k] = kind == 0   ? uint8_t(e.rng.U())
                : kind == 1 ? uint8_t("table tennis "[k % 13] ^ (e.rng.One(20) ? 1 : 0))
                : kind == 2 ? uint8_t(k >> 6)
                            : (k > 300 && !e.rng.One(9) ? data[k - 1 - e.rng.Below(300)] : uint8_t(e.rng.Below(64)));
    std::vector<uint8_t> packed(data.size() + data.size() / 8 + 1024);
    const int level = int(e.rng.Below(10)), strategy = int(e.rng.Below(5));
#if defined(__SWITCH__)
    z_stream z{};
    deflateInit2(&z, level, Z_DEFLATED, -15, 9, strategy);
#else
    mz_stream z{};
    mz_deflateInit2(&z, level, MZ_DEFLATED, -15, 9, strategy);
#endif
    z.next_in = data.data();
    z.avail_in = uint32_t(data.size());
    z.next_out = packed.data();
    z.avail_out = uint32_t(packed.size());
#if defined(__SWITCH__)
    deflate(&z, Z_FINISH);
    packed.resize(z.total_out);
    deflateEnd(&z);
#else
    mz_deflate(&z, MZ_FINISH);
    packed.resize(z.total_out);
    mz_deflateEnd(&z);
#endif
    for (int pass = 0; pass < 2; ++pass) {  // 0: the native, 1: the game's own code
      tt_inflate::Fresh(const_cast<PPCContext&>(start), e.base, strm, state, pass ? window : 0);
      size_t file = 0, made = 0;
      bool ok = true, stopped = false;
      while (made < data.size() && ok && !stopped) {
        const uint32_t want = uint32_t(std::min<size_t>(1 + e.rng.Below(e.rng.One(3) ? 60000 : 3000), data.size() - made));
        StW(e.base, strm + 12, out);
        StW(e.base, strm + 16, want);
        StW(e.base, strm, 0);
        StW(e.base, strm + 4, 0);
        while (LdW(e.base, strm + 16)) {
          if (!LdW(e.base, strm + 4)) {
            const uint32_t give = uint32_t(std::min<size_t>(4096, packed.size() - file));
            std::memcpy(e.P(in), packed.data() + file, give);
            file += give;
            StW(e.base, strm, in);
            StW(e.base, strm + 4, give);
          }
          PPCContext c = start;
          c.r1.u64 = e.sp;
          c.r3.u64 = strm;
          c.r4.u64 = 2;
          if (pass == 0) {
            ::banjo::hot::Fast s;
            if (!n_823F8240::Native(c, e.base, s)) {
              ++declined;
              ok = false;
              break;
            }
          } else {
            ++tt::t_off;
            __imp__sub_823F8240(c, e.base);
            --tt::t_off;
          }
          if (c.r3.s32 == 1) {
            stopped = true;
            break;
          }
          if (c.r3.s32 < 0) {
            ok = false;
            // zlib 1.2.1 refuses a block without any distance code (1.2.2 and later read it); zlib's own deflate always
            // sends one, miniz's does not. Not the native's: told apart by the message.
            const uint32_t msg = LdW(e.base, strm + 24);
            const char* const text = pass == 1 && msg ? reinterpret_cast<const char*>(e.P(msg)) : "";
            if (std::strcmp(text, "invalid distances set") == 0) {
              ++refused;
              break;
            }
            if (differ++ < 8)
              REXLOG_ERROR("[natives] self-test DIFFERENCE inflate stream {} pass {}: returned {} ({}) at {} of {}", n,
                           pass, c.r3.s32, text, made, data.size());
            break;
          }
        }
        const uint32_t got = want - LdW(e.base, strm + 16);
        if (ok && std::memcmp(e.P(out), data.data() + made, got) != 0) {
          ok = false;
          if (differ++ < 8)
            REXLOG_ERROR("[natives] self-test DIFFERENCE inflate stream {} pass {}: wrong bytes at {} of {}", n, pass, made,
                         data.size());
        }
        made += got;
        file -= LdW(e.base, strm + 4);  // the reader drops what is left and reads it again
      }
      if (ok && made != data.size() && differ++ < 8)
        REXLOG_ERROR("[natives] self-test DIFFERENCE inflate stream {} pass {}: {} of {} bytes", n, pass, made, data.size());
      if (pass == 0) bytes += made;
    }
  }
  REXLOG_INFO("[natives] self-test inflate (sub_823F8240): {} streams, {} MB, {} differ, {} declined ({} of the streams "
              "are ones zlib 1.2.1 refuses: no distance code)", streams, bytes >> 20, differ, declined, refused);
}

}  // namespace

namespace tt {

void SelfTestTick(PPCContext& ctx, uint8_t* base) {
  static const int32_t calls = REXCVAR_GET(tabletennis_hand_selftest);
  if (calls <= 0 || t_in_test) [[likely]] return;
  // Once, after the game's own start-up (its static constructors make the matrix masks): the 20,000th fill.
  static std::atomic<uint32_t> ticks{0};
  if (ticks.fetch_add(1) != 20000) return;
  t_in_test = true;
  const Mode mode(ctx);
  auto* const memory = rex::system::kernel_state()->memory();
  Env e{base, memory->SystemHeapAlloc(kData, 0x1000), memory->SystemHeapAlloc(kStack + 0x2000, 0x1000), 0, {}};
  if (!e.data || !e.stack) {
    REXLOG_ERROR("[natives] self-test: no guest memory");
    return;
  }
  e.sp = e.stack + kStack;
  std::memset(e.P(e.data), 0, kData);
  std::memset(e.P(e.stack), 0, kStack + 0x2000);
  REXLOG_INFO("[natives] self-test: {} random calls of each native against the game's own code", calls);
  for (const Test& t : kTests) RunTest(t, e, ctx, std::max(1u, uint32_t(calls) / t.divide));
  TestInflate(e, ctx, std::max(1, calls / 100));
  REXLOG_INFO("[natives] self-test: done");
  mode.Put(ctx);
  t_in_test = false;
}

}  // namespace tt

}  // namespace banjo::hand

#endif  // _WIN32 || TT_HAND_CHECK
