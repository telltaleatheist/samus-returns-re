// Going from one value to another.
#pragma once
#include <cstdint>

namespace msr {

// From a at t = 0 to b at t = 1, never past either. @ 0x00522904
float interpolate(float a, float b, float t);

// Brought back between two ends. What to do past one: 0 stay there, 1 go on at the other, 2 turn back. @ 0x001B5364
float held_between(float x, float low, float high, uint32_t past_end);

}  // namespace msr
