// fc4-nx (2026-12-22): the job system's workers with nothing to do.
//
// The game has six workers, two a core, each with a few fibers. A worker's loop (83ADD850) and the fiber it runs while a job of
// its own waits (83ADCE40) look for a job and ask the waiting fibers' conditions, over and over: the loop 100 times before it
// sleeps, the fiber for ever; with every fiber waiting, 83AD1488 asks for ever. On the 360 each worker had a hardware thread
// to itself. Here every core is full: a look that finds nothing takes the core from a thread with work. Counted in play, a
// frame: 314 jobs, 18,400 looks, 21,800 rounds of 83AD1488; about 8 of the job system's 10 ms (village, stock clocks).
//
// Here the three loops ask the same questions with a few loads (is a queue announced, is a condition true), for a few
// microseconds, then sleep. All that finds something is done by the game's own functions, in the game's order.
//
// The sleep is the game's own (83ACB6D0) with its own word and event, so every waker of the game still works:
//   worker + 0x120: 1 awake, 0 asleep, 2 a job was pushed. A push links the job, then writes 2, and sets the event if it was 0.
//   A worker looks, then 1 -> 0 (not possible once a push wrote 2), waits, writes 1, and looks again before it may sleep.
// The game's exchanges have no order of their own on ARM; here each has (acquire and release, and a full fence).
//
// New: a worker with waiting fibers sleeps too. It writes its conditions into its slot, fence, asks them once more, waits. Who
// may have made one true (the end of a job: 83ADA078; a fiber that starts to wait: 83AD1488, the frame job's hand-over
// flags) does so, fence, reads the slots, and sets the event of a sleeper whose condition holds. One of the two sees the
// other. A time limit covers writers not known here; a condition not known here is asked every 50 us.
//
// A push wakes one sleeping worker, not all (fc4_job_idle 2): see Wake.
#include "native/fc4_native.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>

#include <rex/cvar.h>
#include <rex/kernel/guest_block_hook.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/util/object_table.h>
#include <rex/system/xevent.h>

REXCVAR_DEFINE_INT32(fc4_job_idle, 2, "FC4/Switch",
                     "A worker of the game's job system with nothing to do: 0 looks for work in a loop, as the game; 1 "
                     "sleeps until a push or a finished job wakes it; 2 also a push wakes one sleeping worker, not all")
    .range(0, 2)
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_INT32(fc4_job_spin_us, 4, "FC4/Switch",
                     "How long such a worker keeps looking before it sleeps, in microseconds")
    .range(0, 1000)
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_INT32(fc4_job_wait_priority, 0x3A, "FC4/Switch",
                     "The priority a worker sleeps at while a job of its own waits, so that it runs at once when the wait is "
                     "over (59, the game's, is time-sliced: up to 10 ms behind another thread). 0: unchanged")
    .range(0, 0x3B)
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(fc4_job_stats, false, "FC4/Switch", "Logs the job workers' sleeps and wake-ups every 10 s")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

#if defined(__SWITCH__)
extern "C" int RexSwitchCurrentThreadPriority(void);
extern "C" bool RexSwitchSetCurrentThreadPriorityOk(int priority);
#endif

REX_EXTERN(rexcrt_SwitchToFiber);
REX_EXTERN(__imp__sub_83ACB540);  // (workers, mask): wakes the workers
REX_EXTERN(__imp__sub_83ACF340);  // (worker): resumes a waiting fiber whose condition is true
REX_EXTERN(__imp__sub_83ACF270);  // (worker): deletes its fibers
REX_EXTERN(__imp__sub_83AD1488);  // (fiber, condition): waits
REX_EXTERN(__imp__sub_83ADA078);  // a job has ended: its group's count
REX_EXTERN(__imp__sub_83ADBEA0);  // (worker): takes a job
REX_EXTERN(__imp__sub_83ADCA50);  // (worker): takes a job and runs it
REX_EXTERN(__imp__sub_83ADCE40);  // the fiber that works while another waits
REX_EXTERN(__imp__sub_83ADD350);  // (worker): makes its fibers
REX_EXTERN(__imp__sub_83ADD850);  // the worker
REX_EXTERN(__imp__sub_83F45DC8);  // SetEvent

namespace fc4::jobs {

using namespace fc4::native;

namespace {

// A worker.
constexpr uint32_t kMask = 0x10C, kQuit = 0x118, kState = 0x120, kEvent = 0x124, kMain = 0x128,
                   kFibers = 0x12C, kCurrent = 0x130, kIdleCount = 0x138, kIdle = 0x13C, kWaitCount = 0x140, kWaiting = 0x144,
                   kQueueCount = 0xE0, kMailbox = 0xF0;
// A fiber: +0 the system's, +4 its number, +8 1 runs or 2 waits, +12 the worker, +16 condition, +24 its argument, +32 its caller.
constexpr uint32_t kFinishedJobs = 0x842BC3B8, kWorkerMasks = 0x842BCD7C, kConditionCaller = 0x824C7060;
constexpr uint32_t kGroupDone = 0x83ACB620, kFlagSet = 0x836D6448, kFlagClear = 0x824BF830;

int Level() {
  static const int level = ModeOf(0x83ADCE40) == Mode::kOriginal ? 0 : REXCVAR_GET(fc4_job_idle);
  return level;
}

// Other threads write what these read: every call is a load.
uint32_t Read32(uint8_t* base, uint32_t at) {
  return __builtin_bswap32(__atomic_load_n(At<uint32_t>(base, at), __ATOMIC_RELAXED));
}
uint8_t Read8(uint8_t* base, uint32_t at) { return __atomic_load_n(At<uint8_t>(base, at), __ATOMIC_RELAXED); }

uint32_t* State(uint8_t* base, uint32_t worker) { return At<uint32_t>(base, worker + kState); }
constexpr uint32_t kAsleep = 0, kAwake = __builtin_bswap32(1), kPushed = __builtin_bswap32(2);

void Fence() { std::atomic_thread_fence(std::memory_order_seq_cst); }

uint64_t Now() {  // nanoseconds
#if defined(__SWITCH__)
  uint64_t ticks;
  __asm__ __volatile__("mrs %0, cntpct_el0" : "=r"(ticks));
  return ticks * 625 / 12;  // 19.2 MHz
#else
  return uint64_t(std::chrono::steady_clock::now().time_since_epoch().count());
#endif
}

void Relax() {
#if defined(__aarch64__)
  __asm__ __volatile__("isb");
#endif
}

enum class Answer { kNo, kYes, kUnknown };

Answer Ask(uint8_t* base, uint32_t condition, uint32_t argument) {
  bool yes;
  switch (condition) {
    case kGroupDone: {  // jobs running + jobs not yet started
      const uint64_t group = __builtin_bswap64(__atomic_load_n(At<uint64_t>(base, argument), __ATOMIC_RELAXED));
      const uint32_t low = uint32_t(group);
      yes = uint32_t(group >> 48) + (low >> 17) - (low >> 2 & 0x7FFF) == 0;
      break;
    }
    case kFlagSet: yes = Read8(base, argument + 0x74) != 0; break;
    case kFlagClear: yes = Read8(base, argument + 0x74) == 0; break;
    default: return Answer::kUnknown;
  }
  return yes ? Answer::kYes : Answer::kNo;
}

constexpr uint32_t kMostConditions = 4;

// What a sleeping worker waits for, for the threads that may wake it. Written by the worker only, but for 'waiting' -> 0.
struct alignas(64) Slot {
  std::atomic<uint32_t> worker{0};
  std::atomic<uint32_t> waiting{0};
  std::atomic<uint32_t> count{0};
  struct {
    std::atomic<uint32_t> condition{0}, argument{0};
  } asked[kMostConditions];
  std::atomic<rex::system::XEvent*> event{nullptr};
  // fc4_job_stats (written by the worker)
  std::atomic<uint32_t> job_sleeps{0}, condition_sleeps{0}, short_sleeps{0}, limits{0}, late{0}, empty_wakes{0};
};
Slot g_slots[16];
std::atomic<uint32_t> g_waiting{0};  // slots with 'waiting' set by their worker
std::atomic<uint32_t> g_woken_by_push{0}, g_woken_by_condition{0};

Slot* Find(uint32_t worker) {
  for (Slot& slot : g_slots) {
    const uint32_t at = slot.worker.load(std::memory_order_acquire);
    if (at == worker)
      return &slot;
    if (at == 0)
      return nullptr;
  }
  return nullptr;
}

Slot* FindOrAdd(uint32_t worker) {
  for (Slot& slot : g_slots) {
    uint32_t at = 0;
    if (slot.worker.compare_exchange_strong(at, worker, std::memory_order_acq_rel) || at == worker)
      return &slot;
  }
  return nullptr;  // more than 16 workers ever made: this one keeps looking
}

rex::system::XEvent* EventOf(Slot& slot, uint8_t* base, uint32_t worker) {
  rex::system::XEvent* event = slot.event.load(std::memory_order_acquire);
  if (!event) {
    auto found = REX_KERNEL_OBJECTS()->LookupObject<rex::system::XEvent>(Read32(base, worker + kEvent));
    event = found.release();  // kept: a worker lives as long as the game
    slot.event.store(event, std::memory_order_release);
  }
  return event;
}

// After something that may have made a condition true: wakes the sleepers whose condition holds.
void WakeWaiting(uint8_t* base) {
  Fence();  // the change before the slots; the sleeper writes its slot, then asks (SleepWaiting)
  if (g_waiting.load(std::memory_order_relaxed) == 0)
    return;
  for (Slot& slot : g_slots) {
    if (slot.worker.load(std::memory_order_relaxed) == 0)
      return;
    if (slot.waiting.load(std::memory_order_acquire) == 0)
      continue;
    const uint32_t count = std::min(slot.count.load(std::memory_order_relaxed), kMostConditions);
    for (uint32_t i = 0; i < count; ++i) {
      if (Ask(base, slot.asked[i].condition.load(std::memory_order_relaxed),
              slot.asked[i].argument.load(std::memory_order_relaxed)) != Answer::kYes)
        continue;
      if (slot.waiting.exchange(0, std::memory_order_acq_rel) != 0) {
        g_woken_by_condition.fetch_add(1, std::memory_order_relaxed);
        slot.event.load(std::memory_order_acquire)->Set(0, false);
      }
      break;
    }
  }
}

// What a look would find: a job queue to look into (or finished jobs to delete), a condition that is true.
Answer Look(uint8_t* base, uint32_t worker, bool jobs) {
  const auto empty = [&](uint32_t queue) {  // its first node's next is the queue itself (83ACBB78)
    return Read32(base, Read32(base, queue)) == queue;
  };
  if (jobs && (Read32(base, worker + kQueueCount) != 0 || !empty(worker + kMailbox) ||
               !empty(kFinishedJobs)))
    return Answer::kYes;
  Answer all = Answer::kNo;
  const uint32_t count = Read32(base, worker + kWaitCount);
  const uint32_t waiting = Read32(base, worker + kWaiting), fibers = Read32(base, worker + kFibers);
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t fiber = Read32(base, fibers + 4 * Read32(base, waiting + 4 * i));
    const Answer one = Read32(base, fiber + 32) == kConditionCaller
                           ? Ask(base, Read32(base, fiber + 16), Read32(base, fiber + 24))
                           : Answer::kUnknown;
    if (one == Answer::kYes)
      return one;
    if (one == Answer::kUnknown)
      all = one;
  }
  return all;
}

void Report(Slot& slot) {
  static const bool on = REXCVAR_GET(fc4_job_stats);
  if (!on || &slot != &g_slots[0])
    return;
  static uint64_t next = 0;  // the first worker's thread only
  const uint64_t now = Now();
  if (now < next)
    return;
  next = now + 10'000'000'000ull;
  uint32_t sum[6] = {};
  for (Slot& s : g_slots) {
    std::atomic<uint32_t>* const all[6] = {&s.job_sleeps, &s.condition_sleeps, &s.short_sleeps,
                                           &s.limits,     &s.late,             &s.empty_wakes};
    for (int i = 0; i < 6; ++i)
      sum[i] += all[i]->load(std::memory_order_relaxed);
  }
  REXLOG_WARN("[jobs] so far: {} sleeps for a job, {} for a condition, {} of 50 us; {} ended by the time limit, {} of them with "
              "the condition true; {} woken for nothing; woken by a push {}, by a condition {}",
              sum[0], sum[1], sum[2], sum[3], sum[4], sum[5], g_woken_by_push.load(), g_woken_by_condition.load());
}

void Count(std::atomic<uint32_t>& counter) {
  counter.store(counter.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
}

// milliseconds: the wait's limit. Whether the event was set.
bool WaitFor(rex::system::XEvent* event, uint32_t milliseconds) {
  rex::kernel::RunGuestBlockHook();  // as the game's wait: this thread's open run of draws goes out first
  uint64_t limit = uint64_t(-int64_t(milliseconds) * 10'000);
  return event->Wait(3, 1, 0, &limit) == 0;
}

// The worker has looked and found nothing since its word last became 1. 'jobs': a push may wake it. With false (no fiber is
// left to run a job) its word stays, so a push counts it as awake and wakes another.
void Sleep(uint8_t* base, uint32_t worker, Slot* slot, Answer looked, bool jobs) {
  rex::system::XEvent* event = slot ? EventOf(*slot, base, worker) : nullptr;
  const uint32_t count = Read32(base, worker + kWaitCount);
  if (!event || looked == Answer::kUnknown || count > kMostConditions) {
    rex::kernel::RunGuestBlockHook();
    if (slot)
      Count(slot->short_sleeps);
    std::this_thread::sleep_for(std::chrono::microseconds(50));
    return;
  }
  Report(*slot);
  if (count != 0) {
    const uint32_t waiting = Read32(base, worker + kWaiting), fibers = Read32(base, worker + kFibers);
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t fiber = Read32(base, fibers + 4 * Read32(base, waiting + 4 * i));
      slot->asked[i].condition.store(Read32(base, fiber + 16), std::memory_order_relaxed);
      slot->asked[i].argument.store(Read32(base, fiber + 24), std::memory_order_relaxed);
    }
    slot->count.store(count, std::memory_order_relaxed);
    g_waiting.fetch_add(1, std::memory_order_relaxed);
    slot->waiting.store(1, std::memory_order_release);
    Fence();  // the slot before the conditions (WakeWaiting: a change before the slots)
  }
  const auto done = [&] {
    if (count != 0) {
      slot->waiting.store(0, std::memory_order_relaxed);
      g_waiting.fetch_sub(1, std::memory_order_relaxed);
    }
  };
  uint32_t* const state = State(base, worker);
  const auto awake = [&] {
    if (jobs) {
      __atomic_exchange_n(state, kAwake, __ATOMIC_ACQ_REL);
      Fence();  // the word before the next look
    }
  };
  if (count != 0 && Look(base, worker, false) == Answer::kYes)
    return done();
  if (jobs) {
    uint32_t was = kAwake;
    if (!__atomic_compare_exchange_n(state, &was, kAsleep, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
      awake();  // pushed since: look again
      return done();
    }
  }
  bool set;
  if (count == 0) {
    Count(slot->job_sleeps);
    // The game waits for ever, but there every push wakes every worker. A queue is announced in each worker's own list and
    // kept until each has read it: a worker that is never the one woken has to read its list now and then.
    set = WaitFor(event, 20);
  } else {
    Count(slot->condition_sleeps);
#if defined(__SWITCH__)
    static const int raised = REXCVAR_GET(fc4_job_wait_priority);
    const int own = raised ? RexSwitchCurrentThreadPriority() : 0;
    const bool raise = own == 0x3B && raised < own && RexSwitchSetCurrentThreadPriorityOk(raised);
#endif
    set = WaitFor(event, 2);
#if defined(__SWITCH__)
    if (raise)
      RexSwitchSetCurrentThreadPriorityOk(own);  // it goes on running, ahead of its equals
#endif
  }
  awake();
  done();
  const Answer now = Look(base, worker, jobs);
  if (!set) {
    Count(slot->limits);
    if (count != 0 && now == Answer::kYes)
      Count(slot->late);
  } else if (now == Answer::kNo) {
    Count(slot->empty_wakes);
  }
}

// One round with nothing found: keep looking for a while, then sleep.
struct Idle {
  uint64_t since = 0;
  void Worked() { since = 0; }
  void Nothing(uint8_t* base, uint32_t worker, Slot* slot, Answer looked, bool jobs) {
    static const uint64_t spin = uint64_t(REXCVAR_GET(fc4_job_spin_us)) * 1000;
    const uint64_t now = Now();
    if (since == 0)
      since = now;
    if (now - since < spin)
      return Relax();
    Sleep(base, worker, slot, looked, jobs);  // 'since' stays: a wake-up for nothing sleeps again after one look
  }
};

bool TakeAndRun(PPCContext& ctx, uint8_t* base, uint32_t lr, uint32_t worker) {
  ctx.r3.u64 = worker;
  ctx.lr = lr;
  __imp__sub_83ADCA50(ctx, base);
  return (ctx.r3.u32 & 0xFF) != 0;
}
bool Resume(PPCContext& ctx, uint8_t* base, uint32_t lr, uint32_t worker) {
  ctx.r3.u64 = worker;
  ctx.lr = lr;
  __imp__sub_83ACF340(ctx, base);
  return (ctx.r3.u32 & 0xFF) != 0;
}
void SwitchTo(PPCContext& ctx, uint8_t* base, uint32_t lr, uint32_t fiber) {
  Store32(base, Load32(base, fiber + 12) + kCurrent, Load32(base, fiber + 4));
  ctx.r3.u64 = Load32(base, fiber);
  ctx.lr = lr;
  rexcrt_SwitchToFiber(ctx, base);
}

struct Frame {  // a guest stack frame, for the functions called
  PPCContext& ctx;
  const uint64_t caller;
  Frame(PPCContext& c, uint8_t* base, uint32_t bytes) : ctx(c), caller(c.r1.u64) {
    ctx.r1.u64 = caller - bytes;
    *At<uint32_t>(base, ctx.r1.u32) = __builtin_bswap32(uint32_t(caller));
  }
  ~Frame() { ctx.r1.u64 = caller; }
};

// 83ADD850
void Worker(PPCContext& ctx, uint8_t* base) {
  const uint32_t worker = ctx.r3.u32;
  Frame frame(ctx, base, 0x80);
  ctx.r3.u64 = worker;
  ctx.lr = 0x83ADD890;
  __imp__sub_83ADD350(ctx, base);
  Slot* const slot = FindOrAdd(worker);
  Idle idle;
  while (Read8(base, worker + kQuit) == 0) {
    const Answer look = Look(base, worker, true);
    if (look != Answer::kNo) {
      const bool ran = TakeAndRun(ctx, base, 0x83ADD8A4, worker);
      const bool resumed = Resume(ctx, base, 0x83ADD8B0, worker);
      if (ran || resumed) {
        idle.Worked();
        continue;
      }
    }
    idle.Nothing(base, worker, slot, look, true);
  }
  ctx.r3.u64 = worker;
  ctx.lr = 0x83ADD91C;
  __imp__sub_83ADBEA0(ctx, base);
  ctx.r3.u64 = worker;
  ctx.lr = 0x83ADD924;
  __imp__sub_83ACF270(ctx, base);
}

// 83ADCE40. It never returns.
void WaitFiber(PPCContext& ctx, uint8_t* base) {
  const uint32_t fiber = ctx.r3.u32;
  Frame frame(ctx, base, 0x80);
  Slot* const slot = FindOrAdd(Load32(base, fiber + 12));
  const auto main_waits = [&](uint32_t worker) {
    return Read32(base, Read32(base, Read32(base, worker + kFibers)) + 8) == 2;
  };
  for (Idle idle;;) {
    const uint32_t worker = Read32(base, fiber + 12);
    Answer look = Answer::kYes;
    if (main_waits(worker)) {  // else this fiber gives way to the worker's loop
      look = Look(base, worker, true);
      if (look == Answer::kNo) {
        idle.Nothing(base, worker, slot, look, true);
        continue;
      }
    }
    // The game's round: this fiber is free while another one runs.
    const uint32_t count = Load32(base, worker + kIdleCount);
    Store32(base, Load32(base, worker + kIdle) + 4 * count, Load32(base, worker + kCurrent));
    Store32(base, worker + kIdleCount, count + 1);
    bool worked = Resume(ctx, base, 0x83ADCE84, worker);
    if (!worked) {
      if (!main_waits(worker)) {
        SwitchTo(ctx, base, 0x83ADCEBC, Load32(base, worker + kMain));
        worked = true;
      } else {
        Store32(base, worker + kIdleCount, Load32(base, worker + kIdleCount) - 1);
      }
    }
    Store32(base, fiber + 8, 1);
    worked |= TakeAndRun(ctx, base, 0x83ADCEEC, Load32(base, fiber + 12));
    Store32(base, fiber + 8, 0);
    if (worked)
      idle.Worked();
    else
      idle.Nothing(base, worker, slot, look, true);
  }
}

// 83AD1488 (fiber, condition): the fiber waits; another one runs meanwhile, if one is free.
void Wait(PPCContext& ctx, uint8_t* base) {
  const uint32_t fiber = ctx.r3.u32, condition = ctx.r4.u32;
  Frame frame(ctx, base, 0x70);
  for (uint32_t i = 0; i < 24; i += 8)
    *At<uint64_t>(base, fiber + 16 + i) = *At<const uint64_t>(base, condition + i);
  rex::memory::MarkStoreCards(fiber + 16, 24);
  Store32(base, fiber + 8, 2);
  WakeWaiting(base);  // the frame job's two halves each write a flag, then wait for the other's (824C9208, 824CD098)
  Slot* const slot = FindOrAdd(Load32(base, fiber + 12));
  for (Idle idle;;) {
    const uint32_t worker = Load32(base, fiber + 12);
    Answer look = Answer::kYes;
    if (Read32(base, worker + kIdleCount) == 0) {
      look = Look(base, worker, false);
      if (look == Answer::kNo) {
        idle.Nothing(base, worker, slot, look, false);
        continue;
      }
    }
    if (Resume(ctx, base, 0x83AD14D0, worker))
      break;
    if (const uint32_t count = Load32(base, worker + kIdleCount)) {
      Store32(base, worker + kIdleCount, count - 1);
      const uint32_t free = Load32(base, Load32(base, worker + kIdle) + 4 * (count - 1));
      SwitchTo(ctx, base, 0x83AD1524, Load32(base, Load32(base, worker + kFibers) + 4 * free));
      break;
    }
    idle.Nothing(base, worker, slot, look, false);
  }
  Store32(base, fiber + 8, 1);
}

// 83ACB540 (workers, mask): a job was pushed (or a worker that may have been woken for one goes back to its own fiber).
//
// The game wakes every sleeping worker the mask allows; five of six then find nothing. One is enough: each push wakes one
// sleeper if there is one, and that one looks after the push (it reads the 2 written after the job was linked). So of n
// pushes min(n, sleepers) workers come to look, and a job is left only when no sleeper was. If a woken worker resumes its own
// fiber instead of looking, 83ACF340 calls this again. An awake worker is marked as before: it looks again before it sleeps.
// A worker without waiting fibers first: the other has its own job to go on with.
void Wake(PPCContext& ctx, uint8_t* base) {
  const uint32_t workers = ctx.r3.u32, mask = ctx.r4.u32;
  if ((Read32(base, kWorkerMasks) & mask) == 0)
    return;
  const uint32_t first = Read32(base, workers + 8);
  const uint32_t count = first ? (Read32(base, workers + 12) - first) >> 2 : 0;
  Fence();  // the job before the words
  uint32_t asleep[2][16], found[2] = {};
  // 2 into the word of a worker that is awake; false: it sleeps.
  const auto mark = [&](uint32_t worker) {
    uint32_t* const state = State(base, worker);
    uint32_t was = __atomic_load_n(state, __ATOMIC_RELAXED);
    while (was != kAsleep) {
      if (__atomic_compare_exchange_n(state, &was, kPushed, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        return true;
    }
    return false;
  };
  const auto wake = [&](uint32_t worker) {
    if (__atomic_exchange_n(State(base, worker), kPushed, __ATOMIC_ACQ_REL) != kAsleep)
      return false;  // it woke meanwhile and is marked now: it looks, but may be at work first
    g_woken_by_push.fetch_add(1, std::memory_order_relaxed);
    Slot* const slot = Find(worker);
    rex::system::XEvent* const event = slot ? slot->event.load(std::memory_order_acquire) : nullptr;
    if (event) {
      event->Set(0, false);
    } else {
      Frame frame(ctx, base, 0x80);
      ctx.r3.u64 = Load32(base, worker + kEvent);
      ctx.lr = 0x83ACB5D4;
      __imp__sub_83F45DC8(ctx, base);
    }
    return true;
  };
  bool woken = false;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t worker = Read32(base, first + 4 * i);
    if (worker == 0 || (Read32(base, worker + kMask) & mask) == 0 || mark(worker))
      continue;
    const int kind = Read32(base, worker + kWaitCount) != 0;
    if (found[kind] < 16)
      asleep[kind][found[kind]++] = worker;
    else
      wake(worker);
  }
  for (int kind = 0; kind < 2 && !woken; ++kind)
    for (uint32_t i = 0; i < found[kind] && !woken; ++i)
      woken = wake(asleep[kind][i]);
  ctx.r3.u64 = count;
}

}  // namespace
}  // namespace fc4::jobs

REX_HOOK_RAW(sub_83ADD850) {
  if (fc4::jobs::Level() == 0)
    return __imp__sub_83ADD850(ctx, base);
  fc4::jobs::Worker(ctx, base);
}

REX_HOOK_RAW(sub_83ADCE40) {
  if (fc4::jobs::Level() == 0)
    return __imp__sub_83ADCE40(ctx, base);
  fc4::jobs::WaitFiber(ctx, base);
}

REX_HOOK_RAW(sub_83AD1488) {
  if (fc4::jobs::Level() == 0)
    return __imp__sub_83AD1488(ctx, base);
  fc4::jobs::Wait(ctx, base);
}

REX_HOOK_RAW(sub_83ADA078) {
  __imp__sub_83ADA078(ctx, base);
  if (fc4::jobs::Level() != 0)
    fc4::jobs::WakeWaiting(base);
}

REX_HOOK_RAW(sub_83ACB540) {
  if (fc4::jobs::Level() < 2)
    return __imp__sub_83ACB540(ctx, base);
  fc4::jobs::Wake(ctx, base);
}
