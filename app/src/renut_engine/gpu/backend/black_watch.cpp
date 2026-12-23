// fc4-nx (2026-12-23): see black_watch.h. Every frame, five 32x32 patches away from the HUD are copied from the frame's
// image into a buffer read four frames later. A dark frame between two lit ones is a black frame. The renderer's trace
// (banjo_renut_diag_resolve_trace's lines, here for every frame) is kept in memory for the last frames only.
#include "renut_engine/gpu/backend/black_watch.h"

#include <array>
#include <cstdio>
#include <deque>
#include <memory>
#include <mutex>
#include <vector>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "renut_engine/gpu/backend/video.h"
#include "renut_engine/gpu/log.h"

REXCVAR_DEFINE_BOOL(banjo_renut_diag_black_watch, false, "Banjo/Diagnostics",
                    "fc4-nx (2026-12-23): single black frames in play are found and written with the renderer's trace of "
                    "the frames around them to black_<n>.txt (slow: every frame is traced)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace renut::gpu::black_watch {
std::atomic<bool> g_on{false};

namespace {
constexpr uint32_t kPatches = 5, kSide = 32, kRowTexels = 64, kPatchBytes = kRowTexels * kSide * 4, kLate = 4;
constexpr float kAt[kPatches][2] = {{0.31f, 0.2f}, {0.62f, 0.2f}, {0.5f, 0.38f}, {0.3f, 0.55f}, {0.7f, 0.62f}};

struct Slot {
  std::unique_ptr<plume::RenderBuffer> buffer;
  uint64_t frame = 0;
};
struct Frame {
  uint64_t number = 0;
  float light = -1.0f;
  std::vector<std::string> lines;
};
std::array<Slot, kLate> g_slots;
std::deque<Frame> g_frames;  // the newest last; the last one is still being recorded
std::mutex g_mutex;
uint64_t g_frame = 0;
uint32_t g_found = 0;

void Write(size_t dark) {
  const std::string name = fmt::format("black_{:03d}.txt", ++g_found);
  RGPU_WARN("[black] frame {}: light {:.1f} between {:.1f} and {:.1f}: {}", g_frames[dark].number, g_frames[dark].light,
            g_frames[dark - 1].light, g_frames[dark + 1].light, name);
  if (FILE *f = std::fopen(name.c_str(), "wb")) {
    for (size_t i = dark - 1; i <= dark + 1; ++i) {
      std::fprintf(f, "##### frame %llu light %.1f%s\n", static_cast<unsigned long long>(g_frames[i].number),
                   g_frames[i].light, i == dark ? " BLACK" : "");
      for (const std::string &l : g_frames[i].lines)
        std::fprintf(f, "%s\n", l.c_str());
    }
    std::fclose(f);
  }
}

void Read(Slot &slot) {
  if (!slot.frame || !slot.buffer)
    return;
  float light = 0.0f;
  if (const auto *p = static_cast<const uint8_t *>(slot.buffer->map())) {
    uint64_t sum = 0;
    for (uint32_t i = 0; i < kPatches * kPatchBytes; i += 4)
      if ((i / 4) % kRowTexels < kSide)
        sum += p[i] + p[i + 1] + p[i + 2];
    light = float(double(sum) / (kPatches * kSide * kSide * 3));
    slot.buffer->unmap();
  }
  if (slot.frame % 600 == 0)
    RGPU_WARN("[black] watching: frame {}, light {:.1f}, {} lines kept, {} black frames so far", slot.frame, light,
              g_frames.front().lines.size(), g_found);
  for (size_t i = 0; i < g_frames.size(); ++i) {
    if (g_frames[i].number != slot.frame)
      continue;
    g_frames[i].light = light;
    if (i >= 2 && g_frames[i - 1].light >= 0 && g_frames[i - 1].light < 4.0f && g_frames[i - 2].light > 12.0f &&
        light > 12.0f && g_found < 40)
      Write(i - 1);
  }
}
}  // namespace

bool Init() {
  static const bool on = REXCVAR_GET(banjo_renut_diag_black_watch);
  g_on.store(on, std::memory_order_relaxed);
  return on;
}

void Line(std::string text) {
  std::lock_guard lock(g_mutex);
  if (g_frames.empty())
    g_frames.push_back({++g_frame});
  if (g_frames.back().lines.size() < 6000)
    g_frames.back().lines.push_back(std::move(text));
}

void PresentLocked(VideoState &s, const PresentImage &image) {
  if (!On() || !image.texture || !image.layout)
    return;
  std::lock_guard lock(g_mutex);
  if (g_frames.empty())
    g_frames.push_back({++g_frame});
  Slot &slot = g_slots[g_frame % kLate];
  Read(slot);
  const uint32_t w = image.source_width ? image.source_width : image.width;
  const uint32_t h = image.source_height ? image.source_height : image.height;
  if (!slot.buffer)
    slot.buffer = s.device->createBuffer(plume::RenderBufferDesc::ReadbackBuffer(kPatches * kPatchBytes));
  slot.frame = 0;
  if (slot.buffer && w >= 640 && h >= 360) {
    plume::RenderCommandList *cmd = s.command_list;
    if (*image.layout != plume::RenderTextureLayout::COPY_SOURCE) {
      cmd->barriers(plume::RenderBarrierStage::COPY,
                    plume::RenderTextureBarrier(image.texture, plume::RenderTextureLayout::COPY_SOURCE));
      *image.layout = plume::RenderTextureLayout::COPY_SOURCE;
    }
    for (uint32_t i = 0; i < kPatches; ++i) {
      const int32_t x = int32_t(kAt[i][0] * float(w)), y = int32_t(kAt[i][1] * float(h));
      const plume::RenderBox box(x, y, x + int32_t(kSide), y + int32_t(kSide));
      cmd->copyTextureRegion(
          plume::RenderTextureCopyLocation::PlacedFootprint(slot.buffer.get(), plume::RenderFormat::R8G8B8A8_UNORM, kSide,
                                                            kSide, 1, kRowTexels, uint64_t(i) * kPatchBytes),
          plume::RenderTextureCopyLocation::Subresource(image.texture, 0, 0), 0, 0, 0, &box);
    }
    slot.frame = g_frame;
  }
  while (g_frames.size() > kLate + 4)
    g_frames.pop_front();
  g_frames.push_back({++g_frame});
}
}  // namespace renut::gpu::black_watch
