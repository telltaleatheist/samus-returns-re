#include "crt/c_string.h"

namespace msr::crt {

// @ 0x002FD694. The original reads a word at a time once `text` is aligned; the result is the same.
uint32_t string_length(const char* text) {
    uint32_t length = 0;
    while (text[length] != '\0')
        ++length;
    return length;
}

}  // namespace msr::crt
