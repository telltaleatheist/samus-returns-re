// The window at the bottom of the upper screen with the message that teaches the player something. docs/tutorials.md, "The window".
#pragma once
#include <cstdint>

#include "game/menus/display_container.h"
#include "game/menus/label.h"
#include "game/menus/menu_parts.h"
#include "game/menus/sprite.h"
#include "game/world/tutorial_message.h"

namespace msr::game {

// Ours alone: where the player wants the window. As it is here it stands where the original's does.
struct TutorialWindowPlace {
    float across = 0, down = 0;                          // from there, in parts of the view
    float size = 1;                                      // of its own size, about the middle of its lower edge
};
extern TutorialWindowPlace g_tutorial_window_place;

// In the original part of the big menu of play (CIngameMenu, the game's +0x17FC), of which nothing else is there yet.
class TutorialWindow {
 public:
    enum Piece {
        kTopLeft, kTopRight, kBottomLeft, kBottomRight,
        kLeft1, kLeft2, kLeft3, kLeft4,                  // the edges' rows from the bottom up
        kRight1, kRight2, kRight3, kRight4, kPieces
    };

    void make(CDisplayObjectContainer& in);              // its 14 widgets, not to be seen yet. In 0x0045648C, from 0x00458530
    void show(TutorialMessage message);                  // another one fades out first. @ 0x0048C004
    void drop(bool also_waiting);                        // fades out. @ 0x00496658
    void forget(bool hide);                              // back to nothing, at once. @ 0x00492430
    void step(float seconds);                            // @ 0x0048EC50
    void fit(uint32_t lines);                            // as high as the text; as it was for none or more than four. @ 0x00490B90

    PartRef<CDisplayObjectContainer> m_window;           // +0x23C4
    PartRef<CSprite> m_pieces[kPieces];                  // +0x23C8
    PartRef<CLabel> m_text;                              // +0x23F8
    bool m_is_there = false;                             // +0x2638
    bool m_is_fading = false;                            // +0x2639
    bool m_fades_in = false;                             // +0x263A
    float m_seconds = 0;                                 // +0x263C, of the fade
    TutorialMessage m_message = TutorialMessage::kNone;  // +0x2640
    TutorialMessage m_waiting = TutorialMessage::kNone;  // +0x2644, comes once that one is gone

 private:
    void fade_out();
};
extern TutorialWindow* g_tutorial_window;                // ours alone: the menu's, null without one

// Stands for the big menu in the tree of widgets while a level is played, and has the window. Made and deleted as the menu is: 0x00251C84, 0x0024EFA0
void make_menu_of_play(ObjectRef& menu);
void take_away_menu_of_play(ObjectRef& menu);

}  // namespace msr::game
