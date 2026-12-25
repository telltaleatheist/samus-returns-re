// What the action that an entity's animation plays says of itself: its tags. docs/actor-files.md.
#pragma once

namespace msr::game {

class CEntity;

// Whether it has that tag now, "Flying" for example. No without an animation part, where the original reads through null: FIX (A). @ 0x001ED38C
bool action_has(const CEntity& entity, const char* tag);

}  // namespace msr::game
