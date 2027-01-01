// The window in the middle of the upper screen that says something or asks, with a button for yes and one for no. docs/menus.md, "The window that asks".
#pragma once
#include <cstdint>

#include "game/base/string.h"
#include "game/menus/display_container.h"
#include "game/menus/label.h"
#include "game/menus/menu_buttons.h"
#include "game/menus/menu_parts.h"
#include "game/menus/sprite.h"
#include "game/world/entity.h"

namespace msr::game {

// Part of the big menu of play (CIngameMenu, ingame_menu.h).
class MessageWindow {
 public:
    enum class Kind : int32_t {
        kAsks = -1,
        kNoDna = 0,                                      // a seal wants DNA and she has none: its counter blinks
        kAmiibo = 1,
        kTank = 2,
        kAbility = 3,                                    // its button leads to the pause menu's page for items
        kScanPulse = 4,                                  // three in a row, the last as an ability's
    };
    enum Piece { kTopLeft, kTopRight, kBottomLeft, kBottomRight, kTop, kBottom, kRight, kLeft, kMiddle, kPieces };

    void make(CDisplayObjectContainer& in);              // its 18 widgets, not to be seen yet. In 0x0045648C, from 0x00456720
    void lay_out(const Vector2& text);                   // as large as a text of that size needs. @ 0x0048D844
    // Comes with that text, a key or not, and play stands still until it has gone. Each answer is a script's function, called then; one without a function has no button. @ 0x00454150
    void ask(const String& text, const String& yes, const String& no);
    // What a new tank is: `text` has its name and what it does. Its button comes after 3 seconds, and `then` is called at the end. @ 0x00495264
    void tell_tank(const String& text, const String& then);
    // What a new ability is, with one of two pieces of music. Its button comes after 6.4 seconds, and `then` is called as it is pressed. @ 0x0049A388
    void tell_ability(const String& text, const String& then, bool by_script, bool sounds_after = false);
    void tell(Kind kind);                                // one of those that bring their own texts, kAmiibo and kScanPulse. @ 0x00487470
    void give_at_end(CEntity& item);                     // the item that an ability's is about. @ 0x0048EA78
    bool fills_aeion() const { return m_kind == Kind::kScanPulse && m_part == 1; }
    bool begins_last() const { return m_kind == Kind::kScanPulse && m_part == 2 && m_is_moving && m_comes && m_seconds == 0; }
    void give_item();                                    // as the page for it comes. In 0x0049C84C
    void close();                                        // in 0x0048EE24 and 0x0049E3F4
    void answer(bool yes);                               // by its button, if that is there; then the window goes. @ 0x00479BA8, 0x0044F854
    bool step(float seconds);                            // true as soon as it has come. In 0x0048A604
    void step_buttons(float seconds);                    // the end of that
    void step_dna_comes(float seconds);                  // the light beside her DNA comes and goes twice a second while she takes some. @ 0x0047BB30

    PartRef<CDisplayObjectContainer> m_window;           // +0x2264
    PartRef<CSprite> m_pieces[kPieces];                  // +0x2268
    PartRef<CLabel> m_text;                              // +0x228C
    PartRef<CLabel> m_item_text;                         // +0x2290, in its place where the window says what a new item is
    PartRef<CSprite> m_dna_light;                        // +0x340, one of the HUD's parts
    bool m_dna_light_falls = true;                       // +0x2569
    bool m_dna_comes = false;                            // +0x2568, out of a Metroid
    MenuButton m_yes;                                    // +0x2294
    MenuButton m_no;                                     // +0x232C
    bool m_is_open = false;                              // +0x25D4, from its first step to its last
    Kind m_kind = Kind::kNoDna;                          // +0x25D8
    bool m_is_moving = false;                            // +0x25DC, comes or goes
    float m_seconds = 0;                                 // +0x25E0, of that
    bool m_comes = true;                                 // +0x25E4
    int32_t m_part = 0;                                  // +0x25E8, which of the three in a row is next
    bool m_said_yes = false;                             // +0x25EC
    bool m_said_no = false;                              // +0x25ED
    // +0x25F0 not kept, 20 bytes: the text, which the label has
    String m_yes_function{""};                           // +0x2604
    String m_no_function{""};                            // +0x2618
    float m_there_seconds = 0;                           // +0x262C, since it has come, until its button does
    bool m_sounds_after = false;                         // +0x2630, an item was taken: its sound comes once its page has closed
    EntityHandle m_item;                                 // +0x2634, the original's: its part

 private:
    void begin(Kind kind, const String& yes, const String& no);
    void show_text(const char* text, bool with_yes, bool as_item);   // with no button for no
    void blink_dna(float seconds);                       // of 0x004887A8
    void wait_for_button(float seconds);                 // @ 0x004887A8
    bool leads_to_page() const { return m_kind == Kind::kAbility || (m_kind == Kind::kScanPulse && m_part == 2); }
    void go_on();
    void go();                                           // @ 0x00492BC8
    void end();                                          // @ 0x0048EE24
};

}  // namespace msr::game
