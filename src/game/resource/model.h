// A loaded model: its vertices, indices and textures ready to be drawn with, and all that its file says. docs/models.md.
#pragma once
#include <array>
#include <vector>

#include "game/graphics/texture_pool.h"
#include "game/graphics/vertex_format.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/model_file.h"

namespace msr::resource {

// 0x10 bytes. The textures, shaders and animation are resources that the model's own holds.
class Model {
 public:
    Model(GraphicsResource* resource, const StringId& name);   // 0x54F7A4, 0x54F248
    ~Model();                                                  // 0x54F7B8, 0x54F6F8: once the resource has given back what it held
    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;

    using Textures = std::array<const game::Texture*, 3>;      // null: the material has none there, or it couldn't be loaded

    const ModelFile& file() const { return file_; }
    // Each as long as the file's list of that name. The original keeps these in the file.
    const std::vector<game::VertexFormat*>& vertices() const { return vertices_; }
    const std::vector<game::IndexBuffer*>& indices() const { return indices_; }
    const std::vector<Textures>& textures() const { return textures_; }       // by material
    const std::vector<Matrix>& transforms() const { return transforms_; }
    GraphicsResource* animation() const       { return animation_; }          // of the same name; null: none

 private:
    // +0x00 not kept, 1 byte: whether it is made
    ModelFile file_;                               // +0x04
    // +0x08 not kept, 4 bytes: the resource
    std::vector<game::VertexFormat*> vertices_;
    std::vector<game::IndexBuffer*> indices_;
    std::vector<Textures> textures_;
    std::vector<Matrix> transforms_;
    GraphicsResource* animation_ = nullptr;        // +0x0C
};

Model::Textures hold_material(GraphicsResource& resource, const ModelMaterial& material);   // @ 0x0057A5D4, its shader and its textures
void drop_material(const ModelMaterial& material);                                          // @ 0x0057A800

}  // namespace msr::resource
