#include "game/graphics/screen_point.h"

#include "crt/arm_float.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/scene.h"

namespace msr::game {

ScreenPoint on_screen(const CameraView& camera, const PassView& view, const Vector3& at) {
    constexpr float kPi = 0x1.921fb6p+1f, kHalfTurnInverse = 0x1.6c16c2p-8f;
    const float width = float(view.m_width), height = float(view.m_height), aspect = width / height;
    CameraMatrices whole;
    whole.m_projection = projection(field_down(camera.m_field, aspect) * kPi * kHalfTurnInverse, aspect, 1.0f, 10000000.0f);
    const Vector3 seen = placed(projection_of(whole), placed(camera.m_matrices->m_view, at));
    return {crt::to_s32((seen.x + 1.0f) * width * 0.5f), crt::to_s32((seen.y + 1.0f) * height * 0.5f)};
}

bool find_on_screen(const Vector3& at, uint32_t pass, ScreenPoint& point) {
    if (!g_frame_drawing || !g_frame_drawing->m_on || pass >= g_frame_drawing->m_scene->m_passes.size()) return false;
    const ScenePass& its = *g_frame_drawing->m_scene->m_passes.begin()[pass];
    if (!its.m_camera) return false;
    point = on_screen(*its.m_camera->m_view, its.m_view, at);
    return true;
}

}  // namespace msr::game
