// fc4-nx (2026-11-12, hw25, banjo_renut_upscale_filter 2): the FSR 1-style upscale in one pass and 5 texture fetches
// (render/ui_scale.cpp). hw24's two passes (ui_upscale_easu_ps.hlsl's 12 loads, then ui_upscale_rcas_ps.hlsl's 5 over a
// display-size texture; filter 3 now) took 4.3 ms a frame on the console against bilinear's 0.4.
//   scale        1 / the source's host size
//   translate    the source's host size
//   textureIndex the source (the composite's target at the internal resolution)
//   samplerIndex the linear clamp sampler
//   param0       the detail gain: 1 + 0.5 * 2^-stops (banjo_renut_fsr_sharpness)
// Four GatherGreen fetches give the green channel (the luma proxy) of the 4x4 block around the pixel; from its 12 inner
// texels (no corners) the edge's direction and strength and an edge-adaptive Lanczos-2 value of green, as EASU weights
// its taps (ui_upscale_easu_ps.hlsl). The colour is one bilinear sample plus that value's difference from the sample's
// green on every channel (the detail EASU adds is luma; colour edges stay bilinear), clamped to the four nearest
// texels' green range (no ringing).
#include "utility.hlsli"

void Analyse(inout float2 dir, inout float len, float w, float up, float left, float centre, float right, float down)
{
    const float dirX = right - left;
    const float lenX = saturate(abs(dirX) / max(max(abs(right - centre), abs(centre - left)), 1.0 / 65536.0));
    const float dirY = down - up;
    const float lenY = saturate(abs(dirY) / max(max(abs(down - centre), abs(centre - up)), 1.0 / 65536.0));
    dir += float2(dirX, dirY) * w;
    len += (lenX * lenX + lenY * lenY) * w;
}

void Accumulate(inout float sum, inout float total, float2 offset, float2 dir, float2 len2, float lob, float clp,
                float value)
{
    float2 v = float2(dot(offset, dir), dot(offset, float2(-dir.y, dir.x))) * len2;
    const float d2 = min(dot(v, v), clp);
    float wB = 0.4 * d2 - 1.0;
    float wA = lob * d2 - 1.0;
    wB *= wB;
    wA *= wA;
    const float w = (1.5625 * wB - 0.5625) * wA;
    sum += value * w;
    total += w;
}

float4 main(float4 position : SV_Position, float2 uv : TEXCOORD0) : SV_Target0
{
    Texture2D<float4> source = g_Textures[g_Push.textureIndex];
    SamplerState linearClamp = g_Samplers[g_Push.samplerIndex];
    const float2 pp = uv * g_Push.translate - 0.5;
    const float2 fp = floor(pp);
    const float2 t = pp - fp;
    //   a b c d       f at fp; each gather returns (x: bottom-left, y: bottom-right, z: top-right, w: top-left) of the
    //   e f g h       2x2 texels around its point: q0 = a b / e f, q1 = c d / g h, q2 = i j / m n, q3 = k l / o p.
    //   i j k l
    //   m n o p
    const float4 q0 = source.GatherGreen(linearClamp, (fp + float2(0.0, 0.0)) * g_Push.scale);
    const float4 q1 = source.GatherGreen(linearClamp, (fp + float2(2.0, 0.0)) * g_Push.scale);
    const float4 q2 = source.GatherGreen(linearClamp, (fp + float2(0.0, 2.0)) * g_Push.scale);
    const float4 q3 = source.GatherGreen(linearClamp, (fp + float2(2.0, 2.0)) * g_Push.scale);
    const float b = q0.z, e = q0.x, f = q0.y;
    const float c = q1.w, g = q1.x, h = q1.y;
    const float i = q2.w, j = q2.z, n = q2.y;
    const float k = q3.w, l = q3.z, o = q3.x;

    const float wf = (1.0 - t.x) * (1.0 - t.y), wg = t.x * (1.0 - t.y), wj = (1.0 - t.x) * t.y, wk = t.x * t.y;
    float2 dir = 0.0;
    float len = 0.0;
    Analyse(dir, len, wf, b, e, f, g, j);
    Analyse(dir, len, wg, c, f, g, h, k);
    Analyse(dir, len, wj, f, i, j, k, n);
    Analyse(dir, len, wk, g, j, k, l, o);

    const float dirR = dot(dir, dir);
    dir = dirR < 1.0 / 32768.0 ? float2(1.0, 0.0) : dir * rsqrt(max(dirR, 1.0 / 32768.0));
    len = len * 0.5;
    len *= len;
    const float stretch = 1.0 / max(abs(dir.x), abs(dir.y));
    const float2 len2 = float2(1.0 + (stretch - 1.0) * len, 1.0 - 0.5 * len);
    const float lob = 0.5 + ((1.0 / 4.0 - 0.04) - 0.5) * len;
    const float clp = 1.0 / lob;

    float sum = 0.0;
    float total = 0.0;
    Accumulate(sum, total, float2(0.0, -1.0) - t, dir, len2, lob, clp, b);
    Accumulate(sum, total, float2(1.0, -1.0) - t, dir, len2, lob, clp, c);
    Accumulate(sum, total, float2(-1.0, 1.0) - t, dir, len2, lob, clp, i);
    Accumulate(sum, total, float2(0.0, 1.0) - t, dir, len2, lob, clp, j);
    Accumulate(sum, total, float2(0.0, 0.0) - t, dir, len2, lob, clp, f);
    Accumulate(sum, total, float2(-1.0, 0.0) - t, dir, len2, lob, clp, e);
    Accumulate(sum, total, float2(1.0, 1.0) - t, dir, len2, lob, clp, k);
    Accumulate(sum, total, float2(2.0, 1.0) - t, dir, len2, lob, clp, l);
    Accumulate(sum, total, float2(2.0, 0.0) - t, dir, len2, lob, clp, h);
    Accumulate(sum, total, float2(1.0, 0.0) - t, dir, len2, lob, clp, g);
    Accumulate(sum, total, float2(1.0, 2.0) - t, dir, len2, lob, clp, o);
    Accumulate(sum, total, float2(0.0, 2.0) - t, dir, len2, lob, clp, n);
    const float lo = min(min(f, g), min(j, k));
    const float hi = max(max(f, g), max(j, k));
    const float edge = clamp(sum / max(total, 1.0 / 65536.0), lo, hi);

    const float4 bilinear = source.SampleLevel(linearClamp, uv, 0);
    // The gain sharpens past EASU (as RCAS did), kept within the four nearest texels' range.
    const float detail = clamp((edge - bilinear.g) * g_Push.param0, lo - bilinear.g, hi - bilinear.g);
    return float4(saturate(bilinear.rgb + detail), bilinear.a);
}
