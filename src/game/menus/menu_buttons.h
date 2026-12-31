// The buttons that the main menu and the pause menu have in common: the small ones with a picture, and the four large ones with the two
// lines around the one that is chosen. docs/menus.md, "The large buttons".
#pragma once
#include <span>
#include <string>

#include "game/menus/display_container.h"
#include "game/menus/label.h"
#include "game/menus/menu_parts.h"
#include "game/menus/sprite.h"

namespace msr::game {

struct ButtonColors {
    const Color* m_first = nullptr;    // +0x00, each three colors (on, off, pressed); the original has a pointer for each color
    const Color* m_second = nullptr;   // +0x0C
    const Color* m_third = nullptr;    // +0x18
};

// A button of the script's widgets: what is chosen or touched, and one or two pictures on it. The widgets are the menu's, as
// are those of a BigMenuButton. The original's constructor and copy: 0x004C1440, 0x004C1364
struct MenuButton {
    CDisplayObject* m_base = nullptr;     // +0x00
    CDisplayObject* m_icon = nullptr;     // +0x04
    CDisplayObject* m_icon_b = nullptr;   // +0x08
    bool m_is_on = false;                 // +0x0C
    bool m_is_pressed = false;            // +0x0D, flashes on the way
    float m_seconds_left = -1;            // +0x10, until it has its new colors; below 0 none are on the way
    Color m_from[6];                      // +0x14, the parts' colors as that began, then those that a pressed one flashes to
    ButtonColors m_colors;                // +0x74

    // All leave out a part that isn't there: FIX (A), docs/fixes.md, `main_menu_parts.cpp`.
    void press(bool on);                  // flashes, then has the colors of one that is on or off. @ 0x004D73C4
    void turn_on(bool at_once);           // @ 0x004DA80C
    void turn_off(bool at_once);          // @ 0x004CF964
    void step(float seconds);             // @ 0x004D0E28

 private:
    void keep_colors();
    void paint(int look);                 // 0 on, 1 off, 2 pressed
    void mix(int look, const Color* with, float share);
};

// The colors of a button at the bottom or the top. That they go with its three widgets in their order isn't checked. The pause menu's
// own three sets are at 0x00794A94, 0x00794AC4 and 0x00794AF4.
inline constexpr Color kHintBase[3] = {{1, 1, 1, 0}, {1, 1.1f, 1.15f, 1.2f}, {1, 1.25f, 1.5f, 3}};   // @ 0x00795C94
inline constexpr Color kHintIcon[3] = {{0.2f, 0.2f, 0.2f, 1}, {0.66f, 0.66f, 0.66f, 1}, {1, 1, 1, 1}};   // @ 0x00795CC4
inline constexpr ButtonColors kHintButton{kHintBase, kHintIcon, kHintIcon};
// Of the one below a message in the middle of the lower screen.
inline constexpr Color kPopUpBase[3] = {{1, 1, 1, 0}, {1, 1, 1, 2}, {2, 2, 2, 2}};   // @ 0x00795D24, the pause menu's 0x00794B84
inline constexpr Color kPopUpIcon[3] = {{0, 0, 0, 0}, {0.85f, 0.925f, 1, 1}, {1, 1, 1, 1}};   // @ 0x00795D54, and 0x00794BB4
inline constexpr ButtonColors kPopUpButton{kPopUpBase, kPopUpIcon, kPopUpIcon};

// A button of a few widgets of the script's: the one that is chosen or touched, and one or two pictures on it.
template <class T>
void find_button(MenuButton& button, const CDisplayObjectContainer* in, const std::string& base, const std::string& icon, const std::string& icon_b,
                 const ButtonColors& colors) {
    button = {.m_base = part_of<T>(in, base), .m_icon = part_of<T>(in, icon), .m_icon_b = icon_b.empty() ? nullptr : part_of<T>(in, icon_b), .m_colors = colors};
    if (button.m_base) button.m_base->set_focusable(true);
}

template <class T>
void find_button(MenuButton& button, const CDisplayObjectContainer* in, const std::string& name, const ButtonColors& colors = kHintButton) {
    find_button<T>(button, in, name + "Base", name + "IconA", name + "IconB", colors);
}

// One of the four large ones, with a text and a mark for what is new. 0x004C8558, 0x004C84B0, 0x004C8600
struct BigMenuButton {
    CSprite* m_base = nullptr;            // +0x00
    CSprite* m_badge = nullptr;           // +0x04
    CLabel* m_label = nullptr;            // +0x08
    Vector2 m_badge_at{0, 0};             // +0x0C, from the corner of its base
    float m_fading = -1;                  // +0x14, from 1 to 0 once another was chosen
    Color m_from[2];                      // +0x18, its base's and texts' colors as its look began to change
    const Color* m_colors = nullptr;      // +0x38, ten; the original has a pointer for each
    const char* m_selected_picture = "Button_Selected";   // +0x60, @ 0x00795E14
    const char* m_normal_picture = "Button_Normal";       // +0x64, @ 0x00795E28
    bool m_badge_is_on = false;           // +0x68
};

// In the order of the original's record. The pause menu's own (from 0x007948F4 on) are the same but for the first, which nothing reads.
inline constexpr Color kBigButtonColors[10] = {
    {0.26f, 0.33f, 0.35f, 1},    // @ 0x00795B84
    {1, 1.3f, 1.6f, 1},          // @ 0x00795B64
    {0.275f, 0.345f, 0.43f, 1},  // @ 0x00795B54
    {0.5f, 1.1f, 2.2f, 1},       // @ 0x00795B74
    {0.4f, 0.7f, 1.4f, 1},       // @ 0x00795B94
    {1, 2, 3.6f, 1},             // @ 0x00795BA4
    {0.29f, 0.4f, 0.51f, 1},     // @ 0x00795BB4
    {0.7f, 0.85f, 1, 1},         // @ 0x00795BC4
    {0.4f, 0.7f, 1, 1},          // @ 0x00795BE4
    {1, 1, 1, 1},                // @ 0x00795BF4
};

// Those of the small ones at the bottom of the opened pause menu, and of what she has on the status page: the first is that of one she hasn't.
inline constexpr Color kSmallButtonColors[10] = {
    {0, 0.5f, 0.6f, 1},          // @ 0x00794924
    {1, 1.3f, 1.6f, 1},          // @ 0x00794904
    {0.275f, 0.345f, 0.43f, 1},  // @ 0x007948F4
    {0.5f, 1.1f, 2.2f, 1},       // @ 0x00794914
    {0.4f, 0.7f, 1.4f, 1},       // @ 0x00794934
    {1, 2, 3.6f, 1},             // @ 0x00794944
    {0.23f, 0.3f, 0.37f, 1},     // @ 0x00794954
    {0.55f, 1.1f, 2.2f, 1},      // @ 0x00794964
    {0.3f, 0.6f, 1.2f, 1},       // @ 0x00794984
    {1, 2, 4, 1},                // @ 0x00794994
};

// The buttons for what she fires that stand together: Samus's, or the ball's. The one that doesn't play is dimmed.
struct WeaponGroup {
    PartRef<CDisplayObjectContainer> m_all;          // ours alone: for the menu's +0x3B8 and +0x3BC
    bool m_dims = false;                             // ours alone: for +0x2580 and +0x2581
    float m_alpha = 1;                               // ours alone: for +0x2584 and +0x2588, 0.4 to 1
};

// How wide the two lines are, and where: their middle, how far above the top, and one from the other.
struct LinePlace {
    float narrow, rest, wide, across, above, apart;
};
inline constexpr LinePlace kNarrowButtonLines{0.75f, 0.8f, 0.85f, 0.049999997f, 0.025f, 0.147f}, kWideButtonLines{0.9f, 0.95f, 1, 0, 0.025f, 0.147f};

// The lines above and below what is chosen. A menu keeps the numbers and gives this out.
struct MenuLines {
    CSprite* m_top;
    CSprite* m_bottom;
    const float& m_seconds;     // until the choice is over; below 0 the lines come and go
    const bool& m_accepted;
    float& m_alpha;             // as the choice began
    float& m_width;

    void place(const CDisplayObject& around, const LinePlace& at) const;
    bool are_placed_now() const;   // the old one's have gone, and those of the new one come
    // After another was chosen they first go from the old one, then come at the new one. Gives back how bright they are.
    float step(const CDisplayObject* around, const LinePlace& at) const;
};

// The four large ones as a menu has them, or the areas of the map of the whole world, which are chosen in the same way and have no lines, texts or marks.
struct BigMenuButtons {
    std::span<BigMenuButton> m_buttons;
    BigMenuButton*& m_chosen;
    float& m_seconds;
    bool& m_accepted;
    MenuLines m_lines;
    const LinePlace& m_place;

    // Has another one chosen: at once, or by a change; or accepts one, which flashes. @ 0x004C41B8, 0x00474468
    void go_to(BigMenuButton& button, bool at_once, bool accepted, bool down);
    // The same for small ones, which have no lines. @ 0x0048A04C, without the amiibo's own look
    void go_to_small(BigMenuButton& button, bool at_once, bool accepted, bool up);
    // The same for what she has on the status page, where one that she hasn't can't be chosen and keeps its look. By a change it flashes, as one that is accepted. @ 0x004555CC
    void go_to_item(BigMenuButton& item, bool at_once);
    // How that one glows, or one that no longer is chosen changes back. @ 0x004D74F4, 0x00491B58
    void step(BigMenuButton& button, float seconds);
    // The same for an area of the map, which flashes and glows in another time. @ 0x004916D4
    void step_area(BigMenuButton& area, float seconds);
    // The same for one of the buttons for what she fires, whose flash goes by the time before the step. `stands`: it keeps the look that it has, once it has flashed. @ 0x00475A00
    void step_weapon(BigMenuButton& button, float seconds, bool stands);
    // The two lines around the chosen one. @ 0x004DA958, 0x00492EDC
    void step_lines() const;

    void choose(BigMenuButton& button, bool at_once, bool accepted);   // @ 0x004D6F38, 0x00491260
    void turn_off(BigMenuButton& button);

 private:
    void turn_others_off(const BigMenuButton& button);
};

// Two corners make room for a wide title between them. @ 0x004E1D30, 0x0049D390, which first ask the title for its width
void place_top_corners(CDisplayObject* left, CDisplayObject* right, float width);

}  // namespace msr::game
