#include "game/world/ai_states.h"

#include <algorithm>
#include <cmath>

#include "crt/arm_float.h"
#include "game/behavior/behavior_tree.h"
#include "game/reflection/declare.h"
#include "game/world/ai_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/attack.h"
#include "game/world/attack_turns.h"
#include "game/world/entity.h"
#include "game/world/life_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CAIBaseState::s_class = a_class<CAIBaseState, CTypedObject>("CAIBaseState");
constinit CClass CAIInitialState::s_class = a_class<CAIInitialState, CAIBaseState>("CAIInitialState");
constinit CClass CAIState::s_class = a_class<CAIState, CAIBaseState>("CAIState");
constinit CClass CAIIdleState::s_class = a_class<CAIIdleState, CAIState>("CAIIdleState");
constinit CClass CAIBehaviorTreeState::s_class = a_class<CAIBehaviorTreeState, CAIState>("CAIBehaviorTreeState");

void CAIBaseState::declare(Declare<CAIBaseState>&) {}
void CAIInitialState::declare(Declare<CAIInitialState>&) {}
void CAIState::declare(Declare<CAIState>&) {}
void CAIIdleState::declare(Declare<CAIIdleState>&) {}
void CAIBehaviorTreeState::declare(Declare<CAIBehaviorTreeState>&) {}

void CAIBaseState::belong_to(CEntity& creature) {
    m_name = String(own_name());
    m_entity = &creature;
}

void CAIState::step(float delta) { m_for = canonical(m_for + delta); }

bool is_dead(const CEntity* entity) {
    const auto* const life = entity ? dynamic_cast<const CLifeComponent*>(entity->way(Way::kLife)) : nullptr;
    return life && life->m_state == CLifeComponent::State::kDead;
}

// The last that holds counts, also when it names none.
void CAIState::choose_next() {
    const auto* const ai = dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI));
    if (ai && (ai->m_ignored || ai->shown_placeholder())) m_next = m_when_ignored;
    if (is_dead(target_of(*m_entity))) m_next = m_when_target_dead;
    if (is_dead(m_entity)) m_next = m_when_dead;
}

void CAIIdleState::step(float delta) {
    constexpr float kHardly = 0x1.a36e2ep-14f;                    // 0.0001, from 0x0025CC58
    CAIState::step(delta);
    CAINavigationComponent* const navigation = navigation_of(*m_entity);
    if (!navigation) return;
    const Vector3 at = m_entity->place.place();
    NavigationOrder stand;
    stand.kind = NavigationOrder::Kind::kStand;
    stand.how_much = 0.0f;
    stand.place = at;
    stand.look = Vector3{1, 0, 0};
    if (const CEntity* const target = target_of(*m_entity)) {
        const Vector3 its = target->place.place(), to{canonical(its.x - at.x), canonical(its.y - at.y), canonical(its.z - at.z)};
        const float by = canonical(1.0f / canonical(canonical(std::sqrt(to.x * to.x + to.y * to.y + to.z * to.z)) + kHardly));
        stand.look = Vector3{canonical(to.x * by), canonical(to.y * by), canonical(to.z * by)};
    }
    navigation->order(stand, true);
}

void CAIIdleState::choose_next() {
    CAIState::choose_next();
    m_next = m_after;
}

CAIBehaviorTreeState::CAIBehaviorTreeState() = default;
CAIBehaviorTreeState::~CAIBehaviorTreeState() = default;

void CAIBehaviorTreeState::prepare() {
    const auto* const ai = dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI));
    const auto* const its = ai ? dynamic_cast<const CCharClassBehaviorTreeAIComponent*>(ai->own()) : nullptr;
    if (!its || !*its->m_tree.c_str() || !g_behavior_tree_files) return;
    m_tree = g_behavior_tree_files->make(its->m_tree);
    if (m_tree) m_tree->belong_to(m_entity);
}

void CAIBehaviorTreeState::begins(CAIBaseState* before) {
    CAIState::begins(before);
    if (m_tree) m_tree->begin();
    const auto* const ai = dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI));
    const auto* const its = ai ? dynamic_cast<const CCharClassBehaviorTreeAIComponent*>(ai->own()) : nullptr;
    if (its && its->m_chooses_ahead && its->m_all_choose) attack_turns().choose();
}

void CAIBehaviorTreeState::step(float delta) {
    CAIState::step(delta);
    if (m_tree) m_tree->step(delta);
}

void CAIBehaviorTreeState::happened(int16_t kind, NamedValues* arguments) {
    if (m_tree) m_tree->happened(kind, arguments);
}

void CAIBehaviorTreeState::ends(CAIBaseState* next) {
    CAIState::ends(next);
    if (m_tree) m_tree->stop();
}

CAttack* CAIBehaviorTreeState::choose_attack() const {
    const auto* const ai = dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI));
    const auto* const its = ai ? dynamic_cast<const CCharClassBehaviorTreeAIComponent*>(ai->own()) : nullptr;
    if (!its || !its->m_chooses_ahead) return nullptr;
    AttackAsked asked{.m_own = m_entity, .m_done = &ai->m_done};
    const CEntity* const target = its->m_uses_target_place ? target_of(*m_entity) : nullptr;
    if (target) asked.m_far = asked.m_near = ai->distance_for_attacks(*target);
    return ai->choose_attack(asked, false);
}

CAIBaseState* AIStateMachine::add(std::unique_ptr<CAIBaseState> state) {
    const auto known = std::ranges::find(m_states, state->get_class(), [](const auto& each) { return each->get_class(); });
    return (known != m_states.end() ? *known : m_states.emplace_back(std::move(state))).get();
}

void AIStateMachine::change_to(CAIBaseState* state) {
    CAIBaseState* const now = m_now.get();
    if (!state || now == state) return;
    m_before = Handle<CAIBaseState>(now);
    if (now) now->ends(state);
    m_now = Handle<CAIBaseState>(state);
    state->begins(m_before.get());
}

// One after the other in the same step, each with all of its time, but no more than ten.
void AIStateMachine::step(float delta) {
    if (!m_now) change_to(m_first.get());
    for (int count = 0; m_now && count < 10; ++count) {
        m_now->step(delta);
        m_now->choose_next();
        CAIBaseState* const next = m_now->m_next.get();
        m_now->m_next = {};
        if (!next) return;
        change_to(next);
    }
}

}  // namespace msr::game
