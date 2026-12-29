// How a Gamma flees into a valve, on the requests of tests/world/gamma_valves.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/behavior/gamma_behaviors.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/animation_tree_file.h"
#include "game/graphics/screen_point.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/entity_lists.h"
#include "game/world/gamma_ai.h"
#include "game/world/gamma_movement.h"
#include "game/world/gamma_valve.h"
#include "game/world/level_loading.h"
#include "game/world/life_component.h"
#include "game/world/scenario.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

bool flies = false, is_seen = false;

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string text() { std::string its; return line >> its, its; }
};

struct Gamma : CGammaAIComponent {
    using CGammaAIComponent::most_life;
};
// Of an action that plays: whether it is held.
struct Played : CAnimationComponent {
    CAnimatedNode node;
    Played() {
        static const AnimationTreeFile no_file{StringId("made up")};
        (m_tree = new AnimationTree(no_file))->m_animated.push_back(&node);
    }
    bool is_held() const { return node.m_playing.m04 < 0; }
};
struct Life : CLifeComponent {
    HitResult hit(Hit&) override { return {}; }
};
struct Model : CComponent {
    bool hidden = false;
    bool is_out_of_view() const override { return hidden; }
};

struct One {
    CCharClassComponent settings;
    CEntity entity;
    One(const char* name, const char* part, std::unique_ptr<CComponent> its) {
        settings.name = StringId(part);
        entity.name = StringId(name);
        its->take_settings(&settings, false);
        entity.add(std::move(its));
    }
};
template <class T>
std::unique_ptr<One> with(const char* name, const char* part) { return std::make_unique<One>(name, part, std::make_unique<T>()); }

// A Gamma with its spawn point and that one's group, one of an arena's two, and the valves of its cave.
struct Fight {
    CCharClassGammaAIComponent settings;
    CCharClassGammaMovement moves_settings;
    Gamma ai;
    CGammaMovement moves;
    Life life, her_life;
    CEntity entity;
    CEntity* her = nullptr;
    Played animation;
    Model model;
    std::unique_ptr<One> point = with<CSpawnPointComponent>("Point", "SPAWNPOINT"), group = with<CSpawnGroupComponent>("Group", "SPAWNGROUP"), other = with<CSpawnGroupComponent>("Other", "SPAWNGROUP");
    std::vector<std::unique_ptr<One>> valves;
    CGammaGotoValveAction goes;

    explicit Fight(bool in_arena) {
        settings.set_defaults(), settings.after_reading();
        ai.take_settings(&settings, false), moves.take_settings(&moves_settings, false);
        for (CComponent* const each : {static_cast<CComponent*>(&ai), static_cast<CComponent*>(&moves), static_cast<CComponent*>(&life), static_cast<CComponent*>(&animation), static_cast<CComponent*>(&model)}) each->entity = &entity;
        entity.ways[size_t(Way::kAI)] = &ai, entity.ways[size_t(Way::kAnimation)] = &animation, entity.ways[size_t(Way::kLife)] = &life;
        for (const Way each : {Way::kMovement, Way::kEnemyMovement}) entity.ways[size_t(each)] = &moves;
        entity.made_by = StringId("Point");
        goes.m_entity = &entity;
        static_cast<CSpawnPointComponent&>(*point->entity.parts[0]).m_group = EntityHandle(&group->entity);
        for (One* const each : {group.get(), other.get()}) static_cast<CSpawnGroupComponent&>(*each->entity.parts[0]).m_arena = StringId(in_arena ? "Cave" : "");
    }
    CGammaValveComponent& part(size_t i) const { return static_cast<CGammaValveComponent&>(*valves[i]->entity.parts[0]); }
};

}  // namespace

// In place of the game's, which would need the actions of a file and a camera.
bool msr::game::action_has(const CEntity&, const char* tag) { return std::string(tag) == "Flying" && flies; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t) { return std::printf("plays %s %u\n", name, flags), true; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }
bool msr::game::is_on_screen(const Vector3&) { return is_seen; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    EntityLists& lists = game_entities();
    auto* const player = new CEntity;
    std::unique_ptr<Fight> now;
    std::unique_ptr<Scenario> level;
    Played animation;
    const auto show = [](CEntity& whole, Model& model, uint32_t how) {
        is_seen = how != 2;
        whole.ways[size_t(Way::kModelUpdater)] = how ? &model : nullptr;
        model.hidden = how == 3;
    };
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "fight") {
            if (level) level->m_actors.clear();
            now.reset(), level.reset();
            g_game->m_board.~Blackboard();
            new (&g_game->m_board) Blackboard;
            now = std::make_unique<Fight>(words.next());
            animation.hold(false);
            level = std::make_unique<Scenario>(lists, StringId("level"), StringId("scenario"));
            lists.m_scenario = level.get();
            Gamma& ai = now->ai;
            now->entity.place.put_at({words.real(), 0, 0});
            const uint32_t has_target = words.next();
            player->place.put_at({words.real(), 0, 0});
            lists.m_player = EntityHandle(has_target ? player : nullptr);
            player->ways[size_t(Way::kLife)] = has_target == 1 ? &now->her_life : nullptr;
            now->her_life.m_most = 99, now->her_life.m_life = words.real();
            now->life.m_most = words.real(), now->life.m_life = words.real();
            ai.m_valve_reason = CGammaAIComponent::ValveReason(words.next());
            ai.m_no_valve_for = words.real(), ai.m_ignores_time = words.next(), ai.m_target_inside_ever = words.real(), ai.m_is_frozen = words.next(), ai.m_ground_attacks = int32_t(words.next());
            flies = words.next();
            ai.m_arena_life = words.real();
            const uint32_t chosen = words.next();
            for (const char* const each : {"fGotoValveLifePct", "fGotoValveTime", "fGotoValveSamusLife", "fGotoValveRepeatTime"}) {
                const bool has = words.next();
                if (const float value = words.real(); has) ai.m_values.set(CAIComponent::section(), StringId(each), value);
            }
            level->m_actors.emplace_back(&now->point->entity);
            for (CSpawnGroupComponent* const each : {static_cast<CSpawnGroupComponent*>(now->group->entity.parts[0]), static_cast<CSpawnGroupComponent*>(now->other->entity.parts[0])}) level->m_arenas.add(*each);
            for (float x; words.line >> std::ws && !words.line.eof();) {
                x = words.real();
                const std::string name = "V" + std::to_string(now->valves.size());
                now->valves.push_back(with<CGammaValveComponent>(name.c_str(), "VALVE"));
                CEntity& its = now->valves.back()->entity;
                its.place.put_at({x, 0, 0});
                its.ways[size_t(Way::kAnimation)] = &animation;
                now->part(now->valves.size() - 1).m_was_on = true;
                level->m_actors.emplace_back(&its);
                ai.add_valve("");
                ai.add_valve(name.c_str());
            }
            if (chosen < ai.m_valves.size()) ai.m_valve = ai.m_valves[chosen];
            std::printf("knows %zu\n", ai.m_valves.size());
        }
        Gamma& ai = now->ai;
        if (what == "wants") {
            ai.step_wants_valve(words.real());
            std::printf("wants %d for %d not for %x\n", ai.m_wants_a_valve, int(ai.m_valve_reason), bits(ai.m_no_valve_for));
        } else if (what == "choose") {
            ai.choose_valve(words.next());
        } else if (what == "into") {
            float off = words.real();
            const int answer = int(ai.climb_into_valve(&off));
            std::printf("into %d %x\n", answer, bits(off));
            for (size_t i = 0; i < 3; ++i) std::printf("part '%s' %d\n", i < now->valves.size() ? now->part(i).m_intro_name.c_str() : "", i < now->valves.size() && now->part(i).m_was_on);
        } else if (what == "ended") {
            Action action(0);
            action.name = StringId(words.text().c_str());
            const bool stays = ai.action_ended(action);
            std::printf("stays %d in it %d\n", stays, ai.m_is_in_valve);
        } else if (what == "comes_with") {
            ai.set_arena_life(words.real());
            std::printf("life %x of %x\n", bits(now->life.m_life), bits(ai.most_life()));
        } else if (what == "part") {
            CGammaValveComponent& its = now->part(0);
            const std::string does = words.text();
            its.m_intro_name = StringId(words.next() ? "Arena_Cave_UseIntro" : "");
            if (const uint32_t kept = words.next()) g_game->m_board.set(section_of_level(), StringId("Arena_Cave_UseIntro"), kept == 2);
            its.m_was_on = words.next();
            show(*its.entity, now->model, words.next());
            if (does == "step") {
                its.step(1.0f / 60);
            } else {
                Action action(0);
                action.name = StringId(does.c_str());
                const bool stays = its.action_ended(action);
                std::printf("stays %d\n", stays);
            }
            std::printf("part '%s' %d\n", its.m_intro_name.c_str(), its.m_was_on);
        } else if (what == "node") {
            CGammaGotoValveAction& goes = now->goes;
            const std::string does = words.text();
            const uint32_t waits = words.next();
            const float waited = words.real();
            const uint32_t value = words.next();
            show(now->entity, now->model, words.next());
            if (waits < 2) goes.m_waits = waits, goes.m_waited = waited;
            if (does == "begin") {
                goes.begin();
            } else if (does == "hears") {
                goes.happened(int16_t(value), nullptr);
            } else if (does == "ends") {
                goes.ends(BehaviorStatus::kAborted);
            } else {
                const EntityHandle had = lists.m_player;
                lists.m_player = {};
                std::printf("it is %d\n", int(goes.run(std::bit_cast<float>(value))));
                lists.m_player = had;
            }
            std::printf("waits %d %x not for %x %d\n", goes.m_waits, bits(goes.m_waited), bits(ai.m_no_valve_for), ai.m_ground_attacks);
            std::printf("held %d %d\n", now->animation.is_held(), animation.is_held());
        }
        if (Arena* const its = level->m_arenas.find(StringId("Cave")); its && its->m_selected) std::puts("another cave for Cave"), its->m_selected = {};
        for (size_t i = 0; i < lists.m_going.size(); ++i) std::puts("goes");
        lists.m_going.clear(), now->entity.is_going = false;
        const auto chosen = std::ranges::find_if(now->valves, [&ai](const auto& each) { return &each->entity == ai.valve(); });
        std::printf("to %s\n", chosen == now->valves.end() ? "none" : std::to_string(chosen - now->valves.begin()).c_str());
        const auto id = [](const char* end) { return StringId((std::string("Arena_Cave_") + end).c_str()); };
        Blackboard& board = g_game->m_board;
        if (bool its = false; board.get(section_of_level(), id("IgnoreTargetLife"), &its)) std::printf("kept Arena_Cave_IgnoreTargetLife %d\n", its);
        if (float its = 0; board.get(section_of_level(), id("Life"), &its)) std::printf("kept Arena_Cave_Life %x\n", bits(its));
        if (bool its = false; board.get(section_of_level(), id("UseIntro"), &its)) std::printf("kept Arena_Cave_UseIntro %d\n", its);
        if (int32_t its = 0; board.get(section_of_level(), id("ValveUsed"), &its)) std::printf("kept Arena_Cave_ValveUsed %x\n", uint32_t(its));
        std::puts(".");
        std::fflush(stdout);
    }
}
