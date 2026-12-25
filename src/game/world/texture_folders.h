// Where a model's textures are looked for beside its own folder, for as long as this is there: the last first. @ 0x003A95E0, 0x003A9434, 0x003A9330
#pragma once
#include <cstring>
#include <string>

#include "game/resource/resource_manager.h"

namespace msr::game {

class TextureFolders {
 public:
    TextureFolders(resource::ResourceManager& resources, const char* file, const char* second) : resources_(resources), before_(resources.folders().size()) {
        beside(file);
        beside(second);
        resources_.push_folder(StringId("system/fx/textures/"));
        resources_.push_folder(StringId("system/engine/models/textures/"));
    }
    ~TextureFolders() {
        while (resources_.folders().size() > before_) resources_.pop_folder();
    }
    TextureFolders(const TextureFolders&) = delete;
    TextureFolders& operator=(const TextureFolders&) = delete;

 private:
    void beside(const char* file) {
        if (const char* const slash = std::strrchr(file, '/')) resources_.push_folder(StringId((std::string(file, slash + 1) + "textures/").c_str()));
    }
    resource::ResourceManager& resources_;
    size_t before_;
};

}  // namespace msr::game
