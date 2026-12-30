// What the Metroid Queen's roar and her stamp do, on the requests of tests/world/queen_strikes.py, which has the original's side. stdin: a command to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/reflection/class_table.h"
#include "game/world/action_asked.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/projectile_movement.h"
#include "game/world/queen_ai.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 place() { const float x = real(), y = real(); return {x, y, real()}; }
};

bool roars = false, starts = false, blown = false, spins = false;
std::vector<int32_t> drawn;                          // random numbers, the next one last

struct Turns : CAnimationComponent {
    void turned(const Vector3& to) override { std::printf("turned %x %x %x\n", bits(to.x), bits(to.y), bits(to.z)); }
};
struct Missile {
    CEntity entity;
    CMissileMovement moves;
    Turns animation;
};
struct BoxesOnly : BoxShape {};                      // a shape of another kind

}  // namespace

int32_t msr::crt::random() {
    const int32_t its = drawn.empty() ? 0 : drawn.back();
    if (!drawn.empty()) drawn.pop_back();
    return its;
}
void msr::crt::seed_random(uint32_t) {}

bool msr::game::action_has(const CEntity&, const char* tag) { return std::string(tag) == "Spin Jump" ? spins : std::string(tag) == "Queen Roar Attack" && roars; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t) {
    std::printf("plays %s %x bf800000\n", name, flags);
    return std::string(name) == "blownaway" ? blown : starts;
}
bool msr::game::start_action(const CEntity&, const ActionAsked&) { return false; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity&, const StringId&) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = new GameObject;                         // all of these stay to the end
    auto& level = *new Scenario(game_entities(), StringId("a"), StringId("b"));
    game_entities().m_scenario = &level;
    CEntity &entity = *new CEntity, &samus = *new CEntity;
    entity.on = samus.on = true, entity.waits_for_group = samus.waits_for_group = false;
    auto& settings = *new CCharClassQueenAIComponent;
    auto& ai = *new CQueenAIComponent;
    settings.add_attacks();
    ai.take_settings(&settings, false);
    for (CAttack* const each : ai.m_attacks) each->m_entity = &entity;
    auto& ball = *new CMorphBallMovement;
    auto& moves = *new CSamusMovement;
    ai.entity = &entity, ball.entity = moves.entity = &samus;
    entity.ways[size_t(Way::kAI)] = &ai, entity.ways[size_t(Way::kAnimation)] = new CAnimationComponent, samus.ways[size_t(Way::kAnimation)] = new CAnimationComponent;
    auto& at_play = *new CQueenComboAttack;
    std::vector<std::unique_ptr<Missile>> missiles;
    CQueenRoarAttack& roar = ai.m_roar;
    const char* const kShapes[] = {"LS_QueenRoarMouth", "LS_QueenRoar", "LS_QueenRoarAll"};
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        std::string what;
        words.line >> what;
        if (what == "shape") {
            const StringId name(kShapes[words.next()]);
            std::erase_if(level.m_shapes, [&](const LevelShape& each) { return each.name == name; });
            const uint32_t there = words.next(), closed = words.next();
            auto shape = std::make_unique<PolygonsShape>();
            for (uint32_t i = 0; i < (there == 3 ? 2u : 1u); ++i) shape->m_polygons.append({});
            Polygon& its = *shape->m_polygons.begin();
            its.m_closed = closed;
            for (uint32_t x; words.line >> std::hex >> x;) its.m_corners.append({{std::bit_cast<float>(x), words.real()}, 1});
            if (there) level.m_shapes.push_back({name, there == 2 ? std::unique_ptr<Shape>(std::make_unique<BoxesOnly>()) : std::move(shape)});
        } else if (what == "missiles") {
            level.m_missiles.clear(), missiles.clear(), roar.m_caught.clear();
            for (uint32_t x; words.line >> std::hex >> x;) {
                Missile& one = *missiles.emplace_back(std::make_unique<Missile>());
                one.entity.on = true, one.entity.waits_for_group = false;
                const Vector3 at{std::bit_cast<float>(x), words.real(), 0};
                one.moves.entity = one.animation.entity = &one.entity;
                one.moves.m_velocity = words.place();
                one.moves.m_stands_still = words.next(), one.moves.m_bounces = words.next();
                one.entity.ways[size_t(Way::kMovement)] = &one.moves, one.entity.ways[size_t(Way::kAnimation)] = words.next() ? &one.animation : nullptr;
                one.entity.place.take_angles({0, words.real(), 0});
                one.entity.place.put_at(at), one.entity.was_placed = false;
                level.m_missiles.push_back(&one.moves);
            }
        } else if (what == "wind") {
            g_game->m_wind = words.next(), g_game->m_wind_for = words.real(), roar.m_seconds = words.real();
        } else if (what == "steps") {
            roars = words.next(), starts = words.next(), blown = words.next();
            at_play.m_seconds = words.real(), ai.m_combos.m_attack = &at_play, ai.m_combos.m_since_hit = words.real();
            const float delta = words.real();
            drawn.clear();
            for (uint32_t each; words.line >> std::hex >> each;) drawn.insert(drawn.begin(), int32_t(each));
            roar.step(delta);
        } else if (what == "begins") {
            roar.begins();
        } else if (what == "ends") {
            blown = words.next(), roar.ends();
        } else if (what == "stamps") {
            const uint32_t who = words.next();
            game_entities().m_player = who ? EntityHandle(&samus) : EntityHandle();
            samus.ways[size_t(Way::kMorphBallMovement)] = who & 2 ? &ball : nullptr, samus.ways[size_t(Way::kSamusMovement)] = who & 4 ? &moves : nullptr;
            ball.moves_as = BallWay(words.next()), spins = words.next(), moves.speed = words.place();
            ball.no_hold_seconds = 0, ball.holds_what_is_new = true;
            ai.m_shaking_jump.event_148();
            std::printf("stamped %d %x %d %x %x %x\n", int(ball.moves_as), bits(ball.no_hold_seconds), ball.holds_what_is_new, bits(moves.speed.x), bits(moves.speed.y), bits(moves.speed.z));
        }
        std::printf("wind %d %x %x caught %zu\n", g_game->m_wind, bits(g_game->m_wind_for), bits(roar.m_seconds), roar.m_caught.size());
        for (const CQueenRoarAttack::Caught& each : roar.m_caught) {
            size_t which = 0;
            while (which < missiles.size() && &missiles[which]->entity != each.m_missile.get()) ++which;
            std::printf("%zu %x %x %x %x %x\n", which, bits(each.m_velocity.x), bits(each.m_velocity.y), bits(each.m_velocity.z), bits(each.m_seconds), bits(each.m_slows));
        }
        for (const auto& each : missiles) {
            const Vector3 at = each->entity.place.place();
            std::printf("missile %x %x %x %d %d\n", bits(at.x), bits(at.y), bits(at.z), each->entity.was_placed, each->moves.m_stands_still);
        }
        std::puts("."), std::fflush(stdout);
    }
}
