// What our resource manager does where the original has the renderer's maker, and where boot leaves it (docs/resources.md).
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "game/file/pack_manager.h"
#include "game/resource/resource_manager.h"

using namespace msr;
using namespace msr::resource;

namespace {
int failed = 0;
void check(bool good, const char* what) {
    if (!good) std::printf("FAIL: %s\n", what), ++failed;
}

struct Cartridge : file::Storage {
    std::map<std::string, std::vector<uint8_t>> files;
    std::vector<std::string> asked;
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override {
        asked.push_back(path);
        const auto it = files.find(path);
        if (it == files.end()) return file::Status::NotFound;
        *out = it->second;
        return file::Status::Ok;
    }
    file::Status size(const std::string&, uint64_t*) override { return file::Status::NotFound; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};
}  // namespace

int main() {
    Cartridge rom, save;
    rom.files = {{"wall.bctex", {1}}, {"system.bshdat", {2, 3}}, {"maps/textures/floor.bctex", {4}}, {"fb/door.bctex", {5}}};
    const auto files = file::start_files(&rom, &save);
    const auto resources = start_resources(&files->devices);

    check(!resources->load(StringId("wall.bctex"), Group::Graphics, kShader) && resources->refused() == 1 && resources->count() == 0,
          "a texture isn't given as loaded while nothing makes one, and it is counted");
    Resource* const shader = resources->load(StringId("system.bshdat"), Group::Graphics, kShader);
    check(shader && shader->bytes().size() == 2 && shader->kind() == kShader && resources->refused() == 1, "a shader's file is");

    Resource* const floor = resources->load(StringId("floor.bctex"), Group::Plain, kPlain);
    check(floor && floor->name() == name_hash("maps/textures/floor.bctex"), "boot leaves the folder maps/textures/");
    check(resources->load(StringId("maps/textures/floor.bctex"), Group::Plain, kPlain) == floor && floor->uses() == 2, "by its whole name it is the same one");
    check(resources->give_back(floor) == 1 && resources->count() == 2 && resources->give_back(floor) == 0 && resources->count() == 1, "given back twice, it is gone");

    const StringId here[] = {StringId("fb/"), StringId("fa/")};
    rom.asked.clear();
    Resource* const door = resources->load(StringId("door.bctex"), Group::Plain, kPlain, here);
    check(door && rom.asked == std::vector<std::string>{"door.bctex", "fa/door.bctex", "fb/door.bctex"}, "of the folders given, the last is tried first");
    rom.asked.clear();
    check(!resources->load(StringId("none.bctex"), Group::Plain, kPlain) && rom.asked == std::vector<std::string>{"none.bctex", "maps/textures/none.bctex"},
          "they are gone after that load");
    rom.asked.clear();
    check(!resources->load(StringId("none.bcmdl"), Group::Plain, kPlain) && rom.asked.size() == 1, "only textures are looked for in folders");

    if (!failed) std::printf("resources: 8 checks\n");
    return failed != 0;
}
