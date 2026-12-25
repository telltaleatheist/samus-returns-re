// A number kept between 0 and 1.
#pragma once
#include <bit>
#include <cstdint>

namespace msr {

// @ 0x0019921C, 0x001B87C8. A NaN with its sign clear is 1, by its bits; one with its sign set stays.
inline float unit(float x) { return x <= 0.0f ? 0.0f : std::bit_cast<int32_t>(x) >= 0x3F800000 ? 1.0f : x; }

}  // namespace msr
