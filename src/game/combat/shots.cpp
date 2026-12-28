#include "game/combat/shots.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <iterator>
#include <string>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/collider.h"
#include "game/collision/find_contact.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/combat/added_speed.h"
#include "game/combat/damage_source.h"
#include "game/combat/guns.h"
#include "game/graphics/scene.h"
#include "game/graphics/screen_point.h"
#include "game/reflection/class.h"
#include "game/tunables/ability_tunables.h"
#include "game/tunables/weapon_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/actor_class_parts.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "game/world/item_life.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/movement.h"

namespace msr::game {

using crt::canonical;

Shots g_shots;

namespace {

constexpr uint16_t kLayers[] = {kGeneric, kGeneric, 0, 0, 0};   // by beam, at 0x00758518

int32_t bits(float x) { return std::bit_cast<int32_t>(x); }
Vector2 flat(const Vector3& v) { return {v.x, v.y}; }
Line line(const Vector2& from, const Vector2& to) { return {from, to, {canonical(to.x - from.x), canonical(to.y - from.y)}}; }
CMovementComponent* movement(const CEntity* of) { return of ? static_cast<CMovementComponent*>(of->way(Way::kMovement)) : nullptr; }

// Whether the place 200 behind it is on the screen. @ 0x005DECBC
bool tail_is_on_screen(const Shot& shot) {
    constexpr float kTail = 200.0f;
    const Vector3 &at = shot.m_at, &along = shot.m_direction;
    ScreenPoint on;
    if (!find_on_screen({canonical(at.x - along.x * kTail), canonical(at.y - along.y * kTail), canonical(at.z - along.z * kTail)}, kPassWorld, on))
        return false;                                // FIX (A): the original takes what the memory held
    return on.x >= 0 && on.x <= 400 && on.y >= 0 && on.y <= 240;
}

}  // namespace

float room_behind(const CEntity* shooter, bool& looks) {
    const CTunableGun& numbers = CTunableGun::s_tunable;
    looks = true;
    if (shooter) {
        if (action_has(*shooter, "Gun Check Back Hang Distance")) return numbers.check_back_hang_distance;
        if (action_has(*shooter, "Gun Check Back Analog Distance")) return numbers.check_back_analog_distance;
        if (action_has(*shooter, "Gun Check Back Analog Fall Distance")) return numbers.check_back_analog_fall_distance;
    }
    looks = false;
    return numbers.check_back_default_distance;
}

Passes passes_through(const CEntity& whom, uint32_t kinds, const Collider* touched) {
    static const StringId kGrapplePoint("GRAPPLEPOINT"), kItsClass("CGrapplePointComponent");
    if (const CLifeComponent* const its = life_of(whom)) return its->lets_through(kinds, touched);
    const CComponent* const point = whom.part(kGrapplePoint);
    return point && is_of(*point, kItsClass) && kinds & (kWaveBeam | kSpazerBeam | kPlasmaBeam) ? Passes::kUnmet : Passes::kNo;
}

Contact wall_hit(const Touch& touch, const CEntity* shooter) {
    constexpr int32_t kSteep = 0x3F333333;           // 0.7
    Vector3 at = touch.m_contact.m_at;
    const Vector3& normal = touch.m_contact.m_normal;
    if (bits(std::fabs(normal.x * 0.0f + normal.y + normal.z * 0.0f)) > kSteep)
        if (const CMovementComponent* const its = movement(shooter))
            at = {canonical(at.x + its->real_speed.x * 0.1f), canonical(at.y + 0.0f), canonical(at.z + its->real_speed.z * 0.1f)};
    return {at, normal, {0, 0, 0}, 0, Contact::kAt | Contact::kToward};
}

namespace {

// What three shots at once do to that creature, by a tunable number with its name; 1 for one without. @ 0x00328900
float boost_factor(const StringId& who) {
    CTunableAbilityEnergyWave& numbers = CTunableAbilityEnergyWave::s_tunable;
    const Field* const its = who.empty() ? nullptr : numbers.get_class()->field(StringId((std::string("fWeaponBoostDamageMult_") + who.c_str()).c_str()));
    return its ? std::get<float>(its->get(numbers)) : 1.0f;
}

bool is_metroid(const StringId& who) {
    static const StringId kAll[] = {StringId("alpha"), StringId("alphaevolved"), StringId("alphanewborn"), StringId("gamma"), StringId("gammaevolved"), StringId("zeta"),
                                    StringId("zetaevolved"), StringId("omega"), StringId("omegaevolved"), StringId("queen"), StringId("metroid")};
    return std::find(std::begin(kAll), std::end(kAll), who) != std::end(kAll);
}

}  // namespace

void Shot::begin(const FireKind& how, CGun* gun, CEntity* shooter, bool m_b9) {
    m_gun = ObjectRef(gun);
    m_shooter = EntityHandle(shooter);
    m_shooter_was_at = shooter ? shooter->place.place() : Vector3{0, 0, 0};
    mB9 = m_b9;
    if (how.m_charged) m_bits |= kCharged;
    if (how.m5) m_bits |= kBit8;
    if (how.m_kind == FireKind::kThree) m_bits |= kThreeAtOnce;
    m_met.clear();
    m_look = how.m_kind == FireKind::kThree ? 2 : how.m_charged;
    m_speed = {canonical(m_direction.x * m_quickness), canonical(m_direction.y * m_quickness), canonical(m_direction.z * m_quickness)};
    m_seconds = 0;
    m_angle = crt::f32_atan2(m_direction.y, m_direction.x);
    if (m_angle < 0) m_angle += 0x1.921fb6p+2f;
    m_turn = turn_about_z(m_angle);
    m_kept = 0;
    m_hit_blocks.clear();
}

bool Shot::is_far_away() const {
    constexpr int32_t kFarthest = 0x49EF4200;        // 1400 squared
    const CEntity* const shooter = m_shooter.get();
    if (!shooter) return true;
    const Vector3 from = shooter->place.place();
    const float x = m_at.x - from.x, y = m_at.y - from.y, z = m_at.z - from.z;
    return bits(canonical(x * x + y * y + z * z)) > kFarthest;
}

void Shot::step(float delta) {
    if (is_far_away() && !tail_is_on_screen(*this)) {
        m_flies = false;
        return;
    }
    mB9 = false;
    grow_added_speed(m_added_speed, m_shooter.get(), m_shooter_was_at, m_direction, delta);
    Vector3 to{canonical(m_at.x + m_speed.x * delta), canonical(m_at.y + m_speed.y * delta), canonical(m_at.z + m_speed.z * delta)};
    if (m_seconds != 0) {
        const Vector3& more = m_added_speed;
        to = {canonical(to.x + more.x * delta), canonical(to.y + more.y * delta), canonical(to.z + more.z * delta)};
    }
    if (hits(m_at, to)) m_flies = false;
    else m_at = to;
    m_seconds = canonical(m_seconds + delta);
}

bool Shot::hits(const Vector3& from, const Vector3& to) {
    constexpr int32_t kAcross = 0x3F666666, kHalf = 0x3F000000;            // 0.9 and 0.5
    if (!g_level_shapes) return false;
    Vector2 along{canonical(to.x - from.x), canonical(to.y - from.y)};
    const Vector2 way = along;
    if (const float length = std::sqrt(along.x * along.x + along.y * along.y); length != 0) {
        const float part = 1.0f / length;
        along = {canonical(along.x * part), canonical(along.y * part)};
    }
    NearestTouches all({from.x, from.y, canonical((from.z + to.z) * 0.5f)});
    const Line looked_along = line(flat(from), {canonical(to.x + way.x), canonical(to.y + way.y)});
    if (!g_level_shapes->m_space.test_line(kLayers[static_cast<size_t>(m_beam)] | kHittableEnemyNoAutoaim | kHittableProp | kHittableEnemy, looked_along, &all)) return false;
    for (uint32_t i = 0; i < all.m_count; ++i) {
        Touch touch = all.m_touches[i];
        const Collider* const its = touch.m_collider.get();
        if (!its) continue;                          // FIX (A): the original reads through null
        if (its->m_shape && its->m_shape->kind() == ShapeKind::kPolygons) touch.m_contact.m_at.z = from.z;
        switch (its->m_whose) {
            case Whose::kNobodys: break;
            case Whose::kEntitys: {
                const CCharClassComponent* const settings = its->m_part->settings;   // with +0x45 it counts only up to where the shot goes now
                if (settings && is_a(*settings, &CCharClassCollisionComponent::s_class) && static_cast<const CCharClassCollisionComponent&>(*settings).m45 &&
                    bits(touch.m_contact.m_share) >= kHalf)
                    break;
                if (!hit_entity(touch, *its->m_part->entity)) break;
                m_at = m_hit.m_at;
                return true;
            }
            case Whose::kBlocks:
                if (hit_blocks(touch)) return true;
                break;
            case Whose::kLevels:
                if (movement(m_shooter.get()) && bits(canonical(along.x * touch.m_contact.m_normal.x + along.y * touch.m_contact.m_normal.y)) > kAcross) break;
                hit_wall(touch);
                tell_gun_of_wall(touch);
                return true;
        }
    }
    return false;
}

bool Shot::hit_wall(const Touch& touch) {
    m_hit_edge = ShapeListener::kNoEdge;
    m_hit = wall_hit(touch, m_shooter.get());
    m_at = m_hit.m_at;
    show_hit(true, crt::f32_atan2(m_hit.m_toward.y, m_hit.m_toward.x));
    return true;
}

// Of the beams only the undefined kind and the power beam's break.
bool Shot::hit_blocks(const Touch& touch) {
    constexpr uint32_t kBreaks = 1u << uint32_t(BlockKind::kUndefined) | 1u << uint32_t(BlockKind::kPowerBeam);
    if (g_block_rules.m_hits_are_locked) {           // FIX (A): the original goes by whatever its stack held whether the gun hears of it
        tell_gun_of_wall(touch);
        return true;
    }
    Block* const block = find_block(touch);          // 0x005B4B04
    if (!block) {
        hit_wall(touch);
        tell_gun_of_wall(touch);
        return true;
    }
    const std::pair which{block->m_group->m_id, uint32_t(block - block->m_group->m_blocks.data())};
    if (std::find(m_hit_blocks.begin(), m_hit_blocks.end(), which) != m_hit_blocks.end()) return !m_goes_through_blocks;   // 0x00548528
    if (hit_block(*block, kBreaks, m_bits) == BlockHit::kHeld) {
        m_hit_blocks.push_back(which);               // 0x00548410
        if (!m_goes_through_blocks) hit_wall(touch);
    }
    tell_gun_of_wall(touch);
    return !m_goes_through_blocks;
}

// Whom it met before it flies through. Left out: that each billboard of a swarm counts by itself (0x005B4FA0).
bool Shot::hit_entity(const Touch& touch, CEntity& whom) {
    for (const EntityHandle& met : m_met)
        if (met.get() == &whom) return false;        // FIX (A): of one without a life part the original reads its answer through null
    const Passes passes = passes_through(whom, m_bits, touch.m_collider.get());
    if (passes == Passes::kUnmet) return false;
    m_met.push_back(EntityHandle(&whom));
    m_hit_edge = ShapeListener::kNoEdge;
    m_hit = {touch.m_contact.m_at, m_direction, touch.m_contact.m_normal, 0, Contact::kAt | Contact::kNormal | Contact::kToward};
    m_touched = touch.m_collider;
    const HitResult result = hurt(whom);
    show_hit_on(whom, result);
    return result != HitResult::kFliesOn && passes == Passes::kNo;
}

// The factors stay in the shot: one that flies on hurts the next by them once more, as in the original.
HitResult Shot::hurt(CEntity& whom) {
    static const StringId kNobody("None");
    CLifeComponent* const life = life_of(whom);
    if (!life || life->is_dead() || whom.is_going)
        return whom.actor_class && whom.actor_class->name == kNobody && !(kLayers[static_cast<size_t>(m_beam)] & kGeneric) ? HitResult::kFliesOn : HitResult::kNothing;
    if (const auto* const item = is_a(*life, &CItemLifeComponent::s_class) ? static_cast<const CItemLifeComponent*>(life) : nullptr; item && !(m_bits & item->m_open_to))
        return item->lets_all_by() ? HitResult::kFliesOn : HitResult::kNoHarm;
    const StringId& who = whom.actor_class->name;
    if (m_bits & kThreeAtOnce) m_damage = canonical(boost_factor(who) * m_damage);
    else if (m_bits & kCharged) m_damage = canonical(m_damage * m_charged_factor);
    if (is_metroid(who)) m_damage = canonical(m_damage * m_metroid_factor);
    Hit hit;
    hit.m_damage = m_damage;
    hit.m_by = m_shooter.get();
    hit.m_touched = m_touched.get();
    hit.m_edge = m_hit_edge;
    hit.m_contact = m_hit;
    hit.m_kinds = m_bits;
    hit.m6C = m14;
    hit.m70 = m18;
    const HitResult result = life->hit(hit);
    m_hit_edge = hit.m_edge;
    m_hit = hit.m_contact;
    return result;
}

void Shot::show_hit(bool hurts, float angle) const {
    const uint8_t look = !hurts ? ShotHits::kNoHarm : m_look == ShotHits::kCharged || m_look == ShotHits::kOneOfThree ? m_look : uint8_t(ShotHits::kPlain);
    g_shots.m_hits.begin(m_beam, look, m_hit.m_at, {0, 0, angle});
}

void Shot::show_hit_on(const CEntity& whom, HitResult result) const {
    const CLifeComponent* const life = life_of(whom);
    if ((whom.way(Way::kAI) && life && life->is_dead()) || result == HitResult::kFliesOn) return;
    float angle = canonical(crt::f32_atan2(m_direction.y, m_direction.x) + 0x1.921fb6p+0f);
    if (angle < 0) angle = canonical(angle + 0x1.921fb6p+2f);
    show_hit(result != HitResult::kNoHarm && result != HitResult::kCannotBeHurt && result != HitResult::kOpensLater, angle);
    auto* const gun = static_cast<CGun*>(m_gun.get());
    if (!gun) return;
    if (result == HitResult::kHurt) gun->sound_of_hurt(m_bits, m_at, &whom);
    else if (result == HitResult::kNoHarm) gun->sound_of_no_harm(m_bits, m_at, &whom);
    else if (result == HitResult::kCannotBeHurt) gun->sound_of_nothing(m_bits, m_at, &whom);
}

void Shot::tell_gun_of_wall(const Touch& touch) const {
    if (auto* const gun = static_cast<CGun*>(m_gun.get())) gun->sound_of_wall(m_bits, touch.m_contact.m_at);
}

bool leave_gun(Shot& shot, const CEntity* shooter, const Vector3& muzzle, const Vector3& direction, bool looks_behind) {
    bool looks = false;
    const float room = room_behind(shooter, looks);
    Vector3 from{canonical(muzzle.x - direction.x * room), canonical(muzzle.y - direction.y * room), canonical(muzzle.z - direction.z * room)};
    if (looks && looks_behind && g_level_shapes) {
        NearestTouch wall({muzzle.x, muzzle.y, 0});
        if (g_level_shapes->m_space.test_line(kGeneric | kHittableProp, line(flat(muzzle), flat(from)), &wall)) {
            const Vector3& at = wall.m_touch.m_contact.m_at;
            from = {canonical(at.x - direction.x), canonical(at.y - direction.y), canonical(at.z - direction.z)};
        }
    }
    return shot.hits(from, muzzle);
}

Shot* Shots::take(Beam beam) {
    for (Shot& shot : m_shots) {
        if (shot.m_flies) continue;
        shot.m_beam = beam;
        shot.m_flies = true;
        return &shot;
    }
    return nullptr;
}

void Shots::step(float delta) {
    for (Shot& shot : m_shots) {
        if (shot.m_flies) shot.step(delta);
        if (shot.m_flies) m_pictures.add(shot);
    }
    m_pictures.show();
    m_hits.step(delta);
}

void Shots::start() {
    m_hits.draw_chances();
    m_pictures.start();
    m_hits.start();
}

void Shots::end() {
    m_pictures.end();
    m_hits.end();
}

void Shots::end_all() {
    for (Shot& shot : m_shots) shot.m_flies = false;
}

}  // namespace msr::game
