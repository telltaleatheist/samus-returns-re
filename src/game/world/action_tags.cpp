#include "game/world/action_tags.h"

#include <algorithm>

#include "crt/arm_float.h"
#include "game/graphics/animation_tree.h"
#include "game/world/animation_component.h"

namespace msr::game {

const ActionCall::Span* action_tag(const CEntity& entity, const char* tag) {
    const CAnimationComponent* const its = animation_of(entity);
    return its && its->m_tree ? its->m_tree->tag(StringId(tag)) : nullptr;
}

bool action_has(const CEntity& entity, const char* tag) { return action_tag(entity, tag); }

bool plays_action(const CEntity& entity, const char* name) {
    const CAnimationComponent* const its = animation_of(entity);
    return its && its->m_tree && std::ranges::any_of(its->m_tree->m_animated, [name](const CAnimatedNode* node) {
        const Action* const action = node->m_runs ? node->m_playing.m28 : nullptr;
        return action && action->name == StringId(name);
    });
}

bool start_action(const CEntity& entity, const char* name, uint32_t flags, int32_t frame) {
    CAnimationComponent* const its = animation_of(entity);
    return its && its->play(StringId(name), -1.0f, flags, frame);
}

bool has_action(const CEntity& entity, const char* name) {
    const CAnimationComponent* const its = animation_of(entity);
    if (!its || !its->m_actions) return false;
    for (const auto* set = its->m_actions->sets.first(); set; set = set->next)
        if (set->value->find(StringId(name), its->m_place)) return true;
    return false;
}

void start_action_at_end(const CEntity& entity, const char* name) {
    CAnimationComponent* const its = animation_of(entity);
    if (!its) return;
    its->play(StringId(name));
    const AnimationTree::Named* const whole = its->m_tree ? its->m_tree->named(StringId("FullBody")) : nullptr;
    const Action* const action = whole ? whole->nodes[0]->m_playing.m28 : nullptr;   // @ 0x001D846C
    its->set_time(crt::canonical(static_cast<float>(action ? static_cast<int32_t>(action->frames) : 0) * Action::kFrame), false);
}

bool names_action(NamedValues& arguments, StringId* name) {
    static const uint32_t kAction = name_hash("Action");
    String text;
    if (!arguments.get(kAction, &text)) return false;
    *name = StringId(text.c_str());
    return true;
}

}  // namespace msr::game
