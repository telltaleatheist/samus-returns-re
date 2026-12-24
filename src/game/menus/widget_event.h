// What happens to a widget: a touch, a button, the focus coming or going. docs/menus.md, "Events".
#pragma once
#include <cstdint>

namespace msr::game {

enum class EventKind : uint8_t {
    kEntered = 0,   // it is on and in the tree now
    kLeft = 1,      // it no longer is
};

// An event goes down to its widget through the parents, reaches it, and goes up again (0x0018C52C).
enum class EventPhase : uint64_t { kGoingDown = 1, kAtWidget = 2, kGoingUp = 4 };

struct WidgetEvent {
    // +0x00 not kept, 4 bytes: a counted hold on its widget
    EventKind m_kind;       // +0x04
    // +0x08 not kept, 4 bytes: the values that come with it, by name
    // +0x0C not kept, 3 bytes: whether the values are its own, whether it goes up again, whether it was stopped
    EventPhase m_phase;     // +0x10
};

}  // namespace msr::game
