// Something that runs on a widget for a while: a fade, a move, a blink. docs/menus.md, "Effects".
#pragma once
#include <cstdint>

#include "game/base/string_id.h"

namespace msr::game {

class Effect {
 public:
    static constexpr uint32_t k3dsSize = 4;
    virtual ~Effect() = default;                 // +0x00, +0x04
    virtual const StringId& name() const = 0;    // +0x08
    virtual void step(float seconds) = 0;        // +0x0C
    virtual bool is_over() const = 0;            // +0x10; it stays with its widget, to be started again
};

}  // namespace msr::game
