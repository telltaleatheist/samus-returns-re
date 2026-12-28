#include "game/text/fonts.h"

#include <algorithm>
#include <utility>

namespace msr::text {

Fonts* g_fonts = nullptr;

Fonts::~Fonts() {
    for (auto& stage : loaded_)
        for (auto& [file, loaded] : stage) {
            loaded.font.reset();
            resources_->give_back(loaded.resource);
        }
}

void Fonts::name(const std::string& name, const Named& font) {
    names_.insert_or_assign(name, font);
    for (int stage = 0; stage < kStages; ++stage)
        load(stage, font.file);
}

const Fonts::Named* Fonts::named(const std::string& name) const {
    const auto found = names_.find(name);
    return found == names_.end() ? nullptr : &found->second;
}

bool Fonts::are_there() const {
    return std::ranges::all_of(names_, [this](const auto& each) { return loaded_[0].contains(each.second.file); });
}

const Font* Fonts::get(int stage, const std::string& name) {
    const Named* const known = named(name);
    return known ? load(stage, known->file) : nullptr;
}

const Font* Fonts::load(int stage, const std::string& file) {
    if (file.empty())
        return nullptr;
    auto& here = loaded_[static_cast<size_t>(stage)];
    if (const auto found = here.find(file); found != here.end())
        return found->second.font.get();
    resource::Resource* const resource = resources_->load(StringId(file.c_str()), resource::Group::Graphics, resource::kAsAsked);
    if (!resource)   // FIX (A): the original goes on to hand the scene a font at null
        return nullptr;
    const auto* const graphics = dynamic_cast<const resource::GraphicsResource*>(resource);
    auto font = std::make_unique<Font>(graphics ? graphics->font_file() : nullptr);
    return here.emplace(file, Loaded{resource, std::move(font)}).first->second.font.get();
}

}  // namespace msr::text
