// What the player has, as others ask for it.
#pragma once
#include "game/world/component.h"

namespace msr::game {

// For the inventory part, CInventoryComponent, which isn't ported. In the original they ask it at 0x001C895C.
class PlayerItems : public CComponent {
 public:
    virtual float amount(const StringId& item) const = 0;   // 0 for one that isn't there
};

}  // namespace msr::game
