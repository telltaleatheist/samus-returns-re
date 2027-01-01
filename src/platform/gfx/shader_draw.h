// One draw as the graphics card takes it: what draw_rules.h makes of the game's settings.
#pragma once
#include <SDL3/SDL_gpu.h>

#include <cstdint>
#include <vector>

#include "platform/gfx/draw_settings.h"

namespace msr::gfx {

// Our vertex programs, in shaders/programs.hlsl.
// kTrial is none of the game's: it hands on normals, for the tests of the lights.
enum class Program : uint8_t {
    kNone, kFlat, kMixing, kMaskedMixing, kTextured, kStandard, kProp, kReflecting, kPlain, kFlowing, kEffect,
    kColored, kSkylit, kShell, kCore, kEffectPair, kStill, kCharacter,
    kMirror, kShield, kScreened, kStreaming, kOrb, kEffectThree, kBubble, kBillboard, kTrial, kCount
};

// By the game's numbers. The flat ones: place, color, texture coordinates. The materials': place, normal, none, joints, weights, three texture
// coordinates, color.
constexpr int kProgramInputs = 9;
struct ShaderVertex {
    float inputs[kProgramInputs][4];
};

// The numbers the shaders read, laid out as in shaders/programs.hlsl and shaders/color_mix.hlsli.
struct VertexNumbers {
    float rows[96][4];
    float depth[4];
    uint32_t switches[4];   // then the three bytes of the program's first loop
};
struct PixelNumbers {
    int32_t color_from[6][4], color_part[6][4], alpha_from[6][4], alpha_part[6][4];
    float constants[6][4];
    int32_t keeps_color[4], keeps_alpha[4];
    float kept_at_first[4];
    int32_t alpha_test[4];
    float borders[3][4], looks[3][4];
    int32_t linear_looks[4];
    float size_biases[4];
    float fog_color[4], fog_table[64][4];
};
// SDL gives a shader 4 KB of numbers at a time, so the lights have two places of their own.
struct LightTables {
    LightStep steps[4][256];
};
static_assert(sizeof(LightTables) == 4096);
struct LightNumbers {
    float overall[4], table_uses[3][4], uses[4];
    float places[8][4], diffuse[8][4], first[8][4], second[8][4];
};

// What becomes of a pixel once its color is known.
struct PixelRules {
    SDL_GPUColorTargetBlendState blend;
    SDL_GPUDepthStencilState depth_stencil;
    SDL_GPUCullMode cull;
    bool operator==(const PixelRules& other) const;   // field by field: the bytes between fields say nothing
};

// What a graphics card makes one pipeline for.
struct Way {
    Program program;
    bool by_distance;
    PixelRules rules;
};

// How a texture is looked up.
struct Look {
    SDL_GPUFilter up, down;
    SDL_GPUSamplerAddressMode across, along;
    bool between_sizes = false;               // mixes the two nearest of a texture's sizes, else takes the nearest
    uint8_t first_size = 0, last_size = 0;    // of the texture's sizes, which are read; 0 the largest
    bool operator==(const Look&) const = default;
};

struct ShaderDraw {
    Program program;
    bool by_distance = false;   // each pixel says its own depth
    PixelRules rules;
    SDL_GPUViewport viewport;
    float blend_color[4];
    Look looks[3];
    VertexNumbers vertex;
    PixelNumbers pixel;
    LightTables light_tables;   // zeros when no stage takes the light
    LightNumbers lights;
    std::vector<ShaderVertex> vertices;   // three for each triangle
};

}  // namespace msr::gfx
