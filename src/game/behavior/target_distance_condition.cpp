#include "game/behavior/target_distance_condition.h"

#include <cmath>

#include "crt/arm_float.h"
#include "game/behavior/node_values.h"
#include "game/collision/plane.h"
#include "game/reflection/declare.h"

namespace msr::game {
namespace {
using Compare = CTargetDistanceCondition::Compare;
using Side = CTargetDistanceCondition::Side;
using Axis = CTargetDistanceCondition::Axis;

constexpr Choices<Compare>::Choice kCompareNames[] = {
    {"<", Compare::kLess}, {"<=", Compare::kLessOrEqual}, {"==", Compare::kEqual},
    {">=", Compare::kGreaterOrEqual}, {">", Compare::kGreater},
};
constexpr Choices<Side>::Choice kSideNames[] = {
    {"ALL", Side::kAll}, {"UP", Side::kUp}, {"DOWN", Side::kDown}, {"LEFT", Side::kLeft}, {"RIGHT", Side::kRight},
};
constexpr Choices<Axis>::Choice kAxisNames[] = {{"BOTH", Axis::kBoth}, {"X", Axis::kX}, {"Y", Axis::kY}};

constexpr Choices<Compare> kCompare{kCompareNames, Compare::kNone};
constexpr Choices<Side> kSide{kSideNames, {}};
constexpr Choices<Axis> kAxis{kAxisNames, {}};

using Mode = CTargetDistanceBoxCondition::Mode;
constexpr Choices<Mode>::Choice kModeNames[] = {{"IN", Mode::kInside}, {"OUT", Mode::kOutside}};
constexpr Choices<Mode> kMode{kModeNames, {}};       // @ 0x005E4F8C, 0x005E4FB8
}  // namespace

constinit CClass CTargetDistanceCondition::s_class =
    a_class<CTargetDistanceCondition, CBaseCondition>("CTargetDistanceCondition");
constinit CClass CTargetDistanceBoxCondition::s_class = a_class<CTargetDistanceBoxCondition, CBaseCondition>("CTargetDistanceBoxCondition");

// @ 0x002917FC
void CTargetDistanceCondition::declare(Declare<CTargetDistanceCondition>& d) {
    using C = CTargetDistanceCondition;
    d.field<&C::distance>("m_fDistance", 0.0f);
    d.field<&C::distance_property>("m_sDistance", "");
    d.field<&C::offset>("m_vOffset", {0.0f, 0.0f, 0.0f});
    d.choice<&C::compare, kCompare>("m_eCompareOperator", "<=");
    d.choice<&C::side, kSide>("m_eMode", "ALL");
    d.choice<&C::axis, kAxis>("m_eAxis", "BOTH");
}

bool CTargetDistanceCondition::holds() const {
    using crt::canonical;
    constexpr int32_t kHardly = 0x38D1B717;          // 0.0001, compared as whole numbers; from 0x00291C1C
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    if (!target) return false;
    float wanted = distance;
    if (!distance_property.empty()) find_number(m_entity, distance_property, &wanted);
    const Vector3 here = m_entity->place.place(), there = target->place.place();
    const float x = canonical(there.x - canonical(here.x + offset.x)), y = canonical(there.y - canonical(here.y + offset.y)), z = canonical(there.z - canonical(here.z + offset.z));
    const float up = x * 0.0f + y + z * 0.0f, left = -x + y * 0.0f + z * 0.0f;
    if ((side == Side::kUp && up < 0) || (side == Side::kDown && up > 0) || (side == Side::kLeft && left < 0) || (side == Side::kRight && left > 0)) return false;
    const float far = axis == Axis::kX ? std::abs(x) : axis == Axis::kY ? std::abs(y) : canonical(std::sqrt(canonical(canonical(x * x) + canonical(y * y)) + canonical(z * z)));
    switch (compare) {
        case Compare::kLess: return far < wanted;
        case Compare::kLessOrEqual: return far <= wanted;
        case Compare::kEqual: return plane::whole(std::abs(canonical(far - wanted))) < kHardly;
        case Compare::kGreaterOrEqual: return far >= wanted;
        case Compare::kGreater: return far > wanted;
        case Compare::kNone: break;
    }
    return false;
}

void CTargetDistanceBoxCondition::declare(Declare<CTargetDistanceBoxCondition>& d) {
    using C = CTargetDistanceBoxCondition;
    d.field<&C::m_width>("m_fWidth", 0.0f);
    d.field<&C::m_width_name>("m_sWidth", "");
    d.field<&C::m_height>("m_fHeight", 0.0f);
    d.field<&C::m_height_name>("m_sHeight", "");
    d.field<&C::m_offset>("m_vOffset", {0.0f, 0.0f, 0.0f});
    d.field<&C::m_offset_name>("m_sOffset", "");
    d.choice<&C::m_mode, kMode>("m_eMode", "IN");
}

bool CTargetDistanceBoxCondition::holds() const {
    using crt::canonical;
    const CEntity* const target = m_entity ? target_of(*m_entity) : nullptr;
    if (!target) return false;
    float width = m_width, height = m_height;
    Vector3 offset = m_offset;
    if (!m_width_name.empty()) find_number(m_entity, m_width_name, &width);
    if (!m_height_name.empty()) find_number(m_entity, m_height_name, &height);
    if (!m_offset_name.empty()) find_place(m_entity, m_offset_name, &offset);
    const Vector3 here = m_entity->place.place(), there = target->place.place();
    const float x = canonical(here.x + offset.x), y = canonical(here.y + offset.y), across = canonical(width * 0.5f), up = canonical(height * 0.5f);
    const bool inside = there.x > canonical(x - across) && there.x < canonical(x + across) && there.y > canonical(y - up) && there.y < canonical(y + up);
    return inside != (m_mode != Mode::kInside);
}

}  // namespace msr::game
