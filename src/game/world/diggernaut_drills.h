// What the Diggernaut attacks with its drills: it whips them across, turns them, and drives them into the floor. docs/diggernaut.md, "What it attacks with".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"
#include "game/world/entity.h"
#include "game/world/omega_attacks.h"
#include "game/world/shock_wave.h"

namespace msr::game {

// What its other attacks need too: the action that all of its body plays, empty without one, and another actor, made where the machine is, or null.
StringId plays_now(const CEntity& machine);
CEntity* make_where_it_is(const CEntity& machine, const StringId& actor);   // 0x001C8540, 0x001D73E0

// vtable 0x006E04AC
class CCharClassManicMinerBotWhippingDrillsAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xA8;
    static CClass s_class;   // @ 0x007875B8
    static void declare(Declare<CCharClassManicMinerBotWhippingDrillsAttack>&) {}   // @ 0x0051881C
    const CClass* get_class() const override { return &s_class; }

    CCharClassManicMinerBotWhippingDrillsAttack() = default;         // @ 0x00518820
    StringId action(const CEntity& own) const override;              // on her side first; and right out of another attack that goes over into this one. @ 0x005CBEC8

    StringId m_from_left{"attackwhippingdrillsl2rinit"};             // +0x84
    StringId m_to_right{"attackwhippingdrillsl2r"};                  // +0x88
    StringId m_ends_left{"attackwhippingdrillsl2rend"};              // +0x8C
    StringId m_turns_right{"attackwhippingdrillsl2rturn"};           // +0x90
    StringId m_from_right{"attackwhippingdrillsr2linit"};            // +0x94
    StringId m_to_left{"attackwhippingdrillsr2l"};                   // +0x98
    StringId m_ends_right{"attackwhippingdrillsr2lend"};             // +0x9C
    StringId m_turns_left{"attackwhippingdrillsr2lturn"};            // +0xA0
    int32_t m_times = 3;                                             // +0xA4
};

// vtable 0x006E0484
class CCharClassManicMinerBotRotatingDrillsAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x84;
    static CClass s_class;   // @ 0x007874A0
    static void declare(Declare<CCharClassManicMinerBotRotatingDrillsAttack>&) {}   // @ 0x00518720
    const CClass* get_class() const override { return &s_class; }

    CCharClassManicMinerBotRotatingDrillsAttack() = default;         // @ 0x00518724
    StringId action(const CEntity& own) const override;              // or right out of another attack. @ 0x005CBE3C
};

// vtable 0x006E045C
class CCharClassManicMinerBotCrushingDrillsAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x88;
    static CClass s_class;   // @ 0x00787270
    static void declare(Declare<CCharClassManicMinerBotCrushingDrillsAttack>&) {}   // @ 0x005186A4
    const CClass* get_class() const override { return &s_class; }

    CCharClassManicMinerBotCrushingDrillsAttack() = default;         // @ 0x005186A8

    float m_wave_seconds = 0.6f;                     // +0x84, until the waves are as far as they go
};

// Across several times, from one side and back. As it ends it may go right over into another attack. vtable 0x006DFC90
class CManicMinerBotWhippingDrillsAttack : public COmegaStrikes {    // ends @ 0x00443548
 public:
    static constexpr uint32_t k3dsSize = 0x28;
    static CClass s_class;   // @ 0x00787AE8
    static void declare(Declare<CManicMinerBotWhippingDrillsAttack>&) {}   // @ 0x0044331C
    const CClass* get_class() const override { return &s_class; }

    CManicMinerBotWhippingDrillsAttack() = default;                  // @ 0x00443784
    void take_settings(const CCharClassAttack* its) override;        // @ 0x0044374C
    void begins() override;                                          // @ 0x004435A4
    bool action_ended(const Action& ended) override;                 // @ 0x00443320

    const CCharClassManicMinerBotWhippingDrillsAttack* m_its_own = nullptr;   // +0x10
    int32_t m_done = 0;                              // +0x14, how often it went across
};

// vtable 0x006DFC44
class CManicMinerBotRotatingDrillsAttack : public COmegaStrikes {    // ends @ 0x00442F54
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x007879A0
    static void declare(Declare<CManicMinerBotRotatingDrillsAttack>&) {}   // @ 0x00442E18
    const CClass* get_class() const override { return &s_class; }

    CManicMinerBotRotatingDrillsAttack() = default;                  // @ 0x00443190
    void begins() override;                                          // @ 0x00442FB0
    bool action_ended(const Action& ended) override;                 // @ 0x00442E1C
    // +0x10 not kept, 4 bytes: its settings once more (0x00443158)
};

// With both at once, and from where each comes down a wave runs along the floor. vtable 0x006DFBF8
class CManicMinerBotCrushingDrillsAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x007876D0
    static void declare(Declare<CManicMinerBotCrushingDrillsAttack>&) {}   // @ 0x00442998
    const CClass* get_class() const override { return &s_class; }

    CManicMinerBotCrushingDrillsAttack() = default;                  // @ 0x00442CE8
    void take_settings(const CCharClassAttack* its) override;        // @ 0x00442CB0
    void begins() override;                                          // what is seen where it strikes is an actor of its own. @ 0x00442B2C
    void ends() override;                                            // @ 0x00442AD4
    void event_148() override;                                       // the drills are down. @ 0x0044299C
    ShockWave wave() const;                                          // from either, along the floor to both sides. In 0x0044299C

    const CCharClassManicMinerBotCrushingDrillsAttack* m_its_own = nullptr;   // +0x10
    EntityHandle m_shows;                            // +0x14
};

}  // namespace msr::game
