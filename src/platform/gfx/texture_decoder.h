// The console's textures as pictures: 8 by 8 tiles in memory, rows of red, green, blue, alpha out. docs/renderer.md, "Textures".
#pragma once
#include <cstdint>
#include <vector>

namespace msr::gfx {

// Formats as TextureUnit::format numbers them.
enum TextureFormat : uint8_t { kRgba8 = 0, kRgb8 = 1, kGrayAlpha8 = 5, kGray8 = 7, kEtc1 = 12, kEtc1Alpha4 = 13 };

// Whether decode_texture can read it: one of the formats above, both sides a multiple of 8 and not 0.
bool can_decode(uint8_t format, uint32_t width, uint32_t height);

// The bytes a texture takes in memory, without smaller sizes. 0 when it can't be read.
uint32_t texture_bytes(uint8_t format, uint32_t width, uint32_t height);

// 4 bytes a pixel, the first tile's row first. Empty when it can't be read.
std::vector<uint8_t> decode_texture(uint8_t format, uint32_t width, uint32_t height, const uint8_t* texels);

}  // namespace msr::gfx
