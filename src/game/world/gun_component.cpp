#include "game/world/gun_component.h"

#include <algorithm>
#include <string>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/base/named_values.h"
#include "game/engine/game_object.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/reflection/class_table.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/fire_component.h"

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

CGunComponent::~CGunComponent() {
    if (auto* const heard = entity ? dynamic_cast<CInputComponent*>(entity->way(Way::kInput)) : nullptr) heard->remove(m_hears);
}

void CGunComponent::prepare() {
    if (!m_fire) m_fire = dynamic_cast<CFireComponent*>(entity->part(StringId("FIRE")));
    auto* const heard = dynamic_cast<CInputComponent*>(entity->way(Way::kInput));
    if (heard && m_hears.m_part) heard->remove(m_hears);
    if (heard) heard->add(m_hears);
    m_hears.m_part = this;
}

// Left out: a change of beam that goes back (vtable +0x88, 0x0034CE40), what the guns do in each step (their +0x50 and +0x54: the charge's effects), the
// charge's sound, what displays and scripts hear (+0xDC to +0xDF), and the attacks in a spin (0x0034D41C).
void CGunComponent::step(float delta) {
    CComponent::step(delta);
    hear_input();
    if (mA8 > 0) {
        const float left = crt::canonical(mA8 - delta);
        mA8 = left <= 0 ? 0 : left;
    }
    if (mAC) mAC = false, shoot(m_uses_first);
}

// Left out: the button for another beam (0x002AABEC) and the one for the secondary guns (0x002A8C14), and that nothing is heard while the map is open on the
// touch screen (+0x24C2 of an object of the game's).
void CGunComponent::hear_input() {
    const auto* const stick = dynamic_cast<const PlayerStick*>(entity->way(Way::kInput));
    const auto* const input = dynamic_cast<const CInputComponent*>(stick);
    if (!stick || (input && input->is_input_ignored())) {
        end_charge();
        return m_hears.m_messages.clear();
    }
    const bool held = mDA;
    bool may_charge = false;
    mDA = false;
    for (const PlayerActionMessage& each : m_hears.m_messages)
        if (each.event == InputEvent::kHeld && each.action == PlayerAction::kFire) mDA = true, may_charge = !action_has(*entity, "Cant Charge");
    m_hears.m_messages.clear();
    CGun* const gun = m_uses_first ? m_gun : nullptr;   // the secondary ones aren't ported
    const int answer = !gun || held == mDA ? 0 : mDA ? gun->pressed() : gun->let_go();
    if (answer == 1) shoot(m_uses_first);
    hold_charge(may_charge && answer == 0);
}

// Left out: a missile's sound when it can't be fired, the Grapple Beam's part (0x002BFEBC), the second player's gun while one that she controls can't fire
// ("Gun Unpossess Check Cant Fire"), and that a creature she is locked on may forbid the kept shot ("Buffer Input Action Forbidden").
void CGunComponent::shoot(bool first) {
    static const StringId kCantFire("Cant Fire"), kBuffer("Buffer Input"), kBufferAction("Buffer Input Action"), kFire("Fire Action"), kShot("Fire Action Shot");
    CGun* const gun = first ? m_gun : nullptr;
    CAnimationComponent* const its = animation_of(*entity);
    if (!gun || !its || !its->m_tree) return;        // FIX (A): the original reads through null without an animation
    if (const ActionCall::Span* const cant = its->m_tree->tag(kCantFire)) {
        if (its->m_tree->plays("Gun Unpossess Check Cant Fire", false)) return;
        bool keeps = false;
        String then;
        if (cant->arguments) cant->arguments->get(kBuffer.hash(), &keeps);
        mAC = keeps;
        if (keeps && cant->arguments->get(kBufferAction.hash(), &then) && *then.c_str()) its->play(StringId(then.c_str()), 0.0f, kKeepsSeconds);
        return;
    }
    if (!gun->can_fire()) return;
    const ActionCall::Span* says = entity->way(Way::kSamusMovement) ? its->m_tree->tag(kShot) : nullptr;
    if (!says) says = its->m_tree->tag(kFire);
    if (!says) mA8 = 0x1.eb851ep-4f;                 // 0.12 seconds
    else if (says->arguments) recoil(*says->arguments);
    auto* const aim = dynamic_cast<CAimComponent*>(entity->way(Way::kAim));
    if (mB0 != FireKind::kThree && aim) aim->about_to_fire();
    if (m_fire) m_fire->ask(gun, !first, {.m_kind = mB0});
    end_charge();
    if (aim) aim->gun_fired();
}

void CGunComponent::recoil(NamedValues& says) {
    static const StringId kSeconds("BlendTime"), kKeeps("Maintain Frame");
    StringId name;
    if (!names_action(says, &name)) return;
    float seconds = 0;
    bool keeps = true;
    says.get_number(kSeconds, &seconds);
    says.get(kKeeps.hash(), &keeps);
    animation_of(*entity)->play(name, seconds, keeps ? kAgain | kKeepsSeconds : kAgain);
}

void CGunComponent::fire_nothing() {
    if (m_fire && m_fire->waits()) m_fire->ask(nullptr, false, {.m_kind = 1});
    end_charge();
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
