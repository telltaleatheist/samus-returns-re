// What a creature or a thing leaves behind when it dies: energy, missiles, Aeion. docs/drops.md.
#pragma once
#include <array>
#include <cstdint>

#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/math/vector3.h"
#include "game/world/component.h"

namespace msr {
class NamedValues;
}
namespace msr::game {

class Blackboard;
struct Hit;

enum class DropKind : uint8_t { kNone, kLife, kBigLife, kMissile, kSuperMissile, kPowerBomb, kAeion, kBigAeion, kDna };

// A side by which drops leave, as it looks. kPlayer: toward Samus.
enum class DropSide : int32_t { kNone = 0, kFront, kBack, kUp, kDown, kFrontUp, kFrontDown, kBackUp, kBackDown, kPlayer };

// How often each kind falls, how many, and where to.
struct Drops {
    static constexpr uint32_t k3dsSize = 0x78;
    float m_life = 0;                                // +0x00, how much each kind weighs against the others
    float m_big_life = 0;                            // +0x04
    float m_missile = 0;                             // +0x08
    float m_super_missile = 0;                       // +0x0C
    float m_power_bomb = 0;                          // +0x10, a share of all
    float m_aeion = 0;                               // +0x14, the chance that any Aeion falls
    float m_dna = 0;                                 // +0x18
    float m_nothing = 0;                             // +0x1C, the chance that nothing falls in place of one of the others
    int32_t m_least_aeion = 1;                       // +0x20
    int32_t m_most_aeion = 5;                        // +0x24
    int32_t m_least_big_aeion = 0;                   // +0x28
    int32_t m_most_big_aeion = 2;                    // +0x2C
    int32_t m_count = 1;                             // +0x30, of all but Aeion
    float m_least_distance = -5;                     // +0x34
    float m_most_distance = 20;                      // +0x38
    float m_depth = 10;                              // +0x3C, how far to the front or the back at most
    StringId m_joint{""};                            // +0x40, from which they come
    Vector3 m_offset{0, 0, 0};                       // +0x44
    DropSide m_side = DropSide::kNone;               // +0x50
    bool m_only_that_side = false;                   // +0x54
    Vector3 m_raw_offset{0, 0, 0};                   // +0x58
    bool m_attracted = false;                        // +0x64, "Force Attract"
    bool m_aeion_without_abilities = false;          // +0x65
    int32_t m_out = 0;                               // +0x68. 2: they fly out in a shorter time
    bool m_taken_at_once = false;                    // +0x6C
    int32_t m_least_of_kind = 2;                     // +0x70, how many of one kind may fall at once: drawn between these two
    int32_t m_most_of_kind = 4;                      // +0x74
};

// vtable 0x006D8004
class CCharClassDropComponent : public CCharClassComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xD4;
    static CClass s_class;   // @ 0x0078EF30
    static void declare(Declare<CCharClassDropComponent>& d);        // @ 0x003B3A78
    const CClass* get_class() const override { return &s_class; }

    float m_nothing = 0;                             // +0x30
    float m_life = 0;                                // +0x34
    float m_big_life = 0;                            // +0x38
    float m_aeion = 1;                               // +0x3C
    float m_missile = 0;                             // +0x40
    float m_super_missile = 0;                       // +0x44
    float m_power_bomb = 0;                          // +0x48
    float m_dna = 0;                                 // +0x4C
    float m_spring_ball = 0;                         // +0x50; nothing found reads it
    float m_aeion_factor_when_charging = 1.5f;       // +0x54; nor this
    int32_t m_least_aeion = 1;                       // +0x58
    int32_t m_most_aeion = 4;                        // +0x5C
    int32_t m_least_big_aeion = 0;                   // +0x60
    int32_t m_most_big_aeion = 2;                    // +0x64
    int32_t m_count = 1;                             // +0x68
    int32_t m_least_boosted_aeion = -1;              // +0x6C, killed by the Beam Burst as it charged; -1: not said
    int32_t m_most_boosted_aeion = -1;               // +0x70
    int32_t m_least_boosted_big_aeion = -1;          // +0x74
    int32_t m_most_boosted_big_aeion = -1;           // +0x78
    float m_least_distance = -5;                     // +0x7C
    float m_most_distance = 20;                      // +0x80
    float m_depth = 10;                              // +0x84
    bool m_on_death = false;                         // +0x88, of a thing: all of it
    bool m_items_on_death = false;                   // +0x89, all but Aeion, unless melee broke it
    bool m_aeion_on_death = false;                   // +0x8A, only Aeion, unless melee broke it
    bool m_items_by_melee = false;                   // +0x8B
    bool m_aeion_by_melee = false;                   // +0x8C
    bool m_items_by_electric_melee = false;          // +0x8D
    bool m_aeion_by_electric_melee = false;          // +0x8E
    bool m_not_into_ground = true;                   // +0x8F
    int32_t m_least_of_kind = 2;                     // +0x90
    int32_t m_most_of_kind = 4;                      // +0x94
    int32_t m_least_super_missiles = -1;             // +0x98, below 0: as many as of the others
    int32_t m_most_super_missiles = -1;              // +0x9C
    StringId m_joint{""};                            // +0xA0
    Vector3 m_offset{0, 0, 0};                       // +0xA4
    Vector3 m_drop_offset{0, 0, 0};                  // +0xB0, of all that it drops
    String m_side{"None"};                           // +0xBC
    bool m_only_that_side = false;                   // +0xD0
    bool m_taken_at_once = false;                    // +0xD1
};

// How often drops went to each of eight directions, the first to the right, then on by 45 degrees; kShut: none may go there.
struct DropDirections {
    static constexpr uint32_t kShut = 0xFFFFFFFF;
    std::array<uint32_t, 8> m_used{};
};

// vtable 0x006CD5A8. docs/drops.md has what is left out.
class CDropComponent : public CComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xB4;
    static CClass s_class;   // @ 0x0078F048
    static void declare(Declare<CDropComponent>&) {}                 // @ 0x002B4BF0
    const CClass* get_class() const override { return &s_class; }

    CDropComponent() = default;                                      // @ 0x002B68D8
    void start() override;                                           // what its settings say. @ 0x002B36E0, 0x002B5F84
    void begin_play() override;                                      // how wide its creature is. @ 0x002B6700
    void renew() override;                                           // @ 0x002B5F64
    void happened(int16_t kind, NamedValues* arguments);             // of an action: 29, 87, 241 or 248. vtable +0x74. @ 0x002B4BF4

    void fall(Drops& how);                                           // all of it. @ 0x002B6278
    void fall_from(const Vector3& place);                            // the same there: a creature of a swarm. @ 0x002B3D84
    void fall_from_thing(const Hit& last);                           // a thing went by that hit. @ 0x002B6628

    Drops m_usual;                                   // +0x30
    float m_width = 0;                               // +0xA8, of its creature: half of the smaller side
    int32_t m_times_charging = 0;                    // +0xAC, that kind 29 of an action had something fall
    // +0xB0 not kept, 4 bytes: its settings once more

 private:
    const CCharClassDropComponent* own() const;
    void fall_at_end(const CCharClassDropComponent& its);            // the four kinds of 0x002B4BF4: 87,
    void fall_thrown_back(const CCharClassDropComponent& its, NamedValues& with);   // 29,
    void fall_as_asked(const CCharClassDropComponent& its, NamedValues& with);      // 241,
    void fall_by_chance(const CCharClassDropComponent& its, NamedValues& with);     // and 248
    bool take_asked(NamedValues& with, Drops& how) const;            // what 241 and 248 say. False: nothing is to fall
    bool may() const;                                                // not of one that the Energy Shield killed. @ 0x002B36F0
    void draw_limits(const Drops& how) const;                        // how many of each kind fall at most. @ 0x002B4740
    void items_fall(Drops& how, DropDirections& to, const Vector3* from = nullptr);   // all but Aeion: the first part of 0x002B6278
    void aeion_falls(const Drops& how, DropDirections& to, const Vector3* from = nullptr);   // @ 0x002B486C
    void ask(DropKind kind, const Drops& how, DropDirections& to, bool of_aeion, bool fades, const Vector3* from);   // for one of them to fly out, from there or its middle
};

CDropComponent* drop_of(const CEntity& entity);                      // or null

// What falls of all kinds but Aeion, by chance and by what Samus is short of. DNA falls once. @ 0x002B6178, 0x002B3754
DropKind which_falls(const CEntity& creature, Drops& how);

// How many of a kind fell from the creature whose turn it is, and how many may. From 0x0074858C on.
struct DropLimits {
    bool m_first_statue_played = false;              // +0x00
    // +0x04 not kept, 4 bytes: the angle between two directions
    struct Each {
        int32_t big_life, missile, super_missile, power_bomb;
    };
    Each m_most{4, 4, 4, 4};                         // +0x08
    Each m_fallen{0, 0, 0, 0};                       // +0x18
};
DropLimits& drop_limits();
// Whether the player has seen the first statue take DNA. Until then nobody who has more than nine missiles gets any. @ 0x002B67E4
void read_first_statue(Blackboard& of_game);

}  // namespace msr::game
