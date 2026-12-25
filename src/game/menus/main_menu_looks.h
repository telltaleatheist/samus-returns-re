// How the main menu's states show and hide its parts.
#pragma once
#include "game/math/interpolate.h"
#include "game/menus/display_object.h"

namespace msr::game {

// FIX (A), in all of these: a part that the script didn't make is left out (docs/fixes.md, `main_menu_parts.cpp`).
template <class... Parts>
void enable(bool enabled, const Parts&... parts) {
    const auto one = [enabled](CDisplayObject* part) {
        if (part) part->set_enabled(enabled);
    };
    (one(parts.get()), ...);
}

inline void paint(CDisplayObject* part, const Color& color) {
    if (part) part->set_color(color);
}

inline void set_alpha(CDisplayObject* part, float alpha) {
    if (!part) return;
    Color color = part->m_own.m_color;
    color.a = alpha;
    part->set_color(color);
}

// From a at t = 0 to b at t = 1. @ 0x001BFD20
inline Color mix(const Color& a, const Color& b, float t) {
    return {interpolate(a.r, b.r, t), interpolate(a.g, b.g, t), interpolate(a.b, b.b, t), interpolate(a.a, b.a, t)};
}

}  // namespace msr::game
