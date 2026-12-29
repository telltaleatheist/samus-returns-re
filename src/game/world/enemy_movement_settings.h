// What an actor file says of how a creature moves. docs/enemy-movement.md.
#pragma once
#include <cstdint>

#include "game/world/movement.h"

namespace msr::game {

// The names of its actions on the ground, in the original's order.
struct WalkingActions {
    static constexpr uint32_t k3dsSize = 0x1C;
    const StringId* relax;                           // +0x00
    const StringId* front;                           // +0x04
    const StringId* back;                            // +0x08
    const StringId* front_begins;                    // +0x0C
    const StringId* back_begins;                     // +0x10
    const StringId* front_ends;                      // +0x14
    const StringId* back_ends;                       // +0x18
};

// vtable 0x006D804C
class CCharClassEnemyMovement : public CCharClassMovementComponent {
 public:
    static constexpr uint32_t k3dsSize = 0xEC;
    static CClass s_class;   // @ 0x00791560
    static void declare(Declare<CCharClassEnemyMovement>& d);        // @ 0x003B45A0
    const CClass* get_class() const override { return &s_class; }

    enum class State : int32_t { kNone, kIdle, kWalking, kFlying, kSide, kUnset };
    enum class Turn180 : int32_t { kNone, kAxisX, kAxisY, kDot };    // when it counts as turned round

    // Its own of the file, or others for where it is. vtable +0x1C. @ 0x005BCE68
    virtual WalkingActions walking_actions(const CEntity& /*own*/) const {
        return {&walking_relax, &walking_front, &walking_back, &walking_front_begins, &walking_back_begins, &walking_front_ends, &walking_back_ends};
    }

    // The file has these in degrees; kept in radians.
    float up_from() const;
    void set_up_from(float degrees);                 // @ 0x005E6368, as the five others
    float down_from() const;
    void set_down_from(float degrees);
    float turn_y() const;
    void set_turn_y(float degrees);
    float turn_z() const;
    void set_turn_z(float degrees);
    float middle_y() const;
    void set_middle_y(float degrees);
    float middle_z() const;
    void set_middle_z(float degrees);

    bool can_fall = true;                            // +0x38
    State initial_state = State::kNone;              // +0x3C
    Turn180 turn_180 = Turn180::kNone;               // +0x40
    StringId idle{"relax"};                          // +0x44, an action's name, as the next ones
    StringId walking_relax{"relax"};                 // +0x48
    StringId walking_front{"walk"};                  // +0x4C
    StringId walking_back{"back"};                   // +0x50
    StringId walking_front_begins{"walkinit"};       // +0x54
    StringId walking_back_begins{"backinit"};        // +0x58
    StringId walking_front_ends{"walkend"};          // +0x5C
    StringId walking_back_ends{"backend"};           // +0x60
    StringId flying_relax{"relax"};                  // +0x64
    StringId flying_front{""};                       // +0x68
    StringId flying_back{""};                        // +0x6C
    StringId flying_up{""};                          // +0x70
    StringId flying_down{""};                        // +0x74
    float flying_blend = -1.0f;                      // +0x78, seconds, from one of the five to another
    float flying_up_from = 0.5f;                     // +0x7C, between the way it goes and the way it looks
    float flying_down_from = 0.5f;                   // +0x80
    bool has_flying_turn_speed = false;              // +0x84
    float flying_turn_speed = 3.0f;                  // +0x88
    StringId side_relax{"relax"};                    // +0x8C
    StringId side_walk{"walk"};                      // +0x90
    StringId side_left{"left"};                      // +0x94
    // +0x98 not kept, 4 bytes: the side that this name stands for, 1 on the left and 2 on the right (0x005E60E4); and so +0xA0
    StringId side_right{"right"};                    // +0x9C
    bool turns_as_it_moves = false;                  // +0xA4
    float least_speed_to_turn = 0;                   // +0xA8
    float full_speed_to_turn = 100.0f;               // +0xAC
    float most_turn_y = 0x1.0c1524p-1f;              // +0xB0
    float usual_turn_y = 0;                          // +0xB4
    float most_turn_z = 0x1.0c1524p-1f;              // +0xB8
    float usual_turn_z = 0;                          // +0xBC
    StringId walk_up{"walkup"};                      // +0xC0
    StringId walk_down{"walkdown"};                  // +0xC4
    float walk_up_blend = -1.0f;                     // +0xC8
    float walk_down_blend = -1.0f;                   // +0xCC
    float corner_from = 50.0f;                       // +0xD0
    float corner_until = 75.0f;                      // +0xD4
    bool corner_by_distance = true;                  // +0xD8
    bool walk_up_goes_on = true;                     // +0xD9
    bool walk_down_goes_on = true;                   // +0xDA
    bool along_ground = false;                       // +0xDB, "InPathMode": it follows the ground that it stands on
    bool on_two_legs = false;                        // +0xDC
    bool moves_when_frozen = false;                  // +0xDD
    int32_t collision_rounds = 1;                    // +0xE0
    bool stops_in_last_round = false;                // +0xE4
    bool only_its_scenery = true;                    // +0xE5
    float ground_tolerance = 65.0f;                  // +0xE8
};

}  // namespace msr::game
