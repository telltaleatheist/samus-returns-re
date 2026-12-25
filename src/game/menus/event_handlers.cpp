#include "game/menus/event_handlers.h"

#include <cstring>
#include <iterator>
#include <utility>

namespace msr::game {

EventKind event_called(const char* name) {
    constexpr const char* kNames[] = {
        "Enabled", "Disabled", "Selected", "Unselected", "ButtonPressed", "Left", "Right", "Up", "Down", "RSLeft", "RSRight",
        "RSUp", "RSDown", "LSLeft", "LSRight", "LSUp", "LSDown", "Activated", "Cancel", "RButton", "LButton", "RTrigger",
        "LTrigger", "X", "Y", "TouchPressed", "TouchUnpressed", "TouchOver", "TouchClick", "GetDragNDrop", "OnStartDragNDrop",
        "OnEndDragNDrop", "OnUpdateDragNDrop", "Start", "L3", "R3", "L3Hold", "KeyTriggered", "ZoomIn", "ZoomOut", "SetDefault",
        "ActivateReleased"};
    static_assert(std::size(kNames) == size_t(EventKind::kWithoutName));
    for (size_t i = 0; i < std::size(kNames); ++i)
        if (std::strcmp(name, kNames[i]) == 0) return static_cast<EventKind>(i);
    return EventKind::kNone;
}

EventHandlers::~EventHandlers() {
    if (tell_) *tell_ = true;
    while (Entry* const entry = first_) {
        first_ = entry->next;
        delete entry;
    }
}

void EventHandlers::add(EventKind kind, std::unique_ptr<EventHandler> handler, std::unique_ptr<EventCondition> condition, uint32_t phases) {
    first_ = new Entry{std::move(handler), phases, std::move(condition), kind, false, first_};
}

void EventHandlers::run(WidgetEvent& event) {
    if (event.is_over()) return;
    bool these_are_gone = false;
    bool* const outer = std::exchange(tell_, &these_are_gone);
    const EventKind kind = event.m_kind;
    for (Entry* entry = first_; entry; entry = entry->next) {
        if (entry->kind != kind || entry->gone) continue;
        if (entry->condition && !entry->condition->still_holds()) {
            entry->gone = true;
            continue;
        }
        if (entry->phases & static_cast<uint64_t>(event.m_phase)) entry->handler->handle(event);
        if (these_are_gone) {
            if (outer) *outer = true;
            return;
        }
        if (event.is_over()) break;
    }
    tell_ = outer;
    if (!outer) remove_gone();   // FIX (A): the original deletes one at once, even with an outer run() still at it
}

void EventHandlers::remove_gone() {
    for (Entry** at = &first_; *at;) {
        Entry* const entry = *at;
        if (entry->gone) {
            *at = entry->next;
            delete entry;
        } else {
            at = &entry->next;
        }
    }
}

}  // namespace msr::game
