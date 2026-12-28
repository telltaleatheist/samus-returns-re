#include "game/menus/menu_buttons.h"

#include "crt/arm_float.h"
#include "game/base/string.h"
#include "game/math/ease.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/menu_looks.h"

namespace msr::game {

namespace {

// Its base's color and that of its text and mark.
struct ButtonLook {
    Color m_base, m_text;
};

ButtonLook mix(const ButtonLook& a, const ButtonLook& b, float t) { return {mix(a.m_base, b.m_base, t), mix(a.m_text, b.m_text, t)}; }

struct ButtonLooks {
    explicit ButtonLooks(const BigMenuButton& button) : c(button.m_colors), from{button.m_from[0], button.m_from[1]} {}

    const Color* c;
    ButtonLook from;   // as the change began
    ButtonLook off{c[1], c[6]}, fading{c[2], c[6]}, on{c[3], c[7]}, faint{c[4], c[8]}, bright{c[5], c[9]};
};

void wear(const BigMenuButton& button, const ButtonLook& look) {
    paint(button.m_base, look.m_base);
    paint(button.m_badge, look.m_text);
    paint(button.m_label, look.m_text);
}

void set_picture(const BigMenuButton& button, const char* name) {
    if (button.m_base) button.m_base->set_picture(String(name));
}

void keep_colors(BigMenuButton& button) {
    if (button.m_base) button.m_from[0] = button.m_base->m_own.m_color;
    if (button.m_badge) button.m_from[1] = button.m_badge->m_own.m_color;
    if (button.m_label) button.m_from[1] = button.m_label->m_own.m_color;
}

}  // namespace

void MenuButton::keep_colors() {
    const CDisplayObject* const parts[] = {m_base, m_icon, m_icon_b};
    for (int i = 0; i < 3; ++i)
        if (parts[i]) m_from[i] = parts[i]->m_own.m_color;
}

void MenuButton::paint(int look) {
    msr::game::paint(m_base, m_colors.m_first[look]);
    msr::game::paint(m_icon, m_colors.m_second[look]);
    if (m_icon_b) msr::game::paint(m_icon_b, m_colors.m_third[look]);
}

// `share` of the three colors in `with`, the rest of that look's.
void MenuButton::mix(int look, const Color* with, float share) {
    msr::game::paint(m_base, msr::game::mix(m_colors.m_first[look], with[0], share));
    msr::game::paint(m_icon, msr::game::mix(m_colors.m_second[look], with[1], share));
    if (m_icon_b) msr::game::paint(m_icon_b, msr::game::mix(m_colors.m_third[look], with[2], share));
}

void MenuButton::press(bool on) {
    m_is_on = on;
    m_is_pressed = true;
    m_seconds_left = on ? 0.25f : 0.2f;
    keep_colors();
    const int look = on ? 0 : 1;
    m_from[3] = m_colors.m_first[look];
    m_from[4] = m_colors.m_second[look];
    if (m_icon_b) m_from[5] = m_colors.m_third[look];
}

void MenuButton::turn_on(bool at_once) {
    if (!at_once && m_is_on) return;
    m_is_on = true;
    m_is_pressed = false;
    m_seconds_left = at_once ? -1.0f : 0.25f;
    at_once ? paint(0) : keep_colors();
}

void MenuButton::turn_off(bool at_once) {
    if (!at_once && !m_is_on) return;
    m_is_on = m_is_pressed = false;
    m_seconds_left = at_once ? -1.0f : 0.25f;
    at_once ? paint(1) : keep_colors();
}

// A pressed one goes to its third look within a tenth of a second, and from there to where it was sent.
void MenuButton::step(float seconds) {
    if (!(m_seconds_left > 0)) return;
    m_seconds_left -= seconds;
    if (!m_is_pressed) return mix(m_is_on ? 0 : 1, m_from, m_seconds_left * 4.0f);
    const float second_part = m_is_on ? 0.15f : 0.1f;
    if (crt::gt_or_nan(m_seconds_left, second_part)) return mix(2, m_from, (m_seconds_left - second_part) * 10.0f);
    const float share = m_seconds_left * (m_is_on ? 6.666666f : 10.0f);
    const Color* const to = m_from + 3;
    msr::game::paint(m_base, msr::game::mix(to[0], m_colors.m_first[2], share));
    msr::game::paint(m_icon, msr::game::mix(to[1], m_colors.m_second[2], share));
    if (m_icon_b) msr::game::paint(m_icon_b, msr::game::mix(to[2], m_colors.m_third[2], share));
}

void MenuLines::place(const CDisplayObject& around, const LinePlace& at) const {
    const float y = around.m_own.place_of_edge(Edge::kNear, Edge::kNear).y - at.above;
    msr::game::place(m_top, {at.across, y}, Edge::kMiddle, Edge::kNear);
    msr::game::place(m_bottom, {at.across, y + at.apart}, Edge::kMiddle, Edge::kNear);
}

bool MenuLines::are_placed_now() const { return !m_accepted && !crt::gt_or_nan(m_seconds, 0.125f) && m_seconds > 0; }

float MenuLines::step(const CDisplayObject* around, const LinePlace& at) const {
    constexpr float kHalf = 0.125f;
    float alpha, width;
    if (m_accepted) {
        const float share = (m_seconds + 0.05f) * 4.0f;
        alpha = interpolate(1, m_alpha, share);
        width = interpolate(at.wide, m_width, share);
    } else if (crt::gt_or_nan(m_seconds, kHalf)) {
        const float share = (m_seconds - kHalf) * 8.0f;
        alpha = interpolate(0, m_alpha, share);
        width = interpolate(at.narrow, m_width, share);
    } else if (m_seconds > 0) {
        const float share = m_seconds * 8.0f;
        alpha = interpolate(1, 0, share);
        width = interpolate(at.wide, at.narrow, share);
        if (around) place(*around, at);
    } else {
        const float share = ease(pulse(m_seconds));
        alpha = interpolate(0.65f, 1, share);
        width = interpolate(at.rest, at.wide, share);
    }
    // Both get the upper one's color and height.
    if (!m_top) return alpha;
    const Color color{m_top->m_own.m_color.r, m_top->m_own.m_color.g, m_top->m_own.m_color.b, alpha};
    const Vector2 size{width, m_top->m_own.m_size.y};
    for (CSprite* const line : {m_top, m_bottom}) {
        paint(line, color);
        if (line) line->set_size(size);
    }
    return alpha;
}

void BigMenuButtons::step_lines() const {
    if (m_chosen) m_lines.step(m_chosen->m_base, m_place);
}

void BigMenuButtons::choose(BigMenuButton& button, bool at_once, bool accepted) {
    if (at_once) {
        m_seconds = 0;
        m_accepted = false;
        m_chosen = &button;
        button.m_fading = 0;
        set_picture(button, button.m_selected_picture);
        return wear(button, ButtonLooks(button).on);
    }
    m_seconds = accepted ? 0.6f : 0.25f;
    m_accepted = accepted;
    if (m_chosen) {
        m_chosen->m_fading = 1;
        keep_colors(*m_chosen);
    }
    m_chosen = &button;
    if (!crt::gt_or_nan(button.m_fading, 0)) paint(button.m_base, button.m_colors[2]);
    set_picture(button, button.m_selected_picture);
    keep_colors(button);
    button.m_fading = 0;
}

void BigMenuButtons::turn_off(BigMenuButton& button) {
    button.m_fading = 0;
    set_picture(button, button.m_normal_picture);
    wear(button, ButtonLooks(button).off);
}

void BigMenuButtons::turn_others_off(const BigMenuButton& button) {
    for (BigMenuButton& other : m_buttons)
        if (&other != &button && other.m_base && other.m_base->m_own.m_enabled) turn_off(other);
}

void BigMenuButtons::go_to_item(BigMenuButton& item, bool at_once) {
    choose(item, at_once, true);
    if (!at_once) return;
    for (BigMenuButton& other : m_buttons)
        if (&other != &item && other.m_base && other.m_base->m_focusable) turn_off(other);
}

void BigMenuButtons::go_to_small(BigMenuButton& button, bool at_once, bool accepted, bool up) {
    choose(button, at_once, accepted);
    if (at_once) turn_others_off(button);
    else if (!accepted) play_menu_sound(up ? "gui/hud_up.wav" : "gui/hud_down.wav");   // of 0x00755588, 0x00755584
}

void BigMenuButtons::go_to(BigMenuButton& button, bool at_once, bool accepted, bool down) {
    constexpr float kHalf = 0.125f;
    if (!at_once) {
        // How the lines are now, without the curve, as in go_to_slot.
        float from, to, width_from, width_to, share;
        if (crt::gt_or_nan(m_seconds, kHalf)) from = 0, to = 1, width_from = m_place.narrow, width_to = m_place.wide, share = (m_seconds - kHalf) * 8.0f;
        else if (m_seconds > 0) from = 1, to = 0, width_from = m_place.wide, width_to = m_place.narrow, share = m_seconds * 8.0f;
        else from = 0.65f, to = 1, width_from = m_place.rest, width_to = m_place.wide, share = pulse(m_seconds);
        m_lines.m_alpha = interpolate(from, to, share);
        m_lines.m_width = interpolate(width_from, width_to, share);
        if (accepted && button.m_base) m_lines.place(*button.m_base, m_place);
    }
    choose(button, at_once, accepted);
    if (at_once) {
        m_lines.m_alpha = 1;
        m_lines.m_width = m_place.wide;
        if (button.m_base) m_lines.place(*button.m_base, m_place);
        step_lines();
        turn_others_off(button);
    } else if (!accepted) {
        play_menu_sound(down ? "gui/hud_up.wav" : "gui/hud_down.wav");   // of 0x00755A54, 0x00755A50
    }
}

void BigMenuButtons::step_area(BigMenuButton& area, float seconds) {
    if (&area != m_chosen || (m_seconds > 0 && !m_accepted)) return step(area, seconds);
    const ButtonLooks looks(area);
    if (const float before = m_seconds; before > 0) {        // the flash's second half goes twice as fast
        m_seconds -= seconds * (before > 0.5f ? 1.0f : 2.0f);
        if (before > 0.5f) return wear(area, mix(looks.bright, looks.from, (m_seconds - 0.5f) * 10.0f));
        const ButtonLook low = mix(looks.faint, looks.on, 0.8f);
        return wear(area, before > 0.4f ? mix(low, looks.bright, (m_seconds - 0.4f) * 10.0f) : mix(looks.faint, low, m_seconds * 2.5f));
    }
    m_seconds -= seconds * 2.0f;
    const float share = back_and_forth(m_seconds * -2.0f);
    wear(area, mix(looks.faint, looks.on, ease(m_accepted ? 1.0f - share : share)));
}

void BigMenuButtons::step(BigMenuButton& button, float seconds) {
    if (!m_chosen) return;
    const ButtonLooks looks(button);
    if (&button != m_chosen) {
        if (!(button.m_fading > 0)) return;
        button.m_fading -= seconds * (m_accepted ? 6.0f : 4.0f);
        const bool is_over = button.m_fading < 0;
        if (is_over) button.m_fading = 0;
        ButtonLook look = mix(looks.fading, looks.from, button.m_fading);
        if (is_over) {
            look.m_base = looks.off.m_base;
            set_picture(button, button.m_normal_picture);
        }
        return wear(button, look);
    }
    m_seconds -= seconds;
    const float left = m_seconds;
    if (!(left > 0)) {
        const float share = pulse(left);
        return wear(button, mix(looks.faint, looks.on, ease(m_accepted ? 1.0f - share : share)));
    }
    if (!m_accepted) return wear(button, mix(looks.on, looks.from, left * 4.0f));
    // Accepted, it flashes as a file does.
    if (left > 0.5f) return wear(button, mix(looks.bright, looks.from, (left - 0.5f) * 10.0f));
    const ButtonLook low = mix(looks.faint, looks.on, 0.8f);
    if (left > 0.4f) return wear(button, mix(low, looks.bright, (left - 0.4f) * 10.0f));
    wear(button, mix(looks.faint, low, left * 2.5f));
}

void BigMenuButtons::step_weapon(BigMenuButton& button, float seconds, bool stands) {
    if (!m_chosen) return;
    if (&button != m_chosen) return step(button, seconds);
    const float before = m_seconds;
    if (stands && (before <= 0 || (m_accepted && before <= 0.4f))) return;
    const ButtonLooks looks(button);
    const float left = m_seconds -= seconds;
    if (before <= 0) {
        const float share = pulse(left);
        return wear(button, mix(looks.faint, looks.on, ease(m_accepted ? 1.0f - share : share)));
    }
    if (!m_accepted) return wear(button, mix(looks.on, looks.from, left * 4.0f));
    if (before > 0.5f) return wear(button, mix(looks.bright, looks.from, (left - 0.5f) * 10.0f));
    const ButtonLook low = mix(looks.faint, looks.on, 0.8f);
    wear(button, before > 0.4f ? mix(low, looks.bright, (left - 0.4f) * 10.0f) : mix(looks.faint, low, left * 2.5f));
}

void place_top_corners(CDisplayObject* left_part, CDisplayObject* right_part, float width) {
    constexpr float kNarrow = 0.3125f, kWide = 0.625f, kDown = 0.016666f;
    float left = 0, right = 0.515625f;
    if (crt::gt_or_nan(width, kWide)) {
        left = -0.16875f;
        right = 0.684375f;
    } else if (width >= kNarrow) {
        const float share = (width - kNarrow) * 3.2f;
        left = interpolate(0, -0.16875f, share);
        right = interpolate(0.515625f, 0.684375f, share);
    }
    place(left_part, {left, kDown});
    place(right_part, {right, kDown});
}

}  // namespace msr::game
