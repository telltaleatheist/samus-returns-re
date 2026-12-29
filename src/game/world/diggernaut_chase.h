// The Diggernaut that chases Samus in Area 4: a machine that only its path moves, faster the farther she is, and that breaks and kills all that its drill meets. docs/area4.md, "How the chase works".
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/string_id.h"
#include "game/collision/contact.h"
#include "game/sound/sound_id.h"
#include "game/world/movement.h"

namespace msr::sound { enum class MusicState : uint32_t; }

namespace msr::game {

class Collider;
struct Action;
struct HeldEffect;

// vtable 0x006E0034
class CCharClassManicMinerBotHiddenMovement : public CCharClassMovementComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x38;
    static CClass s_class;   // @ 0x00787068
    static void declare(Declare<CCharClassManicMinerBotHiddenMovement>&) {}   // @ 0x00448374
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006DD350
class CManicMinerBotHiddenMovement : public CMovementComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1C8;
    static constexpr int32_t kNoStage = -1, kStages = 3;
    static constexpr int32_t kImpacts = 10;          // +0x1AC, there a field
    static CClass s_class;   // @ 0x007870E8
    static void declare(Declare<CManicMinerBotHiddenMovement>& d);   // @ 0x00417C10
    const CClass* get_class() const override { return &s_class; }

    CManicMinerBotHiddenMovement() = default;                        // @ 0x00417508
    ~CManicMinerBotHiddenMovement() override;                        // @ 0x004197FC

    // It goes on with the stage that the level remembers, or waits before the first; not at all once the chase is over. @ 0x00419480
    void begin_play() override;
    void renew() override;                                           // @ 0x00417980
    void put_away() override { let_go(); }                           // @ 0x002498FC
    void step(float delta) override;                                 // @ 0x004193A8
    void take_step(float delta) override;                            // @ 0x00418B74

    // From scripts.
    void start_stage(MemoryStream& given);                           // from 0, and whether it is begun again. @ 0x00416CFC
    void player_is_dead();                                           // @ 0x004175DC
    void player_is_safe();                                           // @ 0x00418B40

    void start_stage(int32_t number, bool again);                    // @ 0x00416DA4

    // How she and the machine stand to each other. @ 0x005C5668
    struct Here {
        static constexpr uint32_t k3dsSize = 0x28;
        Vector3 player{0, 0, 0};                     // +0x00
        bool player_is_dead = false;                 // +0x0C
        Vector3 drill{0, 0, 0};                      // +0x10, its middle
        float height = 0;                            // +0x1C, of the drill
        float ahead = 0;                             // +0x20, of her, across
        float speed = 1;                             // +0x24, how fast time goes for it
    };
    struct Span {                                    // of the drill's height, from below, in which it is in the rock
        static constexpr uint32_t k3dsSize = 8;
        float from = 0;                              // +0x00
        float to = 0;                                // +0x04
    };

    // +0x178 not kept, 4 bytes: its settings again
    int32_t m_stage = kNoStage;                      // +0x17C, "m_iCurrentStageIdx"
    const Action* m_path = nullptr;                  // +0x180, which moves it; nobody plays it
    float m_at = 0;                                  // +0x184, seconds in it
    bool m_player_is_safe = false;                   // +0x188
    bool m_player_is_dead = false;                   // +0x189
    bool m_chases = false;                           // +0x18A, the camera and the music are the chase's
    std::vector<Span> m_spans;                       // +0x18C
    bool m_span_is_open = false;                     // +0x1A4
    float m_span_from = 0;                           // +0x1A8
    int32_t m_shown = 0;                             // +0x1B0, how many of the next are in use
    std::vector<HeldEffect*> m_impacts;              // +0x1B4, where the rock breaks
    sound::SoundId m_sound = 0;                      // +0x1B8
    StringId m_sound_file{""};                       // +0x1C0
    float m_sound_since = 0;                         // +0x1C4, seconds

 protected:
    // Ours alone, for the test.
    virtual float path_seconds(float seconds) const;                 // how far it gets on its path in that time
    virtual Vector3 path_way(float seconds) const;                   // and how that moves it
    virtual bool touches(const Collider& its, uint32_t layers, TouchListener& told) const;   // in the level
    virtual void emit(HeldEffect& effect, bool on);
    virtual void ask_music(sound::MusicState state, float in);
    virtual bool music_fights() const;
    virtual void tell_level(int32_t stage, bool alive);              // that a stage is over

 private:
    Here look() const;
    void chase(bool on);                                             // @ 0x00418A48
    void go_on(float delta, const Here& here);                       // @ 0x0041859C
    void keep_camera(const Here& here) const;                        // between the machine and the picture's edge. @ 0x004186C0
    void update_sound(float delta);                                  // @ 0x004179EC
    void end_sound(float fade);                                      // @ 0x0041786C
    void dig(const Here& here);                                      // @ 0x00417DD8
    void met(const Here& here, const Touch& touch);                  // @ 0x00416AF4
    void span(const Here& here, const Touch& touch);                 // @ 0x00419188
    void show_impacts(const Span& along);                            // @ 0x004175FC
    void hide_impacts();                                             // inline at five
    void let_go();                                                   // @ 0x0041745C
    void see_whether_dead(bool dead);
};

}  // namespace msr::game
