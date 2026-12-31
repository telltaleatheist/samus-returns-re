#include "game/menus/label_items.h"

#include "game/graphics/picture_object.h"
#include "game/graphics/screen_picture.h"
#include "game/menus/menu_calls.h"
#include "game/menus/sprite_sheet.h"

namespace msr::game {

PictureObject* put_picture_on(int32_t stage, const char* texture) { return make_picture_object(StringId(texture), stage); }
void take_off(PictureObject* item, int32_t stage) { delete_object(item, stage); }

namespace items {

void set_frame(PictureObject& item, const SpriteFrame& frame) { item.m_object.show_part({frame.u, frame.v}, {frame.width, frame.height}); }
void set_texture(PictureObject& item, const Texture& texture) {
    DrawnPicture& drawn = *item.m_object.m_item;
    drawn.m_width = texture.m_width, drawn.m_height = texture.m_height;
    drawn.picture()->m_texture = &texture;
}
void set_shown(PictureObject& item, bool shown) { item.m_object.set_on(shown); }
void set_order(PictureObject& item, int32_t order) { item.m_object.set_order(order); }
void set_blending(PictureObject& item, int32_t blending) { item.m_object.m_item->set_blending(blending); }
void set_place(PictureObject& item, const Vector2& at, float depth) { item.m_object.set_place({at.x, at.y, depth}); }
void set_angle(PictureObject& item, float angle) { item.m_object.set_angles({0, 0, angle}); }
void set_size(PictureObject& item, const Vector2& size) { item.m_object.set_size(size); }
void set_color(PictureObject& item, const Color& color) { color_picture_within(item.m_object.m_item->picture(), {color.r, color.g, color.b, color.a}); }

int32_t stage_of(const PictureObject& item) { return pass_of(item.m_marks); }
Vector2 texture_size(const PictureObject& item) {
    const DrawnPicture& drawn = *item.m_object.m_item;
    return {static_cast<float>(drawn.m_width), static_cast<float>(drawn.m_height)};
}
void set_turning(PictureObject& item, float turning) { item.m_object.m_item->m_turning = turning; }
void set_smooth(PictureObject& item, bool smooth) { set_picture_smooth(item.m_object.m_item->picture(), smooth); }
void set_shown_to(PictureObject& item, int32_t shown_to) { item.m_object.m_item->picture()->m_shown_to = static_cast<ShownTo>(shown_to); }
void set_per_eye(PictureObject& item, bool per_eye) { item.m_object.m_item->picture()->m_per_eye = per_eye; }
void set_beside(PictureObject& item, Beside beside) { item.m_object.m_item->picture()->m_beside = beside; }
void set_second_color(PictureObject& item, bool used) { game::set_second_color(item.m_object.m_item->picture(), used ? 0 : 1); }

}  // namespace items

}  // namespace msr::game
