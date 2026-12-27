// The main menu's four large buttons, which most of its later screens use. docs/menus.md, "The large buttons".
#include "game/menus/main_menu.h"

namespace msr::game {

bool CLowerScreenMenu::has_narrow_buttons() const {
    switch (m_state) {
        case 14: case 18: case 22: case 38: case 40: case 41: case 42: case 44: case 46: return true;
        default: return false;
    }
}

BigMenuButtons CLowerScreenMenu::big_buttons() {
    return {m_big_buttons, m_chosen_big_button, m_state_seconds, m_state_flag, lines(), has_narrow_buttons() ? kNarrowButtonLines : kWideButtonLines};
}

void CLowerScreenMenu::go_to_big_button(BigMenuButton& button, bool at_once, bool accepted, bool down) { big_buttons().go_to(button, at_once, accepted, down); }
void CLowerScreenMenu::step_big_button(BigMenuButton& button, float seconds) { big_buttons().step(button, seconds); }

// A screen with one large button, two or three. @ 0x004DD144, 0x004D7D5C, 0x004D1D54
void CLowerScreenMenu::step_big_button_screen(float seconds, uint32_t buttons) {
    for (uint32_t i = 0; i < buttons; ++i) step_big_button(m_big_buttons[i], seconds);
    for (MenuButton* const button : {&m_back, &m_accept, &m_copy, &m_erase}) button->step(seconds);
    step_lines(true, true, nullptr);
}

}  // namespace msr::game
