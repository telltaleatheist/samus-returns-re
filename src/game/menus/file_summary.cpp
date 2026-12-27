#include "game/menus/file_summary.h"

#include "crt/arm_float.h"
#include "game/engine/blackboard.h"

namespace msr::game {
namespace {
const StringId kPlayer("PLAYER"), kInventory("PLAYER_INVENTORY"), kSettings("SETTINGS"), kGame("GAME");
constexpr float kPerStep = 1.0f / 150;       // 0x3BDA740E: how much of the whole each step of an area's progress is
}  // namespace

// Left out: what isn't kept of it, most of which is the gallery's.
bool summarize(Blackboard& profile, Blackboard& save, FileSummary& to) {
    for (const char* const name : {"LevelID", "ScenarioID", "StartPoint"})
        if (!save.has_value(kPlayer.hash(), StringId(name))) return false;
    const auto number = [&save](const StringId& section, const char* name) {
        float value = 0;
        save.get(section.hash(), StringId(name), &value);
        return value;
    };
    const auto is = [&profile](const char* name) {
        bool value = false;
        profile.get(kSettings.hash(), StringId(name), &value);
        return value;
    };
    to.m_energy = number(kInventory, "ITEM_CURRENT_LIFE");
    to.m_most_energy = number(kInventory, "ITEM_MAX_LIFE");
    to.m_metroids_left = crt::canonical(number(kInventory, "ITEM_METROID_TOTAL_COUNT") - number(kInventory, "ITEM_METROID_COUNT"));
    to.m_seconds = number(kGame, "TotalPlayTime");
    to.m_is_completed = is("GAME_COMPLETED");
    to.m_difficulty = 0;
    profile.get(kSettings.hash(), StringId("Difficulty"), &to.m_difficulty);
    to.m_metroid_2_unlocked = is("GalleryMetroidIIUnlocked");
    to.m_concept_art_unlocked = is("GalleryConceptArtUnlocked");
    to.m_music_unlocked = is("GalleryMusicUnlocked");
    to.m_has_energy_tank = is("ITEM_RESERVE_TANK_LIFE_ACTIVE");
    to.m_energy_tank_is_full = to.m_has_energy_tank && is("ITEM_RESERVE_TANK_LIFE_FULL");
    to.m_has_special_tank = is("ITEM_RESERVE_TANK_SPECIAL_ENERGY_ACTIVE");
    to.m_special_tank_is_full = to.m_has_special_tank && is("ITEM_RESERVE_TANK_SPECIAL_ENERGY_FULL");
    to.m_has_missile_tank = is("ITEM_RESERVE_TANK_MISSILE_ACTIVE");
    to.m_missile_tank_is_full = to.m_has_missile_tank && is("ITEM_RESERVE_TANK_MISSILE_FULL");
    int32_t steps = 0;
    for (const char* const area : {"s000_surface", "s010_area1", "s020_area2", "s030_area3", "s040_area4", "s060_area6", "s070_area7", "s090_area9", "s100_area10"}) {
        int32_t its = 0;
        save.get(kGame.hash(), StringId((std::string(area) + "_PROGRESS").c_str()), &its);
        steps = int32_t(uint32_t(steps) + uint32_t(its));
    }
    to.m_percent = float(steps) * kPerStep * 100.0f;
    return true;
}

}  // namespace msr::game
