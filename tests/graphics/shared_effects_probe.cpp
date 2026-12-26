// Our shared effects, for tests/graphics/shared_effects.py: of each game three files, the seed, and what is done, each as twelve words and where the sets of the effects made by it lie. After each it
// says what was loaded, who is in the pools, and how each that was fired stands.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "effect_in_pass_said.h"
#include "game/file/pack_manager.h"
#include "game/graphics/drawer.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/scene.h"
#include "game/graphics/shader_list.h"
#include "game/graphics/shared_effects.h"

namespace {

const char* const kNames[] = {"actors/weapons/thing/fx/first.bcptl", "system/fx/second.bcptl", "maps/third.bcptl"};

struct Files : file::Storage {
    std::map<std::string, std::vector<uint8_t>> all;
    file::Status read(const std::string& path, std::vector<uint8_t>* out) override {
        const auto at = all.find(path);
        if (at == all.end()) return file::Status::NotFound;
        *out = at->second;
        return file::Status::Ok;
    }
    file::Status size(const std::string&, uint64_t*) override { return file::Status::NotFound; }
    file::Status write(const std::string&, const uint8_t*, size_t) override { return file::Status::NoSize; }
};

template <class T> bool take(T& value) { return std::fread(&value, sizeof value, 1, stdin) == 1; }

resource::ResourceManager* loads = nullptr;
size_t first_folders = 0;

resource::Resource* make_and_say(file::FilePtr file, const StringId& name, uint8_t kind) {
    std::printf("loaded with");
    for (size_t i = first_folders; i < loads->folders().size(); ++i) std::printf(" %s", loads->folders()[i].c_str());
    std::puts("");
    return resource::make_graphics_resource(std::move(file), name, kind);
}

std::vector<HeldEffect*> all_of(const SharedEffects& effects) {
    std::vector<HeldEffect*> all;
    for (const auto& [name, pool] : effects.m_pools)
        for (HeldEffect* const each : pool->m_effects)
            if (each) all.push_back(each);
    for (HeldEffect* const each : effects.m_fired)
        if (std::ranges::find(all, each) == all.end()) all.push_back(each);
    return all;
}

void say_all(const SharedEffects& effects, const ScenePass& pass, size_t folders) {
    std::printf("in the pass %u, folders %zu\n", pass.m_objects.size(), folders);
    std::map<const HeldEffect*, std::string> where;
    for (const char* const name : kNames) {
        const auto pool = effects.m_pools.find(StringId(name).hash());
        if (pool == effects.m_pools.end()) continue;
        std::printf("pool %s asked for %d taken %x:", name, pool->second->m_uses, pool->second->m_taken);
        for (size_t i = 0; i < pool->second->m_effects.size(); ++i) {
            const HeldEffect* const each = pool->second->m_effects[i];
            each ? std::printf(" %d", each->m_object.m_on) : std::printf(" none");
            if (each) where[each] = std::string(name) + " " + std::to_string(i);
        }
        std::puts("");
    }
    for (HeldEffect* const each : effects.m_fired) {
        std::printf("fired %s marks %x by %d %x\n", where.contains(each) ? where[each].c_str() : "alone", each->m_marks, each->m_object.m_with_scene, bits(each->m_object.m_least_speed));
        say(static_cast<EffectInPass&>(each->m_object));
    }
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    Drawer drawer;
    g_drawer = &drawer;
    drawer.m_speed = 1.0f;
    uint32_t size, seed, count;
    while (take(size)) {
        Files rom, save;
        for (int i = 0; i < 3; ++i) {
            if (i > 0 && !take(size)) return 1;
            std::vector<uint8_t>& data = rom.all[kNames[i]];
            data.resize(size);
            if (std::fread(data.data(), 1, size, stdin) != size) return 1;
        }
        if (!take(seed) || !take(count)) return 1;
        const auto files = file::start_files(&rom, &save);
        const auto resources = resource::start_resources(&files->devices);
        resources->set_maker(resource::Group::Graphics, make_and_say);
        loads = resources.get();
        first_folders = resources->folders().size();
        ShaderList shaders(files->devices, *resources);
        g_shader_list = &shaders;
        Scene scene;
        FrameDrawing drawing;
        drawing.m_scene = &scene;
        g_frame_drawing = &drawing;
        {
            SharedEffects effects;
            crt::seed_random(seed);
            for (uint32_t i = 0; i < count; ++i) {
                uint32_t what[12], sets, stands_for;
                if (!take(what) || !take(sets)) return 1;
                const auto number = [&](int n) { return std::bit_cast<float>(what[n]); };
                const StringId name(kNames[what[1] % 3]);
                const std::vector<HeldEffect*> before = all_of(effects);
                switch (what[0]) {
                    case 0: effects.make_ahead(name, what[2], what[3]); break;
                    case 1: effects.drop(name); break;
                    case 2: effects.fire(name, {number(2), number(3), number(4)}, {number(5), number(6), number(7)}, number(8), {number(9), number(10), number(11)}); break;
                    case 3:
                        for (HeldEffect* const each : effects.m_fired) each->m_object.step(number(2));
                        effects.step();
                        break;
                    case 4:
                        for (HeldEffect* const each : effects.m_fired) each->m_object.make_ready(what[2]);
                        break;
                    case 5:
                        if (!effects.m_fired.empty()) static_cast<EffectInPass&>(effects.m_fired[what[2] % effects.m_fired.size()]->m_object).m_left = number(3);
                        break;
                    case 6:
                        if (!effects.m_fired.empty()) tint(effects.m_fired[what[2] % effects.m_fired.size()], {number(3), number(4), number(5), number(6)});
                        break;
                    default: effects.end_all();
                }
                for (HeldEffect* const each : all_of(effects)) {
                    if (std::ranges::find(before, each) != before.end()) continue;
                    for (ParticleSet& set : each->m_object.particles()->m_sets) {
                        if (sets == 0 || !take(stands_for)) return 2;
                        set.m_stands_for = stands_for, --sets;
                    }
                }
                if (sets != 0) return 3;
                say_all(effects, *scene.m_passes[kPassWorld], resources->folders().size() - first_folders);
            }
        }
        g_frame_drawing = nullptr;
        drawing.m_scene = nullptr;
        g_shader_list = nullptr;
        std::fflush(stdout);
        if (resources->count() != 0) return 4;   // every effect gave its file back
    }
    return 0;
}
