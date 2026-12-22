// banjo-nx (package 27c): QueueKickFlush. See banjo_renut_checks.h.
#include "renut_engine/gpu/banjo_renut_checks.h"

#include "renut_engine/gpu/backend/render_thread.h"
#include "renut_engine/gpu/render/draw.h"
#include "renut_engine/gpu/render/textures.h"
#include "renut_engine/gpu/backend/video.h"

#include <rex/cvar.h>

REXCVAR_DEFINE_BOOL(banjo_renut_kick_wakes, true, "Banjo/Enhancements",
                    "Renut's renderer (fc4-nx, 2026-12-22): a kick of the game's GPU wakes a sleeping render thread at "
                    "once. Off: it counts as a draw for banjo_renut_wake_batch (frames, fences and waits still wake it, "
                    "and it looks every 2 ms): Far Cry 4 kicks ~140 times a frame, a kernel call on both threads each")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace banjo::renut_gpu::checks {

void QueueKickFlush() {
  static const bool wakes = REXCVAR_GET(banjo_renut_kick_wakes);
  const auto flush = [] {
    ::renut::gpu::FlushVertexFillsLocked();
    ::renut::gpu::FlushTextureFillsLocked();
    ::renut::gpu::Video::KickLocked();  // banjo-nx (2026-10-19): the ring cleaner and the kick submits
  };
  if (wakes)
    ::renut::gpu::render_thread::Queue(flush);
  else
    ::renut::gpu::render_thread::QueuePrefetched(nullptr, nullptr, flush);
}

}  // namespace banjo::renut_gpu::checks
