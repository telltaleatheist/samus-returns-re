// Samus's Reserve Tanks for the probes, on the requests of tanks_noted.py.
#pragma once
#include <cstdint>
#include <cstdio>
#include <string>

#include "game/engine/game_object.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/player_info.h"
#include "game/world/reserve_tanks.h"

inline msr::StringId tank_key(uint32_t bit) {
    static constexpr const char *kKinds[] = {"LIFE", "SPECIAL_ENERGY", "MISSILE"}, *kWhat[] = {"_ACTIVE", "_FULL"};
    return msr::StringId((std::string("ITEM_RESERVE_TANK_") + kKinds[bit / 2] + kWhat[bit % 2]).c_str());
}

inline void take_tanks(uint32_t bits, float life, float energy, float missiles, float super_missiles) {
    using namespace msr::game;
    for (uint32_t i = 0; i < 6; ++i) g_game->m_board.set(msr::StringId("GAME").hash(), tank_key(i), (bits >> i & 1) != 0);
    CPlayerInfo& info = player_info();
    info.m_aeion_tank_is_locked = bits >> 6 & 1, info.m_hazards = int32_t(bits >> 7 & 3), info.m_heat_zones = int32_t(bits >> 9 & 3);
    CTunableReserveTanks& holds = CTunableReserveTanks::s_tunable;
    holds.life = life, holds.energy = energy, holds.missiles = missiles, holds.super_missiles = super_missiles;
}

inline void say_tanks() {
    using namespace msr::game;
    uint32_t bits = 0;
    for (uint32_t i = 0; i < 6; ++i) bits |= uint32_t(i % 2 ? tank_is_full(ReserveTank(i / 2)) : has_tank(ReserveTank(i / 2))) << i;
    std::printf("tanks %x %d\n", bits, player_info().m_aeion_tank_is_locked);
}
