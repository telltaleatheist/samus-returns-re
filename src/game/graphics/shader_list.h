// The game's shaders by name, their files, and who uses them. docs/graphics.md, "The list of shaders".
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
namespace msr::resource {
class Resource;
class ResourceManager;
}

namespace msr::game {

struct DrawerNumbers;

// @ 0x00172994
struct Shader {
    static constexpr uint32_t k3dsSize = 0x34;

    resource::Resource* m_resource; // +0x04
    int32_t m_uses;                 // +0x18, how many asked and didn't give it back
    uint32_t m_wants;               // +0x1C, what picks one of the file's programs
    int32_t m_program;              // +0x20
    ShaderFile* m_file;             // +0x24
    int32_t m_number;               // +0x28, from 1, in the order they were added
    const DrawerNumbers* m_numbers; // +0x2C, null until it is first chosen
    bool m_ready;                   // +0x30
};

VertexProgram* program_of(const Shader& shader);                        // @ 0x001BDC8C
const ProgramNumber* number_of(const Shader& shader, uint32_t id);      // @ 0x001BDFE8
const ProgramNumber* number_named(const Shader& shader, const char* name);   // @ 0x001E560C

class ShaderList {
 public:
    ShaderList(file::Registry& devices, resource::ResourceManager& resources) : devices_(&devices), resources_(&resources) {}
    ~ShaderList();                                          // gives back what read_materials() took, and what nobody uses. The original's list is never destroyed
    ShaderList(const ShaderList&) = delete;
    ShaderList& operator=(const ShaderList&) = delete;
    void read_materials();                                  // @ 0x001129E8 and 0x0013E284: the files whose names begin with mp_
    Shader* read_material(const std::string& name);         // one of them, kept by its name alone
    // A shader named by its file's path, read when it is first asked for. Null when neither it nor "error" can be read. Each
    // asking loads the file once more, so whoever asks gives back once for each.
    Shader* ask(const std::string& name);                   // @ 0x001D514C
    void give_back(Shader* shader);                         // @ 0x00584004, its start, with 0x00193E68
    // A model's material: `user` loads the shader's file and holds it, and the shader is kept by its name alone. drop() is
    // the other half, once the user has given the file back.
    void hold_for(resource::Resource& user, const std::string& name);   // the start of 0x0057A5D4
    void drop(const std::string& name);                     // @ 0x00193E68: one use less, if there is one
    void destroy_unused();                                  // @ 0x00153B98: those nobody uses any more
    Shader* find(const StringId& name) const;               // @ 0x001D95E4

    resource::ResourceManager& resources() const { return *resources_; }

    Shader* m_current = nullptr;                            // the original's at 0x04 of *0x0076F334

 private:
    Shader* add(const StringId& name, resource::Resource* file);   // @ 0x00193B78, for what load() answered
    std::string path_of(const std::string& name) const;     // @ 0x0019E2B8
    resource::Resource* load(const std::string& path);
    bool read(const std::string& path, resource::Resource* file);
    void drop(Shader* shader);
    void give_back(resource::Resource* file);

    file::Registry* devices_;
    resource::ResourceManager* resources_;
    std::unordered_map<uint32_t, std::unique_ptr<Shader>> shaders_;   // by their names' hashes
    std::vector<std::unique_ptr<Shader>> unused_;
    std::vector<Shader*> materials_;                                  // what read_materials() took, once for each file
    int32_t next_number_ = 1;                                         // the original's at 0x38
    std::unordered_map<uint32_t, ShaderFile*> read_;                  // what is loaded now, by the resources' names
    std::vector<std::unique_ptr<ShaderFile>> files_;                  // all there ever were: the program chosen last may be from one given back
};

extern ShaderList* g_shader_list;   // the original's is at *0x0076F334

}  // namespace msr::game
