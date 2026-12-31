// The Spider Boost: a Power Bomb that goes off while the Spider Ball holds on makes it fly off, straight away from what it holds on to, until it comes to a wall.
// It hurts whom it hits. docs/movement.md, "The Spider Boost".
#include <algorithm>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/camera/camera_presets.h"
#include "game/collision/find_contact.h"
#include "game/collision/plane.h"
#include "game/collision/space.h"
#include "game/collision/way_tests.h"
#include "game/combat/damage_source.h"
#include "game/combat/hit.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/sound/game_sounds.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/audio_component.h"
#include "game/world/ball_movement.h"
#include "game/world/blocks.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/fx_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"

namespace msr::game {

using crt::canonical;
using plane::whole;

namespace {

const StringId& flight_sound() {
    static const StringId kFile("actors/morphball/spiderballfly_pbomb.wav");
    return kFile;
}

CFXComponent* effects_of(const CEntity& entity) { return dynamic_cast<CFXComponent*>(entity.way(Way::kFX)); }

Vector3 off(const Vector3& from, const Vector3& way, float by) {
    return {canonical(from.x + canonical(way.x * by)), canonical(from.y + canonical(way.y * by)), canonical(from.z + canonical(way.z * by))};
}

float positive(float angle) {
    constexpr float kRound = 0x1.921fb6p+2f;         // 6.283185
    return angle < 0 ? canonical(angle + kRound) : angle;
}

const CircleShape* circle_of(const Collider* of) {
    return of && of->m_shape && of->m_shape->kind() == ShapeKind::kCircle ? static_cast<const CircleShape*>(of->m_shape.get()) : nullptr;
}

Matrix place_of(const Collider& of) { return of.m_shape ? product(of.m_place, of.m_shape->m_place) : of.m_place; }   // @ 0x001FDFD0

// Keeps the contact that comes first on the way, with one shape. vtable 0x006E75F4
class SoonestOfShape : public ShapeListener {
 public:
    uint32_t touched(uint32_t edge, const Contact& contact) override {   // @ 0x006B98B0
        if (m_any && !(canonical(m_contact.m_share - contact.m_share) > 0)) return 0;
        m_any = true;
        m_edge = edge, m_contact = contact;
        return kTouched;
    }

    uint32_t m_edge = kNoEdge;                       // +0x04
    Contact m_contact;                               // +0x08
    bool m_any = false;                              // +0x34
};

}  // namespace

void CMorphBallMovement::begin_boost() {
    if (is_inside_queen() || moves_as != BallWay::kHolds) return;
    move_as(BallWay::kFlies, Looks::kFlashes);
    if (CFXComponent* const effects = effects_of(*entity)) effects->enable(impulse_effect, true, true);
    set_boost_effect(entity->place.place(), m_goes);
}

void CMorphBallMovement::set_out() {
    static const StringId kInFlight("CharacterImpulse");
    m_at_corner = false;
    auto* const colliders = dynamic_cast<CCollisionComponent*>(entity->way(Way::kCollision));
    Collider* const its = colliders ? colliders->find(kInFlight) : usual_collider();
    use_collider(its);
    m_hittable = its;
    if (kept_touch.m_collider) {
        const Vector3& toward = kept_touch.m_contact.m_toward;
        m_goes = one_of_eight({-toward.x, -toward.y, -toward.z});
        m_boost_up = {-m_goes.y, m_goes.x, m_goes.z};
    }
    CPlayerMovement::keep_touch(Touch());
    find_ground_below();
    speed = {0, 0, 0};
    m_way = {1, 0, 0};
    m_way_much = 1;
    ask_to_go(m_way, nullptr, m_way_much);
    m_stick_x = running_speed(), m_stick_y = 0;
    if (!look_at_sound(m_boost_sound)) m_boost_sound = sound_of(*entity, flight_sound(), {.volume = 0.3f, .near = 500, .far = 5000, .pitch = 0.1f, .fade_in = 1, .loops = true});
}

void CMorphBallMovement::end_flight() {
    if (CFXComponent* const effects = effects_of(*entity)) effects->enable(impulse_effect, false, false);
    end_sound_of(*entity, flight_sound(), 0);
    m_boost_sound = 0;
}

void CMorphBallMovement::set_boost_effect(const Vector3& at, const Vector3& goes) const {
    CFXComponent* const effects = effects_of(*entity);
    HeldEffect* const its = effects ? effects->effect(impulse_effect) : nullptr;
    if (!its) return;
    its->set_place(at);
    its->set_angles({0, 0, positive(turn_to(goes))});
}

void CMorphBallMovement::show_flight(float delta) {
    set_boost_effect(entity->place.place(), m_goes);
    if (const auto* const heard = look_at_sound(m_boost_sound)) set_sound_pitch(m_boost_sound, std::clamp(canonical(heard->pitch + delta), 0.1f, 1.5f));
}

bool CMorphBallMovement::hits_in_flight(const Touch& touch, MoveState& state) {
    const Collider* const met = touch.m_collider.get();
    if (met && (met->m_layers & kCharacterFrozen)) {
        auto* const life = met->m_part && met->m_part->entity ? dynamic_cast<CLifeComponent*>(met->m_part->entity->way(Way::kLife)) : nullptr;
        if (!life) return false;
        Hit hit;
        hit.m_damage = CTunablePlayerLifeComponent::s_tunable.morph_impulse_default_damage;
        hit.m_touched = touch.m_collider.get();
        const Vector3& toward = touch.m_contact.m_toward;
        hit.m_contact.m_at = touch.m_contact.m_at, hit.m_contact.m_toward = {-toward.x, -toward.y, -toward.z};
        hit.m_contact.m_says = Contact::kAt | Contact::kToward;
        hit.m_kinds = kSpiderImpulse, hit.m_strength = 2;
        if (life->hit(hit) != HitResult::kHurt) return false;
        state.m_ground = Touch();                    // it goes on
        return true;
    }
    const Vector3 &at = touch.m_contact.m_at, from = entity->place.place();
    const Vector3 toward{canonical(at.x - from.x), canonical(at.y - from.y), canonical(at.z - from.z)};
    Block* const block = find_block(touch, &toward);
    if (!block || block->m_kind != BlockKind::kWeight || whole(touch.m_contact.m_toward.y) > 0x34000000 || whole(g_time_speed) < whole(1.0f)) return false;
    g_level_blocks->stand_on(*block);
    return true;
}

void CMorphBallMovement::end_at_wall(MoveState& state) {
    static const StringId kHits("actors/samus/impact_hard_02.wav");
    const Touch& on = state.m_ground;
    if (gives_way(on)) return;
    stop_flight(on, state.m_place);
    state.m_speed = state.m_way_speed = {0, 0, 0};
    m_lost_it = moves_as != BallWay::kRolls && on.m_surface == 3;
    show_impact(on, positive(turn_to(on.m_contact.m_normal)), 1);
    end_sound(*entity, m_boost_sound, 0);
    shake_camera(impulse_shake, on.m_contact.m_normal);
    sound_of(*entity, kHits, {.volume = 0.6f, .near = 500, .far = 5000, .pitch = 0.8f});
}

// What it touched last may not be what it comes to first on its way.
void CMorphBallMovement::stop_flight(const Touch& on, Vector3& place) {
    constexpr float kNothing = 0x1.0624dep-10f, kNear = 900;   // 0.001; squared
    move_as(m_holds_on ? BallWay::kHolds : BallWay::kRolls, Looks::kFlashes);
    const CircleShape* const its = circle_of(usual_collider());
    if (!its) return;
    Touch first = on;
    const Vector2 way = plane::xy(speed);
    const Collider *const met = on.m_collider.get(), *const own = collider();
    if (met && met->m_shape && own && own->m_shape && !(plane::near(way.x, 0, kNothing) && plane::near(way.y, 0, kNothing))) {   // FIX (A): what isn't there any more
        SoonestOfShape found;
        if (test_way(*own->m_shape, place_of(*own), *met->m_shape, place_of(*met), way, &found) & kTouched) {
            const Vector3 &there = found.m_contact.m_at, &here = on.m_contact.m_at;
            const float x = here.x - there.x, y = here.y - there.y, z = here.z - there.z;
            if (canonical(canonical(x * x + y * y) + z * z) < kNear) first.m_edge = found.m_edge, first.m_contact = found.m_contact, first.m_surface = 1;
        }
    }
    place = off(first.m_contact.m_at, first.m_contact.m_toward, -its->m_radius);
    keep_touch(first);
    make_room(place);
    if (!kept_touch.m_collider) return;
    hold(kept_touch);
    m_meets = kept_touch;
}

// Something else is in its way where it would lie: then it lies on that.
void CMorphBallMovement::make_room(Vector3& place) {
    const auto touched = [&] {
        FarthestTouch found(ground.m_contact.m_at);
        find_in_its_way(place, found);
        return found.m_touch;
    };
    const Touch found = touched();
    const CircleShape* const its = circle_of(usual_collider());
    if (!found.m_collider || !its) return;
    keep_touch(found);
    place = off(found.m_contact.m_at, found.m_contact.m_normal, its->m_radius);
    if (touched().m_collider) place = off(found.m_contact.m_at, found.m_contact.m_toward, -its->m_radius);
}

// Within 60 of a wall it stops there first.
void CMorphBallMovement::stop_flight_when_hit() {
    constexpr float kNear = 60;
    Vector3 place = entity->place.place();
    Vector2 way = plane::xy(speed);
    const float length = canonical(std::sqrt(canonical(way.x * way.x + way.y * way.y)));
    if (length != 0) way = {canonical(way.x / length), canonical(way.y / length)};
    way = plane::times(way, kNear);
    const Collider* const its = m_by_action ? m_by_action : m_usual;
    SoonestTouch first;
    if (!g_level_shapes || !its || !its->m_shape || !g_level_shapes->m_space.test_way(stopping, *its->m_shape, place_and_scale(place, {1, 1, 1}), way, &first)) return;
    stop_flight(first.m_touch, place);
    entity->place.put_at(place);
}

}  // namespace msr::game
