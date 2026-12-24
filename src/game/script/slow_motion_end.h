// The script function that is called when slow motion ends. docs/game-object.md, "Time and slow motion".
#pragma once
#include <vector>

#include "game/base/string.h"
#include "game/script/arguments.h"

namespace msr::script {

// The original keeps the values as a table of properties, Param1 and on.
struct SlowMotionValues {
    std::vector<HeldValue> values;
};

// Calls it, with values if it has any, each a letter of `kinds`. The second half of 0x00143A60
void call_slow_motion_end(const String& function, const String& kinds, const SlowMotionValues* values);

}  // namespace msr::script
