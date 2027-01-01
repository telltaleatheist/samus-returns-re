// The console's buttons and sticks as the player's settings name them, and which keys and gamepad buttons work them.
// docs/config.md, "Controls".
#pragma once
#include <array>
#include <map>
#include <string>
#include <vector>

namespace msr {

enum Control {
    kA, kB, kX, kY, kL, kR, kZL, kZR, kStart, kSelect, kUp, kDown, kLeft, kRight,
    kCircleUp, kCircleDown, kCircleLeft, kCircleRight,     // the Circle Pad, pushed all the way
    kSecondUp, kSecondDown, kSecondLeft, kSecondRight,     // the second stick, the same
    kMap,                                                  // ours, as those below: the game doesn't hear of it
    kBall, kSuperMissile, kSwitchBeam, kGrapple,           // what the lower screen was touched for in play (upgrades/lower_screen_buttons.h)
    kMapToSamus,                                           // on the whole map
    kControlCount
};

struct ControlDefault {
    const char* name;     // in settings.toml
    const char* key;      // SDL's name of the key, "" for none
    const char* button;   // "" for none
    // While its button is also held for a combination, a press counts only once it is let go without one. The others go down at once: they can't wait, or are held.
    bool waits;
};
extern const std::array<ControlDefault, kControlCount> kControls;

// What one gamepad has of its own, in place of what all of them have.
struct GamepadControls {
    std::map<int, std::vector<std::string>> buttons;   // by the Control
    std::string circle_pad;                            // "" when it has none of its own
};

struct ControlSettings {
    using Names = std::array<std::vector<std::string>, kControlCount>;   // any one of them works the control
    Names keys, buttons;
    std::string circle_pad = "left";   // the gamepad's stick that is the Circle Pad; the other is the second stick
    int dead_zone = 10;                // percent of a stick's travel that counts as the middle, 0 to 90
    int full_at = 95;                  // percent of it that already counts as all the way, above the dead zone, to 100
    int trigger = 40;                  // percent of a trigger's travel that presses it, 1 to 100

    std::map<std::string, GamepadControls> gamepads;   // by SDL's GUID of the gamepad: all that the file has a table for
    bool keyboard_in_file = false;                     // it has one for the keyboard

    ControlSettings();                 // the defaults
    ControlSettings on_gamepad(const std::string& guid) const;   // with what that one has of its own
};

bool is_key(const std::string& name);
// What a gamepad's list has: one button, or two joined by a plus, the one to hold first ("rightstick+dpright").
struct GamepadInput {
    std::string held, pressed;   // `held` is "" for one button
};
bool read_gamepad_input(const std::string& text, GamepadInput* out);
bool may_be_two(Control control);   // all but the sticks' directions
// "south", "east", "west", "north" by position, "lefttrigger", "righttrigger", or SDL's name of a gamepad's button.
bool is_gamepad_button(const std::string& name);

}  // namespace msr
