// The part of a creature that freezes when the Ice Beam hits it. docs/freezing.md.
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/combat/hit.h"
#include "game/sound/sound_id.h"
#include "game/world/component.h"

namespace msr::game {

struct HeldModel;

// vtable 0x006DA0FC. Left out: after_reading (0x003D2DC8), which only copies what the look needs.
class CCharClassFrozenComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xB8;
    static CClass s_class;   // @ 0x0078F264
    static void declare(Declare<CCharClassFrozenComponent>& d);      // @ 0x003D2E64
    const CClass* get_class() const override { return &s_class; }

    bool m_absorbs_ice = false;                      // +0x30, the Ice Beam does no harm to it while it is frozen either
    bool m_goes_to_pieces = true;                    // +0x31, when it dies frozen, in place of its action
    bool m_thaws_by_action = true;                   // +0x32, else all at once
    StringId m_ice_model{""};                        // +0x34
    StringId m_charged_ice_model{""};                // +0x38
    float m_ice_scale = 1.2f;                        // +0x3C
    // +0x40 not kept, 24 bytes: the two models again, with the joint and the size of each
    bool m_keeps_damage = false;                     // +0x58, a frozen one is hurt as much as any
    float m_shakes_for = 0.33f;                      // +0x5C, seconds, before it thaws in the middle of an action
    float m_shakes_by = 3;                           // +0x60
    StringId m_extra_material{""};                   // +0x64
    float m_extra_charged_color_r = 0.52f;           // +0x68, the colors of that material
    float m_extra_charged_color_g = 0.73f;           // +0x6C
    float m_extra_charged_color_b = 0.83f;           // +0x70
    float m_extra_charged_color_a = 0.35f;           // +0x74
    float m_extra_color_r = 0;                       // +0x78
    float m_extra_color_g = 0.66f;                   // +0x7C
    float m_extra_color_b = 0.07f;                   // +0x80
    float m_extra_color_a = 0;                       // +0x84
    float m_extra_thaw_color_r = 0;                  // +0x88
    float m_extra_thaw_color_g = 0.25f;              // +0x8C
    float m_extra_thaw_color_b = 0.5f;               // +0x90
    float m_extra_thaw_color_a = 0.35f;              // +0x94
    float m_extra_usual_color_r = 0;                 // +0x98
    float m_extra_usual_color_g = 0.34f;             // +0x9C
    float m_extra_usual_color_b = 0.28f;             // +0xA0
    float m_extra_usual_color_a = 0.1f;              // +0xA4
    float m_extra_charged_color_acc1 = 0;            // +0xA8
    float m_extra_color_acc1 = 1;                    // +0xAC
    float m_extra_thaw_color_acc1 = 1;               // +0xB0
    float m_extra_usual_color_acc1 = 1;              // +0xB4
};

// vtable 0x006CF3C4. Left out: what stands on it or strikes it. docs/freezing.md has the addresses. How it looks is in frozen_look.cpp.
class CFrozenComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xA0;
    static CClass s_class;   // @ 0x0078F2FC
    static void declare(Declare<CFrozenComponent>& d);               // @ 0x002EFE54
    const CClass* get_class() const override { return &s_class; }

    // "In frame": in the middle of an action, by its tag "Freeze In Frame". Else it plays "frozen".
    enum class State : uint8_t {
        kNot = 0, kThaws = 1, kFrozen = 2, kCharged = 3, kGoesToPieces = 4, kInFrame = 5, kChargedInFrame = 6, kThawsAtOnce = 7,
    };

    struct Color {
        float of[4];                                                 // from 0 to 1
    };

    CFrozenComponent();                                              // @ 0x002F37F0
    ~CFrozenComponent() override;                                    // @ 0x002F38FC, 0x002F39B0
    void pre_begin_play() override;                                  // how long it stays frozen. @ 0x002EED24
    void renew() override;                                           // @ 0x002EFEBC
    void turned_off() override { set_state(State::kNot, false); }    // @ 0x002F35D0
    void put_away() override;                                        // @ 0x002EFB20
    void step(float delta) override;                                 // @ 0x002F3328
    // What its life asks before it loses any: the hit may freeze it, and hurts a frozen one less or more. vtable +0x80. @ 0x002F3530
    virtual HitResult hit(Hit& hit);

    void flash(float seconds);                                       // as it is hit; only its material flashes, if it has one. @ 0x002F019C

    bool is_frozen() const { return m_state != State::kNot; }

    StringId m_action{"frozen"};                     // +0x30, that it plays when it freezes; another while a ramulken is rolled up
    StringId m_thaw_action{"unfreeze"};              // +0x34
    bool m_restores_action = false;                  // +0x38, thawed, it goes on where it was
    StringId m_action_before;                        // +0x3C
    float m_seconds_before = -1.0f;                  // +0x40, into that action
    State m_state = State::kNot;                     // +0x44
    float m_for = 0;                                 // +0x48, seconds in that state
    HeldModel* m_ice[2]{};                           // +0x4C, the second one only after a charged shot
    // +0x54 not kept, 8 bytes: their passes, which their marks have
    float m_thaw_seconds = 0;                        // +0x5C, of the action for it, as it was named when play began
    float m_seconds_charged = 0;                     // +0x60, that it is frozen after a charged shot
    float m_seconds = 0;                             // +0x64, after any other
    bool m_was_charged = false;                      // +0x68, the last shot
    // +0x6C not kept, 4 bytes: its settings once more
    Color m_color;                                   // +0x70, of its model's materials when it doesn't flash
    Color m_extra_color;                             // +0x80, of the material that some have over them
    float m_extra_cover = 0;                         // +0x90, how much of that is seen
    float m_flash_left = 0;                          // +0x94, seconds
    sound::SoundId m_melts = 0;                      // +0x98, its last second in the middle of an action

 private:
    const CCharClassFrozenComponent* own() const;                    // null without settings of that class
    void set_state(State to, bool again);                            // `again`: though it is so already. @ 0x002F35DC
    void leave_state(State to);                                      // in 0x002F35DC
    void end_in_frame();
    void fall();                                             // it may fall now. @ 0x002F02A0
    void thaw();                                                     // @ 0x002EF960
    void go_to_pieces();                                             // @ 0x002EFBB0
    HitResult freeze(uint32_t kinds);                                // @ 0x002F0000
    float factor(uint32_t kinds) const;                              // @ 0x002F2BB4

    enum class Shade : uint8_t { kCharged, kFrozen, kThawing, kUsual };
    struct Colors {
        Color model, extra;
        float cover;
    };
    Colors colors(Shade of) const;                                   // inline wherever they are shown
    void show(Shade of);                                             // in 0x002F35DC
    void show_between(Shade from, Shade to, float share);            // in 0x002F083C and those like it
    void show_melting(float share);                                  // from frozen to thawed: the colors, and the ice gets smaller. In 0x002F083C, 0x002F0EC4, 0x002F3114
    void show_charge_ending(float share);                            // in 0x002F0C88, 0x002F2DAC
    void set_color(const Color& color);                              // in all of those
    void set_extra_color(const Color& color, float cover);           // @ 0x002F0504
    void keep_extra_color();                                         // as its material has it now. In 0x002EED24
    void show_ice(uint32_t which, bool shown);                       // @ 0x002F0148, 0x002EF6D8
    void place_ice(uint32_t which);                                  // @ 0x002F0AE8
    void size_ice(uint32_t which, float size);                       // @ 0x002F0A9C
    void begin_cold();                                               // the effect that lasts. @ 0x002EF5EC
    void end_cold();                                                 // in 0x002F35DC
    void burst();                                                    // in 0x002F0EC4
    void end_flash();                                                // @ 0x002EFEDC
};

CFrozenComponent* frozen_of(const CEntity& entity);                  // or null
// Whether it is, or thaws. Inline wherever that is asked, at 0x00384C94 for example.
bool is_frozen(const CEntity& entity);

}  // namespace msr::game
