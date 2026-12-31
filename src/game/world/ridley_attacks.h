// What Ridley's attacks share, and his landing, take-off, stomp and swipes. docs/ridley.md, "His attacks".
#pragma once
#include <cstdint>

#include "game/world/animation_component.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"

namespace msr::game {

// vtable 0x006D6EA0
class CCharClassRidleyAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x90;
    static CClass s_class;   // @ 0x0078A294
    static void declare(Declare<CCharClassRidleyAttack>&) {}         // @ 0x003A49D8
    const CClass* get_class() const override { return &s_class; }

    bool m_hears_actions = false;                    // +0x84, it is told as an action ends
    float m_least_to_edge = -1.0f;                   // +0x88, how far he must be from the edge of his room that he looks to; 0 or less for any
    float m_target_least_to_edge = -1.0f;            // +0x8C, the same for his target
};

// vtable 0x006DDB24
class CCharClassRidleyLandingAttack : public CCharClassRidleyAttack {
 public:
    static CClass s_class;   // @ 0x0078A550
    static void declare(Declare<CCharClassRidleyLandingAttack>&) {}   // @ 0x0041EB9C
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006DEACC
class CCharClassRidleyMegaSwipeAttack : public CCharClassRidleyAttack {
 public:
    static CClass s_class;   // @ 0x0078A5DC
    static void declare(Declare<CCharClassRidleyMegaSwipeAttack>&) {}   // @ 0x004300E8
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006DC468
class CCharClassRidleyStompAttack : public CCharClassRidleyAttack {
 public:
    static CClass s_class;   // @ 0x0078A668
    static void declare(Declare<CCharClassRidleyStompAttack>&) {}    // @ 0x00401B20
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006DC490
class CCharClassRidleySwipeAttack : public CCharClassRidleyAttack {
 public:
    static CClass s_class;   // @ 0x0078A6F4
    static void declare(Declare<CCharClassRidleySwipeAttack>&) {}    // @ 0x00401B90
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006DDB4C
class CCharClassRidleyTakeOffAttack : public CCharClassRidleyAttack {
 public:
    static CClass s_class;   // @ 0x0078A924
    static void declare(Declare<CCharClassRidleyTakeOffAttack>&) {}   // @ 0x0041EC0C
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006CCF38
class CRidleyAttack : public CAttack,                // +0x00
                      public ActionEndListener {     // +0x14, there three words
 public:
    static constexpr uint32_t k3dsSize = 0x24;
    static CClass s_class;   // @ 0x0078A9B0
    static void declare(Declare<CRidleyAttack>&) {}                  // @ 0x002B200C
    const CClass* get_class() const override { return &s_class; }

    ~CRidleyAttack() override;
    void take_settings(const CCharClassAttack* its) override;        // @ 0x002B221C
    void begins() override;                                          // @ 0x002B208C
    void ends() override;                                            // @ 0x002B201C
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // not too near to the edge of his room. @ 0x005A8850
    bool action_ended(const Action& /*ended*/) override { return true; }   // vtable +0x44. @ 0x002B2010

    const CCharClassRidleyAttack* m_its_ridley = nullptr;   // +0x10, its settings, if they are such
    ObjectRef m_listened;                            // +0x20, the animation part that it listens to

 protected:
    float to_edge() const;                           // from him to the end of his room that he looks to; endless without his AI. @ 0x005A89B8

 private:
    void listen_to(CAnimationComponent* animation);
};

// He comes down and is on foot from then on. vtable 0x006D5264
class CRidleyLandingAttack : public CRidleyAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x28;
    static CClass s_class;   // @ 0x0078AC6C
    static void declare(Declare<CRidleyLandingAttack>&) {}           // @ 0x00386588
    const CClass* get_class() const override { return &s_class; }

    void begins() override;                                          // @ 0x0038664C
    void ends() override {}                                          // @ 0x00386648
    void event_148() override;                                       // he turns after his target once he is down. @ 0x0038658C
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005B9104
    void distances(int32_t preset, float* least, float* most) const override;      // right over his target, or anywhere with it behind him. @ 0x005B9198
    // +0x24 not kept, 4 bytes: its settings once more, here and in the next four (0x003866B8, 0x003AF2F4, 0x0034B3C4, 0x0034B480, 0x003867E4)
};

// vtable 0x006D772C
class CRidleyMegaSwipeAttack : public CRidleyAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x28;
    static CClass s_class;   // @ 0x0078ACF8
    static void declare(Declare<CRidleyMegaSwipeAttack>&) {}         // @ 0x003AF2F0
    const CClass* get_class() const override { return &s_class; }
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005BCA74
};

// From the air down on his target; he flies again after it. vtable 0x006D27FC
class CRidleyStompAttack : public CRidleyAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x28;
    static CClass s_class;   // @ 0x0078AD84
    static void declare(Declare<CRidleyStompAttack>&) {}             // @ 0x0034B2D8
    const CClass* get_class() const override { return &s_class; }

    void begins() override;                                          // @ 0x0034B364
    void ends() override;                                            // @ 0x0034B2DC
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005B2BE0
    void distances(int32_t preset, float* least, float* most) const override;      // as the landing. @ 0x005B2D24
};

// vtable 0x006D284C
class CRidleySwipeAttack : public CRidleyAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x28;
    static CClass s_class;   // @ 0x0078AE10
    static void declare(Declare<CRidleySwipeAttack>&) {}             // @ 0x0034B47C
    const CClass* get_class() const override { return &s_class; }
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005B2DEC
};

// He flies from then on. vtable 0x006D52B4
class CRidleyTakeOffAttack : public CRidleyAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x28;
    static CClass s_class;   // @ 0x0078B040
    static void declare(Declare<CRidleyTakeOffAttack>&) {}           // @ 0x00386770
    const CClass* get_class() const override { return &s_class; }

    void begins() override;                                          // @ 0x00386778
    void ends() override {}                                          // @ 0x00386774
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005B9260
};

bool in_space_jump(const CEntity& her);              // Samus, in its spin. @ 0x005A9F00
bool is_behind(CEntity& own, const CEntity& target);
// The target is a ball on a steep floor, higher than `high` above the ground of his room. In 0x005B2DEC, 0x005BCA74, 0x005BD3A4 and 0x005C8774
bool is_ball_on_slope(const CEntity& own, const CEntity& target, float high);

}  // namespace msr::game
