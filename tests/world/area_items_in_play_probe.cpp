// The game itself, without a window: every tank of Area 7, which is one level, is taken one after another. Each says so, gives what the level's file says, counts once and is then known as taken, on the map too.
// The area is whole with the last one: the map has all of its items, and a file made then has all four quarters of its picture in the gallery. None is there again once the level is entered anew, nor after a save.
// She is put on each, as the way there isn't what is asked; a block before one is broken by the weapon that it asks for. Which there are is read from the player's files.
// With MSR_PICTURES, a folder, pictures are saved there, which asks the graphics card.
#include "used_in_play.h"

#include <set>

#include "game/menus/file_summary.h"
#include "game/minimap/minimap.h"
#include "game/world/blocks.h"
#include "game/world/pickable_component.h"
#include "game/world/special_energy_component.h"

namespace {

const char* const kArea = "s070_area7";
constexpr int kPicture = 6;                          // the area's in the gallery

struct Tank {
    std::string name;
    Vector3 at;
    StringId item, part, kept_as;
    float gives;
};
std::vector<Tank> tanks;                             // what isn't an ability

CPickableItemComponent* item_of(CEntity* it) { return it ? dynamic_cast<CPickableItemComponent*>(it->part(StringId("PICKABLE"))) : nullptr; }
CEntity* tank(const std::string& name) {
    for (const auto& each : game_entities().m_scenario->m_actors)
        if (CEntity* const it = each.get(); it && name == it->name.c_str() && item_of(it)) return it;
    return nullptr;
}
bool is_in_room(const CEntity* it) {
    for (const auto& each : game_entities().m_scenario->m_inside) if (each.get() == it) return true;
    return false;
}
int32_t counted(const char* section) {
    int32_t is = 0;
    g_game->m_board.get(StringId(section).hash(), StringId((std::string(kArea) + "_PROGRESS").c_str()), &is);
    return is;
}
bool is_kept(const Tank& its) {
    bool is = false;
    g_game->m_board.get(StringId(kArea).hash(), its.kept_as, &is);
    return is;
}
std::pair<uint32_t, uint32_t> on_map() {
    for (const MinimapScenario& each : g_minimap->m_maps)
        if (each.m_data.m_name == StringId(kArea)) return each.count_items();
    return {0, 0};
}
float most_of(const Tank& its) {
    if (its.part == StringId("LIFE")) return life().most();
    if (its.part == StringId("SPECIALENERGY")) return dynamic_cast<CSpecialEnergyComponent*>(who().part(its.part))->most();
    return has(its.item.c_str());
}
uint32_t quarters_of(Blackboard& board) {
    FileSummary shown;
    return summarize(g_game->m_profile_board, board, shown) ? uint32_t(shown.m_quarters_won[kPicture]) : 99;
}

bool comes(const char* level, uint32_t since) {
    if (!since) g_game->ask_for_scenario(String("c10_samus"), String(level), String("StartPoint0"), StringId("samus"), 0, String(""), String(""));
    return since >= 60 && !g_game->m_scenario_is_loading && std::string(level) == g_game->m_scenario.c_str();
}
bool arrives(uint32_t since) {
    if (!comes(kArea, since)) return false;
    std::set<std::string> kinds;
    size_t hidden = 0;
    for (const auto& each : game_entities().m_scenario->m_actors) {
        CEntity* const it = each.get();
        const auto* const its = item_of(it);
        if (!its || its->m_is_ability) continue;
        tanks.push_back({it->name.c_str(), it->place.place(), its->m_item, its->m_part, its->m_kept_as, its->m_amount}), kinds.insert(its->m_item.c_str()), hidden += its->m_block != nullptr;
    }
    std::printf("  %zu tanks of %zu kinds, %zu behind a block\n", tanks.size(), kinds.size(), hidden);
    check(tanks.size() == 12 && kinds.size() == 5 && hidden == 2, "the level has the twelve tanks that the count asks for, of all five kinds");
    return check(counted("GAME") == 0 && on_map() == std::pair{12u, 0u} && quarters_of(g_game->m_board) == 0, "none is taken"), true;
}

bool takes(uint32_t since) {
    static size_t which = 0, good = 0;
    static uint32_t began = 0;
    static float before = 0;
    static bool told = false;
    static uint32_t closed = 0;
    if (which == tanks.size()) return check(good == tanks.size(), "each of them says so, gives what it should, counts once and is taken: " + std::to_string(good)), true;
    const Tank& now = tanks[which];
    CEntity* const it = tank(now.name);
    auto* const its = item_of(it);
    const uint32_t at_it = since - began;
    if (!at_it) before = most_of(now), closed = 0, told = false;
    const bool open = menu().m_message.m_is_open;
    told = told || open;
    if (open) closed = at_it;
    press_a(open && since % 8 < 4);
    if (!told && at_it % 12 == 0) who().put_at(now.at);   // until the camera has come to its room, and that is there
    if (!told && at_it % 12 == 6 && its && its->m_block && its->m_block->m_state != BlockState::kBroken && is_in_room(it)) hit_block(*its->m_block, 1u << uint32_t(its->m_hidden_by), 0);
    if (at_it > 600) return check(false, now.name + " isn't taken"), true;
    if (!told || open || menu().m_state != CIngameMenu::kPlay || at_it < closed + 20) return false;
    if (!which) save("first_tank");
    // For a weapon that she hasn't the amount goes below 0, until that comes.
    const float more = most_of(now) - before;
    const bool is = is_kept(now) && now.gives > 0 && more == (before > 0 ? now.gives : -now.gives) && counted("GAME") == int32_t(which) + 1 && counted("GAME_PROGRESS") == int32_t(which) + 1;
    std::printf("  %s: %.0f and now %.0f, %.0f more, %d counted, %u on the map%s\n", now.name.c_str(), double(before), double(most_of(now)), double(more), counted("GAME"), on_map().second, is ? "" : ": WRONG");
    good += is, ++which, began = since + 1;
    return false;
}

void look(const std::string& when) {
    size_t there = 0;
    for (const Tank& each : tanks) {
        there += !is_kept(each);
    }
    check(there == 0 && counted("GAME") == 12 && on_map() == std::pair{12u, 12u}, when + " none is there again: " + std::to_string(there) + ", " + std::to_string(on_map().second) + " on the map");
}
bool is_whole(uint32_t since) {
    if (since < 30) return false;
    save("whole");
    return check(on_map() == std::pair{12u, 12u} && quarters_of(g_game->m_board) == 4, "the map has all of them, and the gallery's picture of the area is whole"), true;
}
bool goes(uint32_t since) { return comes("s065_area6b", since); }
// Each is stood on once more: it gives nothing.
bool comes_back(uint32_t since) {
    static uint32_t there = 0;
    if (!there) {
        if (comes(kArea, since)) there = since, look("back in the level");
        return false;
    }
    const uint32_t now = since - there - 1;
    if (now / 24 < tanks.size()) {
        if (now % 12 == 0) who().put_at(tanks[now / 24].at);
        return false;
    }
    return check(!menu().m_message.m_is_open && counted("GAME") == 12, "and where each was there is nothing more to take"), true;
}
bool saves(uint32_t since) {
    if (!since) check(g_game->save(String("AProbe"), String("StartPoint0"), true, {}), "the game is saved");
    if (since < 60) return false;
    return check(g_game->read_profile_file(String("profile0"), true) && g_game->go_on_from_save(), "and goes on from its files"), true;
}
bool goes_on(uint32_t since) {
    if (since < 100 || g_game->m_scenario_is_loading) return false;
    look("after the save");
    return check(quarters_of(g_game->m_saved_board) == 4, "and the file has the whole picture"), true;
}

const std::vector<Part> kParts = {{"to Area 7", 900, arrives}, {"the tanks", 9000, takes}, {"the area is whole", 60, is_whole}, {"to another level", 900, goes},
                                  {"and back", 1500, comes_back}, {"a save", 200, saves}, {"after Continue", 900, goes_on}};
const std::vector<Part>& parts() { return kParts; }
void each_step() { life().set_life(life().most(), false); }

}  // namespace

int main() { return play("area-items", 9000, 11); }
