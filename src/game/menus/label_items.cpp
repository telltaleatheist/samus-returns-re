#include "game/menus/label_items.h"

namespace msr::game::items {

LineItem* make_line(int32_t, const text::Font&) { return nullptr; }
void delete_line(LineItem*, int32_t) {}
void set_text(LineItem&, std::u16string_view) {}
void set_shown(LineItem&, bool) {}
void set_order(LineItem&, int32_t) {}
void set_glyphs_shown(LineItem&, int32_t) {}
void set_look(LineItem&, uint8_t) {}
void set_blending(LineItem&, int32_t) {}
void set_place(LineItem&, const Vector2&, float, const Vector2&) {}
void set_color(LineItem&, const Color&) {}

PictureItem* make_picture(int32_t, const char*) { return nullptr; }
void delete_picture(PictureItem*, int32_t) {}
void set_frame(PictureItem&, const SpriteFrame&) {}
void set_shown(PictureItem&, bool) {}
void set_order(PictureItem&, int32_t) {}
void set_blending(PictureItem&, int32_t) {}
void set_place(PictureItem&, const Vector2&, float) {}
void set_angle(PictureItem&, float) {}
void set_size(PictureItem&, const Vector2&) {}
void set_color(PictureItem&, const Color&) {}

}  // namespace msr::game::items
