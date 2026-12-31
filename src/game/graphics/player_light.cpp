#include "game/graphics/player_light.h"

#include <bit>

#include "crt/arm_float.h"
#include "game/graphics/scene.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/surroundings.h"
#include "game/math/unit.h"

namespace msr::game {
namespace {

using crt::canonical;

constexpr Vector3 kAway{0.0f, 100.0f, 250.0f};   // 0x00704D30, from her
constexpr float kFollows = 7.0f;                 // 0x00704D40, the part of the way in a second

SceneLight* light() { return g_surroundings && g_surroundings->m_light ? g_surroundings->m_light->m_object.m_item->light() : nullptr; }

void held(const float (&from)[4], float (&to)[4]) {
    for (int i = 0; i < 4; ++i) to[i] = unit(from[i]);
}

}  // namespace

Vector3 g_player_light_place;
float g_player_light_stepped;

void step_player_light(Surroundings& around, float delta, const Vector3* her, float now) {
    if (!around.m_has_light || !her) return;
    const Vector3 to{canonical(her->x + kAway.x), canonical(her->y + kAway.y), canonical(her->z + kAway.z)};
    Vector3& at = g_player_light_place;
    if (!around.m_light) {
        around.m_light = new PlayerLight;
        put_in_pass(around.m_light->m_marks, around.m_light->m_object, kPassWorld);
        around.m_light->m_object.set_on(true);
        around.m_light->m_object.m_item->light()->m_at_corners = 0;
        at = to;
    } else {
        const float since = canonical(now - g_player_light_stepped);
        g_player_light_stepped = now;
        float part = 1.0f, rest = 0.0f;
        if (std::bit_cast<int32_t>(since) <= 0x3F800000) {   // a second; a NaN is more
            part = canonical(kFollows * delta);
            part = part <= 0.0f ? 0.0f : part >= 1.0f ? 1.0f : part;
            rest = canonical(1.0f - part);
        }
        const auto between = [&](float from, float there) { return canonical(canonical(from * rest) + canonical(there * part)); };
        at = {between(at.x, to.x), between(at.y, to.y), between(at.z, to.z)};
    }
    around.m_light->m_object.set_place(at);
}

void delete_player_light(Surroundings& around) {
    delete_held(around.m_light, kPassWorld);
    around.m_light = nullptr;
}

void color_player_light(const float (&colors)[3][4]) {
    SceneLight* const it = light();
    if (!it) return;
    float color[4];
    held(colors[0], color), it->set_diffuse(color);
    held(colors[1], color), it->set_highlight(0, color);
    held(colors[2], color), it->set_highlight(1, color);
}

void set_player_light_range(float nearest, float farthest) {
    SceneLight* const it = light();
    if (!it) return;
    it->m_nearest = nearest;
    g_surroundings->m_light->m_object.set_farthest(farthest);
}

bool player_light_colors(float (&colors)[3][4]) {
    const SceneLight* const it = light();
    if (!it) return false;
    held(it->m_diffuse_color, colors[0]);
    held(it->m_highlight_colors[0], colors[1]);
    held(it->m_highlight_colors[1], colors[2]);
    return true;
}

bool player_light_range(float (&range)[2]) {
    const SceneLight* const it = light();
    if (!it) return false;
    const bool in_order = it->m_nearest < it->m_farthest;
    range[0] = in_order ? it->m_nearest : it->m_farthest;
    range[1] = in_order ? it->m_farthest : it->m_nearest;
    return true;
}

}  // namespace msr::game
