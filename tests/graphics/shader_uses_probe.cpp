// Our list of shaders on the requests of shader_uses.py, which has the original's side. stdin: a command to a line; stdout: every
// shader and every loaded file with their uses, after each.
#include <cstdio>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "game/file/pack_manager.h"
#include "game/graphics/shader_list.h"
#include "game/resource/resource_manager.h"

using namespace msr;
using namespace msr::game;

namespace {

struct Cartridge : file::Storage {
    std::map<std::string, std::vector<uint8_t>> files;
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override {
        std::printf("opens rom:/%s\n", path.c_str());
        const auto it = files.find(path);
        if (it == files.end()) return file::Status::NotFound;
        *out = it->second;
        return file::Status::Ok;
    }
    file::Status size(const std::string& path, uint64_t* out) override {
        std::printf("opens rom:/%s\n", path.c_str());
        const auto it = files.find(path);
        if (it == files.end()) return file::Status::NotFound;
        *out = it->second.size();
        return file::Status::Ok;
    }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

struct Save : Cartridge {};

}  // namespace

int main() {
    std::unique_ptr<Cartridge> rom, save;
    std::unique_ptr<file::Files> files;
    std::unique_ptr<resource::ResourceManager> resources;
    std::unique_ptr<ShaderList> shaders;
    std::map<int, Shader*> held;
    std::vector<std::string> names;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what, name;
        words >> what;
        if (what == "new") {
            shaders.reset(), resources.reset(), files.reset();
            held.clear(), names.clear();
            rom = std::make_unique<Cartridge>(), save = std::make_unique<Save>();
        } else if (what == "name") {
            words >> name, names.push_back(name);
        } else if (what == "file") {
            std::string where, kind, hex;
            words >> where >> name >> kind >> hex;
            std::vector<uint8_t>& data = rom->files[name];
            for (size_t i = 0; i + 1 < hex.size(); i += 2) data.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
        } else if (what == "boot") {
            files = file::start_files(rom.get(), save.get());
            std::printf("table %d\n", files->table_read);
        } else if (what == "shaders") {
            resources = resource::start_resources(&files->devices);
            shaders = std::make_unique<ShaderList>(files->devices, *resources);
        } else {
            int slot = 0;
            if (what == "material" || what == "shader") {
                words >> name >> slot;
                held[slot] = what == "shader" ? shaders->ask(name) : shaders->read_material(name);
                std::printf("answers %d\n", held[slot] ? held[slot]->m_number : 0);
            } else if (what == "return") {
                words >> slot;
                shaders->give_back(held[slot]);
            } else if (what == "destroy") {
                shaders->destroy_unused();
            }
        }
        if (!shaders) continue;
        for (const std::string& one : names) {
            const StringId id(one.c_str());
            if (const Shader* const shader = shaders->find(id)) std::printf("shader %s %d %d\n", one.c_str(), shader->m_number, shader->m_uses);
            if (const resource::Resource* const file = resources->find(id.hash())) std::printf("resource %s %d\n", one.c_str(), file->uses());
        }
    }
    return 0;
}
