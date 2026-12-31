#include "upgrades/gift_bags.h"

#include <chrono>
#include <optional>

#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/menus/tank_signs.h"
#include "game/minimap/minimap.h"
#include "game/script/script_host.h"
#include "game/world/component.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"
#include "game/world/reserve_tanks.h"
#include "game/world/special_energy_component.h"

namespace msr {
namespace {

using namespace game;

const uint32_t kGame = StringId("GAME").hash(), kSettings = StringId("SETTINGS").hash();

bool is_on(Blackboard& board, uint32_t section, const char* name) {
    bool on = false;
    return board.has_section(section) && board.get(section, StringId(name), &on) && on;
}

std::optional<ReserveTank> tank_of(Gift gift) {
    switch (gift) {
        case Gift::kEnergyTank: return ReserveTank::kEnergy;
        case Gift::kAeionTank: return ReserveTank::kAeion;
        case Gift::kMissileTank: return ReserveTank::kMissiles;
        default: return std::nullopt;
    }
}

// Whether that part of the gallery is open is said there.
const char* gallery_part_of(Gift gift) {
    switch (gift) {
        case Gift::kMetroid2Art: return "GalleryMetroidIIUnlocked";
        case Gift::kConceptArt: return "GalleryConceptArtUnlocked";
        case Gift::kMusic: return "GalleryMusicUnlocked";
        default: return nullptr;
    }
}

// Kept there, so for the file and not for one game.
const char* in_profile(Gift gift) { return gift == Gift::kFusionMode ? "FusionMode" : gallery_part_of(gift); }

bool has(Gift gift) {
    if (const auto tank = tank_of(gift)) return has_tank(*tank);
    const char* const name = in_profile(gift);
    return name && is_on(g_game->m_profile_board, kSettings, name);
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

struct Ammunition {
    const char *now, *most;
};
const Ammunition* ammunition_of(Gift gift) {
    static constexpr Ammunition kMissiles{"ITEM_WEAPON_MISSILE_CURRENT", "ITEM_WEAPON_MISSILE_MAX"}, kSuperMissiles{"ITEM_WEAPON_SUPER_MISSILE_CURRENT", "ITEM_WEAPON_SUPER_MISSILE_MAX"},
        kPowerBombs{"ITEM_WEAPON_POWER_BOMB_CURRENT", "ITEM_WEAPON_POWER_BOMB_MAX"};
    switch (gift) {
        case Gift::kMissiles: return &kMissiles;
        case Gift::kSuperMissiles: return &kSuperMissiles;
        case Gift::kPowerBombs: return &kPowerBombs;
        default: return nullptr;
    }
}

CLifeComponent* life_of_player() {
    const CEntity* const player = game_entities().m_player.get();
    return player ? life_of(*player) : nullptr;
}

GiftBags::Use can_fill(float now, float most) { return !(most > 0) ? GiftBags::Use::kNotNow : now < most ? GiftBags::Use::kYes : GiftBags::Use::kFull; }

// As the original does after a yes (0x0049AB4C): it is there, and full.
void put_in(ReserveTank tank) {
    static constexpr const char* kThere[] = {"ITEM_RESERVE_TANK_LIFE_ACTIVE", "ITEM_RESERVE_TANK_SPECIAL_ENERGY_ACTIVE", "ITEM_RESERVE_TANK_MISSILE_ACTIVE"};
    g_game->m_board.set(kGame, StringId(kThere[size_t(tank)]), true);
    show_tank_filled(tank);
    fill_tank(tank);
}

// Into the file at once and before the game was finished, too. For the gallery the original's figures wait for that (0x0049B64C); for Fusion Mode they don't (0x004DDE10).
void open_in_file(const char* name) {
    g_game->set_in_profile(name);
    g_game->save_profile();
}

// It flashes at once: the pause menu shows the map around the page.
void mark_metroid() {
    if (g_minimap->mark_metroid()) g_minimap->show_mark();
}

// All of that kind, as a station does (CUsableComponent), but nothing else and no Reserve Tank.
void fill(Gift gift) {
    if (const auto tank = tank_of(gift)) return put_in(*tank);
    if (const char* const name = in_profile(gift)) return open_in_file(name);
    if (gift == Gift::kMetroidFinder) return mark_metroid();
    if (gift == Gift::kEnergy) return life_of_player()->set_life(life_of_player()->most(), true);
    if (gift == Gift::kAeion) return void(aeion_of_player()->fill());
    const Ammunition& its = *ammunition_of(gift);
    auto& items = *static_cast<CInventoryComponent*>(game_entities().m_player.get()->way(Way::kInventory));
    items.set(StringId(its.now), items.amount(StringId(its.most)));
    script::call("guicallbacks.OnPlayerSecondaryGunsFire");   // the HUD counts anew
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

GiftBook GiftBags::won() const { return g_game ? read_gifts(g_game->m_board, gift_bags_due(g_game->m_time_played)) : GiftBook{}; }

GiftBook GiftBags::book() const {
    if (setting_ != GiftSetting::kAll) return won();
    GiftBook all;
    for (size_t i = 0; g_game && i < kGifts; ++i) {
        const auto gift = Gift(i);
        all.held[i] = gift == Gift::kMetroidFinder || (gift_kind(gift).is_permanent() && !has(gift));
        all.looked_at[i] = true;
    }
    return all;
}

GiftBags::Use GiftBags::can_use(Gift gift) const {
    if (!g_game || g_game->m_board.is_locked()) return Use::kNotNow;
    if (gift == Gift::kEnergy) {
        const CLifeComponent* const life = life_of_player();
        return life && life->life() > 0 ? can_fill(life->life(), life->most()) : Use::kNotNow;
    }
    if (gift == Gift::kAeion) {
        const CSpecialEnergyComponent* const aeion = aeion_of_player();
        return aeion && is_of_use(gift) ? can_fill(aeion->amount(), aeion->most()) : Use::kNotNow;
    }
    if (gift == Gift::kMetroidFinder) return !g_minimap ? Use::kNotNow : Minimap::has_mark() ? Use::kIsMarked : g_minimap->metroid_to_mark() ? Use::kYes : Use::kNoneLeft;
    if (tank_of(gift)) return has(gift) ? Use::kFull : Use::kYes;
    if (in_profile(gift)) return Use::kYes;        // also one that came back with a death: it stays open, and the bag goes
    const Ammunition* const its = ammunition_of(gift);
    const CInventoryComponent* const items = items_of_player();
    return items ? can_fill(items->amount(StringId(its->now)), items->amount(StringId(its->most))) : Use::kNotNow;
}

bool GiftBags::is_asked_first(Gift gift) { return tank_of(gift).has_value(); }
bool GiftBags::is_for_gallery(Gift gift) { return gallery_part_of(gift) != nullptr; }

bool GiftBags::use(Gift gift) {
    if (!are_there() || !book().of(gift) || can_use(gift) != Use::kYes) return false;
    fill(gift);
    GiftBook now = won();
    if (setting_ == GiftSetting::kAll && (!now.of(gift) || gift == Gift::kMetroidFinder)) return true;   // there is no bag of it
    --now.of(gift);                                      // also with all open: else the bag would wait for ever, as she has it now
    write_gifts(g_game->m_board, now);
    return true;
}

void GiftBags::look_at(const std::vector<Gift>& gifts) {
    GiftBook now = won();
    const auto before = now.looked_at;
    for (const Gift gift : gifts) now.looked_at[size_t(gift)] = true;
    if (are_won() && now.looked_at != before && !g_game->m_board.is_locked()) write_gifts(g_game->m_board, now);
}

void GiftBags::finish(Blackboard& saved) {
    if (!are_there()) return;                            // with all open, too, for who wins them later
    float seconds = 0;
    if (saved.has_section(kGame)) saved.get(kGame, StringId("TotalPlayTime"), &seconds);
    finish_gifts(saved, seconds, random_);
}

}  // namespace msr
