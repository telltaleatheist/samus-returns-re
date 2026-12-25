// What ours adds to the original's graphics resources: types not ported are refused, damaged files give less or nothing, and nothing
// keeps the address of texels that are gone (docs/resources.md, "Graphics resources").
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "game/file/pack_manager.h"
#include "game/graphics/draw.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/model.h"
#include "game/text/fonts.h"

using namespace msr;
using namespace msr::resource;

namespace {
int checks = 0, failed = 0;
void check(bool good, const std::string& what) {
    ++checks;
    if (!good) std::printf("FAIL: %s\n", what.c_str()), ++failed;
}

using Data = std::vector<uint8_t>;

struct Cartridge : file::Storage {
    std::map<std::string, Data> files;
    file::Status read(const std::string& path, Data* out) override {
        const auto it = files.find(path);
        if (it == files.end()) return file::Status::NotFound;
        *out = it->second;
        return file::Status::Ok;
    }
    file::Status size(const std::string&, uint64_t*) override { return file::Status::NotFound; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

// Keeps what it once read of a texture by the address of its texels, as our renderer does. A picture here is its first texel.
struct Watcher : gfx::Renderer {
    std::map<const void*, uint8_t> pictures;
    std::vector<const void*> gone;
    std::vector<uint8_t> last_bytes, drawn;   // the first texel of each as it went; of each draw
    void draw(const gfx::DrawSettings& settings, const gfx::Draw&) override {
        const void* const texels = settings.textures[1].texels;
        drawn.push_back(texels ? pictures.try_emplace(texels, *static_cast<const uint8_t*>(texels)).first->second : 0);
    }
    void texture_changed(const void* texels) override {
        gone.push_back(texels);
        last_bytes.push_back(*static_cast<const uint8_t*>(texels));
        pictures.erase(texels);
    }
};

void put(Data& at, size_t offset, uint32_t value, size_t bytes = 4) { std::memcpy(at.data() + offset, &value, bytes); }

// 16 by 8 in RGB565 with a second size, and nothing after its last texel.
constexpr size_t kPictures = 0x40, kRecord = kPictures + 0x20, kTexels = kRecord + 0x20, kEnd = kTexels + 2 * (16 * 8 + 8 * 4);
Data texture() {
    Data data(kEnd);
    std::memcpy(data.data(), "MTXT", 4);
    put(data, 0x18, 0x20);
    put(data, 0x1C, kPictures);
    std::memcpy(data.data() + 0x20, "rock", 4);
    put(data, kPictures + 6, 1, 2);
    put(data, kPictures + 8, 0x40);
    put(data, kRecord + 0xC, 3);
    put(data, kRecord + 0x10, 16, 2);
    put(data, kRecord + 0x12, 8, 2);
    put(data, kRecord + 0x14, 2, 1);
    data[kTexels] = 41;
    return data;
}
}  // namespace

int main() {
    Cartridge rom, save;
    const auto files = file::start_files(&rom, &save);
    const auto resources = start_resources(&files->devices);
    resources->set_maker(Group::Graphics, make_graphics_resource);
    const auto load = [&](const char* name) { return static_cast<GraphicsResource*>(resources->load(StringId(name), Group::Graphics, kPlain)); };

    int refused = 0;
    for (const char* letters : {"MPSY"}) {
        const std::string name = std::string(letters) + ".bin";
        rom.files[name] = Data(letters, letters + 4);
        check(!load(name.c_str()) && graphics_refused() == ++refused && resources->count() == 0, name + " is refused and counted");
    }
    for (const char* letters : {"MMDL", "MANM", "MCAN", "MLTG"}) {
        const std::string name = std::string(letters) + ".bin";
        rom.files[name] = Data(letters, letters + 4);
        GraphicsResource* const cut = load(name.c_str());
        check(cut && graphics_refused() == refused && (cut->model() ? !cut->model()->file().whole() && !cut->model()->animation() : cut->animation() ? !cut->animation()->whole() : cut->camera_animation() ? !cut->camera_animation()->whole() : !cut->lights()->whole() && cut->lights()->lights().empty()) &&
                  cut->held().empty() && resources->folders().size() == 1,
              name + ", cut after its letters, has nothing in it");
        check(resources->give_back(cut) == 0, name + " goes");
    }
    rom.files["a.bshdat"] = {'M', 'S', 'H', 'D', 7};
    const GraphicsResource* const shader = load("a.bshdat");
    check(shader && shader->bytes().size() == 5 && !shader->texture_file() && graphics_refused() == refused, "a shader has its bytes");

    rom.files["good.bctex"] = texture();
    GraphicsResource* good = load("good.bctex");
    const game::Texture* const made = good->texture_file()->texture();
    check(made && made->m_texels == good->bytes().data() + kTexels && good->texture_file()->name() == StringId("rock"), "a texture that fills its file is made");

    Watcher watcher;
    game::g_renderer = &watcher;
    game::restart_textures();
    game::set_texture(1, made);
    game::set_texture_on(1, true);
    game::tell_textures(game::g_told);
    const uint8_t* const texels = made->m_texels;
    check(game::g_told.textures[1].texels == texels, "it is told");
    check(resources->give_back(good) == 0 && watcher.gone == std::vector<const void*>{texels} && watcher.last_bytes == Data{41},
          "the renderer hears that it is gone while its texels are still there");
    check(!game::g_told.textures[1].texels && !game::g_textures.m_second.m_texels, "nothing keeps its address");
    const game::Texture* const again = load("good.bctex")->texture_file()->texture();
    game::set_texture(1, again);
    check(again == made && game::g_textures.m_second.m_texels == again->m_texels, "one with the same record is set");
    good = load("good.bctex");
    check(resources->give_back(good) == 1 && watcher.gone.size() == 1, "with two uses it stays after the first");
    check(resources->give_back(good) == 0 && watcher.gone.size() == 2, "with two uses it goes with the second");
    game::set_texture(1, nullptr);
    check(!game::g_texture_requests[1].m_on, "none still turns the unit off");

    // Two textures of one size and format, the second where the first one lay.
    const auto draw = [&](const game::Texture* texture) {
        game::set_texture(1, texture);
        game::set_texture_on(1, true);
        game::tell_textures(game::g_told);
        watcher.draw(game::g_told, {});
        return watcher.drawn.back();
    };
    Data place = texture();
    const auto pictures = std::span<const uint8_t>(place).subspan(kPictures);
    const game::Texture* const first = game::g_texture_pool.make(pictures);
    const int one = draw(first);
    game::g_texture_pool.destroy(first);
    place[kTexels] = 42;
    const game::Texture* const second = game::g_texture_pool.make(pictures);
    const int two = draw(second);
    check(first == second && one == 41 && two == 42, "a second texture at the same address is drawn as itself");
    game::g_texture_pool.destroy(second);
    game::g_renderer = nullptr;

    // One file for each thing that can be wrong with it.
    const struct {
        const char* what;
        void (*spoil)(Data&);
        bool made;
    } kSpoiled[] = {
        {"one byte short", [](Data& d) { d.pop_back(); }, false},
        {"cut in its header", [](Data& d) { d.resize(0x1F); }, false},
        {"cut in the picture's record", [](Data& d) { d.resize(kTexels - 1); }, false},
        {"pictures past its end", [](Data& d) { put(d, 0x1C, 0x7FFFFFFF); }, false},
        {"texels past its end", [](Data& d) { put(d, kRecord + 8, 0xFFFFFFC0); }, false},
        {"larger than its texels", [](Data& d) { put(d, kRecord + 0x10, 0xFFFF, 2); }, false},
        {"no pictures", [](Data& d) { put(d, kPictures + 6, 0, 2); }, false},
        {"255 sizes", [](Data& d) { put(d, kRecord + 0x14, 255, 1); d.resize(kEnd + 64); }, true},
        {"a name past its end", [](Data& d) { put(d, 0x18, 0xFFFFFFF0); }, true},
        {"a name that doesn't end", [](Data& d) { put(d, 0x18, uint32_t(d.size() - 1)); d.back() = 'x'; }, true},
    };
    for (const auto& one : kSpoiled) {
        Data data = texture();
        one.spoil(data);
        rom.files["spoiled.bctex"] = data;
        GraphicsResource* const spoiled = load("spoiled.bctex");
        check(spoiled && (spoiled->texture_file()->texture() != nullptr) == one.made, one.what);
        resources->give_back(spoiled);
    }
    check(game::g_texture_pool.used() == 0, "every record is free again");

    // A font of two glyphs at 0x28, then its texture's name and its table's; a table of two characters.
    Data font(0x28 + 28 + 32), table(0x20);
    std::memcpy(font.data(), "MFNT", 4);
    put(font, 8, 0x44);
    put(font, 0xC, 64);
    put(font, 0x10, 64);
    put(font, 0x1C, 2);
    put(font, 0x20, 0x28);
    put(font, 0x24, 0x54);
    put(font, 0x28 + 14 + 12, 9, 2);   // how far the second one goes
    std::memcpy(font.data() + 0x44, "good.bctex", 10);
    std::memcpy(font.data() + 0x54, "t.buct", 6);
    std::memcpy(table.data(), "MUCT", 4);
    put(table, 8, 2);
    put(table, 0xC, 0x10);
    put(table, 0x10, 'a', 2);
    put(table, 0x18, 'b', 2);
    put(table, 0x1C, 1);
    const auto measure = [&](const Data& a_font, const Data& a_table, const auto& look) {
        rom.files["f.bfont"] = a_font;
        rom.files["t.buct"] = a_table;
        GraphicsResource* const one = load("f.bfont");
        const text::Font measured(one->font_file());
        const bool good = look(measured);
        resources->give_back(one);
        return good && resources->count() == 0 && game::g_texture_pool.used() == 0;
    };
    resources->give_back(resources->load(StringId("good.bctex"), Group::Graphics, kPlain));
    while (const Resource* const left = resources->find(StringId("good.bctex").hash()))
        resources->give_back(const_cast<Resource*>(left));
    resources->give_back(const_cast<Resource*>(resources->find(StringId("a.bshdat").hash())));
    check(measure(font, table, [](const text::Font& f) { return f.texture() && f.count() == 2 && f.width_of('b') == 9 && f.width_of('a') == 0; }), "a font that is whole");
    for (size_t size = 4; size < font.size(); ++size)
        check(measure(Data(font.begin(), font.begin() + ptrdiff_t(size)), table, [&](const text::Font& f) { return f.count() == (size < 0x28 ? 0 : std::min<size_t>(2, (size - 0x28) / 14)); }),
              "a font cut at " + std::to_string(size));
    for (size_t size = 4; size < table.size(); ++size)
        check(measure(font, Data(table.begin(), table.begin() + ptrdiff_t(size)), [&](const text::Font& f) { return f.glyph_of('b') == 0; }), "a table cut at " + std::to_string(size));
    check(measure(font, texture(), [](const text::Font& f) { return f.glyph_of('b') == 0; }), "a texture instead of a table");
    Data far = font;
    put(far, 0x20, 0xFFFFFFF0);
    put(far, 0x24, 0xFFFFFFF0);
    put(far, 0x1C, 0xFFFFFFFF);
    check(measure(far, table, [](const text::Font& f) { return f.count() == 0 && f.glyph_of('b') == 0; }), "offsets past the end");

    rom.files["f.bfont"] = font;
    rom.files["t.buct"] = table;
    {
        text::Fonts fonts(resources.get());
        fonts.name("title", {"f.bfont", "", 0, true});
        check(fonts.get(0, "title") && fonts.get(0, "title") == fonts.get(0, "title") && fonts.get(0, "title") != fonts.get(1, "title"), "one font for each stage");
        check(resources->find(StringId("f.bfont").hash())->uses() == text::Fonts::kStages, "loaded once for each");
    }
    check(resources->count() == 0 && game::g_texture_pool.used() == 0, "the fonts give back what they loaded");

    if (!failed) std::printf("graphics resources: %d checks\n", checks);
    return failed != 0;
}
