// Put before every file of the game's code by the build. Calling one of these PC math functions there doesn't compile: its
// last digit differs from the 3DS's, and between two PCs. The error names what to call instead (crt/float_math.h). A
// variable may still be called log or exp. The exact ones stay usable: floor, ceil, fmod, sqrt, abs, frexp, ldexp, modf.
#pragma once
#include <cmath>
#include <math.h>
#include <stdlib.h>

#define sin(...) call_f32_sin_of_float_math_h
#define sinf(...) call_f32_sin_of_float_math_h
#define cos(...) call_f32_cos_of_float_math_h
#define cosf(...) call_f32_cos_of_float_math_h
#define tan(...) call_f32_tan_of_float_math_h
#define tanf(...) call_f32_tan_of_float_math_h
#define asin(...) call_f32_asin_of_float_math_h
#define asinf(...) call_f32_asin_of_float_math_h
#define acos(...) call_f32_acos_of_float_math_h
#define acosf(...) call_f32_acos_of_float_math_h
#define atan(...) call_f32_atan_of_float_math_h
#define atanf(...) call_f32_atan_of_float_math_h
#define atan2(...) call_f32_atan2_of_float_math_h
#define atan2f(...) call_f32_atan2_of_float_math_h
#define exp(...) call_f32_exp_of_float_math_h
#define expf(...) call_f32_exp_of_float_math_h
#define log(...) call_f32_log_of_float_math_h
#define logf(...) call_f32_log_of_float_math_h
#define log10(...) call_f32_log10_of_float_math_h
#define log10f(...) call_f32_log10_of_float_math_h
#define pow(...) call_f32_pow_of_float_math_h
#define powf(...) call_f32_pow_of_float_math_h
#define sinh(...) call_f32_sinh_of_float_math_h
#define sinhf(...) call_f32_sinh_of_float_math_h
#define cosh(...) call_f32_cosh_of_float_math_h
#define coshf(...) call_f32_cosh_of_float_math_h
#define tanh(...) call_f32_tanh_of_float_math_h
#define tanhf(...) call_f32_tanh_of_float_math_h

#define exp2(...) no_pc_math_in_the_games_code
#define exp2f(...) no_pc_math_in_the_games_code
#define expm1(...) no_pc_math_in_the_games_code
#define expm1f(...) no_pc_math_in_the_games_code
#define log2(...) no_pc_math_in_the_games_code
#define log2f(...) no_pc_math_in_the_games_code
#define log1p(...) no_pc_math_in_the_games_code
#define log1pf(...) no_pc_math_in_the_games_code
#define cbrt(...) no_pc_math_in_the_games_code
#define cbrtf(...) no_pc_math_in_the_games_code
#define hypot(...) no_pc_math_in_the_games_code
#define hypotf(...) no_pc_math_in_the_games_code
#define fma(...) no_pc_math_in_the_games_code
#define fmaf(...) no_pc_math_in_the_games_code
#define asinh(...) no_pc_math_in_the_games_code
#define asinhf(...) no_pc_math_in_the_games_code
#define acosh(...) no_pc_math_in_the_games_code
#define acoshf(...) no_pc_math_in_the_games_code
#define atanh(...) no_pc_math_in_the_games_code
#define atanhf(...) no_pc_math_in_the_games_code
