// The Baby Metroid that follows Samus: where it means to be, beside her, and what its behavior tree asks it. docs/baby.md.
#pragma once
#include "game/math/vector2.h"
#include "game/world/ai_component.h"
#include "game/world/nav_search.h"
#include "game/world/scenario.h"

namespace msr::game {

class CMorphBallMovement;
class Collider;
struct Block;

// vtable 0x006DF900
class CCharClassBabyHatchlingAIComponent : public CCharClassBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x12C;
    static CClass s_class;   // @ 0x00783058
    static void declare(Declare<CCharClassBabyHatchlingAIComponent>& d);   // @ 0x0043F494
    const CClass* get_class() const override { return &s_class; }

    CCharClassBabyHatchlingAIComponent() {                           // @ 0x0043F43C
        m_follows = Follows::kGround;
        m_through_blocks = true;
        m_waits_for_turn = false;
    }
    void set_defaults() override;                                    // in the constructor. @ 0x0043F37C
    void add_presets() override { ++m_presets; }                     // a CEnemyPreset. @ 0x0043F398

    float m_beside = 100.0f;                         // +0x124, how far from her side it means to be
    float m_over = 50.0f;                            // +0x128, and over her feet
};

// vtable 0x006D9D88
class CBabyHatchlingAIComponent : public CBehaviorTreeAIComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x1860;
    static CClass s_class;   // @ 0x00782EC0
    static void declare(Declare<CBabyHatchlingAIComponent>& d);      // @ 0x003CD6D4
    const CClass* get_class() const override { return &s_class; }

    CBabyHatchlingAIComponent() = default;                           // @ 0x003CD604
    void take_settings(CCharClassComponent* settings, bool its_own) override;   // @ 0x003CE7BC
    void entered(ScenarioEntities& scenario) override;               // it begins anew, and at her side. @ 0x003CD8C8
    void step(float delta) override;                                 // @ 0x003CE668
    bool goes_by_motion_speed() const override { return true; }      // @ 0x005C00B4

    void put_at_goal();                                              // at once, at the depth that belongs there. @ 0x0014DF74
    // Unless the picture has all of it: at once to the last place on its way to its goal that is wholly out of the picture. False when there is none. @ 0x003CD8F8
    bool jump_out_of_view();
    static bool stands_at_smart_object();                            // she does. @ 0x003CD814

    // The wall of crystal in the picture that it has the shortest way to, all of that in the picture, too. None while she uses something, stands at something for that, or is held. @ 0x003CDD7C
    void find_block();

    const CCharClassBabyHatchlingAIComponent* m_its = nullptr;       // +0x8D8
    Block* m_block = nullptr;                        // +0x8DC, of crystal, that it is after
    bool m_keeps_block = false;                      // +0x8E0, and looks for no other
    FoundWay m_block_way;                            // +0x8E4, there; of one line
    float m_block_for = 0;                           // +0x1834, seconds that it has had one
    bool m_flies_about = false;                      // +0x1838, its goal goes to and fro
    float m_fly_period = 7.0f;                       // +0x183C, seconds
    float m_fly_height = 0;                          // +0x1840
    float m_fly_width = 30.0f;                       // +0x1844
    bool m_right_side = false;                       // +0x1848, that she looks to when nothing else counts
    bool m_she_uses = false;                         // +0x1849, a station, an elevator or the like
    bool m_smooths = true;                           // +0x184A, its goal goes on, and doesn't jump
    bool m_other_side = false;                       // +0x184B, it stays in front of her
    Vector2 m_goal{0, 0};                            // +0x184C
    Vector2 m_goal_moved{0, 0};                      // +0x1854, in the last step
    bool m_has_goal = false;                         // +0x185C
    bool m_to_goal = false;                          // +0x185E, it is put there at the next step

 private:
    bool she_uses_something() const;                 // @ 0x00168B84
    void find_goal(float delta);                     // @ 0x00168A18
    void find_goal_at_once();                        // without going on; in the functions that put it somewhere
    bool goal_by_standing(CEntity& her, Vector2& goal);              // @ 0x0018B0F0
    bool goal_by_ball(CEntity& her, Vector2& goal) const;            // @ 0x0018B4F4
    bool place_by_standing(int32_t number, CEntity& her, Collider& its, Vector2& place);   // false: there is none of that number. @ 0x001ACC74
    bool place_by_ball(int32_t number, const CEntity& her, const CMorphBallMovement& ball, Collider& its, Vector2& place) const;   // the same. @ 0x001ACEB4
    Vector2 go_on(float delta, const Vector2& wanted) const;         // the goal, so far as it goes in this step. @ 0x0018AEE4
    void depth_to(float z) const;                    // of its movement
};

// The Baby's, or null.
CBabyHatchlingAIComponent* baby_ai_of(const CEntity* entity);

}  // namespace msr::game
