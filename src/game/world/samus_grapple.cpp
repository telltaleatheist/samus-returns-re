// Samus moves by what her Grapple Beam holds: she pulls at a block with her feet on the ground. docs/grapple-beam.md, "She pulls".
#include <cmath>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/collision/plane.h"
#include "game/combat/guns.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/math/vector2.h"
#include "game/world/action_tags.h"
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

float sign(float of) { return static_cast<float>((of > 0) - (of < 0)); }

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
    return point && point->kind() >= GrappleKind::kMovable;
}

void CSamusMovement::begin_grapple() {
    const CGrappleBeamComponent* const beam = grapple_beam();
    CGrapplePointComponent* const point = beam ? beam->held() : nullptr;
    if (!point) return;
    m_grapple.m_point = ObjectRef(point);
    m_grapple.m_has_finished = false;
    m_grapple.m_stage = 0;
    if (on_ground) begin_pulling();
}

void CSamusMovement::step_grapple(StepFrame& frame) {
    step_usual(frame);
    if (!grapple_point()) return;
    const CGrappleBeamComponent* const beam = grapple_beam();
    if (!action_has(*entity, "Grapple") || !beam || !beam->holds()) finish_pull(frame);   // @ 0x005B2F70
    else if (m_grapple.m_pulls) step_pulling(frame);
}

void CSamusMovement::leave_grapple() {
    if (m_moves_as != MovesAs::kGrapples) return;
    end_pull();
    ask_for(MovesAs::kUsual);
    m_grapple.m_point.clear();
}

void CSamusMovement::end_pull() {
    m_grapple.m_pulls = false;
    if (auto* const hers = dynamic_cast<CAimComponent*>(entity->way(Way::kAim))) hers->turn_off(false);
}

void CSamusMovement::finish_pull(StepFrame& frame) {
    if (CGrapplePointComponent* const point = grapple_point()) point->pull_ends(m_grapple.m_has_finished);
    if (!m_grapple.m_has_finished) relax_from_pull(frame);
    look = {frame.to.angles().y < 0 ? -1.0f : 1.0f, 0, 0};
    if (CGrappleBeamComponent* const beam = grapple_beam()) beam->let_go(), beam->rest();
    leave_grapple();
}

void CSamusMovement::relax_from_pull(StepFrame& frame) {
    static const StringId kFall("fall"), kRelax("relaxshot");
    CAnimationComponent* const its = animation_of(*entity);
    frame.turn = scale_matrix(1, 1, 1);
    frame.to.take_angles({0, frame.to.angles().y, 0});
    if (!in_air) {
        if (!its || !action_has(*entity, "Grapple")) return;
        const bool with_gun = its->m_tree->plays("shot", false) || its->m_tree->plays("wide", false);
        its->play(with_gun ? kRelax : its->m_default, -1.0f, kAgain);
        return;
    }
    if (its) its->play(kFall, 0, kOnlyAfter | 0x400);
    const CSamusGunComponent* const hers = own_gun();
    const float most = canonical((hers && hers->is_in_spin() ? spin_x : air_run_x) * 2.0f), now = std::fabs(speed.x);
    set_speed({canonical((most < now ? most : now) * sign(speed.x)), speed.y, speed.z});
}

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
    const CGrapplePointComponent& point = *grapple_point();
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
    if (m_grapple.m_stage != stage) point.pulled_at(*entity, stage), m_grapple.m_stage = stage;
    if (stage == 3) {                                // it is off
        constexpr float kShort = 350;
        m_grapple.m_has_finished = true;
        if (CGrappleBeamComponent* const beam = grapple_beam()) beam->shorten(kShort);
        return finish_pull(frame);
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
