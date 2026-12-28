// The life parts of what covers a door: a shield, which breaks under one weapon, and the eyes that ask for the Spazer Beam. docs/doors.md, "Shields".
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/sound/sound_id.h"
#include "game/world/item_life.h"

namespace msr::game {

struct HeldModel;

// vtable 0x006DF610
class CCharClassDoorShieldLifeComponent : public CCharClassItemLifeComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x68;
    static CClass s_class;   // @ 0x007909A8
    static void declare(Declare<CCharClassDoorShieldLifeComponent>& d);   // @ 0x00438794
    const CClass* get_class() const override { return &s_class; }

    bool m_by_material = false;                      // +0x60, it fades by its materials' first color, and not by its effects part
    float m_goes_after = 0;                          // +0x64, seconds from its end until it begins to
};

// vtable 0x006D9360
class CDoorShieldLifeComponent : public CItemLifeComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x10C;
    static CClass s_class;   // @ 0x00790CB8
    static void declare(Declare<CDoorShieldLifeComponent>& d);       // @ 0x003C645C
    const CClass* get_class() const override { return &s_class; }

    enum class Tint : uint8_t { kNone = 0, kRed = 1, kGreen = 2, kYellow = 3 };

    CDoorShieldLifeComponent() = default;                            // @ 0x003C7238
    void pre_begin_play() override;                                  // @ 0x003C5E04
    void begin_play() override;                                      // @ 0x003C71D0
    void player_is_reset(Blackboard& kept) override;                 // one that was broken before is gone. @ 0x003C6588
    void step(float delta) override;                                 // @ 0x003C6DA4
    HitResult hit(Hit& hit) override;                                // @ 0x003C6E08
    Passes lets_through(uint32_t kinds, const Collider* touched) const override;   // @ 0x003C6354
    bool breaks(Hit& hit) override;                                  // it loses life, and may end. @ 0x003C6098

    String m_hurt_sound;                             // +0xC8
    String m_end_sound;                              // +0xDC
    float m_hurt_effect_for = 0x1.333334p-3f;        // +0xF0, seconds; 0.15
    Tint m_tint = Tint::kNone;                       // +0xF4
    StringId m_was_broken;                           // +0xF8, "entity_NAME_dead": what the blackboard has it under
    sound::SoundId m_hums = 0;                       // +0xFC
    float m_goes_in = 0;                             // +0x104, seconds until it fades
    // +0x108 not kept, 4 bytes: its settings once more

 protected:
    HeldModel* model() const;                                        // null without one
    bool is_broken() const;                                          // in 0x003C6E08 and 0x00413FD4
    void keep_broken();                                              // on the blackboard. @ 0x003C68CC

 private:
    void hum();                                                      // by its tint, while it is there. @ 0x003C6664
    void go(float seconds);                                          // it fades, and is gone a little later. @ 0x003C5FA0
};

// Three eyes that shut when they are hit and open again; it is hurt only while all three are shut at once. vtable 0x006DD09C
class CDoorSpazerBeamLifeComponent : public CDoorShieldLifeComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x118;
    static CClass s_class;   // @ 0x00790D44
    static void declare(Declare<CDoorSpazerBeamLifeComponent>&) {}   // @ 0x00413ED8
    const CClass* get_class() const override { return &s_class; }

    CDoorSpazerBeamLifeComponent() = default;                        // in 0x00413E80
    void step(float delta) override;                                 // @ 0x00413EDC
    HitResult hit(Hit& hit) override;                                // @ 0x00413FD4

    float m_shut_for[3] = {0, 0, 0};                 // +0x10C, seconds, of each eye

 private:
    void show_lid(int eye, bool shown);                              // @ 0x003AB26C, 0x003AB28C
};

}  // namespace msr::game
