#include "game/resource/resource_manager.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

namespace msr::resource {

namespace {
// 0x1D9394: anywhere in the name, not only at its end.
bool contains(const StringId& name, const char* text) { return !name.empty() && std::strstr(name.c_str(), text); }
}  // namespace

uint8_t kind_of(const StringId& name, uint8_t asked) {
    if (asked == kAsAsked) return asked;                    // 0x16C694
    static constexpr struct {
        const char* text;
        uint8_t kind;
    } kExtensions[] = {{"_lookup.bctex", kLookupTexture}, {".bctex", kTexture}, {".bcmdl", kModel}, {".bcskla", kAnimation},
                       {".bcptl", kParticles}, {".bcwav", kSound}, {".ogg", kSound}};
    for (const auto& extension : kExtensions)
        if (contains(name, extension.text)) return extension.kind;
    return asked;
}

bool Resource::prepare(const StringId&) {
    ++uses_;
    return true;
}

bool Resource::release() {
    if (--uses_ == 0) {
        for (const Held& held : held_)
            for (int i = 0; i < held.uses; ++i) manager_->give_back(held.resource);
        held_.clear();
    }
    return true;
}

Resource* Resource::hold(const StringId& name, Group group, uint8_t kind) {
    Resource* const resource = manager_->load(name, group, kind);
    if (!resource) return nullptr;
    for (Held& held : held_)
        if (held.resource == resource) return ++held.uses, resource;
    held_.push_back({resource, 1});
    return resource;
}

void ResourceManager::check_thread() {
#ifndef NDEBUG
    if (thread_ == std::thread::id()) thread_ = std::this_thread::get_id();
    assert(thread_ == std::this_thread::get_id() && "the resource manager is used from two threads (docs/resources.md)");
#endif
}

Resource* ResourceManager::load(const StringId& name, Group group, uint8_t kind, std::span<const StringId> folders) {
    check_thread();
    // FIX (A): without the renderer's maker the original gives the plain resource, which holds only the file. A shader needs
    // no more; anything else would pass for loaded.
    if (group == Group::Graphics && !makers_[size_t(group)] && kind_of(name, kind) != kShader) {
        ++refused_;
        std::fprintf(stderr, "Not loaded, as nothing makes graphics resources: %s\n", name.c_str());
        return nullptr;
    }
    for (const StringId& folder : folders) push_folder(folder);
    Resource* resource = load_exactly(name, group, kind);
    if (!resource && contains(name, ".bctex"))
        for (size_t i = folders_.size(); i-- > 0 && !resource;)
            resource = load_exactly(StringId((std::string(folders_[i].c_str()) + name.c_str()).c_str()), group, kind);
    for (size_t i = 0; i < folders.size(); ++i) pop_folder();
    return resource;
}

Resource* ResourceManager::load_exactly(const StringId& name, Group group, uint8_t kind) {
    Resource* resource = nullptr;
    if (const auto it = table_.find(name.hash()); it != table_.end()) {
        resource = it->second;
    } else {
        file::FilePtr file;
        devices_->open_file(name.c_str(), &file);
        if (!file) return nullptr;
        kind = kind_of(name, kind);
        const Maker maker = makers_[size_t(group)];
        resource = maker ? maker(std::move(file), name, kind) : new Resource(std::move(file), name);
        if (!resource) return nullptr;
        resource->kind_ = kind;
        resource->manager_ = this;
        table_.emplace(name.hash(), resource);
    }
    resource->prepare(name);
    return resource;
}

int ResourceManager::give_back(Resource* given) {
    check_thread();
    if (!given) return 0;
    const uint32_t name = given->name_;
    const auto it = table_.find(name);
    if (it == table_.end()) return 0;
    Resource* const resource = it->second;
    if (resource->uses_ == 0) return 0;
    resource->release();
    if (resource->uses_ != 0) return resource->uses_;
    table_.erase(name);     // by name: what it held may have left the table meanwhile
    delete resource;
    return 0;
}

const Resource* ResourceManager::find(uint32_t name) const {
    const auto it = table_.find(name);
    return it == table_.end() ? nullptr : it->second;
}

void ResourceManager::forget() {
    table_.clear();
    folders_.clear();
}

std::unique_ptr<ResourceManager> start_resources(const file::Registry* devices) {
    auto resources = std::make_unique<ResourceManager>(devices);
    resources->forget();
    resources->push_folder(StringId("maps/textures/"));
    return resources;
}

}  // namespace msr::resource
