#include "game/graphics/picture_object.h"

#include "game/graphics/screen_picture.h"
#include "game/graphics/shader_list.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/resource_manager.h"

namespace msr::game {

PictureInPass::PictureInPass() : m_item(new DrawnPicture) {}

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
