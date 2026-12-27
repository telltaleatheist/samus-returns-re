#include "game/world/charge_attack.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/plane.h"
#include "game/collision/space.h"
#include "game/math/matrix.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/ai_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/level_shapes.h"

namespace msr::game {

using crt::canonical;

constinit CClass CCharClassChargeAttack::s_class = a_class<CCharClassChargeAttack, CCharClassAttack>("CCharClassChargeAttack");
constinit CClass CChargeAttack::s_class = a_class<CChargeAttack, CAttack>("CChargeAttack");

void CChargeAttack::take_settings(const CCharClassAttack* its) {
    CAttack::take_settings(its);
    if (its) m_its_charge = dynamic_cast<const CCharClassChargeAttack*>(its);
}

bool CChargeAttack::ends_with(const StringId& action) {
    if (!start_action(*m_entity, action.c_str())) return false;
    return m_is_ending = true;
}

void CChargeAttack::was_stopped() {
    if (m_entity && m_its_charge && !m_is_ending) ends_with(m_its_charge->m_end);
}

void CChargeAttack::step(float) {
    if (!m_entity || !m_entity->way(Way::kAI) || !navigation_of(*m_entity) || !m_its_charge) return;   // FIX (A): without settings of its kind the original reads through null
    if (!m_is_ending && plays_action(*m_entity, m_its_charge->m_charge.c_str())) look_for_target();
    look_for_wall();
}

// The angles are compared as whole numbers: beyond 1.27 to either side it is seen from there, up to 1.87.
void CChargeAttack::look_for_target() {
    constexpr int32_t kFar = 0x437A0000;             // 250, compared so too; from 0x002A615C
    const float side = m_entity->place.angles().y;
    const int32_t right = plane::whole(side);
    const uint32_t left = uint32_t(right);
    const bool from_side = (right > 0x3FA28F5C && right < 0x3FEF5C29) || (left > 0xBFA28F5C && left < 0xBFEF5C29);
    if (!from_side && ends_with(m_its_charge->m_end)) return;
    const CEntity* const target = target_of(*m_entity);
    if (!target) return;
    const float here = m_entity->place.place().x, there = target->place.place().x, far = std::fabs(canonical(here - there));
    if (((there > here && side < 0) || (there < here && side > 0)) && plane::whole(far) > kFar) {
        ends_with(m_its_charge->m_end);
        return;
    }
    if (!(m_its_charge->m_near > far)) return;
    if ((!m_its_charge->m_needs_room || has_room()) && ends_with(m_its_charge->m_hit)) return;
    if (m_its_charge->m_needs_room) ends_with(m_its_charge->m_other_hit);
}

bool CChargeAttack::has_room() const {
    constexpr uint32_t kStopping = 3;
    auto* const moves = dynamic_cast<CCharacterMovement*>(m_entity->way(Way::kMovement));
    const auto* const walks = dynamic_cast<const CEnemyMovement*>(m_entity->way(Way::kEnemyMovement));
    const Collider* const its = g_level_shapes && moves && walks ? moves->collider() : nullptr;
    if (!its || !its->m_shape) return false;
    const Vector3 here = m_entity->place.place();
    const Matrix& stands = m_entity->place.matrix();
    const Vector2 up = walks->stands_up();
    const auto goes = [this](float from, float ahead, float above) {
        const float there = canonical(canonical(from + canonical(ahead * m_its_charge->m_room_ahead)) + canonical(above * m_its_charge->m_room_above));
        return canonical(there - from);
    };
    const Vector2 way{goes(here.x, stands.rows[0][2], up.x), goes(here.y, stands.rows[1][2], up.y)};
    return !g_level_shapes->m_space.test_way(kStopping, *its->m_shape, place_and_scale(here, {1, 1, 1}), way, nullptr);
}

// Near the end of its path that it looks to, with a wall in front of its collider "bump". Left out: one that doesn't keep to its path (in 0x005A9018).
void CChargeAttack::look_for_wall() {
    static const StringId kBump("bump");
    constexpr float kNear = 16525.0f;                // of 128.5 units, squared; from 0x00710EB0
    auto* const moves = dynamic_cast<CEnemyMovement*>(m_entity->way(Way::kEnemyMovement));
    auto* const colliders = dynamic_cast<CCollisionComponent*>(m_entity->way(Way::kCollision));
    if (!moves || !colliders || !m_entity->way(Way::kAnimation) || action_has(*m_entity, "Turn")) return;
    const GroundPath& path = static_cast<const CAIComponent*>(m_entity->way(Way::kAI))->m_path;
    const uint32_t lines = path.lines();
    const bool onward = moves->walk.m_onward;
    if (path.m_points.empty() || moves->walk.m_line != (lines != 0 && onward ? int32_t(lines) - 1 : 0)) return;   // FIX (A): without a path the original reads through null
    const GroundPath::Line line = path.line(uint32_t(moves->walk.m_line));
    const Vector2 end = onward ? line.to : line.from;
    const Vector3 here = m_entity->place.place();
    const float x = canonical(here.x - end.x), y = canonical(here.y - end.y);
    const float far = canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(here.z * here.z));
    if (!(far < kNear) || !g_level_shapes) return;
    Collider* const front = colliders->find(kBump);
    if (!front || !front->m_shape || !g_level_shapes->m_space.test_shape(moves->stopping, *front->m_shape, front->m_place, nullptr)) return;
    if (m_its_charge->m_wall.empty()) {
        ends_with(m_its_charge->m_end);
    } else if (start_action(*m_entity, m_its_charge->m_wall.c_str())) {
        moves->turn_round(false);
        m_is_ending = true;
    }
}

bool CChargeAttack::may_be_chosen(const AttackAsked& asked, int32_t number) const {
    if (!CAttack::may_be_chosen(asked, number)) return false;
    if (asked.m_minds_look) {
        const int32_t side = plane::whole(m_entity->place.angles().y);
        if (uint32_t(side) < 0xBFC00000 && side < 0x3FC00000) return false;   // 1.5 to either side, compared as whole numbers
    }
    const auto* const ai = dynamic_cast<const CAIComponent*>(m_entity->way(Way::kAI));
    return !ai || ai->m_reached;
}

}  // namespace msr::game
