// What stands around the game object in test_checkpoint.py: a player who may have an inventory, and no level. In a file of its own, as the test's glue would have to
// lay out every class of these headers.
#define private public
#include "game/world/inventory_component.h"
#undef private
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>

#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/engine/saving.h"
#include "game/minimap/minimap.h"
#include "game/script/script_host.h"
#include "game/world/blocks.h"
#include "game/world/component.h"
#include "game/world/drop_component.h"
#include "game/world/entity_lists.h"
#include "game/world/husks.h"
#include "game/world/level_loading.h"
#include "game/world/level_loading_steps.h"
#include "game/world/player_change.h"
#include "game/world/start_point.h"
#include "game/world/sub_areas.h"

void told_sub_areas(const msr::game::Blackboard* from);   // the glue's
void told_keeping(const char* what, const msr::game::Blackboard& from);
void told_reset();
void told_statue(const msr::game::Blackboard* from);
void told_saving(const char* what);
bool is_save_good();
const msr::game::GameObject& its_game();
void told_change(bool to_place, bool forced, uint32_t how, bool no_action, bool both);

namespace {
alignas(16) char lists_room[sizeof(msr::game::EntityLists)], entity_room[sizeof(msr::game::CEntity)], items_room[sizeof(msr::game::CInventoryComponent)],
    areas_room[sizeof(msr::game::SubAreas)];
const msr::game::EntityHandle its_handle(&reinterpret_cast<msr::game::CEntity&>(entity_room));   // not in a case, where it would count
}

void begin_level(bool has_player) {
    using namespace msr::game;
    std::memset(lists_room, 0, sizeof lists_room);
    auto& player = reinterpret_cast<CEntity&>(entity_room);
    auto* const items = reinterpret_cast<CInventoryComponent*>(items_room);
    items->section_ = msr::name_hash("ITEMS");
    player.ways[size_t(Way::kInventory)] = items;
    if (has_player) new (&game_entities().m_player) EntityHandle(its_handle);
    g_sub_areas = reinterpret_cast<SubAreas*>(areas_room);
}

namespace msr::game {
GameObject* g_game;
SubAreas* g_sub_areas;
Minimap* g_minimap;                                  // no menu is there, so the original has none, either
void Minimap::keep(Blackboard&) { std::abort(); }
void Minimap::take_back(Blackboard&) { std::abort(); }
EntityLists& game_entities() { return reinterpret_cast<EntityLists&>(lists_room); }
const CEntity* nearest_start_point(const ScenarioEntities&, const Vector3&) { std::abort(); }
void keep_husks(Blackboard& to) { told_keeping("husks", to); }
void keep_level_blocks(Blackboard& to, uint32_t) { told_keeping("blocks", to); }
uint32_t section_of_level() { return StringId("").hash(); }
void log_once(const std::string&) {}
void take_players_out_of_scenario() {}
void ask_for_samus(GameObject&, bool to_place, bool forced, StandsUp how, const StringId& action, bool both) { told_change(to_place, forced, uint32_t(how), action.empty(), both); }
void SubAreas::start(Blackboard& from, uint32_t) { told_sub_areas(&from); }
void reset_player() { told_reset(); }
void read_first_statue(Blackboard& of_game) { told_statue(&of_game); }

Saving& saving() {
    static Saving its;
    return its;
}
void Saving::finish() { told_saving("waits for a save"); }
void Saving::tell() { told_saving("tells of it"); }
bool Saving::read(const String& profile, std::span<Blackboard* const> boards) {
    std::string into = " into";
    for (const Blackboard* const each : boards) into += each == &its_game().m_saved_board ? " the saved board" : each == &its_game().m_profile_board ? " the profile's" : " another";
    told_saving((std::string("reads ") + profile.c_str() + into).c_str());
    return is_save_good();
}
bool Saving::erase(const String&) { std::abort(); }
bool Saving::copy(const String&, const String&) { std::abort(); }
bool Saving::ask(const String& profile, std::span<Blackboard* const> boards, Finished, bool) {
    const GameObject& game = its_game();
    const bool are_they = boards.size() == 2 && boards[0] == &game.m_saved_board && boards[1] == &game.m_profile_board && &profile == &game.m_profile;
    told_saving(are_they ? "asks" : "asks for others");
    return true;
}
}

namespace msr::file { SaveWriter::~SaveWriter() = default; }   // none is made here

namespace msr::script {
// The start of a profile and a save call others: tests/script/menu_scripts.py, tests/world/new_game_in_play_probe.cpp.
bool call(const char* name, std::initializer_list<ScriptValue>) {
    if (!std::strncmp(name, "Scenario.", 9)) told_saving((std::string("script ") + name).c_str());
    return true;
}
}
