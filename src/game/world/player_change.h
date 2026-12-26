// Samus becomes the Morph Ball, and the ball Samus: two entities, of which one plays. docs/movement.md, "From one to the other".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"
#include "game/math/vector3.h"

namespace msr::game {

class CPlayerMovement;
class EntityLists;
class GameObject;

enum class PlayerChange : uint32_t { kNone, kToSamus, kToBall };
enum class StandsUp : uint32_t { kNothing, kCrouched, kUpright };    // the action she begins with on the ground

// The change is made at once, or, asked for in the player's step, after it. Forced: with a player that it isn't for, a faded crossing under way, or no room.
// Asking for the same again keeps an earlier "forced".
void ask_for_ball(GameObject& game, bool to_place, bool forced);     // @ 0x001F2074
bool may_become_ball(const EntityLists& lists);                      // no faded crossing is under way, and the ball doesn't play. @ 0x005A46E4
// to_place: she is put where room was found for her, not just where the ball is. An action without a name: that of `how`, or "mb2fall" off the ground.
void ask_for_samus(GameObject& game, bool to_place, bool forced, StandsUp how, const StringId& action, bool tries_both_sides);   // @ 0x001A52D8
void change_player(GameObject& game, EntityLists& lists);            // what was asked for. @ 0x001E12AC

// Where Samus would stand in place of the ball, and whether there is room: not in a faded crossing, nor when she plays.
struct RoomForSamus {
    Vector3 place{0, 0, 0};
    bool near_ground = false;                        // hers, at most 5 below
    bool on_ground = false;                          // and level enough to stand on
};
bool find_room_for_samus(EntityLists& lists, RoomForSamus& found, bool tries_both_sides);   // @ 0x001EB4AC

// From her place to the ball's, their lower sides at the same height. @ 0x001FAA80
Vector3 from_samus_to_ball(const EntityLists& lists, CPlayerMovement& hers);
// From the ball's place to hers, their usual colliders' lower left corners in one place; or the upper right ones. @ 0x001FAB60
Vector3 from_ball_to_samus(const EntityLists& lists, CPlayerMovement& balls, bool upper);

// The action she begins with; without a name none.
const StringId& stands_up_with(StandsUp how, bool on_ground, const StringId& action);

void become_ball(EntityLists& lists);                                // @ 0x001E0E34
// Null: where the ball is, in the air. @ 0x001E09B8
void become_samus(EntityLists& lists, const RoomForSamus* room, StandsUp how, const StringId& action);

}  // namespace msr::game
