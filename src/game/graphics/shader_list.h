// The game's shaders by name, and where their files come from.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "game/base/string_id.h"
#include "game/graphics/shader_file.h"

namespace msr::file {
class Registry;
}

namespace msr::game {

struct DrawerNumbers;

// @ 0x00172994
struct Shader {
    static constexpr uint32_t k3dsSize = 0x34;

    uint32_t m_wants;               // +0x1C, what picks one of the file's programs
    int32_t m_program;              // +0x20
    ShaderFile* m_file;             // +0x24
    int32_t m_number;               // +0x28, from 1, in the order they were added
    const DrawerNumbers* m_numbers; // +0x2C, null until it is first chosen
    bool m_ready;                   // +0x30
};

VertexProgram* program_of(const Shader& shader);                        // @ 0x001BDC8C
const ProgramNumber* number_of(const Shader& shader, uint32_t id);      // @ 0x001BDFE8

class ShaderList {
 public:
    explicit ShaderList(file::Registry& files) : files_(&files) {}
    void read_materials();                                  // @ 0x001129E8 and 0x0013E284: the files whose names begin with mp_
    // A shader named by its file's path, read when it is first asked for. Null when neither it nor "error" can be read.
    Shader* ask(const std::string& name);                   // @ 0x001D514C
    Shader* add(const StringId& name, ShaderFile* file);    // @ 0x00193B78
    Shader* find(const StringId& name) const;               // @ 0x001D95E4

    Shader* m_current = nullptr;                            // the original's at 0x04 of *0x0076F334

 private:
    std::string path_of(const std::string& name) const;     // @ 0x0019E2B8
    ShaderFile* read(const std::string& path);

    file::Registry* files_;
    std::unordered_map<uint32_t, std::unique_ptr<Shader>> shaders_;   // by their names' hashes
    std::unordered_map<std::string, std::unique_ptr<ShaderFile>> read_;
};

}  // namespace msr::game
