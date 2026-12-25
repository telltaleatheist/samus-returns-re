#include "game/graphics/picture_object.h"

#include "crt/arm_float.h"
#include "game/graphics/screen_picture.h"
#include "game/graphics/shader_list.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/resource_manager.h"

namespace msr::game {

using crt::canonical;

PictureInPass::PictureInPass() : m_item(new DrawnPicture) { m_can_be_unseen = false; }

PictureInPass::~PictureInPass() {
    PictureInPass::stop();
    delete m_item;
}

void PictureInPass::stop() {
    if (m_item->m_file) g_shader_list->resources().give_back(m_item->m_file);
    m_item->m_file = nullptr;
    free_picture(m_item->picture());
    m_item->m_drawn = nullptr;
}

void PictureInPass::show_file(resource::Resource* from) {
    free_picture(m_item->picture());
    ScreenPicture* const picture = make_picture(nullptr);
    m_item->m_drawn = picture;
    if (!from) return;
    from->add_use();
    m_item->m_file = from;
    const auto* const graphics = dynamic_cast<const resource::GraphicsResource*>(from);
    const resource::TextureFile* const file = graphics ? graphics->texture_file() : nullptr;
    if (!file || !file->texture()) return;
    m_item->m_width = file->width();
    m_item->m_height = file->height();
    picture->m_texture = file->texture();
}

void DrawnPicture::show_part(const Vector2& from, const Vector2& size) {
    const auto corner = [this](int which, float x, float y) { set_picture_corner(picture(), which, {canonical(x), canonical(y)}); };
    corner(0, from.x, from.y);
    corner(2, from.x + 0.0f, from.y + size.y);
    corner(3, from.x + size.x + 0.0f, from.y + 0.0f + size.y);
    corner(1, from.x + size.x, from.y + 0.0f);
}

void DrawnPicture::set_blending(int32_t blending) {
    m_blending = blending;
    if (blending == 0) set_picture_blending(picture(), 0, 6, 7);
    if (blending == 1) set_picture_blending(picture(), 0, 6, 1);
}

void PictureInPass::step(float) {
    if (!m_on) return;
    if (m_moved) {
        m_moved = false;
        game::place_picture(m_item->picture(), product(m_place.matrix(), m_size));
    }
    if (m_refilled) {
        fill_picture(m_item->picture());
        m_refilled = false;
    }
}

void PictureInPass::set_place(const Vector3& place) {
    if (m_place.move_to(place)) m_moved = m_refilled = true;
}

void PictureInPass::set_angles(const Vector3& angles) {
    if (m_place.turn_to(angles)) m_moved = true;
}

void PictureInPass::set_size(const Vector2& size) {
    m_size = scale_matrix(size.x, size.y, 1);
    m_moved = true;
}

void PictureInPass::show_part(const Vector2& from, const Vector2& size) {
    m_item->show_part(from, size);
    m_refilled = true;
}

PictureObject::~PictureObject() {
    m_object.stop();
    if (m_file) g_shader_list->resources().give_back(m_file);
}

PictureObject* make_picture_object(const StringId& texture, int32_t pass) {
    auto* const object = new PictureObject;
    if (!texture.empty()) {
        object->m_file = g_shader_list->resources().load(texture, resource::Group::Graphics, uint8_t(object->m_marks >> 16));
        if (!object->m_file) {
            delete object;
            return nullptr;
        }
    }
    object->m_object.show_file(object->m_file);
    put_in_pass(object->m_marks, object->m_object, pass);
    return object;
}

void delete_object(PictureObject* object, int32_t pass) { delete_held(object, pass); }

}  // namespace msr::game
