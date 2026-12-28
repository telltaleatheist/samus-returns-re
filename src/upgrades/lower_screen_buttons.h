// Ours: buttons for what the 3DS's lower screen was touched for in play. Each leads to what the touch led to, so the game's own rules say what comes of it. docs/one-view.md, "What a touch did".
#pragma once

namespace msr {

class LowerScreenButtons {
public:
    struct Now {
        bool ball_pressed = false, switch_beam_pressed = false, grapple_pressed = false;
        bool super_missiles_held = false;
    };
    void step(const Now& now);   // once a step of the game, before it

private:
    bool super_missiles_chosen_ = false;   // by the button here, and not yet given back to the missiles
};

}  // namespace msr
