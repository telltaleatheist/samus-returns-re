// For a test whose entities have no animation, but which says itself what action_has() answers: the rest of src/game/world/action_tags.cpp, so that it isn't linked.
#pragma once
#include <string>

#include "game/world/action_tags.h"

inline bool actions_start = false;                   // what start_action() answers
inline std::string started_action;                   // the last that did

const msr::game::ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::plays_action(const CEntity&, const char* name) { return started_action == name; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t, int32_t) {
    if (actions_start) started_action = name;
    return actions_start;
}
bool msr::game::has_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }
