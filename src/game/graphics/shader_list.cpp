#include "game/graphics/shader_list.h"

#include <algorithm>

#include "game/file/devices.h"
#include "game/resource/resource_manager.h"

namespace msr::game {

ShaderList* g_shader_list = nullptr;
namespace {

const std::string kFolder = "system/shd/", kEnding = "_ctr.bshdat";

}  // namespace

VertexProgram* program_of(const Shader& shader) { return shader.m_file ? shader.m_file->program(shader.m_program) : nullptr; }

const ProgramNumber* number_named(const Shader& shader, const char* name) { return shader.m_file ? shader.m_file->number(name, shader.m_program) : nullptr; }
const ProgramNumber* number_of(const Shader& shader, uint32_t id) { return shader.m_file ? shader.m_file->number(id, shader.m_program) : nullptr; }

ShaderList::~ShaderList() {
    for (Shader* const each : materials_)
        give_back(each);
    destroy_unused();
}

void ShaderList::read_materials() {
    for (const std::string& file : devices_->files("rom:system/shd")) {
        if (!file.starts_with("mp_") || !file.ends_with(kEnding))
            continue;
        if (Shader* const shader = read_material(file.substr(0, file.size() - kEnding.size())))
            materials_.push_back(shader);
    }
}

Shader* ShaderList::read_material(const std::string& name) { return add(StringId(name.c_str()), load(path_of(name))); }

Shader* ShaderList::ask(const std::string& name) {
    const std::string path = path_of(name);
    const StringId id(path.c_str());
    add(id, load(path));
    return find(id);
}

Shader* ShaderList::add(const StringId& name, resource::Resource* file) {
    if (!file)
        return nullptr;
    std::unique_ptr<Shader>& shader = shaders_[name.hash()];
    if (!shader) {
        file->add_use();
        ShaderFile* const read = read_.at(file->name());
        shader.reset(new Shader{file, 0, 0, static_cast<int32_t>(read->program_for(0)), read, next_number_++, nullptr, true});
    }
    ++shader->m_uses;
    return shader.get();
}

void ShaderList::give_back(Shader* shader) {
    if (!shader)
        return;
    give_back(shader->m_resource);
    drop(shader);
}

void ShaderList::hold_for(resource::Resource& user, const std::string& name) {
    const std::string path = path_of(name);
    resource::Resource* const file = user.hold(StringId(path.c_str()), resource::Group::Graphics, resource::kModelShader);
    if (file && read(path, file))
        add(StringId(name.c_str()), file);
}

void ShaderList::drop(const std::string& name) {
    if (Shader* const shader = find(StringId(name.c_str())))
        drop(shader);
}

void ShaderList::drop(Shader* shader) {
    if (--shader->m_uses != 0)
        return;
    const auto it = std::find_if(shaders_.begin(), shaders_.end(), [shader](const auto& one) { return one.second.get() == shader; });
    unused_.push_back(std::move(it->second));
    shaders_.erase(it);
}

void ShaderList::destroy_unused() {
    for (std::unique_ptr<Shader>& shader : unused_) {
        resource::Resource* const file = shader->m_resource;
        shader.reset();
        give_back(file);
    }
    unused_.clear();
}

Shader* ShaderList::find(const StringId& name) const {
    const auto found = shaders_.find(name.hash());
    return found == shaders_.end() ? nullptr : found->second.get();
}

std::string ShaderList::path_of(const std::string& name) const {
    const std::string path = kFolder + name + kEnding;
    file::Info info;
    return devices_->info(path, &info) && info.exists ? path : kFolder + "error" + kEnding;
}

// The resource manager holds the file, `read_` what we read in it. A file that can't be read counts as none.
resource::Resource* ShaderList::load(const std::string& path) {
    resource::Resource* const file = resources_->load(StringId(path.c_str()), resource::Group::Graphics, resource::kShader);
    if (!file || read(path, file))
        return file;
    give_back(file);
    return nullptr;
}

bool ShaderList::read(const std::string& path, resource::Resource* file) {
    if (read_.contains(file->name()))
        return true;
    const size_t name = path.find_last_of('/') + 1;
    const file::Bytes bytes = file->bytes();
    std::unique_ptr<ShaderFile> read = ShaderFile::read(path.substr(name, path.find('.', name) - name), {bytes.begin(), bytes.end()});
    if (!read)
        return false;
    read_[file->name()] = read.get();
    files_.push_back(std::move(read));
    return true;
}

void ShaderList::give_back(resource::Resource* file) {
    const uint32_t name = file->name();
    if (resources_->give_back(file) == 0)
        read_.erase(name);
}

}  // namespace msr::game
