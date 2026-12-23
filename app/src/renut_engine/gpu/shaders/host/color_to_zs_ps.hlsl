// fc4-nx (2026-12-23, fc4_stencil_copy): color_to_depth_ps.hlsl's depth and all eight stencil bits in one pass, as the two
// words a pixel of a 32-bit float depth / stencil image is made of (deko3d ZF32_X24S8): x the depth's bits, y the stencil
// byte. A raw copy then puts them into the depth target (render/edram_transfer.cpp): one draw and one copy instead of the
// depth pass and a full-screen pass a stencil bit (no shader stencil export on this GPU).
//   textureIndex, translate, param0, scale.x   as color_to_depth_ps.hlsl
//   param1       the depth target's own slot (asuint): its depth is kept when scale.y is 0
//   scale.y      1: the depth comes from the words too
#define UTILITY_OWN_TEXTURE_TABLE
#include "utility.hlsli"

Texture2D<float4> g_Color[] : register(t0, space0);

float DecodeFloat20e4(uint bits)
{
    const uint exponent = bits >> 20;
    const uint mantissa = bits & 0xFFFFF;
    if (exponent == 0)
        return float(mantissa) * (1.0 / 17179869184.0);
    return asfloat(((exponent + 112) << 23) | (mantissa << 3));
}

uint2 main(float4 position : SV_Position, float2 uv : TEXCOORD0) : SV_Target0
{
    const int2 size = int2(g_Push.translate);
    const int2 here = min(int2(uv * g_Push.translate), size - 1);
    int2 texel = here;
    if (g_Push.scale.x > 0.0)
    {
        const float s = g_Push.scale.x / 40.0;
        const float guest_x = (float(texel.x) + 0.5) / s;
        const bool first_half = frac(guest_x / 80.0) < 0.5;
        texel.x = clamp(int(floor((guest_x + (first_half ? 40.0 : -40.0)) * s)), 0, size.x - 1);
    }
    const float4 color = g_Color[NonUniformResourceIndex(g_Push.textureIndex)].Load(int3(texel, 0));
    const uint4 bytes = uint4(saturate(color) * 255.0 + 0.5);
    float depth;
    if (g_Push.scale.y != 0.0)
    {
        const uint depth24 = bytes.y | (bytes.z << 8) | (bytes.w << 16);
        depth = g_Push.param0 != 0.0 ? DecodeFloat20e4(depth24) : float(depth24) * (1.0 / 16777215.0);
    }
    else
    {
        depth = g_Color[NonUniformResourceIndex(asuint(g_Push.param1))].Load(int3(here, 0)).x;
    }
    return uint2(asuint(depth), bytes.x);
}
