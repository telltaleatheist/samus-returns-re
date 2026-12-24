// The C library's string functions, as the original's compiler library has them. Addresses are code.bin's, USA version 0.
#pragma once
#include <cstdint>

namespace msr::crt {

// strlen @ 0x002FD694
uint32_t string_length(const char* text);

}  // namespace msr::crt
