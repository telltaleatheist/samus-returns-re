// A place in a level that notices who comes in, stays and goes out. docs/triggers.md.
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/math/vector2.h"
#include "game/math/vector3.h"
#include "game/world/component.h"
#include "game/world/entity.h"
#include "game/world/triggered_action.h"

namespace msr::game {

class Collider;
class Shape;

// vtable 0x006D0EDC. The original gives it no create function. Made by 0x003245DC.
class CTriggerComponent : public CComponent {
 public:
    static CClass s_class;   // @ 0x0079A580
    static void declare(Declare<CTriggerComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    CTriggerComponent() = default;
    ~CTriggerComponent() override;                                   // all go out. @ 0x00324724

    // What both ways to give it a shape begin with. @ 0x00321E4C
    void set_scenario_params(MemoryStream& given) override;
    void set_trigger_params(MemoryStream& given) override { CTriggerComponent::set_scenario_params(given); }
    int32_t call(FunctionCall& given) override;                      // @ 0x00323EB0
    void entered(ScenarioEntities& to) override;                     // the scenario's triggers have it. @ 0x003224C4
    void left(ScenarioEntities& from) override;                      // @ 0x00322AA8
    void step(float delta) override;                                 // @ 0x003238C0
    void pre_begin_play() override;                                  // what is kept of it. @ 0x003214DC
    void turned_on() override;                                       // @ 0x00323D84
    void turned_off() override;                                      // @ 0x003213AC

    // From scripts, by its name too.
    void enable_trigger();                                           // @ 0x003219A0, 0x003218BC
    void disable_trigger();                                          // @ 0x00321B64, 0x00321A80

    // Someone in it, and where they touch it.
    struct Inside {
        static constexpr uint32_t k3dsSize = 0x10;
        EntityHandle who;                                            // +0x00
        Vector3 at{0, 0, 0};                                         // +0x04
    };
    enum class Happens : uint8_t { kComesIn, kGoesOut, kLeftEmpty, kStays };
    // What is done when one of these happens, under which circumstances.
    struct Condition {
        static constexpr uint32_t k3dsSize = 0x114;
        String m_name;                                               // +0x00
        Happens m_when = Happens::kComesIn;                          // +0x14
        String m_who;                                                // +0x18, the class of the entities that it is for; empty: any
        bool m_top = true;                                           // +0x2C, the sides on which they may be; with all four, anywhere
        bool m_bottom = true;                                        // +0x2D
        bool m_left = true;                                          // +0x2E
        bool m_right = true;                                         // +0x2F
        bool m_on = true;                                            // +0x30
        bool m_each_time = false;                                    // +0x31, not once
        float m_interval = -1;                                       // +0x34, seconds, while they stay; below 0: each step
        float m_last = 0;                                            // +0x38, the game's time then
        TriggeredAction m_action;                                    // +0x3C
        bool m_done = false;                                         // +0x110
    };
    // Whether the player's collider of that name touches it, or, without a name, their body's. Null for the place: not asked. vtable +0x94
    virtual bool touches(const StringId& collider, Vector3* at) = 0;
    bool harms() const { return m_harms; }                           // @ 0x005AF36C
    bool is_inside(const StringId& who) const;                       // someone of that name. @ 0x005AF384

    void hand_over(CEntity& from, CEntity& to);                      // the one who is in it is now the other: nobody goes out. @ 0x001F2918
    void let_go(CEntity& who);                                       // who leaves the scenario goes out, if in it. @ 0x001C85CC

    bool m_calls_entity_script = false;              // +0x2D
    int32_t m_reverb = -1;                           // +0x30, how it sounds in there; -1: as elsewhere
    int32_t m_low_pass_filter = -1;                  // +0x34
    bool m_sounds_so = false;                        // +0x38, now
    bool m_changes_sound = false;                    // +0x39
    std::array<bool, 4> m_script_has{true, true, true, true};   // +0x3A, for each of what happens, whether the entity's own script is still told: until it has no function for it, or that fails
    std::vector<Inside> m_inside;                    // +0x40, a count and room for 16
    StringId m_player_inside;                        // +0x144, the name of the player who is in it, or empty
    String m_on_enable;                              // +0x148, a script's function
    String m_on_disable;                             // +0x15C
    bool m_enables_always = false;                   // +0x170, that function is called each time, not once
    bool m_disables_always = false;                  // +0x171
    bool m_was_on = false;                           // +0x172, the one was called
    bool m_was_off = false;                          // +0x173, the other
    bool m_is_water = false;                         // +0x174
    bool m_slows = false;                            // +0x175, as water does, who has no Gravity Suit
    bool m_for_everyone = false;                     // +0x176, not only the player. No level says so, and it would find nobody
    // +0x177 not kept, 1 byte: only ever set to 0. With it the scenario has it in a second list, and comes_in does more
    // +0x178 not kept, 20 bytes: a text that goes with that
    bool m_harms = false;                            // +0x18C, by one of its conditions
    uint32_t m_harms_by = 0;                         // +0x190, a DamageSource: that of the last of them
    bool m_player_was_there = false;                 // +0x194, whether the next is the player's place after its last step
    Vector3 m_player_place{0, 0, 0};                 // +0x198
    std::vector<std::unique_ptr<Condition>> m_conditions;   // +0x1A4, a list
    bool m_is_kept = false;                          // +0x1BC, what was done, in the level's part of the blackboard

 protected:
    // Who touches it now, into an empty list. vtable +0x90
    virtual void find_touching(std::vector<Inside>& now) = 0;

    // Where the middle of its shape is, and how wide and high it is; 0 without one. vtable +0x80, +0x84
    virtual Vector2 middle() = 0;
    virtual Vector2 size() = 0;

    virtual void comes_in(CEntity& who, const Vector3& at);          // vtable +0x88. @ 0x003239B0
    virtual void goes_out(CEntity& who, const Vector3* at);          // vtable +0x8C, null when the scenario is left. @ 0x00323674
    virtual void stays(CEntity& who);                                // vtable +0x98. @ 0x0032376C
    virtual void is_left_empty(CEntity& by);                         // vtable +0x9C. @ 0x00323D30
    virtual void act(Condition& by, CEntity& on);                    // what a condition does but for the level's function. In 0x00322EF8

 private:
    StringId key(const char* end, const Condition* of = nullptr) const;   // what the blackboard keeps of it, or of that condition, by that name
    void keep(const StringId& key, bool value) const;                // if it is kept
    bool is_player_inside();                                         // @ 0x00321C44
    Condition* condition(Happens when, bool make);                   // the one for a level's function, or null. @ 0x003234FC
    void add(std::unique_ptr<Condition> next);                       // @ 0x00322A0C
    void drop_conditions();                                          // @ 0x00323458
    void set_function(Happens when, const char* function);           // in 0x00321E4C and 0x00323EB0
    void happens(Happens what, CEntity& to);                         // @ 0x00322EF8
    static bool is_for(const Condition& by, const CEntity& who);     // in 0x00322EF8
    bool is_on_side(const Condition& by, const CEntity& who);        // of the four, or was one step ago. In 0x00322EF8
    void tell_script(const char* event, const String& function);     // in 0x00323D84 and 0x003213AC
    void find_who_is_in();                                           // @ 0x00322578
    void take_in(const Inside& next);                                // @ 0x00323B34
    void take_out(size_t which, bool has_place);                     // inline at 0x00322578, 0x00322AF0 and 0x001C85CC
    void all_go_out();                                               // the last first. @ 0x00322AF0
    void sound(bool so);                                             // as in there, or as elsewhere: asked for. @ 0x003217C8
    void drop(size_t which);                                         // the last takes the place. @ 0x001EE2FC
};

// With a shape, in no space and on no layer. vtable 0x006DA2AC
class CColliderTriggerComponent : public CTriggerComponent {         // @ 0x003D62F8, 0x003D6AC4
 public:
    static constexpr uint32_t k3dsSize = 0x1C4;
    static CClass s_class;   // @ 0x0078E9CC
    static void declare(Declare<CColliderTriggerComponent>&) {}      // @ 0x003D6338
    const CClass* get_class() const override { return &s_class; }

    CColliderTriggerComponent();
    ~CColliderTriggerComponent() override;                           // @ 0x003D6ADC

    void set_scenario_params(MemoryStream& given) override;          // a shape of the level's, by its name. @ 0x003D633C
    void set_trigger_params(MemoryStream& given) override;           // a box, by its size. @ 0x003D6A6C

    void use_shape(std::unique_ptr<Shape> shape, uint16_t layers);   // instead of the one before, its own from now on. In 0x003D6830 and 0x001AD040

    // +0x1BE not kept, 2 bytes: the layers of those who count for a trigger that is for everyone, 0x1090
    std::unique_ptr<Collider> m_collider;            // +0x1C0

 protected:
    void find_touching(std::vector<Inside>& now) override;           // @ 0x003D63E4
    bool touches(const StringId& collider, Vector3* at) override;    // @ 0x005C0690
    Vector2 middle() override;                                       // @ 0x005C08B8
    Vector2 size() override;                                         // @ 0x005C063C

 private:
    void drop_collider();                                            // @ 0x001C8F4C
    void use_box(const Vector3& size);                               // around where it stands now. @ 0x003D6830

    bool m_shape_is_levels = false;                  // ours alone: the shape isn't its own to delete, which the collider's +0x8B says there
};

// All triggers that one player is in have the other in them from now on. In 0x001E0E34 and 0x001E09B8.
void hand_over_triggers(CEntity& from, CEntity& to);

}  // namespace msr::game
