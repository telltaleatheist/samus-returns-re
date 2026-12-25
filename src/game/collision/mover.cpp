#include "game/collision/mover.h"

#include <cmath>

#include "game/base/sort.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/collision/space.h"
#include "game/engine/game_clock.h"
#include "game/world/level_shapes.h"

namespace msr::game {

using crt::canonical;
using plane::whole;

namespace {

constexpr Vector3 kNothing{0, 0, 0};
constexpr int32_t kHardlyAny = 0x34000000;           // as whole numbers: 2^-23

Vector3 plus(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
Vector3 minus(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
Vector3 against(const Vector3& v) { return {-canonical(v.x), -canonical(v.y), -canonical(v.z)}; }
float dot(const Vector3& a, const Vector3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float length_of(const Vector3& v) { return canonical(std::sqrt(dot(v, v))); }
bool hardly_any(const Vector3& v, float by) { return plane::near(v.x, 0, by) && plane::near(v.y, 0, by) && plane::near(v.z, 0, by); }
float at_least_nothing(float x) { return crt::le_or_nan(0.0f, x) ? x : 0.0f; }

// Keeps what is met on the way, but not what the way leads out of. vtable 0x006E76EC
class WayTouches : public TouchListener {
 public:
    explicit WayTouches(const Vector3& way) : m_way(way) {}
    uint32_t touched(const Touch& touch) override {  // @ 0x006BAEA8, 0x006B9B94
        if (crt::lt_or_nan(dot(touch.m_contact.m_toward, m_way), 0.1f)) return 0;
        if (m_count >= m_touches.size()) return kEnough;
        m_touches[m_count++] = touch;
        return m_count == m_touches.size() ? kTouched | kEnough : kTouched;
    }
    std::span<const Touch> all() const { return {m_touches.data(), m_count}; }

    uint32_t m_count = 0;                            // +0x04
    std::array<Touch, 16> m_touches;                 // +0x08
    Vector3 m_way;                                   // +0x388, the limit after it
};

// The nearest; of those hardly apart, the one that is most against the direction.
const Touch* first_of(std::span<const Touch> touches, const Vector3& direction) {   // @ 0x00544010
    const Touch* first = nullptr;
    float share = 0, facing = 0;
    for (const Touch& touch : touches) {
        const Contact& contact = touch.m_contact;
        const float its_facing = dot(contact.m_normal, direction), further = canonical(contact.m_share - share);
        const bool nearer = static_cast<uint32_t>(whole(further)) > 0xB4000000u;
        if (first && !nearer && !(whole(further) < kHardlyAny && its_facing < facing)) continue;
        first = &touch, share = contact.m_share, facing = its_facing;
    }
    return first;
}

// The flattest of those that are flat enough; of two as flat, the nearer.
const Touch* ground_of(std::span<const Touch> touches, const Vector3& down, float flattest) {   // @ 0x00544E8C
    const Touch* ground = nullptr;
    float best = 0;
    for (const Touch& touch : touches) {
        const Contact& contact = touch.m_contact;
        if (crt::gt_or_nan(dot(against(down), contact.m_toward), flattest)) continue;
        const float flat = dot(down, contact.m_toward);
        if (ground && !crt::gt_or_nan(flat, best) && !(flat == best && contact.m_share < ground->m_contact.m_share)) continue;
        ground = &touch, best = flat;
    }
    return ground;
}

void let_go(Touch& ground) {
    ground.m_collider = {};
    ground.m_contact.m_says = 0;
}

// Something met: if the thing is in it, it gets the speed that brings it out again by the end of the step.
void meet(const Touch& touch, const MoveRound& round, MoveListener* listener) {   // @ 0x005430EC
    MoveState& state = round.m_state;
    const MoveOptions& options = round.m_options;
    const MoveStep& step = round.m_step;
    const bool last = state.m_round + 1 == options.m_rounds;
    const auto layers = [&] { return touch.m_collider ? touch.m_collider->m_layers : uint16_t{0}; };   // FIX (A): the original reads through null
    if (!listener || listener->touched(touch, round)) {
        const float share = touch.m_contact.m_share;
        if (!crt::ge_or_nan(share, step.m_margin_share) && layers() & (last ? options.m_pushing_last : options.m_pushing)) {
            const Vector3& toward = touch.m_contact.m_toward;
            const float into = canonical(dot(scaled(step.m_far_way, step.m_margin_share - share), toward));
            if (whole(into) > 0x3727C5AC) {          // 0.00001
                const Vector3 out = against(toward);
                const float needed = into / round.m_motion.m_seconds, has = dot(plus(state.m_way_speed, state.m_carried_speed), out);
                if (!crt::ge_or_nan(has + 0x1p-23f, needed)) state.m_carried_speed = plus(state.m_carried_speed, scaled(out, needed - has));
            }
        }
    }
    if (state.m_count < state.m_touches.size()) state.m_touches[state.m_count++] = touch;   // FIX (A): the original writes past the end
    state.m_touched_layers |= layers();
}

// One round: up to what is met first, or all the way.
void go(const MoveOptions& options, const Motion& motion, const MoveStep& step, MoveState& state, MoveListener* listener) {   // @ 0x005440AC
    WayTouches met(step.m_far_way);
    if (!(whole(motion.m_seconds) < kHardlyAny) && !(whole(dot(step.m_way, step.m_way)) < kHardlyAny)) {
        Shape* const shape = state.m_thing ? state.m_thing->m_shape.get() : nullptr;
        bool any = false;
        if (shape) {                                 // FIX (A): the original reads through null, here and without a level
            const Matrix place = place_turn_and_scale(minus(motion.m_place, step.m_margin), motion.m_angles, {1, 1, 1});
            const auto look_in = [&](Space& space) { any |= space.test_way(options.m_layers, *shape, place, plane::xy(step.m_far_way), &met); };
            for (uint32_t i = 0; i < options.m_other_spaces; ++i) look_in(*options.m_spaces[i]);
            if (options.m_in_level && g_level_shapes) look_in(g_level_shapes->m_space);
        }
        sort(met.m_touches.data(), met.m_touches.data() + met.m_count, [](const Touch& a, const Touch& b) { return a.m_contact.m_share < b.m_contact.m_share; });

        if (const Touch* const first = any ? first_of(met.all(), step.m_direction) : nullptr) {
            const Touch* ground = first;
            if (options.m_all_contacts) ground = ground_of(met.all(), options.m_down, motion.m_flattest);
            else if (crt::gt_or_nan(dot(against(options.m_down), first->m_contact.m_toward), motion.m_flattest)) ground = nullptr;
            if (ground) state.m_ground = *ground;

            state.m_place = motion.m_place;
            const float share = canonical(at_least_nothing(first->m_contact.m_share - step.m_margin_share) / (1.0f - step.m_margin_share));
            if (!plane::near(share, 0, 1e-5f)) {
                state.m_place = plus(state.m_place, scaled(step.m_way, share));
                state.m_seconds_left = canonical(at_least_nothing(1.0f - share) * motion.m_seconds);
            }
            const MoveRound round{met.all(), options, motion, step, state};
            if (!options.m_all_contacts) meet(*first, round, listener);
            else for (const Touch& touch : round.m_touches) meet(touch, round, listener);
        } else {
            state.m_place = plus(state.m_place, step.m_way);
            state.m_seconds_left = 0;
        }
        if (state.m_ground.m_collider && options.m_leaves_ground && shape) {
            const Bounds3 box = shape->box(shape->m_place);
            const float x = state.m_ground.m_contact.m_at.x;
            if (x < box.least.x + state.m_place.x || crt::gt_or_nan(x, box.most.x + state.m_place.x)) let_go(state.m_ground);
        }
    }
    if (listener) listener->round_done({met.all(), options, motion, step, state});
}

MoveStep step_of(const Motion& motion, const MoveState& state, float margin, bool begins) {
    MoveStep step;
    const float seconds = motion.m_seconds;
    Vector3 carried;
    if (begins) {
        const float a_second = 1.0f / seconds;
        step.m_own = plus(scaled(motion.m_speed, seconds), scaled(scaled(motion.m_added, 0.5f), seconds * seconds));
        step.m0C = scaled(motion.m40, a_second);
        step.m_carried_speed = scaled(motion.m_carried, a_second);
        carried = motion.m_carried;
    } else {
        step.m_own = scaled(state.m_way_speed, state.m_seconds_left);
        step.m0C = step.m_carried_speed = state.m_carried_speed;
        carried = scaled(state.m_carried_speed, state.m_seconds_left);
    }
    step.m_carried_length = length_of(step.m_carried_speed);
    step.m_way = plus(step.m_own, carried);
    step.m_length = length_of(step.m_way);
    if (whole(step.m_length) > kHardlyAny) step.m_direction = scaled(step.m_way, 1.0f / step.m_length);
    step.m_margin = scaled(step.m_direction, margin);
    step.m_far_way = plus(step.m_way, step.m_margin);
    step.m_far_length = canonical(step.m_length + margin);
    step.m_margin_share = canonical(margin / step.m_far_length);
    return step;
}

}  // namespace

Moved move(const MoveOptions& options, const Motion& motion, MoveState* kept, MoveListener* listener) {
    MoveState state;
    const bool goes_on = kept && kept->m_goes_on;
    if (goes_on) {
        state = *kept;
        let_go(state.m_ground);
    } else {
        state.m_goes_on = true;
        state.m_carried_speed = scaled(motion.m_carried, 1.0f / motion.m_seconds);
        state.m_way_speed = plus(plus(motion.m_more_speed, motion.m_speed), scaled(scaled(motion.m_added, 0.5f), motion.m_seconds));
        state.m_speed = plus(motion.m_speed, scaled(motion.m_added, motion.m_seconds));
    }
    state.m_thing = options.m_thing;
    state.m_round = 0;
    state.m_place = motion.m_place;
    state.m_angles = motion.m_angles;
    state.m_seconds_left = motion.m_seconds;

    for (; state.m_round < options.m_rounds; ++state.m_round) {
        // 0x00543718: the carried speed's z isn't looked at.
        const Vector3 carried{state.m_carried_speed.x, state.m_carried_speed.y, 0};
        if (hardly_any(carried, 0.001f) && hardly_any(state.m_way_speed, 0.001f)) {
            state.m_carried_speed = state.m_way_speed = kNothing;
            ++state.m_round;
            break;
        }
        if (whole(state.m_seconds_left) < kHardlyAny) {
            ++state.m_round;
            break;
        }
        MoveOptions its = options;
        if (state.m_round + 1 < options.m_rounds) its.m_all_contacts = false;
        Motion rest = motion;
        if (state.m_round != 0) {
            rest.m_seconds = state.m_seconds_left;
            rest.m_place = state.m_place;
            rest.m_angles = state.m_angles;
            rest.m_carried = scaled(state.m_carried_speed, state.m_seconds_left);
            rest.m_speed = state.m_speed;
        }
        go(its, rest, step_of(rest, state, options.m_margin, state.m_round == 0 && !goes_on), state, listener);
    }
    if (listener) listener->done(options, motion, state);

    // The rest of the way, whatever is there.
    const Vector3 speed = plus(state.m_carried_speed, state.m_way_speed);
    if (!(whole(state.m_seconds_left) < kHardlyAny) && !hardly_any(speed, 1e-5f)) {
        const float longest = nominal_step() * (options.m_rounds <= 1 ? 1.5f : 1.0f);
        Vector3 way = scaled(speed, crt::ge_or_nan(longest, state.m_seconds_left) ? state.m_seconds_left : longest);
        const float squared = dot(way, way);
        if (state.m_count > 1 && !state.m_ground.m_collider && !(state.m_touched_layers & kGeneric) && whole(squared) > 0x41C80000)   // 25
            way = scaled(way, 5.0f / std::sqrt(squared));
        state.m_place = plus(state.m_place, way);
    }
    if (kept) *kept = state;
    return {state.m_place, state.m_speed, kNothing};
}

}  // namespace msr::game
