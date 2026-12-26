#include "game/world/projectile_movement.h"

#include <string>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/base/memory_stream.h"
#include "game/collision/collider.h"
#include "game/combat/added_speed.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene.h"
#include "game/graphics/screen_point.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "game/world/entity_lists.h"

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

// Left out: the damage of a name in the table of 0x003D2264, and what of the settings no Hit here keeps.
void CWeaponMovement::take_settings(CCharClassComponent* given, bool its_own) {
    CMovementComponent::take_settings(given, its_own);
    if (const auto* const its = given && is_a(*given, &CCharClassWeaponMovement::s_class) ? static_cast<const CCharClassWeaponMovement*>(given) : nullptr) {
        if (its->m_damage_name.c_str()[0]) log_once(std::string("A weapon's damage by its name isn't ported: ") + its->m_damage_name.c_str());
        m_usual_hit.m_kinds = its->m_kinds;          // FIX (A): without settings of that class the original reads what the memory holds
    }
    m_hit = m_usual_hit;
}

void CWeaponMovement::start() {
    m_hit.m_by = m_usual_hit.m_by = entity;
    CMovementComponent::start();
}

void CWeaponMovement::renew() {
    m_shooter = {};
    m_added_speed = {0, 0, 0};
    m_hit = m_usual_hit;
}

void CWeaponMovement::set_shooter(CEntity* shooter) { m_shooter = EntityHandle(shooter); }

void CWeaponMovement::set_speed_params(MemoryStream& given) {
    given.move_to(0);
    how_much = take_number(given);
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
    remember_place();
    if (m_follows_shooter) grow_added_speed(m_added_speed, m_shooter.get(), m_shooter_was_at, way, delta);
    Vector3 to = origin;
    go_on(delta, to);
    if (action_has(*entity, kStays)) return;         // what it met may have started another
    entity->place.put_at(to);
    entity->was_placed = true;
    if (!m_faces_way) return;
    entity->place.take_angles(flying_angles());
    entity->was_turned = true;
}

void CProjectileMovement::remember_place() {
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

bool stands_on_screen(const CEntity& entity) {
    const CComponent* const model = entity.way(Way::kModelUpdater);
    if (model && model->is_out_of_view()) return false;
    ScreenPoint on;
    if (!find_on_screen(entity.place.place(), kPassWorld, on)) return false;   // FIX (A): the original takes what the memory held
    return on.x >= 0 && on.x <= 400 && on.y >= 0 && on.y <= 240;
}

constinit CClass CMissileMovement::s_class = a_class<CMissileMovement, CProjectileMovement>("CMissileMovement");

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
}

void CMissileMovement::start() {
    m_flown = 0;
    m_is_at_full_speed = m_has_ended = false;
    CProjectileMovement::start();
}

void CMissileMovement::renew() {
    CProjectileMovement::renew();
    m_is_at_full_speed = m_has_ended = m_stands_still = false;
    m_flown = 0;
}

void CMissileMovement::set_speed_params(MemoryStream& given) {
    CProjectileMovement::set_speed_params(given);
    if (!given.has_more()) return;
    m_slow = take_number(given), m_slow_until = take_number(given), m_full_from = take_number(given);
}

void CMissileMovement::step(float delta) {
    if (!m_has_ended) CProjectileMovement::step(delta);
}

void CMissileMovement::take_step(float delta) {
    if (m_stands_still) return;
    CProjectileMovement::take_step(delta);
    if (m_slow_until > m_flown) {
        m_flown = canonical(m_flown + delta);
        fly_with(m_slow);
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
