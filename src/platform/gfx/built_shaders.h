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

}  // namespace msr::gfx
