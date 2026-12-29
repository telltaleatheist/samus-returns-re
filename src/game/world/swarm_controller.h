// What leads a swarm: where its groups go, what a hit does to their creatures, and how the whole ends. docs/swarms.md.
#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "game/combat/hit.h"
#include "game/math/vector2.h"
#include "game/world/component.h"

namespace msr::game {

class CBillboardComponent;
struct BillboardGroup;
struct LevelPath;
struct LevelShape;
struct PictureStrip;
struct PooledPicture;
struct Touch;

// vtable 0x006DFB14
class CCharClassSwarmControllerComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xD4;
    static CClass s_class;   // @ 0x0078DEA8
    static void declare(Declare<CCharClassSwarmControllerComponent>& d);   // @ 0x00441EA8
    const CClass* get_class() const override { return &s_class; }
    void read_settings(data::FileReader& from) override;             // @ 0x00441B5C

    float m_speed = 750;                             // +0x30, of a group
    float m_least_wait = 2;                          // +0x34, seconds at a node
    float m_any_wait = 2;                            // +0x38, and by chance so many more
    float m_leaves = 0.01f;                          // +0x3C, how likely one goes to another node
    int32_t m_most_leaving = 3;                      // +0x40, groups at once
    float m_life = 1;                                // +0x44, of each creature
    float m_attack_offset = 1;                       // +0x48
    int32_t m_drops = 1;                             // +0x4C, of the whole swarm; -1: each creature
    std::vector<StringId> m_group_movements;         // +0x50, lists with room for ten there
    std::vector<StringId> m_movements;               // +0x7C
    std::vector<StringId> m_strips;                  // +0xA8
};

// vtable 0x006E0410
class CCharClassFlockingSwarmControllerComponent : public CCharClassSwarmControllerComponent {
 public:
    enum class Turns : int32_t { kInclinate = 1, kRaw = 2 };
    static constexpr uint32_t k3dsSize = 0xF8;
    static CClass s_class;   // @ 0x0078DD9C
    static void declare(Declare<CCharClassFlockingSwarmControllerComponent>& d);   // @ 0x00518240
    const CClass* get_class() const override { return &s_class; }

    float m_reach = 190;                             // +0xD4, how far from its target a group stays
    Turns m_turns = Turns::kInclinate;               // +0xD8
    float m_turn_speed = 9.424778f;                  // +0xDC, radians in a second
    float m_cohesion = 1;                            // +0xE0
    float m_separation = 2;                          // +0xE4
    float m_separation_factor = 0.5f;                // +0xE8
    float m_to_target = 1.5f;                        // +0xEC
    float m_containment = 2;                         // +0xF0
    bool m_sharp_turns = false;                      // +0xF4
};

// The swarm that all kinds derive from. By itself it stays where it is. vtable 0x006DAB34.
class CSwarmControllerComponent : public CComponent {
 public:
    struct Group {
        static constexpr uint32_t k3dsSize = 0x2C;
        bool m_waits = false;                        // +0x00, at a node
        bool m_stays = false;                        // +0x01, nothing moves it
        Vector3 m_speed{0, 0, 0};                    // +0x04, in a second
        std::vector<float> m_lives;                  // +0x10, of each creature
        int32_t m_left = 0;                          // +0x28, that live
    };
    static constexpr uint32_t k3dsSize = 0x70;
    static CClass s_class;   // @ 0x0078E144
    static void declare(Declare<CSwarmControllerComponent>& d);      // @ 0x003E22E4
    const CClass* get_class() const override { return &s_class; }

    CSwarmControllerComponent() = default;                           // @ 0x003E1174
    void prepare() override;                                         // @ 0x003E20B4
    void begin_play() override;                                      // all live. @ 0x003E3D74
    void step(float delta) override;                                 // @ 0x003E1210

    // vtable +0x84. Which of the group's creatures it reaches, and whether of others too, goes by its kind. @ 0x003E336C
    virtual HitResult hit(BillboardGroup& group, Hit& hit);
    // vtable +0x88. A blow of her melee: only the electric one does anything. @ 0x003E143C
    virtual void struck_by_blow(CEntity& her, Collider* hers, const Touch& touch, bool electric);
    virtual void meets_armor(CEntity& her, const Hit& its);          // vtable +0x8C, a hit of the swarm's that her Lightning Armor keeps off. @ 0x003E2E40
    virtual int32_t left_in(int32_t group) const;                    // vtable +0x90, creatures that live. @ 0x003E24A0

    // Of a level's path that has the name; the same with another name takes its place.
    void set_logic_path(const char* name);                           // @ 0x003E1110
    void set_attack_path(const char* name);                          // @ 0x003E13D4
    void set_idle_path(const char* name);                            // @ 0x003E10AC

    const LevelPath* m_logic_path = nullptr;         // +0x30
    const LevelPath* m_attack_path = nullptr;        // +0x34
    const LevelPath* m_idle_path = nullptr;          // +0x38
    CBillboardComponent* m_billboards = nullptr;     // +0x3C, a handle there
    // +0x40 not kept, 4 bytes: whether the bees may attack, which they ask once in a step (0x003E2D2C, 0x003E2FA4)
    std::vector<Group> m_groups;                     // +0x44
    // +0x5C not kept, 4 bytes: its settings once more
    uint8_t m_groups_left = 0;                       // +0x60
    float m_creatures_per_drop = 0;                  // +0x64, 0: each has one, -1: none
    float m_until_drop = 0;                          // +0x68
    uint32_t m_last_kinds = 0;                       // +0x6C, of the last hit that had any

 protected:
    const CCharClassSwarmControllerComponent* its() const;
    // What the kinds of swarms have of their own.
    virtual void lead(float /*delta*/) {}                            // vtable +0xAC, all groups. @ 0x003E20B0
    virtual void begin_places() {}                                   // vtable +0xB0. @ 0x003E22E0
    virtual void turn_creatures(float /*delta*/, int32_t /*group*/) {}   // vtable +0x80. @ 0x003E20A8
    virtual bool waits(int32_t group) const { return m_groups[static_cast<size_t>(group)].m_waits; }   // vtable +0x94. @ 0x005C168C
    virtual bool begins_to_wait(int32_t /*group*/) const { return false; }   // vtable +0x98. @ 0x003E419C, 0x0043B290
    virtual void wait(float /*delta*/, int32_t /*group*/) {}         // vtable +0x9C. @ 0x003E120C, 0x00439A60
    virtual void came_to_wait(int32_t /*group*/) {}                  // vtable +0xA0. @ 0x003E20AC
    virtual void no_longer_waits(int32_t /*group*/) {}               // vtable +0xA4. @ 0x003E1438
    virtual void group_died(int32_t /*group*/) {}                    // vtable +0xA8. @ 0x003E24D4
    virtual void arrived(int32_t /*group*/) {}                       // vtable +0xB4. @ 0x003E30B8
    virtual float speed_of(int32_t /*group*/) const { return 0; }    // vtable +0xB8. @ 0x003E22D4
    virtual Vector3 target_of(int32_t /*group*/) { return {0, 0, 0}; }   // vtable +0xBC. @ 0x003E2D18

 private:
    struct Found {                                   // a creature, and where the line of a shot comes nearest to it
        PooledPicture* m_picture = nullptr;
        size_t m_which = 0;
        Vector3 m_at{0, 0, 0};
    };
    const PictureStrip* strip(const StringId& name) const;
    void all_live();                                                 // @ 0x003E41BC
    void go_on(float delta, int32_t group);                          // @ 0x003E1F20
    // The first that the line meets, with so much room beside it. @ 0x003E2980
    Found find_on_line(float room, const Hit& hit, const BillboardGroup& group) const;
    void for_groups_within(float reach, const Vector2& at, const std::function<void(BillboardGroup&)>& does);   // @ 0x003E2BF8
    void hit_around(float reach, const Vector2& at, Hit& hit);       // of every group. @ 0x003E2F30, 0x00546250
    // Those of the group within the square root of that; 0 or less: all. Left out: that those that die are thrown apart, which no one asks for. @ 0x003E1544
    void hit_within(float square, float damage, BillboardGroup& group, const Vector2& at, Hit& hit);
    void hit_by_blow(Hit& hit);                                      // in 0x003E336C, 0x0054627C
    void kill(PooledPicture& picture, size_t which, Hit& hit);       // @ 0x003E1CFC
    bool strip_ended(PooledPicture& picture, const PictureStrip& strip);   // @ 0x003E30BC
};

// Its creatures around its middle, so far off at most, by chance. @ 0x005C9F48, 0x005C4AC4
void spread(BillboardGroup& group, float room);
// A turn that is a little nearer to the wanted one, both of 255. In 0x00439A64, 0x00409014
int32_t leaned(int32_t now, int32_t wanted);

// The parabites. Their groups fly about a target, which goes along a path. vtable 0x006DF730
class CFlockingSwarmControllerComponent : public CSwarmControllerComponent {
 public:
    enum class Mode : int32_t { kStatic = 1, kStaticAttack = 2, kStaticAttackLoop = 3, kLoop = 4 };
    struct Attack {
        static constexpr uint32_t k3dsSize = 0x08;
        const LevelPath* m_path;                     // +0x00
        const LevelShape* m_shape;                   // +0x04, who is in it is attacked along the path
    };
    // Which path the target goes along. The numbers are those of a machine of states, 0xFC and 0x120 there.
    enum class Goes : int32_t { kIdle = 1, kAttack = 2 };
    static constexpr uint32_t k3dsSize = 0x168;
    static CClass s_class;   // @ 0x0078DF34
    static void declare(Declare<CFlockingSwarmControllerComponent>& d);   // @ 0x0043AC9C
    const CClass* get_class() const override { return &s_class; }

    CFlockingSwarmControllerComponent() = default;                   // @ 0x0043B2B0
    void add_shape_path(const char* shape, const char* path);        // @ 0x0043959C
    void renew() override;                                           // @ 0x0043A810
    HitResult hit(BillboardGroup& group, Hit& hit) override;         // and they go for who has hit them. @ 0x0043AD9C

    std::vector<Vector3> m_ways;                     // +0x74, that each group flies, 1 long; at first to its home
    float m_seconds = 0;                             // +0x8C, that it has played
    Vector3 m_home{0, 0, 0};                         // +0x90
    Vector3 m_target{0, 0, 0};                       // +0x9C
    uint32_t m_next = 0;                             // +0xA8, the place of the path that the target goes to
    float m_until_next = 0;                          // +0xAC, how far that is
    Vector3 m_target_way{0, 0, 0};                   // +0xB0, 1 long
    Mode m_mode = Mode::kLoop;                       // +0xBC
    Goes m_goes = Goes::kIdle;                       // +0xC8, a pointer to the state there
    const LevelPath* m_attack_along = nullptr;       // +0x144
    std::vector<Attack> m_attacks;                   // +0x148

 protected:
    void begin_places() override;                                    // @ 0x0043A85C
    void lead(float delta) override;                                 // @ 0x00439CFC
    void turn_creatures(float delta, int32_t group) override;        // @ 0x00439A64

 private:
    // +0x160 not kept, 8 bytes: written, but nothing else reads it
    void move_target(float delta);                                   // @ 0x006A8270
    // True: it went once through the whole path. @ 0x00439300, 0x00439778
    bool go_along(const LevelPath* path, float delta);
    // Which way each of the groups at those places wants to go, 1 long: to the target, near the others, but not too near. @ 0x005C9854
    std::vector<Vector3> wishes(const std::vector<Vector3>& places) const;
    const CCharClassFlockingSwarmControllerComponent* flocks() const;    // its settings, +0x70 there
    Vector3 home() const;                                            // @ 0x005CA0C4
};

// The entity's part of that name, or null.
CSwarmControllerComponent* swarm_controller_of(const CEntity& entity);

}  // namespace msr::game
