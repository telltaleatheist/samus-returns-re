#include "game/graphics/held_billboards.h"

#include <memory>

#include "game/graphics/scene_layers.h"
#include "game/graphics/shader_list.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/resource_manager.h"

namespace msr::game {

HeldBillboards::~HeldBillboards() {
    if ((m_marks & kNoPass) != kNoPass) take_from_pass(m_marks, m_object);
    if (m_file) m_file->manager().give_back(m_file);
}

HeldBillboards* hold_billboards(const StringId& texture, int32_t pass) {
    auto held = std::make_unique<HeldBillboards>();
    held->m_object.m_item->make_material();
    if (!texture.empty()) {
        held->m_file = g_shader_list->resources().load(texture, resource::Group::Graphics, uint8_t(held->m_marks >> 16));
        if (!held->m_file) return nullptr;
        const auto* const graphics = dynamic_cast<const resource::GraphicsResource*>(held->m_file);   // 0x00587078
        if (const resource::TextureFile* const file = graphics ? graphics->texture_file() : nullptr) held->m_object.m_item->set_picture(file->texture());
    }
    put_in_pass(held->m_marks, held->m_object, pass);
    return held.release();
}

}  // namespace msr::game
