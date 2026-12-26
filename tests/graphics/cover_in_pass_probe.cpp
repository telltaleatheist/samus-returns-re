// Our materials over other models, for tests/graphics/cover_in_pass.py: of each its color and how it is drawn, three models, and what is done with them, each as eight words. After each it says how the object, its color
// and the models stand.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <memory>

#include "crt/arm_float.h"
#include "effect_in_pass_said.h"
#include "game/graphics/cover_in_pass.h"
#include "game/graphics/drawer.h"
#include "game/graphics/skeleton.h"
#include "game/engine/game_clock.h"
#include "game/resource/model_file.h"

namespace {

constexpr int kModels = 3;

template <class T> bool take(T& value) { return std::fread(&value, sizeof value, 1, stdin) == 1; }

struct ModelSaid { uint32_t materials[2][2], parts[3], shown[3], made[3]; };

// How long its own model was stepped, by an animation that moves nothing.
struct Clock : MaterialAnimation {
    using MaterialAnimation::MaterialAnimation;
    void step(float seconds) override { m_stepped = seconds; }
    float m_stepped = 0.0f;
};

struct World {
    const StringId names[5]{StringId(), StringId("head"), StringId("tail"), StringId("shell"), StringId("eyes")};
    std::unique_ptr<ModelObject> models[kModels];
    const ModelObject* addresses[kModels]{};
    resource::ModelMaterial from[kModels][2]{};

    int number_of(const ModelObject* model) const {
        for (int i = 0; i < kModels; ++i)
            if (addresses[i] == model) return i;
        return -1;
    }
    int number_of(const StringId& name) const {
        for (int i = 0; i < 5; ++i)
            if (names[i] == name) return i;
        return -1;
    }
    void make(int which, const ModelSaid& its) {
        models[which] = std::make_unique<ModelObject>();
        ModelObject& model = *models[which];
        addresses[which] = &model;
        model.m_materials.reserve(2), model.m_ids.reserve(3);
        for (int i = 0; i < 2; ++i) {
            from[which][i].state.depth_write = uint8_t(its.materials[i][0]), from[which][i].state.depth_compare = its.materials[i][1];
            Material& material = model.m_materials.emplace_back();
            material.m_from = &from[which][i], material.m_state = from[which][i].state;
        }
        for (int i = 0; i < 3; ++i) {
            ObjectMeshId& id = model.m_ids.emplace_back();
            id.m_name = names[its.parts[i]], id.m_shown = its.shown[i] != 0;
            model.m_nodes.push_back({nullptr, &model.m_materials[its.made[i]], &id});
        }
    }
};

void say(const CoverInPass& one, const Material& own, const World& world, float stepped) {
    const ModelCover& cover = one.m_item.m_cover;
    std::printf("object %d %d %d %d\n", one.m_seen, one.m_can_be_unseen, one.m_shown, one.m_on);
    say_bits("numbers", one.m_fade_left, one.m_until_turned, stepped);
    say_bits("color", cover.m_color[0], cover.m_color[1], cover.m_color[2], cover.m_color[3]);
    const float* const mix = own.m_mix[0];
    std::printf("shown %x %x %x %x %d %d %d %d\n", bits(mix[0]), bits(mix[1]), bits(mix[2]), bits(mix[3]), own.m_mix_bytes[0][0], own.m_mix_bytes[0][1], own.m_mix_bytes[0][2], own.m_mix_bytes[0][3]);
    std::printf("lies on");
    for (const auto& [model, part] : cover.m_covered) std::printf(" %d:%d", world.number_of(model), world.number_of(part));
    std::printf("\nparts %zu\n", one.m_item.m_parts.size());
    for (const auto& model : world.models) {
        if (!model) {
            std::puts("gone");
            continue;
        }
        std::printf("model");
        for (const Material& material : model->m_materials) std::printf(" %d %u", material.m_state.depth_write, material.m_state.depth_compare);
        std::printf(" parts");
        for (const ObjectMeshId& id : model->m_ids) std::printf(" %d %d", id.m_shown, id.m_shown_before);
        std::puts("");
    }
}

}  // namespace

int main() {
    crt::set_game_float_mode();
    Drawer drawer;
    g_drawer = &drawer;
    struct {
        float color[4];
        uint32_t writes, moved;
        ModelSaid models[kModels];
        uint32_t count;
    } its;
    while (take(its)) {
        World world;
        resource::ModelMaterial from{};
        Material own;   // outlives the model here, so that it can be said after stop(), too
        CoverInPass one;
        CoverItem& item = one.m_item;
        drawer.m_speed = 1.0f;
        for (int i = 0; i < kModels; ++i) world.make(i, its.models[i]);
        std::copy_n(its.color, 4, from.colors.mix[0]);
        from.state.depth_write = uint8_t(its.writes);
        own.m_from = &from, own.m_state = from.state;
        own.m_mix[0] = its.moved ? its.color : from.colors.mix[0];
        item.m_model = std::make_unique<ModelObject>();
        item.m_model->m_skeleton.reset(static_cast<Skeleton*>(std::calloc(1, sizeof(Skeleton))));   // it is made from a file otherwise
        item.m_model->m_skeleton->m_settled = true;
        const resource::ModelMaterialAnimation no_file{};
        auto* const clock = new Clock(no_file);
        item.m_model->m_material_animations.emplace_back(clock);
        item.m_cover.set_material(&own);
        one.m_alpha = item.m_cover.m_color[3];
        say(one, own, world, 0.0f);
        for (uint32_t i = 0; i < its.count; ++i) {
            uint32_t what[8];
            if (!take(what)) return 1;
            ++g_step_count;
            if (item.m_model) clock->m_stepped = 0.0f;
            const auto number = [&](int n) { return std::bit_cast<float>(what[n]); };
            switch (what[0]) {
                case 0: one.step(number(1)); break;
                case 4: one.set_on(what[1]); break;
                case 5: one.set_shown(what[1]); break;
                case 6: one.make_ready(what[1]); break;
                case 8: one.fade_to(number(2), number(1), number(3), what[4] != 0, what[5] != 0); break;
                case 9: one.m_until_turned = number(1), one.m_turned_on = what[2]; break;
                case 10: one.m_least_speed = number(1), one.m_with_scene = what[2], drawer.m_speed = number(3); break;
                case 20: item.lay_on(*world.models[what[1]], what[2] != 0); break;
                case 21: item.m_cover.take_off(*world.models[what[1]]); break;
                case 22: item.add_part(world.names[what[1]]); break;
                case 23: world.models[what[1]].reset(); break;
                case 24: std::printf("begins %d\n", world.number_of(item.m_cover.begin(what[1])) + 1); break;
                case 25: item.m_cover.end(what[1]); break;
                default: one.stop();
            }
            say(one, own, world, item.m_model ? clock->m_stepped : 0.0f);
        }
        std::fflush(stdout);
    }
    return 0;
}
