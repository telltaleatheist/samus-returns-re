#include "game/text/button_signs.h"

#include <algorithm>

#include "game/input/inputs.h"

namespace msr::text {

std::function<std::u16string(uint64_t input)> g_button_name;
std::function<std::u16string(uint64_t input)> g_button_sign;

namespace {
struct Sign {
    char16_t character;
    uint64_t input;
    char16_t letter = 0;
};
// As the font draws them.
constexpr Sign kSigns[] = {{0x26AD, game::kInputR, u'R'}, {0x262E, game::kInputL, u'L'}, {0x262F, game::kInputA, u'A'}, {0x2630, game::kInputB, u'B'}, {0x2631, game::kInputUp}, {0x2632, game::kInputDown},
                           {0x2633, game::kInputRight}, {0x2634, game::kInputLeft}, {0x2635, game::kInputY, u'Y'}, {0x2636, game::kInputX, u'X'}, {0x2637, game::kInputStickX}};
const Sign* sign_of(char16_t character) {
    for (const Sign& one : kSigns)
        if (one.character == character) return &one;
    return nullptr;
}
}  // namespace

bool has_button_signs(const std::u16string& text) { return std::ranges::any_of(text, sign_of); }

std::u16string with_button_names(const std::u16string& text) {
    if (!g_button_name || !has_button_signs(text)) return text;
    std::u16string out;
    for (const char16_t each : text) {
        const Sign* const sign = sign_of(each);
        const std::u16string name = sign ? g_button_name(sign->input) : std::u16string();
        if (!sign || (sign->letter && name == std::u16string(1, sign->letter))) out += each;
        else out += name;
    }
    return out;
}

}  // namespace msr::text
