// A text in the menus of one line, as it stands. docs/menus.md, "Labels".
#pragma once
#include <string>

#include "game/menus/display_object.h"
#include "game/menus/label_items.h"

namespace msr::text {
class Font;
}

namespace msr::game {

// vtable 0x006E5CA0
class CText : public CDisplayObject {
 public:
    static constexpr uint32_t k3dsSize = 0x154;
    static CClass s_class;   // @ 0x00798248
    static void declare(Declare<CText>& d);              // @ 0x00500280, nothing
    const CClass* get_class() const override { return &s_class; }

    CText() = default;                                   // @ 0x00500340, 0x004FFC68
    ~CText() override;                                   // @ 0x005003B4

    void start() override;                               // @ 0x005000D8
    void on_take_apart() override;                       // @ 0x004FFE04
    void redraw() override;                              // @ 0x00500284
    void order_is_known() override;                      // @ 0x004FFC34
    // In label_properties.cpp.
    using CDisplayObject::set_property;
    bool set_property(uint32_t name, int32_t value) override;         // @ 0x004FFBB8
    bool set_property(uint32_t name, const String& value) override;   // @ 0x0050016C
    void stage_changed() override;                       // @ 0x004FFE40, and whenever its item has to be made anew
    void fit_size() override;                            // @ 0x001AFBDC
    void on_entered(const WidgetEvent& event) override;  // @ 0x00500320
    void on_left(const WidgetEvent& event) override;     // @ 0x004A5554

    void set_text(const String& text);
    void set_text(const std::u16string& text);           // @ 0x001B1388
    void set_font(const String& name);                   // inline at 0x0050016C
    void set_align(int32_t align);                       // inline at 0x0050016C

    LineItem* m_item = nullptr;            // +0xF4
    Vector2 m_text_size;                   // +0xF8, in parts of the stage
    float m_shift = 0;                     // +0x100, by the alignment
    float m_down = 0;                      // +0x104: nothing seen sets it to anything else
    String m_font_name;                    // +0x108
    const text::Font* m_font = nullptr;    // +0x11C
    int32_t m_align = 0;                   // +0x120, 0: left, 1: centered, 2: right
    int32_t m_blending = 0;                // +0x124
    std::u16string m_given;                // +0x128
    std::u16string m_text;                 // +0x13C: the same, but for a moment
    bool m_needs_item = true;              // +0x150

 private:
    const text::Font* font();              // null without a stage or name
    void make_item(const text::Font& font);    // @ 0x004FFD08
    void place_item();                         // @ 0x004FFE6C

    int32_t m_item_stage = 0;              // ours alone: the original asks the item
};

}  // namespace msr::game
