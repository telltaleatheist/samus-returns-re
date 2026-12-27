#include "game/world/level_shapes.h"
#include "game/world/sub_areas.h"

namespace msr::game {

void use_camera_shape(const StringId& name) {
    if (g_level_shapes) g_level_shapes->use_camera(name);
}
void stop_camera_shape(const StringId& name) {
    if (g_level_shapes) g_level_shapes->stop_camera(name);
}
void settle_camera_shapes() {
    if (g_level_shapes) g_level_shapes->m_camera_space.sort();
}

}  // namespace msr::game
