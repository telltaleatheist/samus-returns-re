// Who is told of what, on the requests of tests/world/who_is_told.py, which has the original's side. stdin: a request to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "game/collision/collider.h"
#include "game/collision/space.h"
#include "game/reflection/class_table.h"
#include "game/world/action_tags.h"
#include "game/world/ai_attack_component.h"
#include "game/world/animation_component.h"
#include "game/world/charge_attack.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/nav_mesh.h"
#include "game/world/omega_attacks.h"
#include "game/world/placed_sound.h"
#include "game/world/scenario_entities.h"

using namespace msr;
using namespace msr::game;

namespace {

bool starts = false;

struct Hearer : NavListener {
    void polygon_changed(uint16_t) override {}
};
struct Told : ColliderListener {
    void collider_changed(const Collider& which, bool only_layers) override { std::printf("%stold %d\n", which.m_space ? "" : "leaves the space\n", only_layers ? 2 : 4); }
};

struct World {
    CEntity entity;
    CEnemyMovement movements[2];
    CAnimationComponent animations[2];
    CAIAttackComponent parts[3];
    COmegaClawAttack strikes[3];
    CCharClassChargeAttack charge_settings;
    CCharClassTripleChargeAttack triple_settings;
    CChargeAttack charge;
    CTripleChargeAttack triple;
    CAttack plain;
    NavMesh mesh;
    Hearer hearers[4];
    float time = 0;
    EntityLists lists{time};
    ScenarioEntities scenario{lists};
    CPositionalSoundComponent sounds[5];

    World() {
        for (auto& each : parts) each.entity = &entity;
        for (auto& each : strikes) each.m_entity = &entity;
        charge.m_entity = triple.m_entity = plain.m_entity = &entity;
        charge_settings.m_end = triple_settings.m_end = StringId("chargeend");
        charge.m_its_charge = &charge_settings, triple.m_its_charge = &triple_settings;
    }
    ~World() { entity.ways = {}; }
};

// Each of a list by its number.
template <class List, class Of> void say(List& list, Of&& number_of) {
    std::printf(" |");
    for (const auto& each : list) std::printf(" %d", int(number_of(each)));
}

}  // namespace

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity&, const char*) { return false; }
bool msr::game::start_action(const CEntity& entity, const char* name, uint32_t, int32_t) { return entity.way(Way::kAnimation) && (std::printf("plays %s\n", name), starts); }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    std::unique_ptr<World> world;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what;
        words >> what;
        const auto next = [&words] { int value = 0; return words >> value, value; };
        if (what == "new") {
            world = std::make_unique<World>();
            std::puts(".");
            std::fflush(stdout);
            continue;
        }
        World& its = *world;
        if (what == "part") {
            const int who = next(), of = next();
            its.entity.ways[size_t(Way::kEnemyMovement)] = of ? &its.movements[of - 1] : nullptr;
            its.parts[who].prepare();
            std::printf("lists");
            for (CEnemyMovement& each : its.movements) say(each.listeners, [&](const StepListener* one) { return static_cast<const CAIAttackComponent*>(one) - its.parts; });
            std::puts("");
        } else if (what == "strikes") {
            const int who = next(), of = next();
            its.entity.ways[size_t(Way::kAnimation)] = of ? &its.animations[of - 1] : nullptr;
            its.strikes[who].begins();
            std::printf("lists");
            for (CAnimationComponent& each : its.animations) say(each.m_ends_told, [&](const ActionEndListener* one) { return static_cast<const COmegaClawAttack*>(one) - its.strikes; });
            std::puts("");
        } else if (what == "stepped") {
            const auto how = StepListener::How(next());
            const int kind = next();
            its.charge.m_is_ending = its.triple.m_is_ending = next();
            its.entity.ways[size_t(Way::kAnimation)] = next() ? &its.animations[0] : nullptr;
            starts = next();
            CAttack* const attacks[]{nullptr, &its.charge, &its.triple, &its.plain};
            its.parts[0].m_attack = attacks[kind];
            its.parts[0].stepped(how);
            std::printf("is ending %d\n", kind == 2 ? its.triple.m_is_ending : its.charge.m_is_ending);
        } else if (what == "hears") {
            const int who = next();
            if (next()) its.mesh.listen(its.hearers[who]);
            else its.mesh.stop_listening(its.hearers[who]);
            std::printf("lists");
            say(its.mesh.m_told, [&](const NavListener* one) { return static_cast<const Hearer*>(one) - its.hearers; });
            std::puts("");
        } else if (what == "sound") {
            const int who = next();
            if (next() && std::ranges::find(its.scenario.m_placed_sounds, &its.sounds[who]) == its.scenario.m_placed_sounds.end()) its.sounds[who].entered(its.scenario);
            else its.sounds[who].left(its.scenario);
            std::printf("lists");
            say(its.scenario.m_placed_sounds, [&](const CPositionalSoundComponent* one) { return one - its.sounds; });
            std::puts("");
        } else if (what == "remove") {
            static const StringId kNames[]{StringId("a"), StringId("b"), StringId("c"), StringId("d")};
            Space space{StringId("level")};
            Told told;
            CCollisionComponent part;
            const StringId& name = kNames[next()];
            for (int row; words >> row;) {
                ColliderRow& made = part.m_rows.emplace_back();
                made.m_name = kNames[row & 3], made.m_placed_at = uint32_t(part.m_rows.size() - 1);
                made.m_collider = std::make_unique<Collider>();
                made.m_collider->add(told);
                if (row & 4) space.add(*made.m_collider);
            }
            const size_t before = part.m_rows.size();
            part.remove(name);
            if (part.m_rows.size() < before) std::puts("ends");
            std::printf("lists");
            say(part.m_rows, [](const ColliderRow& each) { return each.m_placed_at; });
            std::printf(" in space %d\n", int(std::ranges::count_if(part.m_rows, [](const ColliderRow& each) { return each.m_collider->m_space; })));
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
