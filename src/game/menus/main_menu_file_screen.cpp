// The main menu's state 13: the screen with the three files. docs/menus.md, "The file screen".
#include <cfloat>
#include <cmath>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/string.h"
#include "game/math/ease.h"
#include "game/math/interpolate.h"
#include "game/menus/label.h"
#include "game/menus/main_menu.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/main_menu_looks.h"
#include "game/menus/menu_manager.h"
#include "game/menus/sprite.h"

namespace msr::game {

namespace {

constexpr float kChangeSeconds = 0.25f;
constexpr float kSlotAcross = 0.109375f;
constexpr float kSlotDown[3] = {-0.004166f, 0.245833f, 0.495833f};

// What a file's button wears: its base, its numbers and texts, and the two marks of a completed game.
struct SlotLook {
    Color m_base, m_text, m_federation, m_weave;
};

SlotLook mix(const SlotLook& a, const SlotLook& b, float t) {
    return {mix(a.m_base, b.m_base, t), mix(a.m_text, b.m_text, t), mix(a.m_federation, b.m_federation, t), mix(a.m_weave, b.m_weave, t)};
}

constexpr Color gray(float shade) { return {shade, shade, shade, 1}; }

struct SlotLooks {
    explicit SlotLooks(const FileSlot& slot) : c(slot.m_colors), from{slot.m_from[0], slot.m_from[1], slot.m_from[2], slot.m_from[3]} {}

    const Color* c;
    SlotLook from;                                                              // as the change began
    SlotLook off{c[1], c[7], gray(0.5f), {0.29f, 0.4f, 0.51f, 1}};              // @ 0x00795C14, 0x00795C54
    SlotLook on{c[3], c[8], gray(1.15f), {0.7f, 0.85f, 1, 1}};                  // @ 0x00795C24, 0x00795C64
    SlotLook faint{c[4], c[9], gray(0.85f), {0.4f, 0.7f, 1, 1}};                // @ 0x00795C34, 0x00795C74
    SlotLook bright{c[5], c[10], gray(1.5f), {1, 1, 1, 1}};                     // @ 0x00795C44, 0x00795C84
};

// The pictures of the tanks have the text's shade without its color. In 0x004B277C and 0x004AA7FC
void wear(const FileSlot& slot, const SlotLook& look) {
    const Color& text = look.m_text;
    const float shade = crt::canonical((text.r + text.g + text.b) * 0.333333f);
    const Color tank{shade, shade, shade, text.a};
    paint(slot.m_background, look.m_base);
    paint(slot.m_number.get(), text);
    paint(slot.m_energy.get(), text);
    for (const PartRef<CSprite>& part : slot.m_tanks) paint(part.get(), tank);
    for (const PartRef<CSprite>* const part : {&slot.m_reserve_energy, &slot.m_reserve_special, &slot.m_reserve_missiles}) paint(part->get(), tank);
    paint(slot.m_icon.get(), text);
    for (const PartRef<CLabel>* const part : {&slot.m_metroids, &slot.m_difficulty, &slot.m_completion, &slot.m_time, &slot.m_new_game})
        paint(part->get(), text);
    paint(slot.m_federation.get(), look.m_federation);
    paint(slot.m_weave.get(), look.m_weave);
}

void set_picture(const FileSlot& slot, const char* name) {
    if (slot.m_background) slot.m_background->set_picture(String(name));
}

// What its look goes on from.
void keep_colors(FileSlot& slot) {
    const CDisplayObject* const parts[] = {slot.m_background, slot.m_number.get(), slot.m_federation.get(), slot.m_weave.get()};
    for (int i = 0; i < 4; ++i)
        if (parts[i]) slot.m_from[i] = parts[i]->m_own.m_color;
}

// At once. @ 0x004B277C
void wear_at_once(FileSlot& slot, bool chosen) {
    slot.m_fading = 0;
    set_picture(slot, chosen ? slot.m_selected_picture : slot.m_normal_picture);
    const SlotLooks looks(slot);
    wear(slot, chosen ? looks.on : looks.off);
}

// @ 0x004C83B4
void enable(bool enabled, const BigMenuButton& button) {
    if (button.m_base) button.m_base->set_enabled(enabled);
    if (button.m_label) button.m_label->set_enabled(enabled);
    if (button.m_badge) button.m_badge->set_enabled(button.m_base && button.m_base->m_own.m_enabled && button.m_badge_is_on);
}

void enable(bool enabled, const MenuButton& button) {
    for (CDisplayObject* const part : {button.m_base, button.m_icon, button.m_icon_b})
        if (part) part->set_enabled(enabled);
}

void place(CDisplayObject* part, const Vector2& at, Edge across = Edge::kOrigin, Edge down = Edge::kOrigin) {
    if (part) part->set_position(at, across, down);
}

void place_slot(const FileSlot& slot, uint32_t number, float across) { place(slot.m_container, {across, kSlotDown[number]}, Edge::kNear, Edge::kNear); }

// Once a change is over its time runs on below 0, and what is chosen comes and goes once a second: 1 to 0 and back.
float pulse(float seconds) {
    const float t = seconds * -2.0f, whole = std::floor(t);
    return crt::to_s32(whole) & 1 ? t - whole : 1.0f - t + whole;
}

}  // namespace

// The upper screen's two corners make room for a wide title.
void CLowerScreenMenu::place_top_corners(float width) {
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
    place(m_top_left.get(), {left, kDown});
    place(m_top_right.get(), {right, kDown});
}

void CLowerScreenMenu::choose_slot(FileSlot& slot) {
    m_state_seconds = 0;
    m_state_flag = false;
    m_chosen_slot = &slot;
    wear_at_once(slot, true);
    m_lines_alpha = 1;
    m_lines_width = 1.05f;
    if (slot.m_container) place_lines(*slot.m_container, {0, -0.020833f}, 0.229166f, true);
    step_lines(false, true, nullptr);
    for (FileSlot& other : m_slots)
        if (other.m_container && other.m_container->m_own.m_enabled && &other != m_chosen_slot) wear_at_once(other, false);
}

void CLowerScreenMenu::go_to_slot(FileSlot& slot, bool accepted, bool down) {
    constexpr float kHalf = 0.125f;
    // How the lines are now, as step_lines has them, but without the curve: they jump a little.
    float from, to, width_from, width_to, share;
    if (crt::gt_or_nan(m_state_seconds, kHalf)) from = 0, to = 1, width_from = 0.95f, width_to = 1.05f, share = (m_state_seconds - kHalf) * 8.0f;
    else if (m_state_seconds > 0) from = 1, to = 0, width_from = 1.05f, width_to = 0.95f, share = m_state_seconds * 8.0f;
    else from = 0.65f, to = 1, width_from = 1, width_to = 1.05f, share = pulse(m_state_seconds);
    m_lines_alpha = interpolate(from, to, share);
    m_lines_width = interpolate(width_from, width_to, share);
    if (accepted && slot.m_container) place_lines(*slot.m_container, {0, -0.020833f}, 0.229166f, true);
    m_state_seconds = accepted ? 0.6f : 0.25f;
    m_state_flag = accepted;
    if (m_chosen_slot) {
        m_chosen_slot->m_fading = 1;
        keep_colors(*m_chosen_slot);
    }
    m_chosen_slot = &slot;
    if (!crt::gt_or_nan(slot.m_fading, 0)) paint(slot.m_background, slot.m_colors[2]);
    set_picture(slot, slot.m_selected_picture);
    keep_colors(slot);
    slot.m_fading = 0;
    if (!accepted) play_menu_sound(down ? "gui/hud_up.wav" : "gui/hud_down.wav");   // of 0x00755A54, 0x00755A50
}

// Back to the title. @ 0x004C86B0
void CLowerScreenMenu::leave_files_for_title() {
    m_back.press(false);
    play_menu_sound("gui/hud_back.wav");   // of 0x00755A38
    go_to_state(12, false, false);
}

// @ 0x004CB9E0
void CLowerScreenMenu::accept_file() {
    m_accept.press(false);
    touch_slot(nullptr);
}

// The lines above and below the chosen file or large button, and Samus's picture beside the file. After another was chosen they
// first go from the old one, then come at the new one.
void CLowerScreenMenu::step_lines(bool around_big_button, bool with_icon, const FileSlot* slot) {
    constexpr float kHalf = 0.125f;
    struct Lines {
        float narrow, rest, wide, across, above, apart;   // three widths, and where: its middle, over the top, one from the other
    } at{0.95f, 1, 1.05f, 0, 0.020833f, 0.229166f};
    if (!slot) slot = m_chosen_slot;
    const CDisplayObject* around = nullptr;
    if (around_big_button) {
        if (!m_chosen_big_button) return;
        around = m_chosen_big_button->m_base;
        with_icon = false;
        switch (m_state) {   // where the buttons are narrower
            case 14: case 18: case 22: case 38: case 40: case 41: case 42: case 44: case 46: at = {0.75f, 0.8f, 0.85f, 0.049999997f, 0.025f, 0.147f}; break;
            default: at = {0.9f, 0.95f, 1, 0, 0.025f, 0.147f};
        }
    } else {
        if (!slot) return;
        around = slot->m_container;
    }
    float alpha, width;
    if (m_state_flag) {
        const float share = (m_state_seconds + 0.05f) * 4.0f;
        alpha = interpolate(1, m_lines_alpha, share);
        width = interpolate(at.wide, m_lines_width, share);
    } else if (crt::gt_or_nan(m_state_seconds, kHalf)) {
        const float share = (m_state_seconds - kHalf) * 8.0f;
        alpha = interpolate(0, m_lines_alpha, share);
        width = interpolate(at.narrow, m_lines_width, share);
    } else if (m_state_seconds > 0) {
        const float share = m_state_seconds * 8.0f;
        alpha = interpolate(1, 0, share);
        width = interpolate(at.wide, at.narrow, share);
        if (around) place_lines(*around, {at.across, -at.above}, at.apart, with_icon);
    } else {
        const float share = ease(pulse(m_state_seconds));
        alpha = interpolate(0.65f, 1, share);
        width = interpolate(at.rest, at.wide, share);
    }
    // Both get the upper one's color and height.
    if (const CSprite* const top = m_highlight_top.get()) {
        const Color color{top->m_own.m_color.r, top->m_own.m_color.g, top->m_own.m_color.b, alpha};
        const Vector2 size{width, top->m_own.m_size.y};
        for (CSprite* const line : {m_highlight_top.get(), m_highlight_bottom.get()}) {
            paint(line, color);
            if (line) line->set_size(size);
        }
    }
    if (with_icon) set_alpha(m_samus_icon.get(), 0.333f + alpha * 0.666f);
}

// Inline in 0x004B24CC and 0x004DA958
void CLowerScreenMenu::place_lines(const CDisplayObject& around, const Vector2& from_top, float apart, bool with_icon) {
    const float down = around.m_own.place_of_edge(Edge::kNear, Edge::kNear).y, top = down + from_top.y;
    if (with_icon) place(m_samus_icon.get(), {0.00625f, down + 0.066666f});
    place(m_highlight_top.get(), {from_top.x, top}, Edge::kMiddle, Edge::kNear);
    place(m_highlight_bottom.get(), {from_top.x, top + apart}, Edge::kMiddle, Edge::kNear);
}

void CLowerScreenMenu::step_slot(FileSlot& slot, float seconds) {
    if (!m_chosen_slot) return;
    const SlotLooks looks(slot);
    if (&slot != m_chosen_slot) {
        if (!(slot.m_fading > 0)) return;
        slot.m_fading -= seconds * (m_state_flag ? 6.0f : 4.0f);
        const bool is_over = slot.m_fading < 0;
        if (is_over) slot.m_fading = 0;
        SlotLook begun = looks.off;
        begun.m_base = slot.m_colors[2];
        SlotLook look = mix(begun, looks.from, slot.m_fading);
        if (is_over) {
            look.m_base = looks.off.m_base;
            set_picture(slot, slot.m_normal_picture);
        }
        return wear(slot, look);
    }
    m_state_seconds -= seconds;
    const float left = m_state_seconds;
    if (!(left > 0)) {
        const float share = pulse(left);
        return wear(slot, mix(looks.faint, looks.on, ease(m_state_flag ? 1.0f - share : share)));
    }
    if (!m_state_flag) return wear(slot, mix(looks.on, looks.from, left * 4.0f));
    // Accepted, it flashes: to the brightest, down to near the faintest, and on to that.
    if (left > 0.5f) return wear(slot, mix(looks.bright, looks.from, (left - 0.5f) * 10.0f));
    SlotLook low = looks.on;   // the two marks go all the way
    low.m_base = mix(looks.faint.m_base, looks.on.m_base, 0.8f);
    low.m_text = mix(looks.faint.m_text, looks.on.m_text, 0.8f);
    if (left > 0.4f) {
        const float share = (left - 0.4f) * 10.0f;
        return wear(slot, {mix(low.m_base, looks.bright.m_base, share), mix(low.m_text, looks.bright.m_text, share),
                           mix(looks.faint.m_federation, looks.on.m_federation, share), mix(looks.faint.m_weave, looks.on.m_weave, share)});
    }
    wear(slot, mix(looks.faint, low, left * 2.5f));
}

// The original writes the enabling and the slots out one by one. @ 0x004C29EC
void CLowerScreenMenu::enter_file_screen() {
    enable(true, m_top, m_top_info, m_top_title);
    enable(false, m_help_left);
    enable(false, m_help_right);
    enable(false, m_top_ornament_left, m_top_ornament_right, m_amiibo_title);
    enable(true, m_bottom);
    enable(true, m_back);
    enable(true, m_accept);
    enable(false, m_button_ornament, m_info_big);
    enable(true, m_copy);
    enable(true, m_erase);
    enable(true, m_bottom_ornament_left, m_bottom_ornament_right);
    enable(false, m_description_ornaments[0], m_description_ornaments[1]);
    enable(false, m_up);
    enable(false, m_down);
    enable(true, m_middle);
    enable(false, m_label, m_slot_label);
    enable(true, m_buttons);
    set_alpha(m_buttons.get(), 0);
    for (const BigMenuButton& button : m_big_buttons) enable(false, button);
    enable(true, m_highlight_top, m_highlight_bottom, m_circle);
    enable(false, m_slot, m_huge_middle, m_huge_bottom, m_fade);
    enable(true, m_samus_icon);
    m_back.turn_off(true);
    m_accept.turn_off(true);
    g_menus->set_focus(m_composition.get(), false);
    if (m_state_before == 12) {
        place(m_top.get(), {0, -0.125f});
        if (CLabel* const title = m_top_title.get()) {
            title->set_text(String("#GUI_SAMUS_DATA_TITLE"));   // of 0x00707B3C
            title->show_now(false);
            place_top_corners(title->first_page_size().x);
        }
        place(m_bottom.get(), {0, 1});
        set_alpha(m_middle.get(), 0);
        place(m_middle.get(), {0.09375f, 0.125f});
        for (const FileSlot& slot : m_slots)
            if (slot.m_container) slot.m_container->set_enabled(true);
        enable(false, m_logo, m_logo_flare, m_logo_copyright);
        m_copy.turn_on(true);
        m_erase.turn_on(true);
        choose_slot(m_slots[0]);
    } else {
        for (FileSlot& slot : m_slots) {
            if (slot.m_container) slot.m_container->set_enabled(true);
            if (&slot == m_chosen_slot) choose_slot(slot);
            else set_alpha(slot.m_container, m_state_before == 37 ? 1.0f : 0.0f);
        }
        choose_menu_music(true, false);
        show_menu_from_outside();
        if (m_state_before == 22) {
            m_copy.turn_on(true);
            m_erase.turn_on(true);
        }
    }
    m_animation_seconds = FLT_MAX;
}

// @ 0x004C112C
void CLowerScreenMenu::leave_file_screen() {
    place(m_middle.get(), {0, 0.125f});
    for (uint32_t i = 0; i < 3; ++i) place_slot(m_slots[i], i, kSlotAcross);
    if (m_next_state != 12) paint(m_samus_icon.get(), {1, 1, 1, 1});
    g_menus->set_focus(m_composition.get(), false);
    animate_model("LE_Baby", StringId("enter"));   // of 0x00755A98, 0x00755AA8
    m_animation_seconds = (16.0f + float(uint32_t(crt::random()) & 0x7FFF) * 0x1.0002p-15f * 4.0f) * 0.5f;
}

// @ 0x004C5B38
void CLowerScreenMenu::step_file_screen(float seconds) {
    for (FileSlot& slot : m_slots) step_slot(slot, seconds);
    for (MenuButton* const button : {&m_back, &m_accept, &m_copy, &m_erase}) button->step(seconds);
    step_lines(false, true, nullptr);
}

// The files that aren't chosen come from the left, or go there. Inline in 0x004D6730 and 0x004D3AEC
void CLowerScreenMenu::show_other_slots(float shown) {
    for (uint32_t i = 0; i < 3; ++i) {
        const FileSlot& slot = m_slots[i];
        if (&slot == m_chosen_slot) continue;
        set_alpha(slot.m_container, shown);
        place_slot(slot, i, interpolate(0.015625f, kSlotAcross, shown));
    }
}

// The screen comes from the title or goes back to it: the bars from above and below, the files from the right. From the states 22
// and 38 only the other files come. @ 0x004D6730
void CLowerScreenMenu::change_file_screen_and_title(float seconds) {
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, kChangeSeconds);
    if (is_over) m_change_seconds = kChangeSeconds;
    const float shown = m_is_leaving ? 1.0f - m_change_seconds * 4.0f : m_change_seconds * 4.0f;
    if (m_is_leaving) step_file_screen(seconds);
    const bool from_a_file = !m_is_leaving && (m_state_before == 22 || m_state_before == 38);
    if (from_a_file) {
        show_other_slots(shown);
    } else {
        place(m_top.get(), {0, interpolate(-0.125f, 0, shown)});
        set_alpha(m_top.get(), shown);
        place(m_bottom.get(), {0, interpolate(1, 0.875f, shown)});
        set_alpha(m_bottom.get(), shown);
        set_alpha(m_middle.get(), shown);
        place(m_middle.get(), {interpolate(0.09375f, 0, shown), 0.125f});
    }
    set_alpha(m_buttons.get(), shown);
    if (from_a_file || (!m_is_leaving && m_state_before == 37)) {
        enable(true, m_top_fade);
        set_alpha(m_top_fade.get(), 1.0f - shown);
    }
    if (!is_over) return;
    if (!m_is_leaving) enable(false, m_top_fade);
    end_change();
}

// The screen goes for what can be done with a file, or comes back from it: the chosen file stays. @ 0x004D3AEC
void CLowerScreenMenu::change_file_screen(float seconds) {
    m_change_seconds += seconds;
    const bool is_over = crt::ge_or_nan(m_change_seconds, kChangeSeconds);
    if (is_over) m_change_seconds = kChangeSeconds;
    const float shown = m_is_leaving ? 1.0f - m_change_seconds * 4.0f : m_change_seconds * 4.0f;
    step_file_screen(seconds);
    show_other_slots(shown);
    set_alpha(m_buttons.get(), shown);
    if (!m_is_leaving && (m_state_before == 14 || m_state_before == 18)) {
        enable(true, m_top_fade);
        set_alpha(m_top_fade.get(), 1.0f - shown);
    }
    if (is_over) end_change();
}

}  // namespace msr::game
