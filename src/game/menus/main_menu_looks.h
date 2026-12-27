// How the main menu's states show and hide its parts.
#pragma once
#include "game/menus/main_menu.h"
#include "game/menus/menu_looks.h"

namespace msr::game {

// Where the three files are.
constexpr float kSlotAcross = 0.109375f;
constexpr float kSlotDown[3] = {-0.004166f, 0.245833f, 0.495833f};
constexpr LinePlace kSlotLines{0.95f, 1, 1.05f, 0, 0.020833f, 0.229166f};

}  // namespace msr::game
