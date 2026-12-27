// What an entity's file says of an action before it plays. Apart from action_tags.h, as most tests bring their own of those.
#pragma once

namespace msr::game {

class CEntity;

// Whether the one of that name, or with the name of the place where it is before it, has a tag anywhere in it. In 0x002F9FDC
bool action_may_have(const CEntity& entity, const char* name, const char* tag);

}  // namespace msr::game
