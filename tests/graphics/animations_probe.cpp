// Our side of tests/graphics/animations.py. stdin: a command to a line; stdout: where a model's joints are then.
#include <cstdio>
#include <cstring>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "game/file/pack_manager.h"
#include "game/graphics/animation.h"
#include "game/graphics/shader_list.h"
#include "game/resource/model.h"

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

void show(const Scene& s) {
    const MixedAnimation& main = *s.player->m_main;
    std::printf("at ");
    say(&main.m_frame, 8);
    std::printf(" mixed ");
    say(&main.m_mixed, 12);
    std::printf(" only %zu changed %d\n", main.m_only.size(), s.player->m_changed);
    for (const Joint& joint : s.model.m_skeleton->m_joints) {
        std::printf("joint %td ", &joint - s.model.m_skeleton->m_joints.data());
        say(joint.m_place, sizeof(Matrix));
        std::printf(" ");
        say(&joint.m_in_model, sizeof(Matrix));
        std::printf(" ");
        joint.m_moved ? say(joint.m_moved.get(), sizeof(Matrix)) : void(std::printf("-"));
        std::puts("");
    }
    for (const ObjectMesh& mesh : s.model.m_meshes)
        for (const ObjectPart& part : mesh.m_parts) std::printf("part %08x\n", checksum(part.m_rows.data(), part.m_rows.size() * sizeof(JointRows)));
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    Cartridge rom("rom:/"), save("data:/");
    std::unique_ptr<file::Files> files;
    std::unique_ptr<resource::ResourceManager> resources;
    std::unique_ptr<Scene> scene;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream words(line);
        std::string what, where, name, kind, hex;
        words >> what;
        if (what == "new") {
            scene.reset();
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
        } else if (what == "models") {
            g_texture_pool.restart();
            resources = resource::start_resources(&files->devices);
            resources->set_maker(resource::Group::Graphics, resource::make_graphics_resource);
            g_shader_list = new ShaderList(files->devices, *resources);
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
