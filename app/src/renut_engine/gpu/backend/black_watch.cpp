// fc4-nx (2026-12-23): see black_watch.h. Every frame the image is copied into a buffer read four frames later: five 32x32
// patches away from the HUD. A dark frame between two lit ones is a black frame. The renderer's trace
// (banjo_renut_diag_resolve_trace's lines, here for every frame) is kept in memory for the last frames only.
#include "renut_engine/gpu/backend/black_watch.h"

#include <algorithm>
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
#if defined(PLUME_DEKO3D)
#include "plume_deko3d.h"
#endif

REXCVAR_DEFINE_BOOL(banjo_renut_diag_black_watch, false, "Banjo/Diagnostics",
                    "fc4-nx (2026-12-23): single black frames in play are found and written with the renderer's trace of "
                    "the frames around them to black_<n>.txt (slow: every frame is traced)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace renut::gpu::black_watch {
std::atomic<bool> g_on{false};

namespace {
constexpr uint32_t kPatches = 5, kSide = 32, kLate = 4;
constexpr float kAt[kPatches][2] = {{0.31f, 0.2f}, {0.62f, 0.2f}, {0.5f, 0.38f}, {0.3f, 0.55f}, {0.7f, 0.62f}};

struct Slot {
  std::unique_ptr<plume::RenderBuffer> buffer;
  uint64_t frame = 0;
  uint32_t w = 0, h = 0, row = 0;  // the image in it: pixels, texels a row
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
std::vector<uint8_t> g_dark;  // the last dark frame's image as a PPM

void KeepDark(const Slot &s, const uint8_t *p) {
  const std::string head = fmt::format("P6\n{} {}\n255\n", s.w, s.h);
  g_dark.assign(head.begin(), head.end());
  g_dark.reserve(head.size() + size_t(s.w) * s.h * 3);
  for (uint32_t y = 0; y < s.h; ++y)
    for (uint32_t x = 0; x < s.w; ++x) {
      const uint8_t *t = p + (size_t(y) * s.row + x) * 4;
      g_dark.insert(g_dark.end(), t, t + 3);
    }
}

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
  if (FILE *f = g_dark.empty() ? nullptr : std::fopen(fmt::format("black_{:03d}.ppm", g_found).c_str(), "wb")) {
    std::fwrite(g_dark.data(), 1, g_dark.size(), f);
    std::fclose(f);
  }
}

void Read(Slot &slot) {
  if (!slot.frame || !slot.buffer)
    return;
  float light = 0.0f;
  if (const auto *p = static_cast<const uint8_t *>(slot.buffer->map())) {
    uint64_t sum = 0;
    for (const auto &at : kAt)
      for (uint32_t y = 0; y < kSide; ++y) {
        const uint8_t *t = p + (size_t(uint32_t(at[1] * float(slot.h)) + y) * slot.row + uint32_t(at[0] * float(slot.w))) * 4;
        for (uint32_t x = 0; x < kSide; ++x, t += 4)
          sum += t[0] + t[1] + t[2];
      }
    light = float(double(sum) / (kPatches * kSide * kSide * 3));
    for (size_t i = 1; i < g_frames.size(); ++i)
      if (g_frames[i].number == slot.frame && g_frames[i - 1].light > 12.0f && light < 0.3f * g_frames[i - 1].light)
        KeepDark(slot, p);
    slot.buffer->unmap();
  }
  if (slot.frame % 600 == 0)
    RGPU_WARN("[black] watching: frame {}, light {:.1f}, {} lines kept, {} black frames so far", slot.frame, light,
              g_frames.front().lines.size(), g_found);
  for (size_t i = 0; i < g_frames.size(); ++i) {
    if (g_frames[i].number != slot.frame)
      continue;
    g_frames[i].light = light;
    // Dark against both neighbours; the second of two dark frames is not looked for.
    const float dark = i >= 2 ? g_frames[i - 1].light : -1.0f;
    if (dark >= 0 && g_frames[i - 2].light > 12.0f && light > 12.0f && dark < 0.3f * std::min(light, g_frames[i - 2].light) &&
        g_found < 40)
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
  if (!slot.buffer || slot.w != w || slot.h != h) {
    slot.w = w;
    slot.h = h;
    slot.row = (w + 63) & ~63u;
    slot.buffer = s.device->createBuffer(plume::RenderBufferDesc::ReadbackBuffer(uint64_t(slot.row) * h * 4));
  }
  slot.frame = 0;
  if (slot.buffer && w >= 640 && h >= 360) {
    plume::RenderCommandList *cmd = s.command_list;
    if (*image.layout != plume::RenderTextureLayout::COPY_SOURCE) {
      cmd->barriers(plume::RenderBarrierStage::COPY,
                    plume::RenderTextureBarrier(image.texture, plume::RenderTextureLayout::COPY_SOURCE));
      *image.layout = plume::RenderTextureLayout::COPY_SOURCE;
    }
    const plume::RenderBox box(0, 0, int32_t(w), int32_t(h));
    cmd->copyTextureRegion(plume::RenderTextureCopyLocation::PlacedFootprint(
                               slot.buffer.get(), plume::RenderFormat::R8G8B8A8_UNORM, w, h, 1, slot.row, 0),
                           plume::RenderTextureCopyLocation::Subresource(image.texture, 0, 0), 0, 0, 0, &box);
    slot.frame = g_frame;
  }
#if defined(PLUME_DEKO3D)
  // What the shaders' background work did in this frame: a tailored variant swapped in for the generic one, and so on.
  const plume::Deko3DStats &st = plume::GetDeko3DStats();
  static uint64_t last[5] = {};
  const uint64_t now[5] = {st.variantUpgrades.load(), st.variantFallbacks.load(), st.shaderCompiles.load(),
                           st.variantCacheReadsBackground.load(), st.compileWaits.load()};
  g_frames.back().lines.push_back(fmt::format("[trace] shaders in this frame: {} swapped in, {} stages given the generic "
                                              "variant, {} compiled, {} read from the cache, {} draws waited",
                                              now[0] - last[0], now[1] - last[1], now[2] - last[2], now[3] - last[3],
                                              now[4] - last[4]));
  std::copy(now, now + 5, last);
#endif
  while (g_frames.size() > kLate + 4)
    g_frames.pop_front();
  g_frames.push_back({++g_frame});
}
}  // namespace renut::gpu::black_watch
