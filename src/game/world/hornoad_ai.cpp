#include "game/world/hornoad_ai.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <memory>
#include <numbers>
#include <optional>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/reflection/declare.h"
#include "game/world/animation_component.h"
#include "game/world/character_movement.h"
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

// Two are on the same ground on one polygon of the level. The three names are asked for at most three times, as that many jumps could come first.
// FIX (A): without a target, movements or an attack left the original reads through null.
void CHornoadAIComponent::order_attacks(AttackAsked& asked, int32_t preset, bool) const {
    constexpr uint32_t kEndless = 999999;            // from 0x00368968: whichever it made before, by chance alone
    static const StringId kJumps[] = {StringId("RABIDJUMP"), StringId("SMALLRABIDJUMP"), StringId("MEDIUMRABIDJUMP")};
    order_varied(asked, preset, kEndless, kEndless);
    const CEntity* const target = asked.m_own ? target_of(*asked.m_own) : nullptr;
    const auto* const moves = target ? dynamic_cast<const CCharacterMovement*>(asked.m_own->way(Way::kMovement)) : nullptr;
    const auto* const its = target ? dynamic_cast<const CCharacterMovement*>(target->way(Way::kMovement)) : nullptr;
    const Collider* const here = moves ? moves->kept_touch.m_collider.get() : nullptr;
    const Collider* const there = its ? its->kept_touch.m_collider.get() : nullptr;
    List<CAttack*>& may = asked.m_may;
    if (!here || !there || may.empty()) return;
    const auto polygons_of = [](const Collider& of) { return of.m_shape && of.m_shape->kind() == ShapeKind::kPolygons ? static_cast<const PolygonsShape*>(of.m_shape.get()) : nullptr; };
    const PolygonsShape *const own = polygons_of(*here), *const theirs = polygons_of(*there);
    if (own && theirs && polygon_of(*own, moves->kept_touch.m_edge) == polygon_of(*theirs, its->kept_touch.m_edge)) return;
    for (int i = 0; i < 3 && std::ranges::find(kJumps, may.begin()[0]->name()) != std::end(kJumps); ++i) std::rotate(may.begin(), may.begin() + 1, may.end());
}

void CHornoadAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBehaviorTreeAIComponent::take_settings(its, its_own);
    m_attacks.append(&m_jump);
    const auto* const own = dynamic_cast<const CCharClassHornoadAIComponent*>(its);
    m_jump.take_settings(own ? &own->m_jump : nullptr);
}

}  // namespace msr::game
