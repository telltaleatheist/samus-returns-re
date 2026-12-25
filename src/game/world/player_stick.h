// The stick, as what a player's character does by it asks for it.
#pragma once
#include "game/world/component.h"

namespace msr::game {

struct StickNow {
    float x = 0, y = 0;                              // from -1 to 1, to the right and up
    float length = 0;                                // exactly 1 when it is pushed far enough to run, past 0.7071 of the way
};

// Her input part, CInputComponent, derives from this (input_component.h). In the original its +0xBA4, +0xBA8 and +0xBAC are read.
class PlayerStick : public CComponent {
 public:
    virtual StickNow stick() const = 0;
};

}  // namespace msr::game
