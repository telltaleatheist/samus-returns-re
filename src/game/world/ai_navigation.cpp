#include "game/world/ai_navigation.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/collision/plane.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_path_following.h"
#include "game/world/ai_steering.h"
#include "game/world/ai_within_path.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/life_component.h"
#include "game/world/model_joint.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassAINavigationComponent::s_class = a_class<CCharClassAINavigationComponent, CCharClassComponent>("CCharClassAINavigationComponent");
constinit CClass CAINavigationComponent::s_class = a_class<CAINavigationComponent, CComponent>("CAINavigationComponent");

namespace {
using LooksUp = CCharClassAINavigationComponent::LooksUp;
constexpr Choices<LooksUp>::Choice kLooksUpNames[] = {
    {"VerticalRotationToMovement", LooksUp::kAsItGoes},
    {"InvertVerticalRotationToMovement", LooksUp::kTheOtherWay},
    {"PositiveVerticalRotationToMovement", LooksUp::kUp},
    {"NegativeVerticalRotationToMovement", LooksUp::kDown},
    {"HorizontalRotationToMovement", LooksUp::kHorizontal},
};
constexpr Choices<LooksUp> kLooksUp{kLooksUpNames, LooksUp::kNever};

float length(const Vector2& way) { return canonical(std::sqrt(canonical(way.x * way.x + way.y * way.y))); }
Vector2 between(const Vector3& from, const Vector3& to) { return {canonical(to.x - from.x), canonical(to.y - from.y)}; }

// Of length 1, or none.
Vector2 direction(const Vector2& way) {
    const float its = length(way);
    return its != 0 ? Vector2{canonical(way.x / its), canonical(way.y / its)} : way;
}

template <class T>
void take_one(std::optional<T>& kept, const std::optional<T>& given, bool all) {
    if (all || given) kept = given;
}
}  // namespace

void CCharClassAINavigationComponent::declare(Declare<CCharClassAINavigationComponent>& d) {
    using C = CCharClassAINavigationComponent;
    d.choice<&C::m_looks_up, kLooksUp>("m_eFollowPathRotationMode", "None");
    d.property<&C::m_full_look_up_at>("m_fFollowPathVerticalRotationDist", 150.0f);
    d.property<&C::m_most_look_up>("m_fFollowPathVerticalRotationFactor", 1.0f);
    d.property<&C::m_reached_at>("m_fFollowPathTargetReachedDistance", 25.0f);
    d.property<&C::m_looks_ahead>("m_fFollowPathLookAhead", 120.0f);
}
void CAINavigationComponent::declare(Declare<CAINavigationComponent>&) {}

void NavigationMode::step(float) {
    if (m_order.look) m_look = *m_order.look;
    if (m_order.how_much) m_how_much = *m_order.how_much;
    if (m_order.when_there) m_when_there = *m_order.when_there;
}

void NavigationMode::is_there_now() {
    if (!m_when_there) return;
    m_when_there(*m_entity);
    m_when_there = nullptr;
}

void NavigationMode::take(const NavigationOrder& order, bool all) {
    take_one(m_order.look, order.look, all);
    take_one(m_order.how_much, order.how_much, all);
    take_one(m_order.when_there, order.when_there, all);
}

bool NavigationMode::may_go(const Vector3&, const Vector3& to, Vector3* out) const {
    *out = to;
    return true;
}

void StandingMode::take(const NavigationOrder& order, bool all) {
    NavigationMode::take(order, all);
    if (order.kind != Kind::kStand) return;
    take_one(m_to_stand.how_much, order.how_much, all);
    take_one(m_to_stand.place, order.place, all);
}

// One that goes by its settings' speed slows down so that it gets there in this step; each other goes as it is told.
void StandingMode::step(float delta) {
    NavigationMode::step(delta);
    if (m_to_stand.place) m_place = *m_to_stand.place;
    const CComponent* const ai = m_entity->way(Way::kAI);
    if (!ai || !ai->goes_by_motion_speed()) {
        m_how_much = m_to_stand.how_much.value_or(1.0f);
    } else if (const auto* const movement = dynamic_cast<const CMovementComponent*>(m_entity->way(Way::kMovement))) {   // FIX (A): without one the original reads through null
        const float far = length(between(m_entity->place.place(), m_place)), speed = movement->CMovementComponent::motion_speed();
        if (canonical(m_how_much * canonical(speed * delta)) > far) m_how_much = canonical(canonical(far / delta) / speed);
    }
    if (plane::near(m_how_much, 0, 0.001f)) is_there_now();
}

// One that would go past the place ends there.
bool StandingMode::may_go(const Vector3& from, const Vector3& to, Vector3* out) const {
    if (!NavigationMode::may_go(from, to, out)) return false;
    const Vector2 before = direction(between(from, m_place)), after = direction(between(to, m_place));
    if (std::bit_cast<uint32_t>(canonical(before.x * after.x + before.y * after.y)) > 0xBF7AE148) *out = m_place;   // below -0.98
    return true;
}

void CAINavigationComponent::pre_begin_play() {
    if (m_modes.empty()) {
        m_modes.push_back(std::make_unique<StandingMode>());
        m_modes.push_back(std::make_unique<FollowingMode>());
        m_modes.push_back(std::make_unique<WithinMode>());
        m_modes.push_back(std::make_unique<SteeringMode>());
    }
    for (const auto& each : m_modes) each->m_entity = entity, each->m_its = dynamic_cast<const CCharClassAINavigationComponent*>(settings);
    m_next = Kind::kStand;
    if (!m_is_stepping) change_mode();
}

void CAINavigationComponent::renew() {
    CComponent::renew();
    m_is_held = false;
    m_next = Kind::kStand;
    if (!m_is_stepping) change_mode();
}

void CAINavigationComponent::change_mode() {
    const Kind to = m_next;
    m_next = Kind::kNone;
    if (m_mode && m_mode->m_kind == to) return;
    const auto found = std::ranges::find(m_modes, to, [](const auto& each) { return each->m_kind; });
    if (found == m_modes.end()) return;
    NavigationMode* const before = m_mode;
    if (before) before->ends(to);
    m_mode = found->get();
    m_mode->begins(before ? before->m_kind : Kind::kNone);
}

// One after the other in the same step, each with all of its time, but no more than ten.
void CAINavigationComponent::step_modes(float delta) {
    m_is_stepping = true;
    for (int count = 0; m_mode && count < 10; ++count) {
        m_mode->step(delta);
        if (m_next == Kind::kNone) break;
        change_mode();
    }
    m_is_stepping = false;
}

void CAINavigationComponent::order(const NavigationOrder& given, bool all) {
    m_has_order = true;
    if (given.kind == Kind::kAny || given.kind == Kind::kNone) {
        if (m_mode) m_mode->take(given, all);
    } else {
        const auto found = std::ranges::find(m_modes, given.kind, [](const auto& each) { return each->m_kind; });
        if (found != m_modes.end()) (*found)->take(given, all);
        m_next = given.kind;
        if (!m_is_stepping) change_mode();
    }
    if (given.look) m_look = *given.look;
}

void CAINavigationComponent::turned(const Vector3& angles) {
    NavigationOrder looks;
    looks.look = Vector3{angles.y > 0 ? 1.0f : -1.0f, 0, 0};
    looks.kind = Kind::kNone;
    order(looks, false);
}

void CAINavigationComponent::hold() {
    m_is_held = true;
    const auto* const life = dynamic_cast<const CLifeComponent*>(entity->way(Way::kLife));
    if (life && life->m_state == CLifeComponent::State::kDead) {
        m_joint = StringId("");
        return;
    }
    const ActionCall::Span* const tag = entity->way(Way::kModelUpdater) ? action_tag(*entity, "Ignore AI Navigation") : nullptr;
    if (!tag) {
        m_is_held = false;
        return;
    }
    static const uint32_t kJoint = name_hash("SpeedSampleNode");
    String name;
    if (!tag->arguments || !tag->arguments->get(kJoint, &name) || !*name.c_str() || StringId(name.c_str()) == m_joint) return;
    m_joint = StringId(name.c_str());
    place_of_joint(*entity, m_joint, &m_joint_at);
    m_held_for = 0;
}

// The dead stay where they are, and so does one whose action has the tag "Ignore AI Navigation"; they look to the side that they looked to.
void CAINavigationComponent::step(float delta) {
    CComponent::step(delta);
    if (!m_has_order) return;
    const bool is_named = *m_joint.c_str(), was_held = m_is_held;
    if (is_named) m_held_for = canonical(m_held_for + delta);
    hold();
    if (was_held && !m_is_held) {
        Vector3 speed{0, 0, 0};
        if (*m_joint.c_str()) {
            Vector3 now{0, 0, 0};
            place_of_joint(*entity, m_joint, &now);
            speed = {canonical(canonical(now.x - m_joint_at.x) / m_held_for), canonical(canonical(now.y - m_joint_at.y) / m_held_for), canonical(canonical(now.z - m_joint_at.z) / m_held_for)};
            m_joint = StringId("");
        }
        if (m_mode) m_mode->released(speed);
    }
    if (m_is_held) {
        m_place = entity->place.place();
        m_way = {0, 0, 0}, m_how_much = 0;
        m_look = {m_look.x > 0 ? 1.0f : -1.0f, 0, 0};
    } else {
        step_modes(delta);
        if (!m_mode) return;
        m_place = m_mode->m_place;
        const Vector2 way = between(entity->place.place(), m_place);
        const float far = length(way), by = canonical(1.0f / far);
        m_way = far != 0 ? Vector3{canonical(way.x * by), canonical(way.y * by), 0} : Vector3{way.x, way.y, 0};
        m_look = m_mode->m_look, m_how_much = m_mode->m_how_much;
    }
    auto* const movement = dynamic_cast<CEnemyMovement*>(entity->way(Way::kMovement));
    if (movement) movement->ask_to_go(&m_way, &m_look, &m_how_much);   // FIX (A): without one the original reads through null
}

const NavigationMode* CAINavigationComponent::mode(Kind kind) const {
    for (const auto& each : m_modes)
        if (each->m_kind == kind) return each.get();
    return nullptr;
}

CAINavigationComponent* navigation_of(const CEntity& entity) { return dynamic_cast<CAINavigationComponent*>(entity.way(Way::kAINavigation)); }

}  // namespace msr::game
