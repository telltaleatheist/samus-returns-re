// Our effects of an entity, told what to do by tests/world/fx_component.py: a letter and four numbers for each step, then what the step needs. An event gets a length and a text back: the effects that it shows, numbers
// as their bits.
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "../collision/say_shapes.h"
#include "crt/arm_float.h"
#include "game/base/named_values.h"
#include "game/data/file_reader.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/held_effect.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/graphics/scene_layers.h"
#include "game/graphics/shared_effects.h"
#include "game/graphics/skeleton.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"

using namespace said_shapes;

namespace {

enum Has : uint32_t { kModel = 2, kShown = 4, kGoing = 8, kHasJoint = 16, kLevel = 32 };

struct Taken {
    std::string name;
    std::unique_ptr<HeldEffect> held;
    bool begun = false, was_along = false;
};
std::vector<Taken> effects;

template <class T> T read_one() {
    T value{};
    if (std::fread(&value, sizeof value, 1, stdin) != 1) std::exit(1);
    return value;
}
std::vector<uint8_t> bytes(uint32_t size) {
    std::vector<uint8_t> all(size);
    if (std::fread(all.data(), 1, size, stdin) != size) std::exit(1);
    return all;
}

// An entity with a model of one joint. It stays to the end.
struct Someone {
    CEntity entity;
    CModelUpdaterComponent model;
    Joint* joint = nullptr;
    Someone() {
        auto* const object = new ModelObject;
        object->m_skeleton.reset(static_cast<Skeleton*>(std::calloc(1, sizeof(Skeleton))));   // it is made from a file otherwise
        object->m_skeleton->m_joints = std::vector<Joint>(1);
        object->m_skeleton->m_settled = true;
        joint = &object->m_skeleton->m_joints[0];
        model.m_held = new HeldModel;
        model.m_held->m_object.m_item->m_drawn = object;
    }
    void stand(uint32_t how, float drift, const std::array<Matrix, 3>& places) {
        entity.place.m_matrix = places[0], entity.place.m_known = 7;
        entity.is_going = how & kGoing, entity.drift_factor = drift;
        entity.ways[size_t(Way::kModelUpdater)] = how & kModel ? &model : nullptr;
        ModelInPass& object = model.m_held->m_object;
        object.m_place = {}, object.m_place.take_matrix(places[1]), object.m_shown = how & kShown;
        object.m_item->m_place = {}, object.m_item->m_place.take_matrix(places[2]);   // whose own place is 0, 0, 0 in it
        joint->m_name = StringId(how & kHasJoint ? "DC_Joint" : "another");
    }
};

void say_effects() {
    for (Taken& each : effects) {
        EffectInPass& object = each.held->m_object;
        said += each.name;
        if (each.was_along |= each.held->m_attachment.m_carrier != nullptr) {
            said += " along";
            for (const auto& row : object.m_place.m_matrix.rows)
                for (const float number : row) say(number);
            const Vector3& scale = object.m_place.m_scale;
            say(scale.x, scale.y, scale.z);
            said += "\n";
            continue;
        }
        const Vector3 place = object.m_place.place(), angles = object.m_place.angles(), scale = object.m_place.scale();
        for (const Vector3& v : {place, angles, scale}) say(v.x, v.y, v.z);
        say(object.m_with_scene, object.m_least_speed, object.m_on);
        said += each.begun ? "\n" : " not begun\n";
    }
}

}  // namespace

namespace msr::game {   // in place of src/game/graphics/shared_effects.cpp

EffectPool::~EffectPool() = default;
SharedEffects::~SharedEffects() = default;
void SharedEffects::make_ahead(const StringId&, uint32_t, bool) {}
void SharedEffects::drop(const StringId&) {}
void SharedEffects::step() {}
void SharedEffects::end_all() {}
HeldEffect* SharedEffects::take(const StringId& name) {
    Taken& its = effects.emplace_back(name.c_str(), std::make_unique<HeldEffect>());
    its.held->m_marks = kNoPass;
    EffectInPass& object = its.held->m_object;
    object.m_place.put_at({1, 2, 3}), object.m_place.take_angles({0.5f, 0.25f, 0.125f}), object.m_place.take_scale({2, 2, 2});
    return its.held.get();
}
void SharedEffects::begin(HeldEffect* effect) {
    for (Taken& each : effects)
        if (each.held.get() == effect) each.begun = true, effect->set_on(true);
}
HeldEffect* SharedEffects::fire(const StringId& name, const Vector3& place, const Vector3& angles, float speed, const Vector3& scale) {
    HeldEffect* const its = take(name);
    EffectInPass& object = its->m_object;
    object.set_place(place), object.set_angles(angles), object.set_scale(scale), object.m_with_scene = speed != 1.0f, object.m_least_speed = speed;
    begin(its);
    return its;
}
void tint(HeldEffect*, const float (&)[4]) {}
SharedEffects& shared_effects() {
    static SharedEffects its;
    return its;
}
void end_shared_effects() {}

}  // namespace msr::game

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    std::unique_ptr<LevelShapes> level;
    std::vector<Collider*> all;
    auto& who = *new std::array<Someone, 3>;       // the one with the effects, the player, and another
    who[2].entity.name = StringId("other");
    game_entities().m_stepped.add(StringId("other"), &who[2].entity);
    game_entities().m_player = EntityHandle(&who[1].entity);
    std::unique_ptr<CFXComponent> part;
    struct Step {
        uint32_t what, which, a, b;
    } step;
    while (std::fread(&step, sizeof step, 1, stdin) == 1) {
        Collider* const c = step.which < all.size() ? all[step.which] : nullptr;
        said.clear();
        switch (step.what) {
            case 'f':                                        // the level's two files
                all.clear();
                level = std::make_unique<LevelShapes>();
                if (!level->read_walls(bytes(step.a)) || !level->read_cameras(bytes(step.b))) return 1;
                for (ColliderRow& row : level->m_walls) all.push_back(row.m_collider.get());
                continue;
            case 'k': bytes(step.a), level->use_walls(StringId("collision")); continue;
            case 'p': c->m_place = read_one<Matrix>(), c->m_bounds_are_old = true; continue;
            case 't': c->m_in_tree = step.a != 0; continue;
            case 'c': if (const float by = read_one<float>(); c->m_shape) c->m_shape->scale(by); continue;
            case 'a': level->m_space.add(*c); continue;
            case 's': level->m_space.sort(); continue;
            case 'N': {                                      // a new part. which: it is told to dissolve, by the texts
                part = std::make_unique<CFXComponent>();
                part->entity = &who[0].entity;
                const auto texts = bytes(step.a);
                if (!step.which) continue;
                FunctionCall given;
                given.function = StringId("InitDisolveFX"), given.m30 = true;
                if (!texts.empty()) given.arguments.write(texts.data(), step.a);
                given.arguments.move_to(0);
                if (part->call(given) != 1) return 1;
                continue;
            }
            case 'S':                                        // how all three are and stand
                for (Someone& each : who) each.stand(step.which, std::bit_cast<float>(step.a), read_one<std::array<Matrix, 3>>());
                g_level_shapes = step.which & kLevel ? level.get() : nullptr;
                continue;
            case 'O': part->turned_off(); continue;
            case 'A': part->put_away(); continue;
            case 'V': part->set_visible(step.a != 0); continue;
            case 'E': {
                const auto given = bytes(step.a);
                data::FileReader from(given);
                NamedValues values;
                values.read(from, false);
                effects.clear();
                part->happened(static_cast<int16_t>(step.which), values);
                say_effects();
                break;
            }
            case 'L':                                        // what hangs lets go, and all go along
                for (Taken& each : effects) each.held->m_attachment.let_go();
                [[fallthrough]];
            case 'G':
                for (Someone& each : who) each.model.m_held->m_attachment.carry();
                say_effects();
                break;
            default: return 1;
        }
        const auto size = static_cast<uint32_t>(said.size());
        std::fwrite(&size, 4, 1, stdout);
        std::fwrite(said.data(), 1, size, stdout);
        std::fflush(stdout);
    }
    std::_Exit(0);
}
