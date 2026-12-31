#include "game/menus/file_summary.h"

#include <cmath>
#include <iterator>
#include <string>

#include "crt/arm_float.h"
#include "game/engine/blackboard.h"
#include "game/menus/panels_lock.h"

namespace msr::game {
namespace {
const StringId kPlayer("PLAYER"), kInventory("PLAYER_INVENTORY"), kSettings("SETTINGS"), kGame("GAME"), kProgress("GAME_PROGRESS");
constexpr const char* kAreas[] = {"s000_surface", "s010_area1", "s020_area2", "s030_area3", "s040_area4", "s060_area6", "s070_area7", "s090_area9", "s100_area10"};   // 0x0023D750
constexpr float kStepsOf[] = {14, 14, 18, 21, 21, 23, 12, 13, 14};
constexpr float kPerStep = 1.0f / 150;       // 0x3BDA740E: how much of the whole each step of an area's progress is

StringId joined(const char* name, const char* end) { return StringId((std::string(name) + end).c_str()); }

StringId quarters_seen(int32_t image) { return StringId(name_of_quarters_seen(image).c_str()); }

int32_t whole(Blackboard& from, const StringId& section, const StringId& name) {
    int32_t value = 0;
    from.get(section.hash(), name, &value);
    return value;
}

int8_t quarters(int32_t percent) { return percent >= 100 ? 4 : percent >= 75 ? 3 : percent >= 50 ? 2 : percent >= 25 ? 1 : 0; }

// @ 0x003FA034, and what follows it. The last image is won with the other ten seen.
void count_quarters(Blackboard& profile, Blackboard& save, FileSummary& to) {
    int32_t all = 0;
    for (size_t i = 0; i < std::size(kAreas); ++i) {
        const int32_t steps = whole(save, kProgress, joined(kAreas[i], "_PROGRESS"));
        to.m_quarters_won[i] = quarters(int8_t(crt::to_s32(std::floor(float(steps) / kStepsOf[i] * 100.0f + 0.5f))));
        to.m_quarters_seen[i] = int8_t(whole(profile, kSettings, quarters_seen(int32_t(i))));
        all = int32_t(uint32_t(all) + uint32_t(steps));
    }
    to.m_quarters_won[9] = quarters(crt::to_s32(std::floor(float(all) * kPerStep * 100.0f)));
    to.m_quarters_seen[9] = int8_t(whole(profile, kSettings, quarters_seen(9)));
    to.m_quarters_won[10] = to.m_quarters_won[9] == 4 && to.m_quarters_seen[9] == 4 ? 4 : 0;
    to.m_quarters_seen[10] = int8_t(whole(profile, kSettings, quarters_seen(10)));
    if (to.m_quarters_seen[10] < 4 && to.m_quarters_seen[9] == 4) to.m_quarters_seen[9] = 0;
}

}  // namespace

std::string name_of_quarters_seen(int32_t image) {
    const char* const of = image < 9 ? kAreas[image] : image == 9 ? "FINAL_IMAGE" : "HIDDEN_IMAGE";
    return std::string(of) + "_CHOZO_SEEN";
}

int32_t new_gallery_image(const FileSummary& file) {
    const int32_t count = file.m_quarters_won[10] == 4 && file.m_quarters_seen[10] == 4 ? 11 : 10;
    for (int32_t i = 0; i < count; ++i)
        if (file.m_quarters_seen[i] < file.m_quarters_won[i]) return i;
    return -1;
}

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
    to.m_credits_seen = is("CreditsButtonSeen");
    to.m_hard_seen = is("HardModeButtonSeen");
    to.m_fusion_seen = is("FusionModeButtonSeen");
    to.m_fusion_unlocked = is("FusionMode");
    to.m_difficulty = 0;
    profile.get(kSettings.hash(), StringId("Difficulty"), &to.m_difficulty);
    to.m_metroid_2_unlocked = is("GalleryMetroidIIUnlocked");
    to.m_concept_art_unlocked = is("GalleryConceptArtUnlocked");
    to.m_music_unlocked = is("GalleryMusicUnlocked");
    to.m_metroid_2_seen = is("GalleryMetroidIISeen");
    to.m_concept_art_seen = is("GalleryConceptArtSeen");
    to.m_music_seen = is("GalleryMusicSeen");
    to.m_has_energy_tank = is("ITEM_RESERVE_TANK_LIFE_ACTIVE");
    to.m_energy_tank_is_full = to.m_has_energy_tank && is("ITEM_RESERVE_TANK_LIFE_FULL");
    to.m_has_special_tank = is("ITEM_RESERVE_TANK_SPECIAL_ENERGY_ACTIVE");
    to.m_special_tank_is_full = to.m_has_special_tank && is("ITEM_RESERVE_TANK_SPECIAL_ENERGY_FULL");
    to.m_has_missile_tank = is("ITEM_RESERVE_TANK_MISSILE_ACTIVE");
    to.m_missile_tank_is_full = to.m_has_missile_tank && is("ITEM_RESERVE_TANK_MISSILE_FULL");
    count_quarters(profile, save, to);
    int32_t steps = 0;
    for (const char* const area : kAreas) steps = int32_t(uint32_t(steps) + uint32_t(whole(save, kGame, joined(area, "_PROGRESS"))));
    to.m_percent = float(steps) * kPerStep * 100.0f;
    to.m_amiibo_unlocked = is("AMIIBO_MENU_UNLOCKED") && title_has_amiibo();   // FIX (B)
    to.m_amiibo_seen = is("AmiiboButtonSeen");
    to.m_amiibo_tutorial_played = is("MenuAmiiboTutorialPlayed");
    to.m_suits_unlocked = 0;
    profile.get_bits(kSettings.hash(), StringId("SuitsUnlocked"), &to.m_suits_unlocked);
    return true;
}

}  // namespace msr::game
