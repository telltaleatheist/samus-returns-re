// What the bottom of the 3DS's lower screen counts in play: the Metroid DNA that Samus carries, how much of it the seal in use has got, and the Metroids that are left.
// docs/menus.md, "The HUD".
#include <cmath>
#include <cstdio>
#include <string>

#include "crt/arm_float.h"
#include "game/base/string_id.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/menus/ingame_menu.h"
#include "game/menus/menu_looks.h"
#include "game/minimap/minimap.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"

namespace msr::game {

namespace {

constexpr int32_t kAllMetroids = 40;

float whole(int32_t number) { return std::floor(float(number) + 0.5f); }

template <class T>
T of_game(const char* name, T value) {
    static const StringId kGame("GAME");
    g_game->m_board.get(kGame.hash(), StringId(name), &value);
    return value;
}

void write(const HudNumber& its) {
    char digits[48];
    std::snprintf(digits, sizeof digits, "%.0f", double(its.m_shown));
    if (CText* const text = its.m_text.get()) text->set_text(String(digits));   // FIX (A): the original reads through null
}

void write_of(const HudNumber& its, float most) {
    char digits[96];
    std::snprintf(digits, sizeof digits, "%.0f / %.0f", double(its.m_shown), double(most));
    if (CText* const text = its.m_text.get()) text->set_text(String(digits));   // FIX (A): the same
}

}  // namespace

void CIngameMenu::find_counters() {
    const auto* const info = part_of<CDisplayObjectContainer>(part_of<CDisplayObjectContainer>(m_composition.get(), "LowerComposition"), "LowerInfoComposition");
    keep_part(m_seal_icon, info, "DNAMechIcon");
    keep_part(m_dna.m_text, info, "DNACounter");
    keep_part(m_dna.m_flare, info, "DNAFlare");
    keep_part(m_seal_dna.m_text, info, "DNAMechCounter");
    keep_part(m_seal_dna.m_flare, info, "MechFlare");
    keep_part(m_metroids.m_text, info, "MetroidCounter");
    keep_part(m_message.m_dna_light, info, "DNAFlare");
    m_radar.find(info);
}

void CIngameMenu::set_dna(float amount) {
    if (count_to(m_dna, amount, 0)) write(m_dna);
}

// Of a total that isn't known yet she has 40 before her.
void CIngameMenu::show_metroids() {
    static const StringId kTotal("ITEM_METROID_TOTAL_COUNT"), kDefeated("ITEM_METROID_COUNT");
    CEntity* const player = game_entities().m_player.get();
    auto* const items = player ? static_cast<CInventoryComponent*>(player->way(Way::kInventory)) : nullptr;
    if (!items) return;
    int32_t total = items->whole_amount(kTotal);
    if (total == 0) items->set(kTotal, float(total = kAllMetroids));
    m_metroids.m_wanted = whole(total - items->whole_amount(kDefeated));
    write_metroids();
}

void CIngameMenu::write_metroids() {
    m_metroids.m_shown = m_metroids.m_wanted;
    write(m_metroids);
}

// Only while a seal is in use. The first time it is there at once, and later it counts.
void CIngameMenu::show_seal_dna() {
    const String seal = of_game("CurrentDNAMechID", String(""));
    const bool is_there = seal.c_str() && *seal.c_str(), was_there = m_seal_icon.get() && m_seal_icon.get()->m_own.m_enabled;
    enable(is_there, m_seal_icon, m_seal_dna.m_text, m_seal_dna.m_flare);
    if (!is_there) return;
    const String level = of_game("CurrentDNAMechScenario", String(""));
    int32_t used = 0;
    g_game->m_board.get(StringId(level.c_str()).hash(), StringId((std::string("entity_") + seal.c_str() + "_usedDNA").c_str()), &used);
    const float has = whole(used), most = whole(of_game("CurrentDNAMechMax", int32_t{0}));
    if (was_there) {
        if (count_to(m_seal_dna, has, most)) write_of(m_seal_dna, most);
        return;
    }
    m_seal_dna.m_wanted = has;                           // how much it wants is only written, and not kept, as in the original
    settle_count(m_seal_dna);
    write_of(m_seal_dna, most);
}

void CIngameMenu::settle_counters() {
    settle_count(m_dna);
    write(m_dna);
    settle_count(m_seal_dna);
    write_of(m_seal_dna, m_seal_dna.m_most);
    write_metroids();
}

void CIngameMenu::step_counters(float seconds) {
    if (step_count(m_dna, seconds)) write(m_dna);
    if (step_count(m_seal_dna, seconds)) write_of(m_seal_dna, m_seal_dna.m_most);
}

// FIX (A), here and below: without the menu the original reads through null.
void tell_of_seal(bool map_too) {
    if (auto* const menu = static_cast<CIngameMenu*>(g_game->m_menu_of_play.get())) menu->show_seal_dna();
    if (map_too && g_minimap) g_minimap->seal_has_changed();
}

MetroidRadar* metroid_radar() {
    auto* const menu = g_game ? static_cast<CIngameMenu*>(g_game->m_menu_of_play.get()) : nullptr;
    return menu ? &menu->m_radar : nullptr;
}

void look_for_metroids(bool again) {
    if (MetroidRadar* const radar = metroid_radar()) radar->look(again);
}

void tell_of_metroids() {
    if (auto* const menu = static_cast<CIngameMenu*>(g_game->m_menu_of_play.get())) menu->show_metroids();
}

}  // namespace msr::game
