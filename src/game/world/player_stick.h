// The stick, as what a player's character does by it asks for it.
#pragma once

namespace msr::game {

struct StickNow {
    float x = 0, y = 0;                              // from -1 to 1, to the right and up
    float length = 0;                                // 1 when it is pushed all the way
};

// In the original her input part, CInputComponent, which isn't ported: its +0xBA4, +0xBA8 and +0xBAC. That one derives from this.
class PlayerStick {
 public:
    virtual ~PlayerStick() = default;
    virtual StickNow stick() const = 0;
};

}  // namespace msr::game
