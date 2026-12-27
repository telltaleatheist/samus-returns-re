#include "upgrades/station_choice.h"

#include <algorithm>
#include <cstdlib>
#include <string_view>
#include <tuple>
#include <utility>

#include "game/engine/game_object.h"
#include "game/menus/world_map_areas.h"
#include "game/minimap/minimap.h"
#include "game/world/script_component.h"
#include "game/world/teleporter_component.h"

namespace msr {

using namespace game;

std::function<std::u16string()> g_station_choice_help;

namespace {

constexpr int kPushed = 77;                          // half of the way that a stick goes
constexpr const char* kSecondSurface = "LE_Teleporter_00b_01";

size_t area_of(const std::string& level) {
    for (size_t i = 0; i < kWorldMapAreas.size(); ++i)
        if (("|" + std::string(kWorldMapAreas[i].m_levels) + "|").find("|" + level + "|") != std::string::npos) return i;
    return 0;
}

// Those that the game's blackboard has, but not the one that she stands in. As the menu's state 14 finds them (0x0047C024), and their levels as 0x005CB1F0 says. The names are those
// of the maps' signs: a saved game brings only their numbers back.
std::vector<StationChoice::Station> others_than(const StringId& own) {
    std::vector<StationChoice::Station> all;
    if (!g_minimap) return all;
    for (const MinimapScenario& map : g_minimap->m_maps)
        for (const MinimapSquare& square : map.m_data.m_squares)
            for (const MinimapSign& sign : square.m_signs) {
                const StringId name(sign.m_entity.c_str());
                String level("");
                if (!(sign.m_is & MinimapSign::kTeleporter) || name == own || !g_game->m_board.get(teleport_locations().hash(), name, &level)) continue;
                StationChoice::Station its{name.c_str(), name == StringId(kSecondSurface) ? "s110_surfaceb" : level.c_str(), map.m_data.m_levels[0]};
                its.area = area_of(its.map.c_str());
                its.column = square.m_column, its.row = square.m_row;
                all.push_back(std::move(its));
            }
    std::ranges::sort(all, {}, [](const StationChoice::Station& each) { return std::tie(each.area, each.column, each.name); });
    return all;
}

// To the next one, right or down, or to the one before.
int way_of(const PadSample& pad) {
    if (pad.held & (kButtonRight | kButtonDown)) return 1;
    if (pad.held & (kButtonLeft | kButtonUp)) return -1;
    const bool across = std::abs(pad.x) >= std::abs(pad.y);
    const int far = across ? pad.x : -pad.y;
    return far >= kPushed ? 1 : far <= -kPushed ? -1 : 0;
}

}  // namespace

void StationChoice::step(const PadSample& pad) {
    if (CEntity* const asks = std::exchange(g_station_that_asks, EntityHandle()).get()) open(*asks, pad);
    if (!is_open_) return;
    CEntity* const from = from_.get();
    CScriptComponent* const script = from ? script_of(*from) : nullptr;
    const uint32_t pressed = pad.held & ~std::exchange(held_before_, pad.held);
    const int way = way_of(pad), before = std::exchange(way_before_, way);
    if (!script) return close();
    if (stations_.empty() || pressed & kButtonB) {
        close();
        script->call_own("OnTeleportCancel");
    } else if (pressed & kButtonA) {
        const Station to = chosen();
        close();
        script->call_own("OnTeleportAccept", {to.name.c_str(), to.level.c_str()});
    } else if (way && way != before) {
        at_ = (at_ + stations_.size() + size_t(way)) % stations_.size();
        show_map();
    }
}

// What is held as it opens, the button that said yes, isn't an answer.
void StationChoice::open(CEntity& from, const PadSample& pad) {
    close();
    from_ = EntityHandle(&from);
    stations_ = others_than(from.name);
    at_ = 0;
    held_before_ = pad.held, way_before_ = way_of(pad);
    is_open_ = true;
    if (g_minimap) her_column_ = g_minimap->m_last_column, her_row_ = g_minimap->m_last_row;
    if (!stations_.empty()) show_map();
}

void StationChoice::close() {
    if (!std::exchange(is_open_, false) || !g_minimap || !g_game) return;
    g_minimap->show(String(""), GameObject::blackboard_section_of(g_game->m_scenario), {});
    g_minimap->m_last_column = her_column_, g_minimap->m_last_row = her_row_;
}

void StationChoice::show_map() const {
    if (!g_minimap) return;
    g_minimap->show(String(""), chosen().map, {});
    const bool is_hers = g_minimap->m_shown == g_minimap->find(GameObject::blackboard_section_of(g_game->m_scenario));
    g_minimap->m_last_column = is_hers ? her_column_ : Minimap::kNowhere;
    g_minimap->m_last_row = is_hers ? her_row_ : Minimap::kNowhere;
}

}  // namespace msr
