// The base of every widget: a place, a color and a stage of its own and from its parents. docs/menus.md.
#pragma once
#include "game/base/string.h"
#include "game/base/string_id.h"
#include "game/menus/effect.h"
#include "game/menus/placement.h"
#include "game/menus/widget_event.h"
#include "game/reflection/class.h"

namespace msr::game {

class BlinkEffect;
class CDisplayObjectContainer;
class FadeEffect;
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
    virtual void set_order(int32_t order, bool children_too);   // +0x38 @ 0x004A8040
    virtual void v3C(const void*);                          // +0x3C: a sprite with that picture (0x0050665C) starts anew
    virtual void stage_changed();                        // +0x5C @ 0x004A6D18
    virtual void redrawn();                              // +0x60 @ 0x004A8064
    virtual void fit_size();                                  // +0x64: a sprite or label takes the size of what it shows (0x00504E6C)
    virtual void take_place_in_order(int32_t& next);     // +0x68 @ 0x004A8210: that number, and the next is one less
    virtual void on_entered(const WidgetEvent& event);   // +0xE0 @ 0x004A89E0
    virtual void on_left(const WidgetEvent& event);      // +0xE4 @ 0x004A5580
    virtual bool holds(const Vector2& point);            // +0xF0 @ 0x004A637C
    // What lies under a touch: itself, if it takes touches or `any` is given. `last`: of the children that do, the last, not
    // the first. `passed_on` isn't read here. +0xF4 @ 0x004A8194
    virtual CDisplayObject* widget_at(int32_t stage, const Vector2& point, bool any, bool last, uint32_t passed_on);

    // Sets one of its own values, and has it drawn anew if that changed it.
    void set_enabled(bool enabled);                                        // @ 0x001AF714
    void set_visible(bool visible);                                        // @ 0x001AF868
    void set_autosize(bool autosize);                                      // @ 0x001AF8C8
    void set_position(const Vector2& position, Edge across, Edge down);    // @ 0x001AF928
    void set_size(const Vector2& size);                                    // @ 0x001AFBE4
    void set_scale(const Vector2& scale);                                  // @ 0x001AFC74
    void set_color(const Color& color);                                    // @ 0x001CA2E8
    void set_stage(int32_t stage);                                         // @ 0x004A609C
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
    void take_apart();                                   // before it is deleted. @ 0x0014FFCC

    // Notes that it has to be drawn anew.
    void needs_redraw();                                 // inline at 0x004A6D28, and 0x001E3788
    void changed(uint32_t changes);                      // @ 0x001E3734

    Placement m_worked_out;                       // +0x08, from its parents and its own; m_out_of_date says when not
    Placement m_own;                              // +0x48
    // +0x88 not kept, 48 bytes: what scripts want called for each event, 0x1500B4
    uint32_t m_effect_count = 0;                  // +0xB8
    Effect* m_effects[3];                         // +0xBC, its own; the first m_effect_count are set, the fourth apart
    Effect* m_fourth_effect;                      // ours alone: the original writes it over m_parent. FIX (A)
    CDisplayObjectContainer* m_parent = nullptr;  // +0xC8
    const void* m_states = nullptr;               // +0xCC, a state machine from a file: always null, docs/menus.md, "States"
    StringId m_name;                              // +0xD0
    int32_t m_focus_number;                       // +0xD4, set by start(), as m_order and m_autosize are
    int32_t m_order_in_tree = 0;                  // +0xD8
    int32_t m_order;                              // +0xDC
    uint32_t m_changes = kAllChanged;             // +0xE0
    const TouchShape* m_touch_shape = nullptr;    // +0xE4, none: the widget's own box
    bool mE8 = false;                             // +0xE8
    bool m_focusable = false;                     // +0xE9
    bool m_can_be_dragged = false;                // +0xEA
    bool m_out_of_date = true;                    // +0xEB
    bool m_needs_redraw = true;                   // +0xEC
    bool m_autosize;                              // +0xED
    bool m_order_is_new = true;                   // +0xEE
    bool m_is_on_redraw_list = false;             // +0xEF, set and cleared by the manager
    bool mF0 = false;                             // +0xF0, goes on the redraw list when made, however little changed (0x0044B378)

 protected:
    void bring_up_to_date();                      // @ 0x001AFABC, called only when m_out_of_date, save by a container's redraw()

 private:
    friend class CDisplayObjectContainer;
    template <class T> T& effect();
    Effect*& effect_at(uint32_t i) { return i < 3 ? m_effects[i] : m_fourth_effect; }
    void list_for_redraw();
    bool is_on_and_in_tree();
};

}  // namespace msr::game
