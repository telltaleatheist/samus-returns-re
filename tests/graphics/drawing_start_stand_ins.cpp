// What test_drawing_start.py has in place of the resources and the shaders' list. The harness can't lay their classes out, so they stand apart from its glue.
#include "game/graphics/drawing_start.h"
#include "game/graphics/picture_effects.h"
#include "game/graphics/shader_list.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/model.h"
#include "game/resource/particle_file.h"

using namespace msr;

void note_load(const char* name, int group, int kind);
void note_shader(const char* name);

namespace {
const game::Texture* given_texture;
resource::Resource* given_file;
}

namespace msr::resource {
TextureFile::TextureFile(file::Bytes) : texture_(given_texture) {}
TextureFile::~TextureFile() {}
GraphicsResource::GraphicsResource(file::FilePtr file, const StringId& name)
    : Resource(std::move(file), name), texture_file_(given_texture ? new TextureFile({}) : nullptr), type_(given_texture ? GraphicsType::Texture : GraphicsType::Font) {}
GraphicsResource::~GraphicsResource() = default;
bool GraphicsResource::prepare(const StringId&) { return true; }
bool GraphicsResource::release() { return true; }
Model::~Model() = default;
Particles::~Particles() = default;
bool Resource::prepare(const StringId&) { return true; }
bool Resource::release() { return true; }
Resource* make_graphics_resource(file::FilePtr, const StringId&, uint8_t) { return nullptr; }
Resource* ResourceManager::load(const StringId& name, Group group, uint8_t kind, std::span<const StringId>) {
    note_load(name.c_str(), int(group), kind);
    return given_file;
}
int ResourceManager::give_back(Resource*) { return 0; }
}  // namespace msr::resource

namespace msr::game {
void start_lights() {}
PictureEffects g_picture_effects;
void PictureEffects::start() {}
void PictureEffects::end() {}
void choose_picture_effect(PictureEffect) {}
ShaderFile::~ShaderFile() {}
ShaderList* g_shader_list;
Shader* ShaderList::read_material(const std::string& name) {
    note_shader(name.c_str());
    return nullptr;
}
ShaderList::~ShaderList() = default;
Shader* ShaderList::find(const StringId&) const { return nullptr; }
void ShaderList::give_back(Shader*) {}
}  // namespace msr::game

// `whole`: the whole start, else the sign alone. Answers the file it was given.
const void* start_with(game::Drawer& drawer, const game::Texture* texture, bool whole) {
    given_texture = texture;
    static resource::GraphicsResource* file;
    delete file;
    given_file = file = new resource::GraphicsResource({}, StringId("a"));
    resource::ResourceManager resources(nullptr);
    file::Registry devices;
    if (whole)
        game::start_drawer(drawer, devices, resources);
    else
        game::make_home_sign(drawer, resources);
    return file;
}
