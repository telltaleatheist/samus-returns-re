// The game's configuration of Lua 5.1.4, on top of the official luaconf.h. The build includes it before every Lua file
// (CMakeLists.txt); our own code includes game/lua/lua_api.h. docs/lua.md has the evidence. Addresses are code.bin's.
#pragma once
#include <charconv>
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <luaconf.h>
#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "crt/no_pc_math.h"
#include <string>   // before strtoul is another name: some libraries' own header calls it

// Numbers are floats, printed with 7 digits (0x1E0244, 0x1DDDB8).
#undef LUA_NUMBER_DOUBLE
#undef LUA_NUMBER
#define LUA_NUMBER float
#undef LUA_NUMBER_FMT
#define LUA_NUMBER_FMT "%.7g"
// FIX (A): what "%.7g" gives by the C standard, as on the 3DS, without the PC's printf: macOS's writes 10000005 as
// 1.000000e+07, and others print a sign or their own word for NaN.
inline void msr_number2str(char* text, float number) {
    if (isfinite(number))
        *std::to_chars(text, text + LUAI_MAXNUMBER2STR - 1, msr::crt::to_f64(number), std::chars_format::general, 7).ptr = '\0';
    else
        strcpy(text, isnan(number) ? "nan" : number < 0 ? "-inf" : "inf");
}
#undef lua_number2str
#define lua_number2str(s, n) (msr_number2str((s), (n)))
// 0x1FF808
#undef lua_str2number
#define lua_str2number(s, p) (msr::crt::to_f32(strtod((s), (p))))

// Arithmetic, all in float (0x1DE6C4, 0x1F0C1C, 0x21D84C). The build never fuses the product and the subtraction of mod.
// canonical: a native function can see which NaN a script made, and an x86-64 makes another (docs/arm-arithmetic.md).
#define luai_numadd(a, b) (msr::crt::canonical((a) + (b)))
#define luai_numsub(a, b) (msr::crt::canonical((a) - (b)))
#define luai_nummul(a, b) (msr::crt::canonical((a) * (b)))
#define luai_numdiv(a, b) (msr::crt::canonical((a) / (b)))
#define luai_nummod(a, b) (msr::crt::canonical((a) - floorf((a) / (b)) * (b)))
#define luai_numpow(a, b) (msr::crt::f32_pow(a, b))
#define luai_numunm(a) (-(a))
#define luai_numeq(a, b) ((a) == (b))
#define luai_numlt(a, b) ((a) < (b))
#define luai_numle(a, b) ((a) <= (b))
#define luai_numisnan(a) (!luai_numeq((a), (a)))

// FIX (A): the 3DS's conversion saturates, a PC's may not. The three conversions here are the only ones Lua uses.
#define msr_number2int(n) (msr::crt::to_s32(n))
#define msr_number2uint(n) (msr::crt::to_u32(n))
#undef lua_number2int
#define lua_number2int(i, d) ((i) = msr_number2int(d))
#undef lua_number2integer
#define lua_number2integer(i, d) ((i) = msr_number2int(d))

// The 3DS's sizes where a script can tell: 32-bit integers, and a 512-byte buffer.
#undef LUA_INTEGER
#define LUA_INTEGER int
#undef LUA_INTFRMLEN
#define LUA_INTFRMLEN ""
#undef LUA_INTFRM_T
#define LUA_INTFRM_T int
// FIX (A): strtoul reads hexadecimal numbers and tonumber(text, base), and a long is 64 bits on most PCs. On the 3DS a
// number past 32 bits gives the largest one, and a minus sign wraps at 32 bits.
inline unsigned int msr_strtoul(const char* text, char** end, int base) {
    const char* sign = text;
    while (isspace(static_cast<unsigned char>(*sign)))
        ++sign;
    errno = 0;
    const unsigned long long value = strtoull(text, end, base);
    const unsigned long long size = *sign == '-' ? 0 - value : value;
    return errno == ERANGE || size > 0xFFFFFFFFu ? 0xFFFFFFFFu : static_cast<unsigned int>(value);
}
#define strtoul msr_strtoul
#undef LUAL_BUFFERSIZE
#define LUAL_BUFFERSIZE 512
