// Samus moves by what her Grapple Beam holds: she is drawn to a point and hangs there, or pulls at a block with her feet on the ground. That she swings is in samus_swing.cpp. docs/grapple-beam.md, "She hangs" and "She pulls".
#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/plane.h"
#include "game/combat/guns.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/math/directions.h"
#include "game/math/matrix.h"
#include "game/math/vector2.h"
#include "game/tunables/samus_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/aim_component.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/grapple_beam.h"
#include "game/world/grapple_point.h"
#include "game/world/gun_component.h"
#include "game/world/samus_movement.h"

namespace msr::game {

using crt::canonical;
using plane::whole;

namespace {

constexpr float kSteep = 0x1.197c98p+0f, kSlant = 0x1.41b2f8p-2f;                               // angles from straight up, where another way to stand begins: 1.0996 and 0.3142
constexpr float kToSteep = 0x1.2d97c8p+0f, kToLevel = 0x1.e28c76p-3f, kFromSteep = 0x1.ba5616p-1f;   // and where she leaves the one she is in: 1.178, 0.2356, 0.8639

constexpr float kHardly = 0x1.4f8b58p-17f;                                                       // 1e-5
constexpr int32_t kLeastSquare = 0x3727C5AC, kLeastSeconds = 0x34000000;                         // 1e-5 and 1.2e-7, compared as whole numbers
constexpr float kQuarter = 0x1.921fb6p+0f;                                                       // half pi

float sign(float of) { return static_cast<float>((of > 0) - (of < 0)); }

Vector3 negated(const Vector3& of) { return {-of.x, -of.y, -of.z}; }

// Nearer to `to`, by so much at most. @ 0x00444BE8
float toward(float from, float to, float by) {
    if (to > from) {
        const float next = canonical(from + by);
        return to < next ? to : next;
    }
    const float next = canonical(from - by);
    return to > next ? to : next;
}

Matrix without_place(Matrix of) {
    for (int i = 0; i < 3; ++i) of.rows[i][3] = 0;
    return of;
}

GrapplePull how_to_hang() {
    const auto& says = CTunableSamusGrappleMovementState::s_tunable;
    return {says.going_to_hang_accel, says.going_to_hang_perpendicular_friction, says.init_hang_distance, says.hang_arrive_desired_time, says.going_to_grapple_max_speed};
}

float square(const Vector3& way) { return canonical(canonical(way.x * way.x) + canonical(way.y * way.y)); }

}  // namespace

CGrappleBeamComponent* CSamusMovement::grapple_beam() const {
    const CGunComponent* const guns = gun();
    const auto* const its = guns ? dynamic_cast<const CGrappleBeamGun*>(guns->in_use()) : nullptr;
    return its ? its->beam() : nullptr;
}

CGrapplePointComponent* CSamusMovement::grapple_point() const { return static_cast<CGrapplePointComponent*>(m_grapple.m_point.get()); }

bool CSamusMovement::grapples_now() const {
    const CGrappleBeamComponent* const beam = grapple_beam();
    const CGrapplePointComponent* const point = beam && beam->holds() ? beam->held() : nullptr;
    return point && point->kind() >= GrappleKind::kSwing;
}

void CSamusMovement::begin_grapple(StepFrame* frame) {
    const CGrappleBeamComponent* const beam = grapple_beam();
    CGrapplePointComponent* const point = beam ? beam->held() : nullptr;
    if (!point) return;
    m_grapple.m_point = ObjectRef(point);
    if (point->kind() == GrappleKind::kSwing) {
        m_grapple.m_as = GrapplesAs::kSwings;
        return begin_swing(frame);
    }
    if (point->kind() == GrappleKind::kHang) {
        m_grapple.m_as = GrapplesAs::kHangs;
        return begin_hanging_by_grapple(frame);
    }
    m_grapple.m_as = GrapplesAs::kPulls;
    m_grapple.m_has_finished = false;
    m_grapple.m_stage = 0;
    if (on_ground) begin_pulling();
}

void CSamusMovement::step_grapple(StepFrame& frame) {
    step_usual(frame);
    if (m_grapple.m_as == GrapplesAs::kNone) return;
    const CGrappleBeamComponent* const beam = grapple_beam();
    // FIX (A): once the point is gone the original reads through null
    if (!grapple_point() || !action_has(*entity, "Grapple") || !beam || !beam->holds() || (swings_by_grapple() && m_grapple.m_swing.m_has_hit)) finish_grapple(frame);   // @ 0x005B2F70, 0x005CA270
    else if (swings_by_grapple()) step_swing(frame);
    else if (hangs_by_grapple()) step_hanging_by_grapple(frame);
    else if (m_grapple.m_pulls) step_pulling(frame);
}

void CSamusMovement::leave_grapple() {
    if (m_moves_as != MovesAs::kGrapples) return;
    if (m_grapple.m_as == GrapplesAs::kPulls) end_pull();
    if (hangs_by_grapple()) end_flight(), m_grapple.m_hang = GrappleHang::kNone;   // @ 0x00435D7C
    if (swings_by_grapple()) m_grapple.m_swing.m_state = GrappleSwing::State::kNone;       // @ 0x0043D048
    m_grapple.m_as = GrapplesAs::kNone;
    ask_for(MovesAs::kUsual);
    m_grapple.m_point.clear();
}

void CSamusMovement::end_pull() {
    m_grapple.m_pulls = false;
    if (auto* const hers = dynamic_cast<CAimComponent*>(entity->way(Way::kAim))) hers->turn_off(false);
}

void CSamusMovement::finish_grapple(StepFrame& frame) {
    if (m_grapple.m_as == GrapplesAs::kPulls)
        if (CGrapplePointComponent* const point = grapple_point()) point->pull_ends(*entity, m_grapple.m_has_finished);
    if (swings_by_grapple()) {
        jump_off_swing(frame);
    } else {
        if (hangs_by_grapple() || !m_grapple.m_has_finished) relax_from_grapple(frame);
        look = {frame.to.angles().y >= 0 ? 1.0f : -1.0f, 0, 0};
    }
    if (CGrappleBeamComponent* const beam = grapple_beam()) beam->let_go(), beam->rest();
    leave_grapple();
}

void CSamusMovement::relax_from_grapple(StepFrame& frame) {
    static const StringId kFall("fall"), kFromSwing("grapple2fall"), kRelax("relaxshot");
    CAnimationComponent* const its = animation_of(*entity);
    frame.turn = scale_matrix(1, 1, 1);
    frame.to.take_angles({0, frame.to.angles().y, 0});
    if (!in_air) {
        if (!its || !action_has(*entity, "Grapple")) return;
        const bool with_gun = its->m_tree->plays("shot", false) || its->m_tree->plays("wide", false);
        its->play(with_gun ? kRelax : its->m_default, -1.0f, kAgain);
        return;
    }
    if (its && !swings_by_grapple()) {
        its->play(kFall, 0, kOnlyAfter | 0x400);
    } else if (its) {
        const CAimComponent* const aims = aim();
        const bool is_upright = std::bit_cast<int32_t>(entity->place.matrix().rows[1][1]) > 0x3F7AE148;   // 0.98
        !(aims && aims->m_holds) && is_upright ? its->play(kFromSwing, -1.0f, kAgain) : its->play(kFall, 0x1.eb851ep-5f, kOnlyAfter);   // 0.06
    }
    const CSamusGunComponent* const hers = own_gun();
    const float most = canonical((hers && hers->is_in_spin() ? spin_x : air_run_x) * 2.0f), now = std::fabs(speed.x);
    set_speed({canonical((most < now ? most : now) * sign(speed.x)), speed.y, speed.z});
}

// --- she hangs ---

void CSamusMovement::be_still() { set_speed({0, 0, 0}), added = {0, 0, 0}; }

void CSamusMovement::end_flight() {
    if (m_grapple.m_hang != GrappleHang::kGoes) return;
    if (auto* const guns = dynamic_cast<CGunComponent*>(entity->way(Way::kGun))) guns->m_is_locked = false;
}

void CSamusMovement::hang_there() {
    end_flight();
    m_grapple.m_hang = GrappleHang::kThere;
    m_grapple.m_draws = how_to_hang();
    be_still();
}

void CSamusMovement::play_from_here(const char* name, const Vector3& to) {
    const Vector3 mine = entity->place.angles();
    ObjectPlace made;
    made.take_angles({mine.x, to.y, mine.z});
    play_turning(name, -1, made.matrix(), to);
}

void CSamusMovement::reach_for_point(const char* name, StepFrame* frame, bool turns) {
    const CGrapplePointComponent& point = *grapple_point();
    const Vector3 there = point.where_held(), here = entity->place.place();
    const Vector3 way{canonical(there.x - here.x), canonical(there.y - here.y), 0};
    const float far = square(way);
    if (std::bit_cast<int32_t>(far) <= kLeastSquare) return;
    if (auto* const hers = dynamic_cast<CAimComponent*>(entity->way(Way::kAim)); hers && frame && hers->turn_over()) {
        const Vector3 mine = entity->place.angles(), over{mine.x, -mine.y, mine.z};
        entity->face(over), frame->to.take_angles(over);
    }
    const float by = canonical(1.0f / canonical(std::sqrt(far))), its = point.entity->place.angles().y;
    const bool turned = crt::gt_or_nan(canonical(its - kHardly), 0) || crt::gt_or_nan(0, canonical(its + kHardly));
    const float side = turned ? -its : turns ? canonical(sign(way.x) * kQuarter) : entity->place.angles().y;
    play_from_here(name, {0, side, crt::f32_atan2(-canonical(way.x * by), canonical(way.y * by))});
}

void CSamusMovement::begin_hanging_by_grapple(StepFrame* frame) {
    const CGrapplePointComponent& point = *grapple_point();
    m_grapple.m_hangs_at = point.hangs_at();
    m_grapple.m_draws = how_to_hang();
    const Vector3 there = point.where_held(), here = entity->place.place();
    const Vector3 way{canonical(there.x - here.x), canonical(there.y - here.y), 0};
    look = {sign(way.x), 0, 0};
    const float far = square(way), distance = m_grapple.m_draws.m_distance;
    if (!(far > canonical(distance * distance))) {
        play_from_here("grapplehanginitshort", negated(point.entity->place.angles()));
        return hang_there();
    }
    m_grapple.m_hang = GrappleHang::kGoes;
    reach_for_point("grappleinit", frame, true);
    auto* const guns = dynamic_cast<CGunComponent*>(entity->way(Way::kGun));
    if (!guns) return;                               // FIX (A): the original reads through null
    guns->m_is_locked = true;
    if (CGrappleBeamComponent* const beam = grapple_beam(); beam && beam->is_shut_off(true)) beam->let_go();
}

void CSamusMovement::step_hanging_by_grapple(StepFrame& frame) {
    const CGrapplePointComponent& point = *grapple_point();
    if (m_grapple.m_hang == GrappleHang::kGoes) {
        turn_on(frame);
        const Vector3 there = point.where_held(), here = frame.from.place();
        const GrapplePull how = how_to_hang();
        const float far = canonical(std::sqrt(square({canonical(there.x - here.x), canonical(there.y - here.y), 0})));
        if (!(canonical(how.m_distance + 10.0f) > far)) return draw_to(frame, how);
        play_turning("grapplehanginit", 0.2f, product(without_place(frame.to.matrix()), frame.turn), negated(point.entity->place.angles()));
        hang_there();
    }
    const Vector3 here = frame.from.place(), &there = m_grapple.m_hangs_at;
    frame.m60 = frame.carried = {canonical(there.x - here.x), canonical(there.y - here.y), canonical(there.z - here.z)};
    turn_on(frame);
    be_still();
}

void CSamusMovement::draw_to(StepFrame& frame, const GrapplePull& how, bool leans) {
    const CGrapplePointComponent* const point = grapple_point();
    if (!point) return;
    const auto& says = CTunableSamusGrappleMovementState::s_tunable;
    GrapplePull& now = m_grapple.m_draws;
    const float delta = frame.seconds;
    now.m_added = how.m_added, now.m_arrives = how.m_arrives;
    now.m_friction = toward(now.m_friction, how.m_friction, canonical(says.to_grapple_perpendicular_friction_interp_speed * delta));
    now.m_distance = toward(now.m_distance, how.m_distance, canonical(says.to_grapple_target_distance_interp_speed * delta));
    now.m_most = toward(now.m_most, how.m_most, canonical(says.direction_max_speed_interp_speed * delta));
    const Vector3 there = point->where_held(), here = frame.from.place();
    Vector2 way{canonical(there.x - here.x), canonical(there.y - here.y)};
    const float length = square({way.x, way.y, 0});
    if (std::bit_cast<int32_t>(length) <= kLeastSquare) return;
    const float far = canonical(std::sqrt(length)), by = canonical(1.0f / far);
    way = {canonical(way.x * by), canonical(way.y * by)};
    Vector3 goes{canonical(speed.x + canonical(added.x * delta)), canonical(speed.y + canonical(added.y * delta)), canonical(speed.z + canonical(added.z * delta))};
    added = {0, 0, 0};
    const float along = canonical(canonical(goes.x * way.x) + canonical(goes.y * way.y));
    const float left = canonical(far - now.m_distance), side = sign(left);
    float wants = std::fabs(canonical(left / delta));   // as fast as brings her there, slower at the end
    if (now.m_most < wants) wants = now.m_most;
    const float most = wants, slow = canonical(std::fabs(left) / now.m_arrives);
    if (says.going_to_grapple_min_speed < wants) wants = says.going_to_grapple_min_speed;
    if (crt::gt_or_nan(slow, wants)) wants = crt::lt_or_nan(slow, most) ? slow : most;
    float adds = canonical(canonical(canonical(side * wants) - along) / delta);
    if (canonical(adds * side) > 0) {                // she only gets faster bit by bit
        if (adds <= -now.m_added) adds = -now.m_added;
        else if (adds >= now.m_added) adds = now.m_added;
    }
    const auto add = [&goes](const Vector3& to, float much, float in) {   // all three, as what isn't a number spreads
        for (const auto axis : {&Vector3::x, &Vector3::y, &Vector3::z}) goes.*axis = canonical(goes.*axis + canonical(canonical(to.*axis * much) * in));
    };
    add({way.x, way.y, 0}, adds, delta);
    const Vector3 beside{way.y, 0.0f - way.x, 0};    // so that no side is 0 and not -0
    const float across = canonical(canonical(goes.x * beside.x) + canonical(goes.y * beside.y));
    if (crt::lt_or_nan(now.m_friction, 0)) add(beside, -across, 1);
    else add(beside, -canonical(across * now.m_friction), delta);
    set_speed(goes);
    if (!leans) return;

    const Vector3 whole_way{canonical(there.x - here.x), canonical(there.y - here.y), canonical(there.z - here.z)};
    const float all = canonical(canonical(canonical(whole_way.x * whole_way.x) + canonical(whole_way.y * whole_way.y)) + canonical(whole_way.z * whole_way.z));
    if (std::bit_cast<int32_t>(all) <= kLeastSeconds) return;
    const float one = canonical(1.0f / canonical(std::sqrt(all)));
    const Vector3 to{canonical(whole_way.x * one), canonical(whole_way.y * one), canonical(whole_way.z * one)};
    const Matrix is = without_place(frame.to.matrix()), turned = product(is, frame.turn);
    const Vector3 up{turned.rows[0][1], turned.rows[1][1], turned.rows[2][1]};
    const auto part = [](float a, float b, float c, float d) { return canonical(canonical(a * b) - canonical(c * d)); };
    Vector3 axis{part(up.y, to.z, up.z, to.y), part(up.z, to.x, up.x, to.z), part(up.x, to.y, up.y, to.x)};
    const float sine = canonical(std::sqrt(canonical(canonical(canonical(axis.x * axis.x) + canonical(axis.y * axis.y)) + canonical(axis.z * axis.z))));
    if (crt::le_or_nan(canonical(sine - kHardly), 0) && canonical(sine + kHardly) >= 0) return;
    const float whole_axis = canonical(1.0f / sine);
    axis = {canonical(axis.x * whole_axis), canonical(axis.y * whole_axis), canonical(axis.z * whole_axis)};
    frame.turn = product(product(inverse(is), turn_about(axis, crt::f32_asin(sine))), turned);
}

bool CSamusMovement::play_turning(const char* name, float seconds, const Matrix& now, const Vector3& to) {
    CAnimationComponent* const its = animation_of(*entity);
    if (!its || !its->play(StringId(name), -1.0f, 0x480 | kOnlyAfter)) return false;
    const CAnimatedNode* const mover = its->m_tree ? its->m_tree->m144 : nullptr;
    const Action* const action = mover ? mover->m_playing.m28 : nullptr;
    m_grapple.m_turn_seconds = !action ? 0 : seconds < 0 ? canonical(action->seconds + 0.01f) : seconds;
    if (m_grapple.m_turn_seconds > 0) {              // what the action turns her by itself is taken off
        Matrix by_then = now;
        if (its->mA8) by_then = product(by_then, without_place(its->m_motion));
        by_then = product(by_then, its->motion(0, action->seconds, action, true, true, kMotionTurn));
        m_grapple.m_turn = product(inverse(by_then), turn_by(to));
    }
    m_grapple.m_turn_left = m_grapple.m_turn_seconds;
    return true;
}

bool CSamusMovement::turn_on(StepFrame& frame) {
    float now = m_grapple.m_turn_left;
    if (std::bit_cast<int32_t>(now) <= kLeastSeconds) return false;
    if (!(now < frame.seconds)) now = frame.seconds;
    frame.turn = product(frame.turn, between(scale_matrix(1, 1, 1), m_grapple.m_turn, canonical(now / m_grapple.m_turn_seconds)));
    m_grapple.m_turn_left = canonical(m_grapple.m_turn_left - now);
    return true;
}

// --- she pulls ---

float CSamusMovement::pull_way(const CGrapplePointComponent& point, float* angle, float* across) const {
    const Vector3 there = point.where_held(), here = entity->place.place();
    Vector2 way{canonical(there.x - here.x), canonical(there.y - here.y)};
    if (const float length = canonical(std::sqrt(canonical(canonical(way.x * way.x) + canonical(way.y * way.y)))); length != 0) {
        const float by = canonical(1.0f / length);
        way = {canonical(way.x * by), canonical(way.y * by)};
    }
    *angle = crt::f32_acos(way.y);
    *across = way.x;
    const auto* const input = dynamic_cast<const CInputComponent*>(entity->way(Way::kInput));
    return input ? canonical(canonical(input->m_x * way.x) + canonical(input->m_y * way.y)) : 0;
}

void CSamusMovement::begin_pulling() {
    CGrapplePointComponent& point = *grapple_point();
    point.pull_begins(*entity);
    auto* const hers = dynamic_cast<CAimComponent*>(entity->way(Way::kAim));
    if (!hers) return;                               // FIX (A): the original reads through null
    m_grapple.m_pulls = true;
    float angle, across;
    const float pushed = pull_way(point, &angle, &across);
    hers->turn_off(true);
    hers->m_direction = whole(angle) >= whole(kSteep) ? kAimFront : whole(angle) >= whole(kSlant) ? kAimFrontUp : kAimUp;
    if (hers->m_direction != kAimUp) look = {sign(across), 0, 0};
    play_pull(pushed, entity->place.place(), entity->place.angles().y, point.where_held(), true);
}

void CSamusMovement::step_pulling(StepFrame& frame) {
    static const StringId kStage("PullStage");
    CGrapplePointComponent& point = *grapple_point();
    int32_t stage = 0;
    if (const ActionCall::Span* const tag = action_tag(*entity, "Grapple"); tag && tag->arguments) tag->arguments->get(kStage.hash(), &stage);
    if (const int32_t before = m_grapple.m_stage; before != stage) {
        point.pulled_at(*entity, stage, before);
        m_grapple.m_stage = stage;
    }
    if (stage == 3) {                                // it is off
        constexpr float kShort = 350;
        m_grapple.m_has_finished = true;
        if (CGrappleBeamComponent* const beam = grapple_beam()) beam->shorten(kShort);
        return finish_grapple(frame);
    }
    if (const auto* const its = dynamic_cast<const CAIComponent*>(point.entity->way(Way::kAI))) {
        constexpr float kHardly = 0.1f;
        float across = 0;
        its->push_away(frame.seconds, *entity, across);
        if (canonical(across - kHardly) > 0 || canonical(across + kHardly) < 0) frame.m60.x = canonical(frame.m60.x + across), frame.carried.x = canonical(frame.carried.x + across);
    }
    float pushed = 0;
    if (!action_has(*point.entity, "Ignore Grapple Pull")) {
        pushed = 1;
        if (stage != 2) {
            float angle, across;
            pushed = pull_way(point, &angle, &across);
            uint8_t& stands = dynamic_cast<CAimComponent&>(*entity->way(Way::kAim)).m_direction;
            const int32_t now = whole(angle);
            if (stands == kAimUp) {
                if (now >= whole(kSlant)) stands = kAimFrontUp;
            } else if (stands == kAimFrontUp) {
                if (now >= whole(kToSteep)) stands = kAimFront;
                else if (now < whole(kToLevel)) stands = kAimUp;
            } else if (now < whole(kFromSteep)) {
                stands = kAimFrontUp;
            }
        }
    }
    play_pull(pushed, frame.from.place(), frame.to.angles().y, point.where_held(), false);
}

// She turns to it, takes her stand, and as long as the stick is pushed away from it she drags. 0x80: what was left of a motion is forgotten if the one before has hardly begun.
void CSamusMovement::play_pull(float pushed, const Vector3& from, float turned, const Vector3& there, bool begins) {
    static const StringId kTurns("grapplerelaxwideturn"), kBegins("relaxshot2drag"), kDrags("grappledragwide"), kStands("grapplerelaxwide");
    CAnimationComponent* const its = animation_of(*entity);
    const CAimComponent* const hers = aim();
    if (!its || !hers) return;                       // FIX (A): the original reads through null
    const StringId* which = &kStands;
    if (hers->m_direction != kAimUp && !(canonical(canonical(there.x - from.x) * turned) > 0)) {
        which = &kTurns;
    } else if (begins) {
        which = &kBegins;
    } else if (pushed < 0) {
        const auto* const says = dynamic_cast<const CCharClassGrapplePointComponent*>(grapple_point()->settings);
        if (!says) return;
        which = says->m_drag_action.empty() ? &kDrags : &says->m_drag_action;
    }
    its->play(*which, -1.0f, 0x80 | (begins ? kOnlyAfter : 0u));
}

void CSamusMovement::pull_event(NamedValues& arguments) {
    CAnimationComponent* const its = animation_of(*entity);
    const CAimComponent* const hers = aim();
    StringId name;
    if (its && hers && !hers->m_holds && names_action(arguments, &name) && !name.empty()) its->play(name, 0.18f, kAgain);
}

}  // namespace msr::game
