// Samus swings from a point that her Grapple Beam holds. docs/grapple-beam.md, "She swings".
#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/base/named_values.h"
#include "game/base/string.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/collision/shape.h"
#include "game/collision/shape_tests.h"
#include "game/collision/space.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/math/directions.h"
#include "game/math/matrix.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/grapple_point.h"
#include "game/world/gun_component.h"
#include "game/world/level_shapes.h"
#include "game/world/samus_movement.h"

namespace msr::game {

using crt::canonical;
using plane::whole;

namespace {

constexpr float kTenth = 0.1f, kHardly = 0x1.4f8b58p-17f;                       // 1e-5
constexpr int32_t kLeastSquare = 0x3727C5AC, kLeastLength = 0x34000000;          // 1e-5 and 1.2e-7, compared as whole numbers
constexpr float kBelow = 50, kNearSide = 100, kSlow = 350;
constexpr float kStickLevel = 0x1.99999ap-3f, kStickUp = 0.5f;                   // 0.2
constexpr float kQuarter = 0x1.921fb6p+0f;                                       // half pi

const CTunableSamusGrappleMovementState& tuned() { return CTunableSamusGrappleMovementState::s_tunable; }
float sign(float of) { return static_cast<float>((of > 0) - (of < 0)); }
bool is_pushed(float x, float by) { return crt::gt_or_nan(canonical(x - by), 0) || crt::lt_or_nan(canonical(x + by), 0); }
float in_all(const Vector3& a, const Vector3& b) { return canonical(canonical(canonical(a.x * b.x) + canonical(a.y * b.y)) + canonical(a.z * b.z)); }

// Whether anything is met below, more or less.
class BelowIt : public TouchListener {
 public:
    uint32_t touched(const Touch& touch) override { return crt::lt_or_nan(-touch.m_contact.m_toward.y, 0.6f) ? 0 : kTouched | kEnough; }   // @ 0x006BAEA8
};

}  // namespace

CSamusMovement::SwingStick CSamusMovement::swing_stick() const {
    const auto* const input = dynamic_cast<const CInputComponent*>(entity->way(Way::kInput));
    if (!input) return {};
    constexpr uint32_t kDown = 0xBF000000;           // -0.5, compared as whole numbers
    return {std::bit_cast<uint32_t>(input->m_y) > kDown ? SwingLength::kLong : whole(input->m_y) > whole(kStickUp) ? SwingLength::kShort : SwingLength::kNone, input->m_x};
}

GrapplePull CSamusMovement::how_to_swing(SwingLength stick, bool goes) const {
    const auto& says = tuned();
    const GrappleSwing& its = m_grapple.m_swing;
    GrapplePull how;
    how.m_distance = its.m_length == SwingLength::kShort ? says.swing_short_distance : says.swing_long_distance;
    how.m_arrives = says.swing_arrive_desired_time;
    if (goes) {
        how.m_added = says.going_to_swing_accel, how.m_friction = says.going_to_swing_perpendicular_friction, how.m_most = says.going_to_grapple_max_speed;
        return how;
    }
    how.m_added = says.swing_direction_accel, how.m_most = says.swing_direction_max_speed;
    if (its.m_length == SwingLength::kShort) how.m_friction = says.swing_short_perpendicular_friction;
    else if (its.m_length != SwingLength::kLong) how.m_friction = 0;
    else if (!its.m_swings) how.m_friction = says.swing_long_perpendicular_friction;
    else if (stick == SwingLength::kLong) how.m_friction = says.swing_long_perpendicular_friction_impulse_braking;
    else how.m_friction = its.m_push == SwingPush::kPushes ? 0 : says.swing_long_perpendicular_friction_impulse;
    return how;
}

CSamusMovement::SwingNow CSamusMovement::swing_now() const {
    SwingNow now;
    now.speed = speed;
    const Vector3 there = grapple_point()->where_held(), here = entity->place.place();
    now.way = {canonical(there.x - here.x), canonical(there.y - here.y), 0};
    const float side = m_grapple.m_swing.m_turns_to;
    const Matrix& its = entity->place.matrix();
    now.faces = side == 0 ? Vector3{its.rows[0][2], its.rows[1][2], its.rows[2][2]} : Vector3{side, 0, 0};
    const float square = in_all(now.way, now.way);
    if (std::bit_cast<int32_t>(square) <= kLeastSquare) return now;
    now.far = canonical(std::sqrt(square));
    const float by = canonical(1.0f / now.far);
    now.beside = {canonical(now.way.y * by), canonical(0.0f - canonical(now.way.x * by)), 0};
    now.across = in_all(now.speed, now.beside);
    now.is_slow = whole(std::fabs(now.across)) <= whole(kSlow);
    now.is_below = whole(std::fabs(now.way.x)) <= whole(kBelow);
    return now;
}

bool CSamusMovement::may_spin() const {
    const CGunComponent* const hers = gun();
    return !action_has(*entity, "Spin Jump") && !(hers && hers->mB0 == 2 && hers->mDA) && !action_has(*entity, "Ignore SpinJump");   // FIX (A): the original reads through null without a gun
}

bool CSamusMovement::may_swing() const {
    if (!g_level_shapes) return false;
    BelowIt below;
    CircleShape around;
    around.m_radius = canonical(tuned().swing_long_distance + 50.0f);
    return !g_level_shapes->m_space.test_shape(kGeneric | kPlayerCollisions | kCharacterFrozen, around, place_and_scale(grapple_point()->where_held(), {1, 1, 1}), &below, kOutlinesOnly);
}

// --- on her way ---

// The first of its steps comes at once.
void CSamusMovement::begin_swing(StepFrame* frame) {
    const auto& says = tuned();
    GrappleSwing& its = m_grapple.m_swing;
    its.m_state = GrappleSwing::State::kGoes;
    m_grapple.m_draws = how_to_swing(SwingLength::kNone, true);
    const Vector3 there = grapple_point()->where_held(), here = entity->place.place();
    const float x = canonical(there.x - here.x), y = canonical(there.y - here.y), square = canonical(canonical(x * x) + canonical(y * y));
    const bool is_near = whole(std::fabs(x)) < whole(kNearSide) && square < canonical(says.swing_long_distance * says.swing_long_distance);
    its.m_length = is_near ? SwingLength::kShort : SwingLength::kLong;
    its.m_asked = SwingLength::kNone;
    its.m_asked_seconds = says.swing_input_desired_distance_time;
    its.m_has_hit = false;
    const bool is_below = whole(std::fabs(canonical(here.x - there.x))) < whole(kBelow);
    look = {sign(is_below ? entity->place.matrix().rows[0][2] : x), 0, 0};
    const float far = canonical(std::sqrt(square)), up = far == 0 ? y : canonical(y * canonical(1.0f / far));
    reach_for_point(whole(up) < whole(in_air ? 0.6f : 0.7f) ? "grappleinit" : "grappleupinit", frame, !is_below);
}

void CSamusMovement::step_swing(StepFrame& frame) {
    GrappleSwing& its = m_grapple.m_swing;
    const SwingStick stick = swing_stick();
    const auto is_level = [&stick] { return whole(std::fabs(stick.x)) < whole(kStickLevel); };
    if (its.m_state == GrappleSwing::State::kGoes) {
        const bool turns = turn_on(frame);
        const GrapplePull how = how_to_swing(stick.to, true);
        const Vector3 there = grapple_point()->where_held(), here = frame.from.place();
        const float x = canonical(there.x - here.x), y = canonical(there.y - here.y);
        if (whole(std::fabs(canonical(here.x - there.x))) >= whole(kBelow)) frame.turn = product(frame.turn, turn_to_side(sign(x), frame));
        const float far = canonical(std::sqrt(canonical(canonical(x * x) + canonical(y * y))));
        if (!(canonical(how.m_distance + 50.0f) > far) || turns) {
            if (its.m_length == SwingLength::kLong && stick.to == SwingLength::kShort && is_level() && far < canonical(how.m_distance + 100.0f) && whole(std::fabs(x)) < whole(kNearSide)) its.m_length = SwingLength::kShort;
            return draw_to(frame, how, !turns);
        }
        swing_there();
    }

    // The stick up or down for a moment asks for the other length; to ask for more it has to be level again.
    SwingLength asked = SwingLength::kNone;
    bool waits = stick.to != SwingLength::kNone && is_level() && (its.m_asked == stick.to || (its.m_asked == SwingLength::kNone && its.m_stick_was_level));
    if (waits) {
        its.m_stick_was_level = false;
        its.m_asked = stick.to;
        its.m_asked_seconds = canonical(its.m_asked_seconds + frame.seconds);
        if (tuned().swing_input_desired_distance_time <= its.m_asked_seconds) asked = stick.to, waits = false;
    } else if (stick.to == SwingLength::kNone) {
        its.m_stick_was_level = true;
    }
    if (!waits) its.m_asked = SwingLength::kNone, its.m_asked_seconds = 0;
    const SwingNow now = swing_now();
    for (int left = 10; left; --left) {
        if (!(its.m_swings ? step_swinging(stick, asked, now, frame.seconds) : step_still(stick, asked, now, frame.seconds))) break;
        its.m_swings = !its.m_swings;
    }
    turn_in_swing(frame);
    draw_to(frame, how_to_swing(stick.to, false), true);
}

// --- below the point ---

void CSamusMovement::swing_there() {
    GrappleSwing& its = m_grapple.m_swing;
    const auto goes_on = [&] {                       // @ 0x0043D48C
        if (its.m_length != SwingLength::kLong) return false;
        if (whole(std::fabs(canonical(entity->place.place().x - grapple_point()->where_held().x))) < whole(kBelow)) {
            const Matrix turned = turn_by(entity->place.angles());
            if (whole(in_all({turned.rows[0][2], turned.rows[1][2], turned.rows[2][2]}, speed)) < whole(kBelow)) return false;
        }
        return may_swing();
    };
    its.m_state = GrappleSwing::State::kThere;
    its.m_swings = goes_on();
    its.m_stick_was_level = !its.m_swings;
    if (CAnimationComponent* const plays = animation_of(*entity); plays && !its.m_swings) plays->play(StringId("grappleloopend"));
    its.m_may_push = true, its.m_push = SwingPush::kNone, its.m_push_side = its.m_push_seconds = 0;
}

bool CSamusMovement::step_still(const SwingStick& stick, SwingLength asked, const SwingNow& now, float delta) {
    GrappleSwing& its = m_grapple.m_swing;
    if (asked != SwingLength::kNone) {
        its.m_length = asked;
        return false;
    }
    if (!is_pushed(stick.x, kHardly)) {
        its.m_may_push = true, its.m_push = SwingPush::kNone, its.m_push_side = its.m_push_seconds = 0;
        return false;
    }
    if (its.m_length == SwingLength::kLong && may_swing()) {
        if (!push_goes_on(stick.x, now, delta)) return false;
        if (its.m_push == SwingPush::kPushes && its.m_push_waits <= 0) push_swing(now, delta);
        its.m_turns_to = sign(stick.x);
        return true;
    }
    if (canonical(now.faces.x * stick.x) < 0)
        if (CAnimationComponent* const plays = animation_of(*entity)) plays->play(StringId("grappleturn"));
    return false;
}

bool CSamusMovement::step_swinging(const SwingStick& stick, SwingLength asked, const SwingNow& now, float delta) {
    const auto& says = tuned();
    GrappleSwing& its = m_grapple.m_swing;
    CAnimationComponent* const plays = animation_of(*entity);
    bool ends = false;
    if (asked != SwingLength::kNone) its.m_next = asked, its.m_waits = true;
    const bool changes = its.m_waits && !(plays && action_has(*entity, "Ignore Stop Grapple Impulse"));
    const bool has_push = its.m_push != SwingPush::kNone && its.m_may_push;
    const auto play = [&] { play_swing(stick, now, has_push && its.m_push_seconds <= says.swing_progressive_max_time && its.m_push == SwingPush::kBrakes); };
    if (changes) {
        if (its.m_next != its.m_length) {
            if (says.swing_play_animations && plays) plays->play(StringId("grappleendforward"), -1.0f, kOnlyAfter);
            its.m_length = its.m_next;
            ends = true;
        }
        its.m_waits = false;
    } else if (has_push && says.swing_progressive_max_time >= its.m_push_seconds) {
        play();
    } else if (now.is_below && now.is_slow) {
        ends = true;
        if (says.swing_play_animations) play_named_by_action("SwingEndAnim", "grapplerelax", 0.3f);
    } else {
        play();
    }
    if (push_goes_on(stick.x, now, delta) && its.m_push == SwingPush::kPushes && its.m_push_waits <= 0) push_swing(now, delta);
    return ends;
}

// Forward is toward the point and past it, as she looks.
void CSamusMovement::play_swing(const SwingStick& stick, const SwingNow& now, bool brakes) {
    static const StringId kForward("grapplebackward2forward"), kBackward("grappleforward2backward");
    CAnimationComponent* const its = animation_of(*entity);
    if (!its || !its->m_tree) return;                // FIX (A): the original reads through null
    const auto plays = [this](const char* name) { return plays_action(*entity, name); };
    if (brakes || stick.to == SwingLength::kLong) {
        its->play(StringId("grapplebrake"), -1.0f, kOnlyAfter);
        return;
    }
    const float ahead = canonical(now.way.x * now.faces.x);
    if (plays("grapplestartforward")) {
        if (!now.is_slow && ahead >= 0) its->play(kForward);
    } else if (plays("grapplebackward") || plays("grappleforward2backward")) {
        if (ahead >= 0) its->play(kForward, plays("grappleforward2backward") && its->frame_in("FullBody") <= 15 ? 0x1.eb851ep-3f : -1.0f);   // 0.24
    } else if (plays("grappleforward") || plays("grapplebackward2forward")) {
        if (ahead < 0) its->play(kBackward);
    } else if (plays("grapplebrake")) {
        its->play(now.is_slow ? StringId("grapplerelax") : ahead >= 0 ? kForward : kBackward);
    }
}

void CSamusMovement::play_named_by_action(const char* argument, const char* otherwise, float seconds) {
    CAnimationComponent* const its = animation_of(*entity);
    if (!its) return;                                // FIX (A): the original reads through null
    String name;
    if (const ActionCall::Span* const tag = action_tag(*entity, "Grapple"); tag && tag->arguments) tag->arguments->get(name_hash(argument), &name);
    const char* const said = name.c_str();
    if (said && *said) its->play(StringId(said), -1.0f, kOnlyAfter);
    else its->play(StringId(otherwise), seconds, kAgain);
}

// --- the stick gives her speed ---

// One push for each time that the stick is pushed to a side, for as long as the tunable says. It brakes if she is on the other side of the point.
bool CSamusMovement::push_goes_on(float x, const SwingNow& now, float delta) {
    const float most = tuned().swing_progressive_max_time;
    GrappleSwing& its = m_grapple.m_swing;
    const auto begins_anew = [&its] { its.m_may_push = true, its.m_push = SwingPush::kNone, its.m_push_side = its.m_push_seconds = 0; };
    if (!is_pushed(x, kTenth) || canonical(x * its.m_push_side) < 0) begins_anew();
    if (is_pushed(x, kTenth) && its.m_may_push) {
        if (its.m_push == SwingPush::kNone) {
            if (!(now.is_below && now.is_slow) && crt::lt_or_nan(canonical(now.way.x * x), 0)) {
                const bool brakes = crt::lt_or_nan(canonical(now.faces.x * x), 0);
                its.m_push = brakes ? SwingPush::kBrakes : SwingPush::kPushes;
                its.m_push_side = sign(x), its.m_push_seconds = its.m_push_waits = 0;
                its.m_may_push = brakes;
                if (!brakes) return false;
            } else {
                begin_push(sign(x));
            }
        } else {
            if (crt::gt_or_nan(its.m_push_seconds, most) || (its.m_push == SwingPush::kBrakes && now.is_slow && now.is_below)) {
                its.m_may_push = false;
                return false;
            }
            if (its.m_push == SwingPush::kPushes && its.m_push_waits > 0) its.m_push_waits = canonical(its.m_push_waits - delta);
            else its.m_push_seconds = canonical(its.m_push_seconds + delta);
        }
    }
    return its.m_push != SwingPush::kNone && its.m_may_push && most >= its.m_push_seconds;
}

// Left out: the same for a push that brakes, which nothing asks for.
void CSamusMovement::begin_push(float side) {
    GrappleSwing& its = m_grapple.m_swing;
    its.m_push = SwingPush::kPushes, its.m_push_side = side, its.m_push_seconds = its.m_push_waits = 0;
    if (!tuned().swing_play_animations) return;
    play_named_by_action("SwingAccelImpulseAnim", "grappleinstantimpulse", 0x1.eb851ep-4f);   // 0.12
    its.m_turns_to = sign(side);
}

// As fast as brings her up to the angle that the tunable names, and no faster; the push grows weaker.
void CSamusMovement::push_swing(const SwingNow& now, float delta) {
    if (whole(now.far) <= kLeastSquare) return;
    const auto& says = tuned();
    const GrappleSwing& its = m_grapple.m_swing;
    const GrapplePull& how = m_grapple.m_draws;
    const float share = canonical(how.m_friction / 0.5f), part = share <= 0 ? 0 : crt::lt_or_nan(share, 1) ? share : 1;
    const float more = canonical(canonical(kTenth * part) + 1.0f);   // for what the friction takes
    const float gravity = gravity_of_action(), up = canonical(how.m_distance - now.way.y);
    const float left = canonical(canonical(gravity * canonical(canonical(1.0f - says.swing_max_angle_cos) * how.m_distance)) - canonical(gravity * (crt::le_or_nan(0, up) ? up : 0)));
    const float fastest = left > 0 ? canonical(std::sqrt(canonical(left * 2.0f))) : 0;
    float adds = canonical(canonical(canonical(fastest * more) * its.m_push_side) - now.across);
    if (!(canonical(its.m_push_side * adds) > 0)) return;
    const float gone = canonical(its.m_push_seconds / says.swing_progressive_max_time), of = 1.0f >= gone || std::isnan(gone) ? gone : 1.0f;
    const float weaker = canonical(1.0f - canonical(of * of)), whole_push = canonical(says.swing_progressive_impulse_accel * delta);
    const float most = canonical(whole_push * (its.m_push_side > 0 ? weaker : -weaker));
    if (!(its.m_push_side > 0 ? adds < most : adds > most)) adds = most;
    set_speed({canonical(now.speed.x + canonical(now.beside.x * adds)), canonical(now.speed.y + canonical(now.beside.y * adds)), canonical(now.speed.z + canonical(now.beside.z * adds))});
}

// --- how she looks ---

Matrix CSamusMovement::turn_to_side(float side, StepFrame& frame) const {
    const Matrix none = scale_matrix(1, 1, 1);
    Matrix now = frame.to.matrix();
    for (int i = 0; i < 3; ++i) now.rows[i][3] = 0;
    now = product(now, frame.turn);
    const float x = now.rows[0][2], z = now.rows[2][2], square = canonical(canonical(x * x) + canonical(z * z));
    if (std::bit_cast<int32_t>(square) <= kLeastLength) return none;
    const float by = canonical(1.0f / canonical(std::sqrt(square))), to_side = canonical(canonical(x * by) * side);
    if (std::bit_cast<int32_t>(to_side) >= 0x3F7FFF58) return none;   // 0.99999
    float angle = crt::gt_or_nan(0, to_side) ? -crt::f32_acos(to_side) : crt::f32_asin(canonical(canonical(z * by) * side));
    const float most = canonical(tuned().swing_yaw_speed * frame.seconds);
    if (angle <= -most) angle = -most;
    else if (angle >= most) angle = most;
    float sine, cosine;
    table_sin_cos(canonical(angle * 0x1.45f306p+5f), sine, cosine);   // @ 0x005219C0
    Matrix turn = none;
    turn.rows[0][0] = turn.rows[2][2] = cosine, turn.rows[0][2] = sine, turn.rows[2][0] = -sine;
    return turn;
}

void CSamusMovement::turn_in_swing(StepFrame& frame) {
    CAnimationComponent* const plays = animation_of(*entity);
    GrappleSwing& its = m_grapple.m_swing;
    if (plays && plays->m_tree && plays->m_tree->m149) {   // the action turns her, and the side is forgotten
        its.m_turns_to = 0;
        frame.turn = plays->motion_ahead(frame.seconds, true, true, kMotionTurn);
        if (const CAnimatedNode* const mover = plays->m_tree->m144) plays->mAC = canonical(mover->m_playing.m10 + frame.seconds);
        return;
    }
    const float side = its.m_turns_to != 0 ? its.m_turns_to : crt::lt_or_nan(entity->place.matrix().rows[0][2], 0) ? -1.0f : 1.0f;
    const Matrix turn = turn_to_side(side, frame);
    if (turn.rows[0][0] == 1 && turn.rows[0][2] == 0) its.m_turns_to = 0;
    else frame.turn = product(frame.turn, turn);
}

// --- it ends ---

// Out of the swing she jumps in a spin, whatever let her go: at least so fast, to the side of the stick or the one she looks to.
void CSamusMovement::jump_off_swing(StepFrame& frame) {
    const auto& says = tuned();
    const GrappleSwing& its = m_grapple.m_swing;
    if (its.m_state != GrappleSwing::State::kThere || !its.m_swings || !may_spin()) {
        relax_from_grapple(frame);
        look = {frame.to.angles().y >= 0 ? 1.0f : -1.0f, 0, 0};
        return;
    }
    frame.turn = scale_matrix(1, 1, 1);
    frame.to.take_angles({0, canonical(sign(frame.to.matrix().rows[0][2]) * kQuarter), 0});
    const CAimComponent* const hers = aim();
    if (CAnimationComponent* const plays = animation_of(*entity))
        hers && hers->m_holds ? plays->play(StringId("fall"), 0x1.eb851ep-5f, kOnlyAfter) : plays->play(StringId("spinjumpinit"), -1.0f, kOnlyAfter);   // 0.06
    float side = sign(swing_stick().x);
    if (!is_pushed(side, kTenth)) side = crt::lt_or_nan(entity->place.angles().y, 0) ? -1.0f : 1.0f;
    const float least = says.swing_exit_impulse_min_speed_x, most = says.swing_exit_impulse_max_speed_x;
    float x = speed.x;
    if (side > 0) x = x <= least ? least : crt::lt_or_nan(x, most) ? x : most;
    else x = x <= -most ? -most : crt::lt_or_nan(x, -least) ? x : -least;
    set_speed({x, says.swing_exit_impulse_min_velocity_y < speed.y ? speed.y : says.swing_exit_impulse_min_velocity_y, speed.z});
    other_rise = 1, other_rise_seconds = 0.5f, to_other_rise = -1, to_usual_rise = 2.5f;
    look = {side, 0, 0};
}

}  // namespace msr::game
