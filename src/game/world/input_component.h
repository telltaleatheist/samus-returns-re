// Samus's input part: it makes actions of the buttons, and has the stick. docs/input.md, "What a button does".
#pragma once
#include <cstdint>
#include <vector>

#include "game/input/button_layout.h"
#include "game/input/input_listener.h"
#include "game/world/component.h"
#include "game/world/player_stick.h"

namespace msr::game {

// Who hears her actions: her movement, her gun and more have one each. Whoever has it takes the messages out.
struct PlayerActionListener {
    // +0x00 not kept, 20 bytes: its name
    uint32_t m_most = 0;                             // +0x18
    std::vector<PlayerActionMessage> m_messages;     // +0x1C, their count, and +0x20
    const CComponent* m_part = nullptr;              // +0x24, whose it is: it hears nothing while that is off. Null: always
};

// vtable 0x006CE848. Left out: the scripts' functions that it calls when an action begins or ends (0x002D8208, from +0xC64 on), and
// "guicallbacks.OnInputIgnoredChanged" with the five flags that 0x00181CDC keeps for it (+0xCB5 to +0xCB9).
class CInputComponent : public PlayerStick {
 public:
    static constexpr uint32_t k3dsSize = 0xCC0;
    static CClass s_class;   // @ 0x00790890
    static void declare(Declare<CInputComponent>& d);
    const CClass* get_class() const override { return &s_class; }

    CInputComponent();                                               // @ 0x002D9998
    ~CInputComponent() override;                                     // @ 0x002D9C88

    void step(float delta) override;                                 // @ 0x002D911C
    void begins_to_play(CEntity*) override { forget_all(); }         // @ 0x001A6804
    void level_changed() override;                                   // off and on again. @ 0x0017F580
    void turned_on() override;                                       // @ 0x002D989C
    void turned_off() override;                                      // @ 0x002D7630
    void hear_nothing();                                             // vtable +0x60. @ 0x002D7FC8
    void hear_again();                                               // vtable +0x64. @ 0x002D8144
    StickNow stick() const override { return {m_x, m_y, m_length}; }

    void ignore_all(bool on, bool stops);                            // `stops`: she stops and relaxes. @ 0x00145164
    void ignore_all_for(float seconds, bool stops);                  // @ 0x00133BD8
    void ignore_input(MemoryStream& given);                          // "IgnoreInput". @ 0x002D76CC
    void ignore_input_for(MemoryStream& given);                      // "IgnoreInputFor". @ 0x002D792C
    bool is_input_ignored() const { return m_is_deaf; }              // @ 0x005E56E8

    // What of her actions is ignored: single ones, and the stick to one side.
    struct Ignored {
        uint16_t actions = 0;
        bool to_right = false, to_left = false;
        bool anything() const { return actions || to_right || to_left; }
    };
    // For so many seconds; 0 or less: nothing is ignored anymore. `stops`: she stops and relaxes. @ 0x002D7D80
    void ignore_for(float seconds, const Ignored& what, bool stops);
    void ignore(const Ignored& what, bool stops);                    // until it is told otherwise. @ 0x002D7788
    void ignore_nothing();                                           // @ 0x002D7F64

    bool add(PlayerActionListener& listener);                        // false when it is there. @ 0x002D8FC0
    void remove(PlayerActionListener& listener);                     // @ 0x002D906C

    void find_deafness();                                            // whether it hears, and which actions are blocked. @ 0x001451E8
    void forget_all();                                               // @ 0x001A6808

    InputListener m_listener;                                        // +0x030
    uint32_t m_pressed = 0;                                          // +0xB98, the actions of this step, as bits
    uint32_t m_held = 0;                                             // +0xB9C
    uint32_t m_released = 0;                                         // +0xBA0
    float m_x = 0;                                                   // +0xBA4, the stick, from -1 to 1
    float m_y = 0;                                                   // +0xBA8
    float m_length = 0;                                              // +0xBAC
    // +0xBB0 not kept, 72 bytes: what the step makes, 40 messages at most and 30 actions
    std::vector<PlayerActionListener*> m_hearers;                    // +0xBF8, in the order they came
    Ignored m_ignored;                                               // +0xC10, the actions; +0xC30, +0xC31, the sides
    float m_ignored_seconds = 0;                                     // +0xC28, that are left of it; 0: it has no end
    float m_deaf_seconds = 0;                                        // +0xC2C, that are left of hearing nothing
    bool m_ignores_all = false;                                      // +0xC32
    bool m_is_deaf = false;                                          // +0xC33
    uint16_t m_blocked = 0;                                          // +0xC34, a table by action there: these reach nobody in this step
    // +0xC64 not kept, 92 bytes: the scripts' functions, and the five flags

 private:
    void stop_her();
    void tell_input_ends();                                          // the parts of its entity. @ 0x001B9C24
    void take(const InputMessage& message, float delta, std::vector<PlayerActionMessage>& to);
};

CInputComponent* input_of(const CEntity* entity);                    // null once its input part is gone

}  // namespace msr::game
