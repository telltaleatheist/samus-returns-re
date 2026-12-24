// A number going from one value to another over time, straight or along a curve. Slow motion is one.
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/base/string_id.h"

namespace msr::game {

// @ 0x0013C23C. A curve is a text of letters, each a step on the value the one before left; docs/game-object.md, "Easing".
// `r` and `R` take a random number.
float follow_curve(float t, const char* letters);

struct Easing {
    static constexpr uint32_t k3dsSize = 0x2C;

    void start(float from, float to, float seconds, const StringId& curve);   // @ 0x00151908
    float step(float seconds);                                                // @ 0x00128654

    float m_from = 0.0f;        // +0x00
    float m_to = 0.0f;          // +0x04
    float m_length = 0.0f;      // +0x08, in seconds
    float m_difference = 0.0f;  // +0x0C
    float m_time = 0.0f;        // +0x10
    String m_curve{""};         // +0x14, none: straight
    float m_last = 0.0f;        // +0x28, what it stays at once the time is up
};

}  // namespace msr::game
