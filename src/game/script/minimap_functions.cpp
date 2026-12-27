// The native functions for the map of the lower screen. docs/minimap.md.
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/minimap/minimap.h"
#include "game/script/arguments.h"
#include "game/script/native_functions.h"
#include "game/world/entity_lists.h"

namespace msr::script {

using game::g_minimap;

int lock_map(lua_State*) {
    if (g_minimap) g_minimap->lock(true);
    return 0;
}

int unlock_map(lua_State*) {
    if (g_minimap) g_minimap->m_jumps = true, g_minimap->lock(false);
    return 0;
}

// As a level begins with Samus in an elevator: the map stays where that is.
int show_elevator_on_map(lua_State* L) {
    const char* name = nullptr;
    if (!read_arguments(L, "s", &name)) return 0;
    game::CEntity* const elevator = game::game_entities().find(StringId(name), game::EntityLists::kAsScripts);
    if (g_minimap && elevator) g_minimap->lock(true), g_minimap->m_instead = game::EntityHandle(elevator);
    return 0;
}

// FIX (A), in these three: without a map the original reads through null.
int visit_all_of_map(lua_State*) {
    if (!g_minimap || !g_minimap->m_shown) return 0;
    g_minimap->m_shown->visit_all();
    g_minimap->m_shown->keep(game::g_game->m_board);
    return 0;
}

int visit_all_of_map_with(lua_State* L) {
    const char* level = nullptr;
    if (!read_arguments(L, "s", &level) || !g_minimap) return 0;
    if (game::MinimapScenario* const its = g_minimap->find(StringId(level))) {
        its->visit_all();
        its->keep(game::g_game->m_board);
    }
    return 0;
}

int visit_and_scan_all_of_map(lua_State*) {
    if (!g_minimap || !g_minimap->m_shown) return 0;
    g_minimap->m_shown->visit_and_scan_all(true);
    g_minimap->m_shown->keep(game::g_game->m_board);
    return 0;
}

}  // namespace msr::script
