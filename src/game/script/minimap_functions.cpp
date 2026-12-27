// The native functions for the map of the lower screen. docs/minimap.md.
#include <string>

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

namespace {

game::MinimapCell* current_cell() { return g_minimap && g_minimap->m_shown ? g_minimap->m_shown->cell(g_minimap->m_last_column, g_minimap->m_last_row) : nullptr; }

// A column and a row.
game::MinimapCell* given_cell(lua_State* L) {
    int32_t column = 0, row = 0;
    return read_arguments(L, "ii", &column, &row) && g_minimap && g_minimap->m_shown ? g_minimap->m_shown->cell(column, row) : nullptr;
}

int update_items(game::MinimapCell* cell) {
    if (cell) g_minimap->m_shown->update_items(*cell);
    return 0;
}
int update_signs(game::MinimapCell* cell) {
    if (cell) g_minimap->m_shown->update(*cell);
    return 0;
}

int open_way_on_map(lua_State* L, int32_t beside) {
    int32_t column = 0, row = 0;
    if (read_arguments(L, "ii", &column, &row) && g_minimap && g_minimap->m_shown) g_minimap->m_shown->open_way_between(column + beside, row);
    return 0;
}

}  // namespace

int update_items_on_map(lua_State*) { return update_items(current_cell()); }
int update_items_on_map_at(lua_State* L) { return update_items(given_cell(L)); }
int update_signs_on_map(lua_State*) { return update_signs(current_cell()); }
int update_signs_on_map_at(lua_State* L) { return update_signs(given_cell(L)); }

// The way from that square to the one on its right, or on its left.
int open_way_on_map_to_right(lua_State* L) { return open_way_on_map(L, 0); }
int open_way_on_map_to_left(lua_State* L) { return open_way_on_map(L, -1); }

// How many of the tanks of a map she has, from 0 to 1. It is given all its levels' names, with "|" between. Nothing for a map there isn't or that has none.
int progress_on_map(lua_State* L) {
    const char* name = nullptr;
    if (!read_arguments(L, "s", &name) || !g_minimap) return 0;
    const StringId asked(name);
    for (const game::MinimapScenario& each : g_minimap->m_maps) {
        if (!(each.m_data.m_name == asked)) continue;
        const auto [all, taken] = each.count_items();
        if (!all) return 0;
        lua_pushnumber(L, static_cast<float>(taken) / static_cast<float>(all));
        return 1;
    }
    return 0;
}

// All teleporters are found, all maps seen and scanned, all of the legend known. Only the menus for testing that are left in the game's files call it.
// Left out: that the teleporters of this level are switched on, too (+0x204 of their part).
int show_all_of_maps(lua_State*) {
    using game::Minimap;
    struct Teleporter {
        const char *level, *name;
    };
    static constexpr Teleporter kTeleporters[] = {{"s000_surface", "00_01"}, {"s000_surface", "00b_01"}, {"s010_area1", "01_01"}, {"s028_area2c", "02_01"}, {"s020_area2", "02_02"},
        {"s020_area2", "02_03"}, {"s025_area2b", "02_04"}, {"s030_area3", "03A_001"}, {"s030_area3", "03A_002"}, {"s036_area3c", "03_01"}, {"s033_area3b", "03B_001"}, {"s033_area3b", "03B_002"},
        {"s040_area4", "04_01"}, {"s050_area5", "05_01"}, {"s060_area6", "06A_001"}, {"s067_area6c", "06C_001"}, {"s065_area6b", "06B_001"}, {"s060_area6", "06A_002"}, {"s070_area7", "07_01"},
        {"s070_area7", "07_02"}, {"s090_area9", "09_01"}, {"s090_area9", "09_02"}, {"s100_area10", "10_01"}, {"s100_area10", "10_02"}};
    static constexpr const char* kLegend[] = {"item_energytank", "item_missiletank", "item_supermissiletank", "item_powerbombtank", "item_senergytank", "itemsphere", "itemenabled", "itemdisabled",
        "energyrecharge", "ammorecharge", "savestation", "teleporter", "teleporteroff", "systemmechdna", "systemmechdnaoff", "spenergybestowalstatue", "spenergycloud", "item_ship", "doorpowerright",
        "doorclosedright", "doorchargeright", "doormissileright", "doorsupermissileright", "doorpowerbombright", "doorwaveright", "doorspazerright", "doorplasmaright", "husk", "Metroid_A", "Metroid_B"};
    static constexpr struct {
        const char* level;
        int32_t steps;
    } kProgress[] = {{"s000_surface", 14}, {"s010_area1", 14}, {"s020_area2", 18}, {"s030_area3", 21}, {"s040_area4", 21}, {"s060_area6", 23}, {"s070_area7", 12}, {"s090_area9", 13}, {"s100_area10", 14}};
    if (!game::g_game) return 0;
    game::Blackboard& board = game::g_game->m_board;
    for (const Teleporter& each : kTeleporters)
        board.set(StringId("teleport_locations").hash(), StringId((std::string("LE_Teleporter_") + each.name).c_str()), String(each.level));
    if (g_minimap) {
        for (const char* const sign : kLegend) Minimap::know(StringId(sign), true);
        for (game::MinimapScenario& each : g_minimap->m_maps) {
            each.visit_and_scan_all(&each == g_minimap->m_shown);
            each.keep(board);
        }
    }
    board.set(StringId("s000_surface").hash(), StringId("s110_surfaceb_discovered"), true);
    board.set(StringId("GAME").hash(), StringId("AMIIBO_MENU_UNLOCKED"), true);
    for (const auto& each : kProgress) board.set(StringId("GAME_PROGRESS").hash(), StringId((std::string(each.level) + "_PROGRESS").c_str()), each.steps);
    return 0;
}

}  // namespace msr::script
