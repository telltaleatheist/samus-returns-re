// The HUD's panels can't be used for a while, as in an elevator. docs/menus.md, "The lock of the panels"
#pragma once
#include <cstddef>

namespace msr::game {

// The HUD's three panels, and the map on the lower screen: which of them stay lit while they are locked.
enum HudPanel : size_t { kUpperPanel, kLowerPanel, kSidePanel, kMapPanel };
struct LitPanels {
    bool upper = false, lower = false, side = false, map = false;
    bool operator[](size_t panel) const { return panel == kUpperPanel ? upper : panel == kLowerPanel ? lower : panel == kSidePanel ? side : map; }
};
inline constexpr LitPanels kAllLit{true, true, true, true};

// Of the menu of play; without one these do nothing.
void lock_panels(const LitPanels& stay_lit = {});
void unlock_panels();
void unlock_panels_for_abilities();                       // as she may use her abilities again
bool panels_are_locked();
void let_abilities_unlock(bool let);                  // or whatever locks them has to unlock them itself. @ 0x0049DFD0

}  // namespace msr::game
