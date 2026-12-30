// The fleech swarm: it has no model, only a mist of leeches that flies at Samus, goes over to her and sucks at her until she is in water. docs/fleech-swarm.md.
#pragma once
#include <cstdint>

#include "game/combat/hit.h"
#include "game/sound/sound_id.h"
#include "game/world/ai_component.h"
#include "game/world/ai_navigation.h"
#include "game/world/dummy_movement.h"

namespace msr::game {

class CFXComponent;
struct HeldEffect;

// vtable 0x006DF0D4
class CCharClassFleechSwarmAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x124;
    static CClass s_class;   // @ 0x00783E54
    static void declare(Declare<CCharClassFleechSwarmAIComponent>&) {}   // @ 0x00432E38
    CCharClassFleechSwarmAIComponent() { m_follows = Follows::kGround; }       // though it flies. @ 0x00432DEC
    const CClass* get_class() const override { return &s_class; }
    void set_defaults() override;                                    // @ 0x00432D20
    void add_presets() override { ++m_presets; }                     // as CCharClassHornoadAIComponent's. @ 0x00432D48
    bool ignores(const CEntity&, const Hit&) const override { return true; }   // nothing hurts it. @ 0x005C8D68
};

// vtable 0x006D8214. Left out: a byte at +0x8E9 that would keep it silent, which nothing was found to set.
class CFleechSwarmAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x8EC;
    static CClass s_class;   // @ 0x00783F6C
    static void declare(Declare<CFleechSwarmAIComponent>&) {}        // @ 0x003B70E8
    const CClass* get_class() const override { return &s_class; }

    void begin_play() override;                                      // @ 0x003B740C
    void step(float delta) override;                                 // how it sounds. @ 0x003B7188
    bool goes_by_motion_speed() const override { return true; }      // @ 0x005BCEB8
    HitResult met_hit(Hit& hit) override;                            // @ 0x003B73FC

    // +0x8D8 not kept, 4 bytes: its settings once more
    sound::SoundId m_sound = 0;                      // +0x8DC
    // +0x8E4 not kept, 4 bytes: the file that it is of, or null before the first
    bool m_pursues = false;                          // +0x8E8

 private:
    void sound(bool pursues);                        // in place of the last. @ 0x003B70EC, and in 0x003B7188
};

// vtable 0x006DDA2C
class CCharClassFleechSwarmMovement : public CCharClassDummyMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x44;
    static CClass s_class;   // @ 0x00783EE0
    static void declare(Declare<CCharClassFleechSwarmMovement>& d);  // @ 0x0041E274
    const CClass* get_class() const override { return &s_class; }

    float m_top_speed = 100.0f;                      // +0x3C
    float m_speed_up = 1.0f;                         // +0x40, how much of that more or less in a second
};

// vtable 0x006D4CD4
class CFleechSwarmMovement : public CDummyMovement {
 public:
    static constexpr uint32_t k3dsSize = 0x1B0;
    static CClass s_class;   // @ 0x007841C0
    static void declare(Declare<CFleechSwarmMovement>&) {}           // @ 0x003813BC
    const CClass* get_class() const override { return &s_class; }

    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x003816D8
    // One that hangs on Samus hangs on the ball once that plays, and the other way round. @ 0x003815D8
    void step(float delta) override;
    void ask_to_go(const Vector3* to, const Vector3* to_look, const float* much);   // vtable +0xC8. @ 0x003813C0
    void ask_to_go_there(const Vector3& to, const Vector3& to_look, float much, const Vector3& there);   // and no farther. vtable +0xF8. @ 0x00381460
    float top_speed() const { return m_its ? m_its->m_top_speed : 0; }
    Vector3 place_by_speed(float delta) override;                    // @ 0x003814A0

    const CCharClassFleechSwarmMovement* m_its = nullptr;            // +0x198
    float m_asked_much = 0;                          // +0x19C
    float m_change = 0;                              // +0x1A0, of how_much in a second, until it is that
    Vector3 m_there{0, 0, 0};                        // +0x1A4
};

// vtable 0x006DEC34
class CFleechSwarmNavigationComponent : public CAINavigationComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x2438;
    static CClass s_class;   // @ 0x0078424C
    static void declare(Declare<CFleechSwarmNavigationComponent>&) {}   // @ 0x004306D4
    const CClass* get_class() const override { return &s_class; }
    void step(float delta) override;                                 // @ 0x004306D8
};

// Samus's part, which goes over to the ball with her: the leeches that suck at her. It is off while there are none. vtable 0x006DD1F0
class CFleechSwarmEffectsComponent : public CComponent {
 public:
    enum class State : int32_t { kNone, kSucks, kDies };
    static constexpr uint32_t k3dsSize = 0xD8;
    static CClass s_class;   // @ 0x00784078
    static void declare(Declare<CFleechSwarmEffectsComponent>&) {}   // @ 0x00414EA4
    const CClass* get_class() const override { return &s_class; }

    CFleechSwarmEffectsComponent();                                  // @ 0x004147CC
    void stops_playing(CEntity* next) override;                      // @ 0x004150C0
    void entered(ScenarioEntities&) override;                        // @ 0x00415104
    void left(ScenarioEntities&) override { hide(), end_sounds(); }                // @ 0x00414CD4
    void step(float delta) override;                                 // @ 0x00415638

    void begin();                                                    // from its next step on. @ 0x00414E88
    float since_end() const;                                         // the game's seconds; -1 while there are some. @ 0x00414E50

    State m_state = State::kNone;                    // +0x30
    bool m_begins = false;                           // +0x34
    HeldEffect* m_death = nullptr;                   // +0x38, the mist as they die
    Hit m_hit;                                       // +0x3C
    float m_ended_at = 0;                            // +0xB8, the game's time
    float m_until_next = 0;                          // +0xBC, seconds to the next hit
    sound::SoundId m_pursuit = 0;                    // +0xC0
    sound::SoundId m_tear = 0;                       // +0xC8
    sound::SoundId m_alarm = 0;                      // +0xD0

 private:
    static void show_on(CFXComponent& effects, bool on, bool to_end);   // @ 0x00414620
    void show(bool on, bool to_end) const;           // the mist about Samus and the ball, of which one is seen. @ 0x004146E8
    void hide() const;                               // all of it at once. @ 0x00414864
    void sound();                                    // @ 0x00414AB8
    void end_sounds();                               // @ 0x00414CEC
    State suck(float delta);                         // @ 0x00414EA8
    void die();                                      // @ 0x0041491C
};

// Of the one who plays, or null.
CFleechSwarmEffectsComponent* leeches_on(const CEntity& her);

}  // namespace msr::game
