// What the Metroid Queen attacks with: the settings of each attack, and when it may come. What most of them do isn't here. docs/queen.md.
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/string_id.h"
#include "game/collision/contact.h"
#include "game/world/attack.h"
#include "game/world/attack_settings.h"
#include "game/world/queen_plasma_arc.h"
#include "game/world/trail_attack.h"

namespace msr::game {

// vtable 0x006D5CD8
class CCharClassQueenAttack : public CCharClassAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x88;
    static CClass s_class;   // @ 0x007891E4
    static void declare(Declare<CCharClassQueenAttack>&) {}          // @ 0x003957F0
    const CClass* get_class() const override { return &s_class; }

    enum class From : int32_t { kBack = 1, kAhead = 2, kAnywhere = 3 };
    From m_from = From::kBack;                       // +0x84, where she must stand (CQueenAIComponent::m_ahead)
};

// vtable 0x006DDA74
class CCharClassQueenCrushingAttack : public CCharClassQueenAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x88;
    static CClass s_class;   // @ 0x00789270
    static void declare(Declare<CCharClassQueenCrushingAttack>&) {}  // @ 0x0041E3C0
    const CClass* get_class() const override { return &s_class; }
    // From ahead at any distance. @ 0x005C5CF0, 0x005C5CA0
    float least_distance(const CEntity& own) const override;
    float most_distance(const CEntity& own) const override;
};

// vtable 0x006DCFC4
class CCharClassQueenNothingAttack : public CCharClassQueenAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x88;
    static CClass s_class;   // @ 0x007892FC
    static void declare(Declare<CCharClassQueenNothingAttack>&) {}   // @ 0x0041354C
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006DE40C
class CCharClassQueenPlasmaArcAttack : public CCharClassTrailAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xA8;
    static CClass s_class;   // @ 0x00789388
    static void declare(Declare<CCharClassQueenPlasmaArcAttack>&) {}   // @ 0x0042CD68
    const CClass* get_class() const override { return &s_class; }

    enum class Goes : uint8_t { kFloor = 0, kFloorToWall = 1, kCeiling = 2, kCeilingToWall = 3, kWallUp = 4, kWallDown = 5, kUnset = 0xFF };
    Goes m_goes = Goes::kUnset;                      // +0x9C
    StringId m_ends{"attackplasmaarcend"};           // +0xA0, an action
    bool m_is_single = false;                        // +0xA4, it comes only where Samus is in its way
    bool m_first_part_goes = false;                  // +0xA5, by itself after its seconds; the wall's is an arc of its own and stays
};

// vtable 0x006DF15C
class CCharClassQueenPlasmaBallsAttack : public CCharClassQueenAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x88;
    static CClass s_class;   // @ 0x00789414
    static void declare(Declare<CCharClassQueenPlasmaBallsAttack>&) {}   // @ 0x00432EF8
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006DA1F8
class CCharClassQueenRoarAttack : public CCharClassQueenAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x8C;
    static CClass s_class;   // @ 0x007894A0
    static void declare(Declare<CCharClassQueenRoarAttack>&) {}      // @ 0x003D3DA4
    const CClass* get_class() const override { return &s_class; }

    StringId m_ends{""};                             // +0x88, an action
};

// vtable 0x006DF184
class CCharClassQueenShakingJumpAttack : public CCharClassQueenAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x90;
    static CClass s_class;   // @ 0x0078952C
    static void declare(Declare<CCharClassQueenShakingJumpAttack>&) {}   // @ 0x00432F80
    const CClass* get_class() const override { return &s_class; }

    float m88 = 30.0f;                               // +0x88, not known
    bool m_ceiling = false;                          // +0x8C, it shakes Samus off the ceiling
};

// vtable 0x006DF708
class CCharClassQueenShortAssaultAttack : public CCharClassQueenAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x88;
    static CClass s_class;   // @ 0x007895B8
    static void declare(Declare<CCharClassQueenShortAssaultAttack>&) {}   // @ 0x004392D0
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006DDA9C
class CCharClassQueenWalkBackAttack : public CCharClassQueenAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x88;
    static CClass s_class;   // @ 0x00789644
    static void declare(Declare<CCharClassQueenWalkBackAttack>&) {}  // @ 0x0041E430
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006DE434
class CCharClassQueenWalkFrontAttack : public CCharClassQueenAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x88;
    static CClass s_class;   // @ 0x007896D0
    static void declare(Declare<CCharClassQueenWalkFrontAttack>&) {}   // @ 0x0042CE3C
    const CClass* get_class() const override { return &s_class; }
};

// vtable 0x006CC6B4
class CQueenAttack : public CAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    static CClass s_class;   // @ 0x0078975C
    static void declare(Declare<CQueenAttack>&) {}                   // @ 0x00273DB0
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x00273DD4
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // from where she stands. @ 0x005A49CC

    const CCharClassQueenAttack* m_queens = nullptr;   // +0x10, its settings again. Each class here keeps them a third time, at +0x14
};

// vtable 0x006D5058
class CQueenCrushingAttack : public CQueenAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x007897E8
    static void declare(Declare<CQueenCrushingAttack>&) {}           // @ 0x00385F30
    const CClass* get_class() const override { return &s_class; }
    // Not when Samus is above her, nor when the Spider Ball holds on under a ceiling or to a wall some way up. @ 0x005B8FE8
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;
};

// She stands there for a while, unless Samus is hit.
// vtable 0x006D4160
class CQueenNothingAttack : public CQueenAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x1C;
    static CClass s_class;   // @ 0x00789874
    static void declare(Declare<CQueenNothingAttack>&) {}            // @ 0x0036CD14
    const CClass* get_class() const override { return &s_class; }
    void begins() override;                                          // @ 0x0036CDE0
    void step(float delta) override;                                 // @ 0x0036CD1C

    float m_left = 0;                                // +0x18, seconds
};

// vtable 0x006D6524
class CQueenPlasmaArcAttack : public CTrailAttack {
 public:
    static constexpr uint32_t k3dsSize = 0xA0;
    static CClass s_class;   // @ 0x00789900
    static void declare(Declare<CQueenPlasmaArcAttack>&) {}          // @ 0x0039CD38
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x0039DC9C
    // Only from the back of the room; one that is single, only while Samus is where it goes. @ 0x005BB714
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;
    void begins() override;                                          // @ 0x0039DB8C
    // While her action pours plasma: where its beam meets the shape that she stays within (CSpawnPointComponent::m_within) an arc begins, and goes along with it from corner to corner. @ 0x0039D0E0
    void step(float delta) override;
    void event_148() override;                                       // of one whose first part goes: what follows is an arc of its own. @ 0x0039CD3C
    void make_trail(const Vector3& at, const float* lasts, const float* goes_at) override;   // @ 0x0039C984

    const CCharClassQueenPlasmaArcAttack* m_arc = nullptr;   // +0x5C, its settings again
    EntityHandle m_seen;                             // +0x60, the arc that is seen: its CQueenPlasmaArcComponent there (docs/entities.md, "The store")
    bool m_pours = false;                            // +0x64, the arc is there
    // +0x68 not kept, 36 bytes: where the beam comes from and goes to in this step, and where it met the edge
    Handle<Collider> m_wall;                         // +0x8C, that shape's
    uint32_t m_edge = 0;                             // +0x90, a step ago
    EntityHandle m_first_part;                       // +0x94
    // +0x98 not kept, 8 bytes: the wall and what is seen of that part, which nothing found reads

 private:
    CQueenPlasmaArcComponent* seen() const;
    void goes_on(const Touch& hit);                  // from the edge of a step ago to that
};

// vtable 0x006D8700
class CQueenPlasmaBallsAttack : public CQueenAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x14;
    static CClass s_class;   // @ 0x0078998C
    static void declare(Declare<CQueenPlasmaBallsAttack>&) {}        // @ 0x003BA0A4
    const CClass* get_class() const override { return &s_class; }
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // not while others are there. @ 0x005BD200
    void event_148() override;                                       // there they are, where she is. @ 0x003BA0A8
};

// vtable 0x006CFA04
class CQueenRoarAttack : public CQueenAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x5C;
    static CClass s_class;   // @ 0x00789A18
    static void declare(Declare<CQueenRoarAttack>&) {}               // @ 0x002F5B18
    const CClass* get_class() const override { return &s_class; }
    void take_settings(const CCharClassAttack* its) override;        // @ 0x002F6BD8
    void begins() override;                                          // @ 0x002F6B7C
    void step(float delta) override;                                 // @ 0x002F601C
    void ends() override;                                            // @ 0x002F5FD8
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // to Samus far away only with an arc of hers there. @ 0x005AC2EC

    const CCharClassQueenRoarAttack* m_roar = nullptr;               // +0x14, its settings again
    float m_seconds = 0;                                             // +0x18, that she has roared for

    struct Caught {                                                  // a missile that the roar has. A chain there
        static constexpr uint32_t k3dsSize = 0x1C;
        EntityHandle m_missile;                                      // +0x00
        Vector3 m_velocity{0, 0, 0};                                 // +0x04, as it was caught
        float m_seconds = 0;                                         // +0x10, since then
        float m_slows = 0;                                           // +0x14, the share of its speed that it loses in a second
    };
    std::vector<Caught> m_caught;                                    // +0x1C

 private:
    void catch_missiles();                                           // the end of 0x002F601C, from 0x002F61C0
    void slow_caught(float delta);                                   // @ 0x002F5CD0
    void blow_caught_away();                                         // all at once. @ 0x002F5B1C
};

// vtable 0x006D874C
class CQueenShakingJumpAttack : public CQueenAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x00789AA4
    static void declare(Declare<CQueenShakingJumpAttack>&) {}        // @ 0x003BA2F8
    const CClass* get_class() const override { return &s_class; }

    void take_settings(const CCharClassAttack* its) override;        // @ 0x003BA3DC
    void event_148() override;                                       // @ 0x003BA2FC
    // Only while the Spider Ball holds on to something other than a floor; the one that isn't for the ceiling also while she spins in the air. @ 0x005BD27C
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;

    const CCharClassQueenShakingJumpAttack* m_jump = nullptr;   // +0x14, its settings again
};

// vtable 0x006D9A8C
class CQueenShortAssaultAttack : public CQueenAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x00789B30
    static void declare(Declare<CQueenShortAssaultAttack>&) {}       // @ 0x003CB55C
    const CClass* get_class() const override { return &s_class; }
    void begins() override;                                          // it takes her ahead. @ 0x003CB56C
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;   // @ 0x005BFAF8
};

// vtable 0x006D50A4
class CQueenWalkBackAttack : public CQueenAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x00789BBC
    static void declare(Declare<CQueenWalkBackAttack>&) {}           // @ 0x00385FEC
    const CClass* get_class() const override { return &s_class; }
    void begins() override;                                          // @ 0x00385FFC
};

// vtable 0x006D6580
class CQueenWalkFrontAttack : public CQueenAttack {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    static CClass s_class;   // @ 0x00789C48
    static void declare(Declare<CQueenWalkFrontAttack>&) {}          // @ 0x0039DE84
    const CClass* get_class() const override { return &s_class; }
    void begins() override;                                          // @ 0x0039DE94
    // Not right after she walked back, and to Samus above her only while the Spider Ball is on something other than a floor. @ 0x005BB908
    bool may_be_chosen(const AttackAsked& asked, int32_t preset) const override;
};

}  // namespace msr::game
