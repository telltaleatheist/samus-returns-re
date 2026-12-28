// How the menus' states show and hide their parts.
#pragma once
#include <cmath>
#include <span>

#include "crt/arm_float.h"
#include "game/math/interpolate.h"
#include "game/menus/label.h"
#include "game/menus/menu_buttons.h"
#include "game/menus/sprite.h"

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

// @ 0x004C83B4
inline void enable(bool enabled, const BigMenuButton& button) {
    if (button.m_base) button.m_base->set_enabled(enabled);
    if (button.m_label) button.m_label->set_enabled(enabled);
    if (button.m_badge) button.m_badge->set_enabled(button.m_base && button.m_base->m_own.m_enabled && button.m_badge_is_on);
}

inline void enable_all(bool enabled, std::span<const PartRef<CDisplayObject>> parts) {
    for (const PartRef<CDisplayObject>& part : parts) enable(enabled, part);
}

// One whose mark is its picture.
inline void enable_small(bool enabled, const BigMenuButton& button) {
    if (button.m_base) button.m_base->set_enabled(enabled);
    if (button.m_badge) button.m_badge->set_enabled(enabled);
}

inline void enable(bool enabled, const MenuButton& button) {
    for (CDisplayObject* const part : {button.m_base, button.m_icon, button.m_icon_b})
        if (part) part->set_enabled(enabled);
}

inline void place(CDisplayObject* part, const Vector2& at, Edge across = Edge::kOrigin, Edge down = Edge::kOrigin) {
    if (part) part->set_position(at, across, down);
}

// 1 at 0, 0 at 1, 1 at 2 and so on.
inline float back_and_forth(float t) {
    const float whole = std::floor(t);
    return crt::to_s32(whole) & 1 ? t - whole : 1.0f - t + whole;
}

// Once a change is over its time runs on below 0, and what is chosen comes and goes once a second: 1 to 0 and back.
inline float pulse(float seconds) { return back_and_forth(seconds * -2.0f); }

}  // namespace msr::game
