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

// The target is in a box around the creature, or with Mode::kOutside it is not. vtable 0x006E32E0
class CTargetDistanceBoxCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x40;
    static CClass s_class;   // @ 0x007809F8
    static void declare(Declare<CTargetDistanceBoxCondition>& d);    // @ 0x0029789C
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x00297A84

    float m_height = 0;                        // +0x1C
    StringId m_height_name{""};                // +0x20, a value's that is used instead, as the next two
    float m_width = 0;                         // +0x24
    StringId m_width_name{""};                 // +0x28
    Vector3 m_offset{0, 0, 0};                 // +0x2C, of its middle from the creature
    StringId m_offset_name{""};                // +0x38
    enum class Mode : uint8_t { kInside = 0, kOutside = 1 };
    Mode m_mode = Mode::kInside;               // +0x3C
};

}  // namespace msr::game
