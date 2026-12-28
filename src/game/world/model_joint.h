#pragma once
#include "game/base/string_id.h"
#include "game/math/vector3.h"

namespace msr::game {

class CEntity;

// Where a joint of its model is. False, and `out` stays, without a model that has it. @ 0x001BD000
bool place_of_joint(const CEntity& entity, const StringId& name, Vector3* out);

// The name of the model's second joint, or null without two. @ 0x005BC3F0, 0x005BC3D0
const StringId* second_joint(const CEntity& entity);

}  // namespace msr::game
