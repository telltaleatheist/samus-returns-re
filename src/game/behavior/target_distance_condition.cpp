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
}  // namespace

constinit CClass CTargetDistanceCondition::s_class =
    a_class<CTargetDistanceCondition, CBaseCondition>("CTargetDistanceCondition");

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

}  // namespace msr::game
