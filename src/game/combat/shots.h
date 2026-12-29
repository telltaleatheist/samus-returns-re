// The shots of the beams that are in the air: how they fly, and where they end. docs/shots.md.
#pragma once
#include <cstdint>
#include <utility>
#include <vector>

#include "game/base/handle.h"
#include "game/collision/contact.h"
#include "game/combat/hit.h"
#include "game/combat/met.h"
#include "game/combat/shot_hits.h"
#include "game/combat/shot_pictures.h"
#include "game/math/vector3.h"
#include "game/reflection/class.h"
#include "game/world/entity.h"

namespace msr::game {

class CGun;

enum class Beam : uint8_t { kPower, kIce, kWave, kPlasma, kSpazer };

// How a gun fires.
struct FireKind {
    static constexpr int32_t kBurst = 2;             // in the Beam Burst, one shot after the other
    int32_t m_kind = 0;                              // +0x00
    bool m_charged = false;                          // +0x04
    bool m5 = false;                                 // +0x05, not known: the shot's bit 0x100
};

// It keeps what the last shot in its place left, but for what is set as it is fired.
class Shot {                                         // @ 0x00128C28
 public:
    static constexpr uint32_t k3dsSize = 0x1BC;
    static constexpr uint32_t kMostPictures = 5;

    // From its place and direction on. Its time begins; and it starts from where the shooter is, whose movements count.
    void begin(const FireKind& how, CGun* gun, CEntity* shooter, bool m_b9);   // @ 0x005485B8
    void step(float delta);                          // @ 0x00548944
    // Whether something is in the way from one place to the other, or as far again behind that. Then it is where it hit.
    bool hits(const Vector3& from, const Vector3& to);   // @ 0x00547980

    enum Bits : uint32_t { kOfBurst = 0x80, kBit8 = 0x100, kCharged = 0x400 };

    Beam m_beam = Beam::kPower;                      // +0x04
    uint8_t m_look = 0;                              // +0x05, 1 charged, 2 of the Beam Burst
    float m_charged_factor = 3.0f;                   // +0x08
    float m_metroid_factor = 1.0f;                   // +0x0C
    float m_damage = 0;                              // +0x10
    float m14 = 0;                                   // +0x14, for the hit
    float m18 = 0;                                   // +0x18, the same
    uint32_t m_bits = 0;                             // +0x1C, what it is, for who is hit
    Handle<Collider> m_touched;                      // +0x20, of whom it hit last; a bare pointer in the original
    // +0x24 not kept, 4 bytes: 0, for the hit's +0x54
    uint32_t m_hit_edge = ShapeListener::kNoEdge;    // +0x28
    Contact m_hit;                                   // +0x2C
    ObjectRef m_gun;                                 // +0x58, which hears of a hit
    EntityHandle m_shooter;                          // +0x5C
    float m_quickness = 2700.0f;                     // +0x60, in a second
    Vector3 m_speed{0, 0, 0};                        // +0x64
    Vector3 m_added_speed{0, 0, 0};                  // +0x70, the shooter's, from the second step on
    Vector3 m_shooter_was_at{0, 0, 0};               // +0x7C
    Vector3 m_direction{1, 0, 0};                    // +0x88
    Vector3 m_at{0, 0, 0};                           // +0x94
    AllMet m_met;                                    // +0xA0, whom it hit already
    std::vector<std::pair<uint32_t, uint32_t>> m_hit_blocks;   // +0xA0 too, one list in the original: the blocks that it hit and that hold it, the group's number and which
    bool m_goes_through_blocks = false;              // +0xB8
    bool mB9 = false;                                // +0xB9, until the first step
    bool m_flies = false;                            // +0xBA
    float m_seconds = 0;                             // +0xBC
    float m_angle = 0;                               // +0xC0, of its direction, from 0 to a whole turn
    Matrix m_turn = scale_matrix(1, 1, 1);           // +0xC4, that angle about z
    uint32_t m_kept = 0;                             // +0x104, a bit for each of the next that is there
    Billboard m_pictures[kMostPictures];             // +0x108, what it was last seen as, by its own place

 private:
    bool is_far_away() const;                        // the first part of 0x00548944
    bool hit_wall(const Touch& touch);               // @ 0x0054800C
    bool hit_blocks(const Touch& touch);             // from 0x00547DE0 on in 0x00547980
    bool hit_entity(const Touch& touch, CEntity& whom);   // @ 0x005482AC, 0x005471A0, 0x005476D4
    HitResult hurt(CEntity& whom);                   // @ 0x00547368
    // What the parts of others would do about it, which aren't ported: each says in docs/shots.md what is left out.
    void show_hit_on(const CEntity& whom, HitResult result) const;   // and the gun hears of it: the rest of 0x00548ABC
    void show_hit(bool hurts, float angle) const;    // where it hit. @ 0x00547920
    void tell_gun_of_wall(const Touch& touch) const;   // the gun's vtable +0x74
};

// How far behind the muzzle what is fired is tried from, and whether a wall there counts first. @ 0x005CC070
float room_behind(const CEntity* shooter, bool& looks);
// Where it hits a wall. A floor or a ceiling is hit a little further on when the shooter moves: by a tenth of a second of that. In 0x0054800C and 0x0036BA68
Contact wall_hit(const Touch& touch, const CEntity* shooter);

// Whether what is of these kinds goes on behind who is hit: the life part says it. Beams that go through things don't meet a grapple point. In 0x005482AC and 0x002E305C
Passes passes_through(const CEntity& whom, uint32_t kinds, const Collider* touched);

// A shot leaves a gun: not from inside or behind a wall that she stands at. True when it ends there at once. @ 0x00594C6C
bool leave_gun(Shot& shot, const CEntity* shooter, const Vector3& muzzle, const Vector3& direction, bool looks_behind);

class Shots {                                        // @ 0x0010F86C
 public:
    static constexpr uint32_t k3dsSize = 0x26C44;
    static constexpr uint32_t kMost = 50;

    // One that doesn't fly, and flies from now on; null when all do.
    Shot* take(Beam beam);                           // @ 0x00273E44
    void start();                                    // what is seen of them, in 0x0010F86C
    void end();                                      // ours alone: before the scene and the resources go
    void step(float delta);                          // @ 0x00273E94
    void end_all();                                  // @ 0x001A5664, which only a cutscene's start calls (0x00182740)

    std::vector<Shot> m_shots{kMost};                // +0x00
    ShotHits m_hits;                                 // +0x18
    ShotPictures m_pictures;                         // +0x30
};
extern Shots g_shots;                                // *0x0076F31C, made once at set-up

// By the name of its actor file, the queen and the larvae too. @ 0x0059DB00
bool is_metroid(const StringId& who);

}  // namespace msr::game
