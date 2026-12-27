// Our side of tests/world/death_scene.py. stdin: a death to a line; stdout: what came of it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "lauxlib.h"
#include "lua.h"

#include "crt/arm_float.h"
#include "game/camera/animated_camera.h"
#include "game/camera/boss_camera.h"
#include "game/camera/camera_component.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene_layers.h"
#include "game/lua/script_garbage.h"
#include "game/tunables/world_tunables.h"
#include "game/world/alpha_ai.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/death_scene.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity_lists.h"
#include "game/world/faction_component.h"
#include "game/world/level_shapes.h"
#include "game/world/projectile_movement.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"
#include "game/world/script_component.h"
#include "game/world/trigger_component.h"
#include "no_actions.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    Vector3 vector() {
        const float x = real(), y = real(), z = real();
        return {x, y, z};
    }
    std::string text() { std::string its; return line >> its, its; }
};

void say(const char* what, const Vector3& at) { std::printf("%s %x %x %x", what, bits(at.x), bits(at.y), bits(at.z)); }

struct Boxed : CircleShape {
    Bounds3 box(const Matrix&) override { return m_box; }
    Bounds3 m_box;
};
std::unique_ptr<Shape> boxed(const Bounds3& box) {
    auto its = std::make_unique<Boxed>();
    its->m_box = box, its->m_radius = 1;
    return its;
}

bool hangs = false, lands = false;
float drops = 0;
Touch landing;
template <class Kind> struct Hers : Kind {
    Hers() { this->m_usual = &its_own; }
    Collider* usual_collider() override { return &its_own; }
    Vector3 drop_from(const Vector3& from, float below, bool* touches, Touch* touch) override {
        say("drops", from), std::printf(" %x\n", bits(below));
        if (touches) *touches = lands;
        if (touch) *touch = landing;
        return {from.x, from.y - drops, from.z};
    }
    void stand_at(const Vector3& place) override { say("stands", place), std::puts(""); }
    Collider its_own;
};
struct Its : CEnemyMovement {
    Its() { m_usual = &round; }
    Collider* usual_collider() override { return &its_own; }
    void ask_for(const Vector3* way, const Vector3* look, const float* how_much) override { say("asks", *way), say("", *look), std::printf(" %x\n", bits(*how_much)); }
    Collider its_own, round;
};
struct Harms : CColliderTriggerComponent {
    bool touches(const StringId& collider, Vector3* at) override {
        if (!collider.empty() || at) std::puts("a trigger is asked otherwise");
        return holds_her;
    }
    bool holds_her = false;
};
struct Shot {
    CEntity entity;
    CMissileMovement moves;
    CFactionComponent faction;
};
struct Trap {
    CEntity entity;
    Harms part;
};
struct Other : CCameraCtrl {};

// All of one death.
struct Case {
    CEntity samus, ball, creature;
    Hers<CSamusMovement> samus_moves;
    Hers<CMorphBallMovement> ball_moves;
    Its moves;
    CAlphaAIComponent ai;
    CCharClassAlphaAIComponent settings;
    CScriptComponent script;
    CAnimationComponent plays;
    LevelShapes level;
    Collider ground, wall;
    std::vector<std::unique_ptr<Trap>> traps;
    std::vector<std::unique_ptr<Shot>> shots;
};

void put(CEntity& entity, CComponent& part, Way way) { part.entity = &entity, entity.ways[size_t(way)] = &part; }

}  // namespace

bool msr::game::action_has(const CEntity&, const char* tag) { return hangs && std::string_view(tag) == "Hang"; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    lua_State* const L = lua::g_state = luaL_newstate();
    lua_newtable(L);
    lua_pushcfunction(L, [](lua_State* L) {
        std::printf("the script is asked about %s\n", lua_tostring(L, 1));
        lua_getglobal(L, "names");
        return 1;
    });
    lua_setfield(L, -2, "GetCurrentScenarioSpawnGroupDNAScanLandmarks");
    lua_setglobal(L, "ADN");

    CEntity eye;
    CCameraComponent camera;
    CameraObject object;
    camera.m_camera = &object;
    eye.ways[size_t(Way::kCamera)] = &camera;
    game_entities().m_waiting.push_back(&eye);
    auto* const boss = new CBossCameraCtrl;
    auto* const file = new CAnimatedCameraCtrl;
    auto* const other = new Other;
    for (CCameraCtrl* const each : {static_cast<CCameraCtrl*>(boss), static_cast<CCameraCtrl*>(file), static_cast<CCameraCtrl*>(other)}) each->m_part = &camera;

    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        if (words.text() == "score") {
            DeathRange range;
            range.m_least.x = words.real(), range.m_most.x = words.real();
            DeathPlaces now, there;
            now.m_hers = words.vector(), now.m_its = words.vector(), there.m_hers = words.vector(), there.m_its = words.vector();
            std::printf("score %x\n.\n", bits(score_of(range, now, there)));
            std::fflush(stdout);
            continue;
        }
        auto made = std::make_unique<Case>();
        Case& now = *made;
        const auto level = std::make_unique<Scenario>(game_entities(), StringId("a"), StringId("b"));
        game_entities().m_scenario = level.get(), g_level_shapes = &now.level;
        const bool as_ball = words.next();
        hangs = words.next();
        put(now.samus, now.samus_moves, Way::kMovement), put(now.samus, now.samus_moves, Way::kPlayerMovement), put(now.samus, now.samus_moves, Way::kSamusMovement);
        put(now.ball, now.ball_moves, Way::kMovement), put(now.ball, now.ball_moves, Way::kPlayerMovement), put(now.ball, now.ball_moves, Way::kMorphBallMovement);
        put(now.samus, now.plays, Way::kAnimation);
        put(now.creature, now.moves, Way::kMovement), put(now.creature, now.moves, Way::kEnemyMovement), put(now.creature, now.ai, Way::kAI), put(now.creature, now.script, Way::kScript);
        now.script.m_name = String("AI_Alpha");
        CEntity& player = as_ball ? now.ball : now.samus;
        CPlayerMovement& hers = as_ball ? static_cast<CPlayerMovement&>(now.ball_moves) : now.samus_moves;
        game_entities().m_player = &player, game_entities().m_first_player = &now.samus, game_entities().m_second_player = &now.ball;
        player.on = words.next(), player.waits_for_group = false;
        hers.in_air = words.next();
        const uint32_t first = words.next();
        file->m_file = StringId(words.text().c_str());
        camera.m_at_play.clear();
        if (first) camera.m_at_play.append(first == 1 ? static_cast<CCameraCtrl*>(boss) : first == 2 ? static_cast<CCameraCtrl*>(file) : other);
        const Vector3 samus_at = words.vector(), ball_at = words.vector(), its_at = words.vector();
        now.samus.place.put_at(samus_at), now.ball.place.put_at(ball_at), now.creature.place.put_at(its_at);
        player.place.take_angles({0, words.real(), 0}), now.creature.place.take_angles({0, words.real(), 0});
        now.samus.mC0 = words.real(), now.ball.mC0 = words.real();
        const auto box = [&] {
            const Vector3 least = words.vector();
            return Bounds3{least, words.vector()};
        };
        now.samus_moves.its_own.m_shape = boxed(box()), now.ball_moves.its_own.m_shape = boxed(box()), now.moves.its_own.m_shape = boxed(box());
        auto& tuned = CTunableADNScannerUserComponent::s_tunable;
        tuned.min_travel_distance_x = words.real(), tuned.max_travel_distance_x = words.real();
        now.moves.look = words.vector();
        now.moves.stopping_too = uint16_t(words.next());
        const bool has_wall = words.next();
        const Vector2 wall_at{words.real(), words.real()};
        const auto circle = [](float radius) {
            auto its = std::make_unique<CircleShape>();
            its->m_radius = radius;
            return its;
        };
        now.moves.round.m_shape = circle(1);
        now.moves.round.m_place.rows[0][3] = its_at.x, now.moves.round.m_place.rows[1][3] = its_at.y;
        now.wall.m_shape = circle(1);
        now.wall.m_layers = now.moves.stopping_too, now.wall.m_in_tree = now.wall.m8A = true;
        now.wall.m_place.rows[0][3] = wall_at.x, now.wall.m_place.rows[1][3] = wall_at.y;
        if (has_wall) now.level.m_space.add(now.wall);
        now.level.m_space.sort();

        const uint32_t kind = words.next(), count = words.next();
        if (kind == 2) {
            auto floors = std::make_unique<PolygonsShape>();
            floors->m_polygons.append(Polygon{}), floors->m_polygons.append(Polygon{});
            Polygon& floor = floors->m_polygons[1];
            floor.m_closed = words.next();
            for (uint32_t i = 0; i < count; ++i) {
                const float x = words.real(), y = words.real();
                floor.m_corners.append({{x, y}, 1});
            }
            now.ground.m_shape = std::move(floors);
        } else {
            now.ground.m_shape = circle(1);
        }
        lands = words.next(), drops = words.real();
        landing = {};
        if (kind) landing.m_collider = Handle<Collider>(&now.ground);
        landing.m_edge = words.next(), landing.m_contact.m_at.x = words.real();
        hers.kept_touch = landing;
        for (uint32_t i = words.next(); i > 0; --i) {
            auto& trap = *now.traps.emplace_back(std::make_unique<Trap>());
            put(trap.entity, trap.part, Way::kTrigger);
            trap.part.m_harms = words.next(), trap.part.holds_her = words.next();
            level->m_triggers.push_back(&trap.entity);
        }
        for (uint32_t i = words.next(); i > 0; --i) {
            auto& shot = *now.shots.emplace_back(std::make_unique<Shot>());
            put(shot.entity, shot.moves, Way::kMovement), put(shot.entity, shot.faction, Way::kFaction);
            shot.faction.m_side = Side(words.next());
            level->m_inside.push_back(&shot.entity);
        }
        for (uint32_t i = words.next(); i > 0; --i) {
            const std::string name = words.text();
            level->m_points.push_back({StringId(name.c_str()), words.vector(), {0, 0, 0}});
        }
        const std::string group = words.text();
        lua_newtable(L);
        for (uint32_t i = words.next(); i > 0; --i) lua_pushboolean(L, 1), lua_setfield(L, -2, words.text().c_str());
        std::printf("order");                    // in which the script's table gives them, for the original
        for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) std::printf(" %s", lua_tostring(L, -2));
        std::puts("");
        lua_setglobal(L, "names");
        now.settings.set_defaults();
        now.settings.m_camera_from = int32_t(words.next()), now.settings.m_camera_comes_for = words.real(), now.settings.m_camera_goes_for = words.real();
        now.settings.m_death_camera = StringId("far"), now.settings.m_death_close_camera = StringId("close");
        now.settings.name_death_cameras();
        now.ai.take_settings(&now.settings, false), now.ai.entity = &now.creature;
        now.plays.mA8 = 5;

        DeathPlaces places;
        DeathFit fit;
        if (find_places(now.samus, now.creature, group == "-" ? "" : group.c_str(), places, fit)) {
            const DeathCameras::Camera* const which = next_death_camera(now.creature, places);
            const float angle = player.place.angles().y;
            show_death(now.samus, now.creature, places, fit);
            if (which) {
                std::printf("plays %s", which->m_file.c_str());
                for (const auto& [name, held] : death_camera_options(now.creature, *which).values) {
                    std::printf(" %s ", name.c_str());
                    if (const auto* const text = std::get_if<std::string>(&held)) std::printf("'%s'", text->c_str());
                    else if (const auto* const number = std::get_if<float>(&held)) std::printf("%x", bits(*number));
                    else if (const auto* const whole = std::get_if<int32_t>(&held)) std::printf("%d", *whole);
                    else std::printf("%s", std::get<bool>(held) ? "yes" : "no");
                }
                std::puts("");
            }
            std::printf("places %d %d %d", places.m_from_afar, places.m_she_stays, places.m_turns), say("", places.m_hers), say("", places.m_its);
            std::printf("\nfit %x", fit.m_problems), say("", fit.m_apart), std::printf(" %x\n", bits(fit.m_side));
            say("it is at", now.creature.place.place());
            std::printf(" turned %.3f, she %.3f, forgot %d%s\n", double(now.creature.place.angles().y), double(player.place.angles().y), now.plays.mA8 == 0, angle == player.place.angles().y ? "" : ", turns");
        }
        std::puts(".");
        std::fflush(stdout);
        level->m_triggers.clear(), level->m_inside.clear();
        game_entities().m_player = nullptr, game_entities().m_first_player = nullptr, game_entities().m_second_player = nullptr;
        game_entities().m_scenario = nullptr, g_level_shapes = nullptr;
        made.release();                              // nothing here is owned as in play
    }
    std::fflush(stdout);
    std::_Exit(0);
}
