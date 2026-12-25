// What stops a moving thing at a wall and holds it on the floor. docs/movement.md, "The mover".
#pragma once
#include <array>
#include <cstdint>
#include <span>

#include "game/collision/contact.h"
#include "game/math/vector3.h"

namespace msr::game {

class Collider;
class Space;

// How a thing is moved. The original's functions to call, from +0x10 on, are a MoveListener here.
struct MoveOptions {
    static constexpr uint32_t k3dsSize = 0x4C;
    uint32_t m_rounds = 1;                           // +0x00, how often it may go on in another direction
    bool m_leaves_ground = false;                    // +0x04, the ground no longer counts once the contact with it is beside the thing
    bool m_all_contacts = true;                      // +0x05, in the last round; else only the first of them counts, as in the others
    float m_margin = 15.0f;                          // +0x08, how far behind the thing, and beyond its way, it is looked for. From 0x006C8604
    uint32_t m0C = 0;                                // +0x0C, 0, 1 or 2, for the listeners only: docs/movement.md
    Collider* m_thing = nullptr;                     // +0x28
    uint32_t m_other_spaces = 0;                     // +0x2C
    std::array<Space*, 2> m_spaces{};                // +0x30, to move in besides the level's
    bool m_in_level = true;                          // +0x38
    uint16_t m_layers = 0;                           // +0x3A, what stops it
    uint16_t m_pushing = 0;                          // +0x3C, what it is pushed out of if it is inside
    uint16_t m_pushing_last = 0;                     // +0x3E, the same for the last round
    Vector3 m_down{0, -1, 0};                        // +0x40, toward the ground
};

// What it would do if nothing were there.
struct Motion {
    static constexpr uint32_t k3dsSize = 0x5C;
    float m_seconds = 0;                             // +0x00
    Vector3 m_place{0, 0, 0};                        // +0x04
    Vector3 m_angles{0, 0, 0};                       // +0x10
    Vector3 m_more_speed{0, 0, 0};                   // +0x1C, counts only after the first round
    Vector3 m_speed{0, 0, 0};                        // +0x28
    Vector3 m_added{0, 0, 0};                        // +0x34, to the speed in each second
    Vector3 m40{0, 0, 0};                            // +0x40, a way, for the listeners only
    Vector3 m_carried{0, 0, 0};                      // +0x4C, how far its animation moves it, or what it stands on
    float m_flattest = -0.3f;                        // +0x58, ground's direction times down is this at most
};

// How a move stands. It can be given back for the next one to go on from.
struct MoveState {
    static constexpr uint32_t k3dsSize = 0x78C;
    bool m_goes_on = false;                          // +0x00, the next move starts with this one's speeds and contacts
    Collider* m_thing = nullptr;                     // +0x04
    uint32_t m_round = 0;                            // +0x08
    Vector3 m_carried_speed{0, 0, 0};                // +0x0C, what pushes it out of things is added here
    Vector3 m_way_speed{0, 0, 0};                    // +0x18, that it moves with after the first round
    Vector3 m_speed{0, 0, 0};                        // +0x24, that it has afterwards
    Vector3 m_place{0, 0, 0};                        // +0x30
    Vector3 m_angles{0, 0, 0};                       // +0x3C
    float m_seconds_left = 0;                        // +0x48
    uint32_t m_count = 0;                            // +0x4C
    std::array<Touch, 32> m_touches;                 // +0x50, of all rounds
    uint16_t m_touched_layers = 0;                   // +0x750
    Touch m_ground;                                  // +0x754, without a collider if there is none
};

// The way of one round.
struct MoveStep {
    static constexpr uint32_t k3dsSize = 0x64;
    Vector3 m_own{0, 0, 0};                          // +0x00
    Vector3 m0C{0, 0, 0};                            // +0x0C
    Vector3 m_carried_speed{0, 0, 0};                // +0x18
    float m_carried_length = 0;                      // +0x24, of that speed
    Vector3 m_way{0, 0, 0};                          // +0x28, its own and what it is carried
    float m_length = 0;                              // +0x34
    Vector3 m_direction{0, 0, 0};                    // +0x38
    Vector3 m_margin{0, 0, 0};                       // +0x44, as long as the margin, in that direction
    Vector3 m_far_way{0, 0, 0};                      // +0x50, the way and the margin: from the margin behind the thing to the way's end
    float m_far_length = 0;                          // +0x5C
    float m_margin_share = 0;                        // +0x60, of the far way: up to where the thing is
};

struct MoveRound {
    std::span<const Touch> m_touches;                // the nearest first; shares are of the far way
    const MoveOptions& m_options;
    const Motion& m_motion;
    const MoveStep& m_step;
    MoveState& m_state;
};

// Who is told of a move, and may change its state: what takes a thing's speed away when it meets something is here.
class MoveListener {
 public:
    static constexpr uint32_t k3dsSize = 0x10;       // there whom to tell, and for each a function
    virtual ~MoveListener() = default;
    virtual bool touched(const Touch&, const MoveRound&) { return true; }   // options +0x14. False: it isn't pushed out of that
    virtual void round_done(const MoveRound&) {}     // options +0x1C, also if there was nothing to do
    virtual void done(const MoveOptions&, const Motion&, MoveState&) {}     // options +0x24, before the rest of the way
};

struct Moved {
    static constexpr uint32_t k3dsSize = 0x24;
    Vector3 m_place{0, 0, 0};                        // +0x00
    Vector3 m_speed{0, 0, 0};                        // +0x0C
    Vector3 m_added{0, 0, 0};                        // +0x18, always nothing
};

// `state` and `listener` may be null.
Moved move(const MoveOptions& options, const Motion& motion, MoveState* state, MoveListener* listener);   // @ 0x005432A8

}  // namespace msr::game
