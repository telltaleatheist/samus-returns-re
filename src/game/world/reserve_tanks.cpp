#include "game/world/reserve_tanks.h"

#include <bit>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/menus/tank_signs.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/component.h"
#include "game/world/inventory_component.h"
#include "game/world/player_info.h"
#include "game/world/special_energy_component.h"

namespace msr::game {

namespace {

struct Keys {
    StringId there, full;
};
const Keys& keys_of(ReserveTank tank) {
    static const Keys kKeys[] = {{StringId("ITEM_RESERVE_TANK_LIFE_ACTIVE"), StringId("ITEM_RESERVE_TANK_LIFE_FULL")},
                                 {StringId("ITEM_RESERVE_TANK_SPECIAL_ENERGY_ACTIVE"), StringId("ITEM_RESERVE_TANK_SPECIAL_ENERGY_FULL")},
                                 {StringId("ITEM_RESERVE_TANK_MISSILE_ACTIVE"), StringId("ITEM_RESERVE_TANK_MISSILE_FULL")}};
    return kKeys[size_t(tank)];
}

uint32_t section() {
    static const StringId kGame("GAME");
    return kGame.hash();
}

bool is_on(const StringId& key) {
    bool on = false;
    return g_game && g_game->m_board.get(section(), key, &on) && on;
}

}  // namespace

bool has_tank(ReserveTank tank) { return is_on(keys_of(tank).there); }
bool tank_is_full(ReserveTank tank) { return is_on(keys_of(tank).full); }

bool tank_helps(ReserveTank tank) {
    static const StringId kVaria("ITEM_VARIA_SUIT");
    if (!g_game || g_game->m_scenario_is_loading || !has_tank(tank) || !tank_is_full(tank)) return false;
    if (tank != ReserveTank::kEnergy) return true;
    const CPlayerInfo& info = player_info();
    if (info.m_hazards != 0) return false;
    const CInventoryComponent* const items = info.m_heat_zones != 0 ? items_of_player() : nullptr;
    return info.m_heat_zones == 0 || (items && std::bit_cast<int32_t>(items->amount(kVaria)) >= std::bit_cast<int32_t>(1.0f));
}

float amount_in_tank(ReserveTank tank) {
    const CTunableReserveTanks& numbers = CTunableReserveTanks::s_tunable;
    return tank == ReserveTank::kEnergy ? numbers.life : tank == ReserveTank::kAeion ? numbers.energy : numbers.missiles;
}

void fill_tank(ReserveTank tank) {
    if (has_tank(tank)) g_game->m_board.set(section(), keys_of(tank).full, true);
    read_tanks();
}

void empty_tank(ReserveTank tank) {
    if (g_game && tank_is_full(tank)) g_game->m_board.set(section(), keys_of(tank).full, false);
    read_tanks();
}

float aeion_with_tank(const CSpecialEnergyComponent& aeion) {
    const bool counts = has_tank(ReserveTank::kAeion) && tank_is_full(ReserveTank::kAeion);
    return counts ? crt::canonical(amount_in_tank(ReserveTank::kAeion) + aeion.amount()) : aeion.amount();
}

}  // namespace msr::game
