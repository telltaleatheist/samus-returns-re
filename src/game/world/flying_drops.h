// The drops in play: they fly out of who dropped them, and Samus takes them. docs/drops.md.
#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "game/base/handle.h"
#include "game/base/string_id.h"
#include "game/collision/boxes.h"
#include "game/math/vector3.h"
#include "game/sound/sound_id.h"
#include "game/world/drop_component.h"

namespace msr::game {

class CEntity;
class CSpawnGroupComponent;
struct PooledPicture;

struct DropAsked {
    DropKind kind;
    const CEntity* from;
    Vector3 toward;                                  // of length 1, or a little less
    float distance;
    StringId joint;                                  // of the model of who drops it; "": from its middle
    Vector3 offset;
    Vector3 raw_offset;
    float seconds;                                   // that it flies out
    bool attracted;                                  // it comes to Samus at once
    bool taken_at_once;
    bool fades;                                      // Aeion for one who can't use it
};

// Finds where it comes from, and has it fly. Left out: DNA, which is an actor of its own (0x005469C8). @ 0x00546D20
void fly_out(const DropAsked& asked);
// The same from a place that is given, and turned by those angles; `joint`, both offsets, `attracted` and `taken_at_once` don't count, and one that is to fade is taken at once instead.
// What a swarm's creature leaves. @ 0x00546738, 0x0054654C
void fly_out_from(const DropAsked& asked, const Vector3& place, const Vector3& angles = {0, 0, 0});

// Which of the eight directions are open to what falls: not those into the ground, nor those that lead away from the side that is asked for. @ 0x002B3FB4
DropDirections open_directions(const CEntity& from, const Drops& how);

// One of the places for a drop. vtable 0x006E0AA4
struct FlyingDrop {
    static constexpr uint32_t k3dsSize = 0xB0;
    DropKind m_kind = DropKind::kNone;               // +0x08, there the function that gives it to Samus
    std::vector<PooledPicture*> m_pictures;          // +0x10 and +0x4C
    bool m_flies_out = false;                        // +0x50
    Vector3 m_toward{0, 0, 0};                       // +0x54, as it flies out
    float m_to_go = 0;                               // +0x60, how far it still flies out
    float m_seconds_out = 0;                         // +0x64
    float m_age = 0;                                 // +0x68, seconds, since it began or last flew to Samus
    float m_speed = 0;                               // +0x6C, to Samus
    Vector3 m_way{0, 0, 0};                          // +0x70, to Samus, the last
    bool m_in_rock = false;                          // +0x7C
    bool m_used = false;                             // +0x7D
    bool m_shown = true;                             // +0x7E
    float m_amount = 0;                              // +0x80
    Vector3 m_at{0, 0, 0};                           // +0x84
    Vector3 m_aims_at{0, 0, 0};                      // +0x90, from the middle of Samus
    bool m_attracted = false;                        // +0x9C
    bool m_fades = false;                            // +0x9D
    float m_opacity = 1.0f;                          // +0xA0
    float m_size = 1.0f;                             // +0xA4
    bool m_taken_at_once = false;                    // +0xA8
    Handle<CSpawnGroupComponent> m_group;            // +0xAC, of who dropped it

    void use(bool on);                               // or not, and it is shown or not. @ 0x00178968
    void show(bool on);                              // @ 0x001572E4
    void put_at(const Vector3& to);                  // @ 0x001570F8
    void set_size(float to);                         // @ 0x001572A8
    void set_opacity(float to);                      // @ 0x001571F8
    void leave_group();                              // it counts one less. @ 0x001570DC
    void go() { use(false), leave_group(); }
};

// All of them: *0x0076F2AC, 0x3318 bytes. @ 0x001377A0
class FlyingDrops {
 public:
    static constexpr size_t kCount = 40;

    void read_amounts();                             // what each kind gives, as the balance file says. Of 0x0012355C
    void make_pictures();                            // the two groups, and how each kind moves. @ 0x0012355C
    // Nothing when all places are used. @ 0x003C8EEC, 0x0059CDBC
    void start(const DropAsked& asked, const Vector3& from, CSpawnGroupComponent* group);
    void forget();                                   // the level goes. @ 0x0014DF28
    void step(float delta);                          // @ 0x001255F8
    bool find_bounds(Bounds3& box) const;            // around all that fly, with 100 at each side of each; it stays as it was, and the answer is no, without any. @ 0x005BF6C8
    // Samus takes all of them, wherever they are: the scripts' "PickUpAllDroppedItems". @ 0x003C80B0
    void take_all(bool are_heard);

    bool m_grow_old = true;                          // +0x00
    std::array<FlyingDrop, kCount> m_drops;          // +0x04
    int32_t m_lit_pictures = -1;                     // +0x1B84, their group in the pool: these add their light
    int32_t m_plain_pictures = -1;                   // +0x1B88
    sound::SoundId m_brings = 0;                     // +0x1B8C, what is heard while one flies to Samus
    // +0x1B90 not kept, 4 bytes: the same one's number
    sound::SoundId m_taken = 0;                      // ours alone: of the last that was taken; the original has one for each kind, but only begins one while none is heard. 0x0014DADC
    bool m_attracts = true;                          // +0x1BBC, from as far as the next number says; else from 400
    float m_attraction_radius = 800.0f;              // +0x1BC0
    float m_attraction_acceleration = 160.0f;        // +0x1BC4, of those that come from farther
    std::array<float, 9> m_amounts{};                // of a DropKind. From +0x1BC8 on, where all is that a kind has
    bool m_keeps_to_slow_motion = true;              // +0x3310, else they go on as fast as ever; the camera of Ridley's stages turns it off for a moment
    int32_t m_effects_left = 0;                      // +0x3314, so many more may be shown as one is taken

 private:
    void take_pictures(FlyingDrop& its, const Vector3& at);
    void step_one(FlyingDrop& its, float delta);     // @ 0x00136B58
    void take(FlyingDrop& its, CEntity& player, bool is_heard);   // @ 0x00157158
    void end_bringing();
};
FlyingDrops& flying_drops();

}  // namespace msr::game
