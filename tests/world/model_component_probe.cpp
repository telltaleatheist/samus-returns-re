// Our side of tests/world/model_component.py. stdin: a command to a line; stdout: what an entity's model part and its model are then.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/graphics/shader_list.h"
#include "game/graphics/texture_pool.h"
#include "game/reflection/class_table.h"
#include "game/resource/graphics_resource.h"
#include "game/resource/resource_manager.h"
#include "game/world/actor_actions.h"
#include "game/world/actor_class_parts.h"
#include "game/world/animation_component.h"
#include "game/world/entity.h"
#include "game/world/model_component.h"

#include "printing_cartridge.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr const char* kFiles[] = {"actors/one/models/one.bcmdl", "actors/one/models/two.bcmdl", "actors/one/models/one.bcskla"};

unsigned bits(float value) { return std::bit_cast<uint32_t>(value); }

void say(const void* from, size_t bytes) {
    for (size_t i = 0; i < bytes; i += 4) {
        uint32_t word;
        std::memcpy(&word, static_cast<const uint8_t*>(from) + i, 4);
        std::printf("%08x", word);
    }
}

struct There {
    CEntity entity;
    AnimationTreeFile file{StringId("")};
    Action action{1};
    CSkeletalAnimationNode node;
    CAnimationComponent animation;
    CCharClassModelUpdaterComponent settings;
    std::unique_ptr<CModelUpdaterComponent> part;
};

void show(There& there, resource::ResourceManager& resources) {
    std::printf("uses");
    for (const char* const name : kFiles) {
        const resource::Resource* const one = resources.find(StringId(name).hash());
        one ? std::printf(" %d", one->uses()) : std::printf(" -");
    }
    std::puts("");
    if (!there.part) return;
    const CModelUpdaterComponent& p = *there.part;
    std::printf("part %08x %08x %d %d %d %08x%08x%08x %08x ", unsigned(p.m_pass), bits(p.m_floor), p.m_seen_at != 0, p.m_in_view, p.m_visible, bits(p.m_shakes_for), bits(p.m_shakes_by),
                bits(p.m_since_shake), p.m_root.hash());
    say(&p.m_place_offset, 12), say(&p.m_angle_offset, 12);
    std::printf(" %d hidden %d place %u ", p.m_steps_at_once, p.is_out_of_view(), there.entity.place.m_known);
    say(&there.entity.place.m_matrix, 64), say(&there.entity.place.m_angles, 12), say(&there.entity.place.m_scale, 12);
    std::puts("");
    if (!p.m_held) return;
    const ModelInPass& t = p.m_held->m_object;
    const DrawnModel& item = *t.m_item;
    std::printf("held %u on %d shown %d %d moved %d settled %d %d around ", p.m_held->m_marks >> 12 & 0xF, t.m_on, t.m_shown, item.m_shown, t.m_moved, item.m_settled, item.m_with_scene);
    say(&t.m_bounds.m_radius, 16);
    std::printf(" item ");
    say(&item.m_bounds.m_radius, 16);
    std::printf(" ");
    say(&item.m_place.m_matrix, 64);
    std::printf("\nparts");
    for (const ObjectMeshId& id : item.model()->m_ids) std::printf(" %08x:%d", id.m_name.hash(), id.m_shown);
    std::printf("\njoints");
    for (const Joint& joint : item.model()->m_skeleton->m_joints) std::printf(" "), say(&joint.m_in_model, 64);
    std::puts("");
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    build_classes();
    g_drawer = static_cast<Drawer*>(std::calloc(1, sizeof(Drawer)));   // only its speed is looked at
    g_drawer->m_speed = 1;
    GameClock clock;
    g_clock = &clock;
    clock.restart();
    clock.m_start -= 5'000'000;
    auto* const drawing = static_cast<FrameDrawing*>(std::calloc(1, sizeof(FrameDrawing)));
    drawing->m_scene = new Scene;
    g_frame_drawing = drawing;
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));   // only whether it is fusion mode
    Cartridge rom("rom:/"), save("save:/");
    std::unique_ptr<file::Files> files;
    std::unique_ptr<resource::ResourceManager> resources;
    std::unique_ptr<There> there;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what, name;
        words >> what;
        const auto number = [&] {
            double value = 0;
            words >> value;
            return value;
        };
        const auto raw = [&](char end = ' ') {
            std::string text;
            words >> std::ws;
            std::getline(words, text, end);
            return std::bit_cast<float>(uint32_t(std::stoul(text, nullptr, 16)));
        };
        const auto vector = [&] {
            const float x = raw(), y = raw(), z = raw();
            return Vector3{x, y, z};
        };
        CModelUpdaterComponent* const part = there ? there->part.get() : nullptr;
        if (what == "new") {
            there.reset();
            resources.reset();
            delete g_shader_list;
            g_shader_list = nullptr;
            files.reset();
            rom.files.clear(), save.files.clear();
            g_game->m_fusion = g_drawer->m_in_cutscene = false;
            continue;
        } else if (what == "name") {
            continue;
        } else if (what == "file") {
            std::string device, kind, hex;
            words >> device >> name >> kind >> hex;
            std::vector<uint8_t> data;
            for (size_t i = 0; i + 1 < hex.size(); i += 2) data.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
            rom.files[name] = {kind, std::move(data)};
            continue;
        } else if (what == "boot") {
            files = file::start_files(&rom, &save);
            std::printf("table %d\n", files->table_read);
            continue;
        } else if (what == "part") {
            g_texture_pool.restart();
            resources = resource::start_resources(&files->devices);
            resources->set_maker(resource::Group::Graphics, resource::make_graphics_resource);
            g_shader_list = new ShaderList(files->devices, *resources);
            there = std::make_unique<There>();
            for (Vector3* const offset : {&there->settings.place_offset, &there->settings.angle_offset}) {
                offset->x = raw(','), offset->y = raw(',');
                offset->z = raw();
            }
            there->entity.on = true;
            there->entity.waits_for_group = false;
            there->part = std::make_unique<CModelUpdaterComponent>();
            there->part->entity = &there->entity;
            there->part->settings = &there->settings;
            there->entity.ways[size_t(Way::kModelUpdater)] = there->part.get();
            there->part->pre_begin_play();
        } else if (what == "ask") {
            std::string data;
            FunctionCall given;
            words >> name;
            given.m30 = number() != 0;
            words >> data;
            given.function = StringId(name.c_str());
            for (size_t i = 0; data != "-" && i + 1 < data.size(); i += 2) {
                const auto byte = static_cast<uint8_t>(std::stoi(data.substr(i, 2), nullptr, 16));
                given.arguments.write(&byte, 1);
            }
            given.arguments.move_to(0);
            if (!call_function(*part, given.function, given.arguments)) std::printf("answer %d\n", part->call(given));
        } else if (what == "turn") {
            const bool on = number() != 0;
            there->entity.on = on;
            on ? part->turned_on() : part->turned_off();
        } else if (what == "matrix") {
            Matrix whole;
            for (auto& row : whole.rows)
                for (float& each : row) each = raw();
            there->entity.place.take_matrix(whole);
        } else if (what == "step") {
            ++g_step_count;
            part->step(float(number()));
        } else if (what == "scene") {
            if (part->m_held) part->m_held->m_object.step(float(number()));
        } else if (what == "seen") {
            if (part->m_held) part->m_held->m_object.make_ready(number() != 0);
        } else if (what == "put") {
            there->entity.put_at(vector());
        } else if (what == "face") {
            there->entity.face(vector());
        } else if (what == "going") {
            there->entity.mE4 = uint32_t(number());
        } else if (what == "fusion") {
            g_game->m_fusion = number() != 0;
        } else if (what == "around") {
            part->m_turned_around = number() != 0;
        } else if (what == "action") {
            const auto flags = int32_t(number());
            there->action.flags = uint32_t(std::max(flags, 0));
            there->node.m_playing.m28 = flags < 0 ? nullptr : &there->action;
            if (!there->animation.m_tree) {
                there->animation.m_tree = new AnimationTree(there->file);
                there->animation.m_tree->m_animated.push_back(&there->node);
                there->entity.ways[size_t(Way::kAnimation)] = &there->animation;
            }
        } else if (what == "cutscene") {
            g_drawer->m_in_cutscene = number() != 0;
        } else if (what == "group") {
            there->entity.waits_for_group = number() != 0;
        } else if (what == "shake") {
            const float seconds = float(number());
            part->shake(seconds, float(number()));
        } else if (what == "drop") {
            there->entity.ways[size_t(Way::kModelUpdater)] = nullptr;
            there->part.reset();
        }
        show(*there, *resources);
    }
    return 0;
}
