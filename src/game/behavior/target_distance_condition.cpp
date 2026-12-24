#include "game/behavior/target_distance_condition.h"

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

}  // namespace msr::game
