// fc4-nx (2026-12-22): Far Cry 4's physics step (sub_829C18A8, once per physics substep on the main thread).
//
// The game queues two helper jobs (sub_829F9140: Havok's "process all jobs" loop, sub_83AFDFB0), runs the same loop
// itself, then waits for both helpers with a plain blocking wait (sub_83ADC838, mode 0: the thread runs nothing else).
// The Xbox 360 has six hardware threads; on the Switch's cores the helpers are often not even started when the main
// thread is done, and it sleeps until a worker has picked them up to find nothing left. GDB samples, CPU 1428 MHz,
// 25 fps: the main thread ran the loop in 11 % of its samples and waited for the helpers in 9 %; the helpers did 3 %.
//
// With the key on the main thread runs every physics job itself: Havok's loop returns once the queue is empty and
// nothing runs, for any number of threads. The step computes the same results, and two workers are free for other jobs.
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/system/xmemory.h>

REXCVAR_DEFINE_BOOL(fc4_physics_on_caller, false, "FC4/Switch",
                    "The physics step's jobs all run on the thread that steps it, with no helper jobs to wait for. "
                    "Off: two helper jobs, as the game does")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REX_EXTERN(__imp__sub_829C18A8);
REX_EXTERN(__imp__sub_83AFDFB0);

REX_HOOK_RAW(sub_829C18A8) {
  static const bool on_caller = REXCVAR_GET(fc4_physics_on_caller);
  const uint32_t step = ctx.r3.u32;
  // [step + 48]: a thread pool of the engine's own, the game's other branch; left as it is.
  if (!on_caller || *rex::memory::GuestPtr<const uint32_t*>(base, step + 48) != 0) {
    __imp__sub_829C18A8(ctx, base);
    return;
  }
  ctx.r3.u64 = __builtin_bswap32(*rex::memory::GuestPtr<const uint32_t*>(base, step + 44));  // the job queue
  ctx.r4.u64 = 1;
  __imp__sub_83AFDFB0(ctx, base);
}
