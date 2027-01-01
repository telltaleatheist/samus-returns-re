// How a pixel's color is mixed: six stages, each with three inputs for color and three for alpha. It is OpenGL's texture combiner
// (ARB_texture_env_combine) with two operations and a kept color more. docs/renderer.md, "Mixing colors", says what is certain.
#include "choices.hlsli"
#include "lights.hlsli"

struct Between {
    float4 color : TEXCOORD0;
    float2 uv0 : TEXCOORD1;
    float2 uv1 : TEXCOORD2;
    float2 uv2 : TEXCOORD3;
    float4 turn : TEXCOORD4;   // a quaternion: from 0, 0, 1 to the normal, as the eye sees it
    float3 view : TEXCOORD5;   // from here to the eye
    float distance : TEXCOORD6;   // the depth, where it is counted by distance; else 0
    AS_IN_THE_OTHERS float4 position : SV_Position;
};

// src/platform/gfx/shader_draw.h, PixelNumbers, has the same.
cbuffer Pixel : register(b0, space3) {
    int4 color_from[6];      // three sources, then the operation
    int4 color_part[6];      // which part of each, then the scale
    int4 alpha_from[6];
    int4 alpha_part[6];
    float4 constants[6];
    int4 keeps_color, keeps_alpha;   // stages 1 to 4
    float4 kept_at_first;
    int4 alpha_test;         // on, how to compare, with what; and how many stages there are before the rest only hand on what they get
    float4 borders[3];
    float4 looks[3];         // width, height, 1 where the border shows left and right, and above and below
    int4 linear_looks;       // each texture: 1 smoothed when enlarged, 2 when made smaller; and a bit for each that is read
    float4 size_biases;      // added to which of each texture's sizes is read
    float4 fog_color;        // and 1 when there is fog, 2 when its table runs the other way
    float4 fog_table[64];    // two steps each: the value and the way to the next, 1 is 1
};

[[vk::combinedImageSampler]] Texture2D<float4> texture0 : register(t0, space2);
[[vk::combinedImageSampler]] SamplerState sampler0 : register(s0, space2);
[[vk::combinedImageSampler]] Texture2D<float4> texture1 : register(t1, space2);
[[vk::combinedImageSampler]] SamplerState sampler1 : register(s1, space2);
[[vk::combinedImageSampler]] Texture2D<float4> texture2 : register(t2, space2);
[[vk::combinedImageSampler]] SamplerState sampler2 : register(s2, space2);

// How much of a sample is the texture's own and not its border's, along one side.
float inside(float at, float size, bool smooth) {
    const float p = at * size;
    return smooth ? saturate(p + 0.5) * saturate(size - p + 0.5) : (p >= 0 && p < size ? 1 : 0);
}

// `sampled` was read with its edge repeated outward, which is the texture's own share of it.
float4 with_border(float4 sampled, float2 uv, int unit) {
    if (!HAS_BORDER(unit))
        return sampled;
    const float2 across = ddx(uv) * looks[unit].xy, along = ddy(uv) * looks[unit].xy;
    const bool smaller = max(dot(across, across), dot(along, along)) > 1;   // as the sampler decides it
    const bool smooth = (linear_looks[unit] & (smaller ? 2 : 1)) != 0;
    const float x = looks[unit].z != 0 ? inside(uv.x, looks[unit].x, smooth) : 1;
    const float y = looks[unit].w != 0 ? inside(uv.y, looks[unit].y, smooth) : 1;
    return lerp(borders[unit], sampled, x * y);
}

float3 color_input(float4 c, int part) {
    float3 v = c.rgb;
    switch (part & ~1) {
        case 2: v = c.aaa; break;
        case 4: v = c.rrr; break;
        case 8: v = c.ggg; break;
        case 12: v = c.bbb; break;
    }
    return part & 1 ? 1 - v : v;
}

float alpha_input(float4 c, int part) {
    const float4 order = c.argb;
    const float v = order[part >> 1];
    return part & 1 ? 1 - v : v;
}

// Each stage gives whole 255ths, cut down, before its scale of 1, 2 or 4. The small part more is for what floats lose of a whole one.
float3 combine(int how, float3 a, float3 b, float3 c, int scale) {
    float3 v = a;
    switch (how) {
        case 1: v = a * b; break;
        case 2: v = a + b; break;
        case 3: v = a + b - 0.5; break;
        case 4: v = a * c + b * (1 - c); break;
        case 5: v = a - b; break;
        case 8: v = a * b + c; break;
        case 9: v = min(a + b, 1) * c; break;
    }
    return saturate(floor(saturate(v) * 255 + 0.001) / 255 * (1u << scale));
}

// What a stage can mix. Named one by one and not an array read by number: on a Mac's own GPU the alpha test then came out wrong in parts of a
// picture (docs/renderer.md, "The shaders").
struct Sources {
    float4 vertex, first_light, second_light, texture0, texture1, texture2, kept, constant, previous;
};

float4 pick(Sources s, int source) {
    switch (source) {
        case 0: return s.vertex;
        case 1: return s.first_light;
        case 2: return s.second_light;
        case 3: return s.texture0;
        case 4: return s.texture1;
        case 5: return s.texture2;
        case 13: return s.kept;
        case 14: return s.constant;
        default: return s.previous;
    }
}

float4 mix_color(Between b) {
    // The console's rows run up from the last one in memory, which is the first of ours.
    const float2 uv0 = float2(b.uv0.x, 1 - b.uv0.y), uv1 = float2(b.uv1.x, 1 - b.uv1.y), uv2 = float2(b.uv2.x, 1 - b.uv2.y);
    Sources s;
    s.vertex = s.previous = saturate(b.color);
    s.first_light = s.second_light = s.texture0 = s.texture1 = s.texture2 = 0;
    if (IS_LIT) {
        const LightOnPixel light = light_on(b.turn, b.view);
        s.first_light = light.first;
        s.second_light = light.second;
    }
    if (READS & 1)
        s.texture0 = with_border(texture0.SampleBias(sampler0, uv0, size_biases[0]), uv0, 0);
    if (READS & 2)
        s.texture1 = with_border(texture1.SampleBias(sampler1, uv1, size_biases[1]), uv1, 1);
    if (READS & 4)
        s.texture2 = with_border(texture2.SampleBias(sampler2, uv2, size_biases[2]), uv2, 2);
    s.kept = kept_at_first;
    float4 kept = kept_at_first;
    EACH_STAGE(i) {
        s.constant = constants[i];
        const int4 cf = COLOR_FROM[i], cp = COLOR_PART[i], af = ALPHA_FROM[i], ap = ALPHA_PART[i];
        const float3 color = combine(cf.w, color_input(pick(s, cf.x), cp.x), color_input(pick(s, cf.y), cp.y), color_input(pick(s, cf.z), cp.z), cp.w);
        const float alpha = combine(af.w, alpha_input(pick(s, af.x), ap.x).xxx, alpha_input(pick(s, af.y), ap.y).xxx, alpha_input(pick(s, af.z), ap.z).xxx, ap.w).x;
        s.previous = float4(color, alpha);
        s.kept = kept;   // so what a stage keeps is there for the stage after the next
        if (i < 4) {
            if (KEEPS_COLOR[i])
                kept.rgb = color;
            if (KEEPS_ALPHA[i])
                kept.a = alpha;
        }
    }
    return s.previous;
}

// The share of its own color that a pixel keeps at that depth.
float fog_keeps(float depth) {
    const float at = saturate(FOG == 2 ? 1 - depth : depth) * 128;
    const int step = min(int(at), 127);
    const float4 two = fog_table[step >> 1];
    const float2 one = step & 1 ? two.zw : two.xy;
    return saturate(one.x + one.y * (at - step));
}

bool passes(int value, int compare, int reference) {
    switch (compare) {
        case 0: return false;
        case 2: return value == reference;
        case 3: return value != reference;
        case 4: return value < reference;
        case 5: return value <= reference;
        case 6: return value > reference;
        case 7: return value >= reference;
        default: return true;
    }
}
