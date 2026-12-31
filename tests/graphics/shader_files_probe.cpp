// Shader files as our program reads them, for shader_files.py. Without arguments the files come from stdin, each after its
// size; with a dump and an empty folder for saves, the program's own list of shaders is filled from the dump.
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "game/file/pack_manager.h"
#include "game/graphics/shader_list.h"
#include "game/resource/resource_manager.h"
#include "platform/fs/storages.h"

using namespace msr;
using namespace msr::game;

namespace {

void print(const ProgramNumber& n) { std::printf(" %d:%d:%d", n.m_kind, n.m_place, n.m_last); }

void print(ShaderFile& file) {
    for (int which = -1; file.program(which); ++which) {
        const VertexProgram& program = *file.program(which);
        std::printf("program %d %s", which, program.m_shader->m_file);
        for (uint32_t id = 0; id < 0x440; ++id)
            if (const ProgramNumber* n = file.number(id, which))
                std::printf(" %u", id), print(*n);
        std::printf(" inputs");
        for (const ProgramNumber& n : program.m_shader->m_inputs)
            if (n.m_name) print(n);
            else std::printf(" -");
        std::printf(" pixels %u %u", program.m_pixels->m_light_setup, program.m_pixels->m_stage_count);
        for (uint32_t i = 0; i < program.m_pixels->m_stage_count; ++i)
            std::printf(" %u:%u", program.m_pixels->m_stages[i].m_color_combine, program.m_pixels->m_stages[i].m_color);
        std::printf("\n");
    }
    std::printf("wants");
    for (uint32_t wants = 0; wants < 64; ++wants) std::printf(" %u", file.program_for(wants));
    std::printf("\nend\n");
}

int from_dump(const char* dump, const char* folder) {
    std::string why;
    const auto rom = open_dump_files(dump, &why);
    if (!rom) return std::printf("%s\n", why.c_str()), 2;
    const auto saves = open_save_files(folder);
    const auto files = file::start_files(rom.get(), saves.get());
    const auto resources = resource::start_resources(&files->devices);
    auto list = std::make_unique<ShaderList>(files->devices, *resources);
    ShaderList& shaders = *list;
    shaders.read_materials();
    for (const std::string& name : files->devices.files("rom:system/shd")) {
        const std::string stem = name.substr(0, name.find("_ctr."));
        const Shader* const material = shaders.find(StringId(stem.c_str()));
        std::printf("%s %d %s\n", name.c_str(), material ? material->m_number : 0, material ? program_of(*material)->m_shader->m_file : "-");
    }
    const Shader* const asked = shaders.ask("pp_mixer");
    const Shader* const again = shaders.ask("pp_mixer");
    std::printf("asked %d %s %s\n", asked->m_number, program_of(*asked)->m_shader->m_file, asked == again ? "same" : "other");
    for (const char* const name : {"uTex0Matrix", "uTex1Matrix", "uTex0Pivot", "uTex1Pivot", "uTex9Matrix"}) {
        const ProgramNumber* const number = number_named(*asked, name);
        std::printf("%d ", number ? number->m_place : -1);
    }
    std::printf("named\n");
    std::printf("missing %s\n", shaders.ask("no_such_shader") ? "found" : "none");
    shaders.give_back(shaders.find(StringId("system/shd/pp_mixer_ctr.bshdat")));
    shaders.give_back(shaders.find(StringId("system/shd/pp_mixer_ctr.bshdat")));
    const auto loaded = [&] {
        int count = 0;
        for (const std::string& name : files->devices.files("rom:system/shd")) count += resources->find(StringId(("system/shd/" + name).c_str()).hash()) != nullptr;
        return count;
    };
    const int before = loaded();
    list.reset();
    std::printf("held %d, after it %d\n", before, loaded());
    return 0;
}

}  // namespace

int main(int count, char** arguments) {
    if (count == 3) return from_dump(arguments[1], arguments[2]);
    for (uint32_t size; std::fread(&size, 4, 1, stdin) == 1;) {
        std::vector<uint8_t> bytes(size);
        if (std::fread(bytes.data(), 1, size, stdin) != size) return 2;
        const auto file = ShaderFile::read("a_file", std::move(bytes));
        if (file) print(*file);
        else std::printf("refused\nend\n");
    }
    return 0;
}
