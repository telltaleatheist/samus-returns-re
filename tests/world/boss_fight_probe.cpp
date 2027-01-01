// Our side of tests/world/boss_fight.py. stdin: a command to a line; stdout: what came of it, and a line with a dot.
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
#include "game/base/memory_stream.h"
#include "game/camera/animated_camera.h"
#include "game/camera/boss_camera.h"
#include "game/camera/camera_component.h"
#include "game/collision/collider.h"
#include "game/collision/shape.h"
#include "game/combat/damage_source.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/scene_layers.h"
#include "game/lua/script_garbage.h"
#include "game/script/script_host.h"
#include "game/world/action_tags.h"
#include "game/world/animation_component.h"
#include "game/world/alpha_ai.h"
#include "game/world/boss_checkpoints.h"
#include "game/world/door_life.h"
#include "game/world/enemy_movement.h"
#include "game/world/dna_taking.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/grab_component.h"
#include "game/world/husks.h"
#include "game/world/input_component.h"
#include "game/world/level_loading.h"
#include "game/world/level_shapes.h"
#include "game/world/actor_class.h"
#include "game/world/scenario.h"
#include "../audio/asked_music.h"
#include "game/world/spawn_group.h"
#include "game/world/spawn_point.h"
#include "sounds_noted.h"

using namespace msr;
using namespace msr::game;

namespace {

constexpr const char* kFound = "SG_Boss_Found";
constexpr const char* kDoors[] = {"Door001", "Door002", "Door003"};

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string text() { std::string its; return line >> its, its; }
};

uint32_t tags = 0;

struct Moves : CEnemyMovement {
    Moves() { m_usual = &its_own; }
    void put(float x) {
        auto shape = std::make_unique<CircleShape>();
        shape->m_middle = {x, 0}, shape->m_radius = 1;
        its_own.m_shape = std::move(shape);
    }
    Collider its_own;
};
struct Seen : CComponent {
    bool is_out_of_view() const override { return m_out; }
    bool m_out = false;
};
struct BossCamera : CBossCameraCtrl {                // what it does with the camera is `boss_camera`'s
    void begin(CameraObject&) override {}
    void end() override {}
    void came() override {}
    void went() override {}
};
struct FileCamera : CAnimatedCameraCtrl {
    void begin(CameraObject&) override {}
    void end() override {}
};
struct OtherCamera : CCameraCtrl {
    void begin(CameraObject&) override {}
    void end() override {}
};
struct Alpha : CAlphaAIComponent {
    void hurt(const Hit& hit) { was_hurt(hit); }
    bool next() { return next_preset(); }
    void ask(bool at_once) {
        MemoryStream given;
        const uint8_t its = at_once;
        given.write(&its, 1), given.move_to(0);
        set_camera(given);
    }
};

CCameraComponent* camera;
CCameraCtrl* other;

// The place of a fight is a circle about 0, and who isn't in it is far away.
void put(CEntity& who, Moves& moves, bool inside, const Vector3& at) {
    who.place.put_at(at);
    moves.put(inside ? 0.0f : 1000.0f);
}

}  // namespace

// In place of the game's, which would need the actions of a file.
bool msr::game::action_has(const CEntity&, const char* tag) {
    static const std::string kNames[] = {"Ignore Boss Camera", "Force Boss Camera", "Alpha Allow Missile Stagger", "Flying"};
    for (int i = 0; i < 4; ++i)
        if (kNames[i] == tag) return tags >> i & 1;
    return false;
}
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t) { return std::printf("starts %s %u\n", name, flags), true; }
bool msr::game::has_action(const CEntity&, const char*) { return false; }
bool msr::game::plays_action(const CEntity&, const char*) { return false; }
void msr::game::start_action_at_end(const CEntity&, const char*) {}
bool msr::game::names_action(NamedValues&, StringId*) { return false; }

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    new (&g_game->m_board) Blackboard;
    new (&g_game->m_volatile_board) Blackboard;
    new (&g_game->m_scenario) StringId("s010_area1");
    new (&g_game->m17F4) StringId, new (&g_game->m17F8) StringId;
    sound::MusicStates& music = music_that_is_asked();
    sound::MusicStatesLook::begin(music, sound::MusicState::kRelax);
    CCharClass kind;
    kind.name = StringId("gammaevolved");
    Husk& husk = g_husks.emplace_back();
    husk.map.set("s010_area1"), husk.place.set("SG_Boss"), husk.name.set("Husk");
    g_level_shapes = new LevelShapes;

    lua_State* const L = lua::g_state = luaL_newstate();
    lua_newtable(L);
    lua_pushcfunction(L, [](lua_State*) {
        camera->m_at_play.clear();
        camera->m_at_play.append(other);
        std::puts("the usual camera");
        return 0;
    });
    lua_setfield(L, -2, "ActivateDefaultCamera");
    lua_setglobal(L, "Scenario");

    CEntity player, eye, group;
    CCharClassComponent point_settings, group_settings;
    point_settings.name = StringId("SPAWNPOINT"), group_settings.name = StringId("SPAWNGROUP");
    auto* const place = new CEntity;                 // the spawn point
    auto* const point = new CSpawnPointComponent;
    point->settings = &point_settings;
    auto area = std::make_unique<CircleShape>();
    area->m_radius = 100;
    point->m_area = std::make_unique<Collider>();
    point->m_area->m_shape = std::move(area);
    place->name = StringId("some");
    place->add(std::unique_ptr<CComponent>(point));
    game_entities().add(place);
    game_entities().settle();
    auto* const of_group = new CSpawnGroupComponent;
    of_group->settings = &group_settings;
    group.name = StringId("SG_Boss");
    group.add(std::unique_ptr<CComponent>(of_group));
    CEntity plate;
    game_entities().m_idle.add(StringId("Plate"), &plate);

    CCameraComponent part;
    camera = &part;
    auto* const shows = new BossCamera;
    other = new OtherCamera;
    auto* const files = new FileCamera;
    files->m_name = StringId("ANIMATED"), files->m_rank = 1, files->m_part = &part, files->m_enabled = true;
    shows->m_name = StringId("BOSS"), shows->m_rank = 2;
    other->m_name = StringId("METROID"), other->m_rank = 1;
    for (CCameraCtrl* const each : {static_cast<CCameraCtrl*>(shows), other}) each->m_part = &part, each->m_enabled = true, part.m_controllers.append(each);
    CameraObject object;
    part.m_camera = &object;
    eye.ways[size_t(Way::kCamera)] = &part;
    game_entities().m_waiting.push_back(&eye);
    Scenario level(game_entities(), StringId("a"), StringId("b"));
    CLogicCamera& its_camera = level.m_cameras.emplace_back();
    its_camera.name = StringId("CAM"), its_camera.controller = StringId("BOSS");
    game_entities().m_scenario = &level;

    struct Door {
        CEntity entity;
        CDoorLifeComponent part;
    };
    struct Boss {
        CAnimationComponent animation;               // it only has one
        CEntity entity;
        CCharClassAlphaAIComponent settings;
        Alpha ai;
        CBossLifeComponent life;
        Moves moves, hers;
        CEnemyLifeComponent her_life;
        CInputComponent input;
        CCharClassComponent takes_settings;
        CADNScannerUserComponent takes;
        Seen seen;
        CGrabComponent holds;                        // nothing holds it
        Door doors[3];
    };
    std::unique_ptr<Boss> now;
    SoundsNoted sounds;
    const uint32_t kLevel = section_of_level(), kLife = StringId("LIFE").hash();
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            game_entities().m_player = {};
            shows->watch(nullptr);
            if (now)
                for (const Door& each : now->doors) game_entities().m_idle.remove(each.entity.name);
            now = std::make_unique<Boss>();
            now->settings.set_defaults(), now->settings.after_reading();
            now->ai.take_settings(&now->settings, false);
            now->entity.made_by = place->name;
            now->entity.actor_class = &kind;
            now->entity.on = false;                  // so that what all AIs do at a step isn't done
            now->life.m_life = now->life.m_most = 0;
            for (CComponent* const each : {static_cast<CComponent*>(&now->ai), static_cast<CComponent*>(&now->life), static_cast<CComponent*>(&now->moves), static_cast<CComponent*>(&now->seen)}) each->entity = &now->entity;
            now->entity.ways[size_t(Way::kAI)] = &now->ai, now->entity.ways[size_t(Way::kLife)] = &now->life, now->entity.ways[size_t(Way::kMovement)] = &now->moves;
            now->entity.ways[size_t(Way::kModelUpdater)] = &now->seen, now->entity.ways[size_t(Way::kAnimation)] = &now->animation;
            now->entity.ways[size_t(Way::kAudio)] = &sounds;
            now->holds.entity = &now->entity, now->entity.ways[size_t(Way::kGrab)] = &now->holds;
            now->takes_settings.name = StringId("ADNSCANNERUSER"), now->takes.settings = &now->takes_settings;
            now->takes.m_state = CADNScannerUserComponent::State::kIdle;
            player.parts.clear(), player.parts.append(&now->takes);
            now->hers.entity = &player, player.ways[size_t(Way::kMovement)] = &now->hers;
            now->her_life.entity = now->input.entity = &player, now->her_life.m_state = CLifeComponent::State::kNew, now->her_life.m_life = 99;
            player.ways[size_t(Way::kLife)] = &now->her_life, player.ways[size_t(Way::kInput)] = &now->input;
            boss_checkpoints() = BossCheckpoints();
            husk.m3C = false;
            for (int i = 0; i < 3; ++i) {
                Door& each = now->doors[i];
                each.entity.name = StringId(kDoors[i]);
                each.part.entity = &each.entity, each.entity.ways[size_t(Way::kLife)] = &each.part;
                each.part.m_steps_state = true;
                game_entities().m_idle.add(each.entity.name, &each.entity);
            }
            new (&g_game->m_board) Blackboard;
            new (&g_game->m_volatile_board) Blackboard;
            std::puts("."), std::fflush(stdout);
            continue;
        }
        Alpha& ai = now->ai;
        if (what == "around") {
            const bool target = words.next(), there = words.next(), own = words.next();
            now->seen.m_out = words.next();
            tags = words.next();
            now->life.m_state = CLifeComponent::State(words.next());
            now->life.mB0 = words.next();
            g_game->m_time_played = words.real();
            now->settings.m_recovers = words.real();
            now->settings.m_camera_in_view = words.next();
            point->m_group = words.next() ? EntityHandle(&group) : EntityHandle();
            const float x = words.real(), y = words.real();
            put(now->entity, now->moves, own, {x, y, words.real()});
            put(player, now->hers, there, {0, 0, 0});
            game_entities().m_player = target ? EntityHandle(&player) : EntityHandle();
        } else if (what == "takes") {
            now->takes.m_state = CADNScannerUserComponent::State(words.next());
        } else if (what == "sizes") {
            now->entity.mCC.x = words.real(), now->entity.mCC.y = words.real(), now->entity.mCC.z = words.real(), now->entity.mD8 = words.real();
            now->settings.m_fight_box.x = words.real(), now->settings.m_fight_box.y = words.real(), now->settings.m_fight_box.z = words.real();
            const Bounds3 box = now->settings.fight_box(now->entity);
            std::printf("box %x %x %x %x %x %x\n", bits(box.least.x), bits(box.least.y), bits(box.least.z), bits(box.most.x), bits(box.most.y), bits(box.most.z));
        } else if (what == "life") {
            now->life.m_life = words.real(), now->life.m_most = words.real();
        } else if (what == "doors") {
            for (Door& each : now->doors) each.part.m_state = CDoorLifeComponent::State(words.next()), each.part.m_wanted = CDoorLifeComponent::State::kNone;
        } else if (what == "renew") {
            ai.renew();
            ai.m_preset = 0;
            shows->watch(nullptr);
            shows->m_level_camera = {};
            part.m_at_play.clear(), part.m_at_play.append(other);
        } else if (what == "names") {
            ai.begin_play();
        } else if (what == "door") {
            const std::string name = words.text();
            words.next() ? ai.add_door_until_death(name.c_str()) : ai.add_door(name.c_str());
        } else if (what == "camera") {
            const std::string name = words.text();
            ai.add_camera(name == "-" ? "" : name.c_str());
        } else if (what == "board") {
            const uint32_t has = words.next();
            new (&g_game->m_board) Blackboard;
            new (&g_game->m_volatile_board) Blackboard;
            const float life = words.real(), time = words.real();
            if (has & 1) g_game->m_volatile_board.set(kLife, StringId("SG_Boss_Life"), life), g_game->m_volatile_board.set(kLife, StringId("SG_Boss_Time"), time);
            if (has & 2) g_game->m_board.set(kLevel, StringId(kFound), true);
        } else if (what == "step") {
            const float delta = words.real();
            crt::seed_random(words.next());
            ai.CBossAIComponent::step(delta);
            std::printf("draws %x\n", uint32_t(crt::random()));
        } else if (what == "cries") {
            now->settings.m_missile_sound_chance = words.real(), now->settings.m_missile_sound_pause = words.real();
            const uint32_t has = words.next();
            now->settings.m_missile_sound_1 = StringId(has & 1 ? "one.wav" : ""), now->settings.m_missile_sound_2 = StringId(has & 2 ? "two.wav" : "");
        } else if (what == "ask") {
            ai.ask(words.next());
        } else if (what == "away") {
            ai.put_away();
        } else if (what == "preset") {
            std::printf("next %d\n", ai.next());
        } else if (what == "her") {
            now->her_life.m_state = CLifeComponent::State(words.next()), now->her_life.m_life = words.real();
            now->her_life.m_cannot_be_hurt = words.next(), now->her_life.m_only_reacts = words.next();
            now->input.m_ignores_all = now->input.m_is_deaf = words.next(), now->input.m_deaf_seconds = 0;
        } else if (what == "file") {
            files->m_file = StringId(words.text().c_str());
            part.m_at_play.clear(), part.m_at_play.append(files);
        } else if (what == "died") {
            now->settings.m_death_stops_input = words.next(), now->settings.m_death_guards_player = words.next(), now->settings.m_death_impulse = words.real();
            Hit hit;
            hit.m_contact.m_says = words.next();
            hit.m_contact.m_toward.x = words.real(), hit.m_contact.m_toward.y = words.real();
            now->settings.m_leaves_turns_itself = words.next();
            game_entities().m_boss = EntityHandle(ai.entity);
            now->moves.speed = {0, 0, 0};
            ai.died(hit);
            std::printf("speed %x %x %x the boss %d\n", bits(now->moves.speed.x), bits(now->moves.speed.y), bits(now->moves.speed.z), game_entities().m_boss.get() != nullptr);
        } else if (what == "hurt") {
            Hit hit;
            hit.m_kinds = words.next();
            hit.m_contact.m_toward.x = words.real(), hit.m_contact.m_toward.y = words.real();
            now->moves.speed = {0, 0, 0};
            now->settings.m_stagger = 500;
            ai.hurt(hit);
            std::printf("speed %x %x %x\n", bits(now->moves.speed.x), bits(now->moves.speed.y), bits(now->moves.speed.z));
        }
        std::printf("music %s fights '%s' '%s'\n", sound::MusicStatesLook::asked(music).c_str(), g_game->m17F8.c_str(), g_game->m17F4.c_str());
        g_game->m17F4 = g_game->m17F8 = StringId();
        sound::MusicStatesLook::begin(music, sound::MusicState::kRelax);
        for (const Door& each : now->doors) std::printf("door %d %x %d\n", int(each.part.m_wanted), bits(each.part.m_unlocks_in), each.part.m_locks_after_her);
        std::printf("fights %d %x %d inside %d %x %x %x of %u\n", ai.m_fights, bits(ai.m_fights_for), ai.m_waits_for_door, ai.m_target_inside, bits(ai.m_target_inside_for), bits(ai.m_target_inside_ever), bits(ai.m_target_outside_for),
                    ai.m_doors.size());
        std::printf("names '%s' '%s' '%s' husk %d\n", ai.m_found.c_str(), ai.m_life_name.c_str(), ai.m_time_name.c_str(), husk.m3C);
        std::printf("camera %d %d %d\n", part.first() == shows, shows->m_level_camera.get() == &its_camera, shows->boss() == &now->entity);
        std::printf("her %d %d %d %x %d fought '%s' %d\n", now->her_life.m_cannot_be_hurt, now->her_life.m_only_reacts, now->input.m_ignores_all, bits(now->input.m_deaf_seconds), now->input.m_is_deaf,
                    boss_checkpoints().m_boss.c_str(), boss_checkpoints().m_is_dead);
        bool found = false;
        g_game->m_board.get(kLevel, StringId(kFound), &found);
        std::printf("life %x %d preset %d found %d kept", bits(now->life.m_life), int(now->life.m_state), ai.m_preset, found);
        for (const char* const name : {"SG_Boss_Life", "SG_Boss_Time"}) {
            float value = 0;
            g_game->m_volatile_board.get(kLife, StringId(name), &value) ? std::printf(" %x", bits(value)) : std::printf(" -");
        }
        std::printf("\ncries %x %x\n", bits(ai.m_cries_in), bits(ai.m_cry_pause));
        say_sounds();
        std::puts(".");
        std::fflush(stdout);
    }
    std::fflush(stdout);
    std::_Exit(0);   // what is made up here isn't owned as in play
}
