#include "game/world/fx_component.h"
#include "game/world/projectile_movement.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <string>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/base/memory_stream.h"
#include "game/camera/camera_presets.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/space.h"
#include "game/combat/added_speed.h"
#include "game/combat/damage_source.h"
#include "game/combat/guns.h"
#include "game/combat/shots.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/scene.h"
#include "game/graphics/screen_point.h"
#include "game/graphics/shared_effects.h"
#include "game/math/directions.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/attack_component.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "game/world/entity_lists.h"
#include "game/world/faction_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/scenario_entities.h"
#include "game/world/script_component.h"

namespace msr::game {

using crt::canonical;

namespace {

using Type = CCharClassWeaponMovement::DamageType;
using Lightning = CCharClassWeaponMovement::LightningReaction;
using Strength = CCharClassWeaponMovement::Strength;

constexpr Choices<Type>::Choice kTypeNames[] = {
    {"UNKNOWN", Type::kUnknown}, {"ELECTRIC", Type::kElectric}, {"FIRE", Type::kFire}, {"BLOOD", Type::kBlood}, {"STEAM", Type::kSteam}};
constexpr Choices<Lightning>::Choice kLightningNames[] = {
    {"ElectrifiedPush", Lightning::kPush}, {"ElectrifiedImpact", Lightning::kImpact}, {"ElectrifiedLoop", Lightning::kLoop},
    {"ElectrifiedNoAnim", Lightning::kNoAnimation}, {"InhibitInstigatorReaction", Lightning::kInhibits}};
constexpr Choices<Strength>::Choice kStrengthNames[] = {
    {"DEFAULT", Strength::kDefault}, {"MEDIUM", Strength::kMedium}, {"HARD", Strength::kHard}, {"SUPER_HARD", Strength::kSuperHard}};
constexpr Choices<Type> kType{kTypeNames, Type::kNone};
constexpr Choices<Lightning> kLightning{kLightningNames, Lightning::kNone};
constexpr Choices<Strength> kStrength{kStrengthNames, Strength::kNone};

Vector3 along(const Vector3& way, float speed) { return {canonical(way.x * speed), canonical(way.y * speed), canonical(way.z * speed)}; }
void add(Vector3& to, const Vector3& more) { to = {canonical(to.x + more.x), canonical(to.y + more.y), canonical(to.z + more.z)}; }

Vector3 in_front(const Vector3& at) { return {canonical(at.x + 0.0f), canonical(at.y + 0.0f), canonical(at.z + 20.0f)}; }   // 0x00793CAC
Matrix placed_at(float x, float y, float z) { return {{{1, 0, 0, x}, {0, 1, 0, y}, {0, 0, 1, z}, {0, 0, 0, 1}}}; }

float take_number(MemoryStream& from) {
    float value = 0;
    from.read(&value, sizeof value);
    return value;
}

}  // namespace

constinit CClass CCharClassWeaponMovement::s_class = a_class<CCharClassWeaponMovement, CCharClassComponent>("CCharClassWeaponMovement");

// @ 0x003C5390
void CCharClassWeaponMovement::declare(Declare<CCharClassWeaponMovement>& d) {
    using C = CCharClassWeaponMovement;
    d.property<&C::damage_name, &C::set_damage_name>("m_sDamageID", "");
    d.property<&C::source_names, &C::add_source>("m_sDamageSource", "");
    d.choice<&C::m_type, kType>("m_eDamageType", "UNKNOWN");
    d.choice<&C::m_lightning, kLightning>("m_eLightningArmorReaction", "InhibitInstigatorReaction");
    d.choice<&C::m_strength, kStrength>("m_eDamageStrength", "DEFAULT");
}

void CCharClassWeaponMovement::add_source(const char* names) { m_source_names.set(names), m_kinds |= damage_sources_of(m_source_names.c_str()); }

constinit CClass CCharClassProjectileMovement::s_class =
    a_class<CCharClassProjectileMovement, CCharClassWeaponMovement>("CCharClassProjectileMovement");

// @ 0x004133C0
void CCharClassProjectileMovement::declare(Declare<CCharClassProjectileMovement>& d) {
    using C = CCharClassProjectileMovement;
    d.field<&C::m_camera_effect>("m_sCameraFXPresetOnImpact", "");
    d.field<&C::m_looks_before>("m_bUseCheckBeforeCast", false);
}

constinit CClass CWeaponMovement::s_class = an_abstract_class<CWeaponMovement, CMovementComponent>("CWeaponMovement");

// @ 0x002E2CF8
void CWeaponMovement::declare(Declare<CWeaponMovement>& d) {
    d.told<&CWeaponMovement::set_speed_params>("SetSpeedParams", "f");
    d.function<&CWeaponMovement::set_collision_params>("SetCollisionParams");
}

void CWeaponMovement::take_settings(CCharClassComponent* given, bool its_own) {
    CMovementComponent::take_settings(given, its_own);
    if (const auto* const its = given && is_a(*given, &CCharClassWeaponMovement::s_class) ? static_cast<const CCharClassWeaponMovement*>(given) : nullptr) {
        if (its->m_damage_name.c_str()[0]) {
            m_usual_hit.m_damage = attack_damage(its->m_damage_name.c_str());
            m_usual_hit.m_damage_name = StringId(its->m_damage_name.c_str());
        }
        m_usual_hit.m_effect = static_cast<HitEffect>(its->m_type);
        m_usual_hit.m_strength = static_cast<int32_t>(its->m_strength);
        m_usual_hit.m_kinds = its->m_kinds;          // FIX (A): without settings of that class the original reads what the memory holds
    }
    m_hit = m_usual_hit;
}

void CWeaponMovement::start() {
    m_hit.m_by = m_usual_hit.m_by = entity;
    CMovementComponent::start();
}

void CWeaponMovement::renew() {
    m_met.clear();
    m_shooter = {};
    m_added_speed = {0, 0, 0};
    m_hit = m_usual_hit;
}

void CWeaponMovement::set_shooter(CEntity* shooter) { m_shooter = EntityHandle(shooter); }

void CWeaponMovement::set_speed_params(MemoryStream& given) {
    given.move_to(0);
    how_much = take_number(given);
}

void CWeaponMovement::hit_block_of(const Touch& touch) {
    constexpr uint32_t kAlways = 1u << static_cast<uint32_t>(BlockKind::kUndefined) | 1u << static_cast<uint32_t>(BlockKind::kPowerBeam);
    if (g_block_rules.m_hits_are_locked) return;
    if (Block* const block = find_block(touch)) hit_block(*block, m_breaks | kAlways, m_usual_hit.m_kinds);
}

Passes CWeaponMovement::hit_whom(const Touch& touch, CEntity& whom) {
    const Passes passes = passes_through(whom, m_hit.m_kinds, touch.m_collider.get());
    if (m_met.has(whom, touch.m_collider.get())) return passes == Passes::kNo ? Passes::kUnmet : passes;   // FIX (A): of one without a life part the original reads its answer through null
    if (passes == Passes::kUnmet) return passes;
    m_met.add(whom, touch.m_collider.get());
    Vector3 normal = touch.m_contact.m_normal;
    if (!(touch.m_contact.m_says & Contact::kNormal)) {
        const Vector3 &at = entity->place.place(), &to = whom.place.place();
        const Vector3 away{canonical(to.x - at.x), canonical(to.y - at.y), canonical(to.z - at.z)};
        const float square = canonical(canonical(canonical(away.x * away.x) + canonical(away.y * away.y)) + canonical(away.z * away.z));
        const float part = canonical(1.0f / canonical(canonical(std::sqrt(square)) + 0.0001f));
        normal = {canonical(away.x * part), canonical(away.y * part), canonical(away.z * part)};
    }
    m_hit.m_edge = ShapeListener::kNoEdge;
    m_hit.m_contact = {touch.m_contact.m_at, way, normal, 0, Contact::kAt | Contact::kNormal | Contact::kToward};
    m_hit.m_touched = touch.m_collider.get();
    return strike(whom) == HitResult::kFliesOn ? Passes::kYes : passes;
}

// What the one who is hit does to the hit stays out of it, other than with a shot.
HitResult CWeaponMovement::hurt(CEntity& whom) {
    static const StringId kQueensDoor("queendoor");
    CLifeComponent* const life = life_of(whom);
    if (!life || life->is_dead() || whom.is_going) return whom.actor_class && whom.actor_class->name == kQueensDoor ? HitResult::kHurt : HitResult::kNothing;
    Hit hit = m_hit;
    return life->hit(hit);
}

void CWeaponMovement::set_collision_params(const char* layers) { m_layers = layers_of(layers ? layers : ""); }

constinit CClass CProjectileMovement::s_class = a_class<CProjectileMovement, CWeaponMovement>("CProjectileMovement");

// @ 0x0036B014
void CProjectileMovement::declare(Declare<CProjectileMovement>& d) {
    using C = CProjectileMovement;
    d.field<&C::m_farthest>("m_fMaxDist", -1.0f);
    d.field<&C::m_seconds>("m_fMaxLifeTime", -1.0f);
    d.field<&C::m_hit_effect>("m_sCollisionFX", "");
    d.field<&C::m_effect_turn>("m_fFXAngZOffset", 0.0f);
    d.field<&C::m_effect_scale>("m_fFXScl", 1.0f);
    d.field<&C::m_no_harm_effect>("m_sNoDamageFX", "");
    d.field<&C::m_shield_effect>("m_sEnergyCollisionFX", "");
    d.property<&C::m_falls_by>("m_fGravity", 0.0f);
    d.field<&C::m_collider_name>("m_sCollider", "");
}

void CProjectileMovement::start() {
    m_left = m_seconds;
    CWeaponMovement::start();
}

void CProjectileMovement::find_collider() {
    auto* const its = m_collider_name.empty() ? nullptr : static_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    if (Collider* const found = its ? its->find(m_collider_name) : nullptr) m_collider = Handle<Collider>(found);
}

void CProjectileMovement::renew() {
    CWeaponMovement::renew();
    m_shooter_was_at = {0, 0, 0};                    // it has no shooter now
    find_collider();
    m_push = {0, 0, 0};
    m_push_speed = m_push_lost = 0;
    m_left = m_seconds;
}

void CProjectileMovement::fly_with(float speed) { m_velocity = along(way, speed); }

void CProjectileMovement::set_shooter(CEntity* shooter) {
    CWeaponMovement::set_shooter(shooter);
    m_shooter_was_at = shooter ? shooter->place.place() : Vector3{0, 0, 0};
}

void CProjectileMovement::take_step(float delta) {
    static constexpr char kStays[] = "Ignore Movement";
    CMovementComponent::take_step(delta);
    if (is_over(delta)) return game_entities().delete_later(*entity);
    if (action_has(*entity, kStays)) return;
    remember_place(delta);
    if (m_follows_shooter) grow_added_speed(m_added_speed, m_shooter.get(), m_shooter_was_at, way, delta);
    Vector3 to = origin;
    go_on(delta, to);
    meet(to);
    if (action_has(*entity, kStays)) return;         // what it met may have started another
    entity->place.put_at(to);
    entity->was_placed = true;
    if (!m_faces_way) return;
    entity->place.take_angles(flying_angles());
    entity->was_turned = true;
}

void CProjectileMovement::remember_place(float) {
    origin_angles = entity->place.angles();
    origin = entity->place.place();
}

void CProjectileMovement::go_on(float delta, Vector3& to) {
    constexpr float kHardly = 1e-5f;
    if (falls()) m_velocity.y = canonical(m_velocity.y - canonical(m_falls_by * delta));
    add(to, along(m_velocity, delta));
    add(to, along(m_added_speed, delta));
    if (!crt::gt_or_nan(canonical(m_push_speed - kHardly), 0) && canonical(m_push_speed + kHardly) >= 0) return;
    add(to, along(m_push, canonical(m_push_speed * delta)));
    if (!(m_push_lost > 0)) return;
    const float share = canonical(m_push_lost * delta);
    m_push_speed = canonical(m_push_speed - canonical(m_push_speed * (share > 1.0f ? 1.0f : share)));
}

void CProjectileMovement::meet(const Vector3& to) {
    if (!entity->is_going && hits(origin, to, false, true)) game_entities().delete_later(*entity);
}

uint16_t CProjectileMovement::layers() const {
    switch (side_of(*entity)) {
        case Side::kPlayers: return m_layers | kHittableEnemy | kHittableProp | kHittableEnemyNoAutoaim;
        case Side::kEnemies: return m_layers | kHittablePlayer | kHittableProp;
        case Side::kNeutral: return m_layers | kHittableEnemy | kHittablePlayer | kHittableEnemyNoAutoaim;
        case Side::kNone: break;
    }
    return m_layers;
}

bool CProjectileMovement::hits(const Vector3& from, const Vector3& to, bool looks, bool by_collider) {
    if (!g_level_shapes) return false;
    m_way_from = {from.x, from.y, 0};
    Space& space = g_level_shapes->m_space;
    const Vector2 way_there{canonical(to.x - from.x), canonical(to.y - from.y)};
    m_way_there = {way_there.x, way_there.y, 0};
    Vector2 along = way_there;
    if (const float length = canonical(std::sqrt(canonical(canonical(along.x * along.x) + canonical(along.y * along.y)))); length != 0)
        along = {canonical(along.x / length), canonical(along.y / length)};
    NearestTouches all({from.x, from.y, canonical(canonical(from.z + to.z) * 0.5f)});
    const float depth = all.m_from.z;
    Collider* const its = by_collider && !m_collider_name.empty() ? m_collider.get() : nullptr;
    if (!its || !its->m_shape) {                     // FIX (A): the original reads through null for a collider without a shape
        const Vector2 end{canonical(canonical(to.x + to.x) - from.x), canonical(canonical(to.y + to.y) - from.y)};
        const Line line{{from.x, from.y}, end, {canonical(end.x - from.x), canonical(end.y - from.y)}};
        return space.test_line(layers(), line, &all) && ends_at(all, false, along);
    }
    Shape& shape = *its->m_shape;
    const bool stands = way_there.x == 0 && way_there.y == 0;
    if (!stands) {                                   // the contacts are kept by how near they are to the middle of its shape
        const Bounds3 box = shape.box(shape.m_place);
        all.m_from.x = canonical(all.m_from.x + canonical(canonical(box.least.x + box.most.x) * 0.5f));
        all.m_from.y = canonical(all.m_from.y + canonical(canonical(box.least.y + box.most.y) * 0.5f));
        all.m_from.z = canonical(all.m_from.z + canonical(canonical(box.least.z + box.most.z) * 0.5f));
    }
    const auto* const how = settings && is_a(*settings, &CCharClassProjectileMovement::s_class) ? static_cast<const CCharClassProjectileMovement*>(settings) : nullptr;
    if (stands || looks || m_begins_on || (how && how->m_looks_before)) {
        if (space.test_shape(!stands && m_begins_on ? m_begins_on : layers(), shape, placed_at(from.x, from.y, 0), &all) && ends_at(all, true, along)) return true;
        all.m_count = 0;
        if (stands) return false;
    }
    Matrix place = its->m_place;
    place.rows[0][3] = from.x, place.rows[1][3] = from.y, place.rows[2][3] = depth;
    const Vector2 twice{canonical(way_there.x * 2.0f), canonical(way_there.y * 2.0f)};
    return space.test_way(layers(), shape, place, twice, &all) && ends_at(all, false, along);
}

bool CProjectileMovement::ends_at(const NearestTouches& all, bool inside, const Vector2& along) {
    constexpr int32_t kAcross = 0x3F666666;          // 0.9
    constexpr float kHardly = 0.001f;
    for (uint32_t i = 0; i < all.m_count; ++i) {
        Touch touch = all.m_touches[i];
        const Collider* const its = touch.m_collider.get();
        if (!its) continue;                          // FIX (A): the original reads through null
        if (its->m_shape && its->m_shape->kind() == ShapeKind::kPolygons) touch.m_contact.m_at.z = entity->place.place().z;
        const Vector3& normal = touch.m_contact.m_normal;
        const float against = canonical(canonical(normal.x * along.x) + canonical(normal.y * along.y));
        if (inside && (!(touch.m_contact.m_says & Contact::kNormal) || !(canonical(against + kHardly) < 0 || std::isnan(against)))) continue;
        const auto hits_and_tells = [&](bool (CProjectileMovement::*hit)(const Touch&)) {
            const bool ends = (this->*hit)(touch);
            if (auto* const gun = static_cast<CGun*>(m_gun.get())) gun->sound_of_wall(m_hit.m_kinds, touch.m_contact.m_at);
            return ends;
        };
        switch (its->m_whose) {
            case Whose::kNobodys: break;
            case Whose::kEntitys:
                if (hit_entity(touch, *its->m_part->entity)) return true;
                break;
            case Whose::kBlocks:
                if (hits_and_tells(&CProjectileMovement::hit_blocks)) return true;
                break;
            case Whose::kLevels:
                if (const CEntity* const shooter = m_shooter.get(); shooter && shooter->way(Way::kMovement) && std::bit_cast<int32_t>(against) > kAcross) break;
                if (hits_and_tells(&CProjectileMovement::hit_wall)) return true;
                break;
        }
    }
    return false;
}

bool CProjectileMovement::hit_entity(const Touch& touch, CEntity& whom) {
    const bool ends = hit_whom(touch, whom) == Passes::kNo;
    if (ends) {
        entity->place.put_at(m_hit.m_contact.m_at);
        entity->was_placed = true;
    }
    tell_shooter("OnProjectileEntityCollision", m_way_from);
    return ends;
}

void CProjectileMovement::tell_shooter(const char* function, const Vector3& at) const {
    const CEntity* const whose = m_shooter.get();
    if (CScriptComponent* const script = whose ? script_of(*whose) : nullptr) script->call_own(function, {at.x, at.y, at.z});
}

HitResult CProjectileMovement::strike(CEntity& whom) {
    const HitResult result = hurt(whom);
    const CLifeComponent* const life = life_of(whom);
    if (!(m_hit.m_kinds & (kMissile | kSuperMissile)) && whom.way(Way::kAI) && life && life->is_dead()) return result;
    if (result == HitResult::kFliesOn) return result;
    const Vector3 angles = angles_to(m_hit.m_contact.m_toward);
    auto* const gun = static_cast<CGun*>(m_gun.get());
    if (result == HitResult::kNothing || result == HitResult::kNoHarm || result == HitResult::kCannotBeHurt || result == HitResult::kOpensLater) {
        did_no_harm(m_hit.m_contact.m_at, angles);
        if (!gun || result == HitResult::kOpensLater) return result;
        if (result == HitResult::kNoHarm) gun->sound_of_no_harm(m_hit.m_kinds, entity->place.place(), &whom);
        else gun->sound_of_nothing(m_hit.m_kinds, entity->place.place(), &whom);
    } else {
        show_hit(m_hit.m_contact.m_at, angles, {1, 1, 1}, StringId());
        if (gun && result == HitResult::kHurt) gun->sound_of_hurt(m_hit.m_kinds, entity->place.place(), &whom);
    }
    return result;
}

void CProjectileMovement::show_hit(const Vector3& at, const Vector3& angles, const Vector3& scale, const StringId& name) {
    const Vector3 place = in_front(at);
    HeldEffect* const effect = m_hit_effect.empty() ? nullptr :
        shared_effects().fire(name.empty() ? m_hit_effect : name, place, {angles.x, angles.y, canonical(angles.z + m_effect_turn)}, entity->drift_factor, {1, 1, 1});
    if (effect) {
        effect->m_object.set_scale({canonical(scale.x * m_effect_scale), canonical(scale.y * m_effect_scale), canonical(scale.z * m_effect_scale)});
        Bounds around;                               // 0x00591910
        around.set_center(place);
        around.set_radius(200.0f);
        effect->m_object.set_sphere(around);
    }
    const auto* const how = settings && is_a(*settings, &CCharClassProjectileMovement::s_class) ? static_cast<const CCharClassProjectileMovement*>(settings) : nullptr;
    if (how && !how->m_camera_effect.empty()) shake_camera(how->m_camera_effect, way);
}

void CProjectileMovement::did_no_harm(const Vector3& at, const Vector3& angles) {
    if (m_no_harm_effect.empty()) return;
    if (HeldEffect* const effect = shared_effects().fire(m_no_harm_effect, in_front(at), angles, entity->drift_factor, {1, 1, 1})) effect->m_object.set_can_be_unseen(false);
}

bool CProjectileMovement::hit_blocks(const Touch& touch) {
    hit_block_of(touch);
    return hit_wall(touch);
}

bool CProjectileMovement::hit_wall(const Touch& touch) {
    m_hit.m_edge = ShapeListener::kNoEdge;
    m_hit.m_contact = wall_hit(touch, m_shooter.get());
    entity->place.put_at(m_hit.m_contact.m_at);
    entity->was_placed = true;
    const Vector3& normal = m_hit.m_contact.m_toward;
    show_hit(m_hit.m_contact.m_at, {0, 0, crt::f32_atan2(normal.y, normal.x)}, {1, 1, 1}, StringId());
    tell_shooter("OnProjectileScenarioCollision", m_way_from);
    return true;
}

Vector3 CProjectileMovement::flying_angles() const { return angles_along({m_velocity.x == 0 ? 1e-5f : m_velocity.x, m_velocity.y, 0}); }

bool CProjectileMovement::is_over(float delta) {
    if (m_left > 0) {
        m_left = canonical(m_left - delta);
        if (m_left <= 0) return true;
    }
    if (entity->is_going || !(m_farthest >= 0)) return false;
    if (const CEntity* const shooter = m_shooter.get()) {
        const Vector3 at = entity->place.place(), from = shooter->place.place();
        const float x = canonical(at.x - from.x), y = canonical(at.y - from.y), z = canonical(at.z - from.z);
        if (!(canonical(m_farthest * m_farthest) < canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z)))) return false;
    }
    return !stands_on_screen(*entity);
}

namespace {

bool is_seen(const CEntity& entity) {
    const CComponent* const model = entity.way(Way::kModelUpdater);
    return !model || !model->is_out_of_view();
}

}  // namespace

bool stands_on_screen(const CEntity& entity) { return is_seen(entity) && is_on_screen(entity.place.place()); }

namespace {

// Of the four corners of its box.
int corners_on_screen(const CEntity& entity) {
    Vector3 middle = entity.place.place();
    middle.y = canonical(entity.mD8 + middle.y);
    const float x = canonical(entity.mCC.x * 0.5f), y = canonical(entity.mCC.y * 0.5f);
    const float left = canonical(middle.x - x), right = canonical(middle.x + x), low = canonical(middle.y - y), high = canonical(middle.y + y);
    return is_on_screen({left, low, middle.z}) + is_on_screen({right, low, middle.z}) + is_on_screen({right, high, middle.z}) + is_on_screen({left, high, middle.z});
}

}  // namespace

bool is_partly_on_screen(const CEntity& entity) { return is_seen(entity) && corners_on_screen(entity) > 0; }
bool is_all_on_screen(const CEntity& entity) { return is_seen(entity) && corners_on_screen(entity) == 4; }

bool is_mostly_on_screen(const CEntity& entity) {
    if (!is_seen(entity)) return false;
    Vector3 middle = entity.place.place();
    middle.y = canonical(entity.mD8 + middle.y);
    const float x = canonical(entity.mCC.x * 0.5f), y = canonical(entity.mCC.y * 0.5f);
    return is_on_screen({middle.x, canonical(middle.y + y), middle.z}) + is_on_screen({middle.x, canonical(middle.y - y), middle.z}) +
               is_on_screen({canonical(middle.x - x), middle.y, middle.z}) + is_on_screen({canonical(middle.x + x), middle.y, middle.z}) >= 3;
}

constinit CClass CMissileMovement::s_class = a_class<CMissileMovement, CProjectileMovement>("CMissileMovement");
constinit CClass CSuperMissileMovement::s_class = a_class<CSuperMissileMovement, CMissileMovement>("CSuperMissileMovement");

// @ 0x002F4540
void CMissileMovement::declare(Declare<CMissileMovement>& d) {
    using C = CMissileMovement;
    d.field<&C::m_trail_effect>("m_sTrailFX", "trail");
    d.field<&C::m_burst_effect>("m_sBurstFX", "burstmodel");
    d.field<&C::m_ignition_effect>("m_sIgnitionFX", "ignition");
}

CMissileMovement::CMissileMovement() {
    m_faces_way = false;
    m_breaks = 1u << static_cast<uint32_t>(BlockKind::kMissile);
    std::ranges::copy(std::array{1.0f, 0.1f, 0.0f, 1.0f}, m_trail_color);
}

CSuperMissileMovement::CSuperMissileMovement() {
    m_breaks |= 1u << static_cast<uint32_t>(BlockKind::kSuperMissile);
    std::ranges::copy(std::array{0.0f, 1.0f, 0.1f, 1.0f}, m_trail_color);
}

void CMissileMovement::start() {
    m_flown = 0;
    m_is_at_full_speed = m_bounces = false;
    CProjectileMovement::start();
}

static CFXComponent* effects_of(const CEntity& entity) { return dynamic_cast<CFXComponent*>(entity.way(Way::kFX)); }

void CMissileMovement::entered(ScenarioEntities& to) {
    CProjectileMovement::entered(to);
    to.m_in_flight.push_back(this);
    to.m_missiles.push_back(this);
}

void CMissileMovement::left(ScenarioEntities& from) {
    std::erase(from.m_missiles, this);
    std::erase(from.m_in_flight, this);
    CProjectileMovement::left(from);
}

void CMissileMovement::renew() {
    CProjectileMovement::renew();
    m_is_at_full_speed = m_bounces = m_stands_still = false;
    m_flown = 0;
    show_effects(true);
}

void CMissileMovement::show_effects(bool on) {
    if (CFXComponent* const its = effects_of(*entity))
        for (const StringId* const each : {&m_trail_effect, &m_ignition_effect, &m_burst_effect}) its->enable(*each, on, on);
}

void CMissileMovement::color_trail() {
    CFXComponent* const its = effects_of(*entity);
    if (HeldEffect* const trail = its ? its->effect(m_trail_effect) : nullptr; trail && trail->m_marks >> 24 == HeldEffect::kOfParticles >> 24)
        trail->m_object.set_mix_color(0, m_trail_color);   // 0x0057D830
}

void CMissileMovement::set_speed_params(MemoryStream& given) {
    CProjectileMovement::set_speed_params(given);
    if (!given.has_more()) return;
    m_slow = take_number(given), m_slow_until = take_number(given), m_full_from = take_number(given);
}

void CMissileMovement::step(float delta) {
    if (!m_bounces) CProjectileMovement::step(delta);
}

void CMissileMovement::meet(const Vector3& to) {
    if (!entity->is_going && hits(origin, to, false, true) && !m_bounces) game_entities().delete_later(*entity);
}

void CMissileMovement::did_no_harm(const Vector3& at, const Vector3& angles) {
    CProjectileMovement::did_no_harm(at, angles);
    constexpr float kQuarter = 0x1.921fb6p+0f;
    if (!entity->way(Way::kAnimation)) return;
    m_bounces = start_action(*entity, "bounce");
    if (auto* const gun = static_cast<CGun*>(m_gun.get())) gun->sound_of_no_harm(kMissile, at, nullptr);   // FIX (A): the original reads through null without one
    if (!m_bounces) return;
    entity->face({0, entity->place.angles().y < 0 ? -kQuarter : kQuarter, 0});
    show_effects(false);
}

void CMissileMovement::take_step(float delta) {
    if (m_stands_still) return;
    CProjectileMovement::take_step(delta);
    if (m_slow_until > m_flown) {
        m_flown = canonical(m_flown + delta);
        fly_with(m_slow);
        CFXComponent* const its = effects_of(*entity);
        if (!its || m_slow_until > m_flown) return;
        if (HeldEffect* const flame = its->effect(m_burst_effect)) flame->m_object.set_scale({1.1f, 1.1f, 1.1f});
        its->enable(m_ignition_effect, true, false);
    } else if (m_slow_until <= m_flown && !m_is_at_full_speed) {
        m_flown = canonical(m_flown + delta);
        m_is_at_full_speed = m_flown > m_full_from;
        if (m_is_at_full_speed) return fly_with(how_much);
        // The sine of up to 1, not of a quarter turn: it comes to 0.84 of the way, and then it is at full speed at once.
        const float share = canonical(canonical(1.0f / canonical(m_full_from - m_slow_until)) * canonical(m_flown - m_slow_until));
        fly_with(canonical(m_slow + canonical(canonical(how_much - m_slow) * crt::f32_sin(share))));
    }
}

}  // namespace msr::game
