// The 3DS's integer arithmetic where C++ leaves it open. docs/arm-arithmetic.md says what to use when.
#pragma once
#include <cstdint>

namespace msr::crt {

// A shift by a register: its low byte counts, and 32 or more shifts everything out.
inline uint32_t lsl(uint32_t x, uint32_t by) {
    by &= 0xFF;
    return by < 32 ? x << by : 0;
}
inline uint32_t lsr(uint32_t x, uint32_t by) {
    by &= 0xFF;
    return by < 32 ? x >> by : 0;
}
inline int32_t asr(int32_t x, uint32_t by) {
    by &= 0xFF;
    return x >> (by < 32 ? by : 31);
}

// The C library's divides. By 0 they give 0, and the remainder is what was divided.
struct Divided {
    int32_t quotient, remainder;
};
struct DividedUnsigned {
    uint32_t quotient, remainder;
};
// 0x00303A78: toward zero, the remainder with the sign of a. INT32_MIN by -1 is INT32_MIN.
inline Divided divide(int32_t a, int32_t b) {
    if (b == 0)
        return {0, a};
    if (b == -1)
        return {static_cast<int32_t>(0u - static_cast<uint32_t>(a)), 0};
    return {a / b, a % b};
}
// 0x002FFD80
inline DividedUnsigned divide(uint32_t a, uint32_t b) {
    if (b == 0)
        return {0, a};
    return {a / b, a % b};
}

}  // namespace msr::crt
