#include "upgrades/gift_bags.h"

#include <chrono>

#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/world/component.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"

namespace msr {
namespace {

using namespace game;

const uint32_t kGame = StringId("GAME").hash(), kSettings = StringId("SETTINGS").hash();

bool is_on(Blackboard& board, uint32_t section, const char* name) {
    bool on = false;
    return board.has_section(section) && board.get(section, StringId(name), &on) && on;
}

bool has(Gift gift) {
    switch (gift) {
        case Gift::kEnergyTank: return is_on(g_game->m_board, kGame, "ITEM_RESERVE_TANK_LIFE_ACTIVE");
        case Gift::kAeionTank: return is_on(g_game->m_board, kGame, "ITEM_RESERVE_TANK_SPECIAL_ENERGY_ACTIVE");
        case Gift::kMissileTank: return is_on(g_game->m_board, kGame, "ITEM_RESERVE_TANK_MISSILE_ACTIVE");
        case Gift::kFusionMode: return is_on(g_game->m_profile_board, kSettings, "FusionMode");
        case Gift::kMetroid2Art: return is_on(g_game->m_profile_board, kSettings, "GalleryMetroidIIUnlocked");
        case Gift::kConceptArt: return is_on(g_game->m_profile_board, kSettings, "GalleryConceptArtUnlocked");
        case Gift::kMusic: return is_on(g_game->m_profile_board, kSettings, "GalleryMusicUnlocked");
        default: return false;
    }
}

bool is_of_use(Gift gift) {
    const CInventoryComponent* const items = items_of_player();
    const auto any = [items](const char* item) { return items && items->amount(StringId(item)) > 0; };
    switch (gift) {
        case Gift::kSuperMissiles: return any("ITEM_WEAPON_SUPER_MISSILE_MAX");
        case Gift::kPowerBombs: return any("ITEM_WEAPON_POWER_BOMB_MAX");
        case Gift::kAeion: return any("ITEM_SPECIAL_ENERGY_SCANNING_PULSE");   // the first of its abilities
        default: return true;
    }
}

bool is_in_play() {
    return g_game && g_game->m_mode && g_game->m_mode->m_name == "INGAME" && !g_game->m_scenario_is_loading && !g_game->m_request.m_asked && game_entities().m_player.get();
}

}  // namespace

GiftBags* g_gift_bags = nullptr;

GiftBags::GiftBags(GiftSetting setting) : setting_(setting), random_(uint64_t(std::chrono::system_clock::now().time_since_epoch().count())) {
    g_gift_bags = this;
    g_before_finished_save = [this](Blackboard& saved) { finish(saved); };
}

GiftBags::~GiftBags() {
    g_gift_bags = nullptr;
    g_before_finished_save = nullptr;
}

void GiftBags::step() {
    if (setting_ != GiftSetting::kPlay || !is_in_play()) return;
    const float seconds = g_game->m_time_played;
    switch (read_gifts(g_game->m_board, gift_bags_due(seconds)).state) {
        case GiftBook::State::kLater: return log_once("The gift bags of this save are of a later version: they are left as they are");
        case GiftBook::State::kDamaged: log_once("What the save says of its gift bags is damaged: what can be read is kept"); break;
        default: break;
    }
    give_gifts(g_game->m_board, seconds, {has, is_of_use}, random_);
}

GiftBook GiftBags::book() const { return g_game ? read_gifts(g_game->m_board, gift_bags_due(g_game->m_time_played)) : GiftBook{}; }

void GiftBags::finish(Blackboard& saved) {
    if (setting_ != GiftSetting::kPlay) return;
    float seconds = 0;
    if (saved.has_section(kGame)) saved.get(kGame, StringId("TotalPlayTime"), &seconds);
    finish_gifts(saved, seconds, random_);
}

}  // namespace msr
