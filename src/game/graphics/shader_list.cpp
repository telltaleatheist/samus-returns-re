#include "game/graphics/shader_list.h"

#include "game/file/devices.h"

namespace msr::game {
namespace {

const std::string kFolder = "system/shd/", kEnding = "_ctr.bshdat";

}  // namespace

VertexProgram* program_of(const Shader& shader) { return shader.m_file ? shader.m_file->program(shader.m_program) : nullptr; }

const ProgramNumber* number_of(const Shader& shader, uint32_t id) { return shader.m_file ? shader.m_file->number(id, shader.m_program) : nullptr; }

void ShaderList::read_materials() {
    for (const std::string& file : files_->files("rom:system/shd")) {
        if (!file.starts_with("mp_") || !file.ends_with(kEnding))
            continue;
        const std::string name = file.substr(0, file.size() - kEnding.size());
        add(StringId(name.c_str()), read(path_of(name)));
    }
}

Shader* ShaderList::ask(const std::string& name) {
    const std::string path = path_of(name);
    const StringId id(path.c_str());
    add(id, read(path));
    return find(id);
}

Shader* ShaderList::add(const StringId& name, ShaderFile* file) {
    if (!file)
        return nullptr;
    std::unique_ptr<Shader>& shader = shaders_[name.hash()];
    if (!shader)
        shader.reset(new Shader{0, static_cast<int32_t>(file->program_for(0)), file, static_cast<int32_t>(shaders_.size()), nullptr, true});
    return shader.get();
}

Shader* ShaderList::find(const StringId& name) const {
    const auto found = shaders_.find(name.hash());
    return found == shaders_.end() ? nullptr : found->second.get();
}

std::string ShaderList::path_of(const std::string& name) const {
    const std::string path = kFolder + name + kEnding;
    file::Info info;
    return files_->info(path, &info) && info.exists ? path : kFolder + "error" + kEnding;
}

// Straight from the file devices, where the original asks the resource manager (0x001B17B8).
ShaderFile* ShaderList::read(const std::string& path) {
    std::unique_ptr<ShaderFile>& kept = read_[path];
    file::FilePtr file;
    if (!kept && files_->open_file(path, &file) && file) {
        const size_t name = path.find_last_of('/') + 1;
        const file::Bytes bytes = file->bytes();
        kept = ShaderFile::read(path.substr(name, path.find('.', name) - name), {bytes.begin(), bytes.end()});
    }
    return kept.get();
}

}  // namespace msr::game
