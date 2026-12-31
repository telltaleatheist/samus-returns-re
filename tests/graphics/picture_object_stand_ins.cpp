// What test_picture_object.py has in place of the resources and the shaders' list. The harness can't lay their classes out, so they stand apart from its glue.
#include "game/graphics/picture_object.h"
#include "game/graphics/screen_picture.h"
#include "game/graphics/shader_list.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/model.h"
#include "game/resource/particle_file.h"

using namespace msr;

void note_load(const char* name, int group, int kind);
void note_use(const char* what);

namespace {
const game::Texture* given_texture;
resource::GraphicsResource* given_file;
}

namespace msr::resource {
TextureFile::TextureFile(file::Bytes) : texture_(given_texture), width_(64), height_(32) {}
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
Resource* ResourceManager::load(const StringId& name, Group group, uint8_t kind, std::span<const StringId>) {
    note_load(name.c_str(), int(group), kind);
    return given_file;
}
int ResourceManager::give_back(Resource*) {
    note_use("give back");
    return 0;
}
}  // namespace msr::resource

namespace msr::game {
ShaderFile::~ShaderFile() {}
ShaderList* g_shader_list;
ShaderList::~ShaderList() = default;
}  // namespace msr::game

void start_resources(const game::Texture* texture, bool there) {
    static resource::ResourceManager resources(nullptr);
    static file::Registry devices;
    static game::ShaderList shaders(devices, resources);
    game::g_shader_list = &shaders;
    given_texture = texture;
    delete given_file;
    static int* volatile spare;
    if (!texture) spare = new int;                                  // as many blocks as with one
    given_file = there ? new resource::GraphicsResource({}, StringId("a")) : nullptr;
}

// The files and the picture that an object has are this side's own: noted, and taken from it.
void take_parts(game::PictureObject& held) {
    game::PictureInPass& object = held.m_object;
    if (held.m_file && held.m_file == given_file) note_use(held.m_file->uses() == 1 ? "file" : "file, uses are wrong");
    if (object.m_item->m_file && object.m_item->m_file == given_file) note_use("item's file");
    note_use(object.m_item->picture()->m_texture ? "texture" : "no texture");
    object.m_item->m_drawn = nullptr;
    held.m_file = object.m_item->m_file = nullptr;
}
void give_file(game::PictureInPass& object) { object.m_item->m_file = given_file; }
