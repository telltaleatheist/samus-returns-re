// A gawron, on the requests of tests/world/gawron.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <cstdlib>
#include <iostream>

#include "crt/arm_float.h"
#include "game/engine/game_object.h"
#include "game/lua/script_garbage.h"
#include "game/world/ai_navigation.h"
#include "game/world/collision_component.h"
#include "game/world/enemy_life.h"
#include "game/world/enemy_movement.h"
#include "game/world/frozen_component.h"
#include "game/world/gawron_ai.h"
#include "spit_stand_ins.h"

extern "C" {
#include "lauxlib.h"
}

namespace {

constexpr int kOthers = 3;
std::vector<std::string> done;
bool flies = false;
const CEntity* its_own = nullptr;
const Collider* its_collider = nullptr;

std::string row(std::initializer_list<float> all) {
    std::string its;
    char one[16];
    for (const float each : all) std::snprintf(one, sizeof one, "%s%x", its.empty() ? "" : " ", bits(each)), its += one;
    return its;
}
std::string row(const Vector3& of) { return row({of.x, of.y, of.z}); }

struct Life : CEnemyLifeComponent {
    int m_number = 0;
    HitResult hit(Hit& hit) override {
        if (hit.m_by != its_own || hit.m_touched != its_collider) done.push_back("the hit is another's");
        const Contact& at = hit.m_contact;
        char its[400];
        std::snprintf(its, sizeof its, "hits %d %x %x at %s %s %s %x %x effect %d kinds %x", m_number, bits(hit.m_damage), hit.m_edge, row(at.m_at).c_str(), row(at.m_toward).c_str(), row(at.m_normal).c_str(), bits(at.m_share),
                      at.m_says, int(hit.m_effect), hit.m_kinds);
        done.push_back(its);
        return HitResult::kHurt;
    }
};

struct Creature {                                    // the settings belong to it
    CCharClassGawronAIComponent settings;
    CGawronAIComponent ai;
    CSideEnemyMovement moves;
    CFrozenComponent frozen;
    CAINavigationComponent navigation;
};

struct Other {
    CEntity entity;
    Life life;
    CCollisionComponent part;
    Collider collider;
};

}  // namespace

bool msr::game::action_goes_on(const CEntity&, const StringId& name) { return flies && name == StringId("attackkamikaze"); }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua::g_state = luaL_newstate();                  // making an entity collects the scripts' garbage
    CEntity entity, hers;
    Life life;
    life.m_number = kOthers;
    Other others[kOthers];
    LevelShapes level;
    g_level_shapes = &level;
    CCollisionComponent own_colliders;
    own_colliders.entity = &entity;
    Collider* const own = &own_colliders.add(StringId("body"), StringId("Character"), kHittableEnemy, "CIRCLE");
    own->m8A = true;
    its_own = &entity, its_collider = own;
    for (int i = 0; i < kOthers; ++i) {
        Other& each = others[i];
        auto shape = std::make_unique<CircleShape>();
        shape->m_radius = 2;
        each.life.m_number = i, each.life.entity = each.part.entity = &each.entity, each.entity.ways[size_t(Way::kLife)] = &each.life;
        each.collider.m_shape = std::move(shape), each.collider.m8A = true, each.collider.m_whose = Whose::kEntitys, each.collider.m_part = &each.part;
        level.m_space.add(each.collider);
    }
    std::unique_ptr<Creature> now;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "new") {
            entity.ways = {}, hers.ways = {};
            now = std::make_unique<Creature>();
            CCharClassGawronAIComponent& s = now->settings;
            s.set_defaults();
            for (float* const each : {&s.m_charging, &s.m_until_charge, &s.m_until_end, &s.m_damage, &s.m_radius, &s.m_trail_length, &s.m_trail_apart, &s.m_trail_lasts, &s.m_trail_goes_at}) *each = words.real();
            s.add_attacks();
            now->ai.take_settings(&s, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->frozen), static_cast<CComponent*>(&now->navigation), static_cast<CComponent*>(&life)})
                each->entity = &entity;
            now->ai.m_ram.m_entity = &entity;
            now->navigation.pre_begin_play();
            now->moves.look = {0, 0, 0};
            const CCharClassGawronKamikazeFlightAttack& its = s.m_ram;
            std::printf("'%s' '%s' %d %d %d %d %d %d\n", its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, int(its.m_target_is), int(its.m_sight));
            std::printf("numbers %s\n", row({its.m_on_screen_for, its.m_after_begin, its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_most_height, its.m_least_distance,
                                              its.m_most_distance}).c_str());
            const auto& preset = *dynamic_cast<const CAttackPreset_Default*>(its.preset(0));
            std::printf("preset %s", row({preset.m_least_pause, preset.m_most_pause, preset.m_again_after, preset.m_near, preset.m_medium, preset.m_far, preset.m_abused_near, preset.m_abused_medium, preset.m_abused_far}).c_str());
            std::printf(" %d %d %d %d %d\n", preset.m_enabled, preset.m_looks_to_target, preset.m_looks_away, int(preset.m_player_is), preset.m_minds_distance);
            std::printf("%u %u %d %d %d ai %d %d %d\n", its.m_presets.size(), now->ai.m_attacks.size(), now->ai.m_attacks.begin()[0] == &now->ai.m_ram, now->ai.m_ram.m_its == &its, now->ai.m_ram.m_its_ram == &its, int(s.m_follows),
                        s.m_leaves_path, s.m_same_from_both_sides);
            std::printf("ram '%s' %s effect %d kinds %x\n", its.m_actor.c_str(), row({its.m_length, its.m_lasts, its.m_goes_at, its.m_charges_for, its.m_flies_for, its.m_radius, its.m_hit.m_damage}).c_str(), int(its.m_hit.m_effect),
                        its.m_hit.m_kinds);
        } else if (what == "around") {
            const uint32_t how = words.next();
            now->frozen.m_state = CFrozenComponent::State(words.next());
            now->settings.m_struck_frozen = Struck(words.next());
            entity.place.put_at(words.vector()), hers.place.put_at(words.vector());
            tags.clear();
            if (how & 1) tags.insert("Flying");
            flies = how & 2;
            entity.steps_always = life.m_died_specially = false;
            const auto give = [&entity](Way way, CComponent& part) { entity.ways[size_t(way)] = &part; };
            give(Way::kAI, now->ai), give(Way::kMovement, now->moves), give(Way::kEnemyMovement, now->moves), give(Way::kFrozen, now->frozen), give(Way::kAINavigation, now->navigation), give(Way::kLife, life);
            give(Way::kEnemyLife, life), give(Way::kCollision, own_colliders);
            game_entities().m_player = EntityHandle(&hers);
            for (Other& each : others) {
                const float x = words.real(), y = words.real();
                level.m_space.remove(each.collider);
                each.entity.place.put_at({x, y, 0});
                each.collider.m_place.rows[0][3] = x, each.collider.m_place.rows[1][3] = y;
                each.collider.set_layers(words.next());
                each.collider.find_bounds();
                level.m_space.add(each.collider);
            }
            level.m_space.sort();
        } else if (what == "asks") {
            const int struck = int(now->settings.struck(entity));
            std::printf("struck %d specially %d\n", struck, life.m_died_specially);
            std::printf("goes %d\n", now->ai.goes_by_motion_speed());
        }
        CGawronKamikazeFlightAttack& ram = now->ai.m_ram;
        if (what != "new" && what != "around") {
            NavigationOrder before;                  // nines, by which it shows whether a new one is told whole
            before.kind = NavigationOrder::Kind::kStand;
            before.look = before.place = Vector3{9, 9, 9}, before.how_much = 9.0f;
            now->navigation.order(before, true);
            now->navigation.m_has_order = false;
            started.clear(), done.clear();
            if (what == "begins") ram.begins();
            if (what == "step") ram.step(words.real());
            if (what == "ends") ram.ends();
            if (what == "event") ram.event_148();
            if (what == "explodes") now->ai.happened(32, nullptr);
            if (what == "other") now->ai.happened(31, nullptr);
            if (what == "met") now->ai.met(Touch());
            if (what == "hurt") now->ai.has_hurt(hers, Hit());
            if (!started.empty()) std::printf("plays %s\n", started.c_str());
            if (now->navigation.m_has_order) {
                const auto& mode = dynamic_cast<const StandingMode&>(*now->navigation.mode());
                std::printf("order %s / %s / %s\n", mode.m_order.look ? row(*mode.m_order.look).c_str() : "-", mode.m_to_stand.how_much ? row({*mode.m_to_stand.how_much}).c_str() : "-",
                            mode.m_to_stand.place ? row(*mode.m_to_stand.place).c_str() : "-");
            }
            std::ranges::sort(done);
            for (const std::string& each : done) std::puts(each.c_str());
            std::printf("ram %s %d %s looks %s always %d\n", row({ram.m_charged, ram.m_flown}).c_str(), ram.m_follows, row(ram.m_way).c_str(), row(now->moves.look).c_str(), entity.steps_always);
        }
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
