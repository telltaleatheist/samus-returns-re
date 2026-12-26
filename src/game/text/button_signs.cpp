#include "game/text/button_signs.h"

#include "game/input/inputs.h"

namespace msr::text {

std::function<std::u16string(uint64_t input)> g_button_name;

namespace {
struct Sign {
    char16_t character;
    uint64_t input;
};
// As the font draws them.
constexpr Sign kSigns[] = {{0x26AD, game::kInputR}, {0x262E, game::kInputL}, {0x262F, game::kInputA}, {0x2630, game::kInputB}, {0x2631, game::kInputUp}, {0x2632, game::kInputDown},
                           {0x2633, game::kInputRight}, {0x2634, game::kInputLeft}, {0x2635, game::kInputY}, {0x2636, game::kInputX}, {0x2637, game::kInputStickX}};
}  // namespace

std::u16string with_button_names(const std::u16string& text) {
    if (!g_button_name) return text;
    std::u16string out;
    for (const char16_t each : text) {
        const Sign* sign = nullptr;
        for (const Sign& one : kSigns)
            if (one.character == each) sign = &one;
        if (sign) out += g_button_name(sign->input);
        else out += each;
    }
    return out;
}

}  // namespace msr::text
