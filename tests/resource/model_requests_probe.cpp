// Our models on the requests of tests/resource/model_requests.py, which has the original's side. stdin: a command to a line; stdout:
// what each answers, then what is loaded and what was made of each model.
#include <cstdio>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "game/file/pack_manager.h"
#include "game/graphics/shader_list.h"
#include "game/resource/model.h"

#include "printing_cartridge.h"

using namespace msr;

namespace {

std::unique_ptr<Cartridge> rom, save;
std::unique_ptr<file::Files> files;
std::unique_ptr<resource::ResourceManager> resources;
std::vector<std::string> names;

resource::Resource* named(const std::string& name) { return const_cast<resource::Resource*>(resources->find(name_hash(name))); }

// Whose file a texture is in.
std::string owner(const game::Texture* texture) {
    for (const std::string& name : names) {
        const auto* const one = dynamic_cast<const resource::GraphicsResource*>(named(name));
        if (one && one->texture_file() && one->texture_file()->texture() == texture)
            return name;
    }
    return "nobody";
}

void show_model(const resource::GraphicsResource& one, const std::string& name) {
    const resource::Model& model = *one.model();
    const uint8_t* const base = one.bytes().data();
    const auto from = [base](const void* at) { return at ? static_cast<const uint8_t*>(at) - base : -1; };
    std::printf("model %s %08x\n", name.c_str(), model.animation() ? model.animation()->name() : 0);
    for (const game::VertexFormat* const v : model.vertices()) {
        std::printf("vertices %td %u %u %u %u %d", from(v->m_data), v->m_count, v->m_bytes, v->m_flags, v->m_uses, v->m_moved);
        for (int use = 0; use < game::kVertexUses; ++use)
            if (const game::VertexAttribute* const a = v->m_attributes[use])
                std::printf(" [%d %td %u %d]", use, from(a->m_data), a->m_bytes, a->m_numbers);
        std::printf("\n");
    }
    for (const game::IndexBuffer* const i : model.indices())
        std::printf("indices %td %u %u %d %u %u\n", from(i->m_indices), i->m_bytes, i->m_count, i->m_kind, i->m_flags, i->m_held);
    for (const auto& textures : model.textures()) {
        std::printf("textures");
        for (const game::Texture* const texture : textures)
            std::printf(" %s", texture ? owner(texture).c_str() : "-");
        std::printf("\n");
    }
    for (const Matrix& place : model.transforms()) {
        std::printf("transform ");
        for (size_t i = 0; i < sizeof place; ++i)
            std::printf("%02x", reinterpret_cast<const uint8_t*>(&place)[i]);
        std::printf("\n");
    }
}

void show() {
    for (const std::string& name : names) {
        if (const game::Shader* const shader = game::g_shader_list->find(StringId(name.c_str())))
            std::printf("shader %s %d %d\n", name.c_str(), shader->m_number, shader->m_uses);
        const resource::Resource* const one = named(name);
        if (!one)
            continue;
        std::printf("resource %s %d %d", name.c_str(), one->uses(), one->kind());
        for (const auto& held : one->held())
            std::printf(" %08x:%d", held.resource->name(), held.uses);
        std::printf("\n");
        if (const auto* const graphics = dynamic_cast<const resource::GraphicsResource*>(one); graphics && graphics->model())
            show_model(*graphics, name);
    }
}

}  // namespace

int main() {
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what, name;
        words >> what;
        if (what == "new") {
            delete std::exchange(game::g_shader_list, nullptr);
            resources.reset();
            files.reset();
            names.clear();
            rom = std::make_unique<Cartridge>("rom:/");
            save = std::make_unique<Cartridge>("data:/");
        } else if (what == "file") {
            std::string where, kind, hex;
            words >> where >> name >> kind >> hex;
            std::vector<uint8_t> data;
            for (size_t i = 0; i + 1 < hex.size(); i += 2)
                data.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
            rom->files[name] = {kind, std::move(data)};
        } else if (what == "name") {
            words >> name;
            names.push_back(name);
        } else if (what == "boot") {
            files = file::start_files(rom.get(), save.get());
            std::printf("table %d\n", files->table_read);
        } else if (what == "models") {
            game::g_texture_pool.restart();
            resources = resource::start_resources(&files->devices);
            resources->set_maker(resource::Group::Graphics, resource::make_graphics_resource);
            game::g_shader_list = new game::ShaderList(files->devices, *resources);
        } else if (what == "load") {
            words >> name;
            const resource::Resource* const one = resources->load(StringId(name.c_str()), resource::Group::Graphics, resource::kPlain);
            std::printf("loaded %08x\n", one ? one->name() : 0);
        } else if (what == "give") {
            words >> name;
            std::printf("left %d\n", resources->give_back(named(name)));
        } else if (what == "destroy") {
            game::g_shader_list->destroy_unused();
        }
        if (game::g_shader_list)
            show();
    }
    return 0;
}
