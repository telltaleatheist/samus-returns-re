// The drops in play: they fly out of who dropped them, and Samus takes them. docs/drops.md.
#pragma once
#include "game/base/string_id.h"
#include "game/math/vector3.h"
#include "game/world/drop_component.h"

namespace msr::game {

class CEntity;

struct DropAsked {
    DropKind kind;
    const CEntity* from;
    Vector3 toward;                                  // of length 1, or a little less
    float distance;
    StringId joint;                                  // of the model of who drops it; "": from its middle
    Vector3 offset;
    Vector3 raw_offset;
    float seconds;                                   // that it flies out
    bool attracted;                                  // it comes to Samus at once
    bool taken_at_once;
    bool fades;                                      // Aeion for one who can't use it
};

// Left out: all of it, so nothing is seen of a drop and nobody gets it. @ 0x00546D20, and DNA @ 0x005469C8
void fly_out(const DropAsked& asked);

// Which of the eight directions are open to what falls. Left out: that the ground shuts some, and that a side may be asked for: all are open. @ 0x002B3FB4
DropDirections open_directions(const CEntity& from, const Drops& how);

}  // namespace msr::game
