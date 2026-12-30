// What is kept of the player while a Metroid drains her, on the requests of tests/world/held_player.py, which has the original's side. stdin: a command to a line; stdout: what was done, what is kept, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <new>
#include <sstream>
#include <string>

#include "crt/arm_float.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/held_player.h"
#include "game/world/input_component.h"
#include "game/world/level_shapes.h"
#include "game/world/life_component.h"
#include "game/world/player_info.h"
#include "game/world/samus_movement.h"

using namespace msr;
using namespace msr::game;

namespace {
Action action{1};

struct Samus : CSamusMovement {
    void stop(bool starts_action) override { std::printf("stops %d\n", starts_action); }
};
struct Life : CCharacterLifeComponent {
    HitResult hit(Hit&) override { return {}; }
};
uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }
}  // namespace

// One action plays, and its name says all of it.
bool msr::game::action_has(const CEntity&, const char*) { return false; }
bool msr::game::action_goes_on(const CEntity& entity, const StringId& name) {
    const CAnimationComponent* const its = animation_of(entity);
    return its && its->m_tree && action.name == name;
}
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) { return std::printf("plays %s %x %d\n", name, flags, frame) > 0; }
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    const StringId section("PLAYER"), key("PlayerHasBeenAbsorbedPreviously");

    const AnimationTreeFile no_file{StringId("none")};
    auto& tree = *new AnimationTree{no_file};
    CAnimatedNode played;
    played.m_runs = true, played.m_playing.m28 = &action, tree.m_animated = {&played};
    CAnimationComponent animation;
    CEntity walker, ball, holder;
    Samus moves;
    CMorphBallMovement rolls;
    CInputComponent input;
    Life life;
    CCollisionComponent colliders;
    moves.entity = &walker, input.entity = &walker, rolls.entity = &ball, colliders.entity = &ball;
    Collider wall;
    LevelShapes level;
    wall.m_shape = std::make_unique<BoxShape>(), wall.m8A = true, wall.m_layers = 1, level.m_space.add(wall);
    g_level_shapes = &level;
    for (const char* const name : {"Character", "CharacterAbsorbing"}) {
        auto& row = colliders.m_rows.emplace_back();
        row.m_name = StringId(name), row.m_collider = std::make_unique<Collider>();
        row.m_collider->m_name = row.m_name, row.m_collider->m_shape = std::make_unique<BoxShape>(), row.m_collider->m_part = &colliders;
    }
    Collider* const its[] = {colliders.m_rows[0].m_collider.get(), colliders.m_rows[1].m_collider.get()};
    const auto number = [&its](const Collider* one) { return !one ? 0 : one == its[0] ? 1 : 2; };
    const auto box = [](Collider& of, float left, float down, float right, float up) {
        auto& shape = static_cast<BoxShape&>(*of.m_shape);
        shape.m_least = {left, down}, shape.m_most = {right, up}, of.m_bounds_are_old = true, of.find_bounds();
    };

    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream words(line);
        std::string what, text;
        words >> what >> std::hex;
        const auto next = [&words] { uint32_t value = 0; return words >> value, value; };
        const auto real = [&next] { return std::bit_cast<float>(next()); };
        CPlayerInfo& kept = player_info();
        if (what == "player") {                  // 0: none, 1: on foot, 2: the ball; which parts she has, whether she stands, whether her animation has a tree, and what plays
            const uint32_t who = next(), parts = next();
            game_entities().m_player = who == 0 ? EntityHandle() : EntityHandle(who == 1 ? &walker : &ball);
            game_entities().m_second_player = &ball;
            ball.ways[size_t(Way::kMorphBallMovement)] = &rolls, ball.ways[size_t(Way::kCollision)] = &colliders;
            for (CEntity* const each : {&walker, &ball}) {
                each->ways[size_t(Way::kSamusMovement)] = parts & 1 ? &moves : nullptr, each->ways[size_t(Way::kLife)] = parts & 2 ? &life : nullptr;
                each->ways[size_t(Way::kAnimation)] = parts & 4 ? &animation : nullptr, each->ways[size_t(Way::kInput)] = parts & 8 ? &input : nullptr;
            }
            moves.on_ground = next(), animation.m_tree = next() ? &tree : nullptr;
            words >> text, action.name = StringId(text.c_str());
        } else if (what == "kept") {             // who holds her, and the rest that the game keeps of her
            kept.m_held_by = next() ? &holder : nullptr, kept.m_free_for = real(), kept.m_panics = next(), kept.m_drains_from = real(), kept.m_is_drained = next();
            g_game->m_game_time = real();
            g_game->m_board.set(section.hash(), key, bool(next()));
            input.ignore_all(false, false);
        } else if (what == "game") {             // the rest that a new level sets back
            g_game->m_waters = int32_t(next()), g_game->m_chest_is_under = next(), g_game->m_ears_are_under = next(), g_game->m_edges_hold = next(), g_game->m_metroids_after_her = int32_t(next());
            g_game->m_wind = next(), g_game->m_wind_for = real();
        } else if (what == "ball") {             // where it is, the box of each collider, the one that it has, and the wall
            const float x = real(), y = real();
            ball.place.put_at({x, y, 0});
            for (Collider* const each : its) {
                const float half = real();
                box(*each, -half, 0, half, half * 2);
            }
            rolls.m_usual = rolls.m_hittable = its[next()], rolls.m_waits_for_room = nullptr;
            const float left = real(), down = real(), right = real(), up = real();
            box(wall, left, down, right, up), level.m_space.sort();
        } else if (what == "room") {             // asked by the other side: whether there is room for a collider, and where
            Vector3 at = ball.place.place();
            const bool is_there = rolls.find_room(at, rolls.stopping, its[next()]->m_shape.get());
            std::printf("%d %x %x %x\n.\n", is_there, bits(at.x), bits(at.y), bits(at.z)), std::fflush(stdout);
            continue;
        } else if (what == "holder") {
            set_holder(next() ? &holder : nullptr);
        } else if (what == "hold") {
            hold_player(next());
        } else if (what == "free") {
            count_free_time(real());
        } else if (what == "wind") {             // how fast she or the ball is, how far she is carried, and whether the wind stops her
            CPlayerMovement& its_way = next() ? static_cast<CPlayerMovement&>(rolls) : moves;
            StepFrame frame;
            for (Vector3* const each : {&its_way.speed, &frame.carried}) each->x = real(), each->y = real(), each->z = real();
            const bool stops = next();
            its_way.blown_by_wind(frame, real(), stops);
            std::printf("blown");
            for (const Vector3& each : {its_way.speed, frame.carried}) std::printf(" %x %x %x", bits(each.x), bits(each.y), bits(each.z));
            std::puts("");
        } else if (what == "forget") {
            forget_kept_player();
        } else if (what == "find") {
            rolls.find_collider();
        }
        bool was = false;
        g_game->m_board.get(section.hash(), key, &was);
        std::printf("held %d %x %d %x %d put off %d was %d deaf %d\n", holds_player() != nullptr, bits(kept.m_free_for), kept.m_panics, bits(kept.m_drains_from), is_player_drained(), is_drain_put_off(), was, input.is_input_ignored());
        std::printf("game %d %d %d %d %d wind %d %x\n", g_game->m_waters, g_game->m_chest_is_under, g_game->m_ears_are_under, g_game->m_edges_hold, g_game->m_metroids_after_her, g_game->m_wind, bits(g_game->m_wind_for));
        const Vector3& at = ball.place.place();
        std::printf("ball %d %d %d at %x %x %x\n.\n", number(rolls.m_usual), number(rolls.m_hittable), number(rolls.m_waits_for_room), bits(at.x), bits(at.y), bits(at.z));
        std::fflush(stdout);
    }
}
