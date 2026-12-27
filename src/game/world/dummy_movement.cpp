#include "game/world/dummy_movement.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/collision/plane.h"
#include "game/graphics/animation_tree.h"
#include "game/reflection/declare.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"

namespace msr::game {

using crt::canonical;

namespace {
Vector3 sum(const Vector3& a, const Vector3& b) { return {canonical(a.x + b.x), canonical(a.y + b.y), canonical(a.z + b.z)}; }
Vector3 less(const Vector3& a, const Vector3& b) { return {canonical(a.x - b.x), canonical(a.y - b.y), canonical(a.z - b.z)}; }
}  // namespace

constinit CClass CCharClassDummyMovement::s_class = a_class<CCharClassDummyMovement, CCharClassMovementComponent>("CCharClassDummyMovement");
constinit CClass CDummyMovement::s_class = a_class<CDummyMovement, CMovementComponent>("CDummyMovement");

void CCharClassDummyMovement::declare(Declare<CCharClassDummyMovement>& d) {
    d.property<&CCharClassDummyMovement::can_fall, &CCharClassDummyMovement::set_can_fall>("m_bCanFall", true);
}

void CDummyMovement::renew() {
    CMovementComponent::renew();
    m_on = {};
}

void CDummyMovement::hang_on(CEntity& on, const Vector3* off) {
    m_on = EntityHandle(&on);
    m_off = off ? *off : less(entity->place.place(), on.place.place());
}

Vector3 CDummyMovement::place_on(float delta) {
    const Vector3 to = sum(m_on.get()->place.place(), m_off);
    constexpr int32_t kHardly = 0x34000000;          // 1.2e-7
    if (plane::whole(delta) > kHardly) {
        real_speed = scaled(less(to, origin), canonical(1.0f / delta));
        real_speed_length = canonical(std::sqrt(canonical(canonical(canonical(real_speed.x * real_speed.x) + canonical(real_speed.y * real_speed.y)) + canonical(real_speed.z * real_speed.z))));
    }
    return to;
}

Vector3 CDummyMovement::place_by_speed(float delta) const { return sum(origin, scaled(real_speed, delta)); }

void CDummyMovement::take_step(float delta) {
    // Left out: what a player's own movement says of it instead of the tree (0x00351BB8). None has this one.
    const CAnimationComponent* const its = animation_of(*entity);
    if (!its || !its->m_tree || !its->m_tree->m148) return go(delta, nullptr);
    const Matrix ahead = its->motion_ahead(delta, true, true, kMotionPlace);
    const Vector3 motion{ahead.rows[0][3], ahead.rows[1][3], ahead.rows[2][3]};
    go(delta, &motion);
}

void CDummyMovement::go(float delta, const Vector3* motion) {
    CMovementComponent::take_step(delta);
    origin = entity->place.place(), origin_angles = entity->place.angles();
    Vector3 to = m_on.get() ? place_on(delta) : place_by_speed(delta), carried{0, 0, 0};
    if (motion) carried = msr::turned(entity->place.matrix(), *motion);
    to = sum(to, carried);
    if (const auto* const own = dynamic_cast<const CCharClassDummyMovement*>(settings); own && !own->m_can_fall && to.y < m_began_at.y) {
        if (crt::lt_or_nan(m_began_at.y, origin.y)) to.y = m_began_at.y;
        else to = origin;
    }
    entity->place.put_at(to);
    entity->was_placed = true;
}

}  // namespace msr::game
