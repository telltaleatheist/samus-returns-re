#include "game/combat/damage_source.h"

#include <iterator>
#include <string_view>

namespace msr::game {
namespace {
// In the order of their bits.
constexpr std::string_view kNames[] = {
    "POWER_BEAM", "ICE_BEAM", "MISSILE", "SUPER_MISSILE", "BOMB", "POWER_BOMB", "SCREW_ATTACK", "WEAPON_BOOST",
    "MELEE_CHARGE_BEAM", "ENERGY_SHIELD", "CHARGE_BEAM", "MELEE", "SPIDER_IMPULSE", "WAVE_BEAM", "SPAZER_BEAM", "PLASMA_BEAM",
    "SPIKES", "BRAMBLES", "HEAT", "POISON", "ELECTRIC_MINE", "LAVA", "GRAPPLE_BEAM", "LASER",
    "SPIN_ATTACK", "FLEECH_SWARM", "ABSORBING", "ANTI_SCREW_ATTACK", "INSIDE_QUEEN", "MANIC_MINER_DRILL", "TSUMURI_ACID_DROOL",
    "ELECTRIC_MELEE",
};
static_assert(std::size(kNames) == 32);

}  // namespace

uint32_t damage_source_of(std::string_view name) {
    if (name == "ALL") return kAllDamage;
    for (size_t i = 0; i < std::size(kNames); ++i)
        if (name == kNames[i]) return 1u << i;
    return 0;
}

uint32_t damage_sources_of(std::string_view names) {
    uint32_t kinds = 0;
    while (!names.empty()) {
        const size_t bar = names.find('|');
        kinds |= damage_source_of(names.substr(0, bar));
        names.remove_prefix(bar == names.npos ? names.size() : bar + 1);
    }
    return kinds;
}

void DamageSources::add(const char* text) {
    names.set(text);
    kinds |= damage_sources_of(names.c_str());   // FIX (A): empty for null, which the original reads through
}

}  // namespace msr::game
