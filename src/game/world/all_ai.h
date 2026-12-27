// The switch for all creatures' AIs: while someone is held, none of the others acts.
#pragma once
#include <initializer_list>

#include "game/base/string_id.h"

namespace msr::game {

// Every creature stops acting, but those of these names and one whose model is out of play. @ 0x0026CE84
void turn_ai_off(std::initializer_list<StringId> but);
// Every one acts again, but one whose model is out of play; and those without a turn choose. @ 0x0026CDA8
void turn_ai_on();

}  // namespace msr::game
