#include "game/world/samus_movement.h"

#include <bit>
#include <cmath>
#include <span>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/edges.h"
#include "game/collision/find_contact.h"
#include "game/engine/game_clock.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/actor_class.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/level_shapes.h"

namespace msr::game {

using crt::canonical;
using plane::near;
using plane::whole;
using plane::xy;

namespace {

constexpr float kHerGravity = 3700.0f;               // from 0x005AA000, unless an action says otherwise
constexpr float kFlattest = -0.3f;                   // from 0x002C7530, 0x002C981C, 0x002CB2E4
constexpr int32_t kHardly = 0x34000000;              // 1.2e-7
constexpr int32_t kStraight = 0x3F7FFFFE;            // nearly 1

float dot(const Vector3& a, const Vector3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vector3 plus(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
Vector3 times(const Vector3& a, float by) { return {canonical(a.x * by), canonical(a.y * by), canonical(a.z * by)}; }
void lose(Vector3& speed, const Vector3& toward, float into) { speed = plus(speed, times(toward, -into)); }
Matrix at_place(const Vector3& place) { return place_and_scale(place, {1, 1, 1}); }   // @ 0x001D0108
float sign(float of) { return static_cast<float>((of > 0) - (of < 0)); }

// The whole speed gets smaller until no more than `most` of it goes along that direction; none is left if it goes against it. @ 0x00544D9C
Vector3 within(float most, const Vector3& speed, Vector3 along) {
    if (most < 0) most = -most, along = {-along.x, -along.y, -along.z};
    const float goes = canonical(dot(speed, along));
    if (near(goes, 0, 0x1.0624dep-10f)) return speed;
    const float may = goes > 0 ? (crt::lt_or_nan(goes, most) ? goes : most) : 0;
    return times(speed, canonical(may / goes));
}

// What is met at the thing's box, at its right or left end or at its upper or lower one, whichever the direction says: how far that is from the end.
float from_end(const Vector2& direction, const Vector2& middle, const Vector2& half, const Vector2& at) {
    if (whole(direction.x) >= kStraight) return canonical(at.x - canonical(middle.x - half.x));
    if (plane::whole_less(direction.x) >= kStraight) return canonical(canonical(middle.x + half.x) - at.x);
    if (whole(direction.y) >= kStraight) return canonical(at.y - canonical(middle.y - half.y));
    if (plane::whole_less(direction.y) >= kStraight) return canonical(canonical(middle.y + half.y) - at.y);
    return 0x1.fffffep127f;                          // neither
}

// Something level or upright is met within half a unit of the end of the thing's box, or past it. @ 0x002DEE30
bool is_at_end(const Touch& touch, const Vector2& middle, const Vector2& half) {
    const Vector3 &normal = touch.m_contact.m_normal, &at = touch.m_contact.m_at;
    const auto close = [](float middle_of, float half_of, float place) {
        return middle_of + half_of - place < 0.5f || place - (middle_of - half_of) < 0.5f;
    };
    if (whole(std::abs(normal.y)) >= kStraight) return close(middle.x, half.x, at.x);
    return whole(std::abs(normal.x)) >= kStraight && close(middle.y, half.y, at.y);
}

}  // namespace

constinit CClass CSamusMovement::s_class = a_class<CSamusMovement, CPlayerMovement>("CSamusMovement");

// @ 0x002C7580, 0x002C7790
void CSamusMovement::declare(Declare<CSamusMovement>& d) {
    using C = CSamusMovement;
    d.read_only<&C::is_ball>("m_bIsMorphBall");
    d.read_only<&C::is_samus>("m_bIsSamus");
    d.field<&C::running_jump_x>("m_fRunningImpulseX", 600.0f);
    d.field<&C::jump_y>("m_fImpulseY", 1720.0f);
    d.field<&C::high_jump_y>("m_fHighJumpBootImpulseY", 2107.0f);
    d.field<&C::fastest_down>("m_fMinImpulseY", -1800.0f);
    d.field<&C::fastest_up>("m_fMaxImpulseY", 2085.0f);
    d.field<&C::air_brake>("m_fChangeDirectionOnAirBrakeFactor", 0.5f);
    d.field<&C::late_jump>("m_fTimeOnAirAllowingJump", 0.1f);
    d.field<&C::usual_rise>("m_fNoJumpingDefaultGravityFactor", 2.5f);
    d.field<&C::aim_up_delay>("m_fTimeToAimUpAfterRaise", 0.33f);
    d.field<&C::hang_climb_delay>("m_fTimeToHangClimb", 0.3f);
    d.field<&C::running_fall_x>("m_fRunningFallInitImpulse", 550.0f);
    d.field<&C::spin_abort>("m_fTimeToAbortSpinJump", 0.1f);
    d.field<&C::space_jump_delay>("m_fMinTimeToSpaceJump", 0.4f);
    d.field<&C::spin_x>("m_fSpinJumpVelocityX", 600.0f);
    d.field<&C::air_run_x>("m_fAirRunningVelocityX", 400.0f);
    d.field<&C::air_walk_x>("m_fAirWalkingVelocityX", 300.0f);
    d.function<&C::let_go_of_grapple>("ForceDetachGrapple");
    d.field<&C::oil_effect>("m_sFallOilFX", "actors/characters/morphball/fx/oilimpact.bcptl");
}

CSamusMovement::CSamusMovement() { stopping = 0x009, stopping_too = 0x249, m1C8 = 0x209; }

void CSamusMovement::start() {
    CPlayerMovement::start();
    rise = usual_rise;
    other_rise_seconds = -1;
}

void CSamusMovement::take_step(float delta) {
    CPlayerMovement::take_step(delta);
    if (!g_level_shapes) return;
    farthest = canonical(entity->mC0 / g_clock->m_delta);
    if (!is_enabled || !entity->on || !entity->in_play()) return;
    // The original counts it here (0x002C5A64), and in the function too, so it lasts half as long.
    if (float& left = through_creatures_seconds; left > 0) left = canonical(left - delta), left = left > 0 ? left : 0;
    find_rise(delta);
    count_through_creatures(delta);
    slip_off();

    StepFrame frame;
    frame.seconds = delta;
    frame.from = frame.to = entity->place;
    origin = frame.from.place();
    origin_angles = frame.from.angles();
    add_her_gravity(along_floor(in_air, kept_touch));
    slow_in_air(delta);
    speed.y = !(fastest_down < speed.y) ? fastest_down : !(speed.y < fastest_up) ? fastest_up : speed.y;
    frame.go(entity->actor_class->scale, speed, added);
    if (!goes_through_all() && !action_has(*entity, "Hang")) move_through_level(frame);   // the two are vtable +0x80, 0x002C5DC4
    find_ground_height(frame);
    frame.put(*entity);
    find_real_speed(delta);
    slip_off();
    end_fall();
}

void CSamusMovement::find_rise(float delta) {
    const auto toward = [this](float to, float by) {
        const bool up = rise < to;
        rise = canonical(up ? rise + by : rise - by);
        if (up ? to < rise : to > rise) rise = to;
    };
    if (other_rise_seconds > 0) {
        if (to_other_rise < 0) rise = other_rise;
        else toward(other_rise, canonical(to_other_rise * delta));
        other_rise_seconds = canonical(other_rise_seconds - delta);
    } else if (!near(rise, usual_rise, 0x1.4f8b58p-17f)) {   // 1e-5
        if (to_usual_rise < 0) rise = usual_rise, other_rise_seconds = -1;
        else toward(usual_rise, canonical(to_usual_rise * delta));
    }
}

// Left out: what the action says of it with "Tweak Gravity", and that it doesn't count twice while the jump is held (+0x2C3).
void CSamusMovement::add_her_gravity(const Vector3& along) {
    if (is_flying() || action_has(*entity, "Hang")) return;
    if (!falls()) {
        speed.y = 0;
        return;
    }
    const float pull = speed.y > 0 ? canonical(rise * kHerGravity) : kHerGravity;
    Vector3 down = times(kDown, pull);
    if (on_ground) lose(down, along, canonical(dot(along, down)));   // so she doesn't slide down a slope
    added = plus(added, down);
}

// Without a way asked for. Left out: what the actions say of it, "Tweak Air Friction" among them.
void CSamusMovement::slow_in_air(float delta) {
    if (!in_air || !near(how_much, 0, 0x1.4f8b58p-17f)) return;   // 1e-5
    const float fast = std::abs(speed.x);
    if (whole(fast) <= kHardly) return;
    const float lost = canonical(delta * 10.0f), share = lost >= 1.0f ? 1.0f : lost;
    speed.x = canonical(sign(speed.x) * canonical(canonical(1.0f - share) * fast));
}

void CSamusMovement::move_through_level(StepFrame& frame) {
    MoveOptions options;
    options.m_rounds = 2;
    options.m_leaves_ground = true;
    options.m0C = 2;
    options.m_thing = collider();
    if (!options.m_thing) return;                    // FIX (A): the original reads through null
    options.m_layers = options.m_pushing = goes_through_creatures() ? stopping : stopping_too;
    options.m_pushing_last = stopping;
    Motion motion;
    motion.m_seconds = frame.seconds;
    motion.m_place = frame.from.place();
    motion.m_more_speed = more_speed, motion.m_speed = speed, motion.m_added = added;
    motion.m40 = frame.m60, motion.m_carried = frame.carried;
    motion.m_flattest = kFlattest;
    MoveState state;
    const Moved moved = move(options, motion, &state, this);
    frame.to.put_at(moved.m_place);
    speed = moved.m_speed, added = moved.m_added;
    if (!on_ground) find_crushing(state);
}

// Left out: the ground far below, looked for while she flies.
void CSamusMovement::find_ground_height(StepFrame& frame) {
    const Collider* const its = ground.m_collider.get();
    if (!its || !its->m_shape) return;
    Vector3 place = frame.to.place();
    if (its->m_shape->kind() != ShapeKind::kPolygons) {
        place.z = ground.m_contact.m_at.z;
    } else {
        const auto& polygons = static_cast<const PolygonsShape&>(*its->m_shape).m_polygons;
        if (const uint32_t number = ground.m_edge >> 16 & 0x7FFF; number < polygons.size())
            place.z = canonical(polygons.begin()[number].m18 + product(its->m_place, its->m_shape->m_place).rows[2][3]);
    }
    last_ground_height = place.z;
    frame.to.put_at(place);
}

// Left out: that she falls on as fast as she ran, by the names of the actions "run" and "relax".
void CSamusMovement::slip_off() {
    if (!(m1B4 > 0) && (!was_on_ground || on_ground)) return;
    if (!is_over_gap() || action_has(*entity, "Hang")) return;
    constexpr float kSeconds = 0.6f, kFastest = -300.0f;
    if (!(m1B4 > 0)) m220 = m1B4 = kSeconds;
    speed.x = canonical(sign(way.x) * 50.0f);
    speed.y = speed.y >= kFastest ? kFastest : speed.y;
    if (on_ground) on_ground = false, ground_changed();
    leave_ground();
    seconds_in_air = canonical(late_jump + 0x1p-23f);   // too late for a jump
}

// She has just left the ground, and as far off as she is wide there is more of it, at the same height, on which she could stand.
bool CSamusMovement::is_over_gap() {
    if (!ground.m_collider || whole(seconds_in_air) > whole(0.1f) || on_ground) return false;
    Collider* const usual = usual_collider();
    if (!usual || !usual->m_shape) return false;
    const Vector2 way{canonical(real_speed.x * 0.25f), canonical(canonical(real_speed.y + -10.0f) * 0.25f)};
    const float squared = plane::dot(way, way);
    if (whole(squared) <= kHardly) return false;
    const float by = canonical(1.0f / std::sqrt(squared)), across = canonical(way.x * by);
    const Vector2 back = plane::times({across, canonical(way.y * by)}, 15.0f);
    const Vector3 at = entity->place.place();
    ShortTouchList touches;
    Space& space = g_level_shapes->m_space;
    if (!space.test_way(stopping_too, *usual->m_shape, at_place({canonical(at.x - back.x), canonical(at.y - back.y), at.z}), plane::plus(way, back), &touches)) return false;
    for (const Touch& each : std::span(touches.m_touches.data(), touches.m_count)) {
        const Vector3 &there = each.m_contact.m_at, &here = ground.m_contact.m_at;
        if (std::bit_cast<uint32_t>(canonical(each.m_contact.m_normal.y)) >= 0xB4000000) continue;   // it faces down
        const float x = std::abs(canonical(here.x - there.x)), y = std::abs(canonical(here.y - there.y));
        if (whole(x) <= whole(60.0f) || whole(x) >= whole(140.0f) || whole(y) >= whole(5.0f)) continue;
        const Bounds3 box = usual->m_shape->box(usual->m_shape->m_place);
        const float half = canonical(5.0f + canonical(canonical(box.most.x - box.least.x) * 0.5f));
        const Vector3 stands{canonical(there.x + canonical((across < 0 ? 1.0f : -1.0f) * half)), there.y, there.z};
        if (!space.test_shape(stopping_too, *usual->m_shape, at_place(stands), nullptr)) return true;
    }
    return false;
}

bool CSamusMovement::is_past_edge(const Touch& touch, const MoveRound& round, const Vector2& middle, const Vector2& half) const {
    constexpr float kSame = 0x1.0624dep-10f, kTurned = 0.99f;   // 0.001
    const Contact& its = touch.m_contact;
    const auto same = [](const Vector3& a, const Vector3& b) {
        return near(canonical(a.x - b.x), 0, kSame) && near(canonical(a.y - b.y), 0, kSame) && near(canonical(a.z - b.z), 0, kSame);
    };
    const auto turns = [&](const Vector2& one, const Vector2& other) {
        const float along = canonical(plane::dot(other, one));
        return along >= 0 && along <= kTurned;
    };
    const auto close = [&](const Vector2& direction, const Vector2& at) { return std::abs(from_end(direction, middle, half, at)) < entity->mC0; };
    bool past = false;                               // what the last of the others says
    for (const Touch& each : round.m_touches) {
        if (&each == &touch) continue;
        if (same(each.m_contact.m_normal, its.m_normal) && !same(each.m_contact.m_at, its.m_at)) return false;
        const Vector2 other = xy(each.m_contact.m_normal);
        past = turns(xy(its.m_normal), other) && close(other, xy(its.m_at));
    }
    if (past) return true;

    // An edge of polygons: the next one, on the side that she goes to.
    const Shape& shape = *touch.m_collider->m_shape;
    if (shape.kind() != ShapeKind::kPolygons) return false;
    const auto& polygons = static_cast<const PolygonsShape&>(shape).m_polygons;
    const uint32_t number = touch.m_edge >> 16 & 0x7FFF, corner = touch.m_edge & 0xFFFF;
    if (number >= polygons.size()) return false;
    const Polygon& polygon = polygons.begin()[number];
    const uint32_t edges = plane::edges_of(polygon);
    const plane::Edge edge = plane::edge_of(polygon, corner);
    const Vector2 along = plane::minus(edge.to, edge.from);
    const bool on = !(0 > plane::dot(along, xy(round.m_step.m_far_way)));
    const plane::Edge next = plane::edge_of(polygon, on ? (edges - 1 == corner ? 0 : corner + 1) : (corner ? corner : edges) - 1);
    const Vector2 its_way = plane::minus(next.to, next.from), normal = plane::left_of(along), other = plane::left_of(its_way);
    // It rises there: no edge to fall from. The original takes the way back from the corner for this.
    const Vector2 from_corner = on ? its_way : plane::minus(next.from, next.to);
    if (plane::dot(from_corner, normal) > 0) return false;
    return turns(normal, other) && close(other, on ? edge.to : edge.from);
}

bool CSamusMovement::touched(const Touch& touch, const MoveRound& round) {
    // Left out: her states' own part (+0x754), and a creature that she goes through or that hurts her (0x005B3070, 0x005AB214).
    if (is_crushed_by(touch)) return false;
    stop_way_into(touch, round);
    MoveState& state = round.m_state;
    const Motion& motion = round.m_motion;
    const Vector3& toward = touch.m_contact.m_toward;
    if (toward.y > kFlattest) state.m_carried_speed = within(canonical(motion.m40.y / motion.m_seconds), state.m_carried_speed, {0, 1, 0});
    const float goes = canonical(dot(state.m_speed, toward)), into = 0 > goes ? 0 : goes;

    Shape& shape = *(m_by_action ? m_by_action : m_usual)->m_shape;
    const Bounds3 box = shape.box(shape.m_place);
    const Vector2 middle{canonical(state.m_place.x + canonical(canonical(box.least.x + box.most.x) * 0.5f)),
                         canonical(state.m_place.y + canonical(canonical(box.least.y + box.most.y) * 0.5f))};
    const Vector2 half{canonical(canonical(box.most.x - box.least.x) * 0.5f), canonical(canonical(box.most.y - box.least.y) * 0.5f)};
    if ((round.m_touches.size() == 1 && is_at_end(touch, middle, half)) || is_past_edge(touch, round, middle, half)) {
        // Only the corner of something: it doesn't take what she has of speed, but for what gravity didn't bring in this step.
        if (toward.y < 0 || toward.x * motion.m_speed.x > 0) {
            const float more = canonical(into - canonical(kHerGravity * motion.m_seconds));
            state.m_speed.y = canonical(state.m_speed.y - canonical(toward.y * (more < 0 ? 0 : more)));
        }
    } else {
        lose(state.m_speed, toward, into);
        if (whole(toward.y) > whole(0.1f)) {         // from below
            for (Vector3* const each : {&state.m_way_speed, &state.m_speed}) *each = within(motion.m_speed.x, *each, {1, 0, 0});
            state.m_carried_speed = {0, 0, 0};
        }
    }
    // Left out: a wall beside her, remembered for the stick and for a jump off it (+0x2F8, +0x350).
    return true;
}

// In the air her collider is shorter. Whether the usual one fits on the ground that was found under her.
bool CSamusMovement::stand_up(const Touch& found, const MoveRound& round, Collider& usual, float taller) {
    MoveState& state = round.m_state;
    Space& space = g_level_shapes->m_space;
    constexpr float kFrom = 5.0f;                    // it is moved down from that far above
    float short_of = 0;                              // the share of the way down that it can't go
    if (!state.m_ground.m_collider) {
        SoonestTouch touch;
        const Vector3 from = plus(state.m_place, {0, kFrom, 0});
        if (space.test_way(round.m_options.m_layers, *state.m_thing->m_shape, at_place(from), {0, canonical(-taller - kFrom)}, &touch)) {
            const float above = canonical(kFrom / canonical(taller + kFrom));
            float share = touch.m_touch.m_contact.m_share;
            if (above > 0) share = canonical(share - above);
            short_of = canonical((0 > share ? 0 : share) / canonical(1.0f - above));
        } else {
            short_of = 1.0f;
        }
    }
    const Vector3 there{state.m_place.x, canonical(state.m_place.y + canonical(taller * canonical(1.0f - short_of))), state.m_place.z};
    const float lowest = usual.m_shape->box(usual.m_shape->m_place).least.y;
    if (whole(canonical(there.y + lowest) - found.m_contact.m_at.y) > whole(20.0f)) return false;

    bool fits = true;
    if (usual.m_shape->kind() == ShapeKind::kCapsule) {   // FIX (A): the original reads any other through null
        CapsuleShape smaller = static_cast<const CapsuleShape&>(*usual.m_shape);
        smaller.m_half_length = canonical(smaller.m_half_length * 0.99f);
        smaller.m_radius = canonical(smaller.m_radius * 0.99f);
        fits = !space.test_shape(stopping, smaller, at_place(there), nullptr, 1);
    }
    if (!fits && can_crush(found)) {
        remember_crushing(found.m_collider, 0.5f);
        return false;
    }
    if (fits) state.m_place = there;
    else state.m_place = round.m_motion.m_place, state.m_carried_speed = state.m_way_speed = state.m_speed = {0, 0, 0};
    state.m_thing = &usual;
    use_collider(&usual);
    return true;
}

void CSamusMovement::round_done(const MoveRound& round) {
    static const StringId kNotSupported("CharacterNotSupported");   // named at 0x00619908
    keep_smart_object(round);
    // Left out: her states' own part (+0x754), and the list of what she touched, for creatures at the end of a move (0x002CA924).
    MoveState& state = round.m_state;
    Collider* const usual = usual_collider();
    if (state.m_ground.m_collider) {
        keep_touch(state.m_ground);
        if (in_air) in_air = false, air_changed();
    } else {
        kept_touch.m_collider = {}, kept_touch.m_contact.m_says = 0;
    }
    if (!usual || !usual->m_shape) return;           // FIX (A): the original reads through null

    const auto lowest = [](const Collider& each) { return each.m_shape->box(each.m_shape->m_place).least.y; };
    const float taller = canonical(lowest(*state.m_thing) - lowest(*usual));
    const float below = canonical((in_air ? 0x1.0624dep-10f : 20.0f) + taller);
    const uint32_t layers = goes_through_creatures() ? stopping : m1C8;
    Touch found;
    bool stands = find_ground(g_level_shapes->m_space, layers, *state.m_thing, state.m_place, {kDown, below, 20.0f, 0, kFlattest}, nullptr, &found) &&
                  (on_ground || dot(found.m_contact.m_toward, round.m_step.m_way) >= 0);
    // Left out: a creature that she can't stand on (0x0034CEB4, 0x005AB214).
    if (stands && state.m_thing->m_name == kNotSupported) stands = stand_up(found, round, *usual, taller);

    if (!stands) {
        if (on_ground) on_ground = false, ground_changed();
        leave_ground();
        kept_touch.m_collider = {}, kept_touch.m_contact.m_says = 0;
        // Left out: she takes hold of a ledge (0x002C8EF4).
        return;
    }
    const bool last = round.m_options.m_rounds <= state.m_round + 1;
    if ((last || crt::le_or_nan(state.m_seconds_left, 0)) && !state.m_ground.m_collider) touched(found, round);
    keep_touch(found);
    if (!on_ground) on_ground = true, ground_changed();
    if (action_has(*entity, "Ignore Fall End")) return;
    const Vector3 along = along_floor(in_air, kept_touch);
    state.m_way_speed = within(0, state.m_way_speed, along);
    state.m_speed = within(0, state.m_speed, along);
    // Left out: a smart object under her is told (0x002DD420), and round ground that turns with her (0x002DDD08, 0x002DD7F4).
}

void CSamusMovement::air_changed() {
    if (!in_air || !on_ground) return;
    on_ground = false;
    ground_changed();
}

void CSamusMovement::ground_changed() {
    static const StringId kNotSupported("CharacterNotSupported");
    CPlayerMovement::ground_changed();
    CCollisionComponent* const its = colliders();
    use_collider(on_ground ? usual_collider() : its ? its->find(kNotSupported) : nullptr);
}

// Left out: none while she hangs from the Grapple Beam in some way (her states' part).
void CSamusMovement::choose_hittable() {
    static const StringId kSpinning("Spin Jump Collider"), kSmallest("To Morph Collider"), kCrouching("Crouch Collider"), kRunning("Run Collider"), kStanding("Stand Collider");
    CPlayerMovement::choose_hittable();
    CCollisionComponent* const its = colliders();
    if (!its) return;                                // FIX (A): the original reads through null
    const StringId& now = action_has(*entity, "Spin Jump") ? kSpinning : action_has(*entity, "Need Smallest Hittable") ? kSmallest : action_has(*entity, "Crouch") ? kCrouching
                        : action_has(*entity, "Run") ? kRunning : kStanding;
    if (m_hit_at == now) return;
    constexpr uint32_t kHit = kHittablePlayer | kBreakableTileBlocker;
    its->take_layers(m_hit_at, kHit);
    m_hit_at = now;
    m_hittable = its->add_layers(now, kHit);
}

void CSamusMovement::turned_on() {
    CCollisionComponent* const its = colliders();
    Collider* const usual = usual_collider();
    if (!its || !usual) return;                      // FIX (A): the original reads through null
    its->place(*usual, true);
    use_collider(usual);
}

void CSamusMovement::fall_ended() {
    speed = {0, 0, 0};
    if (in_air) in_air = false, air_changed();
    m220 = 0;
    rise = usual_rise;
    other_rise_seconds = -1;
}

// Left out: the sound and the dust (from 0x002CC6F8).
void CSamusMovement::landed() {
    seconds_in_air = seconds_on_ground = 0;
    rise = usual_rise;
    other_rise_seconds = -1;
}

}  // namespace msr::game
