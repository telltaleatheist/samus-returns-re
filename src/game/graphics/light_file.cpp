#include "game/graphics/light_file.h"

#include <cmath>
#include <utility>

#include "crt/arm_float.h"
#include "game/graphics/light_in_pass.h"
#include "game/graphics/material.h"
#include "game/resource/model_file.h"

namespace msr::game {
namespace {

using crt::canonical;

float number(const resource::ModelCurve& curve, float without, float step) {
    return curve.there ? MovingNumber{curve.count, curve.m08, curve.m0C, curve.value, curve.keys}.at(step) : without;
}

class FileMotion : public LightMotion {
 public:
    FileMotion(const resource::FileLight& file, const SceneLight& first) : m_file(file), m_place(first.m_place), m_direction(first.m_direction) {
        if (file.farthest < file.nearest) std::swap(m_nearest, m_farthest);
    }

    void go_to(SceneLight& light, float step) const override {
        light.m_nearest = number(*m_nearest, light.m_nearest, step);
        light.m_farthest = number(*m_farthest, light.m_farthest, step);
        const auto three = [step](const resource::ModelCurve(&curves)[3], const Vector3& without) {
            return Vector3{number(curves[0], without.x, step), number(curves[1], without.y, step), number(curves[2], without.z, step)};
        };
        struct Color {
            float rgba[4];
        };
        const auto four = [step](const resource::ModelCurve(&curves)[4], const float(&without)[4]) {
            Color color;
            for (int i = 0; i < 4; ++i) color.rgba[i] = number(curves[i], without[i], step);
            return color;
        };
        if (m_file.moves_one[0]) light.m_place = three(m_file.moves_place, m_place);
        if (m_file.moves_one[1]) light.set_ambient(four(m_file.moves_ambient, m_file.ambient).rgba);
        if (m_file.moves_one[2]) light.set_diffuse(four(m_file.moves_diffuse, m_file.diffuse).rgba);
        for (int which = 0; which < 2; ++which)
            if (m_file.moves_one[3 + which]) light.set_highlight(which, four(m_file.moves_highlights[which], m_file.highlights[which]).rgba);
        if (m_file.moves_one[5]) light.m_direction = three(m_file.moves_direction, m_direction);
    }

 private:
    const resource::FileLight& m_file;
    const resource::ModelCurve* m_nearest = &m_file.moves_nearest;
    const resource::ModelCurve* m_farthest = &m_file.moves_farthest;
    Vector3 m_place, m_direction;   // for what no curve moves
};

// @ 0x001E6900
SceneLight* made_from(const resource::FileLight& file) {
    auto* const light = new SceneLight;
    light->m_kind = file.kind;
    light->m_place = file.place;
    const auto& [x, y, z] = file.direction;
    const float long_ = std::sqrt(canonical(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z)));
    const float by = canonical(1.0f / canonical(long_ + 1e-4f));
    light->m_direction = {canonical(x * by), canonical(y * by), canonical(z * by)};
    light->set_diffuse(file.diffuse);
    light->set_highlight(0, file.highlights[0]);
    light->set_highlight(1, file.highlights[1]);
    light->set_ambient(file.ambient);
    light->m_strength = file.strength;
    light->m_nearest = file.nearest;
    light->m_farthest = file.farthest;
    if (file.farthest < file.nearest) std::swap(light->m_nearest, light->m_farthest);
    light->m_angles[0] = file.angles[0];
    light->m_angles[1] = file.angles[1];
    if (file.angles[0] > file.angles[1]) std::swap(light->m_angles[0], light->m_angles[1]);
    light->m_past_end = file.past_end;
    light->m_length = file.length;
    light->m_motion = new FileMotion(file, *light);
    light->go_to(0);
    return light;
}

}  // namespace

void show_light(LightInPass& light, const resource::FileLight& from) {
    bool moves = false;
    for (const bool one : from.moves_one) moves |= one;   // @ 0x005DF61C. The distances alone don't count
    light.show(made_from(from), moves);
}

}  // namespace msr::game
