// SHA-1 (FIPS 180-4), for telling releases of the game apart. Not for security.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace msr {

// The digest as 40 lowercase hex digits.
std::string sha1_hex(const uint8_t* data, size_t size);

}  // namespace msr
