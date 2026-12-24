#include "game/math/interpolate.h"

#include <bit>
#include <cstdint>

#include "crt/arm_float.h"

namespace msr {

// @ 0x00522904
float interpolate(float a, float b, float t) {
    if (std::bit_cast<int32_t>(t) >= 0x3F800000)   // t >= 1, by its bits: true for a NaN whose sign is clear
        return b;
    if (t < 0.0f)
        return a;
    return crt::canonical((1.0f - t) * a + b * t);
}

}  // namespace msr
