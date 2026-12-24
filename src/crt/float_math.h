// The C library's float functions as the game has them, to the last bit: Lua and every ported function call these, never
// the PC's (crt/no_pc_math.h sees to it). docs/arm-arithmetic.md. The original's also set errno; ours don't.
// They count on the game's float mode. Addresses are code.bin's, USA version 0.
#pragma once

namespace msr::crt {

float f32_sin(float x);              // 0x001ED860
float f32_cos(float x);              // 0x001FE540
float f32_tan(float x);              // 0x001DA0D4
float f32_asin(float x);             // 0x001FE194
float f32_acos(float x);             // 0x005E8BB4
float f32_atan(float x);             // 0x001D9F64
float f32_atan2(float y, float x);   // 0x001FE2CC
float f32_exp(float x);              // 0x005E8DD8
float f32_log(float x);              // 0x0017AE00
float f32_log10(float x);            // 0x005E9140
float f32_pow(float x, float y);     // 0x0020B850
float f32_sinh(float x);             // 0x005E9420
float f32_cosh(float x);             // 0x005E8D28
float f32_tanh(float x);             // 0x005E9574

}  // namespace msr::crt
