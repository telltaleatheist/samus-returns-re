// A spawn group and its points on the requests of tests/world/spawns.py, which has the original's side. stdin: a command to a line; stdout: what was made, the
// group and its points, and a line with a dot.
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
#include "crt/random.h"
#include "game/base/memory_stream.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/file/devices.h"
#include "game/world/actor_class_parts.h"
#include "game/world/actor_classes.h"
#include "game/world/entity_lists.h"
#include "game/world/level_loading.h"
#include "game/world/life_component.h"
#include "game/world/scenario.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct One {
    CCharClassComponent settings;
    CEntity entity;
    One(const char* name, const char* part, std::unique_ptr<CComponent> its) {
        settings.name = StringId(part);
        entity.name = StringId(name);
        its->take_settings(&settings, false);
        entity.add(std::move(its));
        entity.on = true;
    }
};
std::vector<std::unique_ptr<One>> creatures;

struct Life : CCharacterLifeComponent {
    Life() { m_state = State::kAlive; }
    HitResult hit(Hit&) override { return {}; }
};

// Of a thing that belongs to the creatures.
struct ThingsLife : Life {
    void die(bool with_action, bool by_player) override {
        const auto its = std::ranges::find_if(creatures, [this](const auto& each) { return &each->entity == entity; });
        std::printf("dies %td %d %d\n", its - creatures.begin(), with_action, by_player);
    }
};

// The actor files that there are, with nothing in them.
constexpr const char* kThere[] = {"hornoad", "zeta", "gamma"};
struct Empty : file::Device {
    struct Open : file::File {
        file::Bytes bytes() const override { return data; }
        std::vector<uint8_t> data = std::vector<uint8_t>(200);
    };
    Empty() : Device(StringId("empty")) {}
    bool open() override { return true; }
    void close() override {}
    bool is_open() const override { return true; }
    static bool has(const StringId& name) {
        return std::ranges::any_of(kThere, [&](const char* each) { return std::string(name.c_str()) == std::string("actors/characters/") + each + "/charclasses/" + each + ".bmsad"; });
    }
    file::Status info(const StringId& name, file::Info* out) override { return out->exists = has(name), has(name) ? file::Status::Ok : file::Status::NoSize; }
    file::Status open_file(const StringId& name, file::FilePtr* out) override { return has(name) ? (*out = std::make_unique<Open>(), file::Status::Ok) : file::Status::NoSize; }
};

// Without an actor file there is only the creature's entity, and what the group and the point keep of it.
struct Point : CSpawnPointComponent {
    CEntity* make() override {
        CEntity* const creature = &creatures.emplace_back(std::make_unique<One>("creature", "LIFE", std::make_unique<Life>()))->entity;
        came(*creature);
        ++m_count, m_last = EntityHandle(creature);
        std::printf("made by %s\n", creature->made_by.c_str());
        return creature;
    }
};

void fill(MemoryStream& stream, const std::string& hex) {
    for (size_t i = 0; i + 1 < hex.size(); i += 2) {
        const auto byte = static_cast<uint8_t>(std::stoul(hex.substr(i, 2), nullptr, 16));
        stream.write(&byte, 1);
    }
}

void given(CComponent& part, const std::string& hex) {
    MemoryStream stream;
    fill(stream, hex);
    stream.move_to(0);
    part.set_scenario_params(stream);
}

// What it answers, and what is in the call afterwards.
std::string answer_of(CComponent& part, const std::string& name, bool sets, const std::string& hex) {
    FunctionCall call;
    call.function = StringId(name.c_str()), call.m30 = sets;
    fill(call.arguments, hex);
    std::string its = std::to_string(part.call(call)) + " ";
    call.arguments.move_to(0);
    char two[3];
    for (uint8_t byte; call.arguments.has_more() && call.arguments.read(&byte, 1);) std::snprintf(two, sizeof two, "%02x", byte), its += two;
    return its;
}

void show_kept(const std::vector<std::string>& names) {
    std::vector<std::string> all;
    for (const std::string& name : names) {
        bool on = false;
        int32_t deaths = 0;
        if (g_game->m_board.get(section_of_level(), StringId((name + "_enabled").c_str()), &on)) all.push_back(name + "_enabled " + std::to_string(on));
        if (g_game->m_board.get(section_of_level(), StringId((name + "_deaths").c_str()), &deaths)) all.push_back(name + "_deaths " + std::to_string(deaths));
    }
    std::ranges::sort(all);
    for (const std::string& one : all) std::printf("kept entity_%s\n", one.substr(7).c_str());
}

void show(const CSpawnGroupComponent& g) {
    std::printf("group %d %d %d %d %d %d %x %x %x %x %d %d %d %d %d %d %d %d '%s' %zu\n", g.m_on, g.m_again, g.m_no_limit, g.m_is_kept, g.m_begins_by_itself, g.m_makes_none,
                bits(g.m_since_began), bits(g.m_since_made), bits(g.m_pause), bits(g.m_left_at), g.m_first, g.m_count, g.m_most, g.m_most_at_once, g.m_there, g.m_waits_for_others,
                g.m_others, g.m_player_inside, g.m_arena.c_str(), g.m_made.size());
    for (const CSpawnPointComponent* const p : g.m_points)
        std::printf("point %s %s '%s' '%s' %d %d %x %d '%s' %d %s %d %d %d\n", p->entity->name.c_str(), p->makes.c_str(), p->m_first_action.c_str(), p->m_tells.c_str(), p->m_on_ground,
                    p->m_needs_room, bits(p->m_not_before), p->m_most, p->m_route.c_str(), p->m_is_kept, p->m_was_on.c_str(), p->m_died, p->m_count, p->entity->on);
}

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    EntityLists& lists = game_entities();
    file::Registry files;
    files.add(std::make_unique<Empty>())->open();
    files.set_default(StringId("empty"));
    g_actor_classes = new ActorClasses(files);
    for (const char* const each : kThere) g_actor_classes->use(StringId(each));       // so that they stay
    std::vector<std::unique_ptr<One>> others;
    std::unique_ptr<One> group;
    std::vector<std::unique_ptr<One>> points;
    std::unique_ptr<Scenario> scenario;
    CSpawnGroupComponent* its = nullptr;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, text;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; return words >> value, value; };
        const auto point = [&]() -> CSpawnPointComponent& { return static_cast<CSpawnPointComponent&>(*points.at(next())->entity.parts[0]); };
        std::string answer;
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        if (what == "new") {
            if (scenario) scenario->m_actors.clear();               // which it would delete
            lists.m_going.clear();
            scenario.reset(), points.clear(), group.reset(), others.clear(), creatures.clear();
            for (const char* const each : kThere) g_actor_classes->find(StringId(each))->users = 1;
            g_game->m_board.~Blackboard();
            new (&g_game->m_board) Blackboard;
            crt::seed_random(next());
            words >> text;
            group = std::make_unique<One>("group", "SPAWNGROUP", std::make_unique<CSpawnGroupComponent>());
            its = static_cast<CSpawnGroupComponent*>(group->entity.parts[0]);
            scenario = std::make_unique<Scenario>(lists, StringId("level"), StringId("scenario"));
            lists.m_scenario = scenario.get();
            scenario->m_actors.emplace_back(&group->entity);   // where the points find it
            given(*its, text);
            its->pre_begin_play();
        } else if (what == "point") {
            words >> text;
            points.push_back(std::make_unique<One>(text.c_str(), "SPAWNPOINT", std::make_unique<Point>()));
            words >> text;
            given(*points.back()->entity.parts[0], text);
            scenario->m_actors.emplace_back(&points.back()->entity);
        } else if (what == "another") {
            std::string arena;
            words >> text >> arena;
            others.push_back(std::make_unique<One>("its point", "SPAWNPOINT", std::make_unique<Point>()));
            auto& its_point = static_cast<CSpawnPointComponent&>(*others.back()->entity.parts[0]);
            others.push_back(std::make_unique<One>(text.c_str(), "SPAWNGROUP", std::make_unique<CSpawnGroupComponent>()));
            auto& other = static_cast<CSpawnGroupComponent&>(*others.back()->entity.parts[0]);
            other.m_arena = StringId(arena.c_str()), its_point.makes = StringId("queen");
            other.add(its_point);
        } else if (what == "enters") {
            its->entered(*scenario);
        } else if (what == "leaves") {
            its->left(*scenario);
        } else if (what == "poke") {
            CSpawnGroupComponent& g = *its;
            g.m_on = next(), g.m_makes_none = next(), g.m_player_inside = next(), g.m_since_began = real(), g.m_since_made = real(), g.m_left_at = real();
            g.m_count = int32_t(next()), g.m_there = int32_t(next()), g.m_others = int32_t(next());
            g_game->m_game_time = real();
        } else if (what == "poke_point") {
            One& one = *points.at(next());
            auto& p = static_cast<CSpawnPointComponent&>(*one.entity.parts[0]);
            p.is_enabled = next(), one.entity.on = next(), p.m_died = next(), p.m_count = int32_t(next());
        } else if (what == "step") {
            its->step(real());
        } else if (what == "begin") {
            its->begin();
        } else if (what == "comes_in") {
            its->player_is(true);
        } else if (what == "goes_out") {
            its->player_is(false);
        } else if (what == "turned_on") {
            its->turned_on();
        } else if (what == "turned_off") {
            its->turned_off();
        } else if (what == "end") {
            its->stop();
        } else if (what == "begin_play") {
            its->begin_play();
        } else if (what == "turn") {
            CSpawnPointComponent& p = point();
            next() ? p.activate() : p.deactivate();
        } else if (what == "dies") {
            std::vector<One*> made;
            for (const auto& each : creatures)
                if (!each->entity.made_by.empty()) made.push_back(each.get());
            if (!made.empty()) {
                CEntity& creature = made[next() % made.size()]->entity;
                life_of(creature)->m_state = CLifeComponent::State::kDead;
                point_of(creature)->died(creature);
            }
        } else if (what == "belongs") {
            const uint32_t state = next();
            CEntity& thing = creatures.emplace_back(std::make_unique<One>("creature", state ? "LIFE" : "THING", state ? std::unique_ptr<CComponent>(std::make_unique<ThingsLife>()) : std::make_unique<CComponent>()))->entity;
            if (state) life_of(thing)->m_state = static_cast<CLifeComponent::State>(state);
            its->belongs(thing);
        } else if (what == "call" || what == "call_point") {
            CComponent& part = what == "call" ? static_cast<CComponent&>(*its) : point();
            std::string name, data;
            words >> name;
            const bool sets = next();
            words >> data;
            answer = answer_of(part, name, sets, data);
        } else if (what == "may_make") {
            CSpawnPointComponent& p = point();
            answer = std::to_string(p.may_make(real()));
        }
        std::vector<std::string> names{"entity_group"};
        for (const auto& one : points) names.push_back(std::string("entity_") + one->entity.name.c_str());
        for (CEntity* const one : lists.m_going)
            std::printf("goes %td\n", std::ranges::find_if(creatures, [one](const auto& each) { return &each->entity == one; }) - creatures.begin());
        lists.m_going.clear();
        show_kept(names);
        if (!answer.empty()) std::printf("answers %s\n", answer.c_str());
        for (const char* const each : kThere) std::printf("in use %s %d\n", each, g_actor_classes->find(StringId(each))->users - 1);
        for (const auto& each : scenario->m_metroid_groups) std::printf("of Metroids %s\n", each.get()->entity->name.c_str());
        struct Seen : Arenas { using Arenas::m_all; };
        for (const Arena& each : scenario->m_arenas.*&Seen::m_all) {
            std::printf("arena '%s'", each.m_name.c_str());
            for (const auto& one : each.m_groups) std::printf(" %s", one.get()->entity->name.c_str());
            std::puts("");
        }
        show(*its);
        std::puts(".");
        std::fflush(stdout);
    }
}
