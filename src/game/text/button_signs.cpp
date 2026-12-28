#include "game/text/button_signs.h"

#include <algorithm>
#include <string_view>

#include "game/input/inputs.h"

namespace msr::text {

std::function<std::u16string(uint64_t input)> g_button_name;
std::function<std::u16string(uint64_t input)> g_button_sign;
std::function<std::u16string(int number)> g_own_sign;

namespace {
struct Sign {
    char16_t character;
    uint64_t input;
    char16_t letter = 0;
};
// As the font draws them.
constexpr Sign kSigns[] = {{0x26AD, game::kInputR, u'R'}, {0x262E, game::kInputL, u'L'}, {0x262F, game::kInputA, u'A'}, {0x2630, game::kInputB, u'B'}, {0x2631, game::kInputUp}, {0x2632, game::kInputDown},
                           {0x2633, game::kInputRight}, {0x2634, game::kInputLeft}, {0x2635, game::kInputY, u'Y'}, {0x2636, game::kInputX, u'X'}, {0x2637, game::kInputStickX}};
// The two that a text has as a picture.
struct NamedSign {
    std::u16string_view mark;
    uint64_t input;
    std::u16string_view letter;
};
constexpr NamedSign kNamed[] = {{u"@[START]", game::kInputStart, u""}, {u"@[A_ALT]", game::kInputA, u"A"}};
bool has_named_sign(const std::u16string& text) {
    return std::ranges::any_of(kNamed, [&](const NamedSign& each) { return text.find(each.mark) != text.npos; });
}
const Sign* sign_of(char16_t character) {
    for (const Sign& one : kSigns)
        if (one.character == character) return &one;
    return nullptr;
}
bool is_own(char16_t character) { return character >= kOwnSigns && character < kOwnSignsEnd; }
}  // namespace

bool has_button_signs(const std::u16string& text) { return std::ranges::any_of(text, sign_of) || std::ranges::any_of(text, is_own) || has_named_sign(text); }

std::u16string with_button_names(const std::u16string& text) {
    if (!has_button_signs(text)) return text;
    std::u16string out;
    for (const char16_t each : text) {
        if (is_own(each)) {
            if (g_own_sign) out += g_own_sign(each - kOwnSigns);
            continue;
        }
        const Sign* const sign = g_button_name ? sign_of(each) : nullptr;
        const std::u16string name = sign ? g_button_name(sign->input) : std::u16string();
        if (!sign || (sign->letter && name == std::u16string(1, sign->letter))) out += each;
        else out += name;
    }
    if (!g_button_name) return out;
    for (const NamedSign& each : kNamed)
        if (const size_t at = out.find(each.mark); at != out.npos)
            if (const std::u16string name = g_button_name(each.input); name != each.letter) out.replace(at, each.mark.size(), name);
    return out;
}

std::u16string sign_in_line(uint64_t input) {
    const std::u16string said = g_button_sign ? g_button_sign(input) : std::u16string();
    if (!said.empty()) return as_sign(said);
    for (const Sign& each : kSigns)
        if (each.input == input) return {each.character};
    return said;
}

std::u16string as_sign(const std::u16string& said) {
    for (const Sign& each : kSigns)
        if (each.letter && said == std::u16string(1, each.letter)) return {each.character};
    return said;
}

}  // namespace msr::text
