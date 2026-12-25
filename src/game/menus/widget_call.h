// A widget's function called by its name, as scripts do: what it is given and what it answers. docs/menus.md,
// "Properties and calls by name".
#pragma once
#include <cstdint>
#include <string_view>
#include <variant>
#include <vector>

#include "game/math/vector2.h"

namespace msr::game {

class CDisplayObject;

// The hash of a name known when the program is built: name_hash (string_id.h).
consteval uint32_t operator""_name(const char* text, size_t length) {
    uint32_t hash = 0xFFFFFFFF;
    for (size_t i = 0; i < length; ++i) {
        hash ^= static_cast<uint8_t>(text[i]);
        for (int bit = 0; bit < 8; ++bit) hash = hash >> 1 ^ (hash & 1 ? 0xEDB88320 : 0);
    }
    return hash;
}

// A script's numbers are floats, a vector is three of them, and a widget that is gone is null. The original has the letters
// of the values, and the values as bytes in a stream (0x00228618).
using CallValue = std::variant<bool, float, const char*, CDisplayObject*>;
struct CallArguments {
    std::vector<CallValue> values;
    // Whether they are just these: a letter each, b f s o. @ 0x00302214, the letters compared
    bool are(std::string_view letters) const;
    bool yes(size_t i) const { return std::get<bool>(values[i]); }
    float number(size_t i) const { return std::get<float>(values[i]); }
    const char* text(size_t i) const { return std::get<const char*>(values[i]); }
    CDisplayObject* widget(size_t i) const { return std::get<CDisplayObject*>(values[i]); }
};

struct NoAnswer {};         // nothing is given back, which isn't the same as nil
struct WhatIsOnTop {};      // one value is promised and none given, so the script gets what lies on top of its stack
struct Box {                // a table with x0, y0, x1, y1
    Vector2 m_smallest, m_largest;
};
// A Vector2 is a table with x and y.
using CallAnswer = std::variant<NoAnswer, WhatIsOnTop, bool, int32_t, Vector2, Box, CDisplayObject*>;   // a widget is never null

}  // namespace msr::game
