// The blob throwers, plants that stand still and send a swarm of bees to the side that Samus is on. docs/ai.md, "The blob thrower".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/math/vector3.h"
#include "game/world/ai_component.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"
#include "game/world/entity.h"

namespace msr::game {

struct LevelPath;

// vtable 0x006DF0AC
class CCharClassBlobThrowerSwarmAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x88;
    static CClass s_class;   // @ 0x00783170
    static void declare(Declare<CCharClassBlobThrowerSwarmAttack>&) {}   // @ 0x00432CB8
    const CClass* get_class() const override { return &s_class; }

    StringId m_swarm;                                // +0x84, the actor
};

// It makes the swarm, which comes out on her side. While that lives there is no other. vtable 0x006D7F8C
class CBlobThrowerSwarmAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x007830E4
    static void declare(Declare<CBlobThrowerSwarmAttack>&) {}        // @ 0x003B34D0
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x003B3548
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005BCD2C
    StringId action(CEntity& own) const override;                    // for her side. @ 0x005BCDD8
    void event_148() override;                                       // @ 0x003B34D4

    const CCharClassBlobThrowerSwarmAttack* m_its_own = nullptr;     // +0x10
    // +0x14 not kept, 8 bytes: nothing found writes or reads them

 private:
    void make_swarm();                                               // @ 0x003B30D4, with let_out()
};

// vtable 0x006DF04C
class CCharClassBlobThrowerAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1D0;
    static CClass s_class;   // @ 0x007832B4
    static void declare(Declare<CCharClassBlobThrowerAIComponent>& d);   // @ 0x004329A0
    const CClass* get_class() const override { return &s_class; }
    void set_defaults() override { CTypedObject::set_defaults(); }   // each field's own, without what the base sets after that. @ 0x0043260C
    void add_presets() override { ++m_presets; }                     // @ 0x0043285C
    void add_attacks() override;                                     // @ 0x00432610
    Struck struck(const CEntity& /*own*/) const override { return Struck::kBlocked; }   // @ 0x005C8D48
    const StringId& shield_sound(uint32_t kinds) const override;     // of the Beam Burst another. @ 0x005C8AD4; the hit's is as others have it, 0x005C89BC

    StringId m_swarm{""};                            // +0x124, the actor
    float m_between_swarms = 3.0f;                   // +0x128, seconds from the death of one to the next
    float m_comes_far = 300.0f;                      // +0x12C, how far from where it begins a swarm comes to its path
    Vector3 m_left{0, 0, 0};                         // +0x130, from the thrower, where it begins when she is to the left
    Vector3 m_right{0, 0, 0};                        // +0x13C
    CCharClassBlobThrowerSwarmAttack m_attack;       // +0x148
};

// vtable 0x006D7E18
class CBlobThrowerAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x930;
    static CClass s_class;   // @ 0x007831FC
    static void declare(Declare<CBlobThrowerAIComponent>& d);        // @ 0x003B2908
    const CClass* get_class() const override { return &s_class; }

    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x003B3018
    void begin_play() override;                                      // @ 0x003B2EF8
    void put_away() override;                                        // @ 0x003B25B8
    void step(float delta) override;                                 // @ 0x003B2E80
    void died(const Hit& hit) override;                              // its bees go to a path of their own. @ 0x003B2DE4
    void met_beam_burst(const Hit& hit, bool kept_off) override;     // it twitches. @ 0x003B2DA8

    // What the level's script tells it, by the names of the level's paths: of each two the first is to live on and the second for attacks.
    void add_left_paths(const char* path, const char* attack);       // @ 0x003B283C
    void add_right_paths(const char* path, const char* attack);      // @ 0x003B2C40
    void add_change_path(const char* path);                          // from one side to the other. @ 0x003B2B88
    void add_dead_paths(MemoryStream& given);                        // @ 0x003B2798

    Vector3 swarm_place() const;                                     // where one begins. @ 0x003B2540
    void take_swarm(CEntity& swarm);                                 // @ 0x003B21B4
    void let_out(CEntity& swarm, const Vector3& place);              // a new one, which begins there. In 0x003B30D4

    const CCharClassBlobThrowerAIComponent* m_its_own = nullptr;     // +0x8D8
    EntityHandle m_swarm;                            // +0x8DC
    float m_without = 0;                             // +0x8E0, seconds without a swarm that lives
    float m_side = 0;                                // +0x8E4, how far to the right she was when it was put on its paths; 0: it is on none yet
    struct Side {
        static constexpr uint32_t k3dsSize = 0x08;
        const LevelPath* m_path = nullptr;           // +0x00
        const LevelPath* m_attack = nullptr;         // +0x04
    };
    struct Meets {                                   // where a side's path and the one between them are nearest to each other
        static constexpr uint32_t k3dsSize = 0x08;
        int32_t m_own = -1;                          // +0x00, the place's number
        int32_t m_change = -1;                       // +0x04
    };
    Side m_left;                                     // +0x8E8
    Side m_right;                                    // +0x8F0
    const LevelPath* m_change = nullptr;             // +0x8F8
    Side m_dead;                                     // +0x8FC
    Meets m_left_meets;                              // +0x904
    Meets m_right_meets;                             // +0x90C
    CBlobThrowerSwarmAttack m_attack;                // +0x914

 private:
    void follow_her();                               // the swarm, to the side that she is on. @ 0x003B25DC
};

// Where a swarm that begins at `place` comes to its path: so far off, to the right or to the left along it from what is nearest. @ 0x003B2D08, 0x003B1FEC, 0x003B1E3C
Vector3 comes_to_path(const LevelPath& path, const Vector3& place, float far, bool to_right);

}  // namespace msr::game
