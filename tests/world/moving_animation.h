// An animation made up for a probe, which carries its creature.
#pragma once

#include <bit>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "game/graphics/animation.h"
#include "game/resource/model_file.h"
#include "game/world/animation_component.h"

// An animation of so many frames in which its first joint goes that far.
inline msr::game::KeptAnimation* moving_by(uint32_t frames, const msr::Vector3& way) {
    using namespace msr;
    using namespace msr::game;
    const auto bits = [](float value) { return std::bit_cast<uint32_t>(value); };
    std::vector<uint32_t> file(5 + 10);
    file[3] = bits(float(frames)), file[4] = 1, file[5] = name_hash("DC_RootMotion");
    const float far[] = {way.x, way.y, way.z}, whole = float(frames);
    for (uint32_t axis = 0; axis < 3; ++axis) {
        file[6 + axis] = uint32_t(file.size() * 4);
        file.push_back(2);
        for (const float value : {0.0f, 0.0f, far[axis] / whole, far[axis] / whole, whole, far[axis], far[axis] / whole, far[axis] / whole}) file.push_back(bits(value));
    }
    static std::vector<std::vector<uint32_t>> kept;  // these stay to the end
    kept.push_back(std::move(file));
    auto* const read = new resource::AnimationFile({reinterpret_cast<const uint8_t*>(kept.back().data()), kept.back().size() * 4});
    auto* const made = new KeptAnimation;
    made->m_animation.m_object = std::make_unique<AnimationObject>();
    made->m_animation.m_object->m_animation = read;
    return made;
}
