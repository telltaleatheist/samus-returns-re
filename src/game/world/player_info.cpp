#include "game/world/player_info.h"

#include <cstring>
#include <string>

#include "game/engine/game_object.h"

namespace msr::game {

constinit CClass CPlayerInfo::s_class = a_class<CPlayerInfo, CTypedObject>("CPlayerInfo");

void CPlayerInfo::declare(Declare<CPlayerInfo>& d) {
    d.read_only<&CPlayerInfo::layout>("sInputPreset");
    d.function<&CPlayerInfo::use_layout>("SetInputPreset");
    d.function<&CPlayerInfo::use_next_layout>("SwitchInputPreset");
    d.field<&CPlayerInfo::m_ice_first>("m_bIgnoreShellWithIceBeam", false);
    d.read_only<&CPlayerInfo::hazards>("iHazardousCount");
    d.function<&CPlayerInfo::add_hazard>("IncrementHazardousCount");
    d.function<&CPlayerInfo::take_hazard>("DecrementHazardousCount");
    d.function<&CPlayerInfo::forget_hazards>("ResetHazardousCount");
    d.read_only<&CPlayerInfo::heat_zones>("iHeatZoneCount");
    d.function<&CPlayerInfo::add_heat_zone>("IncrementHeatZoneCount");
    d.function<&CPlayerInfo::take_heat_zone>("DecrementHeatZoneCount");
    d.function<&CPlayerInfo::forget_heat_zones>("ResetHeatZoneCount");
    d.function<&CPlayerInfo::fill_life_tank>("FillLifeReserveTank");
    d.function<&CPlayerInfo::fill_special_energy_tank>("FillSpecialEnergyReserveTank");
    d.function<&CPlayerInfo::fill_missile_tank>("FillMissileReserveTank");
}

CPlayerInfo& player_info() {
    if (!g_game->m_player_info) g_game->m_player_info = new CPlayerInfo, g_game->m_player_info->m_layout = &kAnalogLayout;   // as 0x00115674 does
    return *g_game->m_player_info;
}

const ButtonLayout& layout_in_use() { return g_game ? *player_info().m_layout : kAnalogLayout; }

namespace {
StringId key(const char* tank, const char* what) { return StringId((std::string("ITEM_RESERVE_TANK_") + tank + what).c_str()); }
}  // namespace

void fill_reserve_tank(const char* tank) {
    const uint32_t section = StringId("GAME").hash();
    bool has = false;
    if (g_game->m_board.get(section, key(tank, "_ACTIVE"), &has) && has) g_game->m_board.set(section, key(tank, "_FULL"), true);
}

void CPlayerInfo::use_layout(const char* name) {
    for (const ButtonLayout* const each : {&kDigitalLayout, &kAnalogLayout})
        if (std::strcmp(each->name, name) == 0) m_layout = each;
}
void CPlayerInfo::use_next_layout() { m_layout = m_layout == &kDigitalLayout ? &kAnalogLayout : &kDigitalLayout; }

// Left out of the three: what the lower screen shows of it (0x0049C9F8, 0x0049BAF4, 0x0049D358, 0x001E32A8).
void CPlayerInfo::fill_life_tank() { fill_reserve_tank("LIFE"); }
void CPlayerInfo::fill_special_energy_tank() { fill_reserve_tank("SPECIAL_ENERGY"); }
void CPlayerInfo::fill_missile_tank() { fill_reserve_tank("MISSILE"); }

}  // namespace msr::game
