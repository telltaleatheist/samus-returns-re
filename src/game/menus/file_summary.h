// What the main menu shows of one of the three files. docs/menus.md, "The three files' data".
#pragma once
#include <cstdint>
#include <string>

namespace msr::game {

// What the values in the file are called stands with each; 0x003F8B98 reads them. As made here, there is no file. @ 0x0013389C
struct FileSummary {
    static constexpr uint32_t k3dsSize = 0xA4;
    // +0x00 not kept, 84 bytes: a set of named values (0x0012DE58); what for: not checked
    bool m_is_there = false;               // +0x54
    float m_energy = 0;                    // +0x58, ITEM_CURRENT_LIFE
    float m_most_energy = 0;               // +0x5C, ITEM_MAX_LIFE
    float m_metroids_left = 0;             // +0x60, ITEM_METROID_TOTAL_COUNT without ITEM_METROID_COUNT
    float m_seconds = 0;                   // +0x64, TotalPlayTime
    bool m_is_completed = false;           // +0x68, GAME_COMPLETED
    bool m_credits_seen = false;           // +0x69, CreditsButtonSeen
    bool m_hard_seen = false;              // +0x6A, HardModeButtonSeen
    bool m_fusion_seen = false;            // +0x6B, FusionModeButtonSeen
    bool m_fusion_unlocked = false;        // +0x6C, FusionMode
    bool m_metroid_2_unlocked = false;     // +0x6D, GalleryMetroidIIUnlocked
    bool m_concept_art_unlocked = false;   // +0x6E, GalleryConceptArtUnlocked
    bool m_music_unlocked = false;         // +0x6F, GalleryMusicUnlocked
    bool m_metroid_2_seen = false;         // +0x70, GalleryMetroidIISeen
    bool m_concept_art_seen = false;       // +0x71, GalleryConceptArtSeen
    bool m_music_seen = false;             // +0x72, GalleryMusicSeen
    // Each reserve tank: whether the player has it, and whether it is full.
    bool m_has_energy_tank = false;        // +0x73, ITEM_RESERVE_TANK_LIFE_ACTIVE
    bool m_energy_tank_is_full = false;    // +0x74, ITEM_RESERVE_TANK_LIFE_FULL
    bool m_has_special_tank = false;       // +0x75, ITEM_RESERVE_TANK_SPECIAL_ENERGY_ACTIVE
    bool m_special_tank_is_full = false;   // +0x76, ITEM_RESERVE_TANK_SPECIAL_ENERGY_FULL
    bool m_has_missile_tank = false;       // +0x77, ITEM_RESERVE_TANK_MISSILE_ACTIVE
    bool m_missile_tank_is_full = false;   // +0x78, ITEM_RESERVE_TANK_MISSILE_FULL
    int32_t m_difficulty = 0;              // +0x7C, Difficulty: 0 normal, 1 hard, 2 fusion
    // The gallery's images: nine areas', the one for all of them together, and the last. How many quarters of each are won, and were seen.
    int8_t m_quarters_won[11] = {};        // +0x80
    int8_t m_quarters_seen[11] = {};       // +0x8B
    float m_percent = 0;                   // +0x98
    bool m_amiibo_unlocked = false;        // +0x9C, AMIIBO_MENU_UNLOCKED
    bool m_amiibo_seen = false;            // +0x9D, AmiiboButtonSeen
    bool m_amiibo_tutorial_played = false;   // +0x9E, MenuAmiiboTutorialPlayed
    // +0x9F not kept, 1 byte: it starts as 1
    uint32_t m_suits_unlocked = 0;         // +0xA0, SuitsUnlocked: which of the nine pictures at the credits' end were seen, a bit for each
    bool m_is_damaged = false;             // ours alone: a save is there, but none that is whole. FIX (A)
};

// The first of the gallery's images that has more than was seen of it; -1 for none. @ 0x004D810C
int32_t new_gallery_image(const FileSummary& file);
// The setting that says how many of its quarters were seen. In 0x0026FB2C
std::string name_of_quarters_seen(int32_t image);

class Blackboard;

// What the title shows of a save, out of its profile's file and its "common" file. False: no level is in it, so it is none. @ 0x003F8B98
bool summarize(Blackboard& profile, Blackboard& save, FileSummary& to);

// What stands on a file whose save is damaged. The program sets it, in the player's language.
extern std::u16string g_damaged_save_text;

}  // namespace msr::game
