// An entity's part that eases what is seen of it, for tests of who asks where a thing is seen: seen elsewhere, there, off, or no part, by where the entity is. seen_near.py does the same with the original's.
#pragma once
#include <bit>
#include <cmath>

#include "game/world/entity.h"
#include "game/world/interpolation_component.h"

inline void put_seen_near(msr::game::CEntity& entity, msr::game::CInterpolationComponent& its, bool turns_on = true) {
    msr::game::ObjectPlace place = entity.place;
    const msr::Vector3 at = place.place(), angles = place.angles();
    const uint32_t how = (std::bit_cast<uint32_t>(at.x) * 2654435761u + std::bit_cast<uint32_t>(angles.y) * 40503u) >> 29;
    const auto shifted = [](float value, float by) { return by == 0 || !(std::fabs(value) <= 1e30f) ? value : value + by; };
    entity.ways[size_t(msr::game::Way::kInterpolation)] = how > 2 ? &its : nullptr;
    if (turns_on) entity.on = true, entity.waits_for_group = false;
    its.entity = &entity, its.is_enabled = how > 3;
    its.m_place = {shifted(at.x, how == 5 ? 5.0f : how == 6 ? -40.0f : how == 7 ? -150.0f : 0.0f), at.y, at.z};
    its.m_angles = {angles.x, shifted(angles.y, how == 5 ? 0.0625f : how == 6 ? 0.15625f : how == 7 ? -3.0f : 0.0f), angles.z};
}
