// The elevator as a thing that Samus uses: it takes her to another level, or up or down in the same one. docs/smart-objects.md, "The elevator"
#pragma once
#include "game/world/usable_component.h"

namespace msr::game {

// What it does when it goes up and when it goes down: one that its level calls "..._up" goes up. vtable 0x006DF634
class CCharClassElevatorUsableComponent : public CCharClassUsableComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xB0;
    static CClass s_class;   // @ 0x0079271C
    static void declare(Declare<CCharClassElevatorUsableComponent>& d);   // @ 0x00438914
    const CClass* get_class() const override { return &s_class; }

    CCharClassElevatorUsableComponent() = default;                   // @ 0x00438828
    ~CCharClassElevatorUsableComponent() override = default;         // @ 0x00438818

    StringId m_usable_up;                            // +0xA0
    StringId m_usable_down;                          // +0xA4
    StringId m_usable_arrives_up;                    // +0xA8, with her from another level
    StringId m_usable_arrives_down;                  // +0xAC
};

// vtable 0x006D9420. Left out: its music (0x00172CA4, 0x00365CF4, and that of the level, which goes away as it starts) and what the map is told (0x00508660, 0x0050885C).
class CElevatorUsableComponent : public CUsableComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x204;
    static CClass s_class;   // @ 0x0079279C
    static void declare(Declare<CElevatorUsableComponent>&) {}
    const CClass* get_class() const override { return &s_class; }

    CElevatorUsableComponent() = default;                            // @ 0x003C7320
    ~CElevatorUsableComponent() override = default;                  // @ 0x003C72E0

    void ride_begins() override;                                     // the level's script takes it from there. @ 0x003C75E8

 protected:
    StringId usable_action(uint32_t state) const override;           // @ 0x005BF5BC, 0x005BF5EC
    void player_comes() override;                                    // the level's script again, before the question. @ 0x003C73D8
    void stop_use() override;                                        // @ 0x003C7790
    void go_on_using() override;                                     // @ 0x003C7434
    void end_use(bool says_so) override;                             // @ 0x003C7678
    void leave_ends() override;                                      // she has arrived, and comes back here. @ 0x003C7364

 private:
    const CCharClassElevatorUsableComponent* own() const;
    bool goes_up() const;
};

}  // namespace msr::game
