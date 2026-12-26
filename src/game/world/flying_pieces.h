// What a creature of ice breaks into. docs/freezing.md, "The pieces".
#pragma once
#include "game/base/string_id.h"
#include "game/math/vector3.h"

namespace msr::game {

class CEntity;

// So many entities of that actor fly off from where the creature is, or from the joint "DC_Ice" of their own model if it has one, each with one of the model's four shapes and a speed between those two. They
// are gone after two seconds. @ 0x0026D768
void fly_off_in_pieces(const CEntity& from, const StringId& actor, int count, const Vector3& least, const Vector3& most);

}  // namespace msr::game
