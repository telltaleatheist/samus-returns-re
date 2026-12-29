#include "game/world/moto_ai.h"

#include <memory>

#include "crt/arm_float.h"
#include "game/collision/plane.h"
#include "game/math/vector2.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/entity.h"
#include "game/world/frozen_component.h"
#include "game/world/interpolation_component.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassMotoAIComponent::s_class = a_class<CCharClassMotoAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassMotoAIComponent");
constinit CClass CMotoAIComponent::s_class = a_class<CMotoAIComponent, CBehaviorTreeAIComponent>("CMotoAIComponent");

void CCharClassMotoAIComponent::declare(Declare<CCharClassMotoAIComponent>& d) {
    d.field<&CCharClassMotoAIComponent::m_near_after_push>("m_fDistanceToOverrideMeleeTime", 100.0f);
}

void CCharClassMotoAIComponent::set_defaults() {
    CCharClassBehaviorTreeAIComponent::set_defaults();
    m_leaves_path = false;
}

void CCharClassMotoAIComponent::add_attacks() {
    m_charge.m_name = StringId("CHARGE");
    m_charge.m_action = StringId("attackchargeinit");
    m_charge.m_charge = StringId("attackcharge");
    m_charge.m_end = StringId("attackchargeend");
    m_charge.m_hit = StringId("attackchargehit");
    m_charge.m_other_hit = StringId("attackchargesecondaryhit");
    m_charge.m_wall = StringId("attackchargewall");
    m_charge.m_flying = CCharClassAttack::Flying::kNot;
    m_charge.m_after_2C8 = 3.5f;
    m_charge.m_near_enough = m_near_after_push;
    m_charge.m_near = 150.0f;
    m_charge.m_needs_room = true;
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    m_charge.add_preset(std::move(preset));
}

void CMotoAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBehaviorTreeAIComponent::take_settings(its, its_own);
    m_attacks.append(&m_charge);
    const auto* const own = dynamic_cast<const CCharClassMotoAIComponent*>(its);
    m_charge.take_settings(own ? &own->m_charge : nullptr);
}

HitResult CMotoAIComponent::met_hit(Hit& hit) {
    constexpr uint32_t kFromBehind = 0xBD4CCCCD;     // -0.05, compared as bits; from 0x002F4BA0
    const HitResult answer = CBehaviorTreeAIComponent::met_hit(hit);
    if (answer != HitResult::kNothing || is_frozen(*entity)) return answer;
    const float here = shown_place(*entity).x, side = entity->place.angles().y;
    float away = hit.m_contact.m_says & Contact::kAt ? canonical(hit.m_contact.m_at.x - here) : 0;
    if (away == 0 && hit.m_by) away = canonical(hit.m_by->place.place().x - here);
    if (!(side > 0 && away > 0) && !(side < 0 && away < 0)) return HitResult::kNothing;
    if (hit.m_contact.m_says & Contact::kNormal) {
        const Vector3 looks = ahead(entity->place.angles());
        const Vector3& normal = hit.m_contact.m_normal;
        const float along = canonical(canonical(canonical(looks.x * normal.x) + canonical(looks.y * normal.y)) + canonical(looks.z * normal.z));
        if (uint32_t(plane::whole(along)) > kFromBehind) return HitResult::kNothing;
    }
    if (hit.m_kinds & (kMissile | kSuperMissile | kPowerBomb | kEnergyShield | kWeaponBoost | kPlasmaBeam | kSpiderImpulse)) return HitResult::kNothing;
    if (hit.m_kinds & kChargeBeam && action_has(*entity, "Crazy")) return HitResult::kNothing;
    return HitResult::kNoHarm;
}

}  // namespace msr::game
