// The surroundings' way into the drawing.
#include <algorithm>

#include "game/graphics/frame_drawing.h"
#include "game/graphics/scene.h"
#include "game/graphics/surroundings.h"
#include "game/graphics/world_drawer.h"

namespace msr::game {
namespace {

// Null: no drawing, or its first pass is no world's, where the original's flat pass answers nothing.
WorldItemDrawer* world() {
    Scene* const scene = g_frame_drawing ? g_frame_drawing->m_scene : nullptr;
    return scene && scene->m_passes.size() > kPassWorld ? scene->m_passes[kPassWorld]->m_kind->world_drawer() : nullptr;
}

}  // namespace

void set_world_fog_color(const float (&color)[4]) {
    if (WorldItemDrawer* const drawer = world()) drawer->set_fog(color, drawer->m_fog_start, drawer->m_fog_end);
}
void world_fog_color(float (&color)[4]) {
    if (const WorldItemDrawer* const drawer = world()) std::copy_n(drawer->m_fog_color, 4, color);
}
void set_world_fog_reach(float reach) {
    if (WorldItemDrawer* const drawer = world()) drawer->m_fog_reach = reach;
}
float world_fog_reach() {
    const WorldItemDrawer* const drawer = world();
    return drawer ? drawer->m_fog_reach : 1.0f;
}
void turn_world_fog(bool on) {
    if (WorldItemDrawer* const drawer = world()) drawer->m_fog = on;
}
void set_world_fog_range(float start, float end) {
    if (WorldItemDrawer* const drawer = world()) drawer->set_fog(drawer->m_fog_color, start, end);
}

void tell_world_effect(EffectNumber which, const float (&value)[4]) {
    if (WorldItemDrawer* const drawer = world()) drawer->tell_effect(which, value);
}
// The original also tells the top screen's overlay pass, whose drawer hears of nothing.
void choose_picture_effect(PictureEffect which) {
    if (!g_frame_drawing || g_frame_drawing->m_effect == which) return;
    g_frame_drawing->m_effect = which;
    if (which == PictureEffect::kNone) {
        tell_world_effect(EffectNumber::kOn, {0, 0, 0, 0});
        tell_world_effect(EffectNumber::kWhich, {0, 0, 0, 0});
    } else {
        tell_world_effect(EffectNumber::kOn, {1, 1, 1, 1});
        tell_world_effect(EffectNumber::kWhich, {static_cast<float>(which), 0, 0, 0});
    }
}

void step_player_light(float) {}
void color_player_light(const float (&)[3][4]) {}
void set_player_light_range(float, float) {}

}  // namespace msr::game
