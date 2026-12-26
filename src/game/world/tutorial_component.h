// The first level's tutorials: each asks for its message while the player is in its place, notices that they did what it teaches, and is gone for good once they leave. docs/tutorials.md
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/world/block_listener.h"
#include "game/world/component.h"
#include "game/world/entity.h"

namespace msr::game {

class CAimComponent;

// vtable 0x006D2ACC
class CTutorialComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x58;
    static CClass s_class;   // @ 0x00792458
    static void declare(Declare<CTutorialComponent>& d);             // @ 0x0034E3F8
    const CClass* get_class() const override { return &s_class; }

    CTutorialComponent() = default;                                  // @ 0x0034E36C, 0x0034EBBC
    ~CTutorialComponent() override = default;                        // @ 0x0034EC28

    void begin_play() override;                                      // @ 0x0034EB74
    void renew() override;                                           // @ 0x0034E3D4
    void player_is_reset(Blackboard& kept) override;                 // one that was done is gone, with its trigger. @ 0x0034E4F0

    // Called by the script of its entity, whose trigger the player went into or out of.
    void on_enter() { goes_in(); }                                   // vtable +0x84. @ 0x0034EB4C
    void on_exit() { goes_out(); }                                   // vtable +0x8C. @ 0x0034EA80

    StringId m_was_done;                             // +0x30, what the blackboard has it under
    String m_trigger;                                // +0x34, the entity's name
    bool m_is_inside = false;                        // +0x48
    int32_t m_done = 0;                              // +0x4C
    int32_t m_done_at = 2;                           // +0x50, m_done is that once the player did it
    EntityHandle m_samus;                            // +0x54, there her aim itself

 protected:
    virtual void goes_in() { m_is_inside = true; }   // vtable +0x80. @ 0x0034EB64
    virtual void goes_out();                         // vtable +0x88. @ 0x0034EA98
    const CAimComponent* aim() const;                // hers; null without her

 private:
    void delete_both();                              // its trigger and its own entity, by the next settle(). In 0x0034EA98 and 0x0034E4F0
};

// One that hears of blocks that break. There is one such at a time: the one that was last gone into. No class of the original's, where each of the three has it.
class CTutorialOfBlocks : public CTutorialComponent,     // +0x00
                          public BlockListener {         // +0x58
 public:
    static constexpr uint32_t k3dsSize = 0x5C;

    ~CTutorialOfBlocks() override { stop_listening(); }              // inline in each

 protected:
    void listen();                                                   // inline in each
    static void stop_listening_any();                                // whichever listens
    void stop_listening();                                           // unless another does
};

// vtable 0x006DABFC
class CTutorialMissileComponent : public CTutorialOfBlocks {
 public:
    static constexpr uint32_t k3dsSize = 0x60;
    static CClass s_class;   // @ 0x00792584
    static void declare(Declare<CTutorialMissileComponent>&) {}      // @ 0x003E49A4
    const CClass* get_class() const override { return &s_class; }

    CTutorialMissileComponent();                                     // @ 0x003E48DC
    ~CTutorialMissileComponent() override = default;                 // @ 0x003E4A7C
    void renew() override;                                           // @ 0x003E4960
    void step(float delta) override;                                 // @ 0x003E49E0
    void block_broke() override { m_done = 2; }                      // @ 0x005E3C64

    bool m_listened = false;                         // +0x5C: it only begins to once, also when another took its place since

 protected:
    void goes_in() override;                                         // @ 0x003E4A38
    void goes_out() override;                                        // it listens on until it is done. @ 0x003E49A8
};

// vtable 0x006D9B18
class CTutorialAimingComponent : public CTutorialOfBlocks {
 public:
    static constexpr uint32_t k3dsSize = 0x5C;
    static CClass s_class;   // @ 0x007923CC
    static void declare(Declare<CTutorialAimingComponent>&) {}       // @ 0x003CB6DC
    const CClass* get_class() const override { return &s_class; }

    CTutorialAimingComponent();                                      // @ 0x003CB624
    ~CTutorialAimingComponent() override = default;                  // @ 0x003CB7B0
    void renew() override;                                           // @ 0x003CB6A0
    void step(float delta) override;                                 // @ 0x003CB708
    void block_broke() override;                                     // @ 0x005E3C48

 protected:
    void goes_in() override;                                         // @ 0x003CB784
    void goes_out() override;                                        // @ 0x003CB6E0
};

// To aim while she hangs from an edge. vtable 0x006DEE54
class CTutorialMissileAimingComponent : public CTutorialOfBlocks {
 public:
    static constexpr uint32_t k3dsSize = 0x80;
    static CClass s_class;   // @ 0x007924E4
    static void declare(Declare<CTutorialMissileAimingComponent>& d);   // @ 0x004319D8
    const CClass* get_class() const override { return &s_class; }

    CTutorialMissileAimingComponent();                               // @ 0x004318D0
    ~CTutorialMissileAimingComponent() override = default;           // @ 0x00431BD8
    void renew() override;                                           // @ 0x00431974
    void step(float delta) override;                                 // @ 0x00431AB4
    void block_broke() override;                                     // @ 0x005E3C74

    String m_charge_effect;                          // +0x5C, nothing found reads it
    float m_shows_after = 5;                         // +0x70, seconds of hanging inside
    float m_hung_for = 0;                            // +0x74, those so far; leaving doesn't set it back
    // +0x78 not kept, 8 bytes: a number that nothing found reads, and Samus's animation part, which m_samus has

 protected:
    void goes_in() override;                                         // @ 0x00431B7C
    void goes_out() override;                                        // @ 0x00431A8C

 private:
    bool she_hangs() const;                                          // @ 0x001EB9D4
};

}  // namespace msr::game
