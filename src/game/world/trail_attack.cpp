#include "game/world/trail_attack.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/model_in_pass.h"
#include "game/math/angles.h"
#include "game/reflection/declare.h"
#include "game/world/actor_classes.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/trail_collision.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassTrailAttack::s_class = a_class<CCharClassTrailAttack, CCharClassAttack>("CCharClassTrailAttack");
constinit CClass CCharClassTsumuriAcidDroolAttack::s_class = a_class<CCharClassTsumuriAcidDroolAttack, CCharClassTrailAttack>("CCharClassTsumuriAcidDroolAttack");
constinit CClass CTrailAttack::s_class = a_class<CTrailAttack, CAttack>("CTrailAttack");

namespace {

CFXComponent* effects_of(const EntityHandle& trail) { return trail ? dynamic_cast<CFXComponent*>(trail->way(Way::kFX)) : nullptr; }
CTrailCollision* collision_of(const EntityHandle& trail) { return trail ? dynamic_cast<CTrailCollision*>(trail->way(Way::kCollision)) : nullptr; }

// To the joint of the creature that the trail comes out of.
void put_at_joint(HeldEffect& effect, const CEntity& creature) {
    static const StringId kJoint("DC_FX");
    CComponent* const model = creature.way(Way::kModelUpdater);
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    Matrix joint;
    if (!drawn || !drawn->joint_place(kJoint, joint)) return;
    effect.set_place({joint.rows[0][3], joint.rows[1][3], joint.rows[2][3]});
    effect.set_angles(angles_of(joint));
}

Vector3 minus(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }

}  // namespace

void CCharClassTrailAttack::declare(Declare<CCharClassTrailAttack>& d) {
    d.property<&CCharClassTrailAttack::m_length>("m_fLength", 2000.0f);
    d.property<&CCharClassTrailAttack::m_reached_for>("m_fMinTimeReachable", -1.0f);
}

void CTrailAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    if (its) m_its_trail = dynamic_cast<const CCharClassTrailAttack*>(its);
}

void CTrailAttack::listen_to(CEnemyMovement* moves) {
    if (auto* const last = static_cast<CEnemyMovement*>(m_moves.get())) last->no_longer_tells(*this);
    m_moves.clear();
    if (!moves) return;
    m_moves = ObjectRef(moves);
    moves->tells(*this);
}

void CTrailAttack::begins() {
    m_stopped = m_leaves = false;
    m_angles = {0, 0, 0};
    if (auto* const moves = m_entity ? dynamic_cast<CEnemyMovement*>(m_entity->way(Way::kEnemyMovement)) : nullptr) listen_to(moves);
    m_trail = {};
}

void CTrailAttack::step(float) {
    constexpr float kSame = 0.001f;                  // from 0x0027553C
    if (!m_leaves) return;
    const Vector3 here = m_entity->place.place(), way{here.x - m_last.x, here.y - m_last.y, here.z - m_last.z};
    m_gone = canonical(m_gone + canonical(std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z)));
    if ((0 < m_its_trail->m_length && m_its_trail->m_length <= m_gone) || m_stopped) is_over();
    const Vector3 angles = m_entity->place.angles();
    const auto differs = [](float before, float now) { return before < canonical(now - kSame) || canonical(now + kSame) < before; };
    extend(minus(here, m_began), differs(m_angles.x, angles.x) || differs(m_angles.y, angles.y) || differs(m_angles.z, angles.z), *m_entity);
    m_angles = m_entity->place.angles();
    m_last = here;
}

void CTrailAttack::ends() {
    end_effect();
    listen_to(nullptr);
}

void CTrailAttack::event_148() {
    if (m_entity->way(Way::kAnimation)) make_trail(m_entity->place.place(), nullptr, nullptr);
}

void CTrailAttack::stepped(How how) {
    if (how == How::kStopped) m_stopped = true;
}

void CTrailAttack::make_trail(const Vector3& at, const float* lasts, const float* goes_at) {
    static const StringId kElectrify("electrify");
    constexpr uint8_t kMade = kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario;   // 0x00706AF0, as what is fired
    if (!m_its_trail) return;                        // FIX (A): the original reads its settings through null
    m_leaves = true;
    m_began = m_last = at;
    m_gone = 0;
    CEntity* const trail = make_entity(game_entities(), m_its_trail->m_actor.c_str(), g_actor_classes ? g_actor_classes->find(m_its_trail->m_actor) : nullptr, kMade);   // 0x001C8540
    if (!trail) return;
    if (const CSpawnPointComponent* const point = point_of(*m_entity))
        if (CSpawnGroupComponent* const group = point->spawn_group()) group->belongs(*trail);
    m_trail = EntityHandle(trail);
    trail->put_at(m_began);
    if (CTrailCollision* const its = collision_of(m_trail)) {
        its->m_attack = this;
        its->m_creature = EntityHandle(m_entity);
        its->m_effect = m_its_trail->m_effect;
        its->m_lasts = lasts ? *lasts : m_its_trail->m_lasts;
        its->m_goes_at = goes_at ? *goes_at : m_its_trail->m_goes_at;
        its->begin(kElectrify, kElectrify, kDamage);
        its->m_began = m_began;
    }
    CFXComponent* const effects = effects_of(m_trail);
    HeldEffect* const effect = effects ? effects->effect(m_its_trail->m_effect) : nullptr;
    if (!effect) return;
    effects->enable(m_its_trail->m_effect, true, true);
    effects->activate(m_its_trail->m_effect, true, false);
    put_at_joint(*effect, *m_entity);
    effect->m_object.set_can_be_unseen(false);
}

void CTrailAttack::extend(const Vector3& by, bool turned, const CEntity& creature) {
    if (CTrailCollision* const its = collision_of(m_trail)) its->extend({by.x, by.y}, turned);
    CFXComponent* const effects = effects_of(m_trail);
    if (HeldEffect* const effect = effects ? effects->effect(m_its_trail->m_effect) : nullptr) put_at_joint(*effect, creature);
}

void CTrailAttack::end_effect() {
    if (CFXComponent* const effects = effects_of(m_trail)) effects->activate(m_its_trail->m_effect, false, false);
}

}  // namespace msr::game
