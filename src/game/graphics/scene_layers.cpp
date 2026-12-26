#include "game/graphics/scene_layers.h"

#include "game/graphics/frame_drawing.h"
#include "game/graphics/scene_steps.h"

namespace msr::game {

namespace {

ScenePass* pass_at(int32_t number) {
    List<ScenePass*>& passes = g_frame_drawing->m_scene->m_passes;
    return uint32_t(number) < passes.size() ? passes.begin()[number] : nullptr;
}

}  // namespace

bool has_pass(int32_t number) { return uint32_t(number) < g_frame_drawing->m_scene->m_passes.size(); }

void empty_pass(int32_t number) {
    if (ScenePass* const pass = pass_at(number)) pass->delete_layer();
}

void fill_pass(int32_t number) {
    g_frame_drawing->m_scene->begin();
    free_put_off();
    show_pictures();
    if (ScenePass* const pass = pass_at(number)) pass->new_layer();
}

void leave_out_things(int32_t number, bool out) {
    if (ScenePass* const pass = pass_at(number)) pass->leave_out(out);
}

bool put_in_pass(uint32_t& marks, PassObject& object, int32_t number) {
    ScenePass* const pass = pass_at(number);
    if (!pass || pass_of(marks) == number) return false;
    marks = (marks & ~kNoPass) | (uint32_t(number) & 0xF) << 12;
    if (!(marks & 1)) return false;
    pass->add(&object);
    return true;
}

void take_from_pass(uint32_t& marks, PassObject& object) {
    if (!(marks & 1)) return;
    ScenePass* const pass = pass_at(pass_of(marks));
    marks |= kNoPass;
    if (pass) pass->remove(&object);
}

void show_through(CameraObject* camera, int32_t number) {
    if (ScenePass* const pass = pass_at(number)) pass->set_camera(camera ? &camera->m_object : nullptr);
}

bool sees_through(const CameraObject* camera, int32_t number) {
    if (!camera) return false;
    const ScenePass* const pass = pass_at(number);
    return pass && pass->m_camera == &camera->m_object;
}

void delete_object(CameraObject* camera, int32_t pass) { delete_held(camera, pass); }

}  // namespace msr::game
