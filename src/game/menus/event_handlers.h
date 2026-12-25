// What a widget's owner wants called for its events. docs/menus.md, "Events".
#pragma once
#include <cstdint>
#include <memory>

#include "game/menus/widget_event.h"

namespace msr::game {

class EventHandler {
 public:
    static constexpr uint32_t k3dsSize = 4;           // its vtable alone
    virtual ~EventHandler() = default;                // +0x00, +0x04
    virtual void handle(WidgetEvent& event) = 0;      // +0x08
};

class EventCondition {
 public:
    virtual ~EventCondition() = default;              // +0x00, +0x04
    virtual bool still_holds() = 0;                   // +0x08
};

// The original has a table with a list for each kind. Ours is one list: nothing but the end of a widget goes through the
// whole table (0x004A8B98), and within a kind the order is the same, the newest first.
class EventHandlers {
 public:
    EventHandlers() = default;                        // @ 0x001500B4
    ~EventHandlers();                                 // @ 0x004A8E94
    EventHandlers(const EventHandlers&) = delete;
    EventHandlers& operator=(const EventHandlers&) = delete;

    // phases: which of EventPhase it is called in. With a condition it goes when that no longer holds. @ 0x001CA378
    void add(EventKind kind, std::unique_ptr<EventHandler> handler, std::unique_ptr<EventCondition> condition, uint32_t phases);
    // Calls those of the event's kind until one stops it or its widget is gone. One added meanwhile isn't called.
    // @ 0x004A8D04
    void run(WidgetEvent& event);

    // Shows each with its kind and phases, the newest first.
    template <class Look>
    void look(Look&& at) const {
        for (const Entry* entry = first_; entry; entry = entry->next)
            if (!entry->gone) at(entry->kind, entry->phases, *entry->handler, entry->condition.get());
    }

 private:
    // The original's has the first three, 0xC bytes; its kind is the list's.
    struct Entry {
        std::unique_ptr<EventHandler> handler;
        uint32_t phases;
        std::unique_ptr<EventCondition> condition;
        EventKind kind;
        bool gone;
        Entry* next;
    };
    void remove_gone();

    Entry* first_ = nullptr;
    bool* tell_ = nullptr;   // while run() is at work: set when these handlers go away in it
};

}  // namespace msr::game
