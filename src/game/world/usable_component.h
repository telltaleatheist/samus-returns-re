// The part of a thing that the player uses: a statue that fills something up, a ship, a save station, an elevator. docs/smart-objects.md
#pragma once
#include <cstdint>

#include "game/base/numbered_states.h"
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/world/actor_class.h"
#include "game/world/component.h"
#include "game/world/entity.h"
#include "game/world/grab_component.h"

namespace msr::game {

// What an actor file says of it: texts to ask and tell the player, and what the two do meanwhile: "use" is the player's action, "usable" the thing's. vtable 0x006DA220
class CCharClassUsableComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xA0;
    static CClass s_class;   // @ 0x0079269C
    static void declare(Declare<CCharClassUsableComponent>& d);      // @ 0x003D3E54
    const CClass* get_class() const override { return &s_class; }

    CCharClassUsableComponent() = default;                           // @ 0x003D431C
    ~CCharClassUsableComponent() override = default;                 // @ 0x003D43F8

    String m_question;                               // +0x30, the names of texts
    String m_can_not_use;                            // +0x44
    String m_success;                                // +0x58
    StringId m_prepare_left;                         // +0x6C, what the player does on the way there
    StringId m_prepare_right;                        // +0x70
    StringId m_use_begins;                           // +0x74
    StringId m_usable_begins;                        // +0x78
    StringId m_use;                                  // +0x7C
    StringId m_usable;                               // +0x80
    StringId m_use_leaves;                           // +0x84, another level follows
    StringId m_usable_leaves;                        // +0x88
    StringId m_use_ends;                             // +0x8C
    StringId m_usable_ends;                          // +0x90
    StringId m_use_idle;                             // +0x94
    float m_grab_seconds = 5;                        // +0x98
    float m_use_seconds = 0;                         // +0x9C; 0: as long as the actions
};

// vtable 0x006CFC44
class CUsableComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x204;
    static CClass s_class;   // @ 0x00792D68
    static void declare(Declare<CUsableComponent>& d);               // @ 0x002FA1C4
    const CClass* get_class() const override { return &s_class; }

    CUsableComponent() = default;                                    // @ 0x002FB60C
    ~CUsableComponent() override = default;                          // @ 0x002FB8C8

    void pre_begin_play() override;                                  // its states. @ 0x002F941C
    void renew() override;                                           // @ 0x002F9E20
    void player_is_reset(Blackboard& kept) override;                 // whether it was found. @ 0x002FAB98
    void step(float delta) override { m_states.step(*this, delta); }   // @ 0x002FB07C

    enum State : uint32_t { kIdle = 1, kIsFound = 2, kPrepares = 3, kBegins = 4, kIsUsed = 5, kLeaves = 6, kEnds = 7, kNone = 8 };
    uint32_t state() const { return m_states.now(); }
    bool was_found() const { return m_was_found; }

    // What the thing that it belongs to calls.
    virtual void prepare_use(CEntity& player);       // the player comes to it. vtable +0x80. @ 0x002F95F4
    virtual bool use(CEntity* player);               // or asks first. vtable +0x84. @ 0x002FB350
    virtual bool leave(CEntity* player, const String& to);   // and another level follows. vtable +0x88. @ 0x002F9BF0
    virtual bool may_be_used() const { return m_is_active && m_was_found && state() == kIdle; }   // vtable +0x8C. @ 0x005AC944
    virtual bool can_be_used() const { return true; }        // vtable +0x90. @ 0x005ACA30
    virtual void find();                             // vtable +0x94. @ 0x002FB17C
    virtual void player_uses_it() {}                 // vtable +0xD0, by an event of the player's action. @ 0x002FB08C
    virtual void ride_begins() {}                    // vtable +0xD4, by an event of its own action. @ 0x002FAFAC

    // Called by name, by its script.
    void activate(MemoryStream& given);              // @ 0x002FB090
    void found(MemoryStream&) { find(); }            // @ 0x002FB164
    void accepted(MemoryStream&) { was_accepted(); }
    void declined(MemoryStream&) { was_declined(); }
    void can_not_use_accepted(MemoryStream&) { was_refused(); }
    void success_accepted(MemoryStream&) { was_told(); }

    EntityHandle m_belongs_to;                       // +0xB4, whose smart object leads to it
    EntityHandle m_player;                           // +0xB8, who uses it

 protected:
    using States = NumberedStates<CUsableComponent, kNone>;

    // What the player and the thing do in a state; without a name nothing. The settings' in all but some. @ 0x002FAE60, 0x002FAE04
    virtual StringId use_action(uint32_t state) const;       // vtable +0x98, +0x9C, +0xA0, +0xA4, +0xB8
    virtual StringId usable_action(uint32_t state) const;    // vtable +0xA8, +0xB0, +0xAC, +0xB4
    virtual String question() const;                 // vtable +0xBC. @ 0x002F9E38
    virtual String can_not_use_text() const;         // vtable +0xC0. @ 0x001913B4
    virtual String success_text() const;             // vtable +0xC4. @ 0x002FAB80

    // Its script shows it. False without a text or a script. vtable +0xD8. @ 0x002F9304
    bool show_dialog(const char* function, const String& text);
    virtual void was_accepted() { begin_use(); }     // vtable +0xDC. @ 0x002F9F7C
    virtual void was_declined() { stop_use(); }      // vtable +0xE0. @ 0x002F9F94
    virtual void was_refused() { stop_use(); }       // vtable +0xE4. @ 0x002FAA6C
    virtual void was_told() {}                       // vtable +0xE8. @ 0x002FAB90
    virtual void player_comes();                     // vtable +0x104, as prepare_use begins: the HUD is locked. @ 0x002FAED4, 0x00405878, 0x003FB6CC
    void begin_use();                                // vtable +0xEC. @ 0x002FB0EC
    virtual void stop_use();                         // vtable +0xF0. @ 0x002FB560
    virtual void go_on_using();                      // vtable +0xF4. @ 0x002FAF00
    virtual void end_use(bool says_so);              // vtable +0xF8. @ 0x002FAFB0
    virtual void was_turned_on() {}                  // vtable +0xFC, by activate(). @ 0x002F92F8
    virtual void was_turned_off() {}                 // vtable +0x100. @ 0x002F93D8
    // Where the game keeps whether it was found: a section's number and a name. vtable +0x108, +0x10C. @ 0x005AC9F4, 0x005AC9B0
    virtual uint32_t found_section() const { return StringId().hash(); }
    virtual StringId found_name() const { return {}; }

    virtual bool use_is_over(float delta);           // vtable +0x114. @ 0x002FAA08
    virtual void found_begins();                     // vtable +0x118. @ 0x002FA8C0
    virtual void found_steps(float) { ask(kIdle); }  // vtable +0x11C. @ 0x002FAA84
    virtual void idle_begins();                      // vtable +0x124. @ 0x002F9364
    void prepare_steps(float delta);                 // vtable +0x134: the player is brought to it. @ 0x002FA920
    virtual void begin_begins() {}                   // vtable +0x13C. @ 0x002F9E1C
    void begin_steps(float delta);                   // vtable +0x140. @ 0x002F9FB0
    virtual void use_begins() {}                     // vtable +0x148. @ 0x002F92FC
    virtual void use_steps(float delta);             // vtable +0x14C. @ 0x002F939C
    virtual void use_ends() {}                       // vtable +0x150. @ 0x002FB608
    virtual void leave_steps(float delta);           // vtable +0x158. @ 0x002FADD4
    virtual void leave_ends() {}                     // vtable +0x15C. @ 0x002FAB8C
    virtual void end_steps(float delta);             // vtable +0x164. @ 0x002F9DB0
    virtual void end_ends() { m_player = {}; }       // vtable +0x168. @ 0x002F93DC

    // What a thing that fills the player up does: all that the one who uses it can have. Left out in all: what the upper screen shows of it.
    bool is_all_full() const;                        // @ 0x005AC738
    bool is_life_full() const;                       // @ 0x005AC6C8
    bool is_ammunition_full() const;                 // @ 0x005AC5A8
    void fill_life();                                // @ 0x002F9B90
    void fill_special_energy();                      // @ 0x002FAD44
    void fill_ammunition();                          // @ 0x002F99FC

    void ask(State next) { m_states.ask(*this, next); }
    bool start_actions(uint32_t state);              // both, that state's. False when the player has none or can't do it. @ 0x002F9FDC
    bool actions_are_over() const;                   // those of the state it is in. @ 0x002F9E5C
    const CCharClassUsableComponent& its() const;

    Grab m_hold;                                     // +0x30, what it asks of the player's part for being held
    bool m_moves_player = false;                     // +0x9C
    float m_move_seconds = 1;                        // +0xA0; nothing found sets it
    float m_moved_for = 0;                           // +0xA4
    Vector3 m_moves_from{0, 0, 0};                   // +0xA8
    bool m_is_timed = false;                         // +0xBC, its use lasts as long as the settings say, not as the actions
    float m_seconds_left = 0;                        // +0xC0
    bool m_was_found = true;                         // +0xC4
    bool m_is_active = true;                         // +0xC5
    States m_states;                                 // +0xC8, whose states follow from +0x104 on
    // +0x200 not kept, 4 bytes: its settings once more (0x002FB5F0)
};

}  // namespace msr::game
