// What is seen of an entity goes to where it is bit by bit. docs/smoothing.md.
#include "game/world/interpolation_component.h"

#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_tree.h"
#include "game/math/angles.h"
#include "game/reflection/declare.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/movement.h"

namespace msr::game {

using crt::canonical;

namespace {

constexpr float kTurn = 0x1.921fb6p+2f;
const StringId& kType() { static const StringId its("Type"); return its; }
const StringId& kSpeed() { static const StringId its("Interpolation Speed"); return its; }

Vector3 clean(const Vector3& of) { return {canonical(of.x), canonical(of.y), canonical(of.z)}; }
Vector3 some_of(const Vector3& from, const Vector3& to, float share) { return clean(along(from, to, share)); }
float in_all(const Vector3& a, const Vector3& b) { return canonical(canonical(canonical(a.x * b.x) + canonical(a.y * b.y)) + canonical(a.z * b.z)); }

// The angles with whole turns more or less, so that they are nearest to `to`. A slip that is kept: a turn more for z goes to y. @ 0x00243810
Vector3 nearest(const Vector3& to, const Vector3& angles) {
    Vector3 its{nearest_turn(angles.x, to.x), nearest_turn(angles.y, to.y), nearest_turn(angles.z, to.z)};
    if (its.z > angles.z) its.z = angles.z, its.y = canonical(its.y + kTurn);
    return its;
}

// If they have to be found in the matrix first, the entity knows them from then on, also one that is only looked at here.
Vector3 own_angles(const CEntity& entity) { return const_cast<CEntity&>(entity).place.angles(); }

}  // namespace

constinit CClass CInterpolationComponent::s_class = a_class<CInterpolationComponent, CComponent>("CInterpolationComponent");
constinit CClass CPlayerInterpolation::s_class = a_class<CPlayerInterpolation, CInterpolationComponent>("CPlayerInterpolation");

void CInterpolationComponent::renew() {
    CComponent::renew();
    m_turn_speed = m_speed = 1.0f;
    m_how_turned = m_how_turned_after = m_how = m_how_after = How::kBetweenSteps;
    m_place_seconds = m_turn_seconds = 0;
    m_turns_since = -1;
    m_depth_seconds = m_depth = 0;
}

void CInterpolationComponent::ease_place_for(float seconds, float speed) {
    if (m_how != How::kEased) m_how_after = m_how, m_how = How::kEased, m_place_seconds = seconds;
    m_speed = speed;
}

void CInterpolationComponent::happened(int16_t kind, NamedValues& with) {
    static const StringId kTime("Time");
    if (kind != 21 && kind != 22) return;
    // FIX (A): what isn't said is 0, where the original takes what its stack holds.
    int32_t type = 0;
    float seconds = 0, speed = 0;
    with.get(kType().hash(), &type);
    with.get_number(kTime, &seconds);
    with.get_number(kSpeed(), &speed);
    const bool turns = kind == 22;
    How &how = turns ? m_how_turned : m_how, &after = turns ? m_how_turned_after : m_how_after;
    if (how != How(type)) (turns ? m_turn_seconds : m_place_seconds) = seconds, after = how, how = How(type);
    (turns ? m_turn_speed : m_speed) = speed;
}

// FIX (A): the numbers themselves, where the original hands over where they are.
int32_t CInterpolationComponent::call(FunctionCall& given) {
    static const StringId kPlace("Pos"), kAngles("Ang");
    Vector3* const its = given.function == kPlace ? &m_place : given.function == kAngles ? &m_angles : nullptr;
    if (!its) return CComponent::call(given);
    if (!given.m30) return given.arguments.write(its, sizeof *its) == sizeof *its;
    Vector3 to;
    if (given.arguments.read(&to, sizeof to) != sizeof to) return 0;
    *its = to;
    return 1;
}

float CInterpolationComponent::between_steps() const {
    const auto* const moves = static_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    if (!moves) return 1.0f;                         // FIX (A): the original reads through null
    float begun = canonical(moves->stepped_at * 0x1.dffffep+4f);     // 30; in the game's first moments it is slower
    if (std::bit_cast<int32_t>(begun) > 0x3F800000) begun = 1.0f;
    const float each = moves->interval > 0 ? moves->interval : 0x1.11111p-5f;   // 1/30
    const float share = canonical(canonical(canonical(canonical(game_entities().game_time() - moves->stepped_at) / each) * begun) * entity->time_factor());
    return share > 1.0f ? 1.0f : share;
}

void CInterpolationComponent::step(float delta) {
    const bool has_stepped = m_has_stepped;
    m_has_stepped = true;
    CComponent::step(delta);
    for (float* const left : {&m_place_seconds, &m_turn_seconds}) {
        if (!(*left > 0)) continue;
        *left = canonical(*left - delta);
        if (*left < 0) *left = 0, m_how = m_how_after;    // both times for the place, as in the original
    }
    if (m_depth_seconds > 0) {
        m_depth_seconds = canonical(m_depth_seconds - delta);
        if (!(m_depth_seconds > 0)) m_depth_seconds = 0;
    }
    const auto* const moves = static_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    Vector3 to = entity->place.place(), from = moves && has_stepped ? moves->origin : to;   // FIX (A): the original reads through null without a movement
    if (0 < m_depth_seconds) from.z = to.z = m_depth;
    const float between = between_steps();
    step_place(delta, between, from, to);
    if (step_turn(delta, between)) m_angles = within_half_turn(m_angles);
}

void CInterpolationComponent::step_place(float delta, float between, const Vector3& from, const Vector3& to) {
    static const StringId kTag("Interpolate Position");
    const CAnimationComponent* const plays = animation_of(*entity);
    NamedValues* const asked = plays ? plays->tag(kTag) : nullptr;
    How how = m_how;
    float speed = m_speed;
    if (asked) {
        int32_t type = 0;
        speed = 1.0f;
        asked->get(kType().hash(), &type);
        how = How(type);
        if (how == How::kEased) asked->get_number(kSpeed(), &speed);
    }
    if (how == How::kEased) {
        m_place = some_of(m_place, to, canonical(speed * delta));
    } else if (how == How::kBetweenSteps) {
        const auto* const moves = static_cast<const CMovementComponent*>(entity->way(Way::kMovement));
        m_place = !moves || moves->interval == 0 ? entity->place.place() : some_of(from, to, between);
    } else if (how == How::kAtOnce) {
        m_place = to;
    }
}

// Where the way to there is over a quarter, about, a tag may say to which side it goes round: 0, y grows; 1, it shrinks.
Vector3 CInterpolationComponent::around_as_asked(Vector3 to, const Vector3& from, const NamedValues* asked) const {
    static const StringId kDirection("Direction");
    const float apart = in_all(from, to);
    to = nearest(from, to);
    if (!(apart < 0)) return to;
    int32_t direction = 0;
    const_cast<NamedValues*>(asked)->get(kDirection.hash(), &direction);
    direction &= 0xFF;
    if (direction > 1) return to;
    to.y = within_half_turn(to.y);
    if (direction == 0 && from.y > to.y) to.y = canonical(to.y + kTurn);
    if (direction == 1 && from.y < to.y) to.y = canonical(to.y - kTurn);
    return to;
}

bool CInterpolationComponent::step_turn(float delta, float between) {
    static const StringId kTag("Interpolate Rotation"), kTagInAction("Interpolate Rotation in Action");
    const auto* const moves = static_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    Vector3 to = entity->place.angles();
    const Vector3 from = moves ? moves->origin_angles : to;
    const auto near_from = [](float angle, float before) { return within_half_turn(canonical(before + within_half_turn(canonical(angle - before)))); };
    to = {near_from(to.x, from.x), near_from(to.y, from.y), near_from(to.z, from.z)};

    const CAnimationComponent* const plays = animation_of(*entity);
    NamedValues* const asked = plays ? plays->tag(kTag) : nullptr;
    How how = m_how_turned;
    if (asked) {
        int32_t type = 0;
        asked->get(kType().hash(), &type);
        how = How(type);
    } else if (NamedValues* const in_action = plays ? plays->tag(kTagInAction) : nullptr) {
        const float share = canonical(delta * 25.0f);
        m_angles = some_of(m_angles, around_as_asked(to, m_angles, in_action), share > 1.0f ? 1.0f : share);
        return true;
    } else {
        m_turns_since = -1;
    }

    if (how == How::kEased) {
        float speed = 0;
        if (asked) {
            to = around_as_asked(to, m_angles, asked);
            asked->get_number(kSpeed(), &speed);
        } else {
            to = nearest(m_angles, to);
        }
        m_angles = some_of(m_angles, to, canonical((speed > 0 ? speed : m_turn_speed) * delta));
    } else if (how == How::kBetweenSteps) {
        to = nearest(from, to);
        const float rest = canonical(1.0f - between);
        const auto some = [&](float a, float b) { return canonical(canonical(a * rest) + canonical(b * between)); };
        m_angles = {some(from.x, to.x), some(from.y, to.y), some(from.z, to.z)};
    } else if (how == How::kAtOnce) {
        m_angles = nearest(from, to);
    } else if (how == How::kInAction && asked) {
        CAnimatedNode* node = nullptr;
        const ActionCall::Span* const span = plays->m_tree->tag(kTag, &node);
        if (!span) return false;
        if (m_turns_since != span->first) m_turns_since = span->first, m_turns_from = m_angles;
        to = around_as_asked(to, m_turns_from, asked);
        const float share = canonical(float(node->m_playing.m14 - m_turns_since) / float(span->last - m_turns_since)), twice = canonical(share * 2.0f);
        const float eased = std::bit_cast<int32_t>(share) < 0x3F000000 ? canonical(twice * share)
                                                                      : canonical(canonical(canonical(share * 4.0f) - canonical(twice * share)) - 1.0f);
        m_angles = some_of(m_turns_from, to, eased);
    }
    return true;
}

// --- who looks at it ---

CInterpolationComponent* interpolation_of(const CEntity& entity) { return dynamic_cast<CInterpolationComponent*>(entity.way(Way::kInterpolation)); }

Vector3 seen_place(const CEntity& entity) {
    const CInterpolationComponent* const its = interpolation_of(entity);
    return its ? its->m_place : entity.place.place();
}

Vector3 shown_place(const CEntity& entity) {
    const CInterpolationComponent* const its = interpolation_of(entity);
    return its && its->enabled() ? its->m_place : entity.place.place();
}

Vector3 shown_angles(const CEntity& entity) {
    const CInterpolationComponent* const its = interpolation_of(entity);
    return its && its->enabled() ? its->m_angles : own_angles(entity);
}

bool shows_its_turn(const CEntity& entity, float within) {
    const float is = own_angles(entity).y, seen = shown_angles(entity).y;
    return canonical(is - within) <= seen && seen <= canonical(is + within);
}

}  // namespace msr::game
