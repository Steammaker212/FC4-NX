// The Direct3D library's most called setters, rewritten (2026-12-22). They run on the game's render job and its three
// recording threads, at every draw. In the recompiled form (first village, renut-m12, ms of CPU a frame): SetTexture
// 0.76, SetStreamSource 0.57, SetViewport 0.39, SetScissorRect 0.21, the window scissor's packets 0.21, SetIndices 0.17.
//
// What was removed:
// - 83F1F620 writes the window scissor (a packet for each tile when tiling) into the command ring. The renderer rewinds
//   that ring and never reads it (d3d_native.h, "The command ring is a stub"); the function changes nothing else than
//   the ring's write pointer. It returns at once.
// - the others: 6 to 12 registers saved to and read back from the guest stack at each call (byte swapped both ways),
//   words stored twice, six stores of the same dirty word.
// Device fields, resource fences, resource lists and dirty bits are the original's, in its order.
//
// The offsets are byte offsets into the D3D device (renut_engine/gpu/d3d/d3d_native.h, namespace off).
#include "native/fc4_native.h"

#include <cstring>

REX_EXTERN(__imp__sub_83F1F2A8);  // D3DDevice_SetTexture(device, sampler, texture, dirty bits of word 3)
REX_EXTERN(__imp__sub_83F21CC8);  // D3DDevice_SetStreamSource(device, stream, buffer, offset, stride, dirty bits of word 3)
REX_EXTERN(__imp__sub_83F21DE8);  // D3DDevice_SetIndices(device, index buffer)
REX_EXTERN(__imp__sub_83F22200);  // D3D::SetViewport(device, x, y, width, height, min z, max z)
REX_EXTERN(__imp__sub_83F21BD0);  // D3DDevice_SetScissorRect(device, rect)
REX_EXTERN(__imp__sub_83F1F620);  // the window scissor's packets (device, left, top, right, bottom)
REX_EXTERN(__imp__sub_83F29878);  // a recorded buffer's resource list: its next block; r3 = the first free entry

namespace {
using namespace fc4::native;

// Device fields.
constexpr uint32_t kDirtyStates = 0x10, kDirtyFetch = 0x18;  // m_Pending[2], [3], 64 bits each
constexpr uint32_t kFetch = 0x480;                           // texture fetch constants, 24 bytes each
constexpr uint32_t kVertexFetch = 0x6F0;                     // vertex fetch constants, 8 bytes each; stream s is 17 - s
constexpr uint32_t kWindowScissorTL = 0x28C4, kWindowScissorBR = 0x28C8;
constexpr uint32_t kVportXScale = 0x2908, kVportZScale = 0x2918;
constexpr uint32_t kFenceTag = 0x2B1C;       // 0 while the device records a command buffer
constexpr uint32_t kResourceListMask = 0x2B20;  // the resources (bits of their first word) a recorded buffer lists
constexpr uint32_t kFlags = 0x2B3C;
constexpr uint32_t kDeclStrides = 0x2FE8;
constexpr uint32_t kScissorEnable = 0x3000;
constexpr uint32_t kSamplerMaxLevel = 0x3044, kSamplerMinLevel = 0x305E;  // a byte a sampler
constexpr uint32_t kIndexBuffer = 0x320C, kRenderTargets = 0x3210, kDepthStencil = 0x3220;
constexpr uint32_t kStreamSources = 0x3224, kStreamStrides = 0x3268, kTextures = 0x3278;
constexpr uint32_t kViewport = 0x32E0, kScissorRect = 0x32FC;
constexpr uint32_t kTilingSurfaces = 0x3330, kTilingExtent = 0x34F4;
constexpr uint32_t kListNext = 0x3668, kListEnd = 0x366C;

[[gnu::always_inline]] inline void Or64(uint8_t* base, uint32_t at, uint64_t bits) {
  uint64_t v;
  std::memcpy(&v, At<const uint8_t>(base, at), 8);
  v |= __builtin_bswap64(bits);
  std::memcpy(At<uint8_t>(base, at), &v, 8);
  rex::memory::MarkStoreCards(at, 8);
}

// The library's GPU address of a CPU address.
[[gnu::always_inline]] inline uint32_t GpuPage(uint32_t address) { return ((address >> 20) + 0x200u) & 0x1000u; }

// The bound resource the device lets go: its fence, or an entry in the recorded buffer's resource list. 'spill' is the
// guest stack word the original makes the entry in: it leaves the entry's top bit as that word had it.
[[gnu::always_inline]] inline void ReleaseBound(PPCContext& ctx, uint8_t* base, uint32_t device, uint32_t resource,
                                               uint32_t spill) {
  if (!resource)
    return;
  if (const uint32_t fence = Load32(base, device + kFenceTag)) {
    Store32(base, resource + 8, fence);
    return;
  }
  if (!(Load32(base, device + kResourceListMask) & Load32(base, resource)))
    return;
  uint32_t entry = Load32(base, device + kListNext);
  if (entry >= Load32(base, device + kListEnd)) [[unlikely]] {
    const uint64_t r1 = ctx.r1.u64;
    ctx.r1.u64 = r1 - 0xC0;
    ctx.r3.u64 = device;
    __imp__sub_83F29878(ctx, base);
    ctx.r1.u64 = r1;
    entry = ctx.r3.u32;
  }
  const uint32_t word = ((resource >> 2) & 0x3FFFFFFFu) | (Load32(base, spill) & 0x80000000u);
  Store32(base, entry, word);
  Store32(base, entry + 4, 0xFFFFFFFFu);
  Store32(base, device + kListNext, entry + 8);
}

void SetTexture(PPCContext& ctx, uint8_t* base) {
  const uint32_t device = ctx.r3.u32, sampler = ctx.r4.u32, texture = ctx.r5.u32;
  const uint32_t fetch = device + kFetch + 24 * sampler;
  const uint32_t slot = device + kTextures + 4 * sampler;
  const uint32_t bound = Load32(base, slot);
  if (texture) {
    // The texture's fetch constant (its header's words 7 to 12) with the sampler's bits of the device's kept.
    uint32_t t[6], w[6];
    std::memcpy(t, At<const uint8_t>(base, texture + 0x1C), 24);
    std::memcpy(w, At<const uint8_t>(base, fetch), 24);
    for (uint32_t i = 0; i < 6; ++i) {
      t[i] = __builtin_bswap32(t[i]);
      w[i] = __builtin_bswap32(w[i]);
    }
    const uint32_t min_level = (t[4] >> 2) & 0xF, max_level = (t[4] >> 6) & 0xF;
    const uint32_t sampler_min = Load8(base, device + sampler + kSamplerMaxLevel);
    const uint32_t sampler_max = Load8(base, device + sampler + kSamplerMinLevel);
    uint32_t n[6];
    n[0] = (t[0] & ~0x003FFC00u) | (w[0] & 0x003FFC00u);
    n[1] = ((GpuPage(t[1]) + (t[1] & 0x1FFFFFFFu)) & ~0x800u) | (w[1] & 0x800u);
    n[2] = t[2];
    n[3] = (t[3] & ~0x7FF80000u) | (w[3] & 0x7FF80000u);
    n[4] = (w[4] & 0xFFFFFC03u) | (((min_level > sampler_min ? min_level : sampler_min) & 0xF) << 2) |
           (((max_level < sampler_max ? max_level : sampler_max) & 0xF) << 6);
    n[5] = ((GpuPage(t[5]) + (t[5] & 0x1FFFFE00u)) & ~0x1FFu) | (w[5] & 0x1FFu);
    for (uint32_t& v : n)
      v = __builtin_bswap32(v);
    std::memcpy(At<uint8_t>(base, fetch), n, 24);
    rex::memory::MarkStoreCards(fetch, 24);
    Or64(base, device + kDirtyFetch, ctx.r6.u64);
  } else {
    Store32(base, fetch, Load32(base, fetch) & ~3u);
  }
  Store32(base, slot, texture);
  ReleaseBound(ctx, base, device, bound, ctx.r1.u32 - 0x70);
}

void SetStreamSource(PPCContext& ctx, uint8_t* base) {
  const uint32_t device = ctx.r3.u32, stream = ctx.r4.u32, buffer = ctx.r5.u32, offset = ctx.r6.u32;
  const uint32_t stride = ctx.r7.u32 >> 2;
  if (buffer) {
    const uint32_t address = Load32(base, buffer + 0x18) + offset;
    const uint32_t constant = device + kVertexFetch + 8 * (17u - stream);
    Store32(base, constant, GpuPage(address) + (address & 0x1FFFFFFFu));
    Store32(base, constant + 4, Load32(base, buffer + 0x1C) - offset);
    Or64(base, device + kDirtyFetch, ctx.r8.u64);
  }
  const uint32_t slot = device + kStreamSources + 4 * stream;
  ReleaseBound(ctx, base, device, Load32(base, slot), ctx.r1.u32 - 0x40);
  Store32(base, slot, buffer);
  Store8(base, device + stream + kStreamStrides, uint8_t(stride));
  if (stride && stride != Load8(base, device + stream + kDeclStrides))
    Or64(base, device + kDirtyStates, 0x80000u);
}

void SetIndices(PPCContext& ctx, uint8_t* base) {
  const uint32_t device = ctx.r3.u32, buffer = ctx.r4.u32;
  ReleaseBound(ctx, base, device, Load32(base, device + kIndexBuffer), ctx.r1.u32 - 0x30);
  Store32(base, device + kIndexBuffer, buffer);
}

[[gnu::always_inline]] inline int32_t ToInt(double v) { return int32_t(uint32_t(uint64_t(rex::ppc::fctiwz(v)))); }

// The rect clipped to the viewport (while the scissor test is on: the viewport alone otherwise) as the window scissor.
[[gnu::always_inline]] inline void ScissorRect(uint8_t* base, uint32_t device, const uint32_t rect[4]) {
  int32_t x1 = ToInt(LoadFloat(base, device + kViewport)), y1 = ToInt(LoadFloat(base, device + kViewport + 4));
  int32_t x2 = int32_t(uint32_t(ToInt(LoadFloat(base, device + kViewport + 8))) + uint32_t(x1));
  int32_t y2 = int32_t(uint32_t(ToInt(LoadFloat(base, device + kViewport + 12))) + uint32_t(y1));
  for (uint32_t i = 0; i < 4; ++i)
    Store32(base, device + kScissorRect + 4 * i, rect[i]);
  if (Load32(base, device + kScissorEnable)) {
    const int32_t left = int32_t(rect[0]), top = int32_t(rect[1]), right = int32_t(rect[2]), bottom = int32_t(rect[3]);
    if (x1 <= left)
      x1 = left;
    if (y1 <= top)
      y1 = top;
    if (x2 >= right)
      x2 = right;
    if (y2 >= bottom)
      y2 = bottom;
  }
  const uint32_t tl = Load32(base, device + kWindowScissorTL), br = Load32(base, device + kWindowScissorBR);
  Store32(base, device + kWindowScissorTL,
          (tl & 0x80008000u) | ((uint32_t(y1) & 0x7FFF) << 16) | (uint32_t(x1) & 0x7FFF));
  Store32(base, device + kWindowScissorBR,
          (br & 0x80008000u) | ((uint32_t(y2) & 0x7FFF) << 16) | (uint32_t(x2) & 0x7FFF));
}

void SetScissorRect(PPCContext& ctx, uint8_t* base) {
  ctx.fpscr.disableFlushMode();
  const uint32_t device = ctx.r3.u32, at = ctx.r4.u32;
  const uint32_t rect[4] = {Load32(base, at), Load32(base, at + 4), Load32(base, at + 8), Load32(base, at + 12)};
  ScissorRect(base, device, rect);
}

// For the comparison: the next entry of the resource list (no bytes when the device fences its resources itself), and
// whether the call would grow the list (an allocation, which must not run twice).
Range ListEntry(uint8_t* base, uint32_t device) {
  return {Load32(base, device + kListNext), Load32(base, device + kFenceTag) ? 0u : 8u};
}
bool ListFull(uint8_t* base, uint32_t device) {
  return !Load32(base, device + kFenceTag) && Load32(base, device + kListNext) >= Load32(base, device + kListEnd);
}

// The bound targets are the ones BeginTiling bound (or none).
bool TilingBound(uint8_t* base, uint32_t device) {
  const uint8_t flags = Load8(base, device + kFlags);
  if (flags & 0x10)
    return true;
  if (!(flags & 0x20))
    return false;
  for (uint32_t i = 0; i < 5; ++i) {  // four targets, then the depth surface
    const uint32_t bound = Load32(base, device + kRenderTargets + 4 * i);
    if (bound && bound != Load32(base, device + kTilingSurfaces + 4 * i))
      return false;
  }
  return true;
}

void SetViewport(PPCContext& ctx, uint8_t* base) {
  const uint32_t device = ctx.r3.u32;
  uint32_t surface = Load32(base, device + kRenderTargets);
  if (!surface)
    surface = Load32(base, device + kDepthStencil);
  if (!surface)
    return;
  ctx.fpscr.disableFlushMode();
  uint32_t surface_width, surface_height;
  if (TilingBound(base, device)) {
    surface_width = Load32(base, device + kTilingExtent);
    surface_height = Load32(base, device + kTilingExtent + 4);
  } else {
    const uint32_t size = Load32(base, surface + 0x24);
    surface_width = (size >> 18) + 1;
    surface_height = ((size >> 3) & 0x7FFF) + 1;
  }
  const float x = float(ctx.f1.f64), y = float(ctx.f2.f64), min_z = float(ctx.f5.f64), max_z = float(ctx.f6.f64);
  const uint32_t ix = uint32_t(ToInt(ctx.f1.f64)), iy = uint32_t(ToInt(ctx.f2.f64));
  int32_t right = int32_t(uint32_t(ToInt(ctx.f3.f64)) + ix), bottom = int32_t(uint32_t(ToInt(ctx.f4.f64)) + iy);
  if (right >= int32_t(surface_width))
    right = int32_t(surface_width);
  if (bottom >= int32_t(surface_height))
    bottom = int32_t(surface_height);
  // subf. sets its condition from the 32-bit difference.
  int32_t width = int32_t(uint32_t(right) - ix), height = int32_t(uint32_t(bottom) - iy);
  if (width < 0 || height < 0)
    width = height = 0;
  const float fw = float(double(width)), fh = float(double(height));
  StoreFloat(base, device + kViewport, x);
  StoreFloat(base, device + kViewport + 4, y);
  StoreFloat(base, device + kViewport + 8, fw);
  StoreFloat(base, device + kViewport + 12, fh);
  StoreFloat(base, device + kViewport + 16, min_z);
  StoreFloat(base, device + kViewport + 20, max_z);
  Store32(base, device + kViewport + 24, 0);
  const uint32_t rect[4] = {Load32(base, device + kScissorRect), Load32(base, device + kScissorRect + 4),
                            Load32(base, device + kScissorRect + 8), Load32(base, device + kScissorRect + 12)};
  ScissorRect(base, device, rect);
  const float half_width = fw * 0.5f, half_height = fh * 0.5f;  // exact, so a fused add below rounds the same
  StoreFloat(base, device + kVportZScale, max_z - min_z);
  StoreFloat(base, device + kVportZScale + 4, min_z);
  StoreFloat(base, device + kVportXScale, half_width);
  StoreFloat(base, device + kVportXScale + 4, half_width + x);
  StoreFloat(base, device + kVportXScale + 8, -half_height);
  StoreFloat(base, device + kVportXScale + 12, half_height + y);
  Or64(base, device + kDirtyStates, 0x07E00000u);
}
}  // namespace

REX_HOOK_RAW(sub_83F1F2A8) {
  static const Mode mode = ModeOf(0x83F1F2A8);
  if (mode == Mode::kOriginal)
    return __imp__sub_83F1F2A8(ctx, base);
  if (mode == Mode::kVerify) {
    const uint32_t device = ctx.r3.u32, sampler = ctx.r4.u32, bound = Load32(base, device + kTextures + 4 * sampler);
    if (ListFull(base, device))
      return __imp__sub_83F1F2A8(ctx, base);
    return Compare(0x83F1F2A8, ctx, base,
                   {{device + kDirtyFetch, 8}, {device + kFetch + 24 * sampler, 24}, {device + kTextures + 4 * sampler, 4},
                    {device + kListNext, 4}, ListEntry(base, device), {bound + 8, bound ? 4u : 0u}},
                   kNone, SetTexture, __imp__sub_83F1F2A8);
  }
  SetTexture(ctx, base);
}

REX_HOOK_RAW(sub_83F21CC8) {
  static const Mode mode = ModeOf(0x83F21CC8);
  if (mode == Mode::kOriginal)
    return __imp__sub_83F21CC8(ctx, base);
  if (mode == Mode::kVerify) {
    const uint32_t device = ctx.r3.u32, stream = ctx.r4.u32, bound = Load32(base, device + kStreamSources + 4 * stream);
    if (ListFull(base, device))
      return __imp__sub_83F21CC8(ctx, base);
    return Compare(0x83F21CC8, ctx, base,
                   {{device + kDirtyStates, 16}, {device + kVertexFetch, 18 * 8}, {device + kStreamSources + 4 * stream, 4},
                    {device + stream + kStreamStrides, 1}, {device + kListNext, 4},
                    ListEntry(base, device), {bound + 8, bound ? 4u : 0u}},
                   kNone, SetStreamSource, __imp__sub_83F21CC8);
  }
  SetStreamSource(ctx, base);
}

REX_HOOK_RAW(sub_83F21DE8) {
  static const Mode mode = ModeOf(0x83F21DE8);
  if (mode == Mode::kOriginal)
    return __imp__sub_83F21DE8(ctx, base);
  if (mode == Mode::kVerify) {
    const uint32_t device = ctx.r3.u32, bound = Load32(base, device + kIndexBuffer);
    if (ListFull(base, device))
      return __imp__sub_83F21DE8(ctx, base);
    return Compare(0x83F21DE8, ctx, base,
                   {{device + kIndexBuffer, 4}, {device + kListNext, 4}, ListEntry(base, device),
                    {bound + 8, bound ? 4u : 0u}},
                   kNone, SetIndices, __imp__sub_83F21DE8);
  }
  SetIndices(ctx, base);
}

REX_HOOK_RAW(sub_83F22200) {
  static const Mode mode = ModeOf(0x83F22200);
  if (mode == Mode::kOriginal)
    return __imp__sub_83F22200(ctx, base);
  if (mode == Mode::kVerify) {
    const uint32_t device = ctx.r3.u32;
    return Compare(0x83F22200, ctx, base,
                   {{device + kDirtyStates, 8}, {device + kWindowScissorTL, 8}, {device + kVportXScale, 24},
                    {device + kViewport, 0x2C}},
                   kNone, SetViewport, __imp__sub_83F22200);
  }
  SetViewport(ctx, base);
}

REX_HOOK_RAW(sub_83F21BD0) {
  static const Mode mode = ModeOf(0x83F21BD0);
  if (mode == Mode::kOriginal)
    return __imp__sub_83F21BD0(ctx, base);
  if (mode == Mode::kVerify) {
    const uint32_t device = ctx.r3.u32;
    return Compare(0x83F21BD0, ctx, base, {{device + kWindowScissorTL, 8}, {device + kScissorRect, 16}}, kNone,
                   SetScissorRect, __imp__sub_83F21BD0);
  }
  SetScissorRect(ctx, base);
}

REX_HOOK_RAW(sub_83F1F620) {
  static const Mode mode = ModeOf(0x83F1F620);
  if (mode != Mode::kNative)
    return __imp__sub_83F1F620(ctx, base);
}
