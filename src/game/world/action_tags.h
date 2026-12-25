// What the action that an entity's animation plays says of itself: its tags. docs/actor-files.md.
#pragma once

namespace msr {
class NamedValues;
class StringId;
}

namespace msr::game {

class CEntity;

// Whether it has that tag now, "Flying" for example. No without an animation part, where the original reads through null: FIX (A). @ 0x001ED38C
bool action_has(const CEntity& entity, const char* tag);
// The other action that a tag names in its "Action". False, and `name` stays, without one. Inline at 0x0032A3B0, 0x002C5794 and more.
bool names_action(NamedValues& arguments, StringId* name);

}  // namespace msr::game
