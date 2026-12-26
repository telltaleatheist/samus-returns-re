#include "game/combat/guns.h"

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/reflection/declare.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/entity_store.h"
#include "game/world/gun_component.h"
#include "game/world/inventory_component.h"
#include "game/world/movement.h"

namespace msr::game {

constinit CClass CGun::s_class = an_abstract_class<CGun, CTypedObject>("CGun");
constinit CClass CPrimaryGun::s_class = an_abstract_class<CPrimaryGun, CGun>("CPrimaryGun");
constinit CClass CBeamGun::s_class = an_abstract_class<CBeamGun, CPrimaryGun>("CBeamGun");
constinit CClass CPowerBeamGun::s_class = a_class<CPowerBeamGun, CBeamGun>("CPowerBeamGun");
constinit CClass CSecondaryGun::s_class = an_abstract_class<CSecondaryGun, CGun>("CSecondaryGun");
constinit CClass CMissileBaseGun::s_class = an_abstract_class<CMissileBaseGun, CSecondaryGun>("CMissileBaseGun");
constinit CClass CMissileGun::s_class = a_class<CMissileGun, CMissileBaseGun>("CMissileGun");

namespace {

// @ 0x00707F68, 0x00707F6C, 0x00707F70
const StringId& missile_part() { static const StringId its("C01_Missile_Ch"); return its; }
const StringId& shut_part() { static const StringId its("C01_MuzzleClosed_Ch"); return its; }
const StringId& open_part() { static const StringId its("C01_MuzzleOpened_Ch"); return its; }

// FIX (A): the original reads through null without a model.
void show_part_of(const CEntity& entity, const StringId& name, bool shown) {
    CComponent* const updater = entity.way(Way::kModelUpdater);
    DrawnModel* const drawn = updater ? updater->drawn_model() : nullptr;
    if (ObjectMeshId* const part = drawn && drawn->model() ? drawn->model()->find_id(name.hash()) : nullptr) part->m_shown = shown;
}

}  // namespace

bool CGun::is_owned() const {
    if (m_item.empty()) return true;
    const CInventoryComponent* const items = items_for(*m_entity);
    return items && items->amount(m_item) > 0;       // FIX (A): the original reads through null without one
}

bool CGun::can_fire() const { return m_between <= 0 || m_between <= crt::canonical(g_game->m_game_time - m_fired_at); }

void CGun::fired() { m_fired_at = g_game->m_game_time; }

// From the joint "DC_Shot" of her model, where her upper half aims. Left out: a charged shot of the kind that is three at once (0x0041BDC0), and that her
// scripts, sounds and displays hear of it (0x0020F0F0).
bool CPowerBeamGun::fire(const FireKind& how) {
    static const StringId kTop("Top"), kMuzzle("DC_Shot");
    if (!can_fire()) return false;
    Vector3 direction{1, 0, 0};
    uint8_t aims = kAimNone;
    if (const CAnimationComponent* const its = animation_of(*m_entity)) {
        if (const auto* const top = its->m_tree ? dynamic_cast<const CSamusBaseAnimationNode*>(its->m_tree->node(kTop)) : nullptr) aims = top->m_aims;
        if (const auto* const aim = dynamic_cast<const CAimComponent*>(m_entity->way(Way::kAim)))   // FIX (A): the original reads through null
            aim->direct_shot(aims, &direction);
    }
    Vector3 muzzle = m_entity->place.place();
    CComponent* const model = m_entity->way(Way::kModelUpdater);
    Matrix joint;
    if (DrawnModel* const drawn = model ? model->drawn_model() : nullptr; drawn && drawn->joint_place(kMuzzle, joint))
        muzzle = {joint.rows[0][3], joint.rows[1][3], joint.rows[2][3]};
    return fire_one(how, muzzle, direction, aims);
}

// She adds the speed that she moves with, but only along the way the shot goes. Left out: with a charge of the first kind the boost's factor counts; and that
// she has none while the Grapple Beam holds her (0x005A991C).
bool CPowerBeamGun::fire_one(const FireKind& how, const Vector3& muzzle, const Vector3& direction, uint8_t aims) {
    Shot* const shot = g_shots.take(Beam::kPower);
    if (!shot) return false;
    const CTunablePowerBeam& numbers = CTunablePowerBeam::s_tunable;
    shot->m_at = muzzle, shot->m_direction = direction;
    shot->m_goes_through_blocks = false;
    shot->m_bits = numbers.source.kinds;
    shot->m_damage = numbers.damage;
    shot->m_charged_factor = numbers.charge_damage_factor;
    shot->m_metroid_factor = how.m_kind == FireKind::kThree ? numbers.boost_metroid_damage_factor : 1.0f;
    shot->m14 = numbers.heat;
    shot->m18 = 0;
    const auto* const movement = static_cast<const CMovementComponent*>(m_entity->way(Way::kMovement));
    Vector3 more = movement ? movement->real_speed : Vector3{0, 0, 0};
    if (aims == kAimUp) more.x = 0, more.y = more.y > 0 ? more.y : 0;
    else if (aims == kAimDown) more.x = 0, more.y = more.y > 0 ? 0 : more.y;
    else if (aims <= kAimFrontDown) more.y = 0;
    if ((more.x > 0 && direction.x <= 0) || (more.x < 0 && direction.x >= 0)) more.x = 0;
    if ((more.y > 0 && direction.y <= 0) || (more.y < 0 && direction.y >= 0)) more.y = 0;
    shot->m_added_speed = more;
    shot->begin(how, m_entity, false);
    if (leave_gun(*shot, m_entity, muzzle, direction, true)) shot->m_flies = false;
    return true;
}

bool CMissileBaseGun::can_fire() const {
    const auto* const items = dynamic_cast<const CInventoryComponent*>(m_entity->way(Way::kInventory));
    if (items && items->amount(m_left_item) <= 0) return false;
    return CGun::can_fire() && !m_actor.empty() && g_entity_store && g_entity_store->at_rest(m_actor) > 0;
}

float CMissileBaseGun::left() const {
    const CInventoryComponent* const items = items_of_player();
    return items ? items->amount(m_left_item) : 0;   // FIX (A): the original reads through null without one
}

float CMissileBaseGun::most() const {
    const CInventoryComponent* const items = items_of_player();
    return items ? items->amount(m_item) : 0;        // FIX (A): the same
}

void CMissileGun::put_away() {
    CGun::put_away();
    show_part_of(*m_entity, missile_part(), false);
    show_part_of(*m_entity, open_part(), false);
    show_part_of(*m_entity, shut_part(), true);
}

void CMissileGun::show_taken(const CGunComponent& by) {
    const bool fires = by.in_use() == this;
    show_part_of(*m_entity, missile_part(), fires);
    show_part_of(*m_entity, open_part(), fires);
    show_part_of(*m_entity, shut_part(), !fires);
}

void CMissileGun::step_in_use() { show_part_of(*m_entity, missile_part(), can_fire()); }

bool CMissileGun::fire(const FireKind&) {
    log_once("Samus's missiles can't be fired yet");
    return false;
}

// Left out: after the last one the missiles of the amiibo's reserve tank (+0x184 of the game's object).
void CMissileGun::count_one() {
    auto* const items = dynamic_cast<CInventoryComponent*>(m_entity->way(Way::kInventory));
    if (items) items->set(m_left_item, items->amount(m_left_item) - 1);   // FIX (A): the original reads through null without one
}

}  // namespace msr::game
