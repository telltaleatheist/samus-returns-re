// The pool of acid that shuts the way down in each area, until the seal has the DNA that it wants. Its trigger does the hurting. docs/seal.md
#pragma once
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/math/vector3.h"
#include "game/world/component.h"

namespace msr::game {

// vtable 0x006D7108. Left out: what the lower screen's map shows of it, beforehand and as it goes down (0x0016BF5C, 0x00509054), what that screen's menu is told (0x00480BD8, 0x00478138), and its sound (0x0016C948).
class CHazarousPoolComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x8C;
    static CClass s_class;   // @ 0x00790804
    static void declare(Declare<CHazarousPoolComponent>& d);         // @ 0x003A6CB8
    const CClass* get_class() const override { return &s_class; }

    CHazarousPoolComponent() = default;                              // @ 0x003A6B98
    ~CHazarousPoolComponent() override = default;                    // @ 0x003A7AC8

    void pre_begin_play() override;                                  // what it is kept as. @ 0x003A6C40
    void begin_play() override;                                      // it is as the game now has it. @ 0x003A7A74
    void player_is_reset(Blackboard& kept) override;                 // or as that has it. @ 0x003A6F54
    void step(float delta) override;                                 // @ 0x003A755C
    void turned_on() override;                                       // @ 0x003A7A94
    void turned_off() override;                                      // @ 0x001732E0

    void drain();                                                    // it goes down, and is gone for good. @ 0x003A7340
    void fill();                                                     // it is there, and comes up from below. @ 0x003A72A4
    void set_there(bool there, bool keeps);                          // at once. @ 0x003A79EC
    void activate(MemoryStream& given);                              // by name; without a value: it is there. @ 0x003A79AC

    float m_speed = 0;                               // +0x30, of units in a thirtieth of a second, as the next three
    float m_most_speed = 200;                        // +0x34
    float m_fill_speed = 10;                         // +0x38
    float m_acceleration = 10;                       // +0x3C, a second
    float m_lasts = 4;                               // +0x40, seconds, either way
    String m_drain_sound{"generic/drenaje_adn.wav"};     // +0x44
    String m_fanfare{"streams/music/event_jingle_placeholder.wav"};   // +0x58; nothing plays it
    bool m_is_drained = false;                       // +0x6C
    bool m_drains = false;                           // +0x6D
    bool m_fills = false;                            // +0x6E
    float m_seconds_left = 0;                        // +0x70, of either
    StringId m_kept_as;                              // +0x74, entity_LE_HazarousPool_enabled
    bool m_is_there = true;                          // +0x78
    // +0x7C not kept, 4 bytes: a handle, the lower screen's map
    Vector3 m_full_at{0, 0, 0};                      // +0x80, where it comes up to

 private:
    void keep(bool there) const;                     // in the level's section. @ 0x003A7078
    void tell_level() const;                         // "Scenario.EnableHazarous"
    void drains_on(float delta);
    void is_empty();
};

}  // namespace msr::game
