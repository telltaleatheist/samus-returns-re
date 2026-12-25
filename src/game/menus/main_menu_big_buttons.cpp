// The main menu's four large buttons, which most of its later screens use. docs/menus.md, "The large buttons".
#include "crt/arm_float.h"
#include "game/base/string.h"
#include "game/math/ease.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/main_menu_looks.h"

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

void CLowerScreenMenu::choose_big_button(BigMenuButton& button, bool at_once, bool accepted) {
    if (at_once) {
        m_state_seconds = 0;
        m_state_flag = false;
        m_chosen_big_button = &button;
        button.m_fading = 0;
        set_picture(button, button.m_selected_picture);
        return wear(button, ButtonLooks(button).on);
    }
    m_state_seconds = accepted ? 0.6f : 0.25f;
    m_state_flag = accepted;
    if (m_chosen_big_button) {
        m_chosen_big_button->m_fading = 1;
        keep_colors(*m_chosen_big_button);
    }
    m_chosen_big_button = &button;
    if (!crt::gt_or_nan(button.m_fading, 0)) paint(button.m_base, button.m_colors[2]);
    set_picture(button, button.m_selected_picture);
    keep_colors(button);
    button.m_fading = 0;
}

void CLowerScreenMenu::go_to_big_button(BigMenuButton& button, bool at_once, bool accepted, bool down) {
    constexpr float kHalf = 0.125f;
    bool is_narrow = false;
    switch (m_state) {
        case 14: case 18: case 22: case 38: case 40: case 41: case 42: case 44: case 46: is_narrow = true; break;
        default: break;
    }
    const float narrow = is_narrow ? 0.75f : 0.9f, rest = is_narrow ? 0.8f : 0.95f, wide = is_narrow ? 0.85f : 1.0f;
    const Vector2 lines_at{is_narrow ? 0.049999997f : 0.0f, -0.025f};
    if (!at_once) {
        // How the lines are now, without the curve, as in go_to_slot.
        float from, to, width_from, width_to, share;
        if (crt::gt_or_nan(m_state_seconds, kHalf)) from = 0, to = 1, width_from = narrow, width_to = wide, share = (m_state_seconds - kHalf) * 8.0f;
        else if (m_state_seconds > 0) from = 1, to = 0, width_from = wide, width_to = narrow, share = m_state_seconds * 8.0f;
        else from = 0.65f, to = 1, width_from = rest, width_to = wide, share = pulse(m_state_seconds);
        m_lines_alpha = interpolate(from, to, share);
        m_lines_width = interpolate(width_from, width_to, share);
        if (accepted && button.m_base) place_lines(*button.m_base, lines_at, 0.147f, false);
    }
    choose_big_button(button, at_once, accepted);
    if (at_once) {
        m_lines_alpha = 1;
        m_lines_width = wide;
        if (button.m_base) place_lines(*button.m_base, lines_at, 0.147f, false);
        step_lines(true, true, nullptr);
        for (BigMenuButton& other : m_big_buttons) {
            if (&other == &button || !other.m_base || !other.m_base->m_own.m_enabled) continue;
            other.m_fading = 0;
            set_picture(other, other.m_normal_picture);
            wear(other, ButtonLooks(other).off);
        }
    } else if (!accepted) {
        play_menu_sound(down ? "gui/hud_up.wav" : "gui/hud_down.wav");   // of 0x00755A54, 0x00755A50
    }
}

void CLowerScreenMenu::step_big_button(BigMenuButton& button, float seconds) {
    if (!m_chosen_big_button) return;
    const ButtonLooks looks(button);
    if (&button != m_chosen_big_button) {
        if (!(button.m_fading > 0)) return;
        button.m_fading -= seconds * (m_state_flag ? 6.0f : 4.0f);
        const bool is_over = button.m_fading < 0;
        if (is_over) button.m_fading = 0;
        ButtonLook look = mix(looks.fading, looks.from, button.m_fading);
        if (is_over) {
            look.m_base = looks.off.m_base;
            set_picture(button, button.m_normal_picture);
        }
        return wear(button, look);
    }
    m_state_seconds -= seconds;
    const float left = m_state_seconds;
    if (!(left > 0)) {
        const float share = pulse(left);
        return wear(button, mix(looks.faint, looks.on, ease(m_state_flag ? 1.0f - share : share)));
    }
    if (!m_state_flag) return wear(button, mix(looks.on, looks.from, left * 4.0f));
    // Accepted, it flashes as a file does.
    if (left > 0.5f) return wear(button, mix(looks.bright, looks.from, (left - 0.5f) * 10.0f));
    const ButtonLook low = mix(looks.faint, looks.on, 0.8f);
    if (left > 0.4f) return wear(button, mix(low, looks.bright, (left - 0.4f) * 10.0f));
    wear(button, mix(looks.faint, low, left * 2.5f));
}

// A screen with one large button. @ 0x004DD144
void CLowerScreenMenu::step_big_button_screen(float seconds) {
    step_big_button(m_big_buttons[0], seconds);
    for (MenuButton* const button : {&m_back, &m_accept, &m_copy, &m_erase}) button->step(seconds);
    step_lines(true, true, nullptr);
}

}  // namespace msr::game
