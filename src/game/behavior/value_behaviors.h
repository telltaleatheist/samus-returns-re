// The nodes of behavior trees that ask for, and change, the values that a creature's AI keeps for them. docs/ai.md.
#pragma once
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/behavior/behaviors.h"

namespace msr::game {

// A value has that text. vtable 0x006E2564
class CStringEqualsCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x34;
    static CClass s_class;   // @ 0x0078002C
    static void declare(Declare<CStringEqualsCondition>& d);         // @ 0x0028D894
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0028D920

    String m_text{""};                               // +0x1C
    StringId m_value{""};                            // +0x30
};

// How two numbers compare. vtable 0x006E1338
class CFloatCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static CClass s_class;   // @ 0x0077EFD0
    static void declare(Declare<CFloatCondition>& d);                // @ 0x0027C468
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0027C5D4

    enum class Compare : uint8_t { kNone = 0, kLess = 1, kLessOrEqual = 2, kEqual = 3, kGreaterOrEqual = 4, kGreater = 5 };

    float m_a = 0;                                   // +0x1C
    StringId m_a_name{""};                           // +0x20, a value's that is used instead
    float m_b = 0;                                   // +0x24
    StringId m_b_name{""};                           // +0x28
    Compare m_compare = Compare::kLessOrEqual;       // +0x2C
};

// A value is true. vtable 0x006E122C
class CBoolCondition : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x0077EEB8
    static void declare(Declare<CBoolCondition>& d);                 // @ 0x0027BB14
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0027BB94

    bool m_usual = false;                            // +0x1B, without such a value
    StringId m_value{""};                            // +0x1C
};

// vtable 0x006E3754
class CMultiplyBlackboardValueAction : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x20;
    static CClass s_class;   // @ 0x0077CC3C
    static void declare(Declare<CMultiplyBlackboardValueAction>& d); // @ 0x00299610
    const CClass* get_class() const override { return &s_class; }
    BehaviorStatus run(float delta) override;                        // @ 0x002995C8
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x00299608

    StringId m_value{""};                            // +0x18
    float m_by = -1.0f;                              // +0x1C
};

// Before its last hit the one before that was longer ago than so many seconds, or never. vtable 0x006E3850
class CTimeBetweenImpactsGreaterThan : public CBaseCondition {
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x0077FE88
    static void declare(Declare<CTimeBetweenImpactsGreaterThan>& d); // @ 0x0029A088
    const CClass* get_class() const override { return &s_class; }
    bool holds() const override;                                     // @ 0x0029A104

    float m_seconds = 1.0f;                          // +0x1C
    StringId m_seconds_name{""};                     // +0x20, a value's that is used instead
};

}  // namespace msr::game
