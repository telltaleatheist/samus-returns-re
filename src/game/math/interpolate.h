// Going from one value to another.
#pragma once
#include <cstdint>

namespace msr {

// From a at t = 0 to b at t = 1, never past either. @ 0x00522904
float interpolate(float a, float b, float t);

// Brought back between two ends. What to do past one: 0 stay there, 1 go on at the other, 2 turn back. @ 0x001B5364
float held_between(float x, float low, float high, uint32_t past_end);

// A cubic curve from `a` to `b`, `past` of `length` along, by the slopes at both ends. In 0x0021EDF0 and 0x001DCD5C
float curved(float past, float length, float a, float slope_a, float slope_b, float b);

}  // namespace msr
