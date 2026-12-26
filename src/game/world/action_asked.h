// An action that a movement wants, before it is started.
#pragma once
#include <cstdint>

#include "game/base/string_id.h"

namespace msr::game {

class CEntity;

// An action to start and how, as another one's tag names it. Without a name none is.
struct ActionAsked {
    static constexpr uint32_t k3dsSize = 0x14;
    StringId name;                                   // +0x00
    float seconds = -1;                              // +0x04, to pass over in; below 0: its own
    bool keeps_seconds = false;                      // +0x08
    int32_t frame = 0;                               // +0x0C
    bool only_after = false;                         // +0x10
};

// Starts it. False when it may not start. Inline of 0x001E1FF8's callers, as at 0x002BA4F8.
bool start_action(const CEntity& entity, const ActionAsked& asked);

}  // namespace msr::game
