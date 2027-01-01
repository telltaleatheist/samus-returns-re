// Presses and touches made up for a run without a window (--press), from the gamepad on: SDL's virtual one. docs/input.md, "On the PC".
#pragma once
#include <SDL3/SDL.h>

#include <cstdint>
#include <string>
#include <vector>

#include "platform/input/pc_input.h"

namespace msr {

// At that frame, for one frame: a control by its number, or a touch of the lower screen.
struct MadeUpPress {
    static constexpr int kTouch = -1;
    uint32_t frame;
    int control;
    float x = 0, y = 0;
};

// "60:a,90:b,120:touch=160x200", the controls as settings.toml names them. False when it isn't that, with the part that isn't.
bool read_presses(const std::string& text, std::vector<MadeUpPress>* presses, std::string* wrong);

class MadeUpInput {
public:
    explicit MadeUpInput(std::vector<MadeUpPress> presses) : m_presses(std::move(presses)) {}
    ~MadeUpInput();
    MadeUpInput(const MadeUpInput&) = delete;
    MadeUpInput& operator=(const MadeUpInput&) = delete;

    static void only_made_up_gamepads();   // before SDL looks for any: one on the desk would play in its place
    // Plugs it in, once `input` has started. False, with SDL's words, when SDL has none to give, or no button is set for a control.
    bool start(const ControlSettings& settings);
    void step(uint32_t frame, PcInput& input);   // before SDL's events are taken

private:
    void press(int source, bool down);

    std::vector<MadeUpPress> m_presses;
    struct Sources {
        int held = kNoSource, pressed = kNoSource;   // `held` only for a combination
    };
    std::vector<Sources> m_sources;   // the gamepad's buttons for each
    SDL_JoystickID m_id = 0;
    SDL_Joystick* m_joystick = nullptr;
};

}  // namespace msr
