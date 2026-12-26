#include "game/world/hornoad_ai.h"

#include <cmath>
#include <memory>
#include <numbers>
#include <optional>

#include "crt/arm_float.h"
#include "game/reflection/declare.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassHornoadRabidJumpAttack::s_class = a_class<CCharClassHornoadRabidJumpAttack, CCharClassFinishInLimitsAttack>("CCharClassHornoadRabidJumpAttack");
constinit CClass CHornoadRabidJumpAttack::s_class = a_class<CHornoadRabidJumpAttack, CFinishInLimitsAttack>("CHornoadRabidJumpAttack");
constinit CClass CCharClassHornoadAIComponent::s_class = a_class<CCharClassHornoadAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassHornoadAIComponent");
constinit CClass CHornoadAIComponent::s_class = a_class<CHornoadAIComponent, CBehaviorTreeAIComponent>("CHornoadAIComponent");

namespace {

constexpr const char *kShort = "attackchargesmall", *kMedium = "attackchargemedium", *kLong = "attackcharge";

const CCharClassHornoadAIComponent* settings_of(const CEntity& entity) {
    const auto* const ai = dynamic_cast<const CHornoadAIComponent*>(entity.way(Way::kAI));
    return ai ? dynamic_cast<const CCharClassHornoadAIComponent*>(ai->own()) : nullptr;
}

}  // namespace

void CCharClassHornoadAIComponent::declare(Declare<CCharClassHornoadAIComponent>& d) {
    using C = CCharClassHornoadAIComponent;
    d.property<&C::m_short_jump>("m_fSmallAttackDistance", 255.0f);
    d.property<&C::m_medium_jump>("m_fMediumAttackDistance", 356.0f);
    d.property<&C::m_long_jump>("m_fLongAttackDistance", 509.0f);
}

StringId CCharClassHornoadRabidJumpAttack::action(const CEntity& own) const {
    const CCharClassHornoadAIComponent* const its = settings_of(own);
    if (!its) return m_action;
    const CEntity* const target = target_of(own);
    const float here = own.place.place().x;
    if (target && target->way(Way::kMorphBallMovement)) {
        const float far = std::fabs(canonical(here - target->place.place().x));
        return its->m_short_jump > far ? StringId(kShort) : its->m_medium_jump > far ? StringId(kMedium) : m_action;
    }
    const bool to_left = crt::le_or_nan(const_cast<CEntity&>(own).place.angles().y, 0.0f);
    const float left = canonical(m_past_end + std::fabs(canonical(here - static_cast<const CAIComponent*>(own.way(Way::kAI))->path_end(to_left).value_or(here))));
    return left < its->m_medium_jump ? StringId(kShort) : left < its->m_long_jump ? StringId(kMedium) : m_action;
}

bool CHornoadRabidJumpAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    constexpr float kSide = std::numbers::pi_v<float> / 2, kNear = 0.001f;
    if (!CFinishInLimitsAttack::may_be_chosen(asked, number)) return false;
    const float turned = m_entity->place.angles().y;
    const auto near = [turned](float side) { return canonical(turned - kNear) <= side && canonical(turned + kNear) >= side; };
    return near(kSide) || near(-kSide);
}

float CHornoadRabidJumpAttack::carries() const {
    const CCharClassHornoadAIComponent* const its = settings_of(*m_entity);
    if (!its || !m_entity->way(Way::kAnimation)) return -1.0f;
    const StringId name = action(*m_entity);
    if (name == StringId(kShort)) return its->m_short_jump;
    if (name == StringId(kMedium)) return its->m_medium_jump;
    if (name == StringId(kLong)) return its->m_long_jump;
    return CFinishInLimitsAttack::carries();
}

void CCharClassHornoadAIComponent::set_defaults() {
    CCharClassBehaviorTreeAIComponent::set_defaults();
    m_leaves_path = false;
    m_chooses_ahead = true;
}

void CCharClassHornoadAIComponent::add_attacks() {
    m_jump.m_name = StringId("RABIDJUMP");
    m_jump.m_action = StringId(kLong);
    m_jump.m_flying = CCharClassAttack::Flying::kNot;
    m_jump.m_reaches_target = m_jump.m_on_screen = true;
    m_jump.m_on_screen_for = 0.5f;
    m_jump.m_near_enough = 150.0f, m_jump.m_after_2C8 = 2.0f;
    m_jump.m_least_distance = 0, m_jump.m_most_distance = 509.0f;
    m_jump.m_past_end = 100.0f;
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    preset->m_least_pause = 0.2f, preset->m_most_pause = 0.3f;
    preset->m_near = preset->m_medium = preset->m_far = preset->m_abused_near = preset->m_abused_medium = preset->m_abused_far = 1.0f;
    m_jump.add_preset(std::move(preset));
}

void CHornoadAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBehaviorTreeAIComponent::take_settings(its, its_own);
    m_attacks.append(&m_jump);
    const auto* const own = dynamic_cast<const CCharClassHornoadAIComponent*>(its);
    m_jump.take_settings(own ? &own->m_jump : nullptr);
}

}  // namespace msr::game
