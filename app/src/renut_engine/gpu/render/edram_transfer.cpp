// fc4-nx (2026-11-10, banjo_renut_color_to_depth): colour target words into the depth target over the same EDRAM.
//
// Renut gives every view of EDRAM (base, pitch, samples, format) its own host target; on the console a colour target
// and a depth target at one base are the same memory. Far Cry 4 restores its scene depth and stencil before the lighting
// that way: the depth texture's words, drawn through an 8_8_8_8 view into a colour target at EDRAM base 0x540, then a
// D24FS8 target bound at 0x540 for the light volumes (stencil marks from the G-buffer pass, EQUAL 1 / 2), the sky and the
// particles. Without it the lighting drew nothing (black), the auto-exposure climbed to its maximum and the sky covered
// the screen: the white picture of the dinner scene and gameplay.
//
// When a depth target is bound and the 8_8_8_8 target over its EDRAM was written after it, the depth comes from the
// colour words in one pass (color_to_depth_ps, SV_Depth) and the stencil in eight more, one bit each (the stencil
// cleared, then each bit set with REPLACE through its write mask where the word has it): no shader stencil export.
#include "renut_engine/gpu/render/edram_transfer.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstdlib>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <plume_render_interface.h>

#include "renut_engine/gpu/backend/backend.h"
#include "renut_engine/gpu/backend/gpu_profile.h"
#include "renut_engine/gpu/backend/video.h"
#include "renut_engine/gpu/banjo_renut_tuning.h"
#include "renut_engine/gpu/log.h"
#include "renut_engine/gpu/render/surfaces.h"
#include "renut_engine/gpu/render/textures.h"

#include "host_shaders/color_to_depth_ps.spirv.h"
#include "host_shaders/color_to_zs_ps.spirv.h"
#include "host_shaders/smaa_vs.spirv.h"
#if defined(PLUME_DEKO3D)
#include "host_shaders/color_to_depth_ps.deko3d.h"
#include "host_shaders/color_to_zs_ps.deko3d.h"
#include "host_shaders/smaa_vs.deko3d.h"
#endif
#if defined(PLUME_DEKO3D)
#include <plume_deko3d.h>  // fc4-nx (2026-11-12): Deko3DInvalidateZcull
#endif
#if defined(_WIN32)
#include "host_shaders/color_to_depth_ps.dxil.h"
#include "host_shaders/color_to_zs_ps.dxil.h"
#include "host_shaders/smaa_vs.dxil.h"
#endif

REXCVAR_DEFINE_BOOL(banjo_renut_color_to_depth_swap, true, "Banjo/Renut",
                    "fc4-nx (2026-11-12): banjo_renut_color_to_depth reads each depth pixel's word from the other "
                    "40-sample half of its 80x16 EDRAM tile, as the console's depth view of colour words does (depth "
                    "tiles hold their halves swapped). Without it Far Cry 4's restored depth was off in 40x16 blocks at "
                    "every depth edge: strips and staircases in the sky, boxed leaves, smoke over near objects");
REXCVAR_DEFINE_BOOL(banjo_renut_color_to_depth_mask, true, "Banjo/Renut",
                    "fc4-nx (2026-11-12): banjo_renut_color_to_depth takes only the bytes the colour target's draws "
                    "wrote (their colour write masks): R alone is the stencil byte, G / B / A the depth. Far Cry 4 "
                    "writes its half-resolution stencil marks through an 8_8_8_8 view with only R enabled, over the "
                    "depth its downsample wrote (ps_0c610e898c7ca69a, SV_Depth); taken whole, the colour target's "
                    "never-written depth bytes replaced that depth and the half-resolution particles (smoke, steam, "
                    "fire) drew through every object");
REXCVAR_DEFINE_BOOL(banjo_renut_color_to_depth_stencil_bits, true, "Banjo/Renut",
                    "fc4-nx (2026-11-12, hw28): banjo_renut_color_to_depth draws a stencil pass only for the bits the "
                    "game's draws can set (REPLACE: the reference under the write mask; increments, decrements, invert: "
                    "the write mask) or test (the read mask of a test that can fail), and its clears' values; the "
                    "others stay 0 as the clear left them. hw27: colour to depth 5.4 ms a frame, mostly eight full-screen "
                    "stencil passes per transfer. false: all eight");
REXCVAR_DEFINE_BOOL(banjo_renut_color_to_depth_target_bits, true, "Banjo/Renut",
                    "fc4-nx (2026-11-13, hw29b): banjo_renut_color_to_depth restores only the stencil bits the draws on "
                    "that depth target read (the read masks of its tests that can fail) or count with (the write masks "
                    "of its increments and decrements); a bit nothing there looks at stays 0 (from its third transfer: "
                    "the first two restore every bit the game uses, while the draws are seen). hw28: all eight bits "
                    "(the game as a whole uses all of them), colour to depth 6.8 ms a frame");
REXCVAR_DEFINE_BOOL(banjo_renut_color_to_depth, true, "Banjo/Renut",
                    "fc4-nx (2026-11-10): a depth target bound after the 8_8_8_8 colour target over its EDRAM was "
                    "written takes that target's words as its depth and stencil (Far Cry 4's depth restore before the "
                    "lighting: without it the lighting is black and the sky covers the screen)");

REXCVAR_DEFINE_BOOL(banjo_renut_color_to_depth_copy, true, "Banjo/Renut",
                    "fc4-nx (2026-11-16, hw37, A/B 236): when the colour words banjo_renut_color_to_depth would decode are "
                    "FC4's depth restore of a whole depth resolve (banjo_renut_depth_restore_ps) and that resolve's source "
                    "depth target is unchanged since, the depth target takes that source's image by a copy-engine copy "
                    "(depth and all eight stencil bits) instead of the decode pass and the stencil passes. hw36: the "
                    "1280x704 restore's transfer 5.6 ms a frame in gameplay. Its depth is the source's as drawn, not "
                    "rounded through the 24-bit words");
REXCVAR_DEFINE_BOOL(banjo_renut_restore_skip_draw, true, "Banjo/Renut",
                    "fc4-nx (2026-11-17, hw41, A/B 238): with banjo_renut_color_to_depth_copy, FC4's depth restore draw "
                    "(banjo_renut_depth_restore_ps, 1280x704, 1.2 ms in hw40) is not drawn when its depth can only come "
                    "from the image kept at the resolve anyway: the same view and texture as the last restore, that "
                    "destination's kept image of its current resolve; the view is counted as written as the draw would");
REXCVAR_DEFINE_STRING(banjo_renut_depth_restore_ps, "1999728A06A0C2BB", "Banjo/Renut",
                      "fc4-nx (2026-11-16, hw37): the pixel shaders (hex hashes, comma-separated) that copy a texture's "
                      "texels unchanged (FC4's depth restore through its 8_8_8_8 view; banjo_renut_color_to_depth_copy)");

REXCVAR_DEFINE_BOOL(fc4_restore_swap, true, "FC4/Graphics",
                    "fc4-nx (2026-12-23, A/B 254): with banjo_renut_color_to_depth_copy, the image kept for FC4's depth restore "
                    "is the depth target's own, given at its clear and to the restore's target, not a copy each way (2.6 ms a "
                    "frame at 720p). The same image: same pixels");
REXCVAR_DEFINE_BOOL(fc4_stencil_copy, true, "FC4/Graphics",
                    "fc4-nx (2026-12-23, A/B 255): banjo_renut_color_to_depth's depth and stencil in one pass and one raw copy "
                    "instead of up to nine full-screen passes (1.5 ms a frame at half resolution). The same bits");
REXCVAR_DEFINE_INT32(fc4_diag_stencil_check, 0, "Banjo/Diagnostics",
                     "fc4-nx (2026-12-23): every so many of fc4_stencil_copy's transfers are made both ways and compared pixel by "
                     "pixel (\"[c2d check]\" in the log). 0: none")
    .range(0, 100000);
REXCVAR_DEFINE_BOOL(banjo_renut_diag_color_to_depth, false, "Banjo/Diagnostics",
                    "fc4-nx (2026-11-10): log the stencil bytes (histogram) of some colour words banjo_renut_color_to_depth "
                    "takes");

namespace renut::gpu {
namespace {

// banjo_renut_diag_color_to_depth: a 256x256 corner of the colour words, read back three frames later.
struct WordsProbe {
  std::unique_ptr<plume::RenderBuffer> buffer;
  uint64_t frame = 0;
  uint32_t w = 0, h = 0;
  bool pending = false;
};
WordsProbe g_probe;

void ProbeWordsLocked(VideoState &s, HostSurface *color) {
  if (g_probe.pending) {
    if (TextureFrameLocked() < g_probe.frame + 3)
      return;
    if (const auto *data = static_cast<const uint8_t *>(g_probe.buffer->map())) {
      uint32_t counts[256] = {};
      for (uint32_t y = 0; y < g_probe.h; ++y)
        for (uint32_t x = 0; x < g_probe.w; ++x)
          ++counts[data[(size_t(y) * 256 + x) * 4]];
      std::string top;
      for (int n = 0; n < 8; ++n) {
        uint32_t best = 0;
        for (uint32_t v = 1; v < 256; ++v)
          if (counts[v] > counts[best])
            best = v;
        if (!counts[best])
          break;
        top += fmt::format(" {:02X}:{}", best, counts[best]);
        counts[best] = 0;
      }
      RGPU_INFO("[c2d] stencil bytes of the colour words (value:texels):{}", top);
      g_probe.buffer->unmap();
    }
    g_probe.pending = false;
    return;
  }
  static uint32_t every = 0;
  if (every++ % 200)
    return;
  if (!g_probe.buffer)
    g_probe.buffer = s.device->createBuffer(plume::RenderBufferDesc::ReadbackBuffer(256 * 256 * 4));
  if (!g_probe.buffer)
    return;
  g_probe.w = std::min(256u, color->scale.Size(color->width));
  g_probe.h = std::min(256u, color->scale.Size(color->height));
  TransitionSurfaceLocked(color, plume::RenderTextureLayout::COPY_SOURCE);
  // The centre of the target (Far Cry 4's dinner scene: Pagan Min and the table).
  const int32_t x0 = int32_t(std::max(0, int32_t(color->scale.Size(color->width)) / 2 - int32_t(g_probe.w) / 2));
  const int32_t y0 = int32_t(std::max(0, int32_t(color->scale.Size(color->height)) / 2 - int32_t(g_probe.h) / 2));
  const plume::RenderBox box(x0, y0, x0 + int32_t(g_probe.w), y0 + int32_t(g_probe.h));
  s.command_list->copyTextureRegion(
      plume::RenderTextureCopyLocation::PlacedFootprint(g_probe.buffer.get(), color->format, g_probe.w, g_probe.h, 1, 256),
      plume::RenderTextureCopyLocation::Subresource(color->texture.get(), 0, 0), 0, 0, 0, &box);
  g_probe.frame = TextureFrameLocked();
  g_probe.pending = true;
}

struct TransferPass {
  std::unique_ptr<plume::RenderShader> vs, ps;
  bool failed = false;
  // Per depth format: [0] the depth pass, [1 + bit] the stencil bit passes.
  std::unordered_map<uint32_t, std::array<std::unique_ptr<plume::RenderPipeline>, 9>> pipelines;
  std::unordered_map<const HostSurface *, std::pair<uint64_t, std::unique_ptr<plume::RenderFramebuffer>>> framebuffers;
};
TransferPass g_pass;

plume::RenderPipeline *Pipeline(VideoState &s, plume::RenderFormat format, uint32_t index) {
  TransferPass &p = g_pass;
  if (!p.vs || !p.ps) {
    p.vs = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(smaa_vs), "smaa_vs");
    p.ps = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(color_to_depth_ps), "color_to_depth_ps");
    if (!p.vs || !p.ps) {
      p.failed = true;
      RGPU_WARN("[renut] the colour-to-depth pass's shaders could not be made (banjo_renut_color_to_depth)");
      return nullptr;
    }
  }
  auto &pipeline = p.pipelines[uint32_t(format)][index];
  if (!pipeline) {
    plume::RenderGraphicsPipelineDesc desc;
    desc.pipelineLayout = s.utility_layout.get();
    desc.vertexShader = p.vs.get();
    desc.pixelShader = p.ps.get();
    desc.primitiveTopology = plume::RenderPrimitiveTopology::TRIANGLE_LIST;
    desc.cullMode = plume::RenderCullMode::NONE;
    desc.renderTargetCount = 0;
    desc.depthTargetFormat = format;
    if (index == 0) {
      desc.depthEnabled = true;
      desc.depthWriteEnabled = true;
      desc.depthFunction = plume::RenderComparisonFunction::ALWAYS;
    } else {
      desc.depthEnabled = false;
      desc.depthWriteEnabled = false;
      desc.depthFunction = plume::RenderComparisonFunction::ALWAYS;
      desc.stencilEnabled = true;
      desc.stencilReadMask = 0xFF;
      desc.stencilWriteMask = 1u << (index - 1);
      desc.stencilReference = 0xFF;
      plume::RenderStencilFaceDesc face;
      face.passOp = plume::RenderStencilOp::REPLACE;
      face.failOp = plume::RenderStencilOp::KEEP;
      face.depthFailOp = plume::RenderStencilOp::REPLACE;
      face.compareFunction = plume::RenderComparisonFunction::ALWAYS;
      desc.stencilFrontFace = face;
      desc.stencilBackFace = face;
    }
    pipeline = s.device->createGraphicsPipeline(desc);
    if (!pipeline) {
      p.failed = true;
      RGPU_WARN("[renut] the colour-to-depth pass's pipeline could not be made (banjo_renut_color_to_depth)");
      return nullptr;
    }
    pipeline->setName(index ? "renut colour to stencil bit" : "renut colour to depth");
  }
  return pipeline.get();
}

// fc4-nx (2026-12-23, fc4_stencil_copy): the words' depth and stencil (color_to_zs_ps) into an image of 32-bit pairs, laid out
// as the depth image's pixels, then copied raw over the depth target. The depth is the target's own unless the words have it.
struct PairTarget {
  uint32_t w = 0, h = 0;
  std::unique_ptr<plume::RenderTexture> texture;
  std::unique_ptr<plume::RenderFramebuffer> framebuffer;
  plume::RenderTextureLayout layout = plume::RenderTextureLayout::UNKNOWN;
};
std::vector<PairTarget> g_pairs;

bool StencilCopyOn() {
  static const bool on = REXCVAR_GET(fc4_stencil_copy);
  return on && IsDeko3D() && banjo::renut_gpu::g_ab_off.load(std::memory_order_relaxed) != 255;
}

void PairLayoutLocked(VideoState &s, PairTarget &p, plume::RenderTextureLayout layout) {
  if (p.layout == layout)
    return;
  s.command_list->barriers(plume::RenderBarrierStage::GRAPHICS, plume::RenderTextureBarrier(p.texture.get(), layout));
  p.layout = layout;
}

bool DepthStencilByCopyLocked(VideoState &s, HostSurface *depth, UtilityPush push, bool depth_from_words, uint32_t width,
                              uint32_t height) {
  static std::unique_ptr<plume::RenderShader> ps;
  static std::unique_ptr<plume::RenderPipeline> pipeline;
  static bool failed = false;
  if (failed || !g_pass.vs)
    return false;
  if (!pipeline) {
    failed = true;
    ps = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(color_to_zs_ps), "color_to_zs_ps");
    if (!ps)
      return false;
    plume::RenderGraphicsPipelineDesc desc;
    desc.pipelineLayout = s.utility_layout.get();
    desc.vertexShader = g_pass.vs.get();
    desc.pixelShader = ps.get();
    desc.primitiveTopology = plume::RenderPrimitiveTopology::TRIANGLE_LIST;
    desc.cullMode = plume::RenderCullMode::NONE;
    desc.renderTargetCount = 1;
    desc.renderTargetFormat[0] = plume::RenderFormat::R32G32_UINT;
    desc.renderTargetBlend[0] = plume::RenderBlendDesc::Copy();
    desc.depthTargetFormat = plume::RenderFormat::UNKNOWN;
    pipeline = s.device->createGraphicsPipeline(desc);
    if (!pipeline)
      return false;
    pipeline->setName("fc4 depth and stencil words");
    failed = false;
  }
  const uint32_t depth_slot = SurfaceSampleSlotLocked(depth);
  if (depth_slot == kInvalidDescriptor)
    return false;
  PairTarget *pair = nullptr;
  for (PairTarget &p : g_pairs)
    if (p.w == width && p.h == height)
      pair = &p;
  if (!pair) {
    if (g_pairs.size() >= 4)
      return false;
    PairTarget p;
    p.w = width;
    p.h = height;
    p.texture = s.device->createTexture(plume::RenderTextureDesc::ColorTarget(width, height, plume::RenderFormat::R32G32_UINT));
    if (!TextureCreated(p.texture.get()))
      return false;
    p.texture->setName("fc4 depth and stencil words");
    const plume::RenderTexture *targets[] = {p.texture.get()};
    p.framebuffer = s.device->createFramebuffer(plume::RenderFramebufferDesc(targets, 1));
    if (!p.framebuffer)
      return false;
    g_pairs.push_back(std::move(p));
    pair = &g_pairs.back();
  }
  plume::RenderCommandList *cmd = s.command_list;
  TransitionSurfaceLocked(depth, plume::RenderTextureLayout::SHADER_READ);
  PairLayoutLocked(s, *pair, plume::RenderTextureLayout::COLOR_WRITE);
  cmd->setFramebuffer(pair->framebuffer.get());
  cmd->setViewports(plume::RenderViewport(0.0f, 0.0f, float(width), float(height)));
  cmd->setScissors(plume::RenderRect(0, 0, int32_t(width), int32_t(height)));
  push.param1 = std::bit_cast<float>(depth_slot);
  push.scale[1] = depth_from_words ? 1.0f : 0.0f;
  cmd->setPipeline(pipeline.get());
  cmd->setGraphicsPushConstants(0, &push, 0, sizeof(push));
  cmd->drawInstanced(3, 1, 0, 0);
  PairLayoutLocked(s, *pair, plume::RenderTextureLayout::COPY_SOURCE);
  TransitionSurfaceLocked(depth, plume::RenderTextureLayout::COPY_DEST);
  const plume::RenderBox box(0, 0, int32_t(width), int32_t(height));
  cmd->copyTextureRegion(plume::RenderTextureCopyLocation::Subresource(depth->texture.get(), 0, 0),
                         plume::RenderTextureCopyLocation::Subresource(pair->texture.get(), 0, 0), 0, 0, 0, &box);
  return true;
}

// fc4_diag_stencil_check: the depth image after the passes and after the copy, compared three frames later.
struct StencilCheck {
  std::unique_ptr<plume::RenderBuffer> buffer[2];
  uint64_t frame = 0, checks = 0, wrong = 0;
  uint32_t w = 0, h = 0, row = 0;
  bool pending = false;
} g_check;

void StencilCheckCopyLocked(VideoState &s, HostSurface *depth, int which, uint32_t w, uint32_t h) {
  const uint32_t row = (w + 31) & ~31u;
  if (g_check.w != w || g_check.h != h)
    g_check.buffer[0].reset(), g_check.buffer[1].reset();
  g_check.w = w, g_check.h = h, g_check.row = row;
  auto &b = g_check.buffer[which];
  if (!b)
    b = s.device->createBuffer(plume::RenderBufferDesc::ReadbackBuffer(uint64_t(row) * h * 8));
  if (!b)
    return;
  TransitionSurfaceLocked(depth, plume::RenderTextureLayout::COPY_SOURCE);
  const plume::RenderBox box(0, 0, int32_t(w), int32_t(h));
  s.command_list->copyTextureRegion(plume::RenderTextureCopyLocation::PlacedFootprint(b.get(), depth->format, w, h, 1, row),
                                    plume::RenderTextureCopyLocation::Subresource(depth->texture.get(), 0, 0), 0, 0, 0, &box);
}

void StencilCheckReadLocked() {
  if (!g_check.pending || TextureFrameLocked() < g_check.frame + 3)
    return;
  g_check.pending = false;
  const auto *a = static_cast<const uint32_t *>(g_check.buffer[0]->map()), *b = static_cast<const uint32_t *>(g_check.buffer[1]->map());
  uint32_t depth_wrong = 0, stencil_wrong = 0, seen[256] = {}, kinds = 0;
  if (a && b)
    for (uint32_t y = 0; y < g_check.h; ++y)
      for (uint32_t x = 0; x < g_check.w; ++x) {
        const size_t i = (size_t(y) * g_check.row + x) * 2;
        depth_wrong += a[i] != b[i];
        stencil_wrong += (a[i + 1] & 0xFF) != (b[i + 1] & 0xFF);
        kinds += !seen[a[i + 1] & 0xFF]++;
      }
  g_check.buffer[0]->unmap();
  g_check.buffer[1]->unmap();
  ++g_check.checks;
  g_check.wrong += depth_wrong || stencil_wrong;
  if (g_check.checks <= 5 || g_check.checks % 20 == 0 || (depth_wrong | stencil_wrong))
    REXLOG_INFO("[c2d check] {}: {}x{}, {} different stencil values; by the copy {} depths and {} stencils differ ({} checks wrong "
                "so far)", g_check.checks, g_check.w, g_check.h, kinds, depth_wrong, stencil_wrong, g_check.wrong);
}

} // namespace

namespace {
HostSurface *TransferSourceLocked(HostSurface *depth) {
  static const bool on = REXCVAR_GET(banjo_renut_color_to_depth);
  if (!on || g_pass.failed || !depth || !depth->depth || !depth->texture ||
      depth->samples != plume::RenderSampleCount::COUNT_1)
    return nullptr;
  HostSurface *color = ColorOverDepthLocked(depth);
  if (!color || !color->texture || color->write_seq <= depth->write_seq || color->write_seq == depth->transfer_seq ||
      color->samples != plume::RenderSampleCount::COUNT_1 || color->scale != depth->scale)
    return nullptr;
  return color;
}
}  // namespace

REXCVAR_DEFINE_BOOL(banjo_renut_diag_alias_writers, false, "Banjo/Diagnostics",
                    "fc4-nx (2026-11-16, hw36): each colour-to-depth transfer logs the draws into its colour view since "
                    "the last one (count, VS, PS and channel mask of the first four kinds)");
bool AliasWritersOn() {
  static const bool on = REXCVAR_GET(banjo_renut_diag_alias_writers);
  return on;
}

// fc4-nx (2026-11-12, hw28): see NoteStencilState (edram_transfer.h). Only grows.
std::atomic<uint32_t> g_stencil_bits{0};
std::atomic<uint64_t> g_stencil_passes{0}, g_stencil_passes_skipped{0};

void NoteStencilBits(uint32_t bits) {
  bits &= 0xFFu;
  if ((g_stencil_bits.load(std::memory_order_relaxed) | bits) != g_stencil_bits.load(std::memory_order_relaxed))
    g_stencil_bits.fetch_or(bits, std::memory_order_relaxed);
}

void NoteStencilState(uint32_t dc, uint32_t ref_mask, uint32_t ref_mask_bf) {
  if (!(dc & 1))
    return;  // the stencil off
  uint32_t bits = 0;
  // RB_DEPTHCONTROL: a face's function at 'func' (7 = always), its fail, pass and depth-fail operations from 'ops'
  // (0 keep, 1 zero, 2 replace, 3-7 increments, decrements, invert).
  const auto face = [&](uint32_t func, uint32_t ops, uint32_t rm) {
    const uint32_t ref = rm & 0xFF, read = (rm >> 8) & 0xFF, write = (rm >> 16) & 0xFF;
    if (((dc >> func) & 7) != 7)
      bits |= read;
    for (uint32_t k = 0; k < 3; ++k) {
      const uint32_t op = (dc >> (ops + 3 * k)) & 7;
      if (op == 2)
        bits |= ref & write;
      else if (op >= 3)
        bits |= write;
    }
  };
  face(8, 11, ref_mask);
  if (dc & 0x80)
    face(20, 23, ref_mask_bf);
  NoteStencilBits(bits);
}

void NoteStencilClear(uint32_t value) { NoteStencilBits(value); }

void NoteStencilUse(HostSurface *depth, uint32_t dc, uint32_t ref_mask, uint32_t ref_mask_bf) {
  if (!depth || !(dc & 1))
    return;
  uint32_t bits = 0;
  // Compare functions 0 (never) and 7 (always) read nothing; operations 3, 4, 6, 7 (increments and decrements, with
  // saturation or wrapping) depend on every bit they write; keep, zero, replace and invert on none of the old value
  // that a test does not read already.
  const auto face = [&](uint32_t func, uint32_t ops, uint32_t rm) {
    const uint32_t read = (rm >> 8) & 0xFF, write = (rm >> 16) & 0xFF;
    const uint32_t f = (dc >> func) & 7;
    if (f != 0 && f != 7)
      bits |= read;
    for (uint32_t k = 0; k < 3; ++k) {
      const uint32_t op = (dc >> (ops + 3 * k)) & 7;
      if (op >= 3 && op != 5)
        bits |= write;
    }
  };
  face(8, 11, ref_mask);
  if (dc & 0x80)
    face(20, 23, ref_mask_bf);
  depth->stencil_needed_bits |= uint8_t(bits);
}

bool ColorToDepthDueLocked(HostSurface *depth) {
  return TransferSourceLocked(depth) != nullptr;
}

// fc4-nx (2026-11-16, hw37, banjo_renut_color_to_depth_copy)
bool RestoreCopyOn() {
  static const bool on = REXCVAR_GET(banjo_renut_color_to_depth_copy);
  return on && banjo::renut_gpu::g_ab_off.load(std::memory_order_relaxed) != 236;
}
bool RestoreSkipOn() {
  static const bool on = REXCVAR_GET(banjo_renut_restore_skip_draw);
  return on && RestoreCopyOn() && banjo::renut_gpu::g_ab_off.load(std::memory_order_relaxed) != 238;
}
namespace {
bool RestorePs(uint64_t hash) {
  static const std::vector<uint64_t> list = [] {
    std::vector<uint64_t> out;
    const std::string v = REXCVAR_GET(banjo_renut_depth_restore_ps);
    size_t at = 0;
    while (at < v.size()) {
      const size_t end = std::min(v.find(',', at), v.size());
      if (end > at)
        out.push_back(std::strtoull(v.substr(at, end - at).c_str(), nullptr, 16));
      at = end + 1;
    }
    return out;
  }();
  return hash && std::find(list.begin(), list.end(), hash) != list.end();
}
uint64_t g_restore_copies = 0, g_restore_same = 0, g_restore_not = 0, g_restore_kept = 0;
// Where the restore's words came from: the depth target resolved, unchanged since (or the target itself), or the
// image kept at that resolve (HostTexture::restore_depth); neither: 'why' says why.
struct RestoreSource {
  HostSurface *surface = nullptr;
  HostTexture *kept = nullptr;
  HostTexture *image = nullptr;  // fc4-nx (2026-12-23, fc4_restore_swap): its restore_image
};
RestoreSource RestoreCopySourceLocked(const HostSurface *color, const HostSurface *depth, const char *&why) {
  HostTexture *t = color->restore_src;
  why = "no restore draw";
  if (!t || color->restore_seq != color->write_seq)
    return {};
  why = "not all channels written";
  if (color->written_channels != 0xFu)
    return {};
  why = "the resolve changed";
  if (!IsDepthWordsDestinationLocked(t) || t->resolve_signature != color->restore_sig || t->depth_skipped)
    return {};
  why = "a part resolved";
  if (t->last_dest_x || t->last_dest_y || t->last_src[0] || t->last_src[1] || t->last_src[2] != int32_t(depth->width) ||
      t->last_src[3] != int32_t(depth->height) || t->width != depth->width || t->height != depth->height)
    return {};
  HostSurface *s = SurfaceByGenerationLocked(t->last_source_generation);
  const bool same_kind = s && s->depth && s->texture && s->format == depth->format && s->samples == depth->samples &&
                         s->scale == depth->scale && s->width == depth->width && s->height == depth->height &&
                         (s->format_word & 0x3F) == (depth->format_word & 0x3F);
  if (same_kind && s->writes == t->last_source_writes && !s->restore_hole_x)
    return {s, nullptr};
  // fc4-nx (2026-12-23, fc4_restore_swap): the source's own image, given at its clear.
  if (const DepthImage *i = t->restore_image.get();
      i && i->texture && t->restore_image_sig &&
      (t->restore_image_sig == t->resolve_signature || color->restore_skipped) && i->format == depth->format &&
      i->samples == depth->samples && i->host_width == depth->scale.Size(depth->width) &&
      i->host_height == depth->scale.Size(depth->height))
    return {nullptr, nullptr, t};
  // hw38: the image kept at that resolve, of the depth target's format, size and samples.
  const HostTexture *k = t->restore_depth.get();
  if (k && k->texture && t->restore_depth_sig && t->restore_depth_sig == t->resolve_signature &&
      k->host_format == depth->format && t->restore_depth_samples == depth->samples &&
      k->alloc_width == depth->scale.Size(depth->width) && k->alloc_height == depth->scale.Size(depth->height) &&
      k->scale == depth->scale)
    return {nullptr, t->restore_depth.get()};
  // hw41: a restore whose draw was left out has no words in the view: the image kept at the resolve is the depth it
  // restores (its signature was the destination's at the draw).
  if (color->restore_skipped && k && k->texture && k->host_format == depth->format &&
      t->restore_depth_samples == depth->samples && k->alloc_width == depth->scale.Size(depth->width) &&
      k->alloc_height == depth->scale.Size(depth->height))
    return {nullptr, t->restore_depth.get()};
  why = !s ? "the source is gone" : !same_kind ? "another kind of source" : "the source changed, no image kept";
  return {};
}
}  // namespace

// fc4-nx (2026-12-23)
bool RestoreSwapOn() {
  static const bool on = REXCVAR_GET(fc4_restore_swap);
  return on && IsDeko3D() && RestoreCopyOn() && banjo::renut_gpu::g_ab_off.load(std::memory_order_relaxed) != 254;
}
bool RestoreImageCurrent(const HostTexture *t) {
  if (t->restore_image && t->restore_image->texture && t->restore_image_sig && t->restore_image_sig == t->resolve_signature)
    return true;
  // The target still has it: resolved and not written since.
  const HostSurface *s = t->restore_from;
  return s && !s->restore_hole_x && s->generation == t->restore_from_generation && s->writes == t->restore_from_writes &&
         s->generation == t->last_source_generation && s->writes == t->last_source_writes;
}

bool IsRestorePs(uint64_t ps_hash) {
  return RestorePs(ps_hash);
}

void NoteRestoreDraw(HostSurface *color, uint64_t ps_hash, uint32_t mask, uint32_t color_count, uint32_t alpha_func,
                     const BindEffects *fx, uint32_t texture_mask) {
  if (mask != 0xFu || color_count != 1 || alpha_func != 7 || !fx || !RestoreCopyOn() || !RestorePs(ps_hash))
    return;
  HostTexture *src = nullptr;
  for (uint32_t bits = texture_mask; bits; bits &= bits - 1) {
    HostTexture *t = DepthWordsDestinationOfLocked(fx[std::countr_zero(bits)]);
    if (t && src && t != src)
      return;
    if (t)
      src = t;
  }
  if (!src || !IsDepthWordsDestinationLocked(src))
    return;
  src->restore_wanted = true;  // hw38: its resolves keep the source's image (SnapshotRestoreDepthLocked)
  color->restore_last = src;  // hw41: what the next restore draw into this view may leave out
  color->restore_last_va = color->restore_pending_va;
  color->restore_skipped = false;
  color->restore_src = src;
  color->restore_sig = src->resolve_signature;
  color->restore_seq = color->write_seq;
}

bool ColorToDepthBeforeBindLocked(HostSurface *depth) {
  HostSurface *color = TransferSourceLocked(depth);
  if (!color)
    return false;
  VideoState &s = State();
  if (!s.command_list)
    return false;
  const bool stencil = plume::RenderFormatIsStencil(depth->format);
  // fc4-nx (2026-11-16, hw37, banjo_renut_color_to_depth_copy): the words are the restore of an unchanged depth target's
  // whole resolve: that target's image, copied (or, the same target, nothing to do).
  if (color->restore_src && RestoreCopyOn()) {
    const u32 restore_va = color->restore_src->guest_va;  // (restore_src is cleared below)
    const char *why = "";
    const RestoreSource rs = RestoreCopySourceLocked(color, depth, why);
    HostSurface *src = rs.surface;
    static uint32_t logged = 0;
    if (rs.image || rs.kept || src)
      ++color->restore_src->restore_uses;
    if (rs.image) {  // fc4-nx (2026-12-23, fc4_restore_swap)
      HostTexture *t = rs.image;
      static const uint32_t kSwapLabel = gpu_profile::Label("colour to depth (restore given)");
      gpu_profile::Mark(s, kSwapLabel);
      if (RestoreSwapOn() && t->restore_uses_last <= 1 && t->restore_uses <= 1) {
        RestoreSwapConsumeLocked(depth, t);
      } else {
        TransitionDepthImageLocked(*t->restore_image, plume::RenderTextureLayout::COPY_SOURCE);
        TransitionSurfaceLocked(depth, plume::RenderTextureLayout::COPY_DEST);
        const plume::RenderBox box(0, 0, int32_t(t->restore_image->host_width), int32_t(t->restore_image->host_height));
        s.command_list->copyTextureRegion(plume::RenderTextureCopyLocation::Subresource(depth->texture.get(), 0, 0),
                                          plume::RenderTextureCopyLocation::Subresource(t->restore_image->texture.get(), 0, 0),
                                          0, 0, 0, &box);
        ++depth->writes;
      }
#if defined(PLUME_DEKO3D)
      plume::Deko3DInvalidateZcull(s.command_list);
#endif
      if (stencil)
        depth->stencil_used = true;
      color->written_channels = 0;
      color->alias_draws = color->alias_kinds = 0;
      color->restore_src = nullptr;
      color->restore_skipped = false;
      depth->write_seq = NextSurfaceWriteSeq();
      depth->transfer_seq = color->write_seq;
      depth->restored_from_seq = std::max(depth->restored_from_seq, color->write_seq);
      return true;
    }
    if (src || rs.kept) {
      static const uint32_t kCopyLabel = gpu_profile::Label("colour to depth (restore copied)");
      gpu_profile::Mark(s, kCopyLabel);
      if (src != depth) {
        plume::RenderTexture *from = rs.kept ? rs.kept->texture.get() : src->texture.get();
        if (rs.kept)
          TransitionTextureLocked(rs.kept, plume::RenderTextureLayout::COPY_SOURCE);
        else
          TransitionSurfaceLocked(src, plume::RenderTextureLayout::COPY_SOURCE);
        TransitionSurfaceLocked(depth, plume::RenderTextureLayout::COPY_DEST);
        const uint32_t w = depth->scale.Size(depth->width), h = depth->scale.Size(depth->height);
        const plume::RenderBox box(0, 0, int32_t(w), int32_t(h));
        s.command_list->copyTextureRegion(plume::RenderTextureCopyLocation::Subresource(depth->texture.get(), 0, 0),
                                          plume::RenderTextureCopyLocation::Subresource(from, 0, 0), 0, 0, 0, &box);
#if defined(PLUME_DEKO3D)
        plume::Deko3DInvalidateZcull(s.command_list);
#endif
        ++(rs.kept ? g_restore_kept : g_restore_copies);
      } else {
        ++g_restore_same;
      }
      if (stencil)
        depth->stencil_used = true;
      color->written_channels = 0;
      color->alias_draws = color->alias_kinds = 0;
      color->restore_src = nullptr;
      color->restore_skipped = false;
      ++depth->writes;
      depth->write_seq = NextSurfaceWriteSeq();
      depth->transfer_seq = color->write_seq;
      depth->restored_from_seq = std::max(depth->restored_from_seq, color->write_seq);
      const uint64_t n = g_restore_copies + g_restore_same + g_restore_kept;
      if (logged < 6 || (n & (n - 1)) == 0) {
        ++logged;
        RGPU_INFO("[renut] colour to depth into {:08X} ({}x{}, EDRAM {:03X}): the restore of {:08X}'s resolve, "
                  "{} ({} copied from the target, {} from the image kept, {} the same target, {} decoded so far; "
                  "banjo_renut_color_to_depth_copy)", depth->guest_va, depth->width, depth->height,
                  u32(depth->key & 0xFFF), restore_va,
                  rs.kept ? "copied from the image kept at the resolve" : src != depth ? "copied from it" : "already there",
                  g_restore_copies, g_restore_kept, g_restore_same, g_restore_not);
      }
      return true;
    }
    ++g_restore_not;
    if (color->restore_skipped) {  // hw41: its draw was left out and no image can stand for it (not expected)
      color->restore_skipped = false;
      RGPU_ERROR("[renut] colour to depth into {:08X}: the restore draw was left out but no kept image fits ({}): "
                 "the depth decoded from a view without its words (banjo_renut_restore_skip_draw)", depth->guest_va,
                 why);
    }
    if (logged < 12 || (g_restore_not & (g_restore_not - 1)) == 0) {
      ++logged;
      RGPU_INFO("[renut] colour to depth into {:08X} ({}x{}, EDRAM {:03X}): a restore draw's words decoded: {} "
                "(banjo_renut_color_to_depth_copy, {} so far)", depth->guest_va, depth->width, depth->height,
                u32(depth->key & 0xFFF), why, g_restore_not);
    }
  }
  plume::RenderPipeline *depth_pipeline = Pipeline(s, depth->format, 0);
  if (!depth_pipeline)
    return false;
  const uint32_t source_slot = SurfaceSampleSlotLocked(color);
  if (source_slot == kInvalidDescriptor)
    return false;
  auto &fb = g_pass.framebuffers[depth];
  if (!fb.second || fb.first != depth->generation) {
    fb.second = s.device->createFramebuffer(plume::RenderFramebufferDesc(nullptr, 0, depth->texture.get()));
    fb.first = depth->generation;
    if (!fb.second)
      return false;
  }
  if (REXCVAR_GET(banjo_renut_diag_color_to_depth))
    ProbeWordsLocked(s, color);
  static const uint32_t kLabel = gpu_profile::Label("colour to depth");
  // fc4-nx (2026-11-16, hw36): by size in the per-shader breakdown (banjo_renut_diag_gpu_shaders)
  gpu_profile::Mark(s, gpu_profile::Timed()
                           ? gpu_profile::Label(fmt::format("colour to depth {}x{}", depth->width, depth->height))
                           : kLabel);
  TransitionSurfaceLocked(color, plume::RenderTextureLayout::SHADER_READ);
  TransitionSurfaceLocked(depth, plume::RenderTextureLayout::DEPTH_WRITE);
  plume::RenderCommandList *cmd = s.command_list;
  const uint32_t width = std::min(depth->scale.Size(depth->width), color->scale.Size(color->width));
  const uint32_t height = std::min(depth->scale.Size(depth->height), color->scale.Size(color->height));
  UtilityPush push{};
  push.translate[0] = float(width);
  push.translate[1] = float(height);
  push.texture_index = source_slot;
  push.sampler_index = kPointClampSamplerSlot;
  // D3DFMT_D24FS8 (GPU texture format 24_8_FLOAT) stores 20e4 float depth.
  push.param0 = (depth->format_word & 0x3F) == 23 ? 1.0f : 0.0f;
  push.param1 = -1.0f;
  // fc4-nx (2026-11-12, banjo_renut_color_to_depth_swap): 32-bit single-sampled views: 80-sample tiles.
  static const bool swap = REXCVAR_GET(banjo_renut_color_to_depth_swap);
  if (swap && depth->samples == plume::RenderSampleCount::COUNT_1 && color->samples == plume::RenderSampleCount::COUNT_1)
    push.scale[0] = 40.0f * float(depth->scale.Size(depth->width)) / float(std::max(depth->width, 1u));
  cmd->setGraphicsPipelineLayout(s.utility_layout.get());
  cmd->setGraphicsDescriptorSet(s.texture_set.get(), 0);
  cmd->setGraphicsDescriptorSet(s.sampler_set.get(), 1);
  cmd->setFramebuffer(fb.second.get());
  cmd->setViewports(plume::RenderViewport(0.0f, 0.0f, float(width), float(height)));
  cmd->setScissors(plume::RenderRect(0, 0, int32_t(width), int32_t(height)));
  // fc4-nx (2026-11-12, banjo_renut_color_to_depth_mask): only the bytes written since the last transfer.
  static const bool by_mask = REXCVAR_GET(banjo_renut_color_to_depth_mask);
  const u32 channels = by_mask && color->written_channels ? color->written_channels : 0xFu;
  color->written_channels = 0;
  // fc4-nx (2026-11-16, hw36, banjo_renut_diag_alias_writers)
  if (renut::gpu::AliasWritersOn()) {
    static uint32_t logged = 0;
    static uint64_t seen = 0;
    if (logged < 40 || (++seen & 511) == 0) {
      ++logged;
      std::string kinds;
      for (u32 k = 0; k < color->alias_kinds; ++k)
        kinds += fmt::format("{}VS {:016X} PS {:016X} mask {:X}", k ? "; " : "", color->alias_vs[k], color->alias_ps[k],
                             color->alias_mask[k]);
      RGPU_INFO("[renut] colour to depth into {:08X} ({}x{}, EDRAM {:03X}) from {:08X}: channels {:X}, {} draws since "
                "the last ({} kinds{}{}) (banjo_renut_diag_alias_writers)", depth->guest_va, depth->width,
                depth->height, u32(depth->key & 0xFFF), color->guest_va, channels, color->alias_draws,
                color->alias_kinds, kinds.empty() ? "" : ": ", kinds);
    }
  }
  color->alias_draws = color->alias_kinds = 0;
  // fc4-nx (2026-12-23, fc4_stencil_copy)
  bool by_copy = false;
  if (stencil && (channels & 1) && depth->format == plume::RenderFormat::D32_FLOAT_S8_UINT && StencilCopyOn()) {
    static const bool bits = REXCVAR_GET(banjo_renut_color_to_depth_stencil_bits);
    static const bool target = REXCVAR_GET(banjo_renut_color_to_depth_target_bits);
    const uint32_t wanted = (bits ? g_stencil_bits.load(std::memory_order_relaxed) : 0xFFu) &
                            (target && depth->stencil_transfers >= 2 ? uint32_t(depth->stencil_needed_bits) : 0xFFu);
    by_copy = __builtin_popcount(wanted) + ((channels & 0xE) ? 1 : 0) >= 3;
  }
  const int32_t check_every = REXCVAR_GET(fc4_diag_stencil_check);
  static uint32_t check_turn = 0;
  bool check = false;
  if (check_every > 0) [[unlikely]] {
    StencilCheckReadLocked();
    check = by_copy && !(channels & 0xE) && !g_check.pending && ++check_turn % uint32_t(check_every) == 0;
  }
  if (by_copy && !check && DepthStencilByCopyLocked(s, depth, push, (channels & 0xE) != 0, width, height)) {
    ++depth->stencil_transfers;
    depth->stencil_used = true;
  } else {
  if (channels & 0xE) {
    cmd->setPipeline(depth_pipeline);
    cmd->setGraphicsPushConstants(0, &push, 0, sizeof(push));
    cmd->drawInstanced(3, 1, 0, 0);
  }
  if (stencil && (channels & 1)) {
    cmd->clearDepthStencil(false, true, 0.0f, 0);
    // fc4-nx (2026-11-12, hw28, banjo_renut_color_to_depth_stencil_bits): a bit no game draw sets or tests and no clear
    // holds stays 0, as this clear leaves it.
    static const bool by_bits = REXCVAR_GET(banjo_renut_color_to_depth_stencil_bits);
    uint32_t wanted = by_bits ? g_stencil_bits.load(std::memory_order_relaxed) : 0xFFu;
    // fc4-nx (2026-11-13, hw29b, banjo_renut_color_to_depth_target_bits): the bits this target's draws look at
    static const bool by_target = REXCVAR_GET(banjo_renut_color_to_depth_target_bits);
    if (by_target && depth->stencil_transfers >= 2)
      wanted &= depth->stencil_needed_bits;
    static uint32_t target_logged = 0;
    if (depth->stencil_transfers == 2 && target_logged++ < 16)
      RGPU_INFO("[renut] colour to depth into {:08X} ({}x{}, EDRAM {:03X}): its draws look at stencil bits {:02X}, the "
                "game's at {:02X}: {} of 8 passes (banjo_renut_color_to_depth_target_bits)", depth->guest_va,
                depth->width, depth->height, u32(depth->key & 0xFFF), depth->stencil_needed_bits,
                g_stencil_bits.load(std::memory_order_relaxed), __builtin_popcount(wanted));
    ++depth->stencil_transfers;
    for (uint32_t bit = 0; bit < 8; ++bit) {
      if (!(wanted & (1u << bit))) {
        g_stencil_passes_skipped.fetch_add(1, std::memory_order_relaxed);
        continue;
      }
      g_stencil_passes.fetch_add(1, std::memory_order_relaxed);
      plume::RenderPipeline *pipeline = Pipeline(s, depth->format, 1 + bit);
      if (!pipeline)
        break;
      push.param1 = float(bit);
      cmd->setPipeline(pipeline);
      cmd->setGraphicsPushConstants(0, &push, 0, sizeof(push));
      cmd->drawInstanced(3, 1, 0, 0);
    }
    depth->stencil_used = true;
  }
  if (check) [[unlikely]] {
    StencilCheckCopyLocked(s, depth, 0, width, height);
    TransitionSurfaceLocked(depth, plume::RenderTextureLayout::DEPTH_WRITE);
    cmd->setFramebuffer(fb.second.get());
    cmd->clearDepthStencil(false, true, 0.0f, 0x5A);  // a copy that writes nothing is seen
    if (DepthStencilByCopyLocked(s, depth, push, false, width, height)) {
      StencilCheckCopyLocked(s, depth, 1, width, height);
      g_check.pending = g_check.buffer[0] && g_check.buffer[1];
      g_check.frame = TextureFrameLocked();
    }
  }
  }
#if defined(PLUME_DEKO3D)
  plume::Deko3DInvalidateZcull(cmd);  // fc4-nx (2026-11-12): the depth written by the shader, unseen by Zcull
#endif
  ++depth->writes;
  depth->write_seq = NextSurfaceWriteSeq();
  depth->transfer_seq = color->write_seq;
  // fc4-nx (2026-11-12, ultimate base): the base's EDRAM depth restore (sasrt_renut_depth_restore) sees this colour
  // write as restored and leaves the depth as the transfer decoded it.
  depth->restored_from_seq = std::max(depth->restored_from_seq, color->write_seq);
  static uint32_t logged = 0;
  static uint64_t transfers = 0;  // fc4-nx (2026-11-12, hw28): and at each power of two, with the stencil passes
  ++transfers;
  if ((transfers & (transfers - 1)) == 0 && transfers >= 16)
    RGPU_INFO("[renut] colour to depth: {} transfers so far; stencil passes {} drawn, {} not (bits {:02X}: "
              "banjo_renut_color_to_depth_stencil_bits)", transfers, g_stencil_passes.load(std::memory_order_relaxed),
              g_stencil_passes_skipped.load(std::memory_order_relaxed), g_stencil_bits.load(std::memory_order_relaxed));
  if (logged++ < 4 || banjo::renut_gpu::ResolveTraceOn())  // fc4-nx (2026-11-12): every one in a traced frame
    RGPU_INFO("[renut] depth target {:08X} ({}x{}, EDRAM {:03X}) takes the words of colour target {:08X} ({}x{}, host "
              "format {}, channels {:X}) over its EDRAM (banjo_renut_color_to_depth)", depth->guest_va, depth->width,
              depth->height, u32(depth->key & 0xFFF), color->guest_va, color->width, color->height,
              u32(color->format), channels);
  return true;
}

} // namespace renut::gpu
