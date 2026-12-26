#include "game/resource/model.h"

#include <string>

#include "game/graphics/shader_list.h"

namespace msr::resource {

namespace {

uint32_t bytes_of(uint32_t numbers) {   // @ 0x0054AF10
    const uint32_t kind = numbers & 0xFFFF, count = numbers >> 16;
    return kind == 1 ? count * 2 : kind == 2 || kind == 3 ? count * 4 : 0;
}

GraphicsResource* hold(GraphicsResource* resource, const std::string& name, uint8_t kind) {
    return dynamic_cast<GraphicsResource*>(resource->hold(StringId(name.c_str()), Group::Graphics, kind));
}

}  // namespace

Model::Textures hold_material(GraphicsResource& resource, const ModelMaterial& material) {
    if (game::g_shader_list)
        game::g_shader_list->hold_for(resource, material.shader);
    Model::Textures textures{};
    for (size_t i = 0; i < 3; ++i) {
        const StringId name(material.textures[i].name);
        if (name == StringId() || !material.textures[i].there)
            continue;
        const GraphicsResource* texture = hold(&resource, std::string(name.c_str()) + ".bctex", kTexture);
        if (!texture)
            texture = hold(&resource, "system/engine/textures/debug.bctex", kTexture);
        if (texture && texture->texture_file())
            textures[i] = texture->texture_file()->texture();
    }
    return textures;
}

void drop_material(const ModelMaterial& material) {
    if (game::g_shader_list)   // FIX (A): the original's list is never destroyed
        game::g_shader_list->drop(material.shader);
}

Model::Model(GraphicsResource* resource, const StringId& name) : file_(resource->bytes()) {
    for (const ModelVertices& from : file_.vertices()) {
        const bool interleaved = from.flags & game::kInterleaved;
        game::VertexFormat* const format = game::make_vertices(from.bytes, interleaved ? from.data : nullptr, from.flags);
        for (const ModelVertices::Attribute& a : from.attributes) {
            game::set_attribute(format, a.use, a.offset, a.numbers, interleaved ? nullptr : from.data + a.offset, from.count * bytes_of(a.numbers));
            game::settle_vertices(format);
        }
        vertices_.push_back(format);
    }
    for (const ModelIndices& from : file_.indices()) {
        game::IndexBuffer* const buffer = game::make_indices(from.count * 4, from.data, from.flags);
        game::set_indices(buffer, from.count, from.numbers, from.data);
        indices_.push_back(buffer);
    }
    const std::string path = name.c_str();
    resource->manager().push_folder(StringId((path.substr(0, path.rfind('/')) + "/textures/").c_str()));
    for (const ModelMaterial& material : file_.materials())
        textures_.push_back(hold_material(*resource, material));
    resource->manager().pop_folder();
    for (const ModelTransform& t : file_.transforms())
        transforms_.push_back(place_turn_and_scale(t.place, t.angles, t.scale));
    if (file_.whole())
        animation_ = hold(resource, path.substr(0, path.rfind('.') + 1) + "bcskla", kShader);
}

Model::~Model() {
    for (game::VertexFormat* const format : vertices_)
        game::free_vertices(format);
    for (game::IndexBuffer* const buffer : indices_)
        game::free_indices(buffer);
    for (const ModelMaterial& material : file_.materials())
        drop_material(material);
}

}  // namespace msr::resource
