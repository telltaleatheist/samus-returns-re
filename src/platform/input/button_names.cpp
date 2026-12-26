#include "platform/input/button_names.h"

#include "game/input/inputs.h"
#include "platform/input/pc_input.h"

namespace msr {
namespace {

struct InputControl {
    uint64_t input;
    Control control;
};
constexpr InputControl kButtons[] = {{game::kInputA, kA}, {game::kInputB, kB}, {game::kInputX, kX}, {game::kInputY, kY}, {game::kInputL, kL}, {game::kInputR, kR},
                                     {game::kInputZL, kZL}, {game::kInputZR, kZR}, {game::kInputStart, kStart}, {game::kInputSelect, kSelect},
                                     {game::kInputUp, kUp}, {game::kInputDown, kDown}, {game::kInputLeft, kLeft}, {game::kInputRight, kRight}};

// A face button by what is printed on it, where SDL knows that.
const char* label_of(SDL_Gamepad* gamepad, int source) {
    switch (source < SDL_GAMEPAD_BUTTON_COUNT ? SDL_GetGamepadButtonLabel(gamepad, static_cast<SDL_GamepadButton>(source)) : SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN) {
        case SDL_GAMEPAD_BUTTON_LABEL_A: return "button.letter_a";
        case SDL_GAMEPAD_BUTTON_LABEL_B: return "button.letter_b";
        case SDL_GAMEPAD_BUTTON_LABEL_X: return "button.letter_x";
        case SDL_GAMEPAD_BUTTON_LABEL_Y: return "button.letter_y";
        case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return "button.cross";
        case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return "button.circle";
        case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return "button.square";
        case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return "button.triangle";
        default: return nullptr;
    }
}

std::string name_on(SDL_Gamepad* gamepad, const std::string& button, const Strings& strings) {
    const int source = gamepad_source(button);
    if (const char* const label = label_of(gamepad, source)) return strings.text({label, {}});
    for (const char* const place : {"south", "east", "west", "north"})
        if (gamepad_source(place) == source) return strings.text({std::string("button.") + place, {}});
    const std::string key = "button." + button, name = strings.text({key, {}});
    return name == key ? button : name;   // SDL knows more buttons than have a row
}

}  // namespace

std::string button_name(uint64_t input, const ControlSettings& settings, SDL_Gamepad* gamepad, const Strings& strings) {
    if (input == game::kInputStickX) {
        if (gamepad) return strings.text({settings.circle_pad == "left" ? "button.stick_left" : "button.stick_right", {}});
        const auto key = [&](Control side) { return settings.keys[side].empty() ? std::string("-") : settings.keys[side].front(); };
        return strings.text({"button.four_keys", {{"up", key(kCircleUp)}, {"left", key(kCircleLeft)}, {"down", key(kCircleDown)}, {"right", key(kCircleRight)}}});
    }
    for (const InputControl& each : kButtons) {
        if (each.input != input) continue;
        if (gamepad && !settings.buttons[each.control].empty()) return name_on(gamepad, settings.buttons[each.control].front(), strings);
        if (!settings.keys[each.control].empty()) return settings.keys[each.control].front();
    }
    return strings.text({"button.none", {}});
}

}  // namespace msr
