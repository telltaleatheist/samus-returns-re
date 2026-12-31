// What the action that an entity's animation plays says of itself: its tags. docs/actor-files.md.
#pragma once
#include <cstdint>

#include "game/world/actor_actions.h"

namespace msr {
class NamedValues;
}

namespace msr::game {

class CEntity;

// Whether it has that tag now, "Flying" for example. No without an animation part, where the original reads through null: FIX (A). @ 0x001ED38C
bool action_has(const CEntity& entity, const char* tag);
// What the action says with that tag, or null.
const ActionCall::Span* action_tag(const CEntity& entity, const char* tag);
// Whether its file has one of that name, or one with the name of the place where it is before it. @ 0x00203F64
bool has_action(const CEntity& entity, const char* name);
// Whether one of just that name plays, or stands at its end. @ 0x0019E888, its last argument 0
bool plays_action(const CEntity& entity, const char* name);
bool action_goes_on(const CEntity& entity, const StringId& name);
// The same, but not once it is at its end. @ 0x0019E888, its last argument 1, as only the things that the player uses have it
bool action_is_not_over(const CEntity& entity, const StringId& name);
// Starts the action of that name, with ActionFlag's flags; or puts it at its end at once (in 0x0032DDA8).
// False when it may not start.
bool start_action(const CEntity& entity, const char* name, uint32_t flags = 0, int32_t frame = 0);
void start_action_at_end(const CEntity& entity, const char* name);
// The other action that a tag names in its "Action". False, and `name` stays, without one. Inline at 0x0032A3B0, 0x002C5794 and more.
bool names_action(NamedValues& arguments, StringId* name);

}  // namespace msr::game
