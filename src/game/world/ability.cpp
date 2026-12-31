#include "game/world/ability.h"

#include <bit>
#include <string>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/menus/placement.h"
#include "game/script/script_host.h"
#include "game/world/ability_component.h"
#include "game/world/component.h"
#include "game/world/energy_shield.h"
#include "game/world/energy_wave.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/phase_drift.h"
#include "game/world/reserve_tanks.h"
#include "game/world/scanning_pulse.h"
#include "game/world/special_energy_component.h"

namespace msr::game {
namespace {

CInventoryComponent* items_of(const CEntity& entity) { return static_cast<CInventoryComponent*>(entity.way(Way::kInventory)); }

bool somebody_plays() { return g_game && game_entities().m_player.get(); }

const char* name_of(uint32_t state) {
    switch (state) {
        case CAbility::kLocked: return "Locked";
        case CAbility::kUnavailable: return "Disabled";
        case CAbility::kTooLittleAeion: return "NotEnoughEnergy";
        case CAbility::kReady: return "Inactive";
        case CAbility::kCharging: return "Charging";
        case CAbility::kActive: return "Active";
        default: return "";
    }
}

}  // namespace

CEntity& CAbility::whose() const { return *m_part->entity; }

void CAbility::begin(CAbilityComponent& part) {
    using A = CAbility;
    m_part = &part;
    prepare();
    m_states.add({kLocked, &A::begin_any, nullptr, nullptr});
    m_states.add({kUnavailable, &A::begin_unavailable, nullptr, nullptr});
    m_states.add({kTooLittleAeion, &A::begin_any, nullptr, nullptr});
    m_states.add({kReady, &A::begin_any, nullptr, nullptr});
    m_states.add({kCharging, &A::begin_charging, &A::end_charging, &A::step_charging});
    m_states.add({kActive, &A::begin_active, &A::end_active, &A::step_active});
    settle();
}

void CAbility::step(float delta) {
    m_states.step(*this, delta);
    m_seconds = crt::canonical(m_seconds + delta);
}

bool CAbility::is_enough(float aeion) const {
    constexpr float kLeast = 0x1.4f8b58p-17f;        // 1e-5, of which the bits are compared
    return std::bit_cast<int32_t>(aeion) > std::bit_cast<int32_t>(kLeast) && !crt::lt_or_nan(aeion, m_cost);
}

bool CAbility::has_enough_aeion() const {
    const CSpecialEnergyComponent* const aeion = aeion_of(whose());
    return aeion && is_enough(aeion_with_tank(*aeion));
}

bool CAbility::can_be_turned_on() const { return state() == kReady; }
bool CAbility::can_be_turned_off() const { return state() == kCharging || state() == kActive; }

Color CAbility::color() const { return {1, 1, 1, 1}; }

void CAbility::settle() {
    const CInventoryComponent* const items = items_of(whose());
    if (!items || !(items->amount(m_kind->m_item) > 0)) return ask(kLocked);
    if (!m_is_available || !m_part->m_can_be_used) return ask(kUnavailable);
    if (!has_enough_aeion()) return ask(kTooLittleAeion);
    if (!m_is_on) return ask(kReady);
    if (state() != kCharging && state() != kActive) ask(m_wait > 0 ? kCharging : kActive);
}

void CAbility::make_available(bool available) {
    if (m_is_available == available) return;
    m_is_available = available;
    if (!available) {
        if (state() >= kTooLittleAeion) ask(kUnavailable);
        return;
    }
    if (!m_part->m_can_be_used || state() != kUnavailable) return;
    if (!has_enough_aeion()) return ask(kTooLittleAeion);
    ask(!m_is_on ? kReady : m_wait > 0 ? kCharging : kActive);
}

void CAbility::unlock(bool unlocked) {
    if (is_unlocked() == unlocked) return;
    if (CInventoryComponent* const items = items_of(whose())) items->set(m_kind->m_item, unlocked ? 1.0f : 0.0f);
    if (unlocked) settle();
    else ask(kLocked);
}

void CAbility::turn_on() {
    if (m_is_on) return;
    m_is_on = true;
    if (state() != kReady || !has_enough_aeion()) return;
    ask(m_wait > 0 ? kCharging : kActive);
}

void CAbility::turn_off(bool shows) {
    if (shows && state() == kActive && somebody_plays()) show_on_her();
    if (!m_is_on) return;
    m_is_on = false;
    if (state() < kCharging) return;
    ask(has_enough_aeion() ? kReady : kTooLittleAeion);
}

void CAbility::aeion_has_changed() {
    if (has_enough_aeion()) {
        if (state() == kTooLittleAeion) ask(kReady);
        return;
    }
    if (state() < kReady) return;
    if (state() != kActive) ask(kTooLittleAeion);
    else if (!can_be_turned_off()) return;
    turn_off(true);
}

void CAbility::step_charging(float) {
    if (!(m_wait > m_seconds)) ask(kActive);
}

void CAbility::begin_active() {
    if (m_states.before() == kReady && somebody_plays()) show_on_her();
    if (m_cost > 0) m_part->use_aeion(m_cost);
    tell();
}

void CAbility::tell() {
    if (somebody_plays()) script::call("guicallbacks.OnAbilityStateChanged", {whose().name.c_str(), m_kind->m_name.c_str(), name_of(m_states.before()), name_of(state())});
    m_seconds = 0;
}

void CAbility::show_on_her() {
    if (m_effect) m_part->hide_effect(*m_effect);
    m_effect = m_part->show_effect(color());
}

std::unique_ptr<CAbility> make_ability(const StringId& name) {
    static const AbilityKind kPulse{StringId("ScanningPulse"), StringId("ITEM_SPECIAL_ENERGY_SCANNING_PULSE")};
    static const AbilityKind kShield{StringId("EnergyShield"), StringId("ITEM_SPECIAL_ENERGY_ENERGY_SHIELD")};
    static const AbilityKind kDrift{StringId("PhaseDisplacement"), StringId("ITEM_SPECIAL_ENERGY_PHASE_DISPLACEMENT")};
    static const AbilityKind kBurst{StringId("EnergyWave"), StringId("ITEM_SPECIAL_ENERGY_ENERGY_WAVE")};
    if (name == kPulse.m_name) return std::make_unique<CAbilityScanningPulse>(kPulse);
    if (name == kShield.m_name) return std::make_unique<CAbilityEnergyShield>(kShield);
    if (name == kBurst.m_name) return std::make_unique<CAbilityEnergyWave>(kBurst);
    if (name == kDrift.m_name) return std::make_unique<CAbilityPhaseDisplacement>(kDrift);
    log_once("An Aeion ability that isn't ported: " + std::string(name.c_str()));
    return nullptr;
}

}  // namespace msr::game
