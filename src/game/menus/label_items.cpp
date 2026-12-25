#include "game/menus/label_items.h"

#include "game/menus/menu_calls.h"

namespace msr::game {

PictureItem* put_picture_on(int32_t, const char*) { return nullptr; }
void take_off(PictureItem*, int32_t) {}

namespace items {

void set_frame(PictureItem&, const SpriteFrame&) {}
void set_shown(PictureItem&, bool) {}
void set_order(PictureItem&, int32_t) {}
void set_blending(PictureItem&, int32_t) {}
void set_place(PictureItem&, const Vector2&, float) {}
void set_angle(PictureItem&, float) {}
void set_size(PictureItem&, const Vector2&) {}
void set_color(PictureItem&, const Color&) {}

}  // namespace items

}  // namespace msr::game
