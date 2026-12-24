#include "game/behavior/base_condition.h"

#include "game/reflection/declare.h"

namespace msr::game {

constinit CClass CBehavior::s_class = an_abstract_class<CBehavior, CTypedObject>("CBehavior");

// @ 0x0029D39C
void CBehavior::declare(Declare<CBehavior>&) {}

namespace {
constexpr Choices<BehaviorStatus>::Choice kStatusNames[] = {
    {"Invalid", BehaviorStatus::kInvalid}, {"Running", BehaviorStatus::kRunning}, {"Aborting", BehaviorStatus::kAborting},
    {"Suspended", BehaviorStatus::kSuspended}, {"Success", BehaviorStatus::kSuccess}, {"Failed", BehaviorStatus::kFailed},
    {"Aborted", BehaviorStatus::kAborted},
};
constexpr Choices<BehaviorStatus> kStatus{kStatusNames, BehaviorStatus::kNone};
}  // namespace

constinit CClass CBaseCondition::s_class = an_abstract_class<CBaseCondition, CBehavior>("CBaseCondition");

// @ 0x0027B93C
void CBaseCondition::declare(Declare<CBaseCondition>& d) {
    using C = CBaseCondition;
    d.field<&C::negate>("m_bNegate", false);
    d.choice<&C::on_true, kStatus>("m_eReturnStatusSuccess", "Success");
    d.choice<&C::on_false, kStatus>("m_eReturnStatusFailed", "Failed");
}

}  // namespace msr::game
