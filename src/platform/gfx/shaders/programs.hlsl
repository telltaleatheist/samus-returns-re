// The game's two flat vertex programs, written by hand after the originals' instructions, those of the materials (materials.hlsli), one for the tests, and
// what a pixel goes through.
// Built ahead for every system by tools/build_shaders.py. The spaces are the ones SDL's GPU API asks for.

// A material that lies over a model is drawn at the model's own depth, by another program, and both must work out the very same place. So every step toward
// it is `precise`, dot products are written out, and the place is marked Invariant (18 in SPIR-V). docs/renderer.md, "The same place in every program".
#if __SHADER_TARGET_STAGE == __SHADER_STAGE_VERTEX
#define AS_IN_THE_OTHERS [[vk::ext_decorate(18)]] precise
#else
#define AS_IN_THE_OTHERS
#endif
float along(float4 row, float4 v) {
    precise float sum = row.x * v.x + row.y * v.y + row.z * v.z + row.w * v.w;
    return sum;
}

#include "color_mix.hlsli"

cbuffer Numbers : register(b0, space1) {
    float4 rows[96];   // as the game numbers them
    float4 depth;      // of everything flat, 0 to 1; what the depth of the rest is multiplied by, and what is added; 1 when it is by distance
    uint4 switches;    // a bit each, in the first; then the program's loop: how often again, the first number, the step
};

struct VertexIn {
    float4 place : TEXCOORD0;
    float4 color : TEXCOORD1;
    float4 uv : TEXCOORD2;
};

// The place both programs start from, right and down on the turned screen.
float2 on_screen(VertexIn v) {
    const float4 p = float4(v.place.xy, 0, 1);
    return float2(along(rows[25], p), along(rows[26], p));
}

float4 flat_place(float x, float y) { return float4(x, y, depth.x, 1); }

// The game's texture coordinates run down, the console's run up.
float2 upward(float2 uv) { return float2(uv.x, 1 - uv.y); }

// shader_hud_ctr: pictures and text. Rows 27 and 29 move it sideways for each eye.
Between flat_vertex(VertexIn v) {
    const float2 at = on_screen(v);
    Between o;
    precise const float across = at.y - rows[27].w * rows[29].x;
    o.position = flat_place(across, -at.x);
    o.color = v.color;
    o.uv0 = o.uv1 = o.uv2 = upward(v.uv.xy);
    o.turn = 0;
    o.view = 0;
    o.distance = 0;
    return o;
}

#include "materials.hlsli"

// Turned and scaled about `middle` by two rows.
float2 about(float2 uv, float2 middle, float4 across, float4 down) {
    const float4 from = float4(uv - middle, 1, 0);
    return middle + float2(dot(across, from), dot(down, from));
}

// pp_mixer_ctr: the effects over the whole screen, two of the three textures moved on their own.
Between mixing_vertex(VertexIn v) {
    const float2 at = on_screen(v);
    Between o;
    o.position = flat_place(-at.y, at.x);
    o.color = v.color;
    o.uv0 = upward(about(v.uv.xy, rows[17].xy, rows[13], rows[14]));
    o.uv1 = upward(about(v.uv.xy, rows[18].xy, rows[15], rows[16]));
    o.uv2 = upward(v.uv.xy);
    o.turn = 0;
    o.view = 0;
    o.distance = 0;
    return o;
}

// pp_maskedmixer_ctr: the same with all three moved.
Between masked_mixing_vertex(VertexIn v) {
    const float2 at = on_screen(v);
    Between o;
    o.position = flat_place(-at.y, at.x);
    o.color = v.color;
    o.uv0 = upward(about(v.uv.xy, rows[19].xy, rows[13], rows[14]));
    o.uv1 = upward(about(v.uv.xy, rows[20].xy, rows[15], rows[16]));
    o.uv2 = upward(about(v.uv.xy, rows[21].xy, rows[17], rows[18]));
    o.turn = 0;
    o.view = 0;
    o.distance = 0;
    return o;
}

// None of the game's: for the tests of the lights. It hands on a turn in place of the color, and a view in place of the texture coordinates.
Between trial_vertex(VertexIn v) {
    const float2 at = on_screen(v);
    Between o;
    o.position = flat_place(at.y, -at.x);
    o.color = 1;
    o.uv0 = o.uv1 = o.uv2 = 0;
    o.turn = v.color;
    o.view = v.uv.xyz;
    o.distance = 0;
    return o;
}

float4 color_at(Between b, float depth) {
    float4 color = mix_color(b);
    if (alpha_test.x && !passes(int(round(color.a * 255)), alpha_test.y, alpha_test.z))
        discard;
    if (fog_color.w != 0)
        color.rgb = lerp(fog_color.rgb, color.rgb, fog_keeps(depth));
    return color;
}

float4 mixed_color(Between b) : SV_Target0 { return color_at(b, b.position.z); }

struct ColorAndDepth {
    float4 color : SV_Target0;
    float depth : SV_Depth;
};

// For depth by distance. Apart from the other, as a pixel that says its own depth can't be tested before its color is worked out.
ColorAndDepth mixed_color_by_distance(Between b) {
    ColorAndDepth o;
    o.depth = saturate(b.distance);
    o.color = color_at(b, o.depth);
    return o;
}
