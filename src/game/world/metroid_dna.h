// The DNA that a dead Metroid leaves. docs/alpha.md, "When it dies".
#pragma once

namespace msr::game {

class CEntity;

// It comes out of the creature: where that was made is told of its end (0x003BEF04). FIX (A): its flight to Samus and what she does with it (0x003C1614, 0x003BF27C) aren't ported, so she has it at once:
// it is counted, and the game is kept as it is then, at the start point that the level has for that. @ 0x003BEF04, 0x003BF27C
void leave_dna(const CEntity& creature);

}  // namespace msr::game
