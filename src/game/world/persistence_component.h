// The part of a thing that is there only once: it is off when a value that the game keeps says that it was. docs/entities.md, "There only once"
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/world/component.h"

namespace msr::game {

// vtable 0x006DE3E8
class CCharClassPersistenceComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x40;
    static CClass s_class;   // @ 0x007917E0
    static void declare(Declare<CCharClassPersistenceComponent>& d);   // @ 0x0042CBB0
    const CClass* get_class() const override { return &s_class; }

    // Which value: the first that has a name counts as it is written, any of the three as it is read.
    StringId m_truth{""};                            // +0x30
    StringId m_count{""};                            // +0x34
    StringId m_number{""};                           // +0x38
    StringId m_section{""};                          // +0x3C, where it is kept; "": with the level
};

// vtable 0x006D6264
class CPersistenceComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x34;
    static CClass s_class;   // @ 0x0079186C
    static void declare(Declare<CPersistenceComponent>&) {}          // @ 0x0039B534
    const CClass* get_class() const override { return &s_class; }

    CPersistenceComponent() = default;                               // @ 0x0039B4F4

    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x0039BD34
    void begin_play() override;                                      // @ 0x0039BD14
    void player_is_reset(Blackboard& kept) override;                 // it goes off when the value is set or above 0. @ 0x0039B560
    void happened(int16_t kind);                                     // an event of its entity's action, 156: keep(). vtable +0x74. @ 0x0039B538
    void keep();                                                     // writes whether its entity is there. @ 0x0039B7E8

    const CCharClassPersistenceComponent* m_its_persistence = nullptr;   // +0x30

 private:
    uint32_t section() const;
};

}  // namespace msr::game
