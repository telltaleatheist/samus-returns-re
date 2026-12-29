// A valve in the wall of a Gamma Metroid's cave, by which it flees and comes into the next one. docs/gamma.md, "Valves".
#pragma once
#include "game/base/string_id.h"
#include "game/world/animation_component.h"
#include "game/world/component.h"

namespace msr::game {

// vtable 0x006DDA50
class CCharClassGammaValveComponent : public CCharClassComponent {   // @ 0x0041E32C
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static CClass s_class;   // @ 0x0078D60C
    static void declare(Declare<CCharClassGammaValveComponent>&) {}  // @ 0x0041E36C
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006D4DD8. @ 0x00381700
class CGammaValveComponent : public CComponent,                      // +0x00
                             public ActionEndListener {              // +0x34, four words there: itself, its function and whom it asked
 public:
    static constexpr uint32_t k3dsSize = 0x4C;
    static CClass s_class;   // @ 0x0078D698
    static void declare(Declare<CGammaValveComponent>& d);           // @ 0x00381774
    const CClass* get_class() const override { return &s_class; }

    void begin_play() override;                                      // it hears of its actions' ends. @ 0x00381A38
    void turned_on() override { m_was_on = true; }                 // @ 0x00381BC0
    void step(float delta) override;                                 // one that comes out of a valve is due, or one went into this: its action "delay", as soon as it is on the screen. @ 0x00381898
    bool action_ended(const Action& ended) override;                 // after "use", as the Gamma has gone in, the same. @ 0x003817B4

    StringId m_intro_name{""};                       // +0x44, of the blackboard, whether a Gamma comes out of a valve; empty once "delay" was played
    bool m_was_on = false;                           // +0x48, turned on since one went in

 private:
    void play_delay(uint32_t flags);                 // if it is on the screen
};

}  // namespace msr::game
