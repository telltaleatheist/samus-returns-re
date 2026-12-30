#include "game/behavior/steered_ways.h"

#include "game/behavior/node_values.h"

namespace msr::game {

CAINavigationComponent* goes_by(const CEntity* entity) { return ai_of(entity) ? navigation_of(*entity) : nullptr; }

const SteeringMode* steering_of(const CAINavigationComponent& navigation) { return dynamic_cast<const SteeringMode*>(navigation.mode()); }

NavigationOrder to_stand(CEntity& entity) {
    NavigationOrder order;
    order.kind = NavigationOrder::Kind::kStand;
    order.look = Vector3{entity.place.angles().y > 0 ? 1.0f : -1.0f, 0, 0};
    order.how_much = 0.0f;
    order.place = entity.place.place();
    return order;
}

bool goes_through_blocks(const CEntity* entity) {
    const CAIComponent* const ai = ai_of(entity);
    return ai && ai->own() && ai->own()->m_through_blocks;
}

}  // namespace msr::game
