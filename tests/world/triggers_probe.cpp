// Three triggers, a level and its players, on the requests of tests/world/triggers.py, which has the original's side. stdin: a command to a line; stdout: what happened, then all
// that is kept, and a line with a dot.
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <sstream>
#include <string>
#include <string_view>

#include "crt/arm_float.h"
#include "effects_noted.h"
#include "game/base/memory_stream.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/lua/lua_api.h"
#include "game/lua/script_garbage.h"
#include "game/script/arguments.h"
#include "game/script/script_host.h"
#include "game/tunables/world_tunables.h"
#include "game/world/actor_class.h"
#include "game/world/actor_class_parts.h"
#include "game/world/animation_component.h"
#include "game/world/area_components.h"
#include "game/world/ball_movement.h"
#include "game/world/collision_component.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/level_loading.h"
#include "game/world/inventory_component.h"
#include "game/world/player_in_water.h"
#include "game/world/player_movement.h"
#include "game/world/samus_movement.h"
#include "game/world/scenario.h"
#include "game/world/script_component.h"
#define private public
#include "game/world/sub_areas.h"
#undef private
#include "game/world/trigger_component.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(crt::canonical(value)); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string text() { std::string its; return line >> its, its; }
};

using Trigger = CColliderTriggerComponent;
struct Open : Trigger {
    using Trigger::touches;
};

// One of the three kinds, that says what happens to it.
template <class Of> struct Told : Of {
    using Condition = Trigger::Condition;
    using Of::entity;
    ~Told() override = default;
    void comes_in(CEntity& who, const Vector3& at) override { say("in", who, &at), Of::comes_in(who, at); }
    void goes_out(CEntity& who, const Vector3* at) override { say("out", who, at), Of::goes_out(who, at); }
    void stays(CEntity& who) override { say("stays", who, nullptr), Of::stays(who); }
    void is_left_empty(CEntity& by) override { say("empty", by, nullptr), Of::is_left_empty(by); }
    void act(Condition& by, CEntity& on) override { std::printf("%s acts %s %s\n", entity->name.c_str(), by.m_name.c_str(), on.name.c_str()); }

 private:
    void say(const char* what, const CEntity& who, const Vector3* at) const {
        std::printf("%s %s %s", entity->name.c_str(), what, who.name.c_str());
        at ? std::printf(" %x %x %x\n", bits(at->x), bits(at->y), bits(at->z)) : std::printf("\n");
    }
};

// A function of a script: its name, then what it is given, after its entity for a trigger's own.
int say_call(lua_State* L) {
    std::printf("script %s", lua_tostring(L, lua_upvalueindex(1)));
    const bool own = std::string_view(lua_tostring(L, lua_upvalueindex(1))).starts_with("Own.");
    if (own) std::printf(" of %s", static_cast<const CEntity*>(script::check_object(L, 1))->name.c_str());
    for (int i = 1 + own; i <= lua_gettop(L); ++i)
        if (const char* const text = lua_tostring(L, i)) std::printf(" '%s'", text);
        else if (lua_isboolean(L, i)) std::printf(" %d", lua_toboolean(L, i));
        else if (const auto* const v = static_cast<const Vector3*>(lua_touserdata(L, i))) std::printf(" %x %x %x", bits(v->x), bits(v->y), bits(v->z));
    std::puts("");
    return 0;
}

void add_script(const char* table) {
    lua_State* const L = lua::g_state;
    lua_newtable(L);
    for (const char* const each : {"On", "OnEnable", "OnDisable", "OnA", "OnB", "OnEnter", "OnExit", "OnStay"}) {
        lua_pushfstring(L, "%s.%s", table, each);
        lua_pushcclosure(L, say_call, 1);
        lua_setfield(L, -2, each);
    }
    lua_setglobal(L, table);
}

// The part with an entity's script. 0: it has none; 1: one without a name; 2: "Own", which lacks "OnAllExit"; 3: one of which nothing is there.
struct Script : CScriptComponent {
    explicit Script(CEntity& of) { entity = &of, have(1); }
    void have(uint32_t which) {
        entity->ways[size_t(Way::kScript)] = which ? this : nullptr;
        m_name.set(which == 2 ? "Own" : which == 3 ? "Gone" : "");
        m_missing.clear();
    }
};

std::unique_ptr<Shape> shape_of(Words& given) {
    const uint32_t kind = given.next();
    float n[4];
    for (float& each : n) each = given.real();
    if (kind == 1) {
        auto box = std::make_unique<BoxShape>();
        box->m_least = {n[0], n[1]}, box->m_most = {n[2], n[3]};
        return box;
    }
    auto capsule = std::make_unique<CapsuleShape>();
    capsule->m_middle = {n[0], n[1]}, capsule->m_half_length = n[2], capsule->m_radius = n[3];
    return capsule;
}

struct Player {
    Player(const char* name, CPlayerMovement& by) : moves(by) {
        entity.name = StringId(name);
        for (const Way way : {Way::kMovement, Way::kPlayerMovement}) entity.ways[size_t(way)] = &moves;
        moves.entity = &entity, plays.entity = &entity;
        kind.name = entity.name, entity.actor_class = &kind;
        colliders.entity = &entity;
        for (const char* const each : {"Feet", "none", "none"}) {
            ColliderRow& row = colliders.m_rows.emplace_back();
            row.m_name = StringId(each), row.m_placed_at = ~0u, row.m_collider = std::make_unique<Collider>();
        }
        if (moves.get_class() == &CMorphBallMovement::s_class) entity.ways[size_t(Way::kAnimation)] = &plays;
    }
    ~Player() {
        entity.ways.fill(nullptr);
        entity.parts.resize(0);
        entity.actor_class = nullptr;
    }
    void take(Collider& to, Words& given) {
        to.m_place.rows[0][3] = given.real(), to.m_place.rows[1][3] = given.real();
        to.m_shape = shape_of(given), to.m_bounds_are_old = true;
    }
    CEntity entity;
    CPlayerMovement& moves;
    CAnimationComponent plays;                           // nothing
    CCharClass kind;
    Script script{entity};
    Collider body;
    CCollisionComponent colliders;
    CInventoryComponent bag;
};

struct Level {
    static Trigger* make_trigger(uint32_t kind) {
        if (kind == 1) return new Told<CAreaSoundComponent>;
        if (kind == 2) return new Told<CAreaMusicComponent>;
        return new Told<Trigger>;
    }
    explicit Level(Words& kinds) : scenario(game_entities(), StringId("level"), StringId("scenario")) {
        for (int i = 0; i < 3; ++i) {
            CEntity& entity = *(places[i] = std::make_unique<CEntity>());
            entity.name = StringId(("Trigger" + std::to_string(i)).c_str()), entity.on = true, entity.listed_by = &scenario;
            triggers[i] = make_trigger(kinds.next());
            has_areas |= triggers[i]->get_class() != &Trigger::s_class;
            triggers[i]->entity = &entity, entity.ways[size_t(Way::kTrigger)] = triggers[i];
            entity.parts.append(triggers[i]);
            scripts[i] = std::make_unique<Script>(entity);
        }
        for (int i = 0; i < 2; ++i) players[i] = make(i);
        link();
    }
    static std::unique_ptr<Player> make(uint32_t i) {
        static CSamusMovement samus;
        static CMorphBallMovement ball;
        CPlayerMovement& by = i ? static_cast<CPlayerMovement&>(ball) : samus;
        by.m_usual = nullptr, by.origin = by.real_speed = {0, 0, 0};
        if (!i) samus.m_moves_as = MovesAs::kUsual;
        return std::make_unique<Player>(i ? "Morph" : "Samus", by);
    }
    ~Level() {
        for (auto& each : triggers) each->m_inside.clear();
        game_entities().m_player = {}, game_entities().m_first_player = {}, game_entities().m_second_player = {};
        for (auto& each : places) each->group = nullptr;
    }
    void link() {
        game_entities().m_first_player = EntityHandle(&players[0]->entity), game_entities().m_second_player = EntityHandle(&players[1]->entity);
    }
    void obey(const std::string& what, Words& given) {
        if (what == "shape") {
            LevelShape one{StringId(given.text().c_str()), nullptr};
            one.shape = shape_of(given);
            scenario.m_shapes.push_front(std::move(one));
        } else if (what == "plays") {
            const uint32_t who = given.next();
            game_entities().m_player = EntityHandle(who ? &players[who - 1]->entity : nullptr);
        } else if (what == "body" || what == "feet") {
            const uint32_t who = given.next(), has = given.next();
            Player& its = *players[who];
            its.take(what == "body" ? its.body : *its.colliders.m_rows[0].m_collider, given);
            if (what == "body") its.moves.m_usual = has ? &its.body : nullptr;
            else its.entity.ways[size_t(Way::kCollision)] = has ? &its.colliders : nullptr;
        } else if (what == "chest" || what == "ears") {
            Player& its = *players[given.next()];
            ColliderRow& row = its.colliders.m_rows[what == "chest" ? 1 : 2];
            row.m_name = StringId(!given.next() ? "none" : what == "chest" ? "Chest Collider" : "Listener");
            its.take(*row.m_collider, given);
        } else if (what == "suit") {
            Player& its = *players[given.next()];
            its.entity.ways[size_t(Way::kInventory)] = given.next() ? &its.bag : nullptr;
            its.bag.set(StringId("ITEM_GRAVITY_SUIT"), given.real());
        } else if (what == "speed") {
            Player& its = *players[given.next()];
            its.moves.real_speed.y = given.real(), its.entity.drift_factor = given.real();
        } else if (what == "crossing") {
            g_sub_areas->m_crossing = given.next() ? SubAreas::Crossing(1) : SubAreas::Crossing::kNone;
        } else if (what == "gone") {
            const uint32_t who = given.next();
            const bool played = game_entities().m_player.get() == &players[who]->entity;
            players[who] = nullptr;
            players[who] = make(who);
            link();
            if (played) game_entities().m_player = {};
        } else if (what == "over") {
            const uint32_t who = given.next();
            CEntity &to = players[who]->entity, &from = players[1 - who]->entity;
            game_entities().m_player = EntityHandle(&to);
            for (const CEntity* const each : from.triggers_in) std::printf("%s over\n", each->name.c_str());
            hand_over_triggers(from, to);
        } else if (what == "leaves" || what == "comes") {
            players[given.next()]->entity.enter(what == "comes" ? &scenario : nullptr);
        } else if (what == "goes") {
            Player& its = *players[given.next()];
            const auto three = [&given] { const float x = given.real(), y = given.real(); return Vector3{x, y, given.real()}; };
            its.moves.origin = three(), its.entity.place.put_at(three()), its.entity.mCC = three(), its.entity.mD8 = given.real();
        } else if (what == "hangs") {
            const uint32_t how = given.next();
            static_cast<CSamusMovement&>(players[0]->moves).m_grapple.m_as = how & 1 ? GrapplesAs::kHangs : GrapplesAs::kNone;
            players[0]->entity.ways[size_t(Way::kAnimation)] = how & 2 ? &players[0]->plays : nullptr;
        } else if (what == "scripted") {
            const uint32_t who = given.next(), has = given.next();
            (who < 2 ? players[who]->script : *scripts[who - 2]).have(has);
        } else if (what == "time") {
            g_game->m_game_time = given.real();
        } else if (what == "sounds") {
            CTunableTriggerComponent& its = CTunableTriggerComponent::s_tunable;
            its.water_reverb = int32_t(given.next()), its.water_low_pass_filter = int32_t(given.next());
            its.lava_reverb = int32_t(given.next()), its.lava_low_pass_filter = int32_t(given.next());
        } else {
            const uint32_t i = given.next();
            CEntity& entity = *places[i];
            Trigger& its = *triggers[i];
            if (what == "area") {
                std::string names[3];
                float numbers[4];
                for (std::string& each : names) each = given.text(), each = each == "-" ? "" : each;
                for (float& each : numbers) each = given.real();
                if (auto* const sound = dynamic_cast<CAreaSoundComponent*>(&its)) {
                    sound->m_volume = numbers[0], sound->m_pitch = numbers[1], sound->m_fade_in = numbers[2], sound->m_fade_out = numbers[3];
                    sound->m_loop_sound = StringId(names[0].c_str()), sound->m_enter_sound = StringId(names[1].c_str()), sound->m_exit_sound = StringId(names[2].c_str());
                } else if (auto* const music = dynamic_cast<CAreaMusicComponent*>(&its)) {
                    music->m_preset.set(names[0].c_str());
                    music->m_enter_change = MusicChange(given.next()), music->m_exit_change = MusicChange(given.next());
                }
            } else if (what == "place") {
                const float x = given.real(), y = given.real();
                entity.place.put_at({x, y, given.real()});
            } else if (what == "state") {
                const uint32_t how = given.next();
                entity.on = how & 1, entity.waits_for_group = how & 2;
            } else if (what == "enter") entity.enter(given.next() ? &scenario : nullptr);
            else if (what == "params") {
                const bool box = given.next();
                MemoryStream stream;
                fill(stream, given.text());
                box ? its.set_trigger_params(stream) : its.set_scenario_params(stream);
            } else if (what == "call") {
                FunctionCall one;
                one.function = StringId(given.text().c_str()), one.m30 = given.next();
                fill(one.arguments, given.text());
                std::printf("answers %x\n", uint32_t(its.call(one)));
            } else if (what == "going") {
                entity.is_going = given.next();
            } else if (what == "turn") {
                call(its, given.next() ? "EnableTrigger" : "DisableTrigger");
            } else if (what == "begins") its.pre_begin_play();
            else if (what == "step") its.step(1.0f / 30);
            else if (what == "touches") {
                const std::string name = given.text();
                Vector3 at{7, 7, 7};
                const bool does = (its.*&Open::touches)(StringId(name == "-" ? "" : name.c_str()), &at);
                std::printf("answers %d %x %x %x\n", does, bits(at.x), bits(at.y), bits(at.z));
            }
        }
    }
    static void fill(MemoryStream& stream, std::string data) {
        for (; data.size() > 1; data.erase(0, 2)) {
            const auto byte = uint8_t(std::stoul(data.substr(0, 2), nullptr, 16));
            stream.write(&byte, 1);
        }
        stream.move_to(0);
    }
    static std::optional<Value> call(Trigger& its, const char* name) { return CTriggerComponent::s_class.function(StringId(name))->call(its, nullptr); }
    void show() {
        for (int i = 0; i < 3; ++i) {
            Trigger& t = *triggers[i];
            std::printf("trigger %d %d%d%d%d%d%d%d%d '%s' '%s' %x %x %d %x %d %x %x %x", i, t.is_enabled, t.m_enables_always, t.m_disables_always, t.m_for_everyone, t.m_is_water, t.m_slows,
                        t.m_is_kept, t.m_changes_sound, t.m_on_enable.c_str(), t.m_on_disable.c_str(), uint32_t(t.m_reverb), uint32_t(t.m_low_pass_filter),
                        int(std::get<bool>(*call(t, "IsPlayerInside"))), bits(t.interval), t.m_player_was_there, bits(t.m_player_place.x), bits(t.m_player_place.y), bits(t.m_player_place.z));
            std::printf(" '%s' in", t.m_player_inside.c_str());
            for (const auto& each : t.m_inside)
                std::printf(" %s %x %x %x", each.who ? each.who->name.c_str() : "nobody", bits(each.at.x), bits(each.at.y), bits(each.at.z));
            if (const Collider* const its = t.m_collider.get()) {
                std::printf(" shape %x layers %x", its->m_shape ? uint32_t(its->m_shape->kind()) : 0, its->m_layers);
                if (const auto* const box = dynamic_cast<const BoxShape*>(its->m_shape.get()))
                    std::printf(" %x %x %x %x", bits(box->m_least.x), bits(box->m_least.y), bits(box->m_most.x), bits(box->m_most.y));
            }
            std::printf(" harms %d %x was %d%d calls %d%d%d%d%d sounds %d\n", t.m_harms, t.m_harms_by, t.m_was_on, t.m_was_off, t.m_calls_entity_script, t.m_script_has[0], t.m_script_has[1], t.m_script_has[2], t.m_script_has[3], t.m_sounds_so);
            for (const auto& c : t.m_conditions) {
                const TriggeredAction& a = c->m_action;
                std::printf(" condition '%s' %x '%s' %d%d%d%d%d%d %x %x %d does", c->m_name.c_str(), uint32_t(c->m_when), c->m_who.c_str(), c->m_top, c->m_bottom, c->m_left, c->m_right,
                            c->m_on, c->m_each_time, bits(c->m_interval), bits(c->m_last), c->m_done);
                for (const String* const text : {&a.m_whose, &a.m_function, &a.m_camera, &a.m_level, &a.m_scenario, &a.m_start_point, &a.m_impact, &a.m_kind}) std::printf(" '%s'", text->c_str());
                std::printf(" %d%d%d%d%d%d%d%d%d%d %x %x %x %x %x\n", a.m_calls_another, a.m_m34, a.m_camera_at_once, a.m_kills, a.m_m91, a.m_no_impact, a.m_dies_by_action, a.m_keeps_speed, a.m_whatever, a.m_grows,
                            bits(a.m_damage), a.m_kinds, bits(a.m_first_damage), bits(a.m_grows_for), bits(a.m_since));
            }
        }
        std::printf("edges %d\n", g_game->m_edges_hold);
        std::printf("waters %x slowed %x under %d%d place %x %x sound %x %x\n", uint32_t(g_game->m_waters), uint32_t(g_game->m_slowed_by), g_game->m_chest_is_under, g_game->m_ears_are_under, players[0]->plays.m_place,
                    players[1]->plays.m_place, uint32_t(g_sound_there.m_reverb), uint32_t(g_sound_there.m_low_pass_filter));
        say_effects();
        std::vector<std::string> kept;
        NamedValues& values = g_game->m_board.section(section_of_level()).values;
        for (const StringId& each : values.names()) {
            bool value = false;
            if (values.get(each.hash(), &value)) kept.push_back(std::string(" ") + each.c_str() + "=" + (value ? "1" : "0"));
        }
        std::ranges::sort(kept);
        std::printf("kept");
        for (const std::string& each : kept) std::printf("%s", each.c_str());
        std::puts("");
        for (const auto& [sound, ends, fade_out] : g_area_sounds) {
            if (ends) std::printf("ends %s %x\n", sound.m_name.c_str(), bits(fade_out));
            else std::printf("begins %s %x %x %x %x %x %x %x %x %d\n", sound.m_name.c_str(), bits(sound.m_at.x), bits(sound.m_at.y), bits(sound.m_at.z), bits(sound.m_volume), bits(sound.m_near),
                             bits(sound.m_far), bits(sound.m_pitch), bits(sound.m_fade_in), sound.m_repeats);
        }
        g_area_sounds.clear();
        if (has_areas) {
            std::printf("music '%s' %x loops", g_area_music.m_preset.c_str(), uint32_t(g_area_music.m_change));
            for (const Trigger* const each : triggers)
                if (const auto* const its = dynamic_cast<const CAreaSoundComponent*>(each))
                    for (const AreaSound& loop : g_area_loops)
                        if (loop.m_handle == its->m_loop) std::printf(" %s", loop.m_name.c_str());
            std::puts("");
        }
        for (const auto& each : players) {
            std::printf("%s in", each->entity.name.c_str());
            for (const CEntity* const trigger : each->entity.triggers_in) std::printf(" %s", trigger->name.c_str());
            std::puts("");
        }
        std::printf("level");
        for (const EntityPointer& each : scenario.m_triggers) std::printf(" %s", each->name.c_str());
        std::puts("");
    }

    Scenario scenario;
    std::unique_ptr<CEntity> places[3];
    Trigger* triggers[3];
    bool has_areas = false;
    std::unique_ptr<Script> scripts[3];
    std::unique_ptr<Player> players[2];
};

}  // namespace

int main() {
    build_classes();
    crt::set_game_float_mode();
    g_game = static_cast<GameObject*>(std::calloc(1, sizeof(GameObject)));
    static SubAreas areas;
    g_sub_areas = &areas;
    lua::g_state = luaL_newstate();
    script::add_game_to_scripts(lua::g_state);
    add_script("X"), add_script("scenario"), add_script("Own");
    std::unique_ptr<Level> level;
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.text();
        if (what == "new") {
            level.reset();
            new (&g_game->m_board) Blackboard;
            level = std::make_unique<Level>(words);
            game_entities().m_scenario = &level->scenario;
            g_game->m_edges_hold = true, g_game->m_game_time = 0, g_game->m_waters = g_game->m_slowed_by = 0, g_game->m_chest_is_under = g_game->m_ears_are_under = false;
            g_sound_there = {}, g_area_music = {}, g_area_loops.clear(), g_area_sounds.clear();
            g_sub_areas->m_crossing = SubAreas::Crossing::kNone, noted.clear();
        } else {
            level->obey(what, words);
        }
        level->show();
        std::puts(".");
        std::fflush(stdout);
    }
    std::_Exit(0);
}
