#include "game/combat/added_speed.h"

#include <bit>

#include "crt/arm_float.h"
#include "game/world/aim_component.h"
#include "game/world/entity.h"
#include "game/world/grab_component.h"
#include "game/world/movement.h"

namespace msr::game {

// None while one holds the other.
Vector3 added_speed(const CEntity& shooter, const Vector3& direction, uint8_t aims) {
    if (const CGrabComponent* const holds = grab_of(shooter); holds && holds->is_in_grab()) return {0, 0, 0};
    const auto* const movement = static_cast<const CMovementComponent*>(shooter.way(Way::kMovement));
    Vector3 more = movement ? movement->real_speed : Vector3{0, 0, 0};
    if (aims == kAimUp) more.x = 0, more.y = more.y > 0 ? more.y : 0;
    else if (aims == kAimDown) more.x = 0, more.y = more.y > 0 ? 0 : more.y;
    else if (aims <= kAimFrontDown) more.y = 0;
    if ((more.x > 0 && direction.x <= 0) || (more.x < 0 && direction.x >= 0)) more.x = 0;
    if ((more.y > 0 && direction.y <= 0) || (more.y < 0 && direction.y >= 0)) more.y = 0;
    return more;
}

void grow_added_speed(Vector3& added, const CEntity* shooter, Vector3& shooter_was_at, const Vector3& along, float delta) {
    if (!shooter || !shooter->way(Way::kPlayerMovement) || !(delta > 0)) return;
    const Vector3 at = shooter->place.place();
    const float x = crt::canonical(crt::canonical(at.x - shooter_was_at.x) / delta), y = crt::canonical(crt::canonical(at.y - shooter_was_at.y) / delta);
    shooter_was_at = at;
    const auto with = [](float speed, float way) { return (way > 0 && speed > 0) || (way < 0 && speed < 0) ? speed : 0.0f; };
    constexpr int32_t kOne = 0x3F800000;
    constexpr uint32_t kMinusOne = 0xBF800000;
    const auto keep = [](float& most, float speed, float way) {
        if (std::bit_cast<int32_t>(way) >= kOne) most = most > speed ? most : speed;
        else if (std::bit_cast<uint32_t>(way) >= kMinusOne) most = most > speed ? speed : most;
        else return false;
        return true;
    };
    if (!keep(added.x, with(x, along.x), along.x)) keep(added.y, with(y, along.y), along.y);
}

}  // namespace msr::game
