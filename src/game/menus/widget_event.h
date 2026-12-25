// What happens to a widget: a touch, a button, the focus coming or going. docs/menus.md, "Events".
#pragma once
#include <cstdint>

#include "game/base/named_values.h"
#include "game/reflection/class.h"

namespace msr::game {

// By the names that scripts use, but for the last (the texts at 0x00762930).
enum class EventKind : uint8_t {
    kEntered,       // "Enabled": it is on and in the tree now
    kLeft,          // "Disabled": it no longer is
    kSelected, kUnselected, kButtonPressed,
    kGoLeft, kGoRight, kGoUp, kGoDown,                                   // "Left" and so on
    kRightStickLeft, kRightStickRight, kRightStickUp, kRightStickDown,   // "RSLeft"
    kLeftStickLeft, kLeftStickRight, kLeftStickUp, kLeftStickDown,       // "LSLeft"
    kActivated, kCancel, kRButton, kLButton, kRTrigger, kLTrigger, kX, kY,
    kTouchPressed, kTouchUnpressed, kTouchOver, kTouchClick,
    kGetDragged, kStartDragged, kEndDragged, kUpdateDragged,             // "GetDragNDrop", "OnStartDragNDrop"
    kStartButton, kL3, kR3, kL3Hold, kKeyTriggered, kZoomIn, kZoomOut, kSetDefault, kActivateReleased,
    kWithoutName,   // its name is empty, and isn't found
    kNone,
};
EventKind event_called(const char* name);   // kNone when there is none of that name. @ 0x0050058C

// An event goes down to its widget through the parents, reaches it, and goes up again (0x0018C52C).
enum class EventPhase : uint64_t { kGoingDown = 1, kAtWidget = 2, kGoingUp = 4 };

struct WidgetEvent {
    static constexpr uint32_t k3dsSize = 0x18;
    ObjectRef m_widget;     // +0x00, whose event it is; its parents get it too
    EventKind m_kind;       // +0x04
    NamedValues* m_values = nullptr;   // +0x08, what comes with it, by name; the sender's. Null for most events
    // +0x0C not kept, 2 bytes: whether the values are its own, whether it goes up again
    bool m_stopped = false; // +0x0E, nobody else gets it
    EventPhase m_phase = EventPhase::kAtWidget;   // +0x10

    bool is_over() const { return m_stopped || !m_widget.get(); }
};

}  // namespace msr::game
