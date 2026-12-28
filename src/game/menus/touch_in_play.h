// What a touch of the lower screen does while the game is played: on the map, and on the buttons that choose what her gun fires. docs/one-view.md, "What a touch did".
#pragma once
#include <cstdint>

namespace msr::game {

// On the map, but for its right third: Samus becomes the ball, and the ball Samus, upright. Asked for as two pushes down, or one up, ask for it. Left out: nothing during
// the Spider Ball's boost either (+0x284 of the ball at 3, beside the 2 for what it holds on to), which isn't there. @ 0x00510748
void touch_map();

// The buttons for what she fires. While her missiles are readied the first two choose between those: the missiles and the Super Missiles.
enum class WeaponButton : uint32_t { kBeams, kIceBeam, kGrappleBeam };
// Left out: that the one that is chosen already blinks, with a sound. @ 0x004901DC, 0x00490390 and 0x00490544
void touch_weapon(WeaponButton button);

}  // namespace msr::game
