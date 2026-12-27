// The pause menu, which is there all through play: the map, what Samus has, the options, and the question after her death.
// docs/menus.md, "The pause menu".
#pragma once
#include <array>
#include <vector>

#include "game/menus/display_container.h"
#include "game/menus/menu_buttons.h"
#include "game/menus/menu_parts.h"

namespace msr::game {

class CIngameMenu;

// What is done while the menu is in a state. The original's record has eleven functions of the menu (0x58 bytes, filled by 0x0046CC14).
struct IngameMenuState {
    using Does = void (CIngameMenu::*)();
    using Steps = void (CIngameMenu::*)(float seconds);
    Does m_enter;      // +0x00
    Does m_leave;      // +0x08
    Steps m_step;      // +0x10, unless the state is about to change
    Steps m_change_a;  // +0x18, in its place while it does: m_goes_by_a and m_is_leaving say which of the two
    Steps m_change_b;  // +0x20
};

// vtable 0x006E4C98. Its 29 states are numbered as the original's; members that no ported code uses aren't here yet.
class CIngameMenu : public CDisplayObjectContainer {
 public:
    static constexpr uint32_t k3dsSize = 0x2990;
    static CClass s_class;   // @ 0x00794714
    static void declare(Declare<CIngameMenu>&) {}
    const CClass* get_class() const override { return &s_class; }

    enum StateNumber : int32_t { kPlay = 1, kSureToLeave = 6, kAfterDeath = 25 };

    ~CIngameMenu() override;
    void on_start() override;                             // @ 0x0045648C
    void on_entered(const WidgetEvent& event) override;   // @ 0x0049FC98, switches its script's widget on
    void on_left(const WidgetEvent& event) override;      // @ 0x0044DFE8, and off
    void on_selected(const WidgetEvent&) override {}      // @ 0x0044E028
    void on_unselected(const WidgetEvent&) override {}    // @ 0x00452440
    void step(float seconds) override;                    // @ 0x0049DFDC

    // Goes to a state, at once or by way of what both states do while it changes. One that isn't ported isn't gone to: the log says which.
    // @ 0x0049E630
    void go_to_state(int32_t number, bool by_a, bool at_once, bool waits_longer);

    BigMenuButtons big_buttons();

    int32_t m_state = kPlay;          // +0x134
    int32_t m_state_before = kPlay;   // +0x138
    int32_t m_next_state = kPlay;     // +0x13C
    bool m_is_changing = false;       // +0x140, from one state to the next
    bool m_goes_by_a = false;         // +0x141, which of a state's two functions for a change is called
    bool m_is_leaving = false;        // +0x142, the old state isn't left yet
    float m_change_seconds = 0;       // +0x144
    int32_t m_change_wait = 0;        // +0x148, 2: the old state is done, 1: the next step enters the new one
    bool m_waits_longer = false;      // +0x150, begins that with 2
    PartRef<CDisplayObjectContainer> m_composition;       // +0x15C, the widget its script makes, with all the parts
    PartRef<CDisplayObjectContainer> m_top;               // +0x568
    PartRef<CDisplayObjectContainer> m_top_info;          // +0x56C
    PartRef<CLabel> m_title;                              // +0x570
    PartRef<CDisplayObjectContainer> m_top_left;          // +0x574
    PartRef<CDisplayObjectContainer> m_top_right;         // +0x578
    PartRef<CDisplayObjectContainer> m_bottom;            // +0x960
    MenuButton m_back;                                    // +0x964
    MenuButton m_accept;                                  // +0x9FC
    PartRef<CSprite> m_button_ornament;                   // +0xD0C
    PartRef<CSprite> m_bottom_ornament_left;              // +0xE50
    PartRef<CSprite> m_bottom_ornament_right;             // +0xE54
    PartRef<CDisplayObjectContainer> m_middle;            // +0xFE0
    PartRef<CLabel> m_info;                               // +0xFE4
    std::array<BigMenuButton, 4> m_big_buttons;           // +0xFE8, each without the mark that the title's have
    PartRef<CSprite> m_highlight_top;                     // +0x2198
    PartRef<CSprite> m_highlight_bottom;                  // +0x219C
    PartRef<CSprite> m_circle;                            // +0x21A0
    PartRef<CSprite> m_background_logo;                   // +0x21A4
    PartRef<CSprite> m_top_fade;                          // +0x21A8, over the whole upper screen
    float m_state_seconds = 0;                            // +0x23FC
    bool m_accepted = false;                              // +0x2400
    BigMenuButton* m_chosen = nullptr;                    // +0x2488
    float m_lines_alpha = 1;                              // +0x2498
    float m_lines_width = 1;                              // +0x249C
    // Of what isn't ported, and only shown or hidden here. In the original each part has a member of its own.
    std::vector<PartRef<CDisplayObject>> m_of_play;       // +0x160, the HUD's three
    std::vector<PartRef<CDisplayObject>> m_of_map;        // +0xD18, +0x12EC
    std::vector<PartRef<CDisplayObject>> m_of_markers;    // +0xE60, the marks that are put on the map
    std::vector<PartRef<CDisplayObject>> m_of_others;     // +0x57C and on, of the other states

 private:
    static const IngameMenuState* find_state(int32_t number);   // null for one that isn't ported
    const IngameMenuState& now() const { return *find_state(m_state); }
    void enter_next_state();
    void end_change();                                    // inline in each function for a change
    void step_state(float seconds);
    // The parts of on_start, in ingame_menu_parts.cpp.
    void make_screen();
    void find_top();
    void find_bottom();
    void find_middle();
    void find_background();
    void find_others();
    void set_title(const char* text);                     // and makes room for it
    // The states' own, in ingame_menu_question.cpp.
    void enter_play();                                    // @ 0x0044D00C
    void show_play();                                     // @ 0x00473710
    void show_map_alone();                                // @ 0x0047B374
    void leave_play();                                    // @ 0x0049EE4C
    void step_play(float) {}
    void change_play_a(float) { end_change(); }           // @ 0x00478D20
    void change_play_b(float seconds);                    // @ 0x0047265C
    void enter_after_death();                             // @ 0x0046AB58
    void leave_after_death();                             // @ 0x00453FC0
    void step_after_death(float seconds);                 // @ 0x0046FE30
    void change_after_death_a(float seconds);             // @ 0x00487000
    void change_after_death_b(float seconds);             // @ 0x004806AC
    void enter_sure_to_leave();                           // @ 0x0044E194
    void leave_sure_to_leave();                           // @ 0x0049FCD8
    void step_sure_to_leave(float seconds);               // @ 0x00450650
    void change_sure_to_leave_a(float seconds);           // @ 0x00477258
    void change_sure_to_leave_b(float) { end_change(); }  // @ 0x00474068
    // What both questions do alike.
    struct Texts {
        const char *title, *info, *first, *second;
    };
    void show_question(const Texts& texts);
    void put_big_buttons_back();
    void step_buttons(float seconds, bool with_back);
    float step_change(float seconds);                     // how much of the state is seen now
    bool is_change_over() const;
    void move_question(float shown, float from_across, bool with_circle);
};

// Makes the pause menu under the menus' root and keeps it in `menu`. @ 0x00250CAC
void make_ingame_menu(ObjectRef& menu);

}  // namespace msr::game
