// Our side of tests/graphics/animations.py and scene_models.py. stdin: a command to a line; stdout: where a model's joints are then.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "game/engine/game_clock.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/drawer.h"
#include "game/graphics/model_in_pass.h"
#include "game/graphics/model_motion.h"
#include "game/graphics/shader_list.h"
#include "game/resource/model.h"
#include "game/world/actor_actions.h"
#include "game/world/entity.h"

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

uint32_t checksum(const void* from, size_t bytes) { return ~name_hash({static_cast<const char*>(from), bytes}); }

struct Scene {
    ModelObject model;
    Pose pose;
    std::map<std::string, LoadedAnimation> loaded;
    std::unique_ptr<AnimationPlayer> player;
};

void show_joints(const ModelObject& model);

void show(const Scene& s) {
    const MixedAnimation& main = *s.player->m_main;
    std::printf("at ");
    say(&main.m_frame, 8);
    std::printf(" mixed ");
    say(&main.m_mixed, 12);
    std::printf(" only %zu changed %d\n", main.m_only.size(), s.player->m_changed);
    show_joints(s.model);
}

void show_joints(const ModelObject& model) {
    for (const Joint& joint : model.m_skeleton->m_joints) {
        std::printf("joint %td ", &joint - model.m_skeleton->m_joints.data());
        say(joint.m_place, sizeof(Matrix));
        std::printf(" ");
        say(&joint.m_in_model, sizeof(Matrix));
        std::printf(" ");
        joint.m_moved ? say(joint.m_moved.get(), sizeof(Matrix)) : void(std::printf("-"));
        std::puts("");
    }
    for (const ObjectMesh& mesh : model.m_meshes)
        for (const ObjectPart& part : mesh.m_parts) std::printf("part %08x\n", checksum(part.m_rows.data(), part.m_rows.size() * sizeof(JointRows)));
}

void show(const DrawnModel& thing, resource::ResourceManager& resources) {
    std::printf("thing ");
    say(&thing.m_bounds.m_radius, 48);
    std::printf(" %d place ", thing.m_bounds.m_has_none);
    say(&thing.m_place.m_matrix, sizeof(Matrix));
    std::printf(" shown %d holds %d with scene %d corners %d", thing.m_shown, thing.m_holds_still, thing.m_with_scene, thing.m_corner_lights);
    if (thing.model())
        for (const Material& material : thing.model()->m_materials) std::printf(" %d", material.m_corner_lights);
    std::printf("\nuses");
    for (const char* const name : {"one.bcmdl", "two.bcmdl", "one.bcskla"}) {
        const resource::Resource* const one = resources.find(StringId(name).hash());
        one ? std::printf(" %d", one->uses()) : std::printf(" -");
    }
    std::printf("\nmoves");
    for (const auto& animation : thing.model()->m_material_animations)
        if (animation) {
            std::printf(" %d:", animation->m_runs);
            say(&animation->m_time, 4);
        }
    std::puts("");
    if (const AnimationPlayer* const player = thing.m_motion->m_player) {
        std::printf("at ");
        say(&player->m_main->m_frame, 8);
        std::printf(" mixed ");
        say(&player->m_main->m_mixed, 12);
        std::printf(" runs %d over %d\n", player->m_main->m_runs, player->m_starts_over);
    }
    show_joints(*thing.model());
}

struct ModelPart : CComponent {
    DrawnModel* drawn_model() override { return thing; }
    DrawnModel* thing = nullptr;
};

// A tree on the thing's model, for tree_steps.py.
struct OnTree {
    ~OnTree() { entity.ways = {}; }
    ModelPart model;
    CEntity entity;
    std::unique_ptr<AnimationTreeFiles> files;
    std::unique_ptr<AnimationTree> tree;
    std::map<std::string, std::unique_ptr<Action>> actions;   // each with one animation, by its file

    // The words after the command. True: it was one of the tree's.
    bool answer(const std::string& what, std::istringstream& words, const file::Registry& devices, DrawnModel& thing, resource::ResourceManager& resources) {
        const auto number = [&] {
            double value = 0;
            words >> value;
            return float(value);
        };
        if (what == "act") {
            std::string name;
            words >> name;
            auto& action = actions[name] = std::make_unique<Action>(1);
            action->animations.add(StringId("Default"), {KeptAnimation::load(resources, StringId(name.c_str())).release(), StringId()});
            ::show(thing, resources);
            return true;
        }
        if (what == "tree") {
            std::string name;
            words >> name;
            ObjectPlace& place = entity.place;
            const float angle = number(), scale = number();
            place.take_angles({0.3f, angle, 0.0f});
            place.take_scale({scale, scale, scale});
            place.put_at({number(), number(), number()});
            thing.move(place);
            files = std::make_unique<AnimationTreeFiles>(devices);
            tree = files->make(StringId(name.c_str()));
            model.thing = &thing;
            entity.ways[static_cast<size_t>(Way::kModelUpdater)] = &model;
            tree->belong_to(entity);
        } else if (!tree) {
            return false;
        } else if (what == "plays") {
            const auto node = size_t(number());
            std::string name;
            words >> name;
            const float seconds = number();
            tree->m_animated[node]->play(seconds, *actions[name], uint32_t(number()));
        } else if (what == "share") {
            CAnimTreeNode* const root = tree->m_nodes[0];
            const auto of = uint32_t(number());
            root->set_share(number(), of);
        } else if (what == "again") {
            tree->start_again();
        } else if (what == "advance") {
            const float seconds = number();
            tree->step(seconds, number() != 0);
            ++g_step_count;
            thing.step(seconds);
        } else {
            auto* const control = tree->m_controls[size_t(number())].get();
            auto* const look = dynamic_cast<CLookAtPosControl*>(control);
            if (what == "on") control->turn_on();
            if (what == "off") control->turn_off();
            if (what == "fades") control->m28 = number(), control->m2C = number();
            if (what == "until") control->m18 = true, control->m1C = number();
            if (what == "puts") control->m_control->m0C = place_turn_and_scale({number(), number(), number()}, {number(), number(), number()}, {1, 1, 1});
            if (what == "looks") look->m40[0] = number(), look->m40[1] = number(), look->m40[2] = number();
            if (what == "holds") look->m78 = number(), look->m5C[3] = number(), look->m5C[4] = number(), look->m5C[5] = number();
        }
        show(thing);
        return true;
    }

    void show(const DrawnModel& thing) const {
        std::printf("tree %d %d\n", tree->m_player->m_starts_over, tree->m_player->m_changed);
        for (const CAnimatedNode* const node : tree->m_animated) {
            std::printf("node %d ", node->m_runs);
            say(&node->m_share, 4);
            std::printf(" %d%d%d%d%d ", node->m54, node->m55, node->m56, node->m57, node->m58);
            say(&node->m_animation->m_frame, 8);
            std::printf(" only %zu\n", node->m_animation->m_only.size());
        }
        for (const auto& control : tree->m_controls) {
            std::printf("control %d %d ", control->m_runs, control->m18);
            say(&control->m1C, 4);
            std::printf(" %d %d ", control->m30, control->m3C);
            say(&control->m34, 8);
            std::printf(" ");
            say(&control->m_control->m04, 4);
            std::printf(" ");
            say(&control->m_control->m0C, sizeof(Matrix));
            std::printf(" %d %d%d", control->m_control->m_space, control->m_control->m52, control->m_control->m53);
            if (const auto* const look = dynamic_cast<const CLookAtPosControl*>(control.get())) {
                std::printf(" ");
                say(look->m40, 24);
                std::printf(" %d %d", look->m58, look->m5A);
            }
            std::puts("");
        }
        show_joints(*thing.model());
    }
};

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    Cartridge rom("rom:/"), save("data:/");
    std::unique_ptr<file::Files> files;
    std::unique_ptr<resource::ResourceManager> resources;
    std::unique_ptr<Scene> scene;
    std::unique_ptr<DrawnModel> thing;
    std::unique_ptr<OnTree> on_tree;
    g_drawer = static_cast<Drawer*>(std::calloc(1, sizeof(Drawer)));   // only its speed is looked at
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what, where, name, kind, hex;
        words >> what;
        if (what == "new") {
            scene.reset();
            thing.reset();   // before the tree, whose player moves it
            on_tree.reset();
            delete std::exchange(g_shader_list, nullptr);
            resources.reset();
            files.reset();
            rom.files.clear();
        } else if (what == "file") {
            words >> where >> name >> kind >> hex;
            std::vector<uint8_t> data;
            for (size_t i = 0; i + 1 < hex.size(); i += 2) data.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
            rom.files[name] = {kind, std::move(data)};
        } else if (what == "boot") {
            files = file::start_files(&rom, &save);
            std::printf("table %d\n", files->table_read);
        } else if (what == "models" || what == "things") {
            g_texture_pool.restart();
            resources = resource::start_resources(&files->devices);
            resources->set_maker(resource::Group::Graphics, resource::make_graphics_resource);
            g_shader_list = new ShaderList(files->devices, *resources);
            if (what == "things") {
                g_drawer->m_speed = 1;
                thing = std::make_unique<DrawnModel>();
                on_tree = std::make_unique<OnTree>();
                std::printf("thing ");
                say(&thing->m_bounds.m_radius, 48);
                std::printf(" %d place ", thing->m_bounds.m_has_none);
                say(&thing->m_place.m_matrix, sizeof(Matrix));
                std::printf(" shown %d holds %d with scene %d corners %d\n", thing->m_shown, thing->m_holds_still, thing->m_with_scene, thing->m_corner_lights);
            }
        } else if (what == "scene" || what == "fetch") {
            if (what == "scene") name = "one.bcmdl"; else words >> name;
            auto* const one = dynamic_cast<resource::GraphicsResource*>(resources->load(StringId(name.c_str()), resource::Group::Graphics, resource::kPlain));
            std::printf("loaded %08x\n", one ? one->name() : 0);
            if (!one) return 1;
            if (what == "scene") {
                scene = std::make_unique<Scene>();
                scene->model.set_resource(one);
                scene->pose.begin(*scene->model.m_skeleton);
                hang_in(scene->model, scene->pose);
                scene->player = std::make_unique<AnimationPlayer>(scene->model);
                scene->player->m_main->m_runs = true;
            } else {
                LoadedAnimation& animation = scene->loaded[name];
                animation.set(one);
                std::printf("length %d ", animation.m_frames);
                say(&animation.m_seconds, 4);
                std::puts("");
            }
        } else if (thing && on_tree && on_tree->answer(what, words, files->devices, *thing, *resources)) {
        } else if (thing) {
            double number = 0;
            if (what == "give") {
                words >> name;
                resource::Resource* const one = resources->load(StringId(name.c_str()), resource::Group::Graphics, resource::kPlain);
                std::printf("loaded %08x\n", one ? one->name() : 0);
                thing->show(one);
            }
            words >> number;
            if (what == "shown") thing->m_shown = number != 0;
            if (what == "hold") thing->m_holds_still = number != 0;
            if (what == "corners") thing->set_corner_lights(number != 0);
            if (what == "scene_speed") g_drawer->m_speed = float(number);
            if (what == "move") {
                ++g_step_count;
                thing->step(float(number));
                std::printf("settled %d\n", thing->m_settled);
                thing->m_settled = false;
            }
            show(*thing, *resources);
        } else if (scene) {
            MixedAnimation& main = *scene->player->m_main;
            if (what == "play") words >> name;
            double number = 0;
            int held = 0;
            words >> number >> held;
            const auto joint = [&] { return scene->model.m_skeleton->m_joints[size_t(number)].m_name.hash(); };
            if (what == "play") main.play(float(number), scene->loaded[name].m_object.get());
            if (what == "speed") main.m_speed = float(number);
            if (what == "frame") main.set_frame(float(number));
            if (what == "only") main.only(joint());
            if (what == "only_from") main.only_from(joint());
            if (what == "turns") main.m_turns_with_parent = true;
            if (what == "over") scene->player->m_starts_over = true;
            if (what == "step" && scene->player->move(scene->pose, float(number), held != 0)) scene->model.settle();
        }
        if (scene) show(*scene);
    }
    return 0;
}
