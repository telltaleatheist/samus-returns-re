// A value that a widget follows: read from somewhere every so often, and handed to one of the widget's properties or to a
// script. No script of the game makes one. docs/menus.md, "Bindings".
#pragma once
#include <cstdint>

#include "game/base/string.h"

namespace msr::game {

class Binding;

// The value as its source left it, whose form only sources and targets know.
struct BoundValue {
    static constexpr uint32_t k3dsSize = 4;
    uint32_t m_first;                          // +0x00
};

// Where the value comes from: a component's messages (0x004EFE04) or a blackboard (0x004F3A90). Neither is ported.
class BindingSource {
 public:
    static constexpr uint32_t k3dsSize = 0xC;
    virtual ~BindingSource() = default;        // +0x00, +0x04
    virtual void set_up(Binding&) = 0;         // +0x08; the original also gives it the script's table
    virtual bool read() = 0;                   // +0x0C: whether there is a value to hand on
    // +0x04 not kept, 4 bytes: nothing here reads it
    BoundValue m_value{};                      // +0x08
};

// Where it goes: a widget's property (0x004F5D3C) or a function of a script (0x004F4178). Neither is ported.
class BindingTarget {
 public:
    static constexpr uint32_t k3dsSize = 4;
    virtual ~BindingTarget() = default;        // +0x00, +0x04
    virtual void set_up(Binding&) = 0;         // +0x08
    virtual void write(const BoundValue& value) = 0;   // +0x0C
};

class Binding {
 public:
    static constexpr uint32_t k3dsSize = 0x2C;
    Binding() = default;                       // inline at 0x0044C1F0
    ~Binding();                                // @ 0x0013AD48, with its name's after it
    Binding(const Binding&) = delete;
    Binding& operator=(const Binding&) = delete;

    // Hands the value on once more than its period has gone by. Says whether it did. A period below 0: never by itself.
    bool step(float seconds);                  // @ 0x0013AD90
    bool hand_on();                            // @ 0x00506A00, now

    String m_name;                             // +0x00
    bool m_on = true;                          // +0x14
    // +0x18 not kept, 4 bytes: the value's type, for the sources and the targets
    BindingSource* m_source = nullptr;         // +0x1C, its own
    BindingTarget* m_target = nullptr;         // +0x20, its own
    float m_period = 0;                        // +0x24
    float m_waited = 0;                        // +0x28
};

struct BindingNode {
    static constexpr uint32_t k3dsSize = 8;
    Binding* m_binding;                        // +0x00
    BindingNode* m_next;                       // +0x04
};

// The bindings, first to last, each its own.
class BindingList {
 public:
    static constexpr uint32_t k3dsSize = 0x18;
    BindingList() = default;
    // As the menus' manager, it leaves them behind.
    ~BindingList() = default;
    BindingList(const BindingList&) = delete;
    BindingList& operator=(const BindingList&) = delete;

    void step(float seconds);                  // inline at 0x00126F9C
    // For the scripts, which name one by its name. Nothing happens without one of that name.
    void hand_on(const String& name);          // @ 0x0044B3C8
    void remove(const String& name);           // @ 0x0044C2C0
    void clear();                              // @ 0x0044A1AC

    // +0x00 not kept, 4 bytes: its vtable
    uint32_t m_count = 0;                      // +0x04
    BindingNode* m_first = nullptr;            // +0x08
    BindingNode* m_last = nullptr;             // +0x0C
    // +0x10 not kept, 4 bytes, the allocator: ours uses new
    // +0x14 not kept, 1 byte: the tag its memory is counted under
};

}  // namespace msr::game
