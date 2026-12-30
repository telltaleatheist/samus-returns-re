#include "game/world/baby_movement.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/reflection/declare.h"
#include "game/world/action_tags.h"
#include "game/world/entity.h"

namespace msr::game {

using crt::canonical;

constinit CClass CBabyHatchlingMovement::s_class = a_class<CBabyHatchlingMovement, CSideEnemyMovement>("CBabyHatchlingMovement");

namespace {
constexpr const char* kIgnoresDepth = "Baby Hatchling Ignore Snap To Rail";   // the tag of an action that has a depth of its own
}

void CBabyHatchlingMovement::declare(Declare<CBabyHatchlingMovement>& d) { d.field<&CBabyHatchlingMovement::m_depth>("m_fSnapTo", 170.0f); }

void CBabyHatchlingMovement::step(float delta) {
    constexpr int32_t kHardly = 0x3DCCCCCD;          // 0.1
    CSideEnemyMovement::step(delta);
    const float way = canonical(m_depth_to - m_depth);
    if (plane::whole(std::fabs(way)) <= kHardly) return;
    const float most = canonical(m_depth_speed * delta);
    if (std::fabs(way) < most) m_depth = m_depth_to;
    else m_depth = canonical(m_depth + canonical((way > 0 ? 1.0f : -1.0f) * most));
}

void CBabyHatchlingMovement::find_ground_height(StepFrame& frame) {
    if (action_has(*entity, kIgnoresDepth)) return;
    Vector3 place = frame.to.place();
    place.z = m_depth;
    frame.to.put_at(place);
}

bool CBabyHatchlingMovement::turns_as_it_moves() const { return !action_has(*entity, kIgnoresDepth); }

CBabyHatchlingMovement* baby_movement_of(const CEntity& entity) { return dynamic_cast<CBabyHatchlingMovement*>(entity.way(Way::kMovement)); }

}  // namespace msr::game
