// What files call the statuses of a behavior tree's nodes. docs/ai.md.
#pragma once
#include "game/behavior/base_condition.h"
#include "game/reflection/declare.h"

namespace msr::game {

inline constexpr Choices<BehaviorStatus>::Choice kStatusNames[] = {
    {"Invalid", BehaviorStatus::kInvalid}, {"Running", BehaviorStatus::kRunning}, {"Aborting", BehaviorStatus::kAborting},
    {"Suspended", BehaviorStatus::kSuspended}, {"Success", BehaviorStatus::kSuccess}, {"Failed", BehaviorStatus::kFailed},
    {"Aborted", BehaviorStatus::kAborted},
};
inline constexpr Choices<BehaviorStatus> kStatusChoices{kStatusNames, BehaviorStatus::kNone};

}  // namespace msr::game
