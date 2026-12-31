// How the main menu's states show and hide its parts.
#pragma once
#include "game/menus/main_menu.h"
#include "game/menus/menu_looks.h"

namespace msr::game {

// Where the three files are.
constexpr float kSlotAcross = 0.109375f;
constexpr float kSlotDown[3] = {-0.004166f, 0.245833f, 0.495833f};
constexpr const char* kAcceptSound = "gui/hud_ok.wav";        // of 0x00755A34
constexpr const char* kFullTank = "IconLife_full_02_BN";     // of 0x00795E64
constexpr const char* kEmptyTank = "IconLife_Empty_02_BN";   // of 0x00795E78
const char* name_of_difficulty(int32_t difficulty);          // @ 0x004C5244
constexpr LinePlace kSlotLines{0.95f, 1, 1.05f, 0, 0.020833f, 0.229166f};

// Its text and its mark go with it. @ 0x004C840C
inline void place_big_button(const BigMenuButton& button, const Vector2& at) {
    place(button.m_base, at);
    place(button.m_label, {at.x + 0.040625f, at.y + 0.041666f});
    place(button.m_badge, {at.x + button.m_badge_at.x, at.y + button.m_badge_at.y});
}

// The mark for something new on a large button, which is seen only while the button is there.
inline void put_badge(BigMenuButton& button, bool on) {
    if (button.m_badge_is_on == on) return;
    button.m_badge_is_on = on;
    if (button.m_badge) button.m_badge->set_enabled(on && button.m_base && button.m_base->m_own.m_enabled);
}

}  // namespace msr::game
