#include "game/graphics/scene_layers.h"
#include "game/menus/stage.h"

namespace msr::game {

void make_camera(MenuStage& stage) {
    if (stage.m_camera && stage.m_owns_camera) {
        if (sees_through(stage.m_camera, stage.m_number)) show_through(nullptr, stage.m_number);
        delete_object(stage.m_camera, stage.m_number);
    }
    stage.m_camera = new CameraObject;
    put_in_pass(stage.m_camera->m_marks, stage.m_camera->m_object, stage.m_number);
    stage.m_camera->m_object.m_view->m_scale = 15000.0f;
    stage.m_owns_camera = true;
}

}  // namespace msr::game
