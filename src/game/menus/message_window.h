// The window in the middle of the upper screen that says something or asks, with a button for yes and one for no. docs/menus.md, "The window that asks".
#pragma once
#include "game/base/string.h"
#include "game/menus/display_container.h"
#include "game/menus/label.h"
#include "game/menus/menu_buttons.h"
#include "game/menus/menu_parts.h"
#include "game/menus/sprite.h"

namespace msr::game {

// Part of the big menu of play (CIngameMenu, ingame_menu.h).
class MessageWindow {
 public:
    enum Piece { kTopLeft, kTopRight, kBottomLeft, kBottomRight, kTop, kBottom, kRight, kLeft, kMiddle, kPieces };

    void make(CDisplayObjectContainer& in);              // its 18 widgets, not to be seen yet. In 0x0045648C, from 0x00456720
    void lay_out(const Vector2& text);                   // as large as a text of that size needs. @ 0x0048D844
    // Comes with that text, a key or not, and play stands still until it has gone. Each answer is a script's function, called then; one without a function has no button. @ 0x00454150
    void ask(const String& text, const String& yes, const String& no);
    void answer(bool yes);                               // by its button, if that is there; then the window goes. @ 0x00479BA8, 0x0044F854
    bool step(float seconds);                            // true as soon as it has come. In 0x0048A604
    void step_buttons(float seconds);                    // the end of that

    PartRef<CDisplayObjectContainer> m_window;           // +0x2264
    PartRef<CSprite> m_pieces[kPieces];                  // +0x2268
    PartRef<CLabel> m_text;                              // +0x228C
    PartRef<CLabel> m_item_text;                         // +0x2290, in its place where the window says what a new item is
    MenuButton m_yes;                                    // +0x2294
    MenuButton m_no;                                     // +0x232C
    bool m_is_open = false;                              // +0x25D4, from its first step to its last
    // +0x25D8 not kept, 4 bytes: what it is for. Nothing but a text or a question (-1) is ported
    bool m_is_moving = false;                            // +0x25DC, comes or goes
    float m_seconds = 0;                                 // +0x25E0, of that
    bool m_comes = true;                                 // +0x25E4
    bool m_said_yes = false;                             // +0x25EC
    bool m_said_no = false;                              // +0x25ED
    // +0x25F0 not kept, 20 bytes: the text, which the label has
    String m_yes_function{""};                           // +0x2604
    String m_no_function{""};                            // +0x2618

 private:
    void go();                                           // @ 0x00492BC8
    void end();                                          // @ 0x0048EE24
};

}  // namespace msr::game
