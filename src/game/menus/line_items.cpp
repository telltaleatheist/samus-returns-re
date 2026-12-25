// The lines of text of labels and CText, in the pass that their stage draws in. The pictures are apart.
#include "game/graphics/text_object.h"
#include "game/menus/label_items.h"
#include "game/menus/menu_calls.h"

namespace msr::game {

// @ 0x00449774, and its font as in 0x004FFD78
LineItem* put_text_on(int32_t stage, const text::Font& font) {
    auto* const item = new LineItem;
    put_in_pass(item->m_marks, item->m_object, stage);
    item->m_object.m_text.set_font(font);
    return item;
}

void take_off(LineItem* item, int32_t stage) { delete_held(item, stage); }   // @ 0x00449AD0

namespace items {

void set_text(LineItem& item, std::u16string_view text) { item.m_object.m_text.set_text(text); }
void set_shown(LineItem& item, bool shown) { item.m_object.set_on(shown); }
void set_order(LineItem& item, int32_t order) { item.m_object.set_order(order); }
void set_glyphs_shown(LineItem& item, int32_t count) { item.m_object.m_text.set_glyphs_shown(count); }
void set_outline(LineItem& item, uint8_t outline) { item.m_object.m_text.m_outline = outline; }
void set_blending(LineItem& item, int32_t blending) { item.m_object.m_text.set_blending(blending); }
void set_place(LineItem& item, const Vector2& at, float depth, const Vector2& scale) {
    item.m_object.m_text.set_place(at, depth);
    item.m_object.m_text.set_scale(scale);
}
void set_color(LineItem& item, const Color& color) { item.m_object.m_text.set_color(color); }

}  // namespace items

}  // namespace msr::game
