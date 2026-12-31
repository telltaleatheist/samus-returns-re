// One of Samus's four Aeion abilities, and the states that each goes through. docs/abilities.md.
// Of its vtable (0x006E07D8) only the functions that the ported ones need are here; each says which it is.
#pragma once
#include <cstdint>
#include <memory>

#include "game/base/numbered_states.h"
#include "game/base/string_id.h"

namespace msr::game {

class CAbilityComponent;
class CEntity;
struct Color;
class BlockGroup;
struct FunctionCall;
struct HeldEffect;

// What an ability is known by. The original's record has six words more, which its scripts and the class's name are found by.
struct AbilityKind {
    StringId m_name;                                 // +0x00
    StringId m_item;                                 // +0x14, which says that she has it
};

// Class record 0x0077A5CC. Ours isn't in the list of classes: nothing reads one from a file, and it has no properties.
class CAbility {
 public:
    static constexpr uint32_t k3dsSize = 0x13C;
    enum State : uint32_t { kLocked = 1, kUnavailable = 2, kTooLittleAeion = 3, kReady = 4, kCharging = 5, kActive = 6, kNoState = 7 };

    explicit CAbility(const AbilityKind& kind) : m_kind(&kind) {}     // @ 0x00594918
    virtual ~CAbility() = default;                                    // @ 0x00594A98
    CAbility(const CAbility&) = delete;
    CAbility& operator=(const CAbility&) = delete;

    virtual void begin(CAbilityComponent& part);                      // +0x14, it is hers from now on. @ 0x005948CC, 0x005942B4
    virtual void prepare() {}                                         // +0x18, as it becomes hers, and each time that her entity's parts are prepared
    virtual void step(float delta);                                   // +0x1C @ 0x0059489C
    virtual void begins_to_play() {}                                  // +0x20, her part has gone to another entity
    virtual void stops_playing(CEntity*) {}                           // +0x24, or goes to that one
    virtual void left() {}                                            // +0x28, the level turned her off
    virtual void renew() {}                                           // +0x2C, another level is being read
    virtual bool take_arguments(FunctionCall&) { return false; }      // +0x30, those of "AddAbility" after its name
    virtual void aeion_has_changed();                                 // +0x3C @ 0x0059458C
    virtual void turn_off(bool shows);                                // +0x40 @ 0x00593E38
    virtual bool can_be_turned_on() const;                            // +0x44 @ 0x005E32DC
    virtual bool can_be_turned_off() const;                           // +0x48 @ 0x005E33DC
    virtual Color color() const;                                      // +0x50, of the effect on her. @ 0x005E3310
    bool is_enough(float aeion) const;                                // @ 0x005E3354
    virtual bool has_enough_aeion() const;                            // with what is in her Reserve Tank. +0x7C @ 0x005E3384
    virtual void blocks_have_turned(BlockGroup&, bool) {}             // ours alone: 0x001AACA0 for the Scan Pulse, of which the original asks by its class

    void turn_on();                                                   // @ 0x00594070
    void make_available(bool available);                              // where she is, whatever she has. @ 0x0059420C
    void unlock(bool unlocked);                                       // @ 0x00593ED8
    void settle();                                                    // the state it should be in by what she has. @ 0x005946A4
    uint32_t state() const { return m_states.soon(); }   // the one that is asked for counts already
    bool is_unlocked() const { return state() > kLocked; }
    bool is_on() const { return state() == kCharging || state() == kActive; }   // @ 0x005E33DC

    CAbilityComponent* m_part = nullptr;             // +0x44, null: it isn't hers yet
    const AbilityKind* m_kind;                       // +0x48
    float m_cost = 0;                                // +0x4C, Aeion
    float m_wait = 0;                                // +0x50, seconds of charging, above 0
    bool m_is_available = true;                      // +0x54
    bool m_is_on = false;                            // +0x55
    bool m_can_be_chosen = true;                     // +0x56
    // +0x58 not kept, 4 bytes: nothing ported uses it
    float m_seconds = 0;                             // +0x5C, in its state

 protected:
    virtual void begin_unavailable() { tell(); }                      // +0x58 @ 0x00594204
    virtual void begin_charging() { tell(); }                         // +0x64 @ 0x005941F8
    virtual void step_charging(float delta);                          // +0x6C @ 0x00594034
    virtual void end_charging() {}                                    // +0x68
    virtual void begin_active();                                      // +0x70 @ 0x00593FA8
    virtual void end_active() {}                                      // +0x74 @ 0x00593F9C
    virtual void step_active(float) {}                                // +0x78 @ 0x00593FA0
    void show_on_her();                                               // its effect, from the start. @ 0x00594758
    void tell();                                                      // the scripts, that it is in another state; and its time begins anew. @ 0x005943F8
    CEntity& whose() const;
    void ask(State state) { m_states.ask(*this, state); }

    NumberedStates<CAbility, kNoState> m_states;     // +0x08
    // +0x60 not kept, 216 bytes: the six states, which m_states has

 private:
    void begin_any() { tell(); }

    HeldEffect* m_effect = nullptr;                  // +0x138, the one on her that shows its color; her effects part has it
};

// The one of that name, or null: there is none, or it isn't ported. In 0x003004B8
std::unique_ptr<CAbility> make_ability(const StringId& name);

}  // namespace msr::game
