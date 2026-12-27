// The base of every widget: a place, a color and a stage of its own and from its parents. docs/menus.md.
#pragma once
#include "game/base/named_values.h"
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/menus/effect.h"
#include "game/menus/event_handlers.h"
#include "game/menus/placement.h"
#include "game/menus/widget_call.h"
#include "game/reflection/class.h"

namespace msr::game {

class BlinkEffect;
class CDisplayObjectContainer;
class FadeEffect;
struct InputListener;
class MoveEffect;
struct TouchShape;

// 0xF4 bytes when made alone (0x004A62CC); a class derived from it starts at +0xF1. The virtual functions without a name
// do nothing in either of the two classes ported.
// vtable 0x006E513C
class CDisplayObject : public CTypedObject {
 public:
    static CClass s_class;   // @ 0x0079C40C
    static void declare(Declare<CDisplayObject>& d);     // @ 0x004A7FE0, nothing
    const CClass* get_class() const override { return &s_class; }

    CDisplayObject() = default;                          // @ 0x001AFE48
    ~CDisplayObject() override;                          // @ 0x004A8B08

    virtual void start();                                // +0x14 @ 0x004A6DE0
    virtual void v18();                                  // +0x18
    virtual void on_take_apart();                        // +0x1C
    virtual void v20();                                  // +0x20, once it is taken apart
    virtual void v24();                                  // +0x24, once it has a new parent, or none
    virtual void step(float seconds);                    // +0x28 @ 0x004A8408
    virtual void redraw();                               // +0x2C @ 0x004A83E4
    virtual void order_is_known();                       // +0x30 @ 0x004A60BC
    // Puts one of its values, or one worked out, into `out` under its name; nothing for a name it doesn't know.
    virtual void get_property(uint32_t name, NamedValues& out);   // +0x34 @ 0x004A567C
    virtual void set_order(int32_t order, bool children_too);   // +0x38 @ 0x004A8040
    virtual void v3C(const void*);                          // +0x3C: a sprite with that picture (0x0050665C) lets go of it
    // Each answers whether it knows the name. A name has one type, and isn't known with another.
    virtual bool set_property(uint32_t name, bool value);            // +0x44 @ 0x004A60C8
    virtual bool set_property(uint32_t name, int32_t value);         // +0x48 @ 0x004A6008
    virtual bool set_property(uint32_t name, float value);           // +0x4C @ 0x004A6480
    virtual bool set_property(uint32_t name, const String& value);   // +0x50 @ 0x004A6EE0
    // Null arguments: there were too many for the original to pass on. +0x54 @ 0x004A7010
    virtual CallAnswer call(uint32_t name, const CallArguments* arguments);
    virtual void v58();                                  // +0x58, after its values were set by name
    virtual void stage_changed();                        // +0x5C @ 0x004A6D18
    virtual void redrawn();                              // +0x60 @ 0x004A8064
    virtual void fit_size();                                  // +0x64: a sprite or label takes the size of what it shows (0x00504E6C)
    virtual void take_place_in_order(int32_t& next);     // +0x68 @ 0x004A8210: that number, and the next is one less
    void dispatch(WidgetEvent& event);                   // +0x6C @ 0x004A84C8: the function below for it, then the handlers
    virtual void drag_to(Vector2&) {}                    // +0x70 @ 0x004A822C: moved while dragged, and it can choose another place
    virtual void on_input(InputListener&) {}             // +0x74 @ 0x004A80C4: the step's input, for the one with the focus
    virtual void on_selected(const WidgetEvent& event);     // +0x78 @ 0x004A5608
    virtual void on_unselected(const WidgetEvent& event);   // +0x7C @ 0x004A6314
    // The rest do nothing in either class.
    virtual void on_touch_pressed(WidgetEvent&) {}       // +0x80
    virtual void on_touch_unpressed(WidgetEvent&) {}     // +0x84
    virtual void on_activated(WidgetEvent&) {}           // +0x88
    virtual void on_activate_released(WidgetEvent&) {}   // +0x8C
    virtual void on_touch_click(WidgetEvent&) {}         // +0x90
    virtual void on_cancel(WidgetEvent&) {}              // +0x94
    virtual void on_start_button(WidgetEvent&) {}        // +0x98
    virtual void on_r_trigger(WidgetEvent&) {}           // +0x9C
    virtual void on_l_trigger(WidgetEvent&) {}           // +0xA0
    virtual void on_r_button(WidgetEvent&) {}            // +0xA4
    virtual void on_l_button(WidgetEvent&) {}            // +0xA8
    virtual void on_go_left(WidgetEvent&) {}             // +0xAC
    virtual void on_go_right(WidgetEvent&) {}            // +0xB0
    virtual void on_go_up(WidgetEvent&) {}               // +0xB4
    virtual void on_go_down(WidgetEvent&) {}             // +0xB8
    virtual void on_left_stick_left(WidgetEvent&) {}     // +0xBC
    virtual void on_left_stick_right(WidgetEvent&) {}    // +0xC0
    virtual void on_left_stick_up(WidgetEvent&) {}       // +0xC4
    virtual void on_left_stick_down(WidgetEvent&) {}     // +0xC8
    virtual void on_x(WidgetEvent&) {}                   // +0xCC
    virtual void on_y(WidgetEvent&) {}                   // +0xD0
    virtual void on_start_dragged(WidgetEvent&) {}       // +0xD4
    virtual void on_end_dragged(WidgetEvent&) {}         // +0xD8
    virtual void on_update_dragged(WidgetEvent&) {}      // +0xDC
    virtual void on_entered(const WidgetEvent& event);   // +0xE0 @ 0x004A89E0
    virtual void on_left(const WidgetEvent& event);      // +0xE4 @ 0x004A5580
    // Does nothing: no widget has states. docs/menus.md, "States". `anew` is what a script says. +0xE8 @ 0x004A892C
    virtual void set_state(const String& name, bool children_too, bool anew);
    virtual bool holds(const Vector2& point);            // +0xF0 @ 0x004A637C
    // What lies under a touch: itself, if it takes touches or `any` is given. `last`: of the children that do, the last, not
    // the first. `passed_on` isn't read here. +0xF4 @ 0x004A8194
    virtual CDisplayObject* widget_at(int32_t stage, const Vector2& point, bool any, bool last, uint32_t passed_on);

    virtual void buttons_changed() {}                    // ours alone: the player has other buttons than before. FIX (A)
    virtual void v100();                                 // +0x100, once it is set up

    // Makes it ready, for the first time or anew, with these values if any are given. @ 0x0018CE4C
    void set_up(const StringId& name, NamedValues* values);
    void set_properties(NamedValues& values);      // @ 0x004A6D68
    void add_handler(EventKind kind, std::unique_ptr<EventHandler> handler, std::unique_ptr<EventCondition> condition,
                     uint32_t phases);                   // @ 0x001AFAA4

    // Sets one of its own values, and has it drawn anew if that changed it.
    void set_enabled(bool enabled);                                        // @ 0x001AF714
    void set_visible(bool visible);                                        // @ 0x001AF868
    void set_autosize(bool autosize);                                      // @ 0x001AF8C8
    void set_position(const Vector2& position, Edge across, Edge down);    // @ 0x001AF928
    void set_size(const Vector2& size);                                    // @ 0x001AFBE4
    void set_scale(const Vector2& scale);                                  // @ 0x001AFC74
    void set_color(const Color& color);                                    // @ 0x001CA2E8
    void set_stage(int32_t stage);                                         // @ 0x004A609C
    bool set_touch_shape(uint32_t name);                                   // whether there is one of that name. @ 0x004A816C
    void set_focusable(bool focusable);                                    // @ 0x001AF9FC
    void set_focus_number(int32_t number);                                 // @ 0x004A6070

    const Placement& on_stage();                         // the values worked out from its parents, now. @ 0x0018CDE0
    Vector2 inside(const Vector2& point);                // a point of the stage as one of this widget's own. @ 0x0018CE00
    Vector2 size_inside(const Vector2& size);            // @ 0x004A7FE4
    Vector2 size_inside_parent(const Vector2& size);     // @ 0x004A8074

    // Its effects, in effects.cpp. Each of the four is made when first asked for, and kept.
    Effect* effect(const StringId& name);                // null if it wasn't made. @ 0x004A8248
    BlinkEffect& blink();                                // @ 0x004A54B8
    FadeEffect& fade();                                  // @ 0x004A8944
    MoveEffect& move();                                  // @ 0x004A80D0
    // To that color and back in `period` seconds, for `seconds`, or without an end when below 0. @ 0x004A8860
    void start_blinking(const Color& color, float seconds, float period, bool at_once);
    void set_blink_period(float period);                 // @ 0x004A6E70
    void fade_to(const Color& color);                    // where the next fade goes. @ 0x004A8024
    void start_fading(float seconds);                    // @ 0x004A87D8
    bool is_fading();                                    // @ 0x004A8828
    void shake(const String& curve, float strength, float seconds);   // @ 0x004A82B0

    void set_parent(CDisplayObjectContainer* parent);    // @ 0x001AFD04
    bool has_effect_going();                             // @ 0x0019E0E4
    bool is_inside(const CDisplayObjectContainer* container) const;   // at any depth. @ 0x0016A334
    void take_apart();                                   // before it is deleted. @ 0x0014FFCC

    // Notes that it has to be drawn anew.
    void needs_redraw();                                 // inline at 0x004A6D28, and 0x001E3788
    void changed(uint32_t changes);                      // @ 0x001E3734

    Placement m_worked_out;                       // +0x08, from its parents and its own; m_out_of_date says when not
    Placement m_own;                              // +0x48
    // +0x88 not kept, 48 bytes: the table of its handlers, 0x1500B4
    EventHandlers m_handlers;                     // ours alone: a list in place of that table
    uint32_t m_effect_count = 0;                  // +0xB8
    Effect* m_effects[3];                         // +0xBC, its own; the first m_effect_count are set, those past three apart
    Effect* m_more_effects[2];                    // ours alone: the original writes them over m_parent and m_states. FIX (A)
    CDisplayObjectContainer* m_parent = nullptr;  // +0xC8
    const void* m_states = nullptr;               // +0xCC, a state machine from a file: always null, docs/menus.md, "States"
    StringId m_name;                              // +0xD0
    int32_t m_focus_number;                       // +0xD4, set by start(), as m_order and m_autosize are
    int32_t m_order_in_tree = 0;                  // +0xD8
    int32_t m_order;                              // +0xDC
    uint32_t m_changes = kAllChanged;             // +0xE0
    const TouchShape* m_touch_shape = nullptr;    // +0xE4, none: the widget's own box
    bool m_is_set_up = false;                     // +0xE8
    bool m_focusable = false;                     // +0xE9
    bool m_can_be_dragged = false;                // +0xEA
    bool m_out_of_date = true;                    // +0xEB
    bool m_needs_redraw = true;                   // +0xEC
    bool m_autosize;                              // +0xED
    bool m_order_is_new = true;                   // +0xEE
    bool m_is_on_redraw_list = false;             // +0xEF, set and cleared by the manager
    bool mF0 = false;                             // +0xF0, goes on the redraw list when made, however little changed (0x0044B378)

 protected:
    void keep(Effect& made) { effect_at(m_effect_count++) = &made; }   // of a kind that it doesn't have yet
    void bring_up_to_date();                      // @ 0x001AFABC, called only when m_out_of_date, save by a container's redraw()

 private:
    friend class CDisplayObjectContainer;
    template <class T> T& effect();
    Effect*& effect_at(uint32_t i) { return i < 3 ? m_effects[i] : m_more_effects[i - 3]; }
    void list_for_redraw();
    bool is_on_and_in_tree();
    CallAnswer move_to(const Look& to, float seconds, uint16_t curve, uint32_t what, Edge across);
};

}  // namespace msr::game
