// For a test whose entities have no animation, but which says itself what action_has() answers: the rest of src/game/world/action_tags.cpp, so that it isn't linked.
#pragma once
#include "game/world/action_tags.h"

const msr::game::ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::start_action(const CEntity&, const char*, uint32_t, int32_t) { return false; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }
