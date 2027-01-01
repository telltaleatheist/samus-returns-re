// SPDX-License-Identifier: MIT
// The shaders as tools/build_shaders.py built them, for each system's graphics API (docs/renderer.md, "The shaders").
// Taken over from the A Link Between Worlds rebuild's renderer.
#pragma once
#include <cstddef>

namespace msr::gfx {

struct ShaderBytes {
    const unsigned char* data;
    size_t size;
};

struct BuiltShader {
    const char* name;   // its entry point in the source
    ShaderBytes spirv, dxil, msl;   // msl is text
};

extern const BuiltShader kBuiltShaders[];
extern const unsigned kBuiltShaderCount;

// What own_programs.h makes a kind of surface's own pixel program from. Two of each: mixed_color, and mixed_color_by_distance.
struct OwnShaders {
    ShaderBytes spirv[2];   // every choice a specialization constant, with its number
    ShaderBytes msl[2];     // text that wants `constant int choice_0` and the others before it
    ShaderBytes hlsl;       // text for Windows' own compiler, the same way, with all the vertex programs too
};
extern const OwnShaders kOwnShaders;

}  // namespace msr::gfx
