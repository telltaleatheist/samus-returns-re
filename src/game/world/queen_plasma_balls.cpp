#include "game/world/queen_plasma_balls.h"

#include "crt/float_math.h"
#include "game/collision/plane.h"
#include "game/reflection/declare.h"
#include "game/script/script_host.h"
#include "game/world/fx_component.h"
#include "game/world/queen_ai.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassQueenPlasmaBalls::s_class = a_class<CCharClassQueenPlasmaBalls, CCharClassComponent>("CCharClassQueenPlasmaBalls");
constinit CClass CQueenPlasmaBalls::s_class = a_class<CQueenPlasmaBalls, CComponent>("CQueenPlasmaBalls");

void CCharClassQueenPlasmaBalls::declare(Declare<CCharClassQueenPlasmaBalls>& d) {
    d.property<&CCharClassQueenPlasmaBalls::m_camera_on_impact>("m_sCameraFXPresetOnImpact", "");
}

CQueenAIComponent* CQueenPlasmaBalls::queen() const { return m_queen ? dynamic_cast<CQueenAIComponent*>(m_queen->way(Way::kAI)) : nullptr; }

void CQueenPlasmaBalls::begin_play() {
    m_lived = 0;
    CQueenAIComponent* const its = queen();
    if (!its) return;
    its->m_balls = ObjectRef(entity);
    m_combo = its->m_combos.number();
}

void CQueenPlasmaBalls::renew() {
    CComponent::renew();
    m_queen = {};
    m_seconds = -1.0f;
}

void CQueenPlasmaBalls::put_away() {
    if (CQueenAIComponent* const its = queen()) its->m_balls.clear();
    tell_attack(nullptr);
}

void CQueenPlasmaBalls::tell_attack(HearsLifeTaken* who) {
    if (auto* const its = entity ? dynamic_cast<CAttackComponent*>(entity->way(Way::kAttack)) : nullptr) its->m_hears_life = who;
}

void CQueenPlasmaBalls::Hears::hears_life_taken(float, CEntity&) {
    const Vector3 at = m_part->entity->place.place();
    script::call("Queen.OnProjectileEntityCollision", {at.x, at.y, at.z});
}

void CQueenPlasmaBalls::step(float delta) {
    static const StringId kEffects[] = {StringId("ball01"), StringId("ball02"), StringId("ball03"), StringId("ball04"), StringId("ball05"), StringId("ball06"), StringId("ball07"), StringId("ball08"),
        StringId("leak01"), StringId("leak02"), StringId("leak03"), StringId("leak04"), StringId("leak05"), StringId("leak06"), StringId("leak07"), StringId("leak08")};   // @ 0x00793FD4
    constexpr float kGoesIn = 0.5f;
    CComponent::step(delta);
    m_lived = canonical(m_lived + delta);
    if (m_seconds <= 0 || plane::whole(m_seconds) > plane::whole(m_lived))
        if (const CQueenAIComponent* const its = queen(); its && (m_combo < 0 || its->m_combos.number() == m_combo)) return;
    if (entity->seconds_left < 0) entity->seconds_left = kGoesIn;    // 0x00593180
    if (CComponent* const collision = entity->way(Way::kCollision)) collision->enable(false);
    if (auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX)))
        for (const StringId& each : kEffects) effects->activate(each, false, false);
}

}  // namespace msr::game
