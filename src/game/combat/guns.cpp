#include "game/combat/guns.h"

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/space.h"
#include "game/combat/added_speed.h"
#include "game/combat/shots.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/reflection/declare.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/bomb_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/gun_component.h"
#include "game/world/inventory_component.h"
#include "game/world/level_shapes.h"
#include "game/world/movement.h"
#include "game/world/projectile_movement.h"

namespace msr::game {

constinit CClass CGun::s_class = an_abstract_class<CGun, CTypedObject>("CGun");
constinit CClass CPrimaryGun::s_class = an_abstract_class<CPrimaryGun, CGun>("CPrimaryGun");
constinit CClass CBeamGun::s_class = an_abstract_class<CBeamGun, CPrimaryGun>("CBeamGun");
constinit CClass CPowerBeamGun::s_class = a_class<CPowerBeamGun, CBeamGun>("CPowerBeamGun");
constinit CClass CBombGun::s_class = a_class<CBombGun, CPrimaryGun>("CBombGun");
constinit CClass CSecondaryGun::s_class = an_abstract_class<CSecondaryGun, CGun>("CSecondaryGun");
constinit CClass CPowerBombGun::s_class = a_class<CPowerBombGun, CSecondaryGun>("CPowerBombGun");
constinit CClass CMissileBaseGun::s_class = an_abstract_class<CMissileBaseGun, CSecondaryGun>("CMissileBaseGun");
constinit CClass CMissileGun::s_class = a_class<CMissileGun, CMissileBaseGun>("CMissileGun");

namespace {

// The flags for what is fired as an actor of its own. 0x00706AF0, set by 0x0062D000.
constexpr uint8_t kFired = kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario;

// @ 0x00707F68, 0x00707F6C, 0x00707F70
const StringId& missile_part() { static const StringId its("C01_Missile_Ch"); return its; }
const StringId& shut_part() { static const StringId its("C01_MuzzleClosed_Ch"); return its; }
const StringId& open_part() { static const StringId its("C01_MuzzleOpened_Ch"); return its; }

const StringId& bomb_actor() { static const StringId its("bomb"); return its; }   // @ 0x00707F1C, whatever the gun's own actor is

const StringId& power_bomb_actor() { static const StringId its("powerbomb"); return its; }   // @ 0x00708AEC, the same

// FIX (A): the original reads through null without a model.
void show_part_of(const CEntity& entity, const StringId& name, bool shown) {
    CComponent* const updater = entity.way(Way::kModelUpdater);
    DrawnModel* const drawn = updater ? updater->drawn_model() : nullptr;
    if (ObjectMeshId* const part = drawn && drawn->model() ? drawn->model()->find_id(name.hash()) : nullptr) part->m_shown = shown;
}

// Where the one is who lays it, with the numbers of its kind.
void lay(CBombMovement& bomb, CEntity& by, const auto& numbers) {
    Vector3 at{0, 0, 0}, angles{0, 0, 0};
    bomb.where_laid(by, &at, &angles);
    bomb.entity->put_at(at);
    bomb.entity->face(angles);
    bomb.set_shooter(&by);
    bomb.m_hit.m_damage = numbers.damage;
    bomb.m_hit.m_kinds = numbers.source.kinds;
    bomb.m_hit.m6C = numbers.heat;
    bomb.m_hit.m70 = 0;
}

}  // namespace

bool CGun::is_owned() const {
    if (m_item.empty()) return true;
    const CInventoryComponent* const items = items_for(*m_entity);
    return items && items->amount(m_item) > 0;       // FIX (A): the original reads through null without one
}

bool CGun::can_charge(int32_t kind) const {
    if (!m_charges) return false;
    if (kind == FireKind::kThree) return !action_has(*m_entity, "Cant Fire");
    const auto* const items = kind == 1 ? static_cast<const CInventoryComponent*>(m_entity->way(Way::kInventory)) : nullptr;
    return items && items->amount(StringId("ITEM_WEAPON_CHARGE_BEAM")) > 0;
}

bool CGun::can_fire() const { return m_between <= 0 || m_between <= crt::canonical(g_game->m_game_time - m_fired_at); }

void CGun::fired() { m_fired_at = g_game->m_game_time; }

CGun::Aimed CGun::aimed() const {
    static const StringId kTop("Top"), kMuzzle("DC_Shot");
    Aimed out;
    if (const CAnimationComponent* const its = animation_of(*m_entity)) {
        if (const auto* const top = its->m_tree ? dynamic_cast<const CSamusBaseAnimationNode*>(its->m_tree->node(kTop)) : nullptr) out.aims = top->m_aims;
        if (const auto* const aim = dynamic_cast<const CAimComponent*>(m_entity->way(Way::kAim)))   // FIX (A): the original reads through null
            aim->direct_shot(out.aims, &out.direction);
    }
    out.muzzle = m_entity->place.place();
    CComponent* const model = m_entity->way(Way::kModelUpdater);
    Matrix joint;
    if (DrawnModel* const drawn = model ? model->drawn_model() : nullptr; drawn && drawn->joint_place(kMuzzle, joint))
        out.muzzle = {joint.rows[0][3], joint.rows[1][3], joint.rows[2][3]};
    return out;
}

// Left out: a charged shot of the kind that is three at once (0x0041BDC0), and that her scripts, sounds and displays hear of it (0x0020F0F0).
bool CPowerBeamGun::fire(const FireKind& how) {
    if (!can_fire()) return false;
    const Aimed its = aimed();
    return fire_one(how, its.muzzle, its.direction, its.aims);
}

// Left out: with a charge of the first kind the boost's factor counts.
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
    shot->m_added_speed = added_speed(*m_entity, direction, aims);
    shot->begin(how, m_entity, false);
    if (leave_gun(*shot, m_entity, muzzle, direction, true)) shot->m_flies = false;
    return true;
}

// Left out, here and in fire(): that the ball's action names another actor than "bomb" ("CharClass"), as inside the queen.
bool CBombGun::can_fire() const {
    static const StringId kItem("ITEM_WEAPON_BOMB");
    if (!CGun::can_fire() || !g_entity_store || g_entity_store->at_rest(bomb_actor()) < 1) return false;
    const CInventoryComponent* const items = items_of_player();
    return items && items->amount(kItem) >= 1.0f;
}

// Left out: on ground that turns itself the bomb goes round with it (0x002A52E0), the boss of the place hears of it (its AI's vtable +0x16C), and the scripts
// do, for the sound ("OnBombFire", 0x0020F0F0).
bool CBombGun::fire(const FireKind&) {
    static const StringId kMovement("MOVEMENT");
    if (!can_fire()) return false;
    CEntity* const bomb = make_entity(game_entities(), bomb_actor().c_str(), g_actor_classes ? g_actor_classes->find(bomb_actor()) : nullptr, kFired);   // 0x001C8540
    if (!bomb) return false;
    auto* const its = dynamic_cast<CBombMovement*>(bomb->part(kMovement));
    if (!its) return true;
    lay(*its, *m_entity, CTunableBomb::s_tunable);
    return true;
}

bool CPowerBombGun::can_fire() const {
    const CInventoryComponent* const items = items_of_player();
    return items && items->amount(m_left_item) > 0 && g_entity_store && g_entity_store->at_rest(power_bomb_actor()) > 0;
}

float CPowerBombGun::left() const {
    const CInventoryComponent* const items = items_of_player();
    return items ? items->amount(m_left_item) : 0;   // FIX (A): the original reads through null without one
}

float CPowerBombGun::most() const {
    const CInventoryComponent* const items = items_of_player();
    return items ? items->amount(m_item) : 0;
}

// Left out: that the ball's action names another actor than "powerbomb" ("CharClass"), as inside the queen, that the game remembers the last one (0x0026D0CC),
// and that the scripts hear of it, for the sound ("OnPowerBombFire", 0x0020F0F0).
bool CPowerBombGun::fire(const FireKind&) {
    static const StringId kMovement("MOVEMENT");
    if (!can_fire()) return false;
    CEntity* const bomb = make_entity(game_entities(), power_bomb_actor().c_str(), g_actor_classes ? g_actor_classes->find(power_bomb_actor()) : nullptr, kFired);   // 0x001C8540
    if (!bomb) return false;
    if (auto* const items = dynamic_cast<CInventoryComponent*>(m_entity->way(Way::kInventory))) items->set(m_left_item, items->amount(m_left_item) - 1);
    auto* const its = dynamic_cast<CBombMovement*>(bomb->part(kMovement));
    if (!its) return true;
    lay(*its, *m_entity, CTunablePowerBomb::s_tunable);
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

bool CMissileBaseGun::fire(const FireKind&) {
    static const StringId kMovement("MOVEMENT");
    if (!can_fire()) return false;
    count_one();
    CEntity* const shot = make_entity(game_entities(), m_actor.c_str(), g_actor_classes ? g_actor_classes->find(m_actor) : nullptr, kFired);   // 0x001C8540
    if (!shot) return false;
    const Aimed its = aimed();
    shot->put_at(its.muzzle);
    shot->face(CMovementComponent::angles_along({its.direction.x, its.direction.y, 0}));
    auto* const flies = dynamic_cast<CWeaponMovement*>(shot->part(kMovement));
    if (!flies) return true;
    flies->way = its.direction;
    flies->set_shooter(m_entity);
    flies->m_hit.m_damage = damage();
    flies->m_hit.m_kinds = kinds();
    flies->m_hit.m6C = heat();
    flies->m_hit.m70 = 0;
    flies->m_added_speed = added_speed(*m_entity, its.direction, its.aims);
    if (auto* const missile = dynamic_cast<CProjectileMovement*>(flies); missile && ends_in_gun(*shot, *missile, its.muzzle, its.direction))
        game_entities().delete_later(*shot);
    return true;
}

bool CMissileBaseGun::ends_in_gun(const CEntity& shot, CProjectileMovement& flies, const Vector3& muzzle, const Vector3& direction) const {
    static constexpr char kBounces[] = "bounce";      // it does in what is no wall: then it goes by itself
    using crt::canonical;
    bool looks = false;
    const float room = canonical(room_behind(m_entity, looks) + 15.0f);
    Vector3 from{canonical(muzzle.x - canonical(direction.x * room)), canonical(muzzle.y - canonical(direction.y * room)), canonical(muzzle.z - canonical(direction.z * room))};
    if (looks) {
        auto* const shapes = static_cast<CCollisionComponent*>(shot.way(Way::kCollision));
        if (!g_level_shapes || flies.m_collider_name.empty() || !shapes) return false;
        NearestTouch wall({muzzle.x, muzzle.y, 0});
        const Line back{{muzzle.x, muzzle.y}, {from.x, from.y}, {canonical(from.x - muzzle.x), canonical(from.y - muzzle.y)}};
        if (g_level_shapes->m_space.test_line(kGeneric | kHittableProp, back, &wall)) {
            const Vector3& at = wall.m_touch.m_contact.m_at;
            from = {canonical(at.x - direction.x), canonical(at.y - direction.y), canonical(at.z - direction.z)};
            if (Collider* const its = shapes->find(flies.m_collider_name)) {
                if (its->m_bounds_are_old) its->find_bounds();
                const float half = canonical(canonical(its->m_bounds.most.x - its->m_bounds.least.x) * 0.5f);
                from = {canonical(from.x + canonical(direction.x * half)), canonical(from.y + canonical(direction.y * half)), canonical(from.z + canonical(direction.z * half))};
            }
        }
    }
    return flies.hits(from, muzzle, looks, false) && shot.way(Way::kAnimation) && !plays_action(shot, kBounces);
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

float CMissileGun::damage() const { return CTunableMissile::s_tunable.damage; }
uint32_t CMissileGun::kinds() const { return CTunableMissile::s_tunable.source.kinds; }
float CMissileGun::heat() const { return CTunableMissile::s_tunable.heat; }

// Left out: after the last one the missiles of the amiibo's reserve tank (+0x184 of the game's object).
void CMissileGun::count_one() {
    auto* const items = dynamic_cast<CInventoryComponent*>(m_entity->way(Way::kInventory));
    if (items) items->set(m_left_item, items->amount(m_left_item) - 1);   // FIX (A): the original reads through null without one
}

}  // namespace msr::game
