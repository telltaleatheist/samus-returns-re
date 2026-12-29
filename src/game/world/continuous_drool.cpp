#include "game/world/continuous_drool.h"

#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/model_component.h"
#include "game/world/scenario_entities.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/trail_attack.h"
#include "game/world/trail_collision.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassContinuousDroolComponent::s_class = a_class<CCharClassContinuousDroolComponent, CCharClassComponent>("CCharClassContinuousDroolComponent");
constinit CClass CContinuousDroolComponent::s_class = a_class<CContinuousDroolComponent, CComponent>("CContinuousDroolComponent");

namespace {
CFXComponent* effects_of(const EntityHandle& trail) { return trail ? dynamic_cast<CFXComponent*>(trail->way(Way::kFX)) : nullptr; }
CTrailCollision* collision_of(const EntityHandle& trail) { return trail ? dynamic_cast<CTrailCollision*>(trail->way(Way::kCollision)) : nullptr; }
}  // namespace

void CCharClassContinuousDroolComponent::declare(Declare<CCharClassContinuousDroolComponent>& d) {
    using C = CCharClassContinuousDroolComponent;
    d.field<&C::m_effect>("m_sFXName", "");
    d.field<&C::m_actor>("m_sDroolCharClassName", "");
    d.field<&C::m_begins_anew_after>("m_fResetTime", -1.0f);
}

void CContinuousDroolComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CComponent::take_settings(its, its_own);
    m_its = dynamic_cast<const CCharClassContinuousDroolComponent*>(its);
}

void CContinuousDroolComponent::put_away() {
    stop();
    m_trail = {};
    m_goes_at = m_went_at = m_lasts = -1.0f;
    m_not_for = 0.15f;
}

void CContinuousDroolComponent::stop() {
    if (!m_leaves) return;
    m_leaves = false;
    if (CFXComponent* const effects = effects_of(m_trail)) effects->activate(m_its->m_effect, false, false);
}

bool CContinuousDroolComponent::action_says() {
    static const StringId kSpeed("DissolveSpeed"), kWait("WaitTime");
    const ActionCall::Span* const tag = action_tag(*entity, "Tsumuri Activate Acid");
    return tag && tag->arguments && tag->arguments->get_number(kSpeed, &m_goes_at) && tag->arguments->get_number(kWait, &m_lasts);
}

void CContinuousDroolComponent::step(float delta) {
    CComponent::step(delta);
    if (m_not_for > 0) {
        m_not_for = canonical(m_not_for - delta);
        return;
    }
    if (!m_its || !action_says()) {                  // FIX (A): without settings of its kind the original reads through null
        stop();
        return;
    }
    if (0 < m_anew_in && (m_anew_in = canonical(m_anew_in - delta)) <= 0) {
        if (CFXComponent* const effects = effects_of(m_trail)) effects->activate(m_its->m_effect, false, false);
        make_trail();
    }
    if (!m_leaves) {
        m_leaves = true;
        make_trail();
    }
    extend();
}

void CContinuousDroolComponent::make_trail() {
    static const StringId kElectrify("electrify");
    constexpr uint8_t kMade = kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario;   // 0x00706AF0, as what is fired
    m_began = entity->place.place();
    CEntity* const trail = make_entity(game_entities(), m_its->m_actor.c_str(), g_actor_classes ? g_actor_classes->find(m_its->m_actor) : nullptr, kMade);   // 0x001C8540
    if (!trail) return stop();
    if (const CSpawnPointComponent* const point = point_of(*entity))
        if (CSpawnGroupComponent* const group = point->spawn_group()) group->belongs(*trail);
    m_trail = EntityHandle(trail);
    trail->put_at(m_began);
    if (entity->group) entity->group->add(trail);
    if (CTrailCollision* const its = collision_of(m_trail)) {
        its->m_effect = m_its->m_effect;
        its->m_lasts = m_lasts;
        its->m_goes_at = m_goes_at;
        its->begin(kElectrify, kElectrify, kDamage);
        its->m_began = m_began;
        m_angles = entity->place.angles();
    }
    CFXComponent* const effects = effects_of(m_trail);
    if (HeldEffect* const effect = effects ? effects->effect(m_its->m_effect) : nullptr) {
        effects->enable(m_its->m_effect, true, false);
        effects->activate(m_its->m_effect, true, false);
        effect->m_object.set_can_be_unseen(false);
        const auto* const model = dynamic_cast<const CModelUpdaterComponent*>(entity->way(Way::kModelUpdater));
        if (model && model->m_held) model->m_held->step_at_once(0, true);
        put_at_trail_joint(*effect, *entity);
    }
    m_anew_in = m_its->m_begins_anew_after;
}

void CContinuousDroolComponent::extend() {
    constexpr float kSame = 0.001f;                  // from 0x003D7620
    if (!m_trail || entity->sleeps) return;
    m_trail->sleeps = false;
    if (CTrailCollision* const its = collision_of(m_trail)) {
        const Vector3 here = entity->place.place(), angles = entity->place.angles();
        const auto differs = [](float before, float now) { return before < canonical(now - kSame) || canonical(now + kSame) < before; };
        const bool turned = !(m_goes_at == m_went_at) || differs(m_angles.x, angles.x) || differs(m_angles.y, angles.y) || differs(m_angles.z, angles.z);
        if (turned) its->m_goes_at = m_goes_at;
        its->extend({canonical(here.x - m_began.x), canonical(here.y - m_began.y)}, turned);
        m_angles = angles;
        m_went_at = m_goes_at;
    }
    CFXComponent* const effects = effects_of(m_trail);
    if (HeldEffect* const effect = effects ? effects->effect(m_its->m_effect) : nullptr) put_at_trail_joint(*effect, *entity);
}

}  // namespace msr::game
