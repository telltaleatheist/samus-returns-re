// The speed that a shot or a missile has from who fired it. docs/shots.md.
#pragma once
#include <cstdint>

#include "game/math/vector3.h"

namespace msr::game {

class CEntity;

// As it leaves the gun: of hers what goes its way, by where her upper half aims. Inline at 0x002B0A94 and 0x002DC420.
Vector3 added_speed(const CEntity& shooter, const Vector3& direction, uint8_t aims);
// In each step after it: it only grows, and only of what flies straight along an axis. Without a shooter who is a player nothing changes.
// @ 0x00548150, 0x0036C0BC
void grow_added_speed(Vector3& added, const CEntity* shooter, Vector3& shooter_was_at, const Vector3& along, float delta);

}  // namespace msr::game
