#include "game/behavior/wallfire_behaviors.h"

#include "crt/arm_float.h"
#include "game/behavior/node_values.h"
#include "game/graphics/animation_nodes.h"
#include "game/reflection/declare.h"
#include "game/world/animation_component.h"
#include "game/world/wallfire_ai.h"
#include "game/world/wallfire_ball_ai.h"

namespace msr::game {

using crt::canonical;

constinit CClass CSetWallfireFrequency::s_class = a_class<CSetWallfireFrequency, CBaseAction>("CSetWallfireFrequency");

void CSetWallfireFrequency::declare(Declare<CSetWallfireFrequency>& d) {
    d.field<&CSetWallfireFrequency::m_attack>("m_sAttack", "");
    d.field<&CSetWallfireFrequency::m_seconds>("m_fFrequency", 3.0f);
    d.field<&CSetWallfireFrequency::m_seconds_name>("m_sFrequency", "");
}

void CSetWallfireFrequency::begin() {
    static const StringId kFullBody("FullBody"), kOpen("attackflameopen"), kInit("attackflameinit"), kEnd("attackflameend"), kClose("attackflameclose"), kShot("attackshot");
    m_how = BehaviorStatus::kFailed;
    CAIComponent* const ai = ai_of(m_entity);
    auto* const attack = ai && m_attack.length() ? dynamic_cast<CTimedAttack*>(ai->attack_named(m_attack)) : nullptr;
    if (!attack) return;
    float left = m_seconds;
    if (!m_seconds_name.empty()) find_number(m_entity, m_seconds_name, &left);
    const auto* const plays = dynamic_cast<const CAnimationComponent*>(m_entity->way(Way::kAnimation));
    const auto take = [&](const StringId& name) {
        const Action* const action = plays ? plays->find_action(kFullBody, name, false) : nullptr;
        left = canonical(left - (action ? action->seconds : 0.0f));
    };
    if (const auto* const ball = dynamic_cast<const CCharClassWallfireFireBallAttack*>(attack->m_its)) {
        left = canonical(left - ball->m_prepares_for);
        take(kShot);
    } else if (const auto* const its = dynamic_cast<const CCharClassWallfireFlameAttack*>(attack->m_its)) {
        take(kOpen);
        left = canonical(left - its->m_prepares_for);
        take(kInit);
        left = canonical(left - its->m_lasts);
        take(kEnd);
        take(kClose);
    }
    attack->m_pause = left;
    m_how = BehaviorStatus::kSuccess;
}

}  // namespace msr::game
