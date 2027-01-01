// The menus' fonts, by the names their scripts use. docs/texts.md, "Fonts".
#pragma once
#include <array>
#include <memory>
#include <string>
#include <unordered_map>

#include "game/resource/resource_manager.h"
#include "game/text/font.h"

namespace msr::text {

// Part of the object that manages the menus (*0x76F32C holds the names at +0x164, the fonts at +0x88).
class Fonts {
 public:
    static constexpr int kStages = 5;   // a font is made once for each stage of the scene that draws with it

    struct Named {
        std::string file;    // +0x14
        std::string other;   // +0x28, what the names of its labels' pictures may end in (0x44BE8C)
        uint32_t value;      // +0x3C, 0 to 2: how its labels are outlined when they ask for it. What 1 and 2 look like: not checked
        bool flag;           // +0x40, the same
    };

    explicit Fonts(resource::ResourceManager* resources) : resources_(resources) {}
    ~Fonts();
    Fonts(const Fonts&) = delete;
    Fonts& operator=(const Fonts&) = delete;

    // Gives a name to a font's file, instead of what had it, and loads the font for every stage.
    void name(const std::string& name, const Named& font);       // 0x44C3A8
    const Named* named(const std::string& name) const;           // 0x449C40
    // Null for a name that wasn't given, or when its file isn't there.
    const Font* get(int stage, const std::string& name);         // 0x44C79C

    const Font* loaded(const std::string& name) const;           // ours alone: the first stage's, if it has been loaded. Loads nothing
    bool are_there() const;                                      // ours alone: the file of each that has a name

 private:
    struct Loaded {
        resource::Resource* resource;
        std::unique_ptr<Font> font;
    };
    const Font* load(int stage, const std::string& file);        // 0x44C8F0
    const SheetWithShapes* with_shapes(const resource::FontFile& font);

    resource::ResourceManager* resources_;
    std::unordered_map<std::string, Named> names_;                           // +0x164
    std::unordered_map<const game::Texture*, std::unique_ptr<SheetWithShapes>> sheets_;   // ours alone, by the texture that each is a copy of
    std::array<std::unordered_map<std::string, Loaded>, kStages> loaded_;    // +0x88, by file
};

extern Fonts* g_fonts;   // the menus' manager's

}  // namespace msr::text
