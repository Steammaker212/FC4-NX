// banjo-nx (2026-10-21, internal resolution, the user's request: 648p handheld, 900p docked, the HUD at the display's
// resolution; sa2-nx and Peggle 2 switch their resolution by the console's mode too).
//
// An emulator trace of a gameplay frame: the 3D scene into a 1280x720 target, depth of field into a second one, the bloom
// chain, the final composite (pixel shader 981A6A58F2ABFA42) into that second target, then the HUD over it (alpha-blended
// quads without the depth or stencil test) and its resolve to the front buffer. Every target of the frame is drawn at the
// internal resolution (surfaces.cpp, LatchResolutionScaleLocked; the post-processing buffers and shadow maps keep the
// console's sizes); right after the composite and SMAA (render/smaa.cpp) one full-screen pass scales the composite's
// target into its UI target at the display's resolution (shaders/host/ui_upscale_ps.hlsl: bilinear, one sample a pixel,
// the user's choice in every config; ui_upscale_bicubic_ps.hlsl with banjo_renut_upscale_filter 1; fc4-nx 2026-11-12:
// with 3, ui_upscale_easu_ps.hlsl into a texture at the display's size, then ui_upscale_rcas_ps.hlsl; hw25: with 2,
// ui_upscale_easu_lite_ps.hlsl, the same idea in one pass and 5 fetches), and the rest of the
// frame's lookups of that target answer the UI target
// (RedirectToUiSurfaceLocked): the HUD, its clears and the resolve to the front buffer, which the present shows as it is.
// Recorded like render/smaa.cpp: the utility layout, its bindless tables and push block.
#include "renut_engine/gpu/render/ui_scale.h"

#include <cmath>
#include <memory>
#include <unordered_map>

#include <plume_render_interface.h>

#include "renut_engine/gpu/backend/backend.h"
#include "renut_engine/gpu/backend/gpu_profile.h"
#include "renut_engine/gpu/backend/video.h"
#include "renut_engine/gpu/banjo_renut_tuning.h"
#include "renut_engine/gpu/log.h"
#include "renut_engine/gpu/render/surfaces.h"

#include "host_shaders/smaa_vs.spirv.h"
#include "host_shaders/ui_depth_upscale_ps.spirv.h"
#include "host_shaders/ui_upscale_bicubic_ps.spirv.h"
#include "host_shaders/ui_upscale_easu_lite_ps.spirv.h"
#include "host_shaders/ui_upscale_easu_ps.spirv.h"
#include "host_shaders/ui_upscale_ps.spirv.h"
#include "host_shaders/ui_upscale_rcas_ps.spirv.h"
#if defined(PLUME_DEKO3D)
#include "host_shaders/smaa_vs.deko3d.h"
#include "host_shaders/ui_depth_upscale_ps.deko3d.h"
#include "host_shaders/ui_upscale_bicubic_ps.deko3d.h"
#include "host_shaders/ui_upscale_easu_lite_ps.deko3d.h"
#include "host_shaders/ui_upscale_easu_ps.deko3d.h"
#include "host_shaders/ui_upscale_ps.deko3d.h"
#include "host_shaders/ui_upscale_rcas_ps.deko3d.h"
#endif
#if defined(_WIN32)
#include "host_shaders/smaa_vs.dxil.h"
#include "host_shaders/ui_depth_upscale_ps.dxil.h"
#include "host_shaders/ui_upscale_bicubic_ps.dxil.h"
#include "host_shaders/ui_upscale_easu_lite_ps.dxil.h"
#include "host_shaders/ui_upscale_easu_ps.dxil.h"
#include "host_shaders/ui_upscale_ps.dxil.h"
#include "host_shaders/ui_upscale_rcas_ps.dxil.h"
#endif

namespace renut::gpu {
namespace {

struct UiScalePass {
  bool failed = false;  // a shader could not be made: the HUD stays at the internal resolution
  // bilinear, bicubic, FSR's EASU and RCAS (filter 3), the one-pass FSR (filter 2; banjo_renut_upscale_filter)
  std::unique_ptr<plume::RenderShader> vs, ps[5];
  // fc4-nx (2026-11-12, filter 3): the EASU pass's texture at the display's size, its view, slot, layout, framebuffer.
  std::unique_ptr<plume::RenderTexture> fsr_texture;
  std::unique_ptr<plume::RenderTextureView> fsr_view;
  uint32_t fsr_slot = kInvalidDescriptor;
  plume::RenderTextureLayout fsr_layout = plume::RenderTextureLayout::UNKNOWN;
  std::unique_ptr<plume::RenderFramebuffer> fsr_framebuffer;
  uint32_t fsr_width = 0, fsr_height = 0;
  plume::RenderFormat fsr_format = plume::RenderFormat::UNKNOWN;
  bool fsr_failed = false;
  std::unordered_map<uint32_t, std::unique_ptr<plume::RenderPipeline>> pipelines;  // by the target's format and filter
  // The UI target's framebuffer, for the surface and generation it was made for.
  const HostSurface *target = nullptr;
  uint64_t target_generation = 0;
  std::unique_ptr<plume::RenderFramebuffer> framebuffer;
  // The depth pass (UiDepthAfterCompositeLocked): its shader, pipelines by the depth format, framebuffer.
  std::unique_ptr<plume::RenderShader> depth_ps;
  std::unordered_map<uint32_t, std::unique_ptr<plume::RenderPipeline>> depth_pipelines;
  const HostSurface *depth_target = nullptr;
  uint64_t depth_generation = 0;
  std::unique_ptr<plume::RenderFramebuffer> depth_framebuffer;
  bool depth_failed = false;
};
UiScalePass g_pass;

plume::RenderPipeline *Pipeline(VideoState &s, plume::RenderFormat format, uint32_t filter) {
  UiScalePass &p = g_pass;
  if (!p.vs) {
    p.vs = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(smaa_vs), "smaa_vs");
    p.ps[0] = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(ui_upscale_ps), "ui_upscale_ps");
    p.ps[1] = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(ui_upscale_bicubic_ps), "ui_upscale_bicubic_ps");
    p.ps[2] = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(ui_upscale_easu_ps), "ui_upscale_easu_ps");
    p.ps[3] = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(ui_upscale_rcas_ps), "ui_upscale_rcas_ps");
    p.ps[4] = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(ui_upscale_easu_lite_ps), "ui_upscale_easu_lite_ps");
    if (!p.ps[2] || !p.ps[3] || !p.ps[4])
      p.fsr_failed = true;  // fc4-nx (2026-11-12): bilinear instead
    if (!p.vs || !p.ps[0] || !p.ps[1]) {
      p.failed = true;
      RGPU_WARN("[renut] the upscale's shaders could not be made: the HUD stays at the internal resolution");
      return nullptr;
    }
  }
  auto &pipeline = p.pipelines[uint32_t(format) << 3 | filter];
  if (!pipeline) {
    plume::RenderGraphicsPipelineDesc desc;
    desc.pipelineLayout = s.utility_layout.get();
    desc.vertexShader = p.vs.get();
    desc.pixelShader = p.ps[filter].get();
    desc.primitiveTopology = plume::RenderPrimitiveTopology::TRIANGLE_LIST;
    desc.cullMode = plume::RenderCullMode::NONE;
    desc.renderTargetCount = 1;
    desc.renderTargetFormat[0] = format;
    desc.renderTargetBlend[0] = plume::RenderBlendDesc::Copy();
    desc.depthTargetFormat = plume::RenderFormat::UNKNOWN;
    pipeline = s.device->createGraphicsPipeline(desc);
    if (!pipeline) {
      p.failed = true;
      RGPU_WARN("[renut] the upscale's pipeline could not be made: the HUD stays at the internal resolution");
      return nullptr;
    }
    pipeline->setName("renut UI upscale");
  }
  return pipeline.get();
}

// fc4-nx (2026-11-12, banjo_renut_upscale_filter 3): the EASU pass's texture, made again for another size or format.
bool FsrTexture(VideoState &s, uint32_t width, uint32_t height, plume::RenderFormat format) {
  UiScalePass &p = g_pass;
  if (p.fsr_texture && p.fsr_framebuffer && p.fsr_width == width && p.fsr_height == height && p.fsr_format == format)
    return true;
  p.fsr_framebuffer.reset();
  if (p.fsr_slot != kInvalidDescriptor)
    Video::FreeTextureSlotLocked(p.fsr_slot);
  p.fsr_slot = kInvalidDescriptor;
  p.fsr_view.reset();
  p.fsr_texture = s.device->createTexture(plume::RenderTextureDesc::ColorTarget(width, height, format));
  p.fsr_layout = plume::RenderTextureLayout::UNKNOWN;
  p.fsr_width = width;
  p.fsr_height = height;
  p.fsr_format = format;
  if (!p.fsr_texture)
    return false;
  p.fsr_texture->setName("renut FSR upscale");
  p.fsr_view = p.fsr_texture->createTextureView(plume::RenderTextureViewDesc::Texture2D(format));
  if (!p.fsr_view)
    return false;
  p.fsr_slot = Video::AllocateTextureSlotLocked();
  if (p.fsr_slot == kInvalidDescriptor)
    return false;
  Video::SetTextureSlotLocked(p.fsr_slot, p.fsr_texture.get(), p.fsr_view.get());
  const plume::RenderTexture *colors[1] = {p.fsr_texture.get()};
  p.fsr_framebuffer = s.device->createFramebuffer(plume::RenderFramebufferDesc(colors, 1, nullptr));
  if (p.fsr_framebuffer)
    RGPU_INFO("[renut] FSR upscale: its texture at {}x{} (banjo_renut_upscale_filter 3)", width, height);
  return p.fsr_framebuffer != nullptr;
}

plume::RenderPipeline *DepthPipeline(VideoState &s, plume::RenderFormat format) {
  UiScalePass &p = g_pass;
  if (!p.depth_ps) {
    if (!p.vs)
      p.vs = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(smaa_vs), "smaa_vs");
    p.depth_ps = CreateHostShader(s.device.get(), RENUT_HOST_SHADER(ui_depth_upscale_ps), "ui_depth_upscale_ps");
    if (!p.vs || !p.depth_ps) {
      p.depth_failed = true;
      RGPU_WARN("[renut] the UI depth pass's shaders could not be made");
      return nullptr;
    }
  }
  auto &pipeline = p.depth_pipelines[uint32_t(format)];
  if (!pipeline) {
    plume::RenderGraphicsPipelineDesc desc;
    desc.pipelineLayout = s.utility_layout.get();
    desc.vertexShader = p.vs.get();
    desc.pixelShader = p.depth_ps.get();
    desc.primitiveTopology = plume::RenderPrimitiveTopology::TRIANGLE_LIST;
    desc.cullMode = plume::RenderCullMode::NONE;
    desc.renderTargetCount = 0;
    desc.depthTargetFormat = format;
    desc.depthEnabled = true;
    desc.depthWriteEnabled = true;
    desc.depthFunction = plume::RenderComparisonFunction::ALWAYS;
    pipeline = s.device->createGraphicsPipeline(desc);
    if (!pipeline) {
      p.depth_failed = true;
      RGPU_WARN("[renut] the UI depth pass's pipeline could not be made");
      return nullptr;
    }
    pipeline->setName("renut UI depth upscale");
  }
  return pipeline.get();
}

}  // namespace

HostSurface *UiDepthAfterCompositeLocked(HostSurface *depth) {
  VideoState &s = State();
  UiScalePass &p = g_pass;
  if (p.depth_failed || !UiRedirectedLocked() || !depth || !depth->depth || !depth->texture ||
      depth->samples != plume::RenderSampleCount::COUNT_1 || depth->scale == UiScale() || !s.command_list)
    return nullptr;
  plume::RenderPipeline *pipeline = DepthPipeline(s, depth->format);
  if (!pipeline)
    return nullptr;
  HostSurface *ui = UiDepthSurfaceLocked(depth);
  const uint32_t source_slot = SurfaceSampleSlotLocked(depth);
  if (!ui || source_slot == kInvalidDescriptor)
    return nullptr;
  if (p.depth_target != ui || p.depth_generation != ui->generation || !p.depth_framebuffer) {
    p.depth_framebuffer = s.device->createFramebuffer(plume::RenderFramebufferDesc(nullptr, 0, ui->texture.get()));
    p.depth_target = ui;
    p.depth_generation = ui->generation;
    if (!p.depth_framebuffer)
      return nullptr;
  }
  static const uint32_t kLabel = gpu_profile::Label("UI depth upscale");
  gpu_profile::Mark(s, kLabel);
  plume::RenderCommandList *cmd = s.command_list;
  plume::RenderTextureBarrier barriers[2];
  uint32_t count = 0;
  if (depth->layout != plume::RenderTextureLayout::SHADER_READ) {
    barriers[count++] = plume::RenderTextureBarrier(depth->texture.get(), plume::RenderTextureLayout::SHADER_READ);
    depth->layout = plume::RenderTextureLayout::SHADER_READ;
  }
  if (ui->layout != plume::RenderTextureLayout::DEPTH_WRITE) {
    barriers[count++] = plume::RenderTextureBarrier(ui->texture.get(), plume::RenderTextureLayout::DEPTH_WRITE);
    ui->layout = plume::RenderTextureLayout::DEPTH_WRITE;
  }
  if (count)
    cmd->barriers(plume::RenderBarrierStage::GRAPHICS, nullptr, 0, barriers, count);
  const uint32_t source_width = depth->scale.Size(depth->width);
  const uint32_t source_height = depth->scale.Size(depth->height);
  const uint32_t width = ui->scale.Size(ui->width);
  const uint32_t height = ui->scale.Size(ui->height);
  UtilityPush push{};
  push.scale[0] = 1.0f / float(source_width);
  push.scale[1] = 1.0f / float(source_height);
  push.translate[0] = float(source_width);
  push.translate[1] = float(source_height);
  push.texture_index = source_slot;
  push.sampler_index = kPointClampSamplerSlot;
  cmd->setGraphicsPipelineLayout(s.utility_layout.get());
  cmd->setGraphicsDescriptorSet(s.texture_set.get(), 0);
  cmd->setGraphicsDescriptorSet(s.sampler_set.get(), 1);
  cmd->setFramebuffer(p.depth_framebuffer.get());
  // The stencil is not the scene's (a shader cannot write it): 0, as cleared.
  if (plume::RenderFormatIsStencil(ui->format))
    cmd->clearDepthStencil(false, true, 0.0f, 0);
  cmd->setViewports(plume::RenderViewport(0.0f, 0.0f, float(width), float(height)));
  cmd->setScissors(plume::RenderRect(0, 0, int32_t(width), int32_t(height)));
  cmd->setPipeline(pipeline);
  cmd->setGraphicsPushConstants(0, &push, 0, sizeof(push));
  cmd->drawInstanced(3, 1, 0, 0);
  ++ui->writes;
  RedirectDepthToUiLocked();
  banjo::renut_gpu::CountUiDepth(true);
  return ui;
}

bool UiScaleAfterCompositeLocked(HostSurface *surface) {
  NoteCompositeLocked();
  VideoState &s = State();
  if (g_pass.failed || !surface || surface->depth || !surface->texture ||
      surface->samples != plume::RenderSampleCount::COUNT_1 || surface->scale == UiScale() || UiRedirectedLocked() ||
      !s.command_list) {
    if (surface && surface->scale == UiScale())
      banjo::renut_gpu::CountUiUpscale(false);
    return false;
  }
  // The pixel shader (ps[]): 0 bilinear, 1 bicubic, 2 EASU then 3 RCAS (filter 3), 4 the one-pass FSR (filter 2).
  const int wanted = banjo::renut_gpu::UpscaleFilter();
  uint32_t filter = wanted >= 3 ? 2u : wanted == 2 ? 4u : wanted == 1 ? 1u : 0u;
  if (filter >= 2) {
    // fc4-nx (2026-11-12): the shaders made first (Pipeline), then whether the FSR ones were.
    if (!Pipeline(s, surface->format, 0))
      return false;
    if (g_pass.fsr_failed)
      filter = 0;  // no FSR shaders or texture: bilinear
  }
  plume::RenderPipeline *pipeline = Pipeline(s, surface->format, filter);
  if (!pipeline)
    return false;
  plume::RenderPipeline *rcas = filter == 2 ? Pipeline(s, surface->format, 3) : nullptr;
  if (filter == 2 && !rcas)
    return false;
  HostSurface *ui = UiSurfaceLocked(surface);
  const uint32_t source_slot = SurfaceSampleSlotLocked(surface);
  if (!ui || source_slot == kInvalidDescriptor)
    return false;
  UiScalePass &p = g_pass;
  if (p.target != ui || p.target_generation != ui->generation || !p.framebuffer) {
    const plume::RenderTexture *colors[1] = {ui->texture.get()};
    p.framebuffer = s.device->createFramebuffer(plume::RenderFramebufferDesc(colors, 1, nullptr));
    p.target = ui;
    p.target_generation = ui->generation;
    if (!p.framebuffer)
      return false;
  }
  static const uint32_t kLabel = gpu_profile::Label("UI upscale");
  gpu_profile::Mark(s, kLabel);
  plume::RenderCommandList *cmd = s.command_list;
  // One barrier for both (plume's deko3d back end merges a call's transitions). The UI target is not cleared: the pass
  // writes every pixel, without blending and with the whole write mask (a partial one would read the target back).
  plume::RenderTextureBarrier barriers[2];
  uint32_t count = 0;
  if (surface->layout != plume::RenderTextureLayout::SHADER_READ) {
    barriers[count++] = plume::RenderTextureBarrier(surface->texture.get(), plume::RenderTextureLayout::SHADER_READ);
    surface->layout = plume::RenderTextureLayout::SHADER_READ;
  }
  if (ui->layout != plume::RenderTextureLayout::COLOR_WRITE) {
    barriers[count++] = plume::RenderTextureBarrier(ui->texture.get(), plume::RenderTextureLayout::COLOR_WRITE);
    ui->layout = plume::RenderTextureLayout::COLOR_WRITE;
  }
  if (count)
    cmd->barriers(plume::RenderBarrierStage::GRAPHICS, nullptr, 0, barriers, count);

  const uint32_t source_width = surface->scale.Size(surface->width);
  const uint32_t source_height = surface->scale.Size(surface->height);
  const uint32_t width = ui->scale.Size(ui->width);
  const uint32_t height = ui->scale.Size(ui->height);
  // fc4-nx (2026-12-22): one stop less sharpening at 540 lines of 720, none less at 720: at full strength a 540-line
  // image's ground looked grainy (its fine contrast 10.3 against 8.7 at 720 lines).
  const float sharpness =
      std::exp2(-banjo::renut_gpu::FsrSharpness() - 4.0f * std::max(0.0f, 1.0f - float(source_height) / float(height)));
  // fc4-nx (2026-11-12, filter 3): EASU into the FSR texture, then RCAS from it into the UI target.
  const bool fsr = filter == 2 && FsrTexture(s, width, height, ui->format);
  if (filter == 2 && !fsr) {
    p.fsr_failed = true;
    RGPU_WARN("[renut] FSR upscale: its texture could not be made: bilinear from now on");
    pipeline = Pipeline(s, surface->format, 0);
    if (!pipeline)
      return false;
  }
  UtilityPush push{};
  push.scale[0] = 1.0f / float(source_width);
  push.scale[1] = 1.0f / float(source_height);
  push.translate[0] = float(source_width);
  push.translate[1] = float(source_height);
  push.texture_index = source_slot;
  push.sampler_index = kLinearClampSamplerSlot;
  if (filter == 4)  // fc4-nx (2026-11-12, hw25): the one-pass FSR's detail gain
    push.param0 = 1.0f + 0.5f * sharpness;
  cmd->setGraphicsPipelineLayout(s.utility_layout.get());
  cmd->setGraphicsDescriptorSet(s.texture_set.get(), 0);
  cmd->setGraphicsDescriptorSet(s.sampler_set.get(), 1);
  if (fsr && p.fsr_layout != plume::RenderTextureLayout::COLOR_WRITE) {
    const plume::RenderTextureBarrier to_write(p.fsr_texture.get(), plume::RenderTextureLayout::COLOR_WRITE);
    cmd->barriers(plume::RenderBarrierStage::GRAPHICS, nullptr, 0, &to_write, 1);
    p.fsr_layout = plume::RenderTextureLayout::COLOR_WRITE;
  }
  cmd->setFramebuffer(fsr ? p.fsr_framebuffer.get() : p.framebuffer.get());
  cmd->setViewports(plume::RenderViewport(0.0f, 0.0f, float(width), float(height)));
  cmd->setScissors(plume::RenderRect(0, 0, int32_t(width), int32_t(height)));
  cmd->setPipeline(pipeline);
  cmd->setGraphicsPushConstants(0, &push, 0, sizeof(push));
  cmd->drawInstanced(3, 1, 0, 0);
  if (fsr) {
    const plume::RenderTextureBarrier to_read(p.fsr_texture.get(), plume::RenderTextureLayout::SHADER_READ);
    cmd->barriers(plume::RenderBarrierStage::GRAPHICS, nullptr, 0, &to_read, 1);
    p.fsr_layout = plume::RenderTextureLayout::SHADER_READ;
    push.scale[0] = 1.0f / float(width);
    push.scale[1] = 1.0f / float(height);
    push.translate[0] = float(width);
    push.translate[1] = float(height);
    push.texture_index = p.fsr_slot;
    push.param0 = sharpness;
    cmd->setFramebuffer(p.framebuffer.get());
    cmd->setPipeline(rcas);
    cmd->setGraphicsPushConstants(0, &push, 0, sizeof(push));
    cmd->drawInstanced(3, 1, 0, 0);
  }

  ++ui->writes;  // banjo_renut_resolve_skip: the target changed
  RedirectToUiSurfaceLocked();
  banjo::renut_gpu::CountUiUpscale(true);
  return true;
}

}  // namespace renut::gpu
