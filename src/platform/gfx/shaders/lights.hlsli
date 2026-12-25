// The light that falls on a pixel: two colors, which the stages can mix. How they are added up is what I take it to be: docs/renderer.md, "Lights",
// says what is certain. Every rule of it is in this file.

// src/platform/gfx/shader_draw.h, LightTables and LightNumbers, has the same.
cbuffer LightTables : register(b1, space3) {
    uint4 light_tables[4][64];   // 256 steps each: the first highlight's, the second's, Fresnel's, and the falloff's
};
cbuffer LightNumbers : register(b2, space3) {
    float4 overall_light;    // and how many lights there are
    float4 table_uses[3];    // whether it is on, what it is looked up by, its scale
    float4 light_uses;       // whether a stage takes any of it, and whether Fresnel's table gives the first alpha and the second
    float4 light_places[8];  // and 1 for a point, 0 for a direction
    float4 light_diffuse[8]; // and 1 when it falls off
    float4 light_first[8];   // the first highlight's color, and the falloff's offset
    float4 light_second[8];  // the second's, and the falloff's scale
};

struct LightOnPixel {
    float4 first, second;
};

float3 unit(float3 v) { return v / sqrt(max(dot(v, v), 1e-30)); }

// Where a turn takes the direction 0, 0, 1.
float3 normal_of(float4 turn) {
    const float4 q = turn / sqrt(max(dot(turn, turn), 1e-30));
    return float3(2 * (q.x * q.z + q.w * q.y), 2 * (q.y * q.z - q.w * q.x), 1 - 2 * (q.x * q.x + q.y * q.y));
}

float looked_up(int table, float by) {
    const float at = saturate(by) * 256;
    const int step = min(int(at), 255);
    const uint one = light_tables[table][step >> 2][step & 3];
    return (one & 0xFFFF) / 4096.0 + (asint(one) >> 16) / 2048.0 * (at - step);
}

// What a table gives for a light. One that is off changes nothing.
float table_gives(int table, float normal_half, float normal_view, float light_normal) {
    if (table_uses[table].x == 0)
        return 1;
    const float by = table_uses[table].y == 0 ? normal_half : table_uses[table].y == 2 ? normal_view : light_normal;
    return looked_up(table, abs(by)) * table_uses[table].z;
}

// `view` leads from the pixel to the eye, so a place less the pixel's own is the place and `view` together.
LightOnPixel light_on(float4 turn, float3 view) {
    const float3 normal = normal_of(turn), to_eye = unit(view);
    LightOnPixel sum;
    sum.first = float4(overall_light.rgb, 1);
    sum.second = float4(0, 0, 0, 1);
    for (int i = 0; i < int(overall_light.w); ++i) {
        const float3 way = light_places[i].xyz + view * light_places[i].w, to_light = unit(way);
        const float light_normal = dot(to_light, normal), normal_half = dot(normal, unit(to_light + to_eye)), normal_view = dot(normal, to_eye);
        const float strength = light_diffuse[i].w != 0 ? looked_up(3, length(way) * light_second[i].w + light_first[i].w) : 1;
        sum.first.rgb += strength * light_diffuse[i].rgb * max(light_normal, 0);
        sum.second.rgb += strength * (light_first[i].rgb * table_gives(0, normal_half, normal_view, light_normal) +
                                      light_second[i].rgb * table_gives(1, normal_half, normal_view, light_normal));
        const float fresnel = table_gives(2, normal_half, normal_view, light_normal);
        if (light_uses.y != 0)
            sum.first.a = fresnel;
        if (light_uses.z != 0)
            sum.second.a = fresnel;
    }
    sum.first = saturate(sum.first);
    sum.second = saturate(sum.second);
    return sum;
}
