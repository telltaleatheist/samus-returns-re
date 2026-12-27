// The checkpoint: how the game now goes into it, and how the player comes back to it. docs/checkpoints.md.
#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/script/script_host.h"
#include "game/world/component.h"
#include "game/world/drop_component.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/level_loading_steps.h"
#include "game/world/player_change.h"
#include "game/world/start_point.h"
#include "game/world/sub_areas.h"

namespace msr::game {
namespace {

using crt::canonical;

const StringId kPlayer("PLAYER"), kGame("GAME"), kKey("CheckPointKey"), kStartPoint("StartPoint"), kPlayTime("TotalPlayTime"), kVersion("ModifiedBuildVersionNumber"), kFirstVersion("CreatedBuildVersionNumber"), kLife("ITEM_CURRENT_LIFE");
constexpr const char* kStays = "[MANTAIN]";
constexpr int32_t kOurVersion = 773604;              // @ 0x006C5238

}  // namespace

Blackboard& GameObject::kept(Kept which) {
    Blackboard* const boards[] = {&m_board, &m_checkpoint_board, &m_saved_board, &m628};
    return *boards[uint32_t(which)];
}

// Left out: the text about the game that a file is shown with, "Description" (0x001A4F4C), which husks were found (0x001A89C8), which blocks are broken (0x001AB1F8), and the minimap (0x0018F934).
bool GameObject::keep(const String& key, const String& start_point, const Keeping& how) {
    Blackboard& from = kept(how.from);
    String last("");
    if (!how.same_too && from.get(kPlayer.hash(), kKey, &last) && *last.c_str() && *key.c_str() && last == key.c_str()) return false;
    if (how.writes) {
        from.set(kGame.hash(), kVersion, kOurVersion);
        const EntityLists& lists = game_entities();
        StringId start(start_point.c_str());
        if (start.empty() && lists.m_scenario)
            if (const CEntity* const player = lists.m_player.get())
                if (const CEntity* const nearest = nearest_start_point(*lists.m_scenario, player->place.place())) start = nearest->name;
        if (!(key == kStays)) {
            String was("");
            from.get(kPlayer.hash(), kKey, &was);
            if (!(was == key.c_str())) from.set(kPlayer.hash(), kKey, key);
        }
        if (start != StringId(kStays)) from.set(kPlayer.hash(), kStartPoint, String(start.c_str()));
        float played = 0;
        from.get(kGame.hash(), kPlayTime, &played);
        if (std::bit_cast<int32_t>(std::fabs(canonical(m_time_played - played))) >= std::bit_cast<int32_t>(1.0f)) from.set(kGame.hash(), kPlayTime, m_time_played);
        log_once("A checkpoint keeps nothing yet of the blocks that are broken, the husks that were found and the map, as that isn't ported");
    }
    const bool to_fourth = how.to == Kept::kFourth;
    if (to_fourth)
        for (const uint32_t section : {kPlayer.hash(), kGame.hash(), section_of_level()}) from.section(section).set_changed();
    if (how.from != how.to) kept(how.to).take_from(&from, how.all ? Blackboard::Take::kAll : to_fourth ? Blackboard::Take::kChanged : Blackboard::Take::kChangedAndMissing);
    if (!to_fourth) from.set_unchanged();
    return true;
}

// Left out: that it waits for a save or load that isn't done (0x0011FB00, 0x00116CB0). With a last argument other than 0 the original writes the file, too (0x0026C330): the start of a game gives 0.
void GameObject::begin_profile(const String& name) {
    m_profile = name;
    for (Blackboard* const board : {&m_profile_board, &m_board, &m_checkpoint_board, &m_saved_board, &m628}) board->clear();
    script::call("Init.InitDefaultSettings");
    m_profile_board.set(kGame.hash(), kFirstVersion, kOurVersion);
    m_saved_board.clear();
    m_checkpoint_board.copy_from(&m_saved_board);
    m_board.copy_from(&m_checkpoint_board);
}

// Left out: that the last save is written to the player's file.
void GameObject::keep_new_game() {
    m_saved_board.clear();
    m_checkpoint_board.clear();
    m_board.set(kGame.hash(), StringId("UserID"), int32_t{0});
    keep(String(""), String(kStays), {});
    m_saved_board.take_from(&m_checkpoint_board, Blackboard::Take::kAll);
    m_checkpoint_board.set_unchanged();
}

// Left out: that it waits for a save that is being written (0x0011FB00, 0x00116CB0).
void GameObject::go_back_to_checkpoint() {
    const CEntity* const player = game_entities().m_player.get();
    if (const auto* const items = player ? static_cast<const CInventoryComponent*>(player->way(Way::kInventory)) : nullptr) {
        float life = 0;                              // so there is a number from then on. She comes back with what she had there
        m_checkpoint_board.get(items->section(), kLife, &life);
        m_checkpoint_board.set(items->section(), kLife, life);
    }
    take_players_out_of_scenario();
    m_board.copy_from(&m_checkpoint_board);
    go_back_to(Kept::kCheckpoint);
    m_request.m59 = true;
    m_request.m5A = false;
}

// Left out: the music's (+0x44 of the object at *0x0076F2C8, 0x0057A988), and the minimap (0x005106AC).
void GameObject::go_back_to(Kept which) {
    Blackboard& from = kept(which);
    if (from.has_section(kGame.hash())) {
        float played = 0;
        from.get(kGame.hash(), kPlayTime, &played);
        m_time_played = played;
    }
    if (g_sub_areas) g_sub_areas->start(from, section_of_level());
    ask_for_samus(*this, false, true, StandsUp::kCrouched, StringId(), false);
    take_players_out_of_scenario();
    reset_player();
    read_first_statue(m_board);
    String level(""), scenario(""), start_point("");
    if (!from.has_section(kGame.hash()) || !from.get(kPlayer.hash(), StringId("LevelID"), &level) || !from.get(kPlayer.hash(), StringId("ScenarioID"), &scenario) ||
        !from.get(kPlayer.hash(), kStartPoint, &start_point))
        return;
    ask_for_scenario(level, scenario, start_point, StringId("samus"), 1, String(""), String(""));
}

}  // namespace msr::game
