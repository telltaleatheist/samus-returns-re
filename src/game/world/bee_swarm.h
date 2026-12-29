// The swarms of bees: they fly in a row along a path, over Samus, and some of them leave it and dive at her. docs/swarms.md.
#pragma once
#include "game/base/string_id.h"
#include "game/world/entity.h"
#include "game/world/swarm_controller.h"

namespace msr::game {

// vtable 0x006E0010
class CCharClassBeeSwarmControllerComponent : public CCharClassSwarmControllerComponent {
 public:
    static constexpr uint32_t k3dsSize = 0x12C;
    static CClass s_class;   // @ 0x0078DC84
    static void declare(Declare<CCharClassBeeSwarmControllerComponent>& d);   // @ 0x00447DD0
    const CClass* get_class() const override { return &s_class; }

    float m_joined_within = 10;                      // +0xD4, so near in height to the path all must be again until an attack is over
    float m_attack_way = 700;                        // +0xD8, how far they fly along the path of the attack
    float m_attacks_within = 400;                    // +0xDC, how far to her left or right the group is that begins one
    float m_dives = 250;                             // +0xE0, how far down they start it from
    float m_between_attacks = 1.5f;                  // +0xE4, seconds
    float m_apart = 30;                              // +0xE8, from one group of the row to the next
    float m_apart_attacking = 50;                    // +0xEC
    float m_joins_within = 20;                       // +0xF0, of another row, to become one with it
    float m_rises = 100;                             // +0xF4, how far up they go before an attack
    int32_t m_most_attacking = 6;                    // +0xF8, groups
    float m_prepares_for = 1;                        // +0xFC, seconds
    float m_attack_speed = 2000;                     // +0x100
    Vector3 m_attack_color{1, 0.2f, 0.2f};           // +0x104
    float m_attack_alpha = 1;                        // +0x110
    float m_color_comes_in = 0.15f;                  // +0x114, seconds
    float m_color_goes_in = 0.33f;                   // +0x118
    StringId m_attack_sound{"actors/beeswarm/beeswarm_attack_0"};       // +0x11C, before a number out of the next two, never the second itself
    int32_t m_first_attack_sound = 1;                // +0x120
    int32_t m_last_attack_sound = 3;                 // +0x124
    StringId m_prepares_sound{"actors/beeswarm/beeswarm_advice.wav"};   // +0x128
};

// vtable 0x006DCABC. Its groups are in rows, each behind the one before it and the first behind the last, so that a row is a ring of numbers with one that leads.
// A blob thrower's swarm comes out of it, small and close together, and goes over to another path when she is on its other side.
class CBeeSwarmControllerComponent : public CSwarmControllerComponent {
 public:
    struct Link {
        static constexpr uint32_t k3dsSize = 0x18;
        int32_t m_next = -1;                         // +0x00, the group that it flies behind; of the first of a row the last; below 0: it is dead
        bool m_leads = false;                        // +0x04
        int32_t m_count = 0;                         // +0x08, groups of its row, when it leads
        float m_wanted = 0;                          // +0x0C, how far behind the one before; of one that leads: how far from where the whole swarm would have it
        float m_now = 0;                             // +0x10, what that is by now
        float m_speed = 0;                           // +0x14
    };
    // The numbers are the original's.
    enum class State : uint8_t { kNone = 0, kDives = 1, kAlongPath = 2, kReturns = 3, kJoins = 4, kOver = 5, kPrepares = 6 };
    struct Attack {
        static constexpr uint32_t k3dsSize = 0x3C;
        State m_state = State::kNone;                // +0x00
        int32_t m_group = -1;                        // +0x04, that leads it
        Vector3 m_place{0, 0, 0};                    // +0x08, where that has to be
        int32_t m_node = -1;                         // +0x14, of the path, the next
        float m_left = -1;                           // +0x18, how far to go still
        int8_t m_way = 0;                            // +0x1C, 1 or -1, through the path's places
        // +0x20 not kept, 4 bytes: written, but nothing reads it
        Vector3 m_to{0, 0, 0};                       // +0x24, on the path that they go to
        // +0x30 not kept, 12 bytes: where she was, which nothing reads
    };
    // What the whole swarm does. The numbers are the original's.
    enum class Flight : int32_t { kComesOut = 1, kSpreads = 2, kChangesPath = 3, kUsual = 4 };
    struct Coming {                                  // out of a blob thrower
        static constexpr uint32_t k3dsSize = 0x34;
        Vector3 m_place{0, 0, 0};                    // +0x00, of those that lead
        Vector3 m_way{0, 0, 0};                      // +0x0C, 1 long
        float m_scale = 0;                           // +0x18, of all groups
        float m_grows = 0;                           // +0x1C, in a second, as the next ones that go up
        float m_apart = 0;                           // +0x20, how far the others are behind
        float m_spreads = 0;                         // +0x24
        float m_speed = 0;                           // +0x28
        float m_speeds_up = 0;                       // +0x2C
        float m_left = 0;                            // +0x30, seconds
    };
    enum class Phase : int32_t { kToChange = 0, kAlongChange = 1, kOnNew = 2 };
    struct Change {                                  // from one path to another, along a third
        static constexpr uint32_t k3dsSize = 0x38;
        const LevelPath* m_logic = nullptr;          // +0x00, the new ones
        const LevelPath* m_attack = nullptr;         // +0x04
        const LevelPath* m_along = nullptr;          // +0x08, the third
        int32_t m_leaves = -1;                       // +0x0C, the place of the old path that they leave it from
        int32_t m_enters = -1;                       // +0x10, of the third where they come to it
        int32_t m_ends = -1;                         // +0x14, and where they leave that
        int32_t m_goes_on = -1;                      // +0x18, of the new one
        Vector3 m_place{0, 0, 0};                    // +0x1C, where the first of them has to be
        int32_t m_node = 0;                          // +0x28, the next, of the path that they are on
        int32_t m_way = 0;                           // +0x2C, 1 or -1, through its places
        Phase m_phase = Phase::kToChange;            // +0x30
        int32_t m_group = 0;                         // +0x34, the first; of a swarm that is dead any
    };
    static constexpr uint32_t k3dsSize = 0x194;
    static CClass s_class;   // @ 0x0078DA54
    static void declare(Declare<CBeeSwarmControllerComponent>&) {}   // @ 0x0040A78C
    const CClass* get_class() const override { return &s_class; }

    CBeeSwarmControllerComponent() = default;                        // @ 0x0040E828
    int32_t left_in(int32_t group) const override;                   // of its whole row. @ 0x0040A790

    // The swarm is made anew at `place` and flies to `to` in a second, faster at first the farther it is. In 0x003B30D4
    void come_out(const Vector3& place, const Vector3& to);
    // It is to live on another path. False while some of them attack, and nothing changed. @ 0x0040771C
    bool change_path(const Change& to);

    std::vector<Link> m_links;                       // +0x74
    bool m_attacks = false;                          // +0x8D
    // +0x8E not kept, 1 byte: whether they may attack, which nothing else reads
    float m_since_attack = 0;                        // +0x90, seconds
    Coming m_coming;                                 // +0x94
    Change m_change;                                 // +0xC8
    Attack m_attack;                                 // +0x100
    // +0x13C not kept, 4 bytes: the state of a second Attack, of which only the next two are used
    int32_t m_rest = -1;                             // +0x140, who leads those that stay behind
    Vector3 m_rest_place{0, 0, 0};                   // +0x144, and where
    // +0x150 not kept, 40 bytes: the rest of a second Attack, which nothing uses
    int32_t m_chosen = -1;                           // +0x178, the group that is to attack
    float m_until_attack = 0;                        // +0x17C, seconds
    float m_offset = 0;                              // +0x180, how far to the right the swarm would have to go to be over her
    bool m_she_is_out = true;                        // +0x184, of where they fight
    // +0x185 not kept, 1 byte: true from the start on, and nothing sets it
    int32_t m_rows = 0;                              // +0x188
    EntityHandle m_thrower;                          // +0x18C, that it came out of
    Flight m_flight = Flight::kUsual;                // +0x190

 protected:
    void lead(float delta) override;                                 // @ 0x0040D000, with 0x0040BE80
    void begin_places() override;                                    // @ 0x00409CB4
    void turn_creatures(float delta, int32_t group) override;        // @ 0x00409014
    bool begins_to_wait(int32_t group) const override;               // @ 0x0040E60C
    void wait(float delta, int32_t group) override;                  // the attack's next step. @ 0x0040861C
    void came_to_wait(int32_t group) override;                       // an attack begins. @ 0x004092C0
    void no_longer_waits(int32_t group) override;                    // it is over. @ 0x00408B60
    void group_died(int32_t group) override;                         // @ 0x0040AB68
    float speed_of(int32_t group) const override;                    // @ 0x00409C8C
    Vector3 target_of(int32_t group) override;                       // @ 0x0040DD2C

 private:
    const CCharClassBeeSwarmControllerComponent* bees() const;       // its settings, +0x70 there
    BillboardGroup& group(int32_t which) const;
    Link& link(int32_t which) { return m_links[static_cast<size_t>(which)]; }
    // For each of the row behind that one, up to the one that leads; in a row of one that is itself.
    template <typename F> void for_followers(int32_t first, F does);
    int32_t leader_of(int32_t which) const;                          // @ 0x00408DD8
    void make_leader(int32_t which);                                 // @ 0x0040912C
    int32_t split(int32_t leader, int32_t most);                     // who leads what is left of a row but for so many; -1: it isn't longer. @ 0x00407C28
    void join(int32_t leader, int32_t other);                        // two rows into one. In 0x0040CDE4, 0x00409684
    void join_near_rows(int32_t leader);                             // @ 0x0040CDE4
    void color_row(int32_t which, float seconds, const float (&color)[4]);   // @ 0x0040B88C

    void come(float delta);                                          // what coming out and spreading have in common. In 0x0040B510, 0x0040C7B4
    void lead_out(float delta);                                      // @ 0x0040B510
    void lead_spreading(float delta);                                // @ 0x0040C7B4
    void lead_over(float delta);                                     // to the other path. In 0x0040D000
    void has_changed();                                              // or won't. In 0x0040771C, 0x0040D000
    Vector3 target_coming(int32_t which) const;                      // of one that doesn't lead. @ 0x0040DBD8
    Vector3 target_changing(int32_t which);                          // @ 0x0040DA30
    Vector3 nearer(int32_t which, int32_t to, bool always) const;    // its place, but no farther from that one than is wanted
    void close_up(Link& link, float most);                           // what is, to what is wanted
    void look_for_her();                                             // how far off she is, and whether out. In 0x0040BE80, 0x0040C7B4

    Bounds2 box();                                                   // around those that lead, and how many they are. @ 0x0040A900
    bool she_is_out() const;                                         // @ 0x0040BA10
    bool she_is_between() const;                                     // over the path of the attack and under the other. @ 0x003E2FA4, 0x003E2D2C
    int32_t nearest_seen() const;                                    // group to her, of those near enough. @ 0x00408EF0
    Vector3 leader_target(int32_t which) const;                      // in 0x0040DD2C, 0x0040A54C
    Vector3 follower_target(int32_t which);                          // @ 0x0040E240

    void step_attack(float delta);                                   // @ 0x004084B4
    void begin(State state);                                         // in 0x004084B4
    void begin_dive();                                               // @ 0x00407DEC
    void prepare_attack();                                           // @ 0x0040AEE4
    State move_attack(float delta);                                  // @ 0x004086B0
    State join_again();                                              // @ 0x00409684
    void sound_attack(const Vector3& at) const;                      // @ 0x00409580
};

}  // namespace msr::game
