// Our file devices, pack manager (src/game/file) and resource manager (src/game/resource) on the requests of
// tests/file/device_requests.py, tests/resource/resource_requests.py and graphics_requests.py, and tests/text/font_requests.py, which have the original's side. stdin: a command to a line, "-" for an empty name; stdout: what each answers, then what it leaves.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "game/file/pack_manager.h"
#include "game/graphics/draw.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/resource_manager.h"
#include "game/text/fonts.h"

#include "printing_cartridge.h"

using namespace msr;
using namespace msr::file;

namespace {

std::unique_ptr<resource::ResourceManager> resources;

// What the test's maker makes: the plain resource, but it says when it goes.
struct Noted : resource::Resource {
    using Resource::Resource;
    ~Noted() override { std::printf("gone %08x\n", name()); }
};

std::string aim;   // the resource that the maker gives back next
resource::Resource* named(const std::string& name) { return const_cast<resource::Resource*>(resources->find(name_hash(name))); }

// Fails for a name with "bad" or "swap" in it, for the second after giving back the resource aimed at.
resource::Resource* make(FilePtr file, const StringId& name, uint8_t kind) {
    std::printf("makes %s %d\n", name.c_str(), kind);
    const std::string text = name.c_str();
    if (text.find("swap") != std::string::npos && !aim.empty())
        resources->give_back(named(std::exchange(aim, "")));
    if (text.find("bad") != std::string::npos || text.find("swap") != std::string::npos)
        return nullptr;
    return new Noted(std::move(file), name);
}

// For tests/resource/graphics_requests.py: the renderer's own maker, the texture pool and the units.
struct Graphics {
    bool on = false;
    const game::Texture* first_record = nullptr;
    std::vector<const game::Texture*> spare;
    std::vector<char16_t> asked;    // the characters whose glyphs are shown
    std::vector<uint8_t> picture;   // a CTPK of one gray picture of 8 by 8

    void start() {
        on = true;
        asked = {0, 32, 65, 66, 67, 300, 0xFFFF};
        spare.clear();
        game::g_textures = {};
        game::g_texture_pool.restart();
        game::restart_textures();
        picture.assign(0x48 + 64, 0);
        picture[6] = 1;
        picture[8] = 0x48;
        picture[0x2C] = 7;
        picture[0x30] = picture[0x32] = 8;
        picture[0x34] = 1;
        first_record = game::g_texture_pool.make(picture);
        game::g_texture_pool.destroy(first_record);
        resources->set_maker(resource::Group::Graphics, resource::make_graphics_resource);
    }
    static const resource::TextureFile* file_of(const std::string& name) {
        const auto* const one = dynamic_cast<const resource::GraphicsResource*>(named(name));
        return one ? one->texture_file() : nullptr;
    }
    void show(const std::vector<std::string>& names) const {
        std::printf("pool %u\n", game::g_texture_pool.used());
        std::map<const void*, std::string> alive;
        for (const std::string& name : names) {
            const auto* const one = dynamic_cast<const resource::GraphicsResource*>(named(name));
            if (!one)
                continue;
            std::printf("graphics %s %d", name.c_str(), static_cast<int>(one->type()));
            const resource::TextureFile* const file = one->texture_file();
            if (file) {
                std::printf(" [%s] %u %u %u %u %u", file->name().c_str(), file->version(), file->format(), file->width(), file->height(), file->sizes());
                if (const game::Texture* const t = file->texture()) {
                    alive[t->m_texels] = name;
                    std::printf(" record %td place %d at %td format %d %dx%d %d", t - first_record, t->m_place, t->m_texels - one->bytes().data(), t->m_format,
                                t->m_width, t->m_height, t->m_sizes);
                }
            }
            const auto characters = [this](const auto& has) {
                for (const char16_t c : asked)
                    std::printf(" %u", has.glyph(c));
            };
            if (const resource::GlyphTable* const table = one->glyph_table()) {
                std::printf(" glyphs %zu", table->count());
                characters(*table);
            }
            if (const resource::FontFile* const font = one->font_file()) {
                std::printf(" font %td %zu", font->texture() ? font->texture() - first_record : -1, font->glyphs().size());
                characters(*font);
            }
            std::printf("\n");
        }
        const game::TextureState* const units[] = {&game::g_textures.m_first, &game::g_textures.m_second, &game::g_textures.m_third};
        for (int i = 0; i < 3; ++i) {
            const game::Texture* const current = game::g_current_textures[i];
            const ptrdiff_t record = current ? current - first_record : -1;
            const auto name = alive.find(units[i]->m_texels);
            std::printf("unit %d %td %s %dx%d %d %d\n", i, record >= 0 && record < 512 ? record : -1, name == alive.end() ? "gone" : name->second.c_str(),
                        units[i]->m_width, units[i]->m_height, units[i]->m_format, units[i]->m_last_size);
        }
    }
    void measures(const text::Font& font) const {
        const game::Texture* const texture = font.texture();
        std::printf("measures %zu %td %u %u %u %u %u\n", font.count(), texture ? texture - first_record : -1, font.texture_width(), font.texture_height(),
                    font.size() & 0xFFFF, static_cast<unsigned>(font.line_height()), static_cast<int>(font.base()) & 0xFFFF);
        for (uint32_t i = 0; i < font.count(); ++i) {
            const text::Font::Glyph& g = *font.glyph(i);
            const char* gap = "";
            for (const float f : {g.width, g.height, g.u, g.v, g.x, g.y, g.advance})
                std::printf("%s%08x", std::exchange(gap, " "), std::bit_cast<uint32_t>(f));
            std::printf("\n");
        }
        std::printf("characters");
        for (const char16_t c : asked)
            std::printf(" %u:%u:%u", font.glyph_of(c), font.width_of(c), font.bottom_of(c));
        std::printf("\n");
    }
} graphics;

std::unique_ptr<text::Fonts> fonts;
std::vector<const text::Font*> seen;

}  // namespace

int main() {
    std::unique_ptr<Cartridge> rom, save;
    std::unique_ptr<Files> files;
    std::map<int, FilePtr> held;
    std::string line;
    std::vector<std::string> names;
    StringId level_packs;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what;
        words >> what;
        const auto text = [&words] { std::string s; words >> s; return shown(s); };
        const auto number = [&words] { int n = 0; words >> n; return n; };
        if (what == "new") {
            held.clear();
            fonts.reset();
            resources.reset();
            graphics.on = false;
            aim.clear();
            files.reset();
            names.clear();
            rom = std::make_unique<Cartridge>("rom:/");
            save = std::make_unique<Cartridge>("data:/");
            continue;
        }
        if (what == "file") {
            const std::string where = text(), name = text(), kind = text(), hex = text();
            std::vector<uint8_t> data;
            for (size_t i = 0; i + 1 < hex.size(); i += 2)
                data.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
            (where == "rom" ? rom : save)->files[name] = {kind, std::move(data)};
            continue;
        }
        if (what == "name") {
            names.push_back(text());
            continue;
        }
        if (what == "boot") {
            files = start_files(rom.get(), save.get());
            files->packs->on_forced = [] { std::printf("forced\n"); };
            std::printf("table %d\n", files->table_read);
        } else if (what == "open" || what == "info") {   // by path, through the registry
            const std::string path = text();
            if (what == "open") {
                const int slot = number();
                FilePtr file;
                const bool good = files->devices.open_file(path, &file);
                if (good)
                    held[slot] = std::move(file);
                std::printf("found %d\n", good);
            } else {
                Info info;
                info.exists = number();
                const bool good = files->devices.info(path, &info);
                std::printf("found %d %d %u\n", good, info.exists, info.size);
            }
        } else if (what == "ask" || what == "stat") {   // one device alone
            Device* const device = files->devices.find(StringId(text().c_str()));
            const StringId name(text().c_str());
            if (what == "ask") {
                const int slot = number();
                FilePtr file;
                std::printf("status %u\n", static_cast<uint32_t>(device->open_file(name, &file)));
                if (file)
                    held[slot] = std::move(file);
            } else {
                Info info;
                info.exists = number();
                const uint32_t status = static_cast<uint32_t>(device->info(name, &info));
                std::printf("status %u %d %u\n", status, info.exists, info.size);
            }
        } else if (what == "count" || what == "uncount") {   // opened with no file handed out; one use less, by name
            const std::string path = text();
            const bool good = what == "count" ? files->devices.open_file(path, nullptr) : files->devices.close_file(path, number());
            std::printf("found %d\n", good);
        } else if (what == "drop") {   // by one device alone
            Device* const device = files->devices.find(StringId(text().c_str()));
            const StringId name(text().c_str());
            const std::optional<Status> status = device->close_file(name, number());
            std::printf("status %u\n", status ? static_cast<uint32_t>(*status) : 2);
        } else if (what == "read") {
            std::printf("bytes ");
            for (const uint8_t b : held.at(number())->bytes())
                std::printf("%02x", b);
            std::printf("\n");
        } else if (what == "close") {
            held.erase(number());
        } else if (what == "mount") {
            std::printf("good %d\n", files->manager->mount(StringId(text().c_str())));
        } else if (what == "unmount") {
            const StringId pack(text().c_str());
            std::printf("gone %d\n", files->manager->unmount(pack, number()));
        } else if (what == "level_packs") {
            level_packs = StringId(text().c_str());
            files->manager->mount_set(level_packs);
        } else if (what == "level_is_read") {
            files->manager->unmount_twins(level_packs);
        } else if (what == "sweep") {
            files->manager->sweep();
        } else if (what == "lock") {
            const StringId pack(text().c_str());
            std::printf("there %d\n", files->manager->lock(pack, number()));
        } else if (what == "mounted") {
            std::printf("there %d\n", files->manager->is_mounted(StringId(text().c_str())));
        } else if (what == "request") {
            const StringId pack(text().c_str());
            const int done = number();
            files->manager->request(pack, done ? std::function<void()>([done] { std::printf("done %d\n", done); }) : nullptr);
        } else if (what == "serve") {
            std::printf("good %d\n", files->manager->serve());
        } else if (what == "shut" || what == "start") {
            Device* const device = files->devices.find(StringId(text().c_str()));
            if (what == "shut")
                device->close();
            else
                std::printf("good %d\n", device->open());
            std::printf("open %d\n", device->is_open());
        } else if (what == "set") {
            const std::vector<std::string>* const packs = files->manager->sets().find(text());
            std::printf("set %d", packs != nullptr);
            for (const std::string& pack : packs ? *packs : std::vector<std::string>())
                std::printf(" %s", pack.c_str());
            std::printf("\n");
        }
        if (what == "resources" || what == "graphics") {
            resources = resource::start_resources(&files->devices);
            resources->set_maker(resource::Group::Graphics, make);
            if (what == "graphics")
                graphics.start();
        } else if (what == "fill") {
            for (int i = number(); i > 0; --i)
                if (const game::Texture* const one = game::g_texture_pool.make(graphics.picture))
                    graphics.spare.push_back(one);
            std::printf("spare %zu\n", graphics.spare.size());
        } else if (what == "free") {
            const auto one = graphics.spare.begin() + number();
            game::g_texture_pool.destroy(*one);
            graphics.spare.erase(one);
            std::printf("spare %zu\n", graphics.spare.size());
        } else if (what == "set_unit") {
            const int unit = number();
            const resource::TextureFile* const file = Graphics::file_of(text());
            game::set_texture(unit, file ? file->texture() : nullptr);
        } else if (what == "type") {
            std::printf("type %d\n", static_cast<int>(resource::graphics_type_of(held.at(number())->bytes())));
        } else if (what == "measure") {
            const auto* const one = dynamic_cast<const resource::GraphicsResource*>(named(text()));
            graphics.measures(text::Font(one ? one->font_file() : nullptr));
        } else if (what == "every") {
            graphics.asked.clear();
            for (char16_t c = 1; c < 0x250; ++c)
                graphics.asked.push_back(c);
        } else if (what == "fonts") {
            fonts = std::make_unique<text::Fonts>(resources.get());
            seen.clear();
        } else if (what == "name_font") {
            const std::string name = text(), file = text(), other = text();
            const auto value = static_cast<uint32_t>(number());
            fonts->name(name, {file, other, value, number() != 0});
        } else if (what == "named") {
            if (const text::Fonts::Named* const one = fonts->named(text()))
                std::printf("named %s [%s] %u %d\n", one->file.c_str(), one->other.c_str(), one->value, one->flag);
            else
                std::printf("named -\n");
        } else if (what == "font") {
            const int stage = number();
            const text::Font* const one = fonts->get(stage, text());
            if (one && std::find(seen.begin(), seen.end(), one) == seen.end())
                seen.push_back(one);
            std::printf("font %td\n", one ? std::find(seen.begin(), seen.end(), one) - seen.begin() : -1);
            if (one)
                graphics.measures(*one);
        } else if (what == "aim") {
            aim = text();
        } else if (what == "push") {
            resources->push_folder(StringId(text().c_str()));
        } else if (what == "pop") {
            resources->pop_folder();
        } else if (what == "load" || what == "hold") {
            const std::string holder = what == "hold" ? text() : "", name = text();
            const auto group = static_cast<resource::Group>(number());
            const auto kind = static_cast<uint8_t>(number());
            std::vector<StringId> folders;
            for (std::string folder; words >> folder;)
                folders.emplace_back(folder.c_str());
            resource::Resource* const by = named(holder);   // null when the original has it and ours doesn't: then the answers differ
            const resource::Resource* const resource = what == "load" ? resources->load(StringId(name.c_str()), group, kind, folders)
                                                       : by ? by->hold(StringId(name.c_str()), group, kind) : nullptr;
            if (what == "load") aim.clear();
            std::printf("loaded %08x ", resource ? resource->name() : 0);
            for (const uint8_t b : resource ? resource->bytes() : data::Bytes())
                std::printf("%02x", b);
            std::printf("\n");
        } else if (what == "give") {
            std::printf("left %d\n", resources->give_back(named(text())));
        }
        for (const auto& pack : files->packs->packs())
            std::printf("pack %s %d %d %d\n", pack->name.c_str(), pack->mounts, pack->open_files, pack->locked);
        const auto* const binaries = static_cast<BinariesDevice*>(files->devices.find(StringId("binaries")));
        for (const std::string& name : names)
            if (const int uses = binaries->uses(StringId(name.c_str())))
                std::printf("uses %s %d\n", name.c_str(), uses);
        if (!resources)
            continue;
        std::printf("resources %zu", resources->count());
        for (size_t i = resources->folders().size(); i-- > 0;)
            std::printf(" %s", resources->folders()[i].c_str());
        std::printf("\n");
        for (const std::string& name : names)
            if (const resource::Resource* const resource = named(name)) {
                std::printf("resource %s %d %d", name.c_str(), resource->uses(), resource->kind());
                for (const auto& held : resource->held())
                    std::printf(" %08x:%d", held.resource->name(), held.uses);
                std::printf("\n");
            }
        if (graphics.on)
            graphics.show(names);
    }
    return 0;
}
