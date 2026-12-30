// Our side of tests/world/scenery.py. stdin: a command to a line; stdout: what the level's scenery is then.
#include <cstdio>
#include <cstring>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/engine/game_clock.h"
#include "game/file/pack_manager.h"
#include "game/graphics/drawer.h"
#include "game/graphics/flat_objects.h"
#include "game/graphics/item_pools.h"
#include "game/graphics/light_in_pass.h"
#include "game/graphics/model_motion.h"
#include "game/graphics/model_object.h"
#include "game/graphics/shader_list.h"
#include "game/reflection/class_table.h"
#include "game/resource/model.h"
#include "game/resource/model_file.h"
#include "game/world/scenery.h"

#include "printing_cartridge.h"

using namespace msr;
using namespace msr::game;

namespace {

void say(const void* from, size_t bytes) {
    for (size_t i = 0; i < bytes; i += 4) {
        uint32_t word;
        std::memcpy(&word, static_cast<const uint8_t*>(from) + i, 4);
        std::printf("%08x", word);
    }
}

void show(const LightInPass& thing) {
    const DrawnLight& item = *thing.m_item;
    const SceneLight& light = *item.light();
    std::printf("light on %d shown %d %u steps %d %u at ", thing.m_on, thing.m_shown, uint32_t(thing.m_shown_index), thing.m_steps, uint32_t(thing.m_step_index));
    for (int axis = 0; axis < 3; ++axis) say(&thing.m_place.m_matrix.rows[axis][3], 4), std::printf(" ");
    say(&thing.m_bounds.m_radius, 48);
    std::printf(" item %d ", item.m_part);
    say(&item.m_bounds.m_radius, 48);
    std::printf(" ");
    say(&item.m_time, 56);
    std::printf(" is %d ", light.m_kind);
    say(&light.m_place, 128);
    std::printf(" ");
    say(&light.m_time, 16);
    std::printf(" %d\n", light.m_at_corners);
}

struct World {
    std::unique_ptr<SceneLayer> layer;
    Scenery* scenery = nullptr;
    bool placed_said = false, looked = false;

    void show(const resource::ResourceManager& resources, const std::vector<std::string>& names) {
        const auto& objects = static_cast<const WorldObjects&>(*layer->m_objects);
        std::map<const void*, uint32_t> things;
        for (uint32_t i = 0; i < objects.m_count; ++i) {
            if (const auto* const light = dynamic_cast<const LightInPass*>(objects.m_all[i])) {
                ::show(*light);
                things[light->m_item] = i;
                continue;
            }
            const auto& thing = static_cast<const ModelInPass&>(*objects.m_all[i]);
            const DrawnModel& item = *thing.m_item;
            things[&item] = i;
            std::printf("thing %08x on %d shown %d %u steps %d %u item %d %d %d at ", item.m_file->name(), thing.m_on, thing.m_shown, uint32_t(thing.m_shown_index),
                        thing.m_steps, uint32_t(thing.m_step_index), item.m_shown, item.m_in_pool, item.moves());
            say(&thing.m_bounds.m_radius, 48);
            std::printf(" ");
            say(&item.m_place.m_matrix, sizeof(Matrix));
            std::printf(" ");
            const char* between = "";
            for (const auto& animation : item.model()->m_material_animations)
                if (animation) {
                    std::printf("%s", between);
                    say(&animation->m_time, 4);
                    between = " ";
                }
            std::puts("");
        }
        const LargeItemPool& pool = *g_large_items;
        std::map<const PoolItem*, uint32_t> index;
        for (uint32_t i = 0; i < pool.m_taken; ++i) index[pool.m_free[i]] = i;
        if (pool.m_taken < 600 || !placed_said)
            for (uint32_t i = 0; i < pool.m_taken; ++i) {
                const PoolItem& place = *pool.m_free[i];
                std::printf("place %u %d ", things[place.m_owner], place.m_index);
                say(&place.m_place, sizeof(Matrix));
                std::printf(" ");
                say(&place.m_bounds.m_radius, 48);
                std::puts("");
            }
        placed_said = true;
        std::printf("on");
        for (uint32_t i = 0; i < pool.m_used_count; ++i) std::printf(" %u", index[pool.m_used[i]]);
        std::puts("");
        if (looked) {
            std::printf("seen");
            for (uint32_t i = 0; i < pool.m_seen_count; ++i) std::printf(" %u", index[pool.m_seen[i]]);
            std::printf("\nmoving");
            for (uint32_t i = 0; i < pool.m_seen_owner_count; ++i) std::printf(" %u", things[pool.m_seen_owners[i]]);
            std::puts("");
            looked = false;
        }
        for (const std::string& name : names)
            if (name.ends_with("tex") || name.ends_with("mdl"))
                if (const resource::Resource* const one = resources.find(StringId(name.c_str()).hash())) std::printf("uses %s %d\n", name.c_str(), one->uses());
    }
};

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    Cartridge rom("rom:/"), save("data:/");
    std::unique_ptr<file::Files> files;
    std::unique_ptr<resource::ResourceManager> resources;
    GameClock clock{};
    g_clock = &clock;
    g_drawer = static_cast<Drawer*>(std::calloc(1, sizeof(Drawer)));   // only its speed is looked at
    g_drawer->m_speed = 1;
    std::vector<std::string> names;
    World world;
    const auto drop = [&] {
        world = World();   // its things go with the layer
        delete std::exchange(g_large_items, nullptr);
        delete std::exchange(g_shader_list, nullptr);
        resources.reset();
        files.reset();
    };
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what, where, name, kind, hex;
        words >> what;
        if (what == "new") {
            drop();
            rom.files.clear();
            names.clear();
        } else if (what == "name") {
            words >> name;
            names.push_back(name);
        } else if (what == "file") {
            words >> where >> name >> kind >> hex;
            std::vector<uint8_t> data;
            for (size_t i = 0; i + 1 < hex.size(); i += 2) data.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
            rom.files[name] = {kind, std::move(data)};
        } else if (what == "read") {
            const auto& [_, data] = rom.files["maps/levels/lev/room/room.bmssd"];
            data::FileReader reader(data);
            SceneryFile file;
            if (!read_scenery_file(reader, file)) return 1;
            std::printf("read %zu of %zu: %zu %zu %zu %zu, lights", reader.at(), data.size(), file.models.size(), file.repeated.size(), file.groups.size(), file.lights.size());
            const resource::LightFile lights(rom.files["maps/levels/lev/room/room.bclgt"].data);
            if (!lights.whole()) return 1;
            for (const auto& light : lights.lights()) std::printf(" %d", light.kind);
            std::puts("");
        } else if (what == "boot") {
            files = file::start_files(&rom, &save);
            std::printf("table %d\n", files->table_read);
        } else if (what == "things") {
            g_texture_pool.restart();
            resources = resource::start_resources(&files->devices);
            resources->set_maker(resource::Group::Graphics, resource::make_graphics_resource);
            g_shader_list = new ShaderList(files->devices, *resources);
            g_large_items = new LargeItemPool;
            g_large_items->reset();
            clock.m_delta = 1.0f / 30;
        } else if (what == "level") {
            ++g_step_count;
            file::FilePtr its;
            SceneryFile file;
            if (!files->devices.open_file("maps/levels/lev/room/room.bmssd", &its)) return 1;
            data::FileReader reader(its->bytes());
            if (!read_scenery_file(reader, file)) return 1;
            world.layer = std::make_unique<SceneLayer>(true);
            world.layer->m_groups = world.scenery = new Scenery(*world.layer, file, "", "lev", "room");
            int whole = 0;
            words >> whole;
            if (whole) std::printf("read %zu of %zu\n", reader.at(), reader.at() + reader.left());
        } else if (what == "turn") {
            int on = 0;
            std::string staying;
            words >> name >> on >> staying;
            const StringId group(name.c_str());
            const auto turned = staying.empty() ? world.scenery->turn(group, on) : world.scenery->turn(group, on, StringId(staying.c_str()));
            std::printf("turned %u\n", uint32_t(turned));
        } else if (what == "ison") {
            words >> name;
            std::printf("on %d\n", world.scenery->is_on(StringId(name.c_str())));
        } else if (what == "once") {
            int on = 0;
            words >> name >> on;
            world.scenery->turn_at_once(StringId(name.c_str()), on);
        } else if (what == "differing") {
            std::string first, second;
            int of_second = 0;
            words >> first >> second >> of_second;
            std::vector<uint32_t> found;
            world.scenery->add_differing(StringId(first.c_str()), StringId(second.c_str()), of_second, found);
            std::printf("differing");
            for (const uint32_t one : found) std::printf(" %08x", one);
            std::puts("");
        } else if (what == "strength") {
            float strength = 0;
            words >> name >> strength;
            world.scenery->set_light_strength(StringId(name.c_str()).hash(), strength);
        } else if (what == "thing") {
            int on = 0;
            words >> name >> on;
            world.scenery->turn_thing(StringId(name.c_str()), on);
        } else if (what == "later") {
            float seconds = 0;
            words >> seconds;
            const auto& objects = static_cast<const WorldObjects&>(*world.layer->m_objects);
            for (uint32_t i = 0; i < objects.m_count; ++i)
                if (const auto* const thing = dynamic_cast<const ModelInPass*>(objects.m_all[i]))
                    for (const auto& animation : thing->m_item->model()->m_material_animations)
                        if (animation) animation->m_time = seconds;
        } else if (what == "hide") {
            int hidden = 0, again = 0;
            words >> name >> hidden >> again;
            world.scenery->leave_out(StringId(name.c_str()), hidden, again);
            const auto& objects = static_cast<const WorldObjects&>(*world.layer->m_objects);
            std::printf("hidden");
            for (uint32_t i = 0; i < objects.m_count; ++i) std::printf(" %d", objects.m_all[i]->m_left_out);
            std::puts("");
        } else if (what == "color") {
            std::string material;
            uint32_t which = 0;
            words >> name >> material >> which;
            std::printf("color ");
            if (const float* const its = world.scenery->color_of(StringId(name.c_str()), StringId(material.c_str()), which)) say(its, 16);
            else std::printf("none");
            std::puts("");
        } else if (what == "look") {
            double number[5];
            for (double& each : number) words >> each;
            CameraView view;
            view.make_matrices();
            view.look_back({float(number[0]), float(number[1]), float(number[2])}, float(number[3]), float(number[4]));
            view.work_out();
            ++g_step_count;
            g_large_items->find_seen(view);
            world.looked = true;
            std::printf("sides ");
            say(&view.m_sides, 192);
            std::puts("");
        } else if (what == "step") {
            const auto& objects = static_cast<const WorldObjects&>(*world.layer->m_objects);
            for (uint32_t i = 0; i < objects.m_step_count; ++i)
                if (auto* const light = dynamic_cast<LightInPass*>(objects.m_steps[i])) light->step(1.0f / 30);
        } else if (what == "go") {
            world = World();
            std::printf("left %u %u\n", g_large_items->m_taken, g_large_items->m_used_count);
        }
        if (world.layer) world.show(*resources, names);
    }
    return 0;
}
