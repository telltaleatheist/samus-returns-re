#include "game/world/drivel_ai.h"

#include <cmath>
#include <memory>
#include <numbers>

#include "crt/arm_float.h"
#include "game/engine/game_steps.h"
#include "game/graphics/model_in_pass.h"
#include "game/math/directions.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/actor_classes.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/frozen_component.h"
#include "game/world/model_joint.h"
#include "game/world/projectile_movement.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassDrivelAcidBombAttack::s_class = a_class<CCharClassDrivelAcidBombAttack, CCharClassAttack>("CCharClassDrivelAcidBombAttack");
constinit CClass CDrivelAcidBombAttack::s_class = a_class<CDrivelAcidBombAttack, CAttack>("CDrivelAcidBombAttack");
constinit CClass CCharClassDrivelAIComponent::s_class = a_class<CCharClassDrivelAIComponent, CCharClassBehaviorTreeAIComponent>("CCharClassDrivelAIComponent");
constinit CClass CDrivelAIComponent::s_class = a_class<CDrivelAIComponent, CBehaviorTreeAIComponent>("CDrivelAIComponent");

void CDrivelAcidBombAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    m_its_bomb = dynamic_cast<const CCharClassDrivelAcidBombAttack*>(its);
}

// FIX (A): without Samus, or settings of its own kind, it may not; the original reads through null.
bool CDrivelAcidBombAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (!CAttack::may_be_chosen(asked, number)) return false;
    const CEntity* const player = game_entities().m_player.get();
    if (!player || !m_its_bomb) return false;
    const Vector3 hers = player->place.place(), here = asked.m_own->place.place();
    return std::fabs(canonical(here.x - hers.x)) <= m_its_bomb->m_within && here.y > hers.y;
}

void CDrivelAcidBombAttack::event_148() {
    constexpr uint8_t kFlags = kListed | kBeginsPlay | kFromStore | kWaitsForGroup | kInScenario;   // 0x00706AF0, set by 0x0062D000
    constexpr float kBefore = 90.0f;                 // from 0x00395DB4
    static const StringId kJoint("DC_Shot");
    if (!m_its_bomb || !is_partly_on_screen(*m_entity)) return;   // FIX (A): without settings of its kind the original reads through null
    const StringId& actor = m_its_bomb->m_actor;
    CEntity* const drop = make_entity(game_entities(), actor.c_str(), g_actor_classes ? g_actor_classes->find(actor) : nullptr, kFlags);   // 0x001C8540
    if (!drop) return;
    Vector3 at = m_entity->place.place(), way{0, -1.0f, 0};
    place_of_joint(*m_entity, kJoint, &at);
    const Vector3& off = m_its_bomb->m_offset;
    at = {canonical(at.x + off.x), canonical(at.y + off.y), canonical(at.z + off.z)};
    if (action_has(*m_entity, "Use DC_Shot Orientation")) {
        CComponent* const model = m_entity->way(Way::kModelUpdater);
        DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
        if (Matrix joint; drawn && drawn->joint_place(kJoint, joint)) way = {joint.rows[0][0], joint.rows[1][0], joint.rows[2][0]};   // 0x0019DFBC
    }
    drop->put_at(at);
    const Vector3 angles = angles_to(way);
    drop->face({angles.x, std::numbers::pi_v<float> / 2, angles.z});
    auto* const falls = dynamic_cast<CProjectileMovement*>(drop->part(StringId("MOVEMENT")));   // of a CHornoadSpit; nothing here asks for more
    if (!falls) return;
    falls->way = way;
    falls->set_shooter(m_entity);
    const Vector3 from{canonical(at.x - canonical(way.x * kBefore)), canonical(at.y - canonical(way.y * kBefore)), canonical(at.z - canonical(way.z * kBefore))};
    if (falls->hits(from, at, false, true)) game_entities().delete_later(*drop);
}

void CCharClassDrivelAIComponent::set_defaults() {
    CCharClassBehaviorTreeAIComponent::set_defaults();
    m_leaves_path = true;
    m_same_from_both_sides = true;
}

void CCharClassDrivelAIComponent::add_attacks() {
    m_bomb.m_name = StringId("ACIDBOMB");
    m_bomb.m_action = StringId("attackacidbombing");
    m_bomb.m_flying = CCharClassAttack::Flying::kOnly;
    m_bomb.m_after_2C8 = 3.5f;
    m_bomb.m_least_distance = -1.0f;
    m_bomb.m_most_distance = 1000.0f;
    auto preset = std::make_unique<CAttackPreset_Default>();
    preset->set_defaults();
    preset->m_near = preset->m_medium = preset->m_far = preset->m_abused_near = preset->m_abused_medium = preset->m_abused_far = 1.0f;
    preset->m_least_pause = 0.7f, preset->m_most_pause = 1.4f;
    m_bomb.add_preset(std::move(preset));
}

Struck CCharClassDrivelAIComponent::struck(const CEntity& own) const { return is_frozen(own) ? m_struck_frozen : Struck::kPushed; }

void CDrivelAIComponent::take_settings(CCharClassComponent* its, bool its_own) {
    CBehaviorTreeAIComponent::take_settings(its, its_own);
    m_attacks.append(&m_bomb);
    const auto* const own = dynamic_cast<const CCharClassDrivelAIComponent*>(its);
    m_bomb.take_settings(own ? &own->m_bomb : nullptr);
}

bool CDrivelAIComponent::goes_by_motion_speed() const {
    const auto* const moves = dynamic_cast<const CMovementComponent*>(entity->way(Way::kMovement));
    return moves && moves->is_flying();
}

}  // namespace msr::game
