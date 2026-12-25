// A level's surroundings by name (.bmsev). docs/graphics.md, "The surroundings' file".
#pragma once
#include <cstddef>
#include <cstdint>

#include "game/graphics/surroundings.h"

namespace msr::game {

// @ 0x001872EC, less opening the file, with the lists' room (0x001C03A8 for presets, 0x001C1CEC, 0x001C1DCC, 0x001C1EA0,
// 0x001C1F74, 0x001C2048, 0x001C2128 and 0x001C2208 for their rows). The list gets as many as the file has. False, and an empty list, for
// a file that ends too early.
bool read_surroundings(const uint8_t* data, size_t size, List<SurroundingsPreset>* presets);

}  // namespace msr::game
