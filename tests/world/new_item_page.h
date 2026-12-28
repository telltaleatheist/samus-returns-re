// What the tests of the game itself share about the pause menu's page for what is new, which an ability's window leads to.
#pragma once
#include "game/menus/ingame_menu.h"

// From when it comes until it has gone.
inline bool is_on_new_page(const msr::game::CIngameMenu& menu) {
    const auto is_new = [](int32_t state) { return state == msr::game::CIngameMenu::kNewAbilityPage || state == msr::game::CIngameMenu::kNewItemPage; };
    return is_new(menu.m_state) || (menu.m_is_changing && is_new(menu.m_next_state));
}
// B leads out of it once the text was read.
inline bool new_page_is_read(const msr::game::CIngameMenu& menu) { return is_on_new_page(menu) && !menu.m_is_changing && !menu.m_back.m_is_on; }
