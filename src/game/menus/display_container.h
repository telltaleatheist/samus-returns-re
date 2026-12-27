// A widget that holds others. docs/menus.md.
#pragma once
#include "game/base/string.h"
#include "game/menus/display_object.h"

namespace msr::game {

struct WidgetNode {
    static constexpr uint32_t k3dsSize = 8;
    CDisplayObject* m_widget;   // +0x00
    WidgetNode* m_next;         // +0x04
};

// The children, first to last. A walk over them reads the next one only after it is done with one.
struct WidgetList {
    static constexpr uint32_t k3dsSize = 0x40;
    // +0x00 not kept, 4 bytes: its vtable
    uint32_t m_count = 0;           // +0x04
    WidgetNode* m_first = nullptr;  // +0x08
    WidgetNode* m_last = nullptr;   // +0x0C
    // +0x10 not kept, 4 bytes, the allocator: ours uses new
    // +0x14 not kept, 1 byte: the tag its memory is counted under
    // +0x18 not kept, 37 bytes: made at 0x4F01A4; nothing here fills it

    ~WidgetList();                                             // @ 0x006B4610
    void add_last(CDisplayObject& widget);                     // inline at 0x001B1254
    void add_first(CDisplayObject& widget);                    // inline at 0x0018E230
    void add_after(WidgetNode& node, CDisplayObject& widget);  // inline at 0x004F0324
    // Gives back the next one; null too when the node isn't in the list.
    WidgetNode* remove(const WidgetNode* node);                // inline at 0x0018E13C, 0x004F0F48
};

// vtable 0x006E5548
class CDisplayObjectContainer : public CDisplayObject {
 public:
    static constexpr uint32_t k3dsSize = 0x134;
    static CClass s_class;   // @ 0x0079C498
    static void declare(Declare<CDisplayObjectContainer>& d);   // @ 0x004F0D20, nothing
    const CClass* get_class() const override { return &s_class; }

    CDisplayObjectContainer() = default;                     // inline at 0x004F0138
    ~CDisplayObjectContainer() override;                     // @ 0x004F2D74, leaves its children

    // The base's, then the children's.
    void start() override;                                   // @ 0x004F07EC
    void v18() override;                                     // @ 0x004F028C
    void on_take_apart() override;                           // @ 0x004F0220
    void redraw() override;                                  // @ 0x004F1010
    void order_is_known() override;                          // @ 0x004F0100
    void set_order(int32_t order, bool children_too) override;   // @ 0x004F0D2C: each child one less than the one before
    void v3C(const void*) override;                             // @ 0x004F0E9C
    void buttons_changed() override;
    CallAnswer call(uint32_t name, const CallArguments* arguments) override;   // @ 0x004F0854
    void stage_changed() override;                           // @ 0x004F0234
    void take_place_in_order(int32_t& next) override;        // @ 0x004F0E5C
    void on_entered(const WidgetEvent& event) override;      // @ 0x004F1150
    void on_left(const WidgetEvent& event) override;         // @ 0x004F0098
    void set_state(const String& name, bool children_too, bool anew) override;   // @ 0x004F1074
    CDisplayObject* widget_at(int32_t stage, const Vector2& point, bool any, bool last, uint32_t passed_on) override;   // @ 0x004F0D7C

    virtual void on_start();                                 // +0x104 @ 0x004F044C
    virtual void v108();                                     // +0x108
    virtual void delete_children();                          // +0x10C @ 0x004F0814
    virtual void delete_children_but(const String& beginning);     // +0x110 @ 0x004F0EDC: those whose name doesn't begin so
    virtual void v114();                                     // +0x114, before its children are drawn anew

    // Each says no when a child has that name already, and does nothing then. Widgets without a name count as named alike.
    bool add(CDisplayObject& child);                         // @ 0x001B11F4, as the last
    bool add_first(CDisplayObject& child);                   // @ 0x0018E1D0
    bool add_before(CDisplayObject& child, const WidgetNode* before);   // @ 0x004F02A0
    void remove(CDisplayObject& child);                      // @ 0x0018E118, from the list alone

    CDisplayObject* child(const StringId& name) const;       // @ 0x004F1108
    CDisplayObject* child(uint32_t name_hash) const;         // @ 0x004F10C8
    CDisplayObject* find(const String& path);                // @ 0x004F0458: names with dots between; itself for an empty one

    bool m_takes_touches_outside = false;   // +0xF1: its children are asked wherever the touch is
    WidgetList m_children;                  // +0xF4
};

}  // namespace msr::game
