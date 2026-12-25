// What the action that an entity's animation plays says of itself. docs/actor-files.md.
#pragma once

namespace msr::game {

class CEntity;

// Whether it has that tag, "Flying" for example. Left out: the actions at play (entity +0x15C) aren't ported, so the answer is no.
bool action_has(const CEntity& entity, const char* tag);   // @ 0x001ED38C

}  // namespace msr::game
