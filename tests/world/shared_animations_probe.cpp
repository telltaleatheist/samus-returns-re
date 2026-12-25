// Our animations of actions on the requests of tests/world/shared_animations.py, which has the original's side. stdin: a command to a line;
// stdout: what each answers, then what is there.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "game/data/file_reader.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation.h"
#include "game/resource/graphics_resource.h"
#include "game/world/actor_class_parts.h"

#include "printing_cartridge.h"

using namespace msr;
using namespace msr::game;

namespace {

std::unique_ptr<Cartridge> rom, save;
std::unique_ptr<file::Files> files;
std::unique_ptr<resource::ResourceManager> resources;
std::unique_ptr<SharedAnimations> shared;
std::map<int, std::pair<std::unique_ptr<ActionSet>, std::unique_ptr<Action>>> actions;
std::map<int, std::unique_ptr<CCharClassAnimationComponent>> parts;
std::vector<std::string> names;

const char* text_of(const StringId& name) { return *name.c_str() ? name.c_str() : "-"; }

void show(const KeptAnimation* animation) {
    if (!animation)
        std::printf("null");
    else if (!animation->m_resource)
        std::printf("00000000,0,00000000");
    else
        std::printf("%08x,%u,%08x", animation->m_resource->name(), animation->m_animation.m_frames, std::bit_cast<uint32_t>(animation->m_animation.m_seconds));
}

void show() {
    for (const auto& entry : shared->entries()) {
        const auto& key = entry.key;
        std::printf("entry %s %s %s %s %s %s ", text_of(key.action), text_of(key.group), text_of(key.set), text_of(key.actor), text_of(entry.file), text_of(key.when));
        show(entry.animation);
        std::printf("\n");
    }
    std::printf("loaded");
    for (uint32_t i = 0; i < shared->loaded().size(); ++i) {
        std::printf(" %s=", text_of(shared->loaded().key(i)));
        show(shared->loaded().value(i));
    }
    std::printf("\n");
    for (const auto& [number, made] : actions) {
        std::printf("action %d", number);
        for (const auto* node = made.second->animations.first(); node; node = node->next) {
            std::printf(" %s=", text_of(node->key));
            show(node->value.animation);
        }
        std::printf("\n");
    }
    for (const std::string& name : names)
        if (const resource::Resource* const one = resources->find(name_hash(name))) std::printf("resource %s %d\n", name.c_str(), one->uses());
}

// An action's bytes in an actor file, with these animations and nothing else.
std::vector<uint8_t> action_bytes(const std::string& name, uint32_t flags, const std::vector<std::string>& rows) {
    std::vector<uint8_t> bytes(8);
    bytes[3] = static_cast<uint8_t>(rows.size() / 2 - 1);
    const auto text = [&bytes](const std::string& value) { bytes.insert(bytes.end(), value.c_str(), value.c_str() + value.size() + 1); };
    text(name);
    text(shown(rows[1]));
    text("");
    for (int i = 0; i < 4; ++i) bytes.push_back(static_cast<uint8_t>(flags >> 8 * i));
    bytes.resize(bytes.size() + 12);
    for (size_t i = 2; i < rows.size(); ++i) text(shown(rows[i]));
    return bytes;
}

void act(std::istringstream& words) {
    int number;
    std::string set, name, actor, row;
    uint32_t flags;
    words >> number >> set >> name >> actor >> flags;
    std::vector<std::string> rows;
    while (words >> row) rows.push_back(row);
    const std::vector<uint8_t> bytes = action_bytes(name, flags, rows);
    data::FileReader from({bytes.data(), bytes.size()});
    auto& made = actions[number];
    made.first = std::make_unique<ActionSet>(StringId(set.c_str()), 1, nullptr);
    made.second = Action::read(from, made.first.get(), StringId(actor.c_str()));
}

}  // namespace

int main() {
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what, name;
        words >> what;
        const auto id = [&words] {
            std::string text;
            words >> text;
            return StringId(shown(text).c_str());
        };
        const auto key = [&id] {
            SharedAnimations::Key one;
            one.actor = id();
            one.set = id();
            one.action = id();
            one.when = id();
            return one;
        };
        if (what == "new") {
            actions.clear();
            parts.clear();
            shared.reset();
            resources.reset();
            files.reset();
            names.clear();
            rom = std::make_unique<Cartridge>("rom:/");
            save = std::make_unique<Cartridge>("data:/");
        } else if (what == "file") {
            std::string where, kind, hex;
            words >> where >> name >> kind >> hex;
            std::vector<uint8_t> data;
            for (size_t i = 0; i + 1 < hex.size(); i += 2) data.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
            rom->files[name] = {kind, std::move(data)};
        } else if (what == "name") {
            words >> name;
            names.push_back(name);
        } else if (what == "boot") {
            files = file::start_files(rom.get(), save.get());
            std::printf("table %d\n", files->table_read);
        } else if (what == "shared") {
            resources = resource::start_resources(&files->devices);
            resources->set_maker(resource::Group::Graphics, resource::make_graphics_resource);
            shared = std::make_unique<SharedAnimations>(*resources);
        } else if (what == "act") {
            act(words);
        } else if (what == "get") {
            int number;
            words >> number;
            const KeptAnimation* const got = actions.at(number).second->animation(id());
            std::printf("gets ");
            show(got);
            std::printf("\n");
        } else if (what == "leave") {
            int number;
            words >> number;
            actions.erase(number);
        } else if (what == "part") {
            int number;
            words >> number;
            auto& part = parts[number] = std::make_unique<CCharClassAnimationComponent>();
            while (words >> name) part->brings.append(StringId(name.c_str()));
            part->after_reading();
        } else if (what == "part_goes") {
            int number;
            words >> number;
            parts.erase(number);
        } else if (what == "want") {
            const auto one = key();
            shared->want(one, id());
        } else if (what == "find") {
            const KeptAnimation* const found = shared->find(key());
            std::printf("finds ");
            show(found);
            std::printf("\n");
        } else if (what == "forget") {
            shared->forget(key());
        } else if (what == "bring") {
            shared->load(id());
        } else if (what == "back") {
            shared->give_back(id());
        }
        if (shared) show();
    }
    return 0;
}
