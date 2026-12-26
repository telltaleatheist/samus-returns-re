// Three triggers, a level and its players, on the requests of tests/world/triggers.py, which has the original's side. stdin: a command to a line; stdout: what happened, then all
// that is kept, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/base/memory_stream.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/tunables/world_tunables.h"
#include "game/world/actor_class_parts.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/player_movement.h"
#include "game/world/scenario.h"
#include "game/world/trigger_component.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(crt::canonical(value)); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string text() { std::string its; return line >> its, its; }
};

struct Trigger : CColliderTriggerComponent {
    using CColliderTriggerComponent::touches;
    ~Trigger() override = default;
    void comes_in(CEntity& who, const Vector3& at) override { say("in", who, &at); }
    void goes_out(CEntity& who, const Vector3* at) override { say("out", who, at); }
    void stays(CEntity& who) override { say("stays", who, nullptr); }
    void is_left_empty(CEntity& by) override { say("empty", by, nullptr); }

 private:
    void say(const char* what, const CEntity& who, const Vector3* at) const {
        std::printf("%s %s %s", entity->name.c_str(), what, who.name.c_str());
        at ? std::printf(" %x %x %x\n", bits(at->x), bits(at->y), bits(at->z)) : std::printf("\n");
    }
};

struct Moves : CPlayerMovement {
    void landed() override {}
    void let_run(bool) override {}
};

std::unique_ptr<Shape> shape_of(Words& given) {
    const uint32_t kind = given.next();
    float n[4];
    for (float& each : n) each = given.real();
    if (kind == 1) {
        auto box = std::make_unique<BoxShape>();
        box->m_least = {n[0], n[1]}, box->m_most = {n[2], n[3]};
        return box;
    }
    auto capsule = std::make_unique<CapsuleShape>();
    capsule->m_middle = {n[0], n[1]}, capsule->m_half_length = n[2], capsule->m_radius = n[3];
    return capsule;
}

struct Player {
    explicit Player(const char* name) {
        entity.name = StringId(name);
        entity.ways[size_t(Way::kPlayerMovement)] = &moves, moves.entity = &entity;
        colliders.entity = &entity;
        ColliderRow& row = colliders.m_rows.emplace_back();
        row.m_name = StringId("Feet"), row.m_placed_at = ~0u, row.m_collider = std::make_unique<Collider>();
    }
    ~Player() { entity.ways.fill(nullptr); }
    void take(Collider& to, Words& given) {
        to.m_place.rows[0][3] = given.real(), to.m_place.rows[1][3] = given.real();
        to.m_shape = shape_of(given), to.m_bounds_are_old = true;
    }
    CEntity entity;
    Moves moves;
    Collider body;
    CCollisionComponent colliders;
};

struct Level {
    Level() : scenario(game_entities(), StringId("level"), StringId("scenario")) {
        for (int i = 0; i < 3; ++i) {
            CEntity& entity = *(places[i] = std::make_unique<CEntity>());
            entity.name = StringId(("Trigger" + std::to_string(i)).c_str()), entity.on = true, entity.listed_by = &scenario;
            triggers[i] = new Trigger;
            triggers[i]->entity = &entity, entity.ways[size_t(Way::kTrigger)] = triggers[i];
            entity.parts.append(triggers[i]);
        }
        for (int i = 0; i < 2; ++i) players[i] = std::make_unique<Player>(i ? "Morph" : "Samus");
        link();
    }
    ~Level() {
        for (auto& each : triggers) each->m_inside.clear();
        game_entities().m_player = {}, game_entities().m_first_player = {}, game_entities().m_second_player = {};
        for (auto& each : places) each->group = nullptr;
    }
    void link() {
        game_entities().m_first_player = EntityHandle(&players[0]->entity), game_entities().m_second_player = EntityHandle(&players[1]->entity);
    }
    void obey(const std::string& what, Words& given) {
        if (what == "shape") {
            LevelShape one{StringId(given.text().c_str()), nullptr};
            one.shape = shape_of(given);
            scenario.m_shapes.push_front(std::move(one));
        } else if (what == "plays") {
            const uint32_t who = given.next();
            game_entities().m_player = EntityHandle(who ? &players[who - 1]->entity : nullptr);
        } else if (what == "body" || what == "feet") {
            const uint32_t who = given.next(), has = given.next();
            Player& its = *players[who];
            its.take(what == "body" ? its.body : *its.colliders.m_rows[0].m_collider, given);
            if (what == "body") its.moves.m_usual = has ? &its.body : nullptr;
            else its.entity.ways[size_t(Way::kCollision)] = has ? &its.colliders : nullptr;
        } else if (what == "gone") {
            const uint32_t who = given.next();
            const bool played = game_entities().m_player.get() == &players[who]->entity;
            players[who] = std::make_unique<Player>(who ? "Morph" : "Samus");
            link();
            if (played) game_entities().m_player = {};
        } else if (what == "leaves" || what == "comes") {
            players[given.next()]->entity.enter(what == "comes" ? &scenario : nullptr);
        } else if (what == "sounds") {
            CTunableTriggerComponent& its = CTunableTriggerComponent::s_tunable;
            its.water_reverb = int32_t(given.next()), its.water_low_pass_filter = int32_t(given.next());
            its.lava_reverb = int32_t(given.next()), its.lava_low_pass_filter = int32_t(given.next());
        } else {
            const uint32_t i = given.next();
            CEntity& entity = *places[i];
            Trigger& its = *triggers[i];
            if (what == "place") {
                const float x = given.real(), y = given.real();
                entity.place.put_at({x, y, given.real()});
            } else if (what == "state") {
                const uint32_t how = given.next();
                entity.on = how & 1, entity.waits_for_group = how & 2;
            } else if (what == "enter") entity.enter(given.next() ? &scenario : nullptr);
            else if (what == "params") {
                const bool box = given.next();
                MemoryStream stream;
                for (std::string data = given.text(); data.size() > 1; data.erase(0, 2)) {
                    const auto byte = uint8_t(std::stoul(data.substr(0, 2), nullptr, 16));
                    stream.write(&byte, 1);
                }
                box ? its.set_trigger_params(stream) : its.set_scenario_params(stream);
            } else if (what == "turn") {
                call(its, given.next() ? "EnableTrigger" : "DisableTrigger");
            } else if (what == "step") its.step(1.0f / 30);
            else if (what == "touches") {
                const std::string name = given.text();
                Vector3 at{7, 7, 7};
                const bool does = its.touches(StringId(name == "-" ? "" : name.c_str()), &at);
                std::printf("answers %d %x %x %x\n", does, bits(at.x), bits(at.y), bits(at.z));
            }
        }
    }
    static std::optional<Value> call(Trigger& its, const char* name) { return CTriggerComponent::s_class.function(StringId(name))->call(its, nullptr); }
    void show() {
        for (int i = 0; i < 3; ++i) {
            Trigger& t = *triggers[i];
            std::printf("trigger %d %d%d%d%d%d%d%d%d '%s' '%s' %x %x %d %x %d %x %x %x", i, t.is_enabled, t.m_enables_always, t.m_disables_always, t.m_for_everyone, t.m_is_water, t.m_is_heat,
                        t.m_is_kept, t.m_changes_sound, t.m_on_enable.c_str(), t.m_on_disable.c_str(), uint32_t(t.m_reverb), uint32_t(t.m_low_pass_filter),
                        int(std::get<bool>(*call(t, "IsPlayerInside"))), bits(t.interval), t.m_player_was_there, bits(t.m_player_place.x), bits(t.m_player_place.y), bits(t.m_player_place.z));
            std::printf(" '%s' in", t.m_player_inside.c_str());
            for (const auto& each : t.m_inside)
                std::printf(" %s %x %x %x", each.who ? each.who->name.c_str() : "nobody", bits(each.at.x), bits(each.at.y), bits(each.at.z));
            if (const Collider* const its = t.m_collider.get()) {
                std::printf(" shape %x layers %x", its->m_shape ? uint32_t(its->m_shape->kind()) : 0, its->m_layers);
                if (const auto* const box = dynamic_cast<const BoxShape*>(its->m_shape.get()))
                    std::printf(" %x %x %x %x", bits(box->m_least.x), bits(box->m_least.y), bits(box->m_most.x), bits(box->m_most.y));
            }
            std::puts("");
        }
        for (const auto& each : players) {
            std::printf("%s in", each->entity.name.c_str());
            for (const CEntity* const trigger : each->entity.triggers_in) std::printf(" %s", trigger->name.c_str());
            std::puts("");
        }
        std::printf("level");
        for (const EntityPointer& each : scenario.m_triggers) std::printf(" %s", each->name.c_str());
        std::puts("");
    }

    Scenario scenario;
    std::unique_ptr<CEntity> places[3];
    Trigger* triggers[3];
    std::unique_ptr<Player> players[2];
};

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    std::unique_ptr<Level> level;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            level.reset();
            level = std::make_unique<Level>();
        } else {
            level->obey(what, words);
        }
        level->show();
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
