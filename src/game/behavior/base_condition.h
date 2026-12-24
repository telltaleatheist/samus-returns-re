// Behavior trees: the node every other derives from, and the node that asks a question.
#pragma once
#include "game/reflection/class.h"

namespace msr::game {

// Its own members, +0x08 to +0x14, come with the code that uses them.
// vtable 0x006E4000
class CBehavior : public CTypedObject {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x0077EB88
    static void declare(Declare<CBehavior>&);
    const CClass* get_class() const override { return &s_class; }
};

enum class BehaviorStatus : uint8_t { kNone, kInvalid, kRunning, kAborting, kSuspended, kSuccess, kFailed, kAborted };

// vtable 0x006E11D0
class CBaseCondition : public CBehavior {
 public:
    static CClass s_class;   // @ 0x0077EB08
    static void declare(Declare<CBaseCondition>& d);
    const CClass* get_class() const override { return &s_class; }

    bool negate = false;                                 // +0x18
    BehaviorStatus on_true = BehaviorStatus::kSuccess;   // +0x19
    BehaviorStatus on_false = BehaviorStatus::kFailed;   // +0x1A
};

}  // namespace msr::game
