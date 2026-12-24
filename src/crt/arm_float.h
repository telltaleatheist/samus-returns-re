// The 3DS's float arithmetic where a PC's differs. docs/arm-arithmetic.md says what to use when.
#pragma once
#include <bit>
#include <cstdint>

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>
#elif !defined(__aarch64__)
#error "set_game_float_mode is written for x86-64, and for ARM64 with clang or gcc"
#endif

namespace msr::crt {

// Puts the calling thread in the mode the game's threads run in (FPSCR 0x03000000, set at 0x00142210): denormals count
// as zero going in and coming out, round to nearest, no traps, and every NaN made is the default one. An x86-64 has no
// switch for the last: canonical() makes up for it. Each thread that runs the game's code calls this first.
inline void set_game_float_mode() {
#if defined(__aarch64__)
    uint64_t fpcr;
    __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr));
    fpcr |= 1u << 24 | 1u << 25;                          // FZ, DN
    fpcr &= ~uint64_t{3u << 22 | 0x1Fu << 8 | 1u << 15};   // rounding: nearest; no traps
    __asm__ volatile("msr fpcr, %0" : : "r"(fpcr));
#else
    unsigned mxcsr = _mm_getcsr();
    mxcsr |= 1u << 15 | 1u << 6 | 0x3Fu << 7;   // FTZ, DAZ, every exception masked
    mxcsr &= ~(3u << 13);                       // rounding: nearest
    _mm_setcsr(mxcsr);
#endif
}

// VCVT.S32.F32: toward zero, the nearest limit when out of range, 0 for a NaN.
inline int32_t to_s32(float x) {
    if (x != x)
        return 0;
    if (x >= 0x1p31f)
        return INT32_MAX;
    if (x <= -0x1p31f)
        return INT32_MIN;
    return static_cast<int32_t>(x);
}

// VCVT.U32.F32: the same, and 0 for anything negative.
inline uint32_t to_u32(float x) {
    if (!(x >= 1.0f))
        return 0;
    if (x >= 0x1p32f)
        return UINT32_MAX;
    return static_cast<uint32_t>(x);
}

// The result of arithmetic as the 3DS leaves it when it is a NaN: 0x7FC00000, whatever went in. The test is on the bits
// because clang drops one written x != x after a square root: to it, one NaN is as good as another.
inline float canonical(float x) {
    const uint32_t bits = std::bit_cast<uint32_t>(x);
    return (bits & 0x7FFFFFFF) > 0x7F800000 ? std::bit_cast<float>(0x7FC00000u) : x;
}
inline double canonical(double x) {
    const uint64_t bits = std::bit_cast<uint64_t>(x) << 1;
    return bits > uint64_t{0xFFE0} << 48 ? std::bit_cast<double>(uint64_t{0x7FF8} << 48) : x;
}

// VCVT.F64.F32: a denormal becomes a zero of its sign, a NaN the default one.
inline double to_f64(float x) {
    const uint32_t bits = std::bit_cast<uint32_t>(x);
    if ((bits & 0x7F800000) == 0)
        return std::bit_cast<double>(uint64_t{bits & 0x80000000} << 32);
    return canonical(static_cast<double>(x));
}

// VCVT.F32.F64: whatever is smaller than the smallest normal float becomes a zero of its sign, before any rounding.
inline float to_f32(double x) {
    const uint64_t bits = std::bit_cast<uint64_t>(x);
    if ((bits & ~(uint64_t{1} << 63)) < uint64_t{0x381} << 52)
        return std::bit_cast<float>(static_cast<uint32_t>(bits >> 32) & 0x80000000);
    return canonical(static_cast<float>(x));
}

// Compares that are true when either side is a NaN: VCMPE, then the condition named. The other conditions are C++'s own
// operators (docs/arm-arithmetic.md, "Compares").
inline bool lt_or_nan(float a, float b) { return !(a >= b); }   // LT
inline bool le_or_nan(float a, float b) { return !(a > b); }    // LE
inline bool gt_or_nan(float a, float b) { return !(a <= b); }   // HI
inline bool ge_or_nan(float a, float b) { return !(a < b); }    // HS, also PL

}  // namespace msr::crt
