#include "game/world/wallfire_ball_ai.h"

#include <memory>

#include "crt/arm_float.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/math/directions.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/attack_component.h"
#include "game/world/entity.h"
#include "game/world/hornoad_spit.h"
#include "game/world/projectile_movement.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassWallfireFireBallAttack::s_class = a_class<CCharClassWallfireFireBallAttack, CCharClassAttack>("CCharClassWallfireFireBallAttack");
constinit CClass CWallfireFireBallAttack::s_class = a_class<CWallfireFireBallAttack, CTimedAttack>("CWallfireFireBallAttack");
constinit CClass CCharClassWallfireAIComponent::s_class = a_class<CCharClassWallfireAIComponent, CCharClassRobotAIComponent>("CCharClassWallfireAIComponent");
constinit CClass CWallfireAIComponent::s_class = a_class<CWallfireAIComponent, CRobotAIComponent>("CWallfireAIComponent");
constinit CClass CCharClassWallfireBlackAIComponent::s_class = a_class<CCharClassWallfireBlackAIComponent, CCharClassWallfireAIComponent>("CCharClassWallfireBlackAIComponent");
constinit CClass CWallfireBlackAIComponent::s_class = a_class<CWallfireBlackAIComponent, CWallfireAIComponent>("CWallfireBlackAIComponent");

void CWallfireFireBallAttack::take_settings(const CCharClassAttack* its) {
    CTimedAttack::take_settings(its);
    if (its) m_its_ball = dynamic_cast<const CCharClassWallfireFireBallAttack*>(its);
}

// FIX (A): without settings the original reads through null, here and in event_142.
void CWallfireFireBallAttack::begins() {
    if (m_its_ball) m_prepares_for = m_its_ball->m_prepares_for;
}

void CWallfireFireBallAttack::step(float delta) {
    if (m_prepares_for > 0) m_prepares_for = canonical(m_prepares_for - delta);
    else start_action(*m_entity, "attackshot");
}

void CWallfireFireBallAttack::event_142() {
    static const StringId kBall("wallfirefireballprojectile"), kMouth("DC_Shot");
    if (!m_its_ball) return;
    Vector3 at = m_entity->place.place(), way = m_entity->place.angles();   // without its mouth's joint the angles themselves are its way, as in the original
    CComponent* const model = m_entity->way(Way::kModelUpdater);
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    if (Matrix joint; drawn && drawn->joint_place(kMouth, joint)) {   // 0x0019DFBC
        at = {joint.rows[0][3], joint.rows[1][3], joint.rows[2][3]};
        way = {joint.rows[0][0], joint.rows[1][0], joint.rows[2][0]};
    }
    CProjectileMovement* const ball = make_shot(*m_entity, kBall, at, way, angles_to(way));
    if (!ball) return;
    if (const CSpawnPointComponent* const point = point_of(*m_entity))   // FIX (A): the original asks for its group through null
        if (CSpawnGroupComponent* const group = point->spawn_group()) group->belongs(*ball->entity);
    ball->m_falls_by = 0;
    ball->how_much = m_its_ball->m_speed;
    ball->m_hit.m_damage = attack_damage(m_its_ball->m_damage.c_str());
    look_before_shot(*ball, at);
}

void CCharClassWallfireAIComponent::declare(Declare<CCharClassWallfireAIComponent>& d) {
    using C = CCharClassWallfireAIComponent;
    d.field<&C::m_between>("m_fTimeBetweenAttacks", 3.0f);
    d.field<&C::m_prepares_for>("m_fPreparationTime", 0.5f);
    d.field<&C::m_farthest>("m_fMaxProjectileDistance", 1000.0f);
    d.field<&C::m_speed>("m_fFireBallSpeed", 100.0f);
    d.field<&C::m_damage>("m_sFireballDamageName", "");
}

void CCharClassWallfireAIComponent::add_attacks() {
    m_ball.m_name = StringId("FIREBALL");
    m_ball.m_action = StringId("attackshotpreparation");
    m_ball.m_flying = CCharClassAttack::Flying::kNot;
    m_ball.m_after_2C8 = -1.0f;
    m_ball.m_reaches_target = false;
    m_ball.m_on_screen = false;
    m_ball.m_speed = m_speed;
    m_ball.m_damage.set(m_damage.c_str());
    m_ball.m_prepares_for = m_prepares_for;
    m_ball.add_preset(whenever());
}

void CWallfireAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CRobotAIComponent::take_settings(its, its_own);
    m_attacks.append(&m_ball);
    const auto* const own = dynamic_cast<const CCharClassWallfireAIComponent*>(its);
    m_ball.take_settings(own ? &own->m_ball : nullptr);
    if (own) m_ball.m_pause = own->m_between;
}

HitResult CWallfireBlackAIComponent::met_hit(Hit&) {
    if (entity->sleeps) entity->sleeps = m_may_sleep = false;
    return HitResult::kNothing;
}

}  // namespace msr::game
