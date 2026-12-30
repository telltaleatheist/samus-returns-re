// Apart from model_joint.cpp, whose functions many tests have in versions of their own.
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_object.h"
#include "game/world/component.h"
#include "game/world/entity.h"
#include "game/world/model_joint.h"

namespace msr::game {

bool matrix_of_joint(const CEntity& entity, const StringId& name, Matrix* out) {
    CComponent* const model = entity.way(Way::kModelUpdater);
    DrawnModel* const drawn = model ? model->drawn_model() : nullptr;
    return drawn && drawn->joint_place(name, *out);
}

}  // namespace msr::game
