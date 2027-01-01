// SPDX-License-Identifier: MIT
// The PC's gamepads and keyboard as the console's buttons and sticks (docs/input.md, "On the PC"). The gamepad connected
// first plays, and the keyboard always does.
// The gamepads' handling and the sticks' scaling are adapted from the A Link Between Worlds rebuild's pad_input (MIT). The scaling
// goes back to albw-native's, MIT, Copyright (c) 2026 albw-native contributors (licenses/albw-native-MIT.txt).
#pragma once
#include <SDL3/SDL.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "game/input/input_source.h"
#include "platform/input/controls.h"

namespace msr {

// A gamepad's buttons by SDL's number, then its two triggers.
constexpr int kLeftTrigger = SDL_GAMEPAD_BUTTON_COUNT, kRightTrigger = kLeftTrigger + 1, kSourceCount = kRightTrigger + 1;
constexpr int kNoSource = -1;
int gamepad_source(const std::string& name);

// Something held or not, shown to the game once a step. What was pressed and let go between two steps is held for one of
// them, and what was let go and pressed again is let go for one, so no press is lost.
class Latch {
public:
    void set(bool down) {
        m_unseen_press |= down && !m_down;
        m_down = down;
    }
    bool step() {
        if (m_shown)
            m_shown = m_down && !m_unseen_press;
        else if (m_down || m_unseen_press)
            m_shown = true, m_unseen_press = false;
        return m_shown;
    }

private:
    bool m_down = false, m_shown = false, m_unseen_press = false;
};

// A stick's position, each axis -1 to 1, as the console's -154 to 154 (kFarthest) along the same direction.
constexpr int kFarthest = 154;
void scale_stick(float x, float y, const ControlSettings& settings, int16_t* out_x, int16_t* out_y);

class PcInput final : public game::InputSource {
public:
    explicit PcInput(const ControlSettings& settings);
    ~PcInput() override;
    PcInput(const PcInput&) = delete;
    PcInput& operator=(const PcInput&) = delete;

    bool start();                                  // SDL's gamepads; false when it has none to give, and the keyboard still works
    // Gamepads are heard also while no window has the keyboard, until one gets it for the first time: started from a terminal a window may come up without it.
    // SDL drops what they send otherwise.
    void hear_before_focus();
    void use(const ControlSettings& settings);     // from now on
    // What works the controls now: the settings, with what the gamepad that plays has of its own.
    const ControlSettings& in_use() const { return m_settings; }
    void handle_event(const SDL_Event& event);     // keys, gamepads, and gamepads that come and go
    void touch(bool down, float x, float y);       // on the lower screen, 320 by 240: for whoever shows it
    SDL_Gamepad* playing() const { return m_gamepads.empty() ? nullptr : m_gamepads.front().handle; }   // null: only the keyboard
    // A combination's second button does nothing else from its press until it is let go (docs/input.md, "Two buttons together").
    void step();                                   // what happened up to now is what the game sees until the next step

    bool map_pressed() const { return m_map_pressed; }      // the map's button went down since the step before
    // What the game is shown of a control, also of ours: held in this step, and pressed since the one before.
    bool is_held(Control control) const { return m_shown[control]; }
    bool is_pressed(Control control) const { return m_shown[control] && !m_shown_before[control]; }
    bool cancel_pressed() const { return m_cancel_pressed; }   // the same of B
    // While something of ours is over the game and the game waits. What was pressed meanwhile isn't shown to it until it is let go; what it knew as held, and
    // still is, goes on.
    void game_waits();
    void game_goes_on();

    bool has_second_stick() override { return true; }       // as a New 3DS
    bool second_stick_answers() override { return true; }
    bool newest_pad(game::PadSample* sample) override;
    bool newest_pad_with_second_stick(game::PadSample* sample) override;
    bool newest_touch(game::TouchSample* sample) override;
    bool is_withheld() override { return false; }

private:
    void open(SDL_JoystickID id);
    void close(SDL_JoystickID id);
    void bind();             // m_settings, and the keys and buttons in them, for the gamepad that plays
    void read_gamepad();     // the playing one's buttons and sticks as they are now
    void refresh();          // the controls, from the keys and the buttons
    void set_source(int source, bool down);   // one of the playing gamepad's, with the combinations that it is in
    bool works(int source, int control) const;
    void forget_taps();      // what is down now and waits for a combination does nothing by itself any more
    void show();             // the controls that aren't withheld, as the console's

    struct Gamepad {
        SDL_JoystickID id;
        SDL_Gamepad* handle;
    };

    ControlSettings m_given, m_settings;
    std::array<std::vector<SDL_Scancode>, kControlCount> m_keys_of;
    std::array<std::vector<int>, kControlCount> m_sources_of;
    struct Combination {
        int held, pressed;
    };
    std::array<std::vector<Combination>, kControlCount> m_combinations_of;
    std::array<bool, kSourceCount> m_is_held_for_one{};
    std::vector<Gamepad> m_gamepads;   // in the order they connected: the first plays
    std::array<bool, SDL_SCANCODE_COUNT> m_key_down{};
    std::array<bool, kSourceCount> m_source_down{};
    std::array<bool, kSourceCount> m_in_combination{};   // as the second button, until it is let go
    std::array<bool, kSourceCount> m_no_tap{};           // down, and its being let go won't count as a tap
    std::array<uint32_t, kSourceCount> m_pressed_as{};   // the count of presses at its own
    uint32_t m_presses = 0;
    int m_tapped = kNoSource;
    std::array<int, kControlCount> m_combined_by;        // the second button that holds it down
    std::array<float, 4> m_axes{};     // the left stick, then the right one
    std::array<Latch, kControlCount> m_controls;
    Latch m_pen;
    game::PadSample m_pad;
    game::TouchSample m_touch;
    uint16_t m_pen_x = 0, m_pen_y = 0;
    bool m_started = false;
    bool m_until_focus = false;   // gamepads are heard without it
    std::array<bool, kControlCount> m_held{}, m_shown{}, m_shown_before{}, m_kept{}, m_withheld{};
    bool m_map_pressed = false, m_cancel_pressed = false;
};

}  // namespace msr
