// Behavior trees: is the target nearer or farther than a distance?
#pragma once
#include "game/behavior/base_condition.h"

namespace msr::game {

// vtable 0x006E2E18
class CTargetDistanceCondition : public CBaseCondition {
 public:
    enum class Compare : uint8_t { kNone, kLess, kLessOrEqual, kEqual, kGreaterOrEqual, kGreater };
    enum class Side : uint8_t { kAll, kUp, kDown, kLeft, kRight };
    enum class Axis : uint8_t { kBoth, kX, kY };

    static constexpr uint32_t k3dsSize = 0x34;
    static CClass s_class;   // @ 0x00780A84
    static void declare(Declare<CTargetDistanceCondition>& d);       // @ 0x002917FC
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x002919D8

    float distance = 0;                        // +0x1C
    StringId distance_property;                // +0x20
    Vector3 offset{0, 0, 0};                   // +0x24
    Compare compare = Compare::kLessOrEqual;   // +0x30
    Side side = Side::kAll;                    // +0x31
    Axis axis = Axis::kBoth;                   // +0x32
};

}  // namespace msr::game
