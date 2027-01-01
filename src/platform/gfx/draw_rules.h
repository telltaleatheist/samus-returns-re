// From the game's settings to a draw of ours, with no graphics card in it. docs/renderer.md.
#pragma once
#include <cstdint>
#include <vector>

#include "platform/gfx/shader_draw.h"

namespace msr::gfx {

// What a draw may ask for that ours can't do. A draw that asks is left out, counted and named: never drawn wrongly.
enum class Missing : uint8_t {
    kProgram, kVertices, kTextureKind, kTextureFormat, kNoTexture, kSmallerSizes, kLightColors, kMixing,
    kTooManyLights, kSpotLights, kLightShadows, kBumps, kGeometryFactors, kLightTables,
    kStencil, kBlending, kDepthWrites, kCount
};

// The row of shared/strings.csv that says it.
const char* message_key(Missing missing);

// Ours for the game's vertex program of that name (DrawSettings::program); kNone when there is none.
Program find_program(const char* name);

// What sets ours apart.
struct ProgramFacts {
    const char* entry;       // in shaders/; null for kNone
    uint32_t inputs;         // those it reads, a bit each
    bool hands_on_normals;
    bool is_material;
};
const ProgramFacts& facts_of(Program program);

// A bit for each Missing. `program` is find_program's.
uint32_t find_missing(const DrawSettings& settings, const Draw& draw, Program program);

// The first of the texture's sizes that decode_texture can't read, the largest being 0; -1: none, or the unit is off.
int unreadable_size(const DrawSettings& settings, int unit);

// Whether a stage mixes one of the lights' two colors.
bool takes_light(const DrawSettings& settings);

// Which of the three textures the mixing reads: a bit each. One that is off isn't read: it gives 0.
uint32_t textures_read(const DrawSettings& settings);

// Those to make before anything is drawn: each program, and each of the two pixel programs with every way of mixing with what is there, those of the materials with their depth written too. docs/renderer.md, "Ready before the first picture".
std::vector<Way> ways_at_start();
// Whether `made` has all of it that takes a driver long: its program, and its pixel program with that mixing and with its depth written or not. The depth's other rules and the sides left out take no time.
bool is_ready(const std::vector<Way>& made, const Way& asked);

// The game's rule for colors stays; the alpha becomes how much of what is below is hidden, in place of whatever the console kept there.
void keep_what_is_hidden(SDL_GPUColorTargetBlendState& blend);

// The draw in a picture `height` high. Only for one that find_missing has nothing to say of.
ShaderDraw make_shader_draw(const DrawSettings& settings, const Draw& draw, Program program, uint32_t height);

}  // namespace msr::gfx
