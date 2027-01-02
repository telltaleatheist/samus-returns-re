// The scene of a cutscene's take on the requests of tests/world/take_scene.py, which has the original's side. The source of the game is compiled into this program with the parts of an entity,
// the camera and the drawing stood in for by ones that say what they are told. stdin: a request to a line; stdout: what was called, what the take keeps, and a line with a dot.
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "crt/arm_float.h"
#include "crt/float_math.h"
#include "game/camera/animated_camera.h"
#include "game/camera/camera_component.h"
#include "game/engine/fades.h"
#include "game/engine/game_clock.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/graphics/animation_nodes.h"
#include "game/graphics/animation_tree.h"
#include "game/graphics/camera_animation.h"
#include "game/graphics/drawer.h"
#include "game/graphics/frame_drawing.h"
#include "game/graphics/held_model.h"
#include "game/graphics/scene.h"
#include "game/graphics/shared_effects.h"
#include "game/lua/script_garbage.h"
#include "game/math/angles.h"
#include "game/math/matrix.h"
#include "game/reflection/class_table.h"
#include "game/script/arguments.h"
#include "game/script/script_host.h"
#include "game/sound/game_sounds.h"
#include "game/world/action_tags.h"
#include "game/world/actor_actions.h"
#include "game/world/ai_navigation.h"
#include "game/world/animation_component.h"
#include "game/world/attack_component.h"
#include "game/world/attack_turns.h"
#include "game/world/audio_component.h"
#include "game/world/character_movement.h"
#include "game/world/cutscene.h"
#include "game/world/entity_lists.h"
#include "game/world/fx_component.h"
#include "game/world/input_component.h"
#include "game/world/model_component.h"
#include "game/world/placed_sound.h"
#include "game/world/player_change.h"
#include "game/world/player_movement.h"
#include "game/world/scenario.h"
#include "game/world/scenario_entities.h"
#include "game/world/sound_there.h"
#include "game/world/spawn_point.h"
#include "game/world/sub_areas.h"

extern "C" {
#include "lauxlib.h"
#include "lua.h"
}

namespace msr::game {
namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

std::map<const CEntity*, std::string> who;
const char* of(const CEntity* entity) { return who.at(entity).c_str(); }

struct ShimPart : CComponent {
    const char* id() const { return of(entity); }
    void turned_on() override { std::printf("%s %s on\n", kind, id()); }
    void turned_off() override { std::printf("%s %s off\n", kind, id()); }
    const char* kind = "part";
};
struct ShimTree { uint32_t m100 = 0x1F; };
struct ShimAction {
    enum : int32_t { kRepeats = 1 };
    int32_t m04 = 0;
    uint32_t frames = 0;
    StringId name;
};
struct ShimAnimation : ShimPart {
    bool play(const StringId& name, float seconds = -1.0f, uint32_t flags = 0, int32_t frame = 0) { return std::printf("play %s %s %x %x %d\n", id(), name.c_str(), bits(seconds), flags, frame), true; }
    void stop_all() { std::printf("stop all %s\n", id()); }
    void hold(bool holds) { std::printf("hold %s %d\n", id(), holds); }
    const ShimAction* action_in(const char*) const { return &action; }
    const ShimAction* find_action(const StringId&, const StringId& name, bool) const { return std::printf("finds %s %s\n", id(), name.c_str()), &action; }
    bool tag_number(const StringId&, const StringId&, float* value) const { return speed != 0 && (*value = speed, true); }
    float seconds_in(const char*) const { return seconds; }
    int32_t frame_in(const char*) const { return int32_t(double(seconds) * 30 + 0.01); }
    void set_time_in(const char*, float to, bool since_last = false) { std::printf("time %s %x %d\n", id(), bits(to), since_last), seconds = to; }
    const ShimAction* find_for_joint(const StringId& name, const StringId&) const { return asked = name, &action; }
    bool joint_in(float at, const ShimAction*, const StringId& joint, Matrix* out, bool with_models = true) const {
        std::printf("joint %s %x %s %s %d\n", id(), bits(at), asked.c_str(), joint.c_str(), with_models);
        return joint_is_there && (*out = its_joint, true);
    }
    void step(float delta) override { std::printf("animation %s %x\n", id(), bits(delta)); }
    ShimTree tree;
    ShimTree* m_tree = &tree;
    StringId m_default{"relax"};
    bool m_back = false;
    ShimAction action;
    float seconds = 0, speed = 0;
    mutable StringId asked;
    bool joint_is_there = true, has = true, relaxes = false;
    Matrix its_joint;
};
struct ShimFile {
    std::vector<int> m_material_animations;
    const CEntity* entity;
    void shim_materials_again() { std::printf("again %s\n", of(entity)); }
};
struct ShimDrawn {
    ShimFile file;
    ShimFile* model() { return &file; }
    void take_file_colors() { std::printf("colors %s\n", of(file.entity)); }
};
struct ShimObject {
    ShimDrawn* m_item;
    void set_can_be_unseen(bool can) { std::printf("unseen %s %d\n", of(m_item->file.entity), can); }
};
struct ShimHeld {
    ShimObject m_object;
    void step_at_once(float delta, bool all) { std::printf("at once %s %x %d\n", of(m_object.m_item->file.entity), bits(delta), all); }
};
struct ShimModel : ShimPart {
    void step(float delta) override { std::printf("model %s %x\n", id(), bits(delta)); }
    void set_visible(bool visible) override { std::printf("model %s %s\n", id(), visible ? "seen" : "unseen"); }
    bool m_visible = false;
    ShimHeld* m_held = nullptr;
};
struct ShimEffects : ShimPart {
    void enable_all(bool on, bool restarts) { std::printf("effects %s %d %d\n", id(), on, restarts); }
    void end_hurt() { std::printf("hurt ends %s\n", id()); }
    void end_struck() { std::printf("struck ends %s\n", id()); }
    void set_visible(bool visible) override { std::printf("effects %s %s\n", id(), visible ? "seen" : "unseen"); }
};
struct ShimMovement : ShimPart {
    ShimMovement() { kind = "movement"; }
    virtual void stop(bool starts_action) { std::printf("stops %s %d\n", id(), starts_action); }
    virtual void ask_for(const Vector3* way, const Vector3* look, const float* how_much) {
        std::printf("asks %s %x %x %x, %x %x %x, %x\n", id(), bits(way->x), bits(way->y), bits(way->z), bits(look->x), bits(look->y), bits(look->z), bits(*how_much));
    }
};
struct ShimCharacter : ShimMovement {
    void stand_at(const Vector3& place) { std::printf("stands %s %x %x %x\n", id(), bits(place.x), bits(place.y), bits(place.z)); }
};
struct ShimPlayerMovement : ShimPart {
    void input_begins() { std::printf("input begins %s\n", id()); }
    void input_ends() { std::printf("input ends %s\n", id()); }
};
struct ShimInput : ShimPart {
    void forget_all() { std::printf("forgets %s\n", id()); }
};
struct ShimAttack : ShimPart {
    void begins() { std::printf("attack begins %s\n", id()); }
    void ends() { std::printf("attack ends %s\n", id()); }
};
struct ShimNavigation : ShimPart {
    void order(const NavigationOrder& its, bool all) {
        const Vector3 look = its.look.value();
        std::printf("order %s %x %x %x kind %d %d\n", id(), bits(look.x), bits(look.y), bits(look.z), int(its.kind), all);
    }
};
struct ShimMaker : ShimPart { EntityHandle m_last; };
struct ShimAI : ShimPart { ShimAI() { kind = "AI"; } };

ShimAnimation* shim_animation_of(const CEntity& entity) { return static_cast<ShimAnimation*>(entity.way(Way::kAnimation)); }

// The only part that the entity itself knows of: it says what becomes of its entity.
struct Witness : ShimPart {
    Witness() { kind = "entity"; }
    void set_visible(bool visible) override {
        std::printf("entity %s %s\n", id(), visible ? "seen" : "unseen");
        if (auto* const model = static_cast<ShimModel*>(entity->way(Way::kModelUpdater))) model->m_visible = visible;
    }
    void placed(const Vector3& at) override { std::printf("put %s %x %x %x\n", id(), bits(at.x), bits(at.y), bits(at.z)); }
    void turned(const Vector3& angles) override { std::printf("faces %s %x %x %x\n", id(), bits(angles.x), bits(angles.y), bits(angles.z)); }
    void step(float delta) override {
        ShimAnimation* const its = shim_animation_of(*entity);
        std::printf("steps %s %x told %x\n", id(), bits(delta), its ? its->tree.m100 : 0);
        if (its) its->seconds = crt::canonical(its->seconds + delta);
    }
};

struct ShimController { virtual ~ShimController() = default; };
struct ShimSteers : ShimController {
    void stop() { std::puts("camera's file stops"); }
    void take_file(const script::Properties& options, const StringId& file) {
        std::vector<std::string> all;
        for (const auto& [name, held] : options.values) {
            char line[80];
            const bool* const truth = std::get_if<bool>(&held);
            std::snprintf(line, sizeof line, " %s=%x", name.c_str(), truth ? *truth : bits(std::get<float>(held)));
            all.emplace_back(line);
        }
        std::ranges::sort(all);
        std::printf("camera's file '%s'", file.c_str());
        for (const std::string& each : all) std::printf("%s", each.c_str());
        std::puts("");
    }
    struct { Vector3 position; } m_now;
    Vector3 m_target;
    float m_file_time = 0, m_since = 0;
} steers;
struct ShimCamera {
    ShimController* controller(const StringId&) const { return &steers; }
    void stop_shaking() { std::puts("camera's shaking stops"); }
    void play(ShimSteers&, bool at_once) { std::printf("camera plays %d\n", at_once); }
    void ease_all() { std::puts("camera eases"); }
    void look_again(bool at_once) { std::printf("camera looks again %d\n", at_once); }
    void step(float delta) { std::printf("camera steps %x\n", bits(delta)); }
    float m_nearest = 0, m_farthest = 0;
} camera;
ShimCamera* shim_camera(EntityLists&) { return &camera; }
struct ShimScene {
    bool on = false;
    bool own_light_is_on() const { return on; }
    void set_own_light(bool to) { on = to; }
} scene;
struct { ShimScene* m_scene = &scene; } drawing;
struct { float m_slanted_view = 0; bool m_in_cutscene = false; } drawer;
struct ShimShared { void end_all() { std::puts("shared effects end"); } } shared;
ShimShared& shim_shared() { return shared; }
struct ShimTurns { void choose() { std::puts("turns are chosen"); } } turns;
ShimTurns& shim_turns() { return turns; }

const float no_time = 0;
struct ShimLists : EntityLists {
    ShimLists() : EntityLists(no_time) {}
    CEntity* find(const StringId& name, uint8_t) const {
        std::printf("finds entity %s\n", name.c_str());
        const auto at = named.find(name.c_str());
        return at == named.end() ? nullptr : at->second;
    }
    std::map<std::string, CEntity*> named;
};
ShimLists& shim_lists() { static ShimLists* const its = new ShimLists; return *its; }
struct NotedSound : CPositionalSoundComponent {
    void step(float delta) override { std::printf("placed sound %x\n", bits(delta)); }
} sounds[2];

void shim_samus(GameObject&, bool place, bool forced, StandsUp how, const StringId& action, bool both) { std::printf("asks for Samus %d %d %d '%s' %d\n", place, forced, int(how), action.c_str(), both); }
void shim_ball(GameObject&, bool place, bool forced) { std::printf("asks for the ball %d %d\n", place, forced); }
bool shim_has(const CEntity& entity, const char* name) { return std::printf("has %s %s\n", of(&entity), name), shim_animation_of(entity)->has; }
bool shim_tag(const CEntity& entity, const char*) { return shim_animation_of(entity) && shim_animation_of(entity)->relaxes; }
void shim_sounds(const CEntity& entity, bool action, bool whole) { std::printf("sounds end %s %d %d\n", of(&entity), action, whole); }
void shim_materials_again(const CEntity& entity) { if (auto* const its = static_cast<ShimModel*>(entity.way(Way::kModelUpdater)); its && its->m_held) its->m_held->m_object.m_item->file.shim_materials_again(); }
void shim_thing(const StringId& name, bool on) { std::printf("thing %x %d\n", name.hash(), on); }
void shim_lock(const StringId&, bool locked) { std::printf("packs locked %d\n", locked); }
void shim_ear(const Vector3& at, const Vector3&) { std::printf("ear %x %x %x\n", bits(at.x), bits(at.y), bits(at.z)); }
void shim_look(const StringId&, bool again, bool at_once) { std::printf("look %d %d\n", again, at_once); }
StringId shim_look_of() { return StringId(""); }

}  // namespace
}  // namespace msr::game

#define Action ShimAction
#define CAnimationComponent ShimAnimation
#define CModelUpdaterComponent ShimModel
#define DrawnModel ShimDrawn
#define CFXComponent ShimEffects
#define CMovementComponent ShimMovement
#define CCharacterMovement ShimCharacter
#define CPlayerMovement ShimPlayerMovement
#define CInputComponent ShimInput
#define CAttackComponent ShimAttack
#define CAINavigationComponent ShimNavigation
#define CSpawnPointComponent ShimMaker
#define CCameraComponent ShimCamera
#define CAnimatedCameraCtrl ShimSteers
#define Scene ShimScene
#define animation_of shim_animation_of
#define game_camera shim_camera
#define game_entities shim_lists
#define g_frame_drawing (&drawing)
#define g_drawer (&drawer)
#define shared_effects shim_shared
#define attack_turns shim_turns
#define ask_for_samus shim_samus
#define ask_for_ball shim_ball
#define has_action shim_has
#define action_has shim_tag
#define stop_sounds_of shim_sounds
#define animate_materials_again shim_materials_again
#define turn_level_thing shim_thing
#define lock_take_packs shim_lock
#define place_sound_ear shim_ear
#define choose_look shim_look
#define look_of_sub_area shim_look_of
#include "../../src/game/world/take_scene.cpp"   // NOLINT
#undef Action
#undef game_entities

using namespace msr;
using namespace msr::game;

namespace {

std::vector<std::unique_ptr<CEntity>> others;
Take take;

int says(lua_State* L) { return std::printf("script %s\n", lua_tostring(L, lua_upvalueindex(1))), 0; }

template <class T> T* give(CEntity& entity, Way way) {
    auto* const part = new T;
    part->entity = &entity;
    entity.ways[size_t(way)] = part;
    return part;
}

struct Words {
    std::istringstream from;
    uint32_t operator()() { uint32_t value = 0; return from >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>((*this)()); }
    std::string text() { std::string its; return from >> its, its == "-" ? "" : its; }
};

// Of actors and of whom they stand for alike: what parts it has, and how they are.
CEntity* make(Words& next, const std::string& name) {
    auto* const entity = new CEntity;
    who[entity] = name;
    entity->name = StringId(next.text().c_str());
    entity->on = next();
    const uint32_t waits = next();                   // 2: and it is in the level
    entity->waits_for_group = waits;
    if (waits == 2) entity->group = shim_lists().m_scenario;
    auto witness = std::make_unique<Witness>();
    entity->ways[size_t(Way::kInterpolation)] = witness.get();
    entity->add(std::move(witness));
    if (next()) {
        auto* const its = give<ShimAnimation>(*entity, Way::kAnimation);
        its->action.frames = next(), its->action.m04 = int32_t(next()), its->action.name = StringId("walk");
        its->m_back = next(), its->speed = next.real();
        its->has = next(), its->joint_is_there = next(), its->relaxes = next();
        for (auto& row : its->its_joint.rows)
            for (float& each : row) each = next.real();
    }
    if (const uint32_t model = next()) {             // 1: without a model in the picture, 2: with one, 3: with one whose materials move
        auto* const its = give<ShimModel>(*entity, Way::kModelUpdater);
        its->m_visible = next();
        if (model > 1) {
            auto* const drawn = new ShimDrawn;
            drawn->file.entity = entity;
            if (model > 2) drawn->file.m_material_animations.push_back(0);
            its->m_held = new ShimHeld{{drawn}};
        }
    }
    if (next()) give<ShimEffects>(*entity, Way::kFX);
    const auto with = [&](auto* part) { part->is_enabled = next(); };
    if (next()) with(give<ShimAI>(*entity, Way::kAI));
    if (next()) with(give<ShimCharacter>(*entity, Way::kMovement));
    if (next()) with(give<ShimInput>(*entity, Way::kInput));
    if (next()) give<ShimPlayerMovement>(*entity, Way::kPlayerMovement);
    if (next()) give<ShimPart>(*entity, Way::kSamusMovement);
    if (next()) give<ShimAttack>(*entity, Way::kAttack);
    if (next()) give<ShimNavigation>(*entity, Way::kAINavigation);
    return entity;
}

void begin(Words& next) {
    ShimLists& lists = shim_lists();
    for (const auto& [each, name] : who) const_cast<CEntity*>(each)->group = nullptr;
    take = Take();
    others.clear(), who.clear(), lists.named.clear();
    lists.m_player = EntityHandle();
    Vector3 &from = steers.m_now.position, &to = steers.m_target;
    for (float* const each : {&camera.m_nearest, &camera.m_farthest, &from.x, &from.y, &from.z, &to.x, &to.y, &to.z}) *each = next.real();
    steers.m_file_time = steers.m_since = 0;
    drawer.m_slanted_view = next.real(), drawer.m_in_cutscene = false, scene.on = next();
    ScreenFade& fade = g_game->m_first_fade;
    fade.m_is_out = next(), fade.m_fade_in_waits = next(), fade.m_rectangle->m_is_fading = next();
    lists.m_scenario->m_placed_sounds.clear();
    for (uint32_t i = next(); i > 0; --i) lists.m_scenario->m_placed_sounds.push_back(&sounds[i - 1]);

    take.m_camera_file = StringId(next.text().c_str());
    for (uint32_t i = next(); i > 0; --i) take.m_turned_on.emplace_back(("thing" + std::to_string(i)).c_str());
    take.m_next = String(next.text().c_str()), take.m_start_script = String(next.text().c_str()), take.m_skip_script = String(next.text().c_str());
    take.m_can_be_skipped = next(), take.m_effects_begin_off = next(), take.m_has_file_colors = next(), take.m_keeps_slanted_view = next();
    for (float* const each : {&take.m_at.x, &take.m_at.y, &take.m_at.z, &take.m_leave_time, &take.m_enter_time, &take.m_enter_factor}) *each = next.real();
    take.m_main = int32_t(next());
    const uint32_t count = next(), player = next();
    for (uint32_t i = 0; i < count; ++i) {
        TakeActor& actor = take.m_actors.emplace_back();
        actor.m_name = StringId(next.text().c_str()), actor.m_is_made = next();
        const uint32_t found = next();               // 0: nobody, 1: it, 2: a point that made nobody
        actor.m_joint = StringId(next.text().c_str()), actor.m_after = StringId(next.text().c_str()), actor.m_action = StringId(next.text().c_str());
        actor.m_after_frame = int32_t(next()), actor.m_from = int32_t(next()), actor.m_until = int32_t(next()), actor.m_other_is_seen = next();
        actor.m_plays = std::make_shared<CastMember>(make(next, "a" + std::to_string(i)));
        CEntity* const other = others.emplace_back(make(next, "o" + std::to_string(i))).get();
        if (player == i) lists.m_player = EntityHandle(other);
        if (!found || actor.m_name.empty()) continue;
        CEntity* its = other;
        if (actor.m_is_made) {
            CEntity* const point = others.emplace_back(new CEntity).get();
            who[point] = "point";
            auto maker = std::make_unique<ShimMaker>();
            maker->settings = new CCharClassComponent;
            maker->settings->name = StringId("SPAWNPOINT");
            if (found == 1) maker->m_last = EntityHandle(other);
            point->add(std::move(maker));
            its = point;
        }
        lists.named[actor.m_name.c_str()] = its;
    }
}

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    g_game->m_first_fade.m_rectangle = static_cast<FadeRectangle*>(std::calloc(1, sizeof(FadeRectangle)));
    shim_lists().m_scenario = new Scenario(shim_lists(), StringId("level"), StringId("scenario"));
    lua_State* const L = lua::g_state = luaL_newstate();
    lua_newtable(L);
    for (const char* const each : {"starts", "skips"}) {
        lua_pushstring(L, (std::string("Scenario.") + each).c_str());
        lua_pushcclosure(L, says, 1);
        lua_setfield(L, -2, each);
    }
    lua_setglobal(L, "Scenario");
    for (std::string line; std::getline(std::cin, line);) {
        Words next{std::istringstream(line)};
        const std::string what = next.text();
        if (what == "new") begin(next);
        else if (what == "begin") take.begin();
        else if (what == "step") take.step(next.real());
        else if (what == "end") take.end();
        else if (what == "skip") take.skip();
        else if (what == "shows") {
            const std::string like = next.text();
            const bool seen = next();
            take.show_actor(String(like.c_str()), seen, next());
        }
        std::printf("take goes %d over %d whole %d at %x light %d slanted %x in %d fade %d camera %x %x file %x %x\n", take.m_is_under_way, take.m_is_over, take.m_went_to_its_end, bits(take.m_time), scene.on,
                    bits(drawer.m_slanted_view), drawer.m_in_cutscene, g_game->m_first_fade.m_fade_in_waits, bits(camera.m_nearest), bits(camera.m_farthest), bits(steers.m_file_time), bits(steers.m_since));
        for (const TakeActor& each : take.m_actors) {
            const CEntity* const other = each.m_stands_for.get();
            std::printf("actor %s for %s until %d over %d off %d %d steps %d\n", of(each.m_plays->m_entity), other ? of(other) : "-", each.m_until, each.m_is_over, each.m_ai_is_off, each.m_movement_is_off,
                        other ? int(other->steps_taken == 1) : 0);
            if (other) each.m_stands_for.get()->steps_taken = 7;
        }
        std::puts(".");
        std::fflush(stdout);
    }
}
