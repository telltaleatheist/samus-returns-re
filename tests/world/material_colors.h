// The first color of a material of a creature's model, as it is now: what "Material Property Transition" of its action moves.
#pragma once
#include <array>
#include <cstdio>
#include <optional>

#include "game/graphics/model_in_pass.h"
#include "game/world/entity.h"
#include "game/world/model_component.h"

namespace {

std::optional<std::array<float, 4>> color_of(const msr::game::CEntity& one, const char* material) {
    auto* const part = dynamic_cast<msr::game::CModelUpdaterComponent*>(one.way(msr::game::Way::kModelUpdater));
    const msr::game::DrawnModel* const model = part ? part->drawn_model() : nullptr;
    float color[4]{-1, -1, -1, -1};
    if (!model || !model->mix_color(msr::StringId(material), 0, color) || color[0] < 0) return {};
    return std::array{color[0], color[1], color[2], color[3]};
}

}  // namespace
