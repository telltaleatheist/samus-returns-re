// A text in the menus, with lines, pages and small pictures. docs/menus.md, "Labels"; docs/texts.md, "Labels".
#pragma once
#include <string>
#include <vector>

#include "game/menus/display_object.h"
#include "game/menus/label_items.h"
#include "game/text/label_layout.h"

namespace msr::game {

// How the texts of the menus turn pixels into parts of a stage, and a widget's color into one of a text's or picture's.
text::StageScale scale_of(int32_t stage);
Color on_screen(const Color& color, float shade = 1.0f);

// vtable 0x006E5DAC
class CLabel : public CDisplayObject {
 public:
    static constexpr uint32_t k3dsSize = 0x19C;
    static CClass s_class;   // @ 0x0079C6D8
    static void declare(Declare<CLabel>& d);             // @ 0x005033B8, nothing
    const CClass* get_class() const override { return &s_class; }

    CLabel() = default;                                  // @ 0x00503D30, 0x00502000
    ~CLabel() override;                                  // @ 0x00503DD0

    void start() override;                               // @ 0x00502D50
    void on_take_apart() override;                       // @ 0x0050303C
    void redraw() override;                              // @ 0x00503874
    void order_is_known() override;                      // @ 0x00501D58
    void v3C(const void*) override;                      // @ 0x005037C0
    virtual void look_up_again();                        // +0x40 @ 0x005037E0: its keys, after another language was chosen
    void buttons_changed() override;
    void stage_changed() override;                       // @ 0x0050219C, and whenever the text has to be laid out again
    // Its properties and calls by name, in label_properties.cpp.
    bool set_property(uint32_t name, bool value) override;            // @ 0x00501F80
    bool set_property(uint32_t name, int32_t value) override;         // @ 0x00501B48
    bool set_property(uint32_t name, float value) override;           // @ 0x0050215C
    bool set_property(uint32_t name, const String& value) override;   // @ 0x00502E44
    CallAnswer call(uint32_t name, const CallArguments* arguments) override;   // @ 0x005031B4
    void fit_size() override;                            // @ 0x005020C8
    void on_entered(const WidgetEvent& event) override;  // @ 0x00503D10
    void on_left(const WidgetEvent& event) override;     // @ 0x005005DC

    void set_text(const String& text);                   // @ 0x00503A44
    void set_text(const std::u16string& text);           // @ 0x00503A9C, its keys replaced if marks are on
    // Three of the fonts bring their own line height.
    void set_font(const String& name);                   // @ 0x00503920
    void set_page(int32_t page);                         // @ 0x00502DF4
    void set_glyphs_shown(int32_t count);                // @ 0x005033E4, of the page
    void set_outlined(bool outlined);                         // @ 0x0050060C
    void set_align(int32_t align);                       // @ 0x00503398
    void set_centered(bool centered);                    // @ 0x005034E4
    void set_marks(bool marks);                          // @ 0x00503514

    const text::Font* font();                            // @ 0x005038C8, null without a stage or name
    // Now, not at the next step. `only_if_on`: not while it is off or out of the tree.
    void show_now(bool only_if_on);                      // @ 0x005021C8
    void place_items();                                  // of the page that is shown, now. @ 0x005021FC
    Vector2 first_page_size() const;                     // @ 0x005033BC
    uint32_t first_page_lines() const;                   // @ 0x00503420
    int32_t page_count() const { return int32_t(m_pages.size()); }   // of +0x164, at +0x168
    std::u16string laid_out() const;                     // ours alone: the lines as they show, a space between two
    const std::vector<text::LabelPage>& pages() const { return m_pages; }   // ours alone, for the tests

    std::u16string m_text;                 // +0xF4, its keys replaced
    std::u16string m_given;                // +0x108
    bool m_needs_layout = true;            // +0x11C
    String m_font_name;                    // +0x120
    const text::Font* m_font = nullptr;    // +0x148
    bool m_keeps_width = false;            // +0x14C, when it takes the size of its text
    text::LabelSettings m_layout;          // +0x134, +0x150 to +0x15C, +0x181, +0x188, +0x18C
    int32_t m_blending = 0;                // +0x160
    int32_t m_page = -1;                   // +0x17C
    bool m_outlined = false;               // +0x180, its font's (text::Fonts::Named::value)
    uint32_t m_first_line = 0;             // +0x184
    int32_t m_glyphs = 0;                  // +0x190, in the lines that show
    int32_t m_glyphs_shown = -1;           // +0x194, below 0: all
    bool m_centered = false;               // +0x198, down its own height
    float m_text_size = 1;                 // ours alone: how large its glyphs are, by their own size

 private:
    // What a line draws with, beside its page's.
    struct Line {
        LineItem* m_item;                      // +0x44
        int32_t m_glyphs;                      // ours alone: the original asks the item
        float m_down = 0;                      // +0x28
        std::vector<PictureObject*> m_pictures;  // +0x30 of each mark; null for one that couldn't be made
    };

    void lay_out(bool only_if_on);         // @ 0x0050098C
    void make_items();                     // @ 0x0050062C
    void place_picture(const text::LabelMark& mark, PictureObject& item, const Line& line, float line_height);   // in 0x005021FC
    void free_pages();                     // @ 0x00503040
    float line_height();                   // in the label's own measure
    text::StageScale measure();            // its stage's, for glyphs of its size

    std::vector<text::LabelPage> m_pages;      // +0x164
    std::vector<std::vector<Line>> m_lines;    // ours alone: each page's, which holds them itself in the original
    int32_t m_items_stage = 0;                 // ours alone: the original has it in each line, +0x00
};

}  // namespace msr::game
