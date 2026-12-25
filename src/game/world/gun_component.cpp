#include "game/world/gun_component.h"

#include <algorithm>
#include <string>

#include "game/base/memory_stream.h"
#include "game/reflection/class_table.h"
#include "game/reflection/declare.h"
#include "game/world/entity.h"

namespace msr::game {
namespace {

using Text = char[MemoryStream::kText + 1];

void left_out(const char* call) { log_once(std::string("A call to Samus's gun part that does nothing yet: ") + call); }

}  // namespace

constinit CClass CGunComponent::s_class = a_class<CGunComponent, CComponent>("CGunComponent");
constinit CClass CSamusGunComponent::s_class = a_class<CSamusGunComponent, CGunComponent>("CSamusGunComponent");

// @ 0x002AA31C
void CGunComponent::declare(Declare<CGunComponent>& d) {
    using C = CGunComponent;
    d.told<&C::add_primary_gun>("AddPrimaryGun", "sssfssssssii");
    d.told<&C::add_secondary_gun>("AddSecondaryGun", "sssfsss");
    d.told<&C::select_gun>("SelectGun", "sb");
    d.told<&C::set_charge>("SetGunChargeParams", "sss");
    d.told<&C::set_boost>("SetWeaponBoostParams", "sbf");
    d.told<&C::set_billboards>("SetBillBoardGroupParams", "ssiii");
}

// Not kept: its effects, its sounds and their loudness, and whom it tells of a shot.
void CGunComponent::add_primary_gun(MemoryStream& given) {
    Text name, type, item, unused;
    float between = 0;
    int32_t group = -1, rank = -1;
    given.read_text(name);
    given.read_text(type);
    given.read_text(unused);
    given.read(&between, sizeof between);
    given.read_text(item);
    for (int i = 0; i < 5; ++i) given.read_text(unused);
    given.read(&group, sizeof group);
    given.read(&rank, sizeof rank);
    const CClass* const its = class_table().find(StringId(type));
    if (!its || !its->code->create || !its->derives_from(&CPrimaryGun::s_class))
        return log_once(std::string("A gun of Samus's that isn't ported: ") + name);
    if (group < 0) return;                           // FIX (A): the original writes before its list
    std::unique_ptr<CPrimaryGun> gun(static_cast<CPrimaryGun*>(its->code->create()));
    gun->m_name = StringId(name);
    gun->m_entity = entity;
    gun->m_between = between;
    gun->m_fired_at = -between;
    gun->m_item = StringId(item);
    gun->m_group = group;
    gun->m_rank = rank;
    if (m_groups.size() <= static_cast<size_t>(group)) m_groups.resize(group + 1);
    m_groups[group].push_back(std::move(gun));
}


void CGunComponent::add_secondary_gun(MemoryStream&) { left_out("AddSecondaryGun"); }
void CGunComponent::select_gun(MemoryStream& given) {
    Text name;
    bool primary = true;
    given.move_to(0);
    given.read_text(name);
    given.read(&primary, sizeof primary);
    end_charge();
    if (primary) select(StringId(name));
    else log_once(std::string("A gun of Samus's that isn't ported: ") + name);
}

void CGunComponent::set_charge(MemoryStream&) { left_out("SetGunChargeParams"); }
void CGunComponent::set_boost(MemoryStream&) { left_out("SetWeaponBoostParams"); }
void CGunComponent::set_billboards(MemoryStream&) { left_out("SetBillBoardGroupParams"); }

// FIX (A): the original reads through null at a group without a gun. Left out: a change that goes back after a shot (+0xB8, +0xBC), and that the
// script "OnBeamWeaponChanged" hears of it.
bool CGunComponent::select(const StringId& name) {
    const auto found = std::ranges::find_if(m_groups, [&name](const auto& group) { return !group.empty() && group[0]->m_name == name && group[0]->is_owned(); });
    if (found == m_groups.end() || (*found)[0].get() == m_gun) return false;
    put_away_gun();
    m_gun = (*found)[0].get();
    take(*m_gun);
    return true;
}

// Left out: with the ability that fires in bursts +0xB0 is 2 (0x002A8E1C).
void CGunComponent::take(CPrimaryGun& gun) {
    gun.taken();
    mB0 = 1;
}

void CGunComponent::put_away_gun() {
    if (!m_gun) return;
    if (mC8) mAC = false;
    m_gun->put_away();
    end_charge();
}

void CGunComponent::use_strongest() {
    if (m_groups.empty() || m_groups[0].empty()) return;   // FIX (A): the original reads through null
    auto& group = m_groups[0];
    std::unique_ptr<CPrimaryGun>* best = nullptr;
    int32_t rank = -1;
    for (auto& each : group)
        if (each->is_owned() && rank < each->m_rank) rank = each->m_rank, best = &each;
    const bool changes = best && *best != group[0], was_in_use = changes && group[0].get() == m_gun;
    if (was_in_use) put_away_gun();
    if (changes) std::swap(group[0], *best);
    if (m_gun && !was_in_use) return;
    m_gun = group[0].get();
    take(*m_gun);
}

void CGunComponent::renew() {
    CComponent::renew();
    mA8 = 0;
    mAC = mC8 = mDA = false;
    mB0 = 1;
}

void CGunComponent::begins_to_play(CEntity* before) {
    renew();
    if (const auto* const other = before ? dynamic_cast<const CGunComponent*>(before->part(StringId("GUN"))) : nullptr) mDA = other->mDA;
}

// Left out: a script hears that the secondary guns changed.
void CGunComponent::player_is_reset(Blackboard&) {
    end_charge();
    m_gun = m_groups.empty() || m_groups[0].empty() ? nullptr : m_groups[0][0].get();   // FIX (A): the original reads through null
    m_uses_first = true;
    mA8 = 0;
    mAC = mC8 = mDA = false;
    use_strongest();
}

// @ 0x0034C95C
void CSamusGunComponent::declare(Declare<CSamusGunComponent>& d) {
    d.field<&CSamusGunComponent::m_spin_effect>("m_sSpinAttackFX", "spinattack");
    d.field<&CSamusGunComponent::m_screw_effect>("m_sScrewAttackFX", "screwattack");
}

}  // namespace msr::game
