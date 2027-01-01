#include "game/text/fonts.h"

#include <algorithm>
#include <utility>

#include "game/text/button_signs.h"
#include "game/text/more_letters.h"

namespace msr::text {

Fonts* g_fonts = nullptr;

Fonts::~Fonts() {
    g_has_shapes = false;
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
    if (name == "digital_medium") {
        const Font* const its = get(0, name);
        g_has_shapes = its && its->has_shapes();
        if (const auto sheet = its && its->file() ? sheets_.find(its->file()->texture()) : sheets_.end(); sheet != sheets_.end() && !sheet->second->lacking().empty() && g_letters_lacking)
            g_letters_lacking(sheet->second->lacking());
    }
}

const Fonts::Named* Fonts::named(const std::string& name) const {
    const auto found = names_.find(name);
    return found == names_.end() ? nullptr : &found->second;
}

bool Fonts::are_there() const {
    return std::ranges::all_of(names_, [this](const auto& each) { return loaded_[0].contains(each.second.file); });
}

const Font* Fonts::loaded(const std::string& name) const {
    const Named* const known = named(name);
    const auto found = known ? loaded_[0].find(known->file) : loaded_[0].end();
    return found == loaded_[0].end() ? nullptr : found->second.font.get();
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
    const resource::FontFile* const its = graphics ? graphics->font_file() : nullptr;
    auto font = std::make_unique<Font>(its, its && g_button_sign ? with_shapes(*its) : nullptr);   // FIX (A)
    return here.emplace(file, Loaded{resource, std::move(font)}).first->second.font.get();
}

const SheetWithShapes* Fonts::with_shapes(const resource::FontFile& font) {
    std::unique_ptr<SheetWithShapes>& sheet = sheets_[font.texture()];
    if (!sheet) sheet = std::make_unique<SheetWithShapes>(font);
    sheet->add_letters(font);
    return sheet.get();
}

}  // namespace msr::text
