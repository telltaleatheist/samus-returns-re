#include "game/world/item_life.h"

#include "crt/arm_float.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_steps.h"
#include "game/reflection/declare.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassItemLifeComponent::s_class = a_class<CCharClassItemLifeComponent, CCharClassComponent>("CCharClassItemLifeComponent");
constinit CClass CItemLifeComponent::s_class = a_class<CItemLifeComponent, CLifeComponent>("CItemLifeComponent");

// @ 0x003FEDF0
void CCharClassItemLifeComponent::declare(Declare<CCharClassItemLifeComponent>& d) {
    using C = CCharClassItemLifeComponent;
    d.property<&C::m_power_beam>("m_fPowerBeamFactor", 1.0f);
    d.property<&C::m_wave_beam>("m_fWaveBeamFactor", 1.0f);
    d.property<&C::m_spazer_beam>("m_fSpazerBeamFactor", 1.0f);
    d.property<&C::m_plasma_beam>("m_fPlasmaBeamFactor", 1.0f);
    d.property<&C::m_ice_beam>("m_fIceBeamFactor", 1.0f);
    d.property<&C::m_charge_beam>("m_fChargeBeamFactor", 1.0f);
    d.property<&C::m_weapon_boost>("m_fWeaponBoostFactor", 1.0f);
    d.property<&C::m_missile>("m_fMissileFactor", 1.0f);
    d.property<&C::m_super_missile>("m_fSuperMissileFactor", 1.0f);
    d.property<&C::m_bomb>("m_fBombFactor", 1.0f);
    d.property<&C::m_screw_attack>("m_fScrewAttackFactor", 1.0f);
    d.property<&C::m_spin_attack>("m_fSpinAttackFactor", 1.0f);
}

float CCharClassItemLifeComponent::factor(uint32_t kinds) const {
    const struct { uint32_t kind; float factor; } rows[] = {   // in the order in which it multiplies
        {kPowerBeam, m_power_beam}, {kWaveBeam, m_wave_beam}, {kSpazerBeam, m_spazer_beam}, {kPlasmaBeam, m_plasma_beam},
        {kIceBeam, m_ice_beam}, {kChargeBeam, m_charge_beam}, {kWeaponBoost, m_weapon_boost}, {kMissile, m_missile},
        {kSuperMissile, m_super_missile}, {kBomb, m_bomb}, {kScrewAttack, m_screw_attack}, {kSpinAttack, m_spin_attack},
    };
    float all = 1.0f;
    for (const auto& row : rows)
        if (kinds & row.kind) all = row.kind == kPowerBeam ? row.factor : canonical(row.factor * all);
    return all;
}

// @ 0x00334DC8
void CItemLifeComponent::declare(Declare<CItemLifeComponent>& d) {
    d.function<&CItemLifeComponent::add_damage_source>("AddDamageSource");
    d.field<&CItemLifeComponent::m_end_effect>("m_sDestructionFX", "");
}

void CItemLifeComponent::add_damage_source(const char* name) { m_open_to |= damage_source_of(name ? name : ""); }

bool CItemLifeComponent::is_open_to(const Hit& hit) const { return (m_open_to & hit.m_kinds) != 0; }
bool CItemLifeComponent::breaks(Hit& hit) { return m_rule && m_rule->breaks(hit); }

bool CItemLifeComponent::lets_all_by() const {
    static const StringId kFliesByItself("CProjectileMovement");
    const CComponent* const movement = entity->way(Way::kMovement);
    return !(m_open_to & (kMissile | kSuperMissile)) && movement && is_of(*movement, kFliesByItself);
}

// Nothing is taken from its life. Left out: what it drops (0x002B6628), and the effect of its end (0x00334ED8).
HitResult CItemLifeComponent::hit(Hit& hit) {
    if (m_cannot_be_hurt || is_dead() || entity->is_going) return HitResult::kNothing;
    if (enabled()) {
        if (const auto* const its = settings && is_a(*settings, &CCharClassItemLifeComponent::s_class) ? static_cast<const CCharClassItemLifeComponent*>(settings) : nullptr)
            hit.m_damage = canonical(hit.m_damage * its->factor(hit.m_kinds));   // FIX (A): without them the original reads through null
        if (hit.m_kinds & kPowerBomb) hit.m_damage = m_life;
        if (!is_open_to(hit)) {
            withstood(hit);
        } else if (breaks(hit)) {
            game_entities().delete_later(*entity);
            return lets_all_by() ? HitResult::kFliesOn : HitResult::kHurt;
        }
    }
    if (hit.m_kinds & kScrewAttack) return HitResult::kNoHarm;
    return lets_all_by() ? HitResult::kFliesOn : HitResult::kHurt;
}

}  // namespace msr::game
