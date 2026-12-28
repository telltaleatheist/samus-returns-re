// The node of behavior trees that only the wallfires have. docs/attacks.md, "The wallfire's flame".
#pragma once
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/behavior/behaviors.h"

namespace msr::game {

// How often one of its attacks comes: what the actions and the times of that one leave of so many seconds is its pause.
// Left out: the attack of those that throw a ball of fire (0x0078BDA0), which isn't ported. vtable 0x006E2204
class CSetWallfireFrequency : public CBaseAction {
 public:
    static constexpr uint32_t k3dsSize = 0x38;
    static CClass s_class;   // @ 0x0077E7D8
    static void declare(Declare<CSetWallfireFrequency>& d);          // @ 0x0028BD88
    const CClass* get_class() const override { return &s_class; }
    void begin() override;                                           // @ 0x0028BE74
    BehaviorStatus run(float) override { return m_how; }             // @ 0x0028BD78
    BehaviorStatus abort() override { return BehaviorStatus::kAborted; }   // @ 0x0028BD80

    String m_attack{""};                             // +0x18
    float m_seconds = 3.0f;                          // +0x2C
    StringId m_seconds_name{""};                     // +0x30, a value's that is used instead
    BehaviorStatus m_how = BehaviorStatus::kFailed;  // +0x34
};

}  // namespace msr::game
