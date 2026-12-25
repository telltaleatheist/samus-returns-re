#include "game/graphics/scene_layers.h"
#include "game/menus/stage.h"

namespace msr::game {

void make_camera(MenuStage& stage) {
    if (stage.m_camera && stage.m_owns_camera) {
        if (sees_through(stage.m_camera, stage.m_number)) show_through(nullptr, stage.m_number);
        delete_object(stage.m_camera, stage.m_number);
    }
    stage.m_camera = new CameraObject;
    stage.m_camera->m_object.m_view->make_matrices();
    put_in_pass(stage.m_camera->m_marks, stage.m_camera->m_object, stage.m_number);
    SceneCamera& camera = stage.m_camera->m_object;
    camera.look_back({0, 0, 0}, 40.0f, 15000.0f);
    camera.look_along({0, 0, -1});
    camera.m_view->set_m44(-500.0f);
    camera.m_refilled = true;
    camera.set_on(true);
    stage.m_owns_camera = true;
}

}  // namespace msr::game
