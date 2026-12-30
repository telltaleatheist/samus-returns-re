// The menu of play of which only the lock of the HUD's panels is there, and that play with the HUD is asked for. panels_noted.py has the original's side, and the same line.
#pragma once
#include <cstdio>

#include "game/engine/game_object.h"
#include "game/menus/ingame_menu.h"

namespace {

int panels_begun = 0;

// Another lock each time, as a new level or player is made. g_game has to be there.
void begin_panels(bool can_be_locked = true) {
    auto* const menu = new msr::game::CIngameMenu;
    msr::game::g_game->m_menu_of_play = msr::ObjectRef(menu);
    const int count = panels_begun++;
    menu->m_is_locked = can_be_locked && count & 1;
    menu->m_stay_lit = {(count >> 1 & 1) != 0, (count >> 2 & 1) != 0, (count >> 3 & 1) != 0, (count >> 4 & 1) != 0};
    menu->m_abilities_dont_unlock = count % 3 == 1;
}

msr::game::CIngameMenu& panels() { return *static_cast<msr::game::CIngameMenu*>(msr::game::g_game->m_menu_of_play.get()); }

void say_panels() {
    auto& menu = panels();
    std::printf("panels %d %d%d%d%d %d%s\n", menu.m_is_locked, menu.m_stay_lit.upper, menu.m_stay_lit.lower, menu.m_stay_lit.side, menu.m_stay_lit.map, menu.m_abilities_dont_unlock,
                menu.m_is_changing && menu.m_next_state == msr::game::CIngameMenu::kPlay ? " comes" : "");
    menu.m_is_changing = false;
}

}  // namespace
