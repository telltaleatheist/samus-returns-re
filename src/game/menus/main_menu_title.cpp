// The main menu's first two states: 11, in which it starts, and 12, the title that waits for a button.
#include <cfloat>

#include "game/base/string.h"
#include "game/math/ease.h"
#include "game/menus/label.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/menu_manager.h"
#include "game/menus/sprite.h"
#include "game/script/script_host.h"
#include "game/world/husks.h"

namespace msr::game {

namespace {

constexpr Color kBlack{0, 0, 0, 1};
constexpr float kPulseSeconds = 0.75f;    // the label's from faint to full
constexpr float kChangeSeconds = 0.5f;

// FIX (A), in all of these: a part that the script didn't make is left out (docs/fixes.md, `main_menu_parts.cpp`).
template <class... Parts>
void enable(bool enabled, const Parts&... parts) {
    const auto one = [enabled](CDisplayObject* part) {
        if (part) part->set_enabled(enabled);
    };
    (one(parts.get()), ...);
}

void paint(CDisplayObject* part, const Color& color) {
    if (part) part->set_color(color);
}

void set_alpha(CDisplayObject* part, float alpha) {
    if (!part) return;
    Color color = part->m_own.m_color;
    color.a = alpha;
    part->set_color(color);
}

}  // namespace

// @ 0x004A8F88
void CLowerScreenMenu::enter_start() {
    constexpr Color kLogo{0, 0.5f, 0.66f, 1};   // @ 0x00795DF4
    enable(false, m_top, m_bottom, m_middle);
    enable(true, m_top_fade);
    paint(m_top_fade.get(), kBlack);
    enable(m_is_program_start, m_fade);
    if (m_is_program_start) paint(m_fade.get(), kBlack);
    enable(true, m_background_logo);
    paint(m_background_logo.get(), {kLogo.r, kLogo.g, kLogo.b, m_is_program_start ? 0.0f : kLogo.a});
    enable(false, m_circle, m_intro, m_intro_text, m_text_indicator, m_intro_indicator, m_gallery);
    enable(true, m_logo, m_logo_flare, m_logo_copyright);
    enable(false, m_pop_up, m_amiibo_reader);
    clear_husk_flags();
    m_state_seconds = 0;
}

// @ 0x004AC268
void CLowerScreenMenu::step_start(float seconds) {
    m_state_seconds += seconds;
    if (crt::gt_or_nan(m_state_seconds, 0.1f)) go_to_state(12, true, false);
}

// @ 0x004C228C
void CLowerScreenMenu::enter_title() {
    enable(false, m_top, m_bottom);
    enable(true, m_middle);
    set_alpha(m_middle.get(), 0);
    enable(false, m_info);
    enable(true, m_label);
    if (CLabel* const label = m_label.get()) label->set_text(String("#GUI_MSG_PRESS_START"));   // @ 0x00707AF0
    set_alpha(m_label.get(), 1);
    enable(false, m_slot_label, m_buttons);
    for (uint32_t i = 0; i < 3; ++i)
        if (CDisplayObject* const slot = m_slots[i].m_container) slot->set_enabled(false);
    enable(true, m_circle);
    enable(false, m_slot, m_huge_middle, m_huge_bottom, m_samus_icon);
    enable(true, m_logo, m_logo_flare, m_logo_copyright);
    enable(false, m_controls);
    const bool from_start = m_state_before == 11;
    enable(from_start, m_top_fade);
    if (const CSprite* const fade = m_fade.get(); from_start && fade) {
        const Color& color = fade->m_own.m_color;
        paint(m_top_fade.get(), {color.r, color.g, color.b, 1});
    }
    m_state_seconds = kPulseSeconds;
    m_pulse_rises = false;
    script::call("msemessage.SetTextVersionEnabled", {true});
    choose_menu_music();
    show_menu_from_outside();
    animate_model("LE_Baby", StringId("relaxout"));
    m_animation_seconds = FLT_MAX;
    mFC2 = false;
    mFC4 = 0;
    mFC8 = 0;
}

// @ 0x004C105C
void CLowerScreenMenu::leave_title() {
    script::call("msemessage.SetTextVersionEnabled", {false});
    g_menus->set_focus(m_composition.get(), false);
}

// To the three files. @ 0x004C82E0
void CLowerScreenMenu::accept_title() {
    play_menu_sound("gui/hud_ok.wav");
    go_to_state(13, true, false);
}

// The label comes and goes. @ 0x004C5538
void CLowerScreenMenu::step_title(float seconds) {
    if (m_pulse_rises) {
        m_state_seconds += seconds;
        if (crt::gt_or_nan(m_state_seconds, kPulseSeconds)) {
            m_pulse_rises = false;
            m_state_seconds = kPulseSeconds - (m_state_seconds - kPulseSeconds);
        }
    } else {
        m_state_seconds -= seconds;
        if (m_state_seconds < 0) {
            m_state_seconds = -m_state_seconds;
            m_pulse_rises = true;
        }
    }
    set_alpha(m_label.get(), 0.1f + ease(m_state_seconds) * 0.9f);
}

// The title comes out of the black, or goes. At the program's start all at once; otherwise the logo goes first. @ 0x004D5990
void CLowerScreenMenu::change_title(float seconds) {
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, kChangeSeconds);
    if (is_over) m_change_seconds = kChangeSeconds;
    const float shown = m_is_leaving ? 1.0f - m_change_seconds * 2.0f : m_change_seconds * 2.0f;
    if (m_is_program_start) {
        set_alpha(m_fade.get(), 1.0f - shown);
        set_alpha(m_circle.get(), shown);
        set_alpha(m_middle.get(), shown);
    } else {
        const bool second_half = crt::ge_or_nan(shown, 0.5f);
        const float late = second_half ? (shown - 0.5f) * 2.0f : 0.0f;
        set_alpha(m_background_logo.get(), 1.0f - (second_half ? 1.0f : shown * 2.0f));
        set_alpha(m_circle.get(), late);
        set_alpha(m_middle.get(), late);
    }
    set_alpha(m_top_fade.get(), 1.0f - shown);
    if (!is_over) return;
    m_is_program_start = false;
    end_change();
}

}  // namespace msr::game
