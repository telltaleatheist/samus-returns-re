// The menus' curve from 0 to 1: slow at both ends.
#pragma once
#include <cmath>
#include <cstdint>

#include "crt/arm_float.h"

namespace msr {

// @ 0x001E4B7C
inline float ease(float t) {
    if (!crt::ge_or_nan(t, 0.5f)) {
        const float twice = t * 2.0f;
        return twice * twice * 0.5f;
    }
    const float rest = (1.0f - t) * 2.0f;
    return crt::canonical(1.0f - rest * rest * 0.5f);
}

// To 1 and back, over and over, as `at` grows.
inline float there_and_back(float at) {
    const float whole = std::floor(at);
    return static_cast<int32_t>(whole) & 1 ? crt::canonical(at - whole) : crt::canonical(crt::canonical(1 - at) + whole);
}

}  // namespace msr
