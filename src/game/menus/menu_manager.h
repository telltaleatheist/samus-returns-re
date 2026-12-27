// What holds the menus together: the stages, the tree's root, and what is done once a step. docs/menus.md, "The manager".
#pragma once
#include <cstdint>
#include <vector>

#include "game/base/list.h"
#include "game/base/named_values.h"
#include "game/base/pair_list.h"
#include "game/input/input_listener.h"
#include "game/math/vector2.h"
#include "game/menus/binding.h"
#include "game/menus/focus_list.h"
#include "game/menus/sprite_sheet.h"
#include "game/menus/stage.h"
#include "game/menus/symbol_tables.h"
#include "game/menus/touch_shape.h"
#include "game/reflection/class.h"

namespace msr::script {
struct Properties;
}

namespace msr::game {

class CDisplayObject;
class CDisplayObjectContainer;

class MenuManager {
 public:
    static constexpr uint32_t k3dsSize = 0xEE8;

    // read: of the game's files, for the symbols.
    explicit MenuManager(SymbolTables::ReadFile read = {});                                         // @ 0x00111784
    // The original leaves the widgets behind at the end of the program, and so does ours.
    ~MenuManager() = default;                              // @ 0x00111E98
    MenuManager(const MenuManager&) = delete;
    MenuManager& operator=(const MenuManager&) = delete;

    // Makes the root and the stages, listens for input, and runs the script that makes what every menu needs.
    void start();                                          // @ 0x00111428

    // Once a step of the game: the input, the bindings, the order, and the widgets that asked to be drawn anew.
    void step(float seconds);                              // @ 0x00126DE4
    // Steps the widgets on the list, those behind first, until none asks for it any more. One that needs it again, or that has
    // an effect going, stays for the next step.
    void redraw(float seconds);                            // @ 0x0013A11C
    // Brings the root up to date at once, or with `anew` every widget.
    void bring_up_to_date(bool anew);                      // @ 0x00449BE8
    void take_off_redraw_list(CDisplayObject& widget);     // @ 0x0014F300, from the list being filled if it is there
    // The next step leaves out the input that has come.
    void drop_input();                                     // @ 0x00449AE0
    bool pauses_game() const { return m_pauses_game || m_pauses_game_too; }   // @ 0x0044A2FC

    // The focus. `backwards` is told to the widget. One that can't have the focus takes it from the last all the same.
    void set_focus(CDisplayObject* widget, bool backwards);   // @ 0x00169A98
    void focus_next();                                     // the next on the list that can have it, round the end. @ 0x0014F4E4
    void focus_previous();                                 // @ 0x0014EB88
    // The nearest that way, or with none there, the one farthest back the other way. @ 0x0014F09C, with 0x00169EB0
    void focus_towards(const Vector2& direction);
    void set_focus_root(CDisplayObject* root);             // null: every widget can have the focus. @ 0x00449D70
    bool can_have_focus(CDisplayObject* widget) const;     // @ 0x00169C70
    void set_touched(CDisplayObject* widget, bool tell);   // @ 0x00169EDC
    // The touch screen, in menu_touch.cpp. Points are parts of the stage "Down".
    bool take_touch(float seconds);                        // the start of 0x001381B0: whether a widget was clicked
    void start_drag(const Vector2& point, CDisplayObject& widget);   // @ 0x0014EC50
    void drag_to(const Vector2& point);                    // @ 0x0014ED70
    void end_drag();                                       // inline at 0x0014EC50, 0x0014F004, 0x001385B8
    void touch_at(const Vector2& point, float seconds);    // of 0x001381B0, from 0x00138364
    bool let_go();                                         // of 0x001381B0, from 0x00138568: whether a widget was clicked

    // A new widget of the class of that name, with those properties if any, or null when there is no such widget. @ 0x0044B290
    CDisplayObject* make_widget(const StringId& name, const String& class_name, NamedValues* properties);

    MenuStage& add_stage(const StringId& name, int32_t number);   // @ 0x00127068
    MenuStage* stage(const StringId& name);                // @ 0x0044C880, null when there is none
    MenuStage* stage(int32_t number);                      // @ 0x0018C730, the first with that number
    // Measures the upper screen, and has every widget drawn anew.
    void buttons_changed();                                // ours alone: a controller came or went. FIX (A)
    void screen_changed();                                 // @ 0x00126CDC

    PairList<StringId, MenuStage> m_stages{10};            // +0x00
    CDisplayObjectContainer* m_root = nullptr;             // +0x1C
    bool m_is_redrawing = false;                           // +0x20
    List<CDisplayObject*> m_redrawing{0x200};              // +0x24, being drawn anew
    List<CDisplayObject*> m_to_redraw{0x200};              // +0x3C, added to the ones above before the next is
    List<ObjectRef> m_to_delete{0x20};                     // +0x54
    bool m_order_is_old = true;                            // +0x6C
    BindingList m_bindings;                                // +0x70
    // +0x88 not kept, 264 bytes: fonts and their names (game/text/fonts.h)
    SymbolTables m_symbols;                                // +0x190
    SpriteSheets m_sheets;                                 // +0x1A8
    // +0x200 not kept, 48 bytes: the shapes in a table by name
    TouchShapes m_shapes;                                  // ours alone: kept in a list
    FocusList m_focus_list;                                // +0x230
    ObjectRef m_focus;                                     // +0x270, the widget that has it
    ObjectRef m_focus_root;                                // +0x274, only this one and those inside it can have the focus
    bool m_directional_focus = false;                      // +0x278, a direction leads to the nearest widget that way
    // +0x279 not kept, 1 byte: not looked into
    bool m_is_dragging = false;                            // +0x27A
    Vector2 m_drag_offset{0, 0};                           // +0x27C, from the touch to the dragged widget's place
    float m_drag_wait = -1;                                // +0x284, seconds until a touch on a widget drags it
    Vector2 m_touched_at{0, 0};                            // +0x288, the last touch taken, in parts of the stage
    bool m_is_touching = false;                            // +0x290
    ObjectRef m_touched;                                   // +0x294, the widget under the touch
    ObjectRef m_touch_began_on;                            // +0x298, only this one can be touched until the touch ends
    bool m_lets_go_as_click = false;                       // +0x29C, a widget that can have the focus is under the touch
    // +0x2A0 not kept, 40 bytes: the names of the input device and of "GUI"
    InputListener m_input;                                 // +0x2C8
    bool m_drops_input = false;                            // +0xE30
    Vector2 m_stick_before{0, 0};                          // +0xE34, of the step before
    Vector2 m_stick{0, 0};                                 // +0xE3C, set by take_menu_input
    float m_stick_sent_at = -1;                            // +0xE44, when it last asked for a direction
    Vector2 m_second_stick_before{0, 0};                   // +0xE48
    Vector2 m_second_stick{0, 0};                          // +0xE50
    float m_second_stick_sent_at = -1;                     // +0xE58
    float m_l3_seconds = 0;                                // +0xE5C, how long L3 has been held
    bool m_hears_nothing = false;                          // +0xE60, unless the menus pause the game
    uint64_t m_accept = kInputB;                           // +0xE68, the pad's from start() on, so A
    uint64_t m_back = kInputA;                             // +0xE70, and B
    // +0xE78 not kept, 24 bytes: a list of texts
    Vector2 m_screen_scale{1, 1};                          // +0xE90, the upper screen's size by the 3DS's
    // +0xE98 not kept, 8 bytes: the widget shown to the developers
    // +0xEA0 not kept, 24 bytes: a list of the parents of the widget that an event was last sent to
    std::vector<ObjectRef> m_event_parents;                // ours alone: in place of that list, the nearest first
    // +0xEB8 not kept, 40 bytes: not looked into
    bool m_pauses_game = false;                            // +0xEE0
    bool m_pauses_game_too = false;                        // +0xEE1
};

extern MenuManager* g_menus;   // @ 0x0076F32C

// Loads the script of that name in gui/scripts and has its Create(name, properties) make its widgets. The one on top, or null
// when it can't be loaded or gave none. In compositions.cpp. @ 0x0044A7FC, a function of the manager that uses nothing of it
CDisplayObject* make_composition(const String& name, const String& composition, const script::Properties* properties);

}  // namespace msr::game
