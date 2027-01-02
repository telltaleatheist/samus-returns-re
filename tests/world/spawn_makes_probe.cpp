// What a spawn point makes, on the requests of tests/world/spawn_makes.py, which has the original's side. The source of the game is compiled into this program with the making of an entity, its parts and the ground stood in for
// by ones that say what they are told. stdin: a request to a line; stdout: what was called, what is kept, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/collision/space.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/held_model.h"
#include "game/graphics/model_object.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/declare.h"
#include "game/script/arguments.h"
#include "game/script/script_host.h"
#include "game/world/actor_class_parts.h"
#include "game/world/actor_classes.h"
#include "game/world/ai_component.h"
#include "game/world/animation_component.h"
#include "game/world/entity_lists.h"
#include "game/world/entity_store.h"
#include "game/world/fleech_swarm.h"
#include "game/world/inventory_component.h"
#include "game/world/level_loading.h"
#include "game/world/level_shapes.h"
#include "game/world/model_component.h"
#include "game/world/movement.h"
#include "game/world/scenario.h"
#include "game/world/scenario_entities.h"
#include "game/world/script_component.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "game/world/start_point.h"

namespace msr::game {
namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
void say(const char* what, const Vector3& at) { std::printf("%s %x %x %x\n", what, bits(at.x), bits(at.y), bits(at.z)); }

// Says where it is put, and how turned.
struct Witness : CComponent {
    void placed(const Vector3& at) override { say("put", at); }
    void turned(const Vector3& angles) override { say("faces", angles); }
};
struct ShimAnimation : CComponent {
    bool play(const StringId& name, float seconds, uint32_t flags) { return std::printf("plays %s %x %x\n", name.c_str(), bits(seconds), flags), name.hash() != missing.hash(); }
    void step(float delta) override { std::printf("animation steps %x\n", bits(delta)); }
    StringId m_spawn_action, missing;
};
struct ShimObject {
    void step_at_once(float delta, bool all) { std::printf("model steps %x %d\n", bits(delta), all); }
};
struct ShimHeld { ShimObject m_object; };
struct ShimModel : CComponent {
    void show_part(const StringId&, bool) {}
    ShimHeld* m_held = nullptr;
};
struct ShimAI : CComponent {
    void came_from_point() { std::printf("AI hears it, made by %s\n", entity->made_by.c_str()); }
};
ShimAnimation* shim_animation_of(const CEntity& of) { return static_cast<ShimAnimation*>(of.way(Way::kAnimation)); }
struct ShimClasses {
    CCharClass* find(const StringId& name) const { return name.hash() == StringId("unknown").hash() ? nullptr : reinterpret_cast<CCharClass*>(const_cast<ShimClasses*>(this)); }
    bool use(const StringId&) { return false; }
    void let_go(const StringId&) {}
} g_shim_classes, *g_shim_actor_classes = &g_shim_classes;
CEntity* g_makes;
CEntity* shim_make_entity(EntityLists&, const char* name, CCharClass* of, uint8_t flags) {
    if (!of) return nullptr;                         // as the real one does
    return std::printf("makes %s %x\n", name, flags), g_makes;
}
Vector3 shim_ground_under(const CEntity&, const Vector3& at) { return say("ground under", at), Vector3{at.x, crt::canonical(at.y - 64.0f), 5}; }
void shim_tell_movement(CEntity&, const StringId& function, float value) { std::printf("tells %s %x\n", function.c_str(), bits(value)); }

}  // namespace
}  // namespace msr::game

#define CAnimationComponent ShimAnimation
#define CModelUpdaterComponent ShimModel
#define CAIComponent ShimAI
#define animation_of shim_animation_of
#define g_actor_classes g_shim_actor_classes
#define make_entity shim_make_entity
#define ground_under shim_ground_under
#define tell_movement shim_tell_movement
#include "../../src/game/world/spawn_point.cpp"
#undef CAnimationComponent
#undef CModelUpdaterComponent
#undef CAIComponent
#undef animation_of
#undef g_actor_classes
#undef make_entity
#undef ground_under
#undef tell_movement

using namespace msr;
using namespace msr::game;

namespace {

struct Point {
    Point() : scenario(game_entities()), of_group(game_entities()) {
        for (CEntity* const each : {&it, &group, &creature}) each->waits_for_group = false;
        it.name = StringId("SP"), group.name = StringId("SG"), creature.name = StringId("SP_made");
        part.entity = &it;
        creature.ways[size_t(Way::kInterpolation)] = &witness;
        for (CComponent* const each : {static_cast<CComponent*>(&witness), static_cast<CComponent*>(&animation), static_cast<CComponent*>(&model), static_cast<CComponent*>(&ai)}) each->entity = &creature;
        g_makes = &creature;
    }
    ~Point() {
        for (CEntity* const each : {&it, &group, &creature}) each->group = nullptr, each->ways.fill(nullptr);
        for (ScenarioEntities* const each : {&scenario, &of_group}) each->m_inside.clear();
        part.m_group = {}, part.m_last = {};
    }
    ScenarioEntities scenario, of_group;
    CEntity it, group, creature;
    Witness witness;
    ShimAnimation animation;
    ShimModel model;
    ShimHeld held;
    ShimAI ai;
    BoxShape shape;
    CSpawnPointComponent part;
};

void show(const Collider* its, const Shape& shape) {
    if (its) std::printf("area layers %x from the file %d in a tree %d the shape %d\n", its->m_layers, its->m8A, its->m_in_tree, its->m_shape.get() == &shape);
}

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    std::unique_ptr<Point> at;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what;
        const auto number = [&words] {
            uint32_t its;
            words >> std::hex >> its;
            return its;
        };
        const auto real = [&number] { return std::bit_cast<float>(number()); };
        const auto text = [&words] {
            std::string its;
            words >> its;
            return StringId(its == "-" ? "" : its.c_str());
        };
        if (what == "new") {
            at.reset(), at = std::make_unique<Point>();
            at->part.makes = text(), at->part.m_first_action = text();
            at->part.m_on_ground = number(), at->part.m_most = int32_t(number()), at->part.m_count = int32_t(number()), at->part.m_died = number();
        } else if (what == "place") {
            Vector3 to, angles;
            for (float* const each : {&to.x, &to.y, &to.z, &angles.x, &angles.y, &angles.z}) *each = real();
            at->it.place.take_angles(angles), at->it.place.put_at(to);
        } else if (what == "in") {
            at->it.group = number() ? &at->scenario : nullptr;
            at->part.m_group = number() ? EntityHandle(&at->group) : EntityHandle();
            at->group.group = number() ? &at->of_group : nullptr;
        } else if (what == "has") {
            at->creature.ways[size_t(Way::kAnimation)] = number() ? &at->animation : nullptr;
            const uint32_t model = number();
            at->creature.ways[size_t(Way::kModelUpdater)] = model ? &at->model : nullptr;
            at->model.m_held = model == 2 ? &at->held : nullptr;
            at->creature.ways[size_t(Way::kAI)] = number() ? &at->ai : nullptr;
            at->animation.m_spawn_action = text(), at->animation.missing = text();
            g_makes = number() ? &at->creature : nullptr;
        } else if (what == "make") {
            const CEntity* const made = at->part.make();
            const CEntity& its = at->creature;
            std::printf("made %d by %s count %d last %d died %d in %s\n", made == &its, its.made_by.c_str(), at->part.m_count, at->part.m_last.get() == &its, at->part.m_died,
                        its.group == &at->scenario ? "the level" : its.group == &at->of_group ? "the group's" : "none");
        } else if (what == "area") at->part.fight_within(at->shape), show(at->part.m_area.get(), at->shape);
        else if (what == "edge") {
            at->part.stay_within(at->shape), show(at->part.m_edge.get(), at->shape);
            std::printf("space %s has it %d\n", at->part.m_within->m_name.c_str(), at->part.m_within->has(*at->part.m_edge));
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
