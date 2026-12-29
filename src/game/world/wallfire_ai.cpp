#include "game/world/wallfire_ai.h"


#include "crt/arm_float.h"
#include "game/collision/plane.h"
#include "game/collision/collider.h"
#include "game/graphics/held_effect.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/fx_component.h"
#include "game/world/level_shapes.h"

namespace msr::game {

using crt::canonical;

constinit CClass CTimedAttack::s_class = a_class<CTimedAttack, CAttack>("CTimedAttack");
constinit CClass CCharClassWallfireFlameAttack::s_class = a_class<CCharClassWallfireFlameAttack, CCharClassAttack>("CCharClassWallfireFlameAttack");
constinit CClass CWallfireFlameAttack::s_class = a_class<CWallfireFlameAttack, CTimedAttack>("CWallfireFlameAttack");
constinit CClass CCharClassWallfireFlameAIComponent::s_class = a_class<CCharClassWallfireFlameAIComponent, CCharClassRobotAIComponent>("CCharClassWallfireFlameAIComponent");
constinit CClass CWallfireFlameAIComponent::s_class = a_class<CWallfireFlameAIComponent, CRobotAIComponent>("CWallfireFlameAIComponent");
constinit CClass CCharClassWallfireFlameBlackAIComponent::s_class =
    a_class<CCharClassWallfireFlameBlackAIComponent, CCharClassWallfireFlameAIComponent>("CCharClassWallfireFlameBlackAIComponent");
constinit CClass CWallfireFlameBlackAIComponent::s_class = a_class<CWallfireFlameBlackAIComponent, CWallfireFlameAIComponent>("CWallfireFlameBlackAIComponent");
constinit CClass CWallfireFlameAttackComponent::s_class = a_class<CWallfireFlameAttackComponent, CAIAttackComponent>("CWallfireFlameAttackComponent");

namespace {
const StringId& long_fire() {
    static const StringId kFire("Flame");
    return kFire;
}
const StringId& short_fire() {
    static const StringId kFire("ShortFlame");
    return kFire;
}
CCollisionComponent* colliders_of(const CEntity& entity) { return dynamic_cast<CCollisionComponent*>(entity.way(Way::kCollision)); }
}  // namespace

std::unique_ptr<CAttackPreset> whenever() {
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    preset->m_looks_to_target = false;
    preset->m_least_pause = preset->m_most_pause = preset->m_again_after = -1.0f;
    preset->m_near = preset->m_medium = preset->m_far = 1.0f;
    preset->m_abused_near = preset->m_abused_medium = preset->m_abused_far = 1.0f;
    return preset;
}

void CWallfireFlameAttack::take_settings(const CCharClassAttack* its) {
    CTimedAttack::take_settings(its);
    if (its) m_its_flame = dynamic_cast<const CCharClassWallfireFlameAttack*>(its);
}

void CWallfireFlameAttack::burn(bool on) {
    if (m_fire) m_fire->m8A = on;
}

void CWallfireFlameAttack::begins() {
    static const StringId kFlame("attackflame"), kShort("attackflameshort");
    m_phase = Phase::kOpens;
    if (m_its_flame) m_prepares_for = m_its_flame->m_prepares_for, m_lasts = m_its_flame->m_lasts;   // FIX (A): without settings the original reads through null, as in event_142
    m_burns_after = -1.0f;
    const auto* const ai = dynamic_cast<const CWallfireFlameAIComponent*>(m_entity->way(Way::kAI));
    const bool is_short = ai && ai->m_is_short;
    m_flame = is_short ? kShort : kFlame;
    CCollisionComponent* const its = colliders_of(*m_entity);
    m_fire = its ? its->find(is_short ? short_fire() : long_fire()) : nullptr;
}

void CWallfireFlameAttack::event_142() {
    m_phase = Phase::kBurns;
    if (m_its_flame) m_burns_after = m_its_flame->m_burns_after;
    start_action(*m_entity, m_flame.c_str());
}

void CWallfireFlameAttack::step(float delta) {
    static const StringId kPrepares("attackflamepreparation");
    switch (m_phase) {
        case Phase::kOpens:
            if (action_goes_on(*m_entity, kPrepares)) m_phase = Phase::kPrepares;
            break;
        case Phase::kPrepares:                       // until the action sets the fire off
            if (m_prepares_for > 0) m_prepares_for = canonical(m_prepares_for - delta);
            else start_action(*m_entity, "attackflameinit");
            break;
        case Phase::kBurns:
            if (m_lasts > 0) {
                m_lasts = canonical(m_lasts - delta);
                break;
            }
            burn(false);
            start_action(*m_entity, "attackflameend");
            m_phase = Phase::kCloses;
            break;
        case Phase::kCloses: break;
    }
    if (m_burns_after < 0) return;
    m_burns_after = canonical(m_burns_after - delta);
    if (!(m_burns_after < 0)) return;
    m_burns_after = -1.0f;
    burn(true);
}

void CCharClassWallfireFlameAIComponent::declare(Declare<CCharClassWallfireFlameAIComponent>& d) {
    using C = CCharClassWallfireFlameAIComponent;
    d.field<&C::m_between>("m_fTimeBetweenAttacks", 3.0f);
    d.field<&C::m_prepares_for>("m_fPreparationTime", 0.5f);
    d.field<&C::m_lasts>("m_fDuration", 3.0f);
    d.field<&C::m_burns_after>("m_fFlameDelay", 0.5f);
    d.field<&C::m_short>("m_fShortFlameDistance", 450.0f);
}

ElectrifiedReaction CCharClassWallfireFlameAIComponent::reaction_to_armor(const Hit& hit) const {
    const Collider* const by = hit.m_by_collider;
    return by && (by->m_name == long_fire() || by->m_name == short_fire()) ? ElectrifiedReaction::kNoneFromHer : m_electrified_reaction;
}

void CCharClassWallfireFlameAIComponent::add_attacks() {
    m_flame.m_name = StringId("FLAME");
    m_flame.m_action = StringId("attackflameopen");
    m_flame.m_flying = CCharClassAttack::Flying::kNot;
    m_flame.m_after_2C8 = -1.0f;
    m_flame.m_reaches_target = false;
    m_flame.m_on_screen = false;
    m_flame.m_lasts = m_lasts;
    m_flame.m_burns_after = m_burns_after;
    m_flame.add_preset(whenever());
}

void CWallfireFlameAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CRobotAIComponent::take_settings(its, its_own);
    m_attacks.append(&m_flame);
    const auto* const own = dynamic_cast<const CCharClassWallfireFlameAIComponent*>(its);
    m_flame.take_settings(own ? &own->m_flame : nullptr);
}

void CWallfireFlameAIComponent::begin_play() {
    constexpr uint32_t kWalls = 3;
    static const StringId kFire("flamethrower"), kShortFire("shortflamethrower");
    m_is_short = false;
    const auto* const its = dynamic_cast<const CCharClassWallfireFlameAIComponent*>(own());
    if (g_level_shapes && its) {
        const Vector3 from = entity->place.place(), way = ahead(entity->place.angles());
        const Vector2 here = plane::xy(from), to{canonical(from.x + canonical(way.x * its->m_short)), canonical(from.y + canonical(way.y * its->m_short))};
        m_is_short = g_level_shapes->m_space.test_line(kWalls, Line{here, to, {canonical(to.x - here.x), canonical(to.y - here.y)}}, nullptr);
    }
    auto* const effects = dynamic_cast<CFXComponent*>(entity->way(Way::kFX));
    if (!effects) return;
    for (const StringId* const each : {&kFire, &kShortFire})
        if (HeldEffect* const fire = effects->effect(*each)) fire->set_on(false);
}

void CWallfireFlameAIComponent::bumped(CEntity& who, const Hit& hit) {
    const CCollisionComponent* const its = colliders_of(*entity);
    if (its && hit.m_by_collider && its->kind_of(*hit.m_by_collider) == long_fire()) return;
    CRobotAIComponent::bumped(who, hit);
}

HitResult CWallfireFlameBlackAIComponent::met_hit(Hit&) {
    if (entity->sleeps) entity->sleeps = m_may_sleep = false;
    return HitResult::kNothing;
}

HitResult CWallfireFlameAttackComponent::hurt(CEntity& who, Hit& hit, Collider* theirs) {
    if (const Collider* const by = hit.m_by_collider; by && (by->m_name == long_fire() || by->m_name == short_fire())) hit.m_kinds |= kAntiScrewAttack;
    return CAIAttackComponent::hurt(who, hit, theirs);
}

}  // namespace msr::game
