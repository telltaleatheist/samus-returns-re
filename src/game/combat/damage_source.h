// What did the damage: a set of kinds, which the game's data gives by name.
#pragma once
#include <cstdint>
#include <string_view>

#include "game/base/string.h"

namespace msr::game {

enum DamageSource : uint32_t {
    kPowerBeam = 1u << 0,
    kIceBeam = 1u << 1,
    kMissile = 1u << 2,
    kSuperMissile = 1u << 3,
    kBomb = 1u << 4,
    kPowerBomb = 1u << 5,
    kScrewAttack = 1u << 6,
    kWeaponBoost = 1u << 7,
    kMeleeChargeBeam = 1u << 8,
    kEnergyShield = 1u << 9,
    kChargeBeam = 1u << 10,
    kMelee = 1u << 11,
    kSpiderImpulse = 1u << 12,
    kWaveBeam = 1u << 13,
    kSpazerBeam = 1u << 14,
    kPlasmaBeam = 1u << 15,
    kSpikes = 1u << 16,
    kBrambles = 1u << 17,
    kHeat = 1u << 18,
    kPoison = 1u << 19,
    kElectricMine = 1u << 20,
    kLava = 1u << 21,
    kGrappleBeam = 1u << 22,
    kLaser = 1u << 23,
    kSpinAttack = 1u << 24,
    kFleechSwarm = 1u << 25,
    kAbsorbing = 1u << 26,
    kAntiScrewAttack = 1u << 27,
    kInsideQueen = 1u << 28,
    kManicMinerDrill = 1u << 29,
    kTsumuriAcidDrool = 1u << 30,
    kElectricMelee = 1u << 31,
    kAllDamage = 0xFFFFFFFFu,
};

// The kind of that name, every one for "ALL", none for a name that is unknown.
uint32_t damage_source_of(std::string_view name);
// Those of all the names, with '|' between them. @ 0x0032E204, and the same code in more places
uint32_t damage_sources_of(std::string_view names);

// The kinds with their names as they were given.
class DamageSources {
 public:
    static constexpr uint32_t k3dsSize = 0x18;

    // Names with '|' between them, "ALL" for every kind. The kinds are added to those already there, never taken away, and
    // an unknown name adds nothing. @ 0x00595290, and the same code again in the setters of the other weapons.
    void add(const char* names);

    uint32_t kinds;   // +0x00, a DamageSource for each
    String names;     // +0x04
};

}  // namespace msr::game
