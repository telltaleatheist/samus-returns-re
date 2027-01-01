#include "platform/input/button_names.h"

#include <string_view>

#include "game/input/inputs.h"
#include "game/text/button_shapes.h"
#include "platform/input/pc_input.h"

namespace msr {
namespace {

struct InputControl {
    uint64_t input;
    Control control;
    const char* sign;   // what is on the console's own, or the D-pad's side as SDL names it
};
constexpr InputControl kButtons[] = {{game::kInputA, kA, "A"}, {game::kInputB, kB, "B"}, {game::kInputX, kX, "X"}, {game::kInputY, kY, "Y"}, {game::kInputL, kL, "L"}, {game::kInputR, kR, "R"},
                                     {game::kInputZL, kZL, "ZL"}, {game::kInputZR, kZR, "ZR"}, {game::kInputStart, kStart, "START"}, {game::kInputSelect, kSelect, "SELECT"},
                                     {game::kInputUp, kUp, "dpup"}, {game::kInputDown, kDown, "dpdown"}, {game::kInputLeft, kLeft, "dpleft"}, {game::kInputRight, kRight, "dpright"}};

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

// The sign itself, as a character that the menus' font has. Empty: no such sign, or no such font.
std::string shape_of(SDL_Gamepad* gamepad, int source) {
    if (!text::g_has_shapes || source >= SDL_GAMEPAD_BUTTON_COUNT) return {};
    const auto of = [](text::Shape shape) {
        char utf8[4];
        return std::string(utf8, SDL_UCS4ToUTF8(text::kShapes + shape, utf8));
    };
    switch (SDL_GetGamepadButtonLabel(gamepad, static_cast<SDL_GamepadButton>(source))) {
        case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return of(text::kCross);
        case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return of(text::kCircle);
        case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return of(text::kSquare);
        case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return of(text::kTriangle);
        default: return {};
    }
}

// The row's text, or nothing when there is no such row.
std::string row(const Strings& strings, const std::string& key, const std::string& name = {}) {
    std::string text = strings.text({key, {{"key", name}}});
    return text == key ? std::string() : text;
}

std::string name_on(SDL_Gamepad* gamepad, const std::string& button, const Strings& strings) {
    if (GamepadInput two; read_gamepad_input(button, &two) && !two.held.empty())
        return strings.text({"button.two", {{"held", name_on(gamepad, two.held, strings)}, {"pressed", name_on(gamepad, two.pressed, strings)}}});
    const int source = gamepad_source(button);
    if (std::string shape = shape_of(gamepad, source); !shape.empty()) return shape;
    if (const char* const label = label_of(gamepad, source)) return strings.text({label, {}});
    for (const char* const place : {"south", "east", "west", "north"})
        if (gamepad_source(place) == source) return strings.text({std::string("button.") + place, {}});
    const std::string key = "button." + button, name = strings.text({key, {}});
    return name == key ? button : name;   // SDL knows more buttons than have a row
}

const char* maker_of(SDL_Gamepad* gamepad) {
    switch (SDL_GetGamepadType(gamepad)) {
        case SDL_GAMEPAD_TYPE_XBOX360:
        case SDL_GAMEPAD_TYPE_XBOXONE: return ".xbox";
        case SDL_GAMEPAD_TYPE_PS3:
        case SDL_GAMEPAD_TYPE_PS4:
        case SDL_GAMEPAD_TYPE_PS5: return ".playstation";
        default: break;
    }
    // One that SDL has no maker for, but with the A below as on an Xbox gamepad, has the rest as there too. On a Nintendo one the B is below.
    return SDL_GetGamepadButtonLabel(gamepad, SDL_GAMEPAD_BUTTON_SOUTH) == SDL_GAMEPAD_BUTTON_LABEL_A ? ".xbox" : "";
}

// `two_are`: the row for two buttons together.
std::string short_name_on(SDL_Gamepad* gamepad, const std::string& button, const Strings& strings, const char* two_are) {
    if (GamepadInput two; read_gamepad_input(button, &two) && !two.held.empty())
        return strings.text({two_are, {{"held", short_name_on(gamepad, two.held, strings, two_are)}, {"pressed", short_name_on(gamepad, two.pressed, strings, two_are)}}});
    const int source = gamepad_source(button);
    if (std::string shape = shape_of(gamepad, source); !shape.empty()) return shape;
    if (const char* const label = label_of(gamepad, source)) {
        const std::string found = row(strings, std::string(label).replace(0, 6, "button.short"));
        return found.empty() ? strings.text({label, {}}) : found;
    }
    const std::string key = "button.short." + button;
    for (const std::string& each : {key + maker_of(gamepad), key})
        if (const std::string found = row(strings, each); !found.empty()) return found;
    return name_on(gamepad, button, strings);
}

std::string short_key(const std::string& key, const Strings& strings) {
    if (const std::string found = row(strings, "button.key." + key); !found.empty()) return found;
    const std::string_view keypad = "Keypad ";
    if (key.starts_with(keypad)) return strings.text({"button.key.keypad", {{"key", key.substr(keypad.size())}}});
    return key;
}

std::string short_stick(const ControlSettings& settings, SDL_Gamepad* gamepad, const Strings& strings) {
    if (gamepad) return settings.circle_pad == "left" ? std::string() : strings.text({"button.short.stick_right", {}});
    std::string all;
    for (const Control side : {kCircleUp, kCircleLeft, kCircleDown, kCircleRight}) all += settings.keys[side].empty() ? "-" : short_key(settings.keys[side].front(), strings);
    return all;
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
        return button_name(each.control, settings, gamepad, strings);
    }
    return strings.text({"button.none", {}});
}

// Nothing when that is what is on the console's own.
static std::string sign_of(Control control, const std::string& own, const ControlSettings& settings, SDL_Gamepad* gamepad, const Strings& strings) {
    std::string sign;
    if (gamepad && !settings.buttons[control].empty()) {
        const std::string& button = settings.buttons[control].front();
        if (button == own) return {};
        sign = short_name_on(gamepad, button, strings, own.empty() ? "button.short.two" : "button.short.two_in_picture");
    } else if (!settings.keys[control].empty()) {
        const std::string& key = settings.keys[control].front();
        sign = key.size() == 1 && key != own ? strings.text({"button.key.letter", {{"key", key}}}) : short_key(key, strings);
    }
    if (sign.empty()) return strings.text({"button.short.none", {}});
    return sign == own ? std::string() : sign;
}

std::string button_sign(uint64_t input, const ControlSettings& settings, SDL_Gamepad* gamepad, const Strings& strings) {
    if (input == game::kInputStickX) return short_stick(settings, gamepad, strings);
    for (const InputControl& each : kButtons)
        if (each.input == input) return sign_of(each.control, each.sign, settings, gamepad, strings);
    return strings.text({"button.short.none", {}});
}

std::string button_name(Control control, const ControlSettings& settings, SDL_Gamepad* gamepad, const Strings& strings) {
    if (gamepad && !settings.buttons[control].empty()) return name_on(gamepad, settings.buttons[control].front(), strings);
    return settings.keys[control].empty() ? strings.text({"button.none", {}}) : settings.keys[control].front();
}
std::string button_sign(Control control, const ControlSettings& settings, SDL_Gamepad* gamepad, const Strings& strings) { return sign_of(control, "", settings, gamepad, strings); }

std::string printed_name(SDL_Gamepad* gamepad, const std::string& button, const Strings& strings) {
    if (const char* const label = label_of(gamepad, gamepad_source(button))) return strings.text({label, {}});
    const char* maker = "";
    switch (SDL_GetGamepadType(gamepad)) {
        case SDL_GAMEPAD_TYPE_XBOXONE: maker = ".xbox"; break;
        case SDL_GAMEPAD_TYPE_PS3: maker = ".ps3"; break;
        case SDL_GAMEPAD_TYPE_PS4: maker = ".ps4"; break;
        case SDL_GAMEPAD_TYPE_PS5: maker = ".ps5"; break;
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: maker = ".nintendo"; break;
        default: break;
    }
    for (const std::string& key : {"button." + button + maker, "button." + button})
        if (std::string name = row(strings, key); !name.empty()) return name;
    return button;
}

}  // namespace msr
