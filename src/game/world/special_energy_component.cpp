#include "game/world/special_energy_component.h"

#include <bit>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/menus/tank_signs.h"
#include "game/reflection/declare.h"
#include "game/world/ability_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/player_info.h"
#include "game/world/reserve_tanks.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr float kLeastMost = 1000.0f;

const StringId& id_of_most() { static const StringId kIt("ITEM_MAX_SPECIAL_ENERGY"); return kIt; }
const StringId& id_of_amount() { static const StringId kIt("ITEM_CURRENT_SPECIAL_ENERGY"); return kIt; }

// The original compares the bits: a NaN with a sign is below.
bool is_below(float a, float b) { return std::bit_cast<int32_t>(a) < std::bit_cast<int32_t>(b); }

// By more than 0.00001, or either is no number.
bool differs(float a, float b) {
    constexpr float kNear = 0x1.4f8b58p-17f;
    return crt::gt_or_nan(canonical(a - kNear), b) || crt::lt_or_nan(canonical(a + kNear), b);
}

// In the items of who plays, or without one in those of the part's own entity. FIX (A): without a game nobody plays.
void keep(const CComponent& part, const StringId& item, float amount) {
    const CEntity* const player = g_game ? game_entities().m_player.get() : nullptr;
    const CEntity* const whose = player ? player : part.entity;
    if (auto* const items = whose ? static_cast<CInventoryComponent*>(whose->way(Way::kInventory)) : nullptr) items->set(item, amount);
}

}  // namespace

constinit CClass CSpecialEnergyComponent::s_class = a_class<CSpecialEnergyComponent, CComponent>("CSpecialEnergyComponent");

void CSpecialEnergyComponent::declare(Declare<CSpecialEnergyComponent>& d) {
    using C = CSpecialEnergyComponent;
    d.property<&C::most, &C::set_most>("fMaxEnergy", -1.0f);
    d.property<&C::amount, &C::set_amount>("fEnergy", -1.0f);
    d.property<&C::m_locked>("m_bSpecialEnergyLocked", false);
    d.function<&C::fill>("Fill");
}

void CSpecialEnergyComponent::renew() {
    CComponent::renew();
    take_from_items();
}

void CSpecialEnergyComponent::take_from_items() {
    const auto* const items = static_cast<const CInventoryComponent*>(entity->way(Way::kInventory));
    if (!items) {
        m_amount = m_most;
        return;
    }
    float most = items->knows(id_of_most()) ? items->amount(id_of_most()) : kLeastMost;
    if (is_below(most, kLeastMost)) most = kLeastMost;
    const float amount = items->knows(id_of_amount()) ? items->amount(id_of_amount()) : most;
    set_most(most);
    set_amount(amount);
}

void CSpecialEnergyComponent::set_most(float most) {
    if (!differs(m_most, most)) return;
    m_most = most;
    keep(*this, id_of_most(), most);
}

// Less than a half is none. As none is left her Reserve Tank fills it again at once: nobody hears of the moment without any.
void CSpecialEnergyComponent::set_amount(float amount) {
    if (amount <= 0) amount = 0;
    else if (amount >= m_most) amount = m_most;
    if (is_below(amount, 0.5f)) amount = 0;
    if (!differs(amount, m_amount)) return;
    if (!crt::gt_or_nan(amount, 0) && tank_helps(ReserveTank::kAeion) && !player_info().m_aeion_tank_is_locked) {
        show_tank_used(ReserveTank::kAeion);
        empty_tank(ReserveTank::kAeion);
        return set_amount(amount_in_tank(ReserveTank::kAeion));
    }
    m_amount = amount;
    keep(*this, id_of_amount(), amount);
    if (!entity) return;
    if (const CAbilityComponent* const its = abilities_of(*entity))   // @ 0x001A7AF0
        for (const auto& each : its->m_abilities) each->aeion_has_changed();
    if (g_game) g_game->m_aeion_listeners.tell();    // 0x0018A6B8
}

void CSpecialEnergyComponent::add(float amount) { set_amount(canonical(m_amount + amount)); }

bool CSpecialEnergyComponent::use(float amount) {
    if (m_locked || !(amount > 0) || !(m_amount > 0)) return false;
    set_amount(canonical(m_amount - amount));
    return true;
}

bool CSpecialEnergyComponent::fill() {
    set_amount(m_most);
    return true;
}

CSpecialEnergyComponent* aeion_of(const CEntity& player) {
    static const StringId kPart("SPECIALENERGY");
    return dynamic_cast<CSpecialEnergyComponent*>(player.part(kPart));
}

CSpecialEnergyComponent* aeion_of_player() {
    const CEntity* const player = game_entities().m_player.get();
    return player ? aeion_of(*player) : nullptr;
}

}  // namespace msr::game
