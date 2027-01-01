#include "app/own_texts.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <iterator>
#include <map>
#include <utility>

#include "app/player_texts.h"
#include "game/input/inputs.h"
#include "game/text/button_signs.h"
#include "game/text/texts.h"
#include "platform/input/button_names.h"
#include "platform/text/strings.h"

namespace msr {
namespace {

// What a place in a row is called, and the button that it stands for: one that the console had, or one of ours.
struct Place {
    const char* name;
    uint64_t input;
    Control control = kControlCount;
};
constexpr Place kPlaces[] = {{"fire", game::kInputY}, {"move", game::kInputStickX}, {"aim", game::kInputL}, {"ball", 0, kBall}, {"super_missile", 0, kSuperMissile}, {"switch_beam", 0, kSwitchBeam}};
static_assert(std::size(kPlaces) <= text::kOwnSignsEnd - text::kOwnSigns);

std::u16string widened(const std::string& utf8) {
    std::u16string wide;
    for (const char* at = utf8.c_str(); const Uint32 each = SDL_StepUTF8(&at, nullptr);) wide += each < 0x10000 ? char16_t(each) : u'?';
    return wide;
}

std::string narrow(char16_t character) {
    char bytes[4];
    return {bytes, SDL_UCS4ToUTF8(character, bytes)};
}

}  // namespace

const char* column_of(int language) {
    switch (language) {
        case text::kGerman: return "de";
        case text::kItalian: return "it";
        case text::kFrench: return "fr";
        case text::kJapanese: return "ja";
        case text::kSpanish: return "es";
        case text::kDutch: return "nl";
        default: return "en";
    }
}

std::optional<char16_t> sign_of_place(const std::string& name) {
    for (size_t i = 0; i < std::size(kPlaces); ++i)
        if (name == kPlaces[i].name) return char16_t(text::kOwnSigns + i);
    return std::nullopt;
}

void use_own_texts(const std::string& path, const Strings& strings, std::function<OwnTextsPlayer()> player, const PlayerTexts* players) {
    text::g_own_text = [path, players, tables = std::map<int, Strings>()](const char* key, int language) mutable {
        if (players)
            if (std::u16string its = players->find(key, language); !its.empty()) return its;
        const auto [table, is_new] = tables.try_emplace(language);
        if (is_new) table->second.load_only(path, column_of(language));
        const std::string name = std::string("game.") + key;
        if (!table->second.has(name)) return std::u16string();
        Message message{name, {}};
        for (size_t i = 0; i < std::size(kPlaces); ++i) message.args[kPlaces[i].name] = narrow(char16_t(text::kOwnSigns + i));
        return widened(table->second.text(message));
    };
    text::g_own_sign = [&strings, player = std::move(player)](int number) {
        if (size_t(number) >= std::size(kPlaces)) return std::u16string();
        const Place& place = kPlaces[number];
        if (place.control == kControlCount) return text::sign_in_line(place.input);
        const OwnTextsPlayer now = player();
        return text::as_sign(widened(button_sign(place.control, *now.settings, now.gamepad, strings)));
    };
}

void game_texts_alone() { text::g_own_text = {}, text::g_own_sign = {}; }

}  // namespace msr
