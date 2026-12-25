// The menus' curve from 0 to 1: slow at both ends.
#pragma once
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

}  // namespace msr
