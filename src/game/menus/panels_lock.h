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
void stop_cancel_hum();                                   // of the button that ends all abilities, as play waits or is left. @ 0x004FC730
bool panels_are_locked();
// Ours: as in the original, or by what stands in place of amiibo (g_gifts_now in ingame_menu.h).
bool tells_of_amiibo();                               // or of the bags, in the game's own messages
bool title_has_amiibo();                              // buttons at the title that lead to them
void let_abilities_unlock(bool let);                  // or whatever locks them has to unlock them itself. @ 0x0049DFD0

}  // namespace msr::game
