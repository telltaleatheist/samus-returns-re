#include "game/graphics/camera_animation.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/graphics/material.h"
#include "game/math/directions.h"
#include "game/math/matrix.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/model_file.h"
#include "game/resource/resource_manager.h"

namespace msr::game {
namespace {

using crt::canonical;

float number(const resource::ModelCurve& curve, float without, float frame) {
    return curve.there ? MovingNumber{curve.count, 4, 0, curve.value, curve.keys}.at(frame) : without;
}

}  // namespace

// FIX (A): a resource that doesn't move a camera holds nothing, where the original reads on as if it did.
std::unique_ptr<KeptCameraAnimation> KeptCameraAnimation::load(resource::ResourceManager& resources, const StringId& file) {
    auto made = std::make_unique<KeptCameraAnimation>();
    if (file.empty()) return made;
    made->m_resource = resources.load(file, resource::Group::Graphics, resource::kAnimation);
    if (!made->m_resource) return nullptr;
    const auto* const graphics = dynamic_cast<const resource::GraphicsResource*>(made->m_resource);
    made->m_file = graphics ? graphics->camera_animation() : nullptr;
    if (made->m_file && !made->m_file->cameras().empty()) made->m_seconds = canonical(made->m_file->cameras()[0].length / kFrames);
    return made;
}

KeptCameraAnimation::~KeptCameraAnimation() {
    if (m_resource) m_resource->manager().give_back(m_resource);
}

// Left out: the matrices, which only what draws the camera itself would need.
void KeptCameraAnimation::at(float seconds, uint32_t which, Vector3& place, Vector3& target, float& field, float& roll) const {
    if (!m_file || which >= m_file->cameras().size()) return;
    const resource::MovedCamera& camera = m_file->cameras()[which];
    const float frame = canonical(std::floor(canonical(canonical(kFrames * seconds) * 100.0f)) * 0.01f);   // 0x001FE6B8
    const auto three = [&](const resource::ModelCurve(&curves)[3], const Vector3& without) {
        return Vector3{number(curves[0], without.x, frame), number(curves[1], without.y, frame), number(curves[2], without.z, frame)};
    };
    place = three(camera.moves_place, camera.place);
    target = three(camera.moves_target, camera.target);
    roll = number(camera.moves_roll, camera.roll, frame);
    field = number(camera.moves_field, camera.field, frame);
}

void KeptCameraAnimation::up_at(float seconds, uint32_t which, Vector3& up) const {
    if (!m_file || which >= m_file->cameras().size()) return;
    Vector3 place{0, 0, 0}, target{0, 0, 0};
    float field = 0, roll = 0;
    at(seconds, which, place, target, field, roll);
    Matrix sees = msr::look_at(place, target, {0, 1, 0});   // 0x001720A8
    if (roll != 0) sees = product(sees, turn_about({sees.rows[2][0], sees.rows[2][1], sees.rows[2][2]}, roll));
    up = {sees.rows[1][0], sees.rows[1][1], sees.rows[1][2]};
}

}  // namespace msr::game
