// The main menu: the title, the files, the options and the gallery. docs/menus.md, "How the main menu is made".
#pragma once
#include <array>
#include <string>

#include "game/base/list.h"
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/menus/display_container.h"
#include "game/menus/file_summary.h"
#include "game/menus/main_menu_calls.h"
#include "game/menus/menu_buttons.h"
#include "game/menus/menu_parts.h"

namespace msr::resource {
class Resource;
}

namespace msr::game {

class CLabel;
class CLowerScreenMenu;
class CSprite;

// One of the three files' buttons. An empty one: 0x0018CF34 with 0x001B09D8; copied and destroyed: 0x001B05DC, 0x001B0B54
struct FileSlot {
    CDisplayObjectContainer* m_container = nullptr;       // +0x00, the menu's, as is the next
    CSprite* m_background = nullptr;                      // +0x04
    float m_fading = -1;                                  // +0x08, from 1 to 0 once another was chosen
    Color m_from[4];                                      // +0x0C, its base's, texts' and two marks' colors as its look began to change
    const Color* m_colors = nullptr;                      // +0x4C, eleven; the original has a pointer for each
    const char* m_selected_picture = nullptr;             // +0x78
    const char* m_normal_picture = nullptr;               // +0x7C
    // What CLowerScreenMenu::show_file put on it.
    String m80;                                           // +0x80, the energy past its whole tanks
    std::array<uint32_t, 10> m94{};                       // +0x94, each tank: 0 none, 1 empty, 2 full
    std::array<String, 3> mBC;                            // +0xBC, the Metroids left, the time, the percent
    PartRef<CLabel> m_number;                             // +0xF8
    PartRef<CLabel> m_energy;                             // +0xFC
    std::array<PartRef<CSprite>, 10> m_tanks;             // +0x100
    PartRef<CSprite> m_reserve_energy;                    // +0x128
    PartRef<CSprite> m_reserve_special;                   // +0x12C
    PartRef<CSprite> m_reserve_missiles;                  // +0x130
    PartRef<CSprite> m_icon;                              // +0x134
    PartRef<CLabel> m_metroids;                           // +0x138
    PartRef<CLabel> m_difficulty;                         // +0x13C
    PartRef<CLabel> m_completion;                         // +0x140
    PartRef<CLabel> m_time;                               // +0x144
    PartRef<CLabel> m_new_game;                           // +0x148
    PartRef<CSprite> m_federation;                        // +0x14C
    PartRef<CSprite> m_weave;                             // +0x150
    FileSummary* m_file = nullptr;                        // +0x154, the mode's
    std::u16string m_new_game_text;                       // ours alone: m_new_game's own, while it says that the save is damaged
};

// A quarter of the gallery's picture on the upper screen: the image, its frame, and the padlock over it while it isn't won.
// A value on its way along a curve: points of a time and what it is by then, one after the other. docs/menus.md, "The gallery".
struct MenuCurve {
    void begin(const float* points);                      // inline in 0x004AFD5C
    float step(float value, float seconds, const float* points, int32_t count);   // @ 0x006ACF5C

    bool m_runs = false;                                  // +0x00
    int32_t m_point = 0;                                  // +0x04, the one that it left last
    float m_slope = 0;                                    // +0x08
    float m_left = 0;                                     // +0x0C, until the next one
};

// The same for two values.
struct MenuSizeCurve {
    void begin(const float* points);                      // @ 0x006ACF08
    Vector2 step(Vector2 value, float seconds, const float* points, int32_t count);   // @ 0x006ACE14

    bool m_runs = false;                                  // +0x00
    int32_t m_point = 0;                                  // +0x04
    Vector2 m_slope{0, 0};                                // +0x08
    float m_left = 0;                                     // +0x10
};

// How a quarter that was won goes from its padlock to its image, once; its time runs from 0 to 1. Begun by step_opening().
struct QuarterOpening {
    static constexpr uint32_t k3dsSize = 0x94;
    bool m_runs = false;                                  // +0x00
    float m_time = 0;                                     // +0x04
    MenuCurve m_outer_circle;                             // +0x08
    bool m_circle_turns = false;                          // +0x18
    float m_circle_picture = 0;                           // +0x1C
    bool m_padlock_blinks = false;                        // +0x20
    float m_blink_left = 0;                               // +0x24
    bool m_has_flashed = false;                           // +0x28
    bool m_lines_run = false;                             // +0x29
    int8_t m_lines_part = 0;                              // +0x2A, they come, get shorter, and longer
    MenuCurve m_lines_come;                               // +0x2C
    MenuCurve m_lines_a_go;                               // +0x3C
    MenuCurve m_lines_b_go;                               // +0x4C
    MenuCurve m_image_comes;                              // +0x5C
    MenuSizeCurve m_first_flare;                          // +0x6C
    MenuSizeCurve m_second_flare;                         // +0x80
};

struct GalleryQuarter {
    // `place` is of the stage, from its corner. @ 0x004B0B34
    void make(const std::string& name, CDisplayObjectContainer* in, const Vector2& place, const Vector2& size);
    void set_state(int32_t state);                        // 0: nothing of it is seen, 1: locked, 2: its image. @ 0x004B2008
    void reset_lines();                                   // @ 0x004B04E8

    // Begins it if it doesn't run; whether it is over. @ 0x004AFD5C
    bool step_opening(float seconds);

    QuarterOpening m_opening;                             // +0x00
    PartRef<CDisplayObjectContainer> m_lock;              // +0x94
    PartRef<CSprite> m_padlock;                           // +0x98
    PartRef<CSprite> m_inner_circle;                      // +0x9C
    PartRef<CSprite> m_outer_circle;                      // +0xA0
    PartRef<CSprite> m_flash;                             // +0xA4
    PartRef<CDisplayObjectContainer> m_lines_a;           // +0xA8
    std::array<PartRef<CSprite>, 9> m_line_a;             // +0xAC
    PartRef<CDisplayObjectContainer> m_lines_b;           // +0xD0
    std::array<PartRef<CSprite>, 5> m_line_b;             // +0xD4
    PartRef<CSprite> m_flare;                             // +0xE8
    PartRef<CSprite> m_image;                             // +0xEC
    PartRef<CDisplayObjectContainer> m_frame;             // +0xF0
    float mF4 = 0;                                        // +0xF4

 private:
    void begin_opening();
    void step_first_flare(float seconds);                 // @ 0x004AF9E0
    void step_circle(float seconds);                      // @ 0x004B03EC
    void step_second_flare(float seconds);                // @ 0x004AFAD8
    void blink_padlock(float seconds);
    void step_lines(float seconds);                       // @ 0x004B057C
    void step_change(float seconds);                      // @ 0x004AF84C
};

// How an image whose four quarters are there becomes whole, and how the tenth becomes the last one. The original has both as globals,
// 0x00797B78 and 0x00797C38.
struct ImageCompletion {
    bool m_runs = false;                                  // +0x00
    float m_time = 0;                                     // +0x04
    bool m_has_flashed = false;                           // +0x0C
    MenuSizeCurve m_flare_size;                           // +0x10
    MenuCurve m_flare_goes;                               // +0x84
    bool m_bars_open = false;                             // +0xB4
};
struct LastImage {
    bool m_runs = false;                                  // +0x00
    float m_time = 0;                                     // +0x04
    MenuSizeCurve m_red_and_black;                        // +0x08, how much is seen of each
    Vector2 m_picture_size{0, 0};                         // +0x74, in the texture
};

// A member function of the menu, by its address in the original. CLowerScreenMenu::call_function has those that are ported.
using MenuFunction = uint32_t;

// What is done while the menu is in a state. These are the common ones: 18 of the 50 states have no others.
// When each is called is read from the menu's step (0x004E3B60) and from what changes the state (0x004E40A0).
struct MenuState {
    static constexpr uint32_t k3dsSize = 0x58;
    MenuFunction m_enter = 0x4AC264;          // +0x00
    MenuFunction m_leave = 0x4A8F64;          // +0x08
    MenuFunction m_step = 0x4AD018;           // +0x10, unless the state is about to change
    MenuFunction m_change_a = 0x4C76E0;       // +0x18, in its place while it does: +0x145 and +0x146 say which of the two
    MenuFunction m_change_b = 0x4C8990;       // +0x20
    MenuFunction m_back = 0x4AE43C;           // +0x28, the button B, or a touch of the one on the screen
    MenuFunction m_accept = 0x4AE438;         // +0x30, A
    MenuFunction m_row[4] = {0x4D2F60, 0x4D2F64, 0x4D2F68, 0x4D2F6C};   // +0x38, a touch of the large button that is chosen
};

// One of the texts that the message in the middle can have (state 29), and what comes after it.
struct MenuMessage {
    static constexpr uint32_t k3dsSize = 0x20;
    String m_text;                            // +0x00, its key among the game's texts
    bool m_keeps_circle_coming = false;       // +0x14, the background's circle doesn't fade as the message comes (0x004CC324)
    bool m_keeps_circle_going = false;        // +0x15, nor as it goes (0x004CC314)
    int32_t m_next_state = 0;                 // +0x18, once it is accepted (0x004C2218)
    bool m1C = false;                         // +0x1C, goes on to +0x145 with that change
};

// What came while the menu went from one state to the next, done at the end of that.
enum KeptInput : int32_t {
    kKeptNone = 0,
    kKeptAccept = 1,
    kKeptBack = 2,
    kKeptHelpLeft = 3,
    kKeptHelpRight = 4,
    kKeptRight = 5,
    kKeptLeft = 6,
    kKeptUp = 7,
    kKeptDown = 8,
    kKeptBigButton = 9,     // to 12, one for each
    kKeptFile = 13,         // to 15
    kKeptCopy = 16,
    kKeptErase = 17,
    kKeptTextUp = 18,
    kKeptTextDown = 19,
};

// Tells the menu of a touch of one of its parts. vtable 0x006E5518
class MenuEventHandler : public EventHandler {
 public:
    static constexpr uint32_t k3dsSize = 0x10;
    MenuEventHandler(CLowerScreenMenu& menu, MenuFunction function) : m_function(function), m_menu(&menu) {}
    void handle(WidgetEvent& event) override;   // @ 0x006AD01C

    const MenuFunction m_function;   // +0x04
    CLowerScreenMenu* const m_menu;  // +0x0C
};

// The widget everything else of it is in. vtable 0x006E5248
// The constructor (0x004E437C) sets the members to nothing; those that no ported code uses aren't here yet. A member that is
// named after its place is one that nothing ported reads.
class CLowerScreenMenu : public CDisplayObjectContainer {
 public:
    static constexpr uint32_t k3dsSize = 0x1314;
    static CClass s_class;   // @ 0x00795B34
    static void declare(Declare<CLowerScreenMenu>& d);
    const CClass* get_class() const override { return &s_class; }

    CLowerScreenMenu();                                   // @ 0x004E437C
    ~CLowerScreenMenu() override;                         // @ 0x004E49FC
    void on_start() override;                             // @ 0x004B2FA0, in main_menu_parts.cpp
    void on_entered(const WidgetEvent& event) override;   // @ 0x004E4194, switches its script's widget on
    void on_left(const WidgetEvent& event) override;      // @ 0x004A947C, and off
    void step(float seconds) override;                    // @ 0x004E3B60

    // The buttons, in main_menu_input.cpp. Each has the event stop here, whether or not anything is done.
    void on_selected(const WidgetEvent&) override {}      // @ 0x004A94BC
    void on_unselected(const WidgetEvent&) override {}    // @ 0x004AD728
    void on_activated(WidgetEvent& event) override;       // @ 0x004AC7A0
    void on_cancel(WidgetEvent& event) override;          // @ 0x004E4028
    void on_r_button(WidgetEvent& event) override;        // @ 0x004E42A8
    void on_l_button(WidgetEvent& event) override;        // @ 0x004E41D4
    void on_go_left(WidgetEvent& event) override;         // @ 0x004CBF08
    void on_go_right(WidgetEvent& event) override;        // @ 0x004D17EC
    void on_go_up(WidgetEvent& event) override;           // @ 0x004C7E40
    void on_go_down(WidgetEvent& event) override;         // @ 0x004CB684
    // FIX (A): copying and erasing, which the original has a touch for alone.
    void on_x(WidgetEvent& event) override;
    void on_y(WidgetEvent& event) override;
    // A touch of a part, by the function that the original has for it.
    void touched(MenuFunction function, WidgetEvent& event);
    // The file is empty from now on, if the menu waits for that. @ 0x00150210, by the mode's 0x00133B64
    void file_is_erased(uint32_t number);
    // The one has what the other has from now on, as above. @ 0x004DC728, 0x004C003C, by the mode's 0x002ADF10
    void file_is_copied(uint32_t from, uint32_t to);

    // Puts every member at its value for the start and enters the first state. @ 0x004A92A0
    void begin();
    // Goes to a state, at once or by way of what both states do while it changes. @ 0x004E40A0
    void go_to_state(int32_t state, bool a145, bool at_once);
    // A state's function for a change calls it once it has done its part. @ 0x004C8994
    void end_change();

    // Has another file chosen, or accepts one, which flashes. `down`: which of two sounds. @ 0x004AA400
    void go_to_slot(FileSlot& slot, bool accepted, bool down);
    // By how wide the upper screen's title is. @ 0x004E1D30, which first asks the title
    void place_top_corners(float width);
    // Has another large button chosen: at once, or by a change; or accepts one, which flashes. @ 0x004C41B8
    void go_to_big_button(BigMenuButton& button, bool at_once, bool accepted, bool down);
    // How that one glows, or one that no longer is chosen changes back. @ 0x004D74F4
    void step_big_button(BigMenuButton& button, float seconds);
    // The two lines around the large button that is chosen, or around a file: that one, or the chosen one. @ 0x004DA958
    void step_lines(bool around_big_button, bool with_icon, const FileSlot* slot);
    // State 34: the game starts in the chosen file. In main_menu_new_game.cpp. @ 0x004A94C0
    void start_game();

    // A state whose functions aren't all ported would leave the menu stuck: it stays where it is and tells the log. A test that
    // looks at the press alone turns this off.
    static inline bool s_stays_out_of_unported_states = true;

    static constexpr int32_t kFromAMode = -1, kFromNone = -2;
    int32_t m_came_from = 0;      // +0x134, one of the two above; not set by the constructor
    int32_t m_state = 0;          // +0x138, a number in m_states
    int32_t m_state_before = 0;   // +0x13C
    int32_t m_next_state = 0;     // +0x140
    bool m_is_changing = false;   // +0x144, from one state to the next
    bool m145 = false;            // +0x145, which of a state's two functions for a change is called
    bool m_is_leaving = false;    // +0x146, the old state isn't left yet
    float m_change_seconds = 0;   // +0x148
    int32_t m_change_wait = 0;    // +0x14C, 2: the old state is done, 1: the next step enters the new one
    int32_t m_kept_input = kKeptNone;   // +0x150
    uint8_t m154 = 0;             // +0x154, a file's number
    bool m155 = false;            // +0x155, the chosen file's profile is being read
    bool m157 = false;            // +0x157
    bool m_gallery_is_busy = false;   // +0x158, with a quarter that was won: its buttons are off
    bool m159 = false;            // +0x159, the black between two images is red; nothing read sets it
    PartRef<CDisplayObjectContainer> m_composition;            // +0x15C, the widget its script makes, with all the parts
    PartRef<CDisplayObjectContainer> m_top;                    // +0x160
    PartRef<CDisplayObjectContainer> m_top_info;               // +0x164
    PartRef<CLabel> m_top_title;                               // +0x168
    PartRef<CDisplayObjectContainer> m_top_left;               // +0x16C
    PartRef<CDisplayObjectContainer> m_top_right;              // +0x170
    MenuButton m_help_left;                                    // +0x174
    MenuButton m_help_right;                                   // +0x20C
    PartRef<CDisplayObject> m_top_ornament_left;               // +0x2A4
    PartRef<CDisplayObject> m_top_ornament_right;              // +0x2A8
    PartRef<CSprite> m_amiibo_title;                           // +0x2AC
    PartRef<CDisplayObjectContainer> m_bottom;                 // +0x2B0
    MenuButton m_back;                                         // +0x2B4
    MenuButton m_accept;                                       // +0x34C
    PartRef<CSprite> m_button_ornament;                        // +0x3E4
    PartRef<CLabel> m_info_big;                                // +0x3E8
    MenuButton m_copy;                                         // +0x3EC
    MenuButton m_erase;                                        // +0x484
    PartRef<CDisplayObject> m_bottom_ornament_left;            // +0x51C
    PartRef<CDisplayObject> m_bottom_ornament_right;           // +0x520
    std::array<PartRef<CDisplayObject>, 2> m_description_ornaments;   // +0x524
    MenuButton m_up;                                           // +0x52C
    MenuButton m_down;                                         // +0x5C4
    PartRef<CDisplayObjectContainer> m_middle;                 // +0x65C
    PartRef<CLabel> m_info;                                    // +0x660
    PartRef<CLabel> m_label;                                   // +0x664
    PartRef<CLabel> m_slot_label;                              // +0x668
    PartRef<CDisplayObjectContainer> m_buttons;                // +0x66C
    std::array<BigMenuButton, 4> m_big_buttons;                // +0x670
    PartRef<CSprite> m_highlight_top;                          // +0x820
    PartRef<CSprite> m_highlight_bottom;                       // +0x824
    PartRef<CDisplayObjectContainer> m_slot;                   // +0x828, a file's large button, in its three parts
    PartRef<CLabel> m_slot_number;                             // +0x82C
    PartRef<CLabel> m_slot_energy;                             // +0x830
    std::array<PartRef<CSprite>, 10> m_slot_tanks;             // +0x834
    PartRef<CSprite> m_slot_reserve_energy;                    // +0x85C
    PartRef<CSprite> m_slot_reserve_special;                   // +0x860
    PartRef<CSprite> m_slot_reserve_missiles;                  // +0x864
    PartRef<CSprite> m_slot_icon;                              // +0x868
    PartRef<CLabel> m_slot_metroids;                           // +0x86C
    PartRef<CLabel> m_slot_difficulty;                         // +0x870
    PartRef<CLabel> m_slot_completion;                         // +0x874
    PartRef<CLabel> m_slot_time;                               // +0x878
    PartRef<CLabel> m_slot_new_game;                           // +0x87C
    std::u16string m_new_game_text;                            // ours alone: for +0x87C, its own text while it says that a save is damaged
    PartRef<CSprite> m_slot_federation;                        // +0x880
    PartRef<CSprite> m_slot_weave;                             // +0x884
    PartRef<CSprite> m_huge_middle;                            // +0x888
    PartRef<CSprite> m_huge_bottom;                            // +0x88C
    PartRef<CDisplayObjectContainer> m_controls;               // +0x890
    PartRef<CSprite> m_fade;                                   // +0x894
    PartRef<CSprite> m_samus_icon;                             // +0x898
    PartRef<CDisplayObject> m_circle;                          // +0x89C
    PartRef<CDisplayObject> m_background_logo;                 // +0x8A0
    PartRef<CDisplayObjectContainer> m_intro;                  // +0x8A4
    PartRef<CLabel> m_intro_text;                              // +0x8A8
    PartRef<CDisplayObject> m_text_indicator;                  // +0x8AC
    PartRef<CDisplayObject> m_intro_indicator;                 // +0x8B0
    PartRef<CSprite> m_picture_left;                           // +0x8B4, the gallery's on the upper screen, as are those to +0xC60
    PartRef<CSprite> m_picture_right;                          // +0x8B8
    PartRef<CSprite> m_picture_center;                         // +0x8BC
    PartRef<CSprite> m_transition_left;                        // +0x8C0
    PartRef<CSprite> m_transition_right;                       // +0x8C4
    PartRef<CSprite> m_transition_center;                      // +0x8C8
    PartRef<CDisplayObjectContainer> m_top_gallery;            // +0x8CC
    PartRef<CDisplayObjectContainer> m_images;                 // +0x8D0
    PartRef<CDisplayObjectContainer> m_incomplete_images;      // +0x8D4
    PartRef<CDisplayObjectContainer> m_complete_images;        // +0x8D8
    PartRef<CDisplayObjectContainer> m_unlock;                 // +0x8DC
    PartRef<CDisplayObjectContainer> m_unlock_bars;            // +0x8E0
    PartRef<CSprite> m_unlock_flare;                           // +0x8E4
    std::array<PartRef<CSprite>, 16> m_bars_right;             // +0x8E8
    std::array<PartRef<CSprite>, 16> m_bars_left;              // +0x928
    std::array<GalleryQuarter, 4> m_quarters;                  // +0x978
    PartRef<CLabel> m_top_text;                                // +0xD58
    PartRef<CSprite> m_top_fade;                               // +0xD5C
    PartRef<CSprite> m_logo;                                   // +0xD60, the start's three pictures on the upper screen
    PartRef<CSprite> m_logo_flare;                             // +0xD64
    PartRef<CSprite> m_logo_copyright;                         // +0xD68
    PartRef<CDisplayObjectContainer> m_gallery;                // +0xD6C
    PartRef<CLabel> m_gallery_text;                            // +0xD70
    PartRef<CLabel> m_gallery_extra_text;                      // +0xD74
    MenuButton m_gallery_left;                                 // +0xD78
    MenuButton m_gallery_right;                                // +0xE10
    PartRef<CDisplayObjectContainer> m_pop_up;                 // +0xEA8
    PartRef<CLabel> m_pop_up_message;                          // +0xEAC
    MenuButton m_pop_up_accept;                                // +0xEB0
    PartRef<CDisplayObject> m_amiibo_reader;                   // +0xF48
    FileSlot* m_chosen_slot = nullptr;                         // +0xF50
    float m_state_seconds = 0;                                 // +0xF54, each state counts its own
    bool m_state_flag = false;                                 // +0xF58, on the title: its label goes from faint to full; at the files: the chosen one was accepted
    float m_lines_alpha = 0;                                   // +0xF5C, the two lines around what is chosen, as that last changed
    float m_lines_width = 0;                                   // +0xF60
    BigMenuButton* m_chosen_big_button = nullptr;              // +0xF64
    int32_t m_page = 0;                                        // +0xF68, in state 35 the story's, 0 to 9
    int32_t m_page_part = 0;                                   // +0xF6C, in state 35 how far it is: main_menu_story.cpp's PagePart
    int32_t m_gallery_part = 0;                                // +0xF70, main_menu_gallery.cpp's GalleryPart
    int32_t m_image = 0;                                       // +0xF74, the gallery's that is shown, or will be
    int32_t m_image_before = 0;                                // +0xF78, -1 for none
    int32_t m_image_count = 0;                                 // +0xF7C
    bool m_goes_to_image = false;                              // +0xF80, another was asked for and isn't there yet
    int32_t mF84 = 0;                                          // +0xF84
    int32_t mF88 = 0;                                          // +0xF88
    float m_letters_typed = 0;                                 // +0xF8C, of the story's page
    float m_indicator_seconds = 0;                             // +0xF90
    bool m_is_typing_heard = false;                            // in place of the sound that the original keeps, +0xF94 and +0xF98
    bool m_begins_new_game = false;                            // +0xF9C, Play was pressed on an empty file
    bool mF9D = false;                                         // +0xF9D
    int32_t m_message = 0;                                     // +0xFA0, the one of m_messages that state 29 shows
    int32_t mFA4 = 0;                                          // +0xFA4
    int32_t mFA8 = 0;                                          // +0xFA8
    bool mFAC = false;                                         // +0xFAC
    bool mFAD = false;                                         // +0xFAD
    bool mFAE = false;                                         // +0xFAE
    // Of what is taken for the amiibo reader (main_menu_calls.h); not checked.
    bool m_reader_starts = false;                              // +0xFB8, once m_reader_seconds are over
    bool m_reader_ends = false;                                // +0xFB9
    bool m_reader_stops = false;                               // +0xFBA
    float m_reader_seconds = 0;                                // +0xFBC
    bool m_is_program_start = false;                           // +0xFC0, the title comes out of the black for the first time
    bool mFC1 = false;                                         // +0xFC1, the files' data is on their buttons
    bool mFC2 = false;                                         // +0xFC2, the message about the files is there
    int32_t mFC4 = 0;                                          // +0xFC4, that comes (0), stays (1) or goes (2)
    float mFC8 = 0;                                            // +0xFC8, for so long
    List<MenuState> m_states;                                  // +0xFCC
    List<FileSlot> m_slots;                                    // +0xFE4
    StringId m_animation;                                      // +0xFFC, what the models behind the menu did last
    std::array<MenuMessage, 24> m_messages;                    // +0x1000
    std::array<resource::Resource*, 3> m_textures{};           // +0x1300, held while the menu is there
    float m_animation_seconds = 0;                             // +0x1310, until they move again

 private:
    // The parts of on_start, by the places on the screen.
    void make_screen();
    void find_pop_up();
    void find_top();
    void find_bottom();
    void find_middle();
    void find_slot_on_top();
    void find_background();
    void make_top_gallery();
    void make_unlock();
    void make_bar(int number, const String& picture, CDisplayObjectContainer* in, float height);   // @ 0x004DED74
    void make_top_text_and_fade();
    void make_gallery_texts();
    void find_gallery_arrows();
    void find_slots();
    // In main_menu_states.cpp.
    void make_messages();
    void add_touch_handlers();
    void list_states();
    // In main_menu_step.cpp.
    using Function = void (*)(CLowerScreenMenu&, float);
    static Function find_function(MenuFunction function);   // null for one that isn't ported
    // Calls a function of a state, or tells the log that it isn't ported.
    void call_function(MenuFunction function, float seconds);
    bool can_go_to(int32_t state, bool a145, bool at_once);
    bool can_show_message(int32_t message);               // and go on from it: the state after it is ported, too
    void enter_next_state();
    void step_state(float seconds);
    void step_amiibo_reader(float seconds);
    void step_models(float seconds);
    // In main_menu_input.cpp.
    bool keeps(int32_t input);                            // whether the menu changes, and so nothing is done now
    void accept();
    void go_back();
    void ask_for_help(bool right);
    void go_across(bool right);                           // @ 0x004CBF0C, 0x004D17F0
    void go_along(bool down);                             // @ 0x004C7E44, 0x004CB688
    void touch_big_button(uint32_t number);               // @ 0x004CB2F4, 0x004CB39C, 0x004CB448, 0x004CB4F4
    void touch_slot(const CTypedObject* touched);         // by its background; none: A, or what was kept. @ 0x004CBA04
    void touch_copy();                                    // @ 0x004CB5A0
    void touch_erase();                                   // @ 0x004D1708
    bool is_at_game_file() const;
    void make_key_signs();
    void scroll_text(bool down);                          // @ 0x004AF668, 0x004C1004
    void do_kept_input();
    // The states' own, in main_menu_title.cpp.
    void enter_start();
    void step_start(float seconds);
    void enter_title();
    void step_title(float seconds);
    void change_title(float seconds);
    void leave_title();
    void accept_title();
    // In main_menu_files.cpp.
    void show_file(uint32_t number, bool again = false);
    void step_files_message(float seconds, bool files_are_read);
    void change_title_and_files(float seconds);
    // In main_menu_file_screen.cpp.
    void enter_file_screen();
    void leave_file_screen();
    void step_file_screen(float seconds);
    void leave_files_for_title();
    void accept_file();
    void change_file_screen_and_title(float seconds);
    void change_file_screen(float seconds);
    // In main_menu_big_buttons.cpp.
    BigMenuButtons big_buttons();
    MenuLines lines();
    bool has_narrow_buttons() const;
    void step_big_button_screen(float seconds, uint32_t buttons = 1);
    // A file's large button, for the states 14 and 18, in main_menu_new_game.cpp.
    const char* letter_of(const FileSlot& slot);
    String profile_of(const FileSlot& slot);
    void start_button_lines();
    void place_open_file(const FileSlot* slot, bool open);
    enum class LowerSigns { kStay, kOn, kOff };           // what those to copy and to erase do as it opens
    bool open_file(float seconds, const FileSlot* slot, bool with_icon, LowerSigns signs);
    // State 18, in main_menu_game_file.cpp.
    void enter_game_file();
    void show_open_file(bool all_reserves);
    void show_file_on_top(const FileSlot& slot, bool all_reserves);
    void show_damage_on_top();
    void show_damaged_file();
    bool chosen_is_damaged() const;
    void say_new_game(bool is_damaged);
    std::vector<CDisplayObject*> slot_data() const;
    void leave_game_file();
    void step_game_file(float seconds);
    void open_game_file(float seconds);
    void change_game_file(float seconds);
    void move_top_and_bottom(float shown);
    void move_bars(float shown, float middle_from = -0.09375f);
    void leave_game_file_for_files();
    void accept_game_file();
    void press_continue();
    bool save_is_as_shown();
    void press_new_game();
    void press_options();
    // States 22 and 39 to 41, in main_menu_questions.cpp.
    void enter_question_text(const String& text, float down);
    void enter_message(const String& text);
    void leave_message();
    void step_message(float seconds);
    void open_message(float seconds);
    void change_message(float seconds);
    void accept_message(int32_t next_state);
    void enter_question(const String& text);
    void show_yes_and_no();
    void leave_question();
    bool fade_question(float seconds, bool goes, uint32_t stepped, bool buttons);
    void open_question(float seconds);
    void close_question(float seconds);
    void accept_question();
    void go_back_from_question(int32_t next_state);
    void press_no(int32_t next_state);
    void enter_new_game_question();
    void press_yes_to_new_game();
    void press_yes_to_start_over(int32_t difficulty);
    void enter_erase_question();
    void leave_erase_question();
    void change_erase_question(float seconds);
    void press_yes_to_erase();
    // State 42, how to play, and the message in the middle, state 29, in main_menu_ways.cpp.
    void enter_ways_to_play();
    void leave_ways_to_play();
    void step_ways_to_play(float seconds);
    void open_ways_to_play(float seconds);
    void change_ways_to_play(float seconds);
    void accept_way_to_play();
    void press_way_to_play(uint32_t number);
    String text_of_message() const;
    void enter_pop_up();
    void leave_pop_up();
    void change_pop_up(float seconds);
    void accept_pop_up();
    // State 23, a file's options, and state 27, the credits, in main_menu_options.cpp.
    void show_bars(const char* title, bool with_accept);
    void show_top_and_bottom(const char* title, bool with_accept);
    void enter_file_options();
    void leave_file_options();
    void step_file_options(float seconds);
    void reset_big_buttons();
    void open_from_file_options(float seconds);
    void change_file_options(float seconds);
    void accept_file_option();
    void press_file_option(uint32_t number);
    void go_back_from_options(int32_t next_state);
    void enter_credits();
    void leave_credits();
    void open_credits(float seconds);
    // State 26, the gallery, and state 30, its images, in main_menu_gallery.cpp.
    void enter_gallery();
    void leave_gallery();
    void open_gallery(float seconds);
    void change_gallery(float seconds);
    void accept_in_gallery();
    void press_in_gallery(uint32_t number);
    void enter_images();
    void leave_images();
    void step_images(float seconds);
    void change_images(float seconds);
    void go_back_from_images();
    void make_gallery_busy(bool busy, bool at_once, bool by_right = false);   // @ 0x004D5024
    void show_image();                                    // @ 0x004CEDC4
    void show_whole_image(int32_t image);                 // @ 0x004DA594
    void show_quarters(int32_t won, int32_t seen);
    void show_image_number();                             // @ 0x004D4828
    void press_gallery_arrow();
    void go_on_in_gallery(int32_t part);
    void after_image_came();
    void fade_images(float black);
    void open_quarters(float seconds);
    void mark_as_seen(int32_t quarters);
    bool step_completion(float seconds);                  // @ 0x004D5BEC
    void begin_completion();
    bool step_last_image(float seconds);                  // @ 0x004DC8A8
    void begin_last_image();
    void widen_last_image();
    bool has_quarters_to_open() const;
    ImageCompletion m_completion;                         // ours alone: the global at 0x00797B78
    LastImage m_last_image;                               // ours alone: the global at 0x00797C38
    LoopedMenuSound m_quarters_open;                      // +0xFB0, while they do
    // States 31 to 33, what an amiibo opens there, in main_menu_gallery_extras.cpp.
    void enter_extras();
    void leave_extra_pictures();
    void leave_music();
    void show_extra();
    void step_extras(float seconds);
    void go_back_from_extras();
    // States 36 to 38, in main_menu_copy.cpp.
    FileSlot& target() { return m_slots[m154]; }
    void open_help_to_copy(float seconds);
    void enter_target_screen();
    void leave_for_files();
    void step_target_screen(float seconds);
    void change_target_screen(float seconds);
    void go_back_from_targets();
    void accept_target();
    void enter_overwrite_question();
    void open_overwrite_question(float seconds);
    void change_overwrite_question(float seconds);
    void press_yes_to_overwrite();
    void press_no_to_overwrite();
    void copy_file();                                     // @ 0x004AC00C
    // In main_menu_file_screen.cpp.
    void go_to_target(uint32_t number, bool accepted, bool down);   // @ 0x004CE860
    void change_slot(FileSlot* from, FileSlot& to, bool accepted, bool down);
    void put_lines_around(const FileSlot& slot);
    void choose_target(uint32_t number);                  // at once. @ 0x004D6D94
    void show_targets(float seconds, FileSlot& stays, bool with_source);   // @ 0x004E1594
    // State 14, in main_menu_new_game.cpp.
    void enter_new_file();
    void leave_new_file();
    void open_new_file(float seconds);
    void change_to_story(float seconds, uint32_t buttons);
    void leave_new_file_for_files();
    void accept_new_file();
    void press_play();
    // State 35, in main_menu_story.cpp.
    void enter_story();
    void leave_story();
    void step_story(float seconds);
    void change_story_and_game(float seconds);
    void accept_story();
    void show_story_picture(int32_t picture);
    void step_story_indicator(float seconds);
    void end_typing();
    void fade_story(float shown, float black);
    void choose_slot(FileSlot& slot);                     // at once. @ 0x004B24CC
    void step_slot(FileSlot& slot, const FileSlot& chosen, float seconds);   // @ 0x004AA7FC, 0x004CFA1C
    void place_icon(const CDisplayObject& around);
    void show_other_slots(const FileSlot* than, float shown);
};

// Makes the main menu under the menus' root and keeps it in `menu`, in place of the one that is there. `previous`: the mode
// the game was in, empty at the start. @ 0x002AE68C
void make_main_menu(ObjectRef& menu, const String& previous);
// Deletes it and forgets its scripts. @ 0x002AEE3C
void take_away_main_menu(ObjectRef& menu);

}  // namespace msr::game
