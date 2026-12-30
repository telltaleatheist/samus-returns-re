// What the Diggernaut attacks with its lasers: two or three from the ring at its head go round the room, and eight at once go through all. docs/diggernaut.md, "Its lasers".
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/collision/contact.h"
#include "game/world/actor_class.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"
#include "game/world/component.h"
#include "game/world/entity.h"
#include "game/world/omega_attacks.h"

namespace msr::game {

// vtable 0x006DFAC4
class CCharClassManicMinerBotLaserAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x84;
    static CClass s_class;   // @ 0x007872FC
    static void declare(Declare<CCharClassManicMinerBotLaserAttack>&) {}   // @ 0x00441A68
    const CClass* get_class() const override { return &s_class; }

    CCharClassManicMinerBotLaserAttack() = default;                  // @ 0x00441A6C
};

// vtable 0x006E06A8
class CCharClassManicMinerBotMultiplePiercingLaserAttack : public CCharClassManicMinerBotLaserAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x88;
    static CClass s_class;   // @ 0x00787388
    static void declare(Declare<CCharClassManicMinerBotMultiplePiercingLaserAttack>&) {}   // @ 0x005461CC
    const CClass* get_class() const override { return &s_class; }

    CCharClassManicMinerBotMultiplePiercingLaserAttack() = default;  // @ 0x005461D0

    StringId m_ends{"attackpiercinglaserxend"};                      // +0x84
};

// vtable 0x006E0434
class CCharClassManicMinerBotRotatingLaserAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x9C;
    static CClass s_class;   // @ 0x0078752C
    static void declare(Declare<CCharClassManicMinerBotRotatingLaserAttack>&) {}   // @ 0x00518510
    const CClass* get_class() const override { return &s_class; }

    CCharClassManicMinerBotRotatingLaserAttack() = default;          // @ 0x00518514
    StringId action(const CEntity& own) const override;              // or right out of another attack. @ 0x005CBD90

    StringId m_turns{"attackrotatinglaser"};                         // +0x84
    StringId m_ends{"attackrotatinglaserend"};                       // +0x88
    StringId m_from_whip_to_right{"attackwhippingdrillsl2r2rotlaser"};   // +0x8C
    StringId m_from_whip_to_left{"attackwhippingdrillsr2l2rotlaser"};    // +0x90
    int32_t m_times = 2;                                             // +0x94, how often it goes round
    int32_t m_way = 1;                                               // +0x98; 1: a laser to either side, 2: one ahead and two turned away from it
};

// An attack with lasers that are an actor of their own, whose part tells it as an action of that actor ends. vtable 0x006DAA08
class CManicMinerBotLaserAttack : public COmegaStrikes {             // begins @ 0x003DF788, ends @ 0x003DF72C
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x0078775C
    static void declare(Declare<CManicMinerBotLaserAttack>&) {}      // @ 0x003DF718
    const CClass* get_class() const override { return &s_class; }

    CManicMinerBotLaserAttack() = default;                           // @ 0x003DF93C
    bool action_ended(const Action&) override { return true; }       // vtable +0x44. @ 0x003DF71C
    virtual bool laser_action_ended(const StringId& /*name*/) { return true; }   // vtable +0x48; false: it isn't to be told any more. @ 0x003DF724
    // +0x10 not kept, 4 bytes: its settings once more (0x003DF8E4)

 protected:
    CEntity* make_laser(const StringId& action) const;               // where the machine is and as it is turned. @ 0x003DF520
};

// Eight, from the ring to where the joints of the laser actor are; they are seen a while before they burn. vtable 0x006E0394
class CManicMinerBotMultiplePiercingLaserAttack : public CManicMinerBotLaserAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x30;
    static constexpr int kLasers = 8;
    static CClass s_class;   // @ 0x007877E8
    static void declare(Declare<CManicMinerBotMultiplePiercingLaserAttack>&) {}   // @ 0x00517624
    const CClass* get_class() const override { return &s_class; }

    CManicMinerBotMultiplePiercingLaserAttack() = default;           // @ 0x005175CC
    void take_settings(const CCharClassAttack* its) override;        // @ 0x00517F7C
    void begins() override;                                          // @ 0x00517D38
    void ends() override;                                            // @ 0x0051799C
    void step(float delta) override;                                 // @ 0x005179C8
    void event_148() override;                                       // it shows where they will be. @ 0x0051791C
    bool laser_action_ended(const StringId& name) override;          // @ 0x0051781C

    const CCharClassManicMinerBotMultiplePiercingLaserAttack* m_its_own = nullptr;   // +0x24
    EntityHandle m_laser;                                            // +0x28
    bool m_shows = false;                                            // +0x2C
    bool m_burns = false;                                            // +0x2D

 private:
    void light(bool on) const;                                       // the lasers of the actor, and the opposite of what showed where they go. In 0x005179C8
    void lay(const Vector3& from, const Vector3& to, int which) const;   // @ 0x00517630
    void fade() const;                                               // @ 0x00517E44
};

// From the ring, as it turns with the action, up to whatever is in the way; Samus stops none. vtable 0x006DF7F8
class CManicMinerBotRotatingLaserAttack : public COmegaStrikes {
 public:
    static constexpr uint32_t k3dsSize = 0x50;
    static constexpr int kMost = 3;
    static CClass s_class;   // @ 0x00787A2C
    static void declare(Declare<CManicMinerBotRotatingLaserAttack>&) {}   // @ 0x0043BE04
    const CClass* get_class() const override { return &s_class; }

    CManicMinerBotRotatingLaserAttack() = default;                   // @ 0x0043CAD8
    void take_settings(const CCharClassAttack* its) override;        // @ 0x0043CAA0
    void begins() override;                                          // @ 0x0043C8DC
    void ends() override;                                            // @ 0x0043B638
    void step(float delta) override;                                 // @ 0x0043C3EC
    bool action_ended(const Action& ended) override;                 // @ 0x0043BE74

    const CCharClassManicMinerBotRotatingLaserAttack* m_its_own = nullptr;   // +0x10
    // +0x14 not kept, 4 bytes: for how many seconds it has shot, which nothing reads
    bool m_shoots = false;                                           // +0x18
    int32_t m_done = 0;                                              // +0x1C, how often it went round
    // +0x20 not kept, 8 bytes: always 0

 private:
    bool burns() const;                                              // or only shows where it will go
    void meet(const Vector3& from, const Vector3& to, Touch& end) const;   // `end` stays as it is when nothing stops it. @ 0x0043B7E0
    void show(const Vector3& from, const Touch& end, int which) const;     // @ 0x0043BF18
    void dim(int which, float alpha) const;                          // @ 0x0043BE08
    void ready(bool on) const;                                       // all three, not to be seen yet. 0x0043B6E0
    void put_out() const;                                            // @ 0x0043BCE0
};

// Of the actor that the eight lasers are. vtable 0x006E0058
class CCharClassManicMinerBotLaserComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x44;
    static CClass s_class;   // @ 0x00793850
    static void declare(Declare<CCharClassManicMinerBotLaserComponent>& d);   // @ 0x004483DC
    const CClass* get_class() const override { return &s_class; }

    CCharClassManicMinerBotLaserComponent() = default;               // @ 0x00448388

    String m_camera_on_impact{""};                                   // +0x30, which the actor's file doesn't give
};

// Tells the machine's attack as an action of the lasers' ends. vtable 0x006DD448
class CManicMinerBotLaserComponent : public CComponent,             // +0x00
                                     public ActionEndListener {     // +0x38, there three words
 public:
    static constexpr uint32_t k3dsSize = 0x48;
    static CClass s_class;   // @ 0x007938D0
    static void declare(Declare<CManicMinerBotLaserComponent>&) {}   // @ 0x00419944
    const CClass* get_class() const override { return &s_class; }

    CManicMinerBotLaserComponent() = default;                        // @ 0x00419880
    ~CManicMinerBotLaserComponent() override;                        // @ 0x00419C50
    void begin_play() override;                                      // @ 0x00419AC8
    void put_away() override;                                        // @ 0x004198E8
    bool action_ended(const Action& ended) override;                 // @ 0x00419948
    void set_owner(CEntity* owner) { m_owner = EntityHandle(owner); }   // vtable +0x80. @ 0x004199CC

    // +0x30 not kept, 4 bytes: its settings once more (0x00419C38)
    EntityHandle m_owner;                                            // +0x34, the machine
    ObjectRef m_listened;                                            // +0x44, the animation part that tells it
};

}  // namespace msr::game
