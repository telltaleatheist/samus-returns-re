// The checkpoint: how the game now goes into it, and how the player comes back to it. docs/checkpoints.md.
#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/engine/saving.h"
#include "game/minimap/minimap.h"
#include "game/script/script_host.h"
#include "game/sound/game_music.h"
#include "game/world/blocks.h"
#include "game/world/component.h"
#include "game/world/drop_component.h"
#include "game/world/entity_lists.h"
#include "game/world/husks.h"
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

const StringId kSettings("SETTINGS"), kFinished("GAME_COMPLETED");
const StringId kShared[] = {StringId("ITEM_RESERVE_TANK_LIFE_ACTIVE"), StringId("ITEM_RESERVE_TANK_LIFE_FULL"), StringId("ITEM_RESERVE_TANK_SPECIAL_ENERGY_ACTIVE"),
                            StringId("ITEM_RESERVE_TANK_SPECIAL_ENERGY_FULL"), StringId("ITEM_RESERVE_TANK_MISSILE_ACTIVE"), StringId("ITEM_RESERVE_TANK_MISSILE_FULL"),
                            StringId("AMIIBO_MENU_UNLOCKED")};

}  // namespace

std::function<void(Blackboard&)> g_before_finished_save;

Blackboard& GameObject::kept(Kept which) {
    Blackboard* const boards[] = {&m_board, &m_checkpoint_board, &m_saved_board, &m628};
    return *boards[uint32_t(which)];
}

// Left out: the text about the game that a file is shown with, "Description" (0x001A4F4C).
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
        keep_husks(from);
        keep_level_blocks(from, section_of_level());
        if (g_minimap) g_minimap->keep(from);
    }
    const bool to_fourth = how.to == Kept::kFourth;
    if (to_fourth)
        for (const uint32_t section : {kPlayer.hash(), kGame.hash(), section_of_level()}) from.section(section).set_changed();
    if (how.from != how.to) kept(how.to).take_from(&from, how.all ? Blackboard::Take::kAll : to_fourth ? Blackboard::Take::kChanged : Blackboard::Take::kChangedAndMissing);
    if (!to_fourth) from.set_unchanged();
    return true;
}

// With a last argument other than 0 the original writes the file, too (0x0026C330): the start of a game gives 0.
void GameObject::begin_profile(const String& name) {
    saving().finish();
    saving().tell();
    m_profile = name;
    for (Blackboard* const board : {&m_profile_board, &m_board, &m_checkpoint_board, &m_saved_board, &m628}) board->clear();
    script::call("Init.InitDefaultSettings");
    m_profile_board.set(kGame.hash(), kFirstVersion, kOurVersion);
    m_saved_board.clear();
    m_checkpoint_board.copy_from(&m_saved_board);
    m_board.copy_from(&m_checkpoint_board);
}

void GameObject::keep_new_game() {
    saving().finish();
    saving().tell();
    m_saved_board.clear();
    m_checkpoint_board.clear();
    m_board.set(kGame.hash(), StringId("UserID"), int32_t{0});
    keep(String(""), String(kStays), {});
    m_saved_board.take_from(&m_checkpoint_board, Blackboard::Take::kAll);
    m_checkpoint_board.set_unchanged();
    write_save({});
}

// @ 0x0026F074. The game now becomes the checkpoint and the last save, and the settings take over what the main menu shows of the reserve tanks.
bool GameObject::save(const String& key, const String& start_point, bool same_too, std::function<void(bool)> finished) {
    keep(key, start_point, {.same_too = same_too});
    saving().finish();
    saving().tell();
    m_saved_board.take_from(&m_checkpoint_board, Blackboard::Take::kChangedAndMissing);
    m_checkpoint_board.set_unchanged();
    for (const StringId& each : kShared) {
        bool value = false;
        m_saved_board.get(kGame.hash(), each, &value);
        m_profile_board.set(kSettings.hash(), each, value);
    }
    const bool asked = write_save(std::move(finished));       // from here on 0x00270D14
    script::call("slots.SetDirtyByProfileID", {m_profile.c_str()});
    return asked;
}

// Nothing in the game reads the second value.
void GameObject::save_as_finished() {
    m_profile_board.set(kSettings.hash(), kFinished, true);
    m_profile_board.set(kSettings.hash(), StringId("CreditsNotSeenAfterUnlocked"), true);
    if (g_before_finished_save) g_before_finished_save(m_saved_board);
    saving().finish();
    saving().tell();
    write_save({});
}

bool GameObject::is_finished() {
    bool value = false;
    return m_profile_board.get(kSettings.hash(), kFinished, &value) && value;
}

void GameObject::set_in_profile(const char* setting) { m_profile_board.set(kSettings.hash(), StringId(setting), true); }

void GameObject::set_in_profile(const std::string& setting, int32_t value) { m_profile_board.set(kSettings.hash(), StringId(setting.c_str()), value); }

void GameObject::save_profile() {
    saving().finish();
    saving().tell();
    Blackboard* const boards[] = {&m_profile_board};
    saving().ask(m_profile, boards, {}, true);
}

// For a script (0x00228208) it reads the last save too, which isn't ported. @ 0x0026C11C
bool GameObject::read_profile_file(const String& name, bool with_save) {
    saving().finish();
    saving().tell();
    m_profile = name;
    for (Blackboard* const board : {&m_profile_board, &m_board, &m_checkpoint_board, &m_saved_board, &m628}) board->clear();
    Blackboard* const boards[] = {&m_profile_board, &m_saved_board};
    const bool is_read = saving().read(name, std::span(boards).first(with_save ? 2 : 1));
    profile_is_read(is_read, with_save);
    return is_read;
}

// A file that can't be read leaves no profile. With the last save the game now is that one: a new game keeps how far each area ever was from it (GAME_PROGRESS), and its script empties the rest.
void GameObject::profile_is_read(bool good, bool with_save) {
    if (!good) {
        m_profile = String("");
        for (Blackboard* const board : {&m_profile_board, &m_board, &m_checkpoint_board, &m_saved_board, &m628}) board->clear();
    } else if (with_save) {
        script::call("Scenario.OnLoadGameFromSaveData");
        m_checkpoint_board.copy_from(&m_saved_board);
        m_board.copy_from(&m_checkpoint_board);
        if (!m_board.has_section(kGame.hash())) return;
        float played = 0;
        m_board.get(kGame.hash(), kPlayTime, &played);
        m_time_played = played;
    }
}

// The gallery and what was won stay with the file; its reserve tanks don't. The save that was in it is set aside once the new game is saved.
void GameObject::start_over(const String& name) {
    if (!read_profile_file(name, true)) begin_profile(name);   // FIX (A): the original goes on without a profile
    for (const StringId& tank : std::span(kShared).first<6>()) m_profile_board.set(kSettings.hash(), tank, false);
    saving().set_aside_with_next(name);
}

// The end of it is in 0x00116CB0, for the request's kind 3.
bool GameObject::erase_file(const String& name) {
    saving().finish();
    saving().tell();
    if (!saving().erase(name)) return false;
    script::call("slots.SetDirtyByProfileID", {name.c_str()});
    if (m_profile == name.c_str()) m_profile = String("");
    return true;
}

// The end of it is in 0x00116CB0, for the request's kind 4.
bool GameObject::copy_file(const String& from, const String& to) {
    saving().finish();
    saving().tell();
    if (!saving().copy(from, to)) return false;
    script::call("slots.SetDirtyByProfileID", {to.c_str()});
    return true;
}

// @ 0x0026FA3C, 0x00270928
bool GameObject::go_on_from_save() {
    saving().finish();
    saving().tell();
    Blackboard* const boards[] = {&m_saved_board};
    if (!saving().read(m_profile, boards)) return false;
    go_on_from_saved_board();
    return true;
}

// It becomes the checkpoint and the game now, with what the settings know of the reserve tanks. @ 0x00271264
void GameObject::go_on_from_saved_board() {
    for (const StringId& each : kShared) {
        bool value = false;
        m_profile_board.get(kSettings.hash(), each, &value);
        m_saved_board.set(kGame.hash(), each, value);
    }
    restart_from_save();
}

void GameObject::restart_from_save() {
    m_checkpoint_board.copy_from(&m_saved_board);
    script::call("Scenario.OnLoadGameFromSaveData");
    restart_from_checkpoint();
}

void GameObject::restart_from_checkpoint() {
    take_players_out_of_scenario();
    saving().finish();
    saving().tell();
    m_board.copy_from(&m_checkpoint_board);
    go_back_to(Kept::kCheckpoint);
}

bool GameObject::write_save(std::function<void(bool)> finished) {
    Blackboard* const boards[] = {&m_saved_board, &m_profile_board};
    return saving().ask(m_profile, boards, std::move(finished));
}

void GameObject::go_back_to_checkpoint() {
    saving().finish();
    saving().tell();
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
    keep_music(false);
    ask_for_music(sound::MusicState::kRelax);
    reset_player();
    read_first_statue(m_board);
    if (g_minimap) g_minimap->take_back(from);
    String level(""), scenario(""), start_point("");
    if (!from.has_section(kGame.hash()) || !from.get(kPlayer.hash(), StringId("LevelID"), &level) || !from.get(kPlayer.hash(), StringId("ScenarioID"), &scenario) ||
        !from.get(kPlayer.hash(), kStartPoint, &start_point))
        return;
    ask_for_scenario(level, scenario, start_point, StringId("samus"), 1, String(""), String(""));
}

}  // namespace msr::game
