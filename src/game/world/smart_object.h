// A thing in a level that the player uses by standing in the right place: it leads to the part that can be used, its own or another entity's. docs/smart-objects.md
#pragma once
#include <cstdint>

#include "game/base/numbered_states.h"
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/world/component.h"
#include "game/world/entity.h"
#include "game/world/grab_component.h"

namespace msr::game {

class Collider;
class CUsableComponent;

// vtable 0x006D6654
class CSmartObjectComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x108;
    static CClass s_class;   // @ 0x00791F08
    static void declare(Declare<CSmartObjectComponent>& d);          // @ 0x0039F7F4
    const CClass* get_class() const override { return &s_class; }

    CSmartObjectComponent() = default;                               // @ 0x003A05A0, 0x0039F6DC
    ~CSmartObjectComponent() override = default;                     // @ 0x003A0850

    void set_scenario_params(MemoryStream& given) override;          // @ 0x0039FB0C
    void begin_play() override { find_usable(); }                    // @ 0x0039FEB8

    // Called by name, by a level's script or by the usable part.
    void set_use_state(MemoryStream& given);                         // @ 0x0039F660
    virtual void start_use(MemoryStream& given);                     // vtable +0x88. @ 0x0039F524
    void accepted(MemoryStream&) { was_accepted(); }                 // @ 0x0039F71C
    void declined(MemoryStream&) { was_declined(); }                 // @ 0x0039F738
    void continued(MemoryStream&) { was_continued(); }               // @ 0x0039F7D8
    void refresh_usable(MemoryStream&) { find_usable(); }            // @ 0x0039FEA8

    virtual void usable_was_found() {}               // vtable +0xAC, by its usable part. @ 0x0039FEA4
    // Called by the movement of a player that stands on that collider. True: its use begins. vtable +0x84. @ 0x0039F754
    bool stood_on(const Collider& which);
    virtual void player_is_ready() {}                // vtable +0x94, by an event of the action that the player prepares with. @ 0x0039F534
    virtual void ride_begins();                         // the same, 89, for its usable part. vtable +0x8C. @ 0x003A0520, 0x00519C00
    virtual void player_uses_it();                      // the same, 37, for its usable part. vtable +0x9C. @ 0x003A0578, 0x00519C94
    bool find_usable();                              // whether it is there; looked for only while it isn't. @ 0x0039FEBC
    void tell_script_of_all();                       // the function in m_script gets the usable entity too. @ 0x003A03CC

    float m_interpolation_time = 1.0f;               // +0x30, seconds, until the player is in place
    String m_script;                                 // +0x34, a script's function, called as the use begins
    String m48;                                      // +0x48, from the level; nothing ported asks
    String m5C;                                      // +0x5C, the same
    StringId m_usable_name;                          // +0x70, the entity that has the usable part; the ship names itself
    StringId m_begin_action;                         // +0x74, what the player does as the use begins
    StringId m_abort_action;                         // +0x78, and as it ends early
    StringId m_begin_left;                           // +0x7C, the two for each side: "left" or "right" before the name
    StringId m_abort_left;                           // +0x80
    StringId m_begin_right;                          // +0x84
    StringId m_abort_right;                          // +0x88
    // +0x8C not kept, 4 bytes: a name that nothing found sets
    // +0x90 not kept, 4 bytes: the same
    EntityHandle m_usable;                           // +0x94
    // +0x98 not kept, 4 bytes: a handle to its usable part, which is asked for each time here
    Grab m_hold;                                     // +0x9C, what it asks of the player's part for being held

 protected:
    virtual void use(const StringId& action);        // vtable +0x80; the player begins to use it. @ 0x0039F540
    virtual bool is_in_use() const { return false; } // vtable +0x90. @ 0x0039F538
    CUsableComponent* usable() const;                // that of the entity it has found, or null
    virtual void was_accepted() {}                   // vtable +0xA0. @ 0x0039F734
    virtual void was_declined() {}                   // vtable +0xA4. @ 0x0039F750
    virtual void was_continued() {}                  // vtable +0xA8. @ 0x0039F7F0

 private:
    void tell_script(CEntity& player, bool usable_too);
};

// A platform that goes down under the player, as the ship's top does: its usable part is worked by what stands on it. docs/smart-objects.md, "The platform"
// vtable 0x006E04F8
class CWeightActivatedPlatformSmartObjectComponent : public CSmartObjectComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x254;
    static CClass s_class;   // @ 0x0079211C
    static void declare(Declare<CWeightActivatedPlatformSmartObjectComponent>& d);   // @ 0x00519960
    const CClass* get_class() const override { return &s_class; }

    CWeightActivatedPlatformSmartObjectComponent() = default;        // @ 0x0051A180, 0x00518CCC
    ~CWeightActivatedPlatformSmartObjectComponent() override = default;   // @ 0x0051A34C

    void start_use(MemoryStream& given) override;                    // @ 0x00518A80
    void pre_begin_play() override;                                  // its states. @ 0x00518DD0
    void begin_play() override;                                      // @ 0x00519CF4
    void player_is_reset(Blackboard& kept) override;                 // @ 0x00519A8C
    void step(float delta) override { m_states.step(*this, delta); } // @ 0x00519C84
    void usable_was_found() override;                                // @ 0x00519A3C
    void player_is_ready() override;                                 // @ 0x00518B84

    void finish();                                   // it stays down for good, and the game keeps that. @ 0x00519880

    enum State : uint32_t { kIsStoodOn = 1, kGoesDown = 2, kIsDown = 3, kComesUp = 4, kIsUp = 5, kIsFinished = 6, kNone = 7 };
    uint32_t state() const { return m_states.now(); }

    float m_wait = 0.3f;                             // +0x108, seconds on it before it goes down
    float m_stood_for = 0;                           // +0x10C
    float m_color_up[4]{0, 0, 0, 1};                 // +0x110, of a material of its model
    float m_color_down[4]{1, 1, 0, 1};               // +0x120
    int32_t m_color_material = 2;                    // +0x130
    int32_t m_glow_material = 0;                     // +0x134, clearer the farther down it is
    StringId m_dust_effect{"dust"};                  // +0x138

 protected:
    void use(const StringId& action) override;       // @ 0x00518C2C
    bool is_in_use() const override { return state() != kIsUp; }     // @ 0x00518C00

 private:
    void ask(State next) { m_states.ask(*this, next); }
    void stood_on_begins();                          // @ 0x00519918
    void stood_on_steps(float delta);                // @ 0x005199A8
    void down_begins();                              // @ 0x00518D0C
    void down_steps(float delta);                    // @ 0x0051915C
    void is_down_begins();                           // @ 0x00519338
    void is_down_steps(float delta);                 // @ 0x005195B8
    void rests_end();                                // @ 0x00519134, 0x005194A8
    void up_begins();                                // @ 0x005193DC
    void up_steps(float delta);                      // @ 0x00519620
    void is_up_begins();                             // @ 0x00519528
    void is_up_steps(float delta);                   // @ 0x005197F8
    void finished_begins();                          // @ 0x005194C8

    bool is_under_player() const;                    // the player stands in the middle of it. @ 0x005BBA08
    bool take_player();                              // the usable part does; or the player can only wait for that. @ 0x00518F9C
    void show_dust(bool on, bool always);            // `always`: though it isn't found. @ 0x00519F64
    void show_glow(float share, bool always);        // @ 0x0051A040
    void show_color(const float (&color)[4]);
    void rest_colliders();                           // they stay where they are now, and don't go with its action
    float share_of_action() const;                   // how far its action is
    StringId finished_name() const;                  // the original keeps it. @ 0x00519B7C

    NumberedStates<CWeightActivatedPlatformSmartObjectComponent, kNone> m_states;   // +0x13C, whose states follow from +0x178 on
    // +0x250 not kept, 4 bytes: finished_name()
};

}  // namespace msr::game
