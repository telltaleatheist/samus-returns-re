#pragma once
#include <string>

namespace msr {

// @ 0x0019120C
inline std::string in_small_letters(std::string text) {
    for (char& c : text)
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
    return text;
}

}  // namespace msr
