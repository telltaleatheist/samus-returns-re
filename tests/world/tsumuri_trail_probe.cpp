// A tsumuri's trail, on the requests of tests/world/tsumuri_trail.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "lauxlib.h"
#include "lua.h"

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/collision/collider.h"
#include "game/combat/hit.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/lua/script_garbage.h"
#include "game/script/script_host.h"
#include "game/tunables/enemy_tunables.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/inventory_component.h"
#include "game/world/life_component.h"
#include "game/world/trail_collision.h"
#include "game/world/trigger_component.h"
#include "game/world/tsumuri_ai.h"
#include "game/world/tsumuri_trail.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    bool more() { return !(line >> std::ws).eof(); }
};
struct Tsumuri : CTsumuriAIComponent {
    float far = 0;
    float path_distance(bool, bool) const override { return far; }
};
struct Moves : CEnemyMovement {
    bool turned = false;
    bool turn_round(bool only_after) override { return std::printf("turns round %d\n", only_after), turned; }
};
struct Creature {                                    // the settings belong to it
    CCharClassTsumuriAIComponent settings;
    Tsumuri ai;
    Moves moves;
    CSideEnemyMovement sideways;
};
struct Life : CLifeComponent {
    HitResult comes{};
    HitResult hit(Hit& by) override { return std::printf("hit %x\n", bits(by.m_damage)), comes; }
};
struct Trail {
    CEntity& entity = *new CEntity;                  // it stays to the end, as the list of what is deleted may have it
    CTrailCollision line;
};
struct Acid {
    CEntity& entity = *new CEntity;
    CCharClassTsumuriAttackComponent settings;
    CTsumuriAttackComponent part;
};

bool turns = false;                                  // it plays an action that turns it
std::string playing;
struct Drools : CTsumuriAcidDroolAttack {
    void end_effect() override { std::puts("ends effect"); }
    void make_trail(const Vector3& at, const float* lasts, const float* goes_at) override { std::printf("trail %x %x %x %d\n", bits(at.x), bits(at.y), bits(at.z), lasts || goes_at); }
};
struct Leaves : CTrailAttack {
    void is_over() override { std::puts("over"); }
    void extend(const Vector3& by, bool turned, const CEntity& creature) override { std::printf("extend %x %x %x %d %d\n", bits(by.x), bits(by.y), bits(by.z), turned, &creature == m_entity); }
};

void say(const Trail& trail, int left = -1) {
    std::printf("line");
    for (const Polygon::Corner& each : trail.line.m_line.m_corners) std::printf(" %x %x", bits(each.at.x), bits(each.at.y));
    std::printf(" speeds");
    for (const float each : trail.line.m_speeds) std::printf(" %x", bits(each));
    std::printf(" age %x gone %d", bits(trail.line.m_age), trail.entity.is_going);
    if (left >= 0) std::printf(" left %d", left);
    std::puts("");
}

void say(const Acid& acid) {
    const CTsumuriAttackComponent& its = acid.part;
    std::printf("acid %d %x %x %x %d gone %d\n", its.m_touched_now, bits(its.m_not_for), bits(its.m_dies_in), bits(its.m_gone_in), its.m_harms, acid.entity.is_going);
}

}  // namespace

// In place of the game's, which would need the actions of a file.
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::action_has(const CEntity&, const char* tag) { return turns && std::string(tag) == "Turn"; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) { return std::printf("plays %s %x %d\n", name, flags, frame), true; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char* name) { return playing == name; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    SoundsNoted sounds;
    crt::set_game_float_mode();
    CTunableCharClassAttackComponent::s_tunable.autoad_default = 10.0f;
    CTunableCharClassAttackComponent::s_tunable.autoad_shockwave = 50.0f;
    lua_State* const L = luaL_newstate();
    lua_newtable(L);
    lua_pushcclosure(L, [](lua_State*) { return std::puts("script OnPlayerContinuousDamageStart"), 0; }, 0);
    lua_setfield(L, -2, "OnPlayerContinuousDamageStart");
    lua_pushcclosure(L, [](lua_State*) { return std::puts("script OnPlayerContinuousDamageEnd"), 0; }, 0);
    lua_setfield(L, -2, "OnPlayerContinuousDamageEnd");
    lua_setglobal(L, "guicallbacks");
    lua::g_state = L;
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    CEntity entity, hers;
    Life life;
    const Handle<Collider> wall(new Collider);
    std::unique_ptr<Creature> now;
    std::unique_ptr<Trail> trail;
    Leaves leaves;
    Drools drools;
    std::unique_ptr<Drools> begun;
    CAnimationComponent animation;
    std::unique_ptr<Acid> acid;
    std::unique_ptr<CInventoryComponent> items;
    struct Place {
        CEntity entity;
        CColliderTriggerComponent part;
    };
    std::vector<std::unique_ptr<Place>> places;
    life.entity = &hers, life.m_state = CLifeComponent::State(1);
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "new") {
            entity.ways = {}, hers.ways = {};
            begun.reset();
            hers.triggers_in.clear();
            now = std::make_unique<Creature>();
            now->settings.m_trail_length = 200, now->settings.m_trail_lasts = 3, now->settings.m_trail_goes_at = 100;
            now->settings.add_attacks();
            now->ai.take_settings(&now->settings, false);
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->sideways)}) each->entity = &entity;
            now->ai.m_drool.m_entity = &entity;
            begun = std::make_unique<Drools>();
            begun->m_entity = &entity;
        } else if (what == "path") {
            GroundPath& path = now->ai.m_path;
            path.clear();
            path.m_closed = words.next();
            for (uint32_t left = words.next(); left--;) {
                const float x = words.real(), y = words.real();
                path.m_points.append({{x, y}, GroundPath::Of::kWall});
            }
        } else if (what == "room") {
            const uint32_t how = words.next();
            now->moves.walk.m_onward = words.next(), now->moves.walk.m_goes_back = false;
            now->ai.far = words.real(), now->settings.m_drool.m_length = words.real();
            const float x = words.real(), y = words.real();
            entity.place.put_at({x, y, 0});
            entity.ways = {};
            if (how & 1) entity.ways[size_t(Way::kAI)] = &now->ai;
            if (how & 2) entity.ways[size_t(Way::kMovement)] = entity.ways[size_t(Way::kEnemyMovement)] = &now->moves;
            now->moves.kept_touch.m_collider = how & 4 ? wall : Handle<Collider>();
            now->ai.m_path_is_limited = how & 8;
            std::printf("room %d\n", now->ai.m_drool.has_room());
        } else if (what == "may") {                  // where "room" had it stand
            auto& drool = now->ai.m_drool;
            now->ai.m_has_trail = words.next(), turns = words.next() == 1, now->ai.m_reached = words.next();
            const bool base = words.next();
            now->ai.m_reached_for = words.real(), now->settings.m_drool.m_reached_for = words.real(), now->ai.m_sees_for = words.real(), drool.m_waits = words.real();
            const AttackAsked asked{.m_own = base ? &entity : nullptr, .m_done = &now->ai.m_done};
            CCharClassTsumuriAcidDroolAttack any;        // by which any attack may begin, for one that has an AI
            any.m_on_screen = any.m_after_pause = any.m_reaches_target = false;
            any.m_least_distance = any.m_most_distance = -1.0f;
            const CCharClassAttack* const its = std::exchange(drool.m_its, &any);
            std::printf("may begin %d\n", drool.may_be_chosen(asked, 0));
            drool.m_its = its, turns = false;
        } else if (what == "event") {
            static const StringId kSide("fDirX");
            const uint32_t how = words.next();
            words.line >> playing;
            entity.ways = {};
            if (how & 1) entity.ways[size_t(Way::kAnimation)] = &animation;
            if (how & 2) entity.ways[size_t(Way::kAI)] = &now->ai;
            if (how & 4) entity.ways[size_t(Way::kMovement)] = entity.ways[size_t(Way::kEnemyMovement)] = &now->moves;
            now->moves.turned = how & 8;
            now->ai.far = words.real();
            const float side = words.real();
            now->ai.m_values.clear();
            if (how & 16) now->ai.m_values.set(CAIComponent::section(), kSide, side);
            drools.m_entity = &entity;
            drools.event_148();
            float its = 0;
            if (now->ai.m_values.get(CAIComponent::section(), kSide, &its)) std::printf("side %x\n", bits(its));
            playing.clear();
        } else if (what == "drool") {
            const bool begins = words.next();
            const uint32_t how = words.next();
            Drools& its = *begun;
            entity.ways = {};
            if (how & 1) entity.ways[size_t(Way::kAI)] = &now->ai;
            if (how & 2) entity.ways[size_t(Way::kEnemyMovement)] = &now->moves;
            if (how & 4) entity.ways[size_t(Way::kAnimation)] = &animation;
            its.m_trail = EntityHandle((how & 24) == 24 ? &entity : nullptr);
            its.m_stopped = its.m_leaves = true, its.m_angles = {1, 1, 1};
            turns = words.next() && how & 4;
            crt::seed_random(words.next());
            begins ? its.begins() : its.ends();
            auto& told = now->moves.listeners;
            std::printf("drool %d %d %x %x %x waits %x trail %d %d hears %d\n", its.m_stopped, its.m_leaves, bits(its.m_angles.x), bits(its.m_angles.y), bits(its.m_angles.z), bits(its.m_waits),
                        now->ai.m_has_trail, its.m_trail.get() != nullptr, told.size() == 1 && told[0] == &its);
            std::printf("is turned %d\n", its.turns());
            std::printf("random %x\n", uint32_t(crt::random()));
            turns = false;
        } else if (what == "leaves") {
            leaves.m_entity = &entity, leaves.m_its_trail = &now->settings.m_drool;
            if (words.next()) leaves.m_began = leaves.m_last = {0, 0, 0}, leaves.m_angles = {0, 0, 0}, leaves.m_gone = 0;
            leaves.m_leaves = words.next(), leaves.m_stopped = words.next();
            now->settings.m_drool.m_length = words.real();
            const float x = words.real(), y = words.real(), z = words.real(), ax = words.real(), ay = words.real(), az = words.real();
            entity.place.put_at({x, y, z}), entity.place.take_angles({ax, ay, az});
            leaves.step(1 / 30.0f);
            std::printf("leaves");
            for (const float each : {leaves.m_last.x, leaves.m_last.y, leaves.m_last.z, leaves.m_gone, leaves.m_angles.x, leaves.m_angles.y, leaves.m_angles.z}) std::printf(" %x", bits(each));
            std::puts("");
        } else if (what == "trail") {
            trail = std::make_unique<Trail>();
            CTrailCollision& its = trail->line;
            its.entity = &trail->entity;
            its.m_lasts = words.real(), its.m_goes_at = words.real(), its.m_goes_with_it = words.next();
            for (int i = 0; i < 2; ++i) its.m_line.m_corners.append({{0, 0}, 0});
            its.m_speeds.assign(1, its.m_goes_at);
            say(*trail);
        } else if (what == "extend") {
            const float x = words.real(), y = words.real();
            trail->line.extend({x, y}, words.next());
            say(*trail);
        } else if (what == "shorten") {
            const bool left = trail->line.shorten(words.real());
            say(*trail, left);
        } else if (what == "goes_on") {
            trail->line.step(words.real());
            say(*trail);
        } else if (what == "acid") {
            acid = std::make_unique<Acid>();
            std::string name;
            words.line >> name;
            acid->settings.m_damage = String(name.c_str());
            acid->settings.m_without_reaction = words.next();
            acid->settings.m_damage_every = words.real(), acid->settings.m_dies_after = words.real();
            acid->part.take_settings(&acid->settings, false);
            acid->part.entity = &acid->entity;       // after it, as that forgets whose part it is
            acid->part.m_gone_in = words.real();
        } else if (what == "around_her") {
            items = std::make_unique<CInventoryComponent>();
            items->entity = &hers;
            for (const char* const suit : {"ITEM_GRAVITY_SUIT", "ITEM_VARIA_SUIT"}) items->set(StringId(suit), words.real());
            hers.ways[size_t(Way::kInventory)] = items.get();
            hers.triggers_in.clear();
            places.clear();
            while (words.more()) {
                Place& its = *places.emplace_back(std::make_unique<Place>());
                its.part.entity = &its.entity, its.part.m_harms_by = words.next();
                its.entity.ways[size_t(Way::kTrigger)] = &its.part;
                hers.triggers_in.push_back(&its.entity);
            }
        } else if (what == "touches") {
            hers.ways[size_t(Way::kLife)] = &life, hers.ways[size_t(Way::kAudio)] = &sounds;
            game_entities().m_player = EntityHandle(&hers);
            life.comes = HitResult(words.next());
            Hit hit;
            const HitResult result = acid->part.hurt(hers, hit, nullptr);
            std::printf("answer %d\n", int(result));
            say(*acid);
        } else if (what == "beat") {
            game_entities().m_player = EntityHandle(&hers);
            acid->part.step(words.real());
            say(*acid);
        } else if (what == "looks") {
            const uint32_t how = words.next();
            CEnemyMovement& moves = how & 2 ? static_cast<CEnemyMovement&>(now->sideways) : static_cast<CEnemyMovement&>(now->moves);
            moves.look = {words.real(), 0, 0};
            const float angle = words.real(), x = words.real(), there = words.real();
            entity.place.put_at({x, 0, 0}), hers.place.put_at({there, 0, 0}), entity.place.take_angles({0, angle, 0});
            entity.ways = {};
            entity.ways[size_t(Way::kAI)] = &now->ai;
            if (how & 4) entity.ways[size_t(Way::kMovement)] = entity.ways[size_t(Way::kEnemyMovement)] = &moves;
            game_entities().m_player = EntityHandle(how & 1 ? &hers : nullptr);
            CAttackPreset_Default preset;
            preset.m_of = &now->settings.m_drool, preset.m_enabled = true, preset.m_again_after = -1;
            preset.m_looks_to_target = false, preset.m_looks_away = how & 8;
            AttackAsked asked{.m_own = &entity, .m_done = &now->ai.m_done};
            asked.m_minds_look = how & 16;
            std::printf("may %d\n", preset.allows(asked, now->settings.m_drool));
        }
        say_sounds();
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
