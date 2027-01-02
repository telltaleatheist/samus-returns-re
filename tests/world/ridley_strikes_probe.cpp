// What Ridley's attacks share, his landing, take-off, stomp and swipes, and what has him begin them, on the requests of tests/world/ridley_strikes.py, which has the original's side. stdin: a command to a line; stdout: what came of
// it, and a line with a dot.
#include <bit>
#include <cstdio>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>
#include <utility>

#include "crt/arm_float.h"
#include "crt/random.h"
#include "game/base/named_values.h"
#include "game/collision/collider.h"
#include "game/engine/game_object.h"
#include "game/engine/game_steps.h"
#include "game/lua/lua_api.h"
#include "game/lua/lua_state.h"
#include "game/lua/script_garbage.h"
#include "game/reflection/class_table.h"
#include "game/script/script_host.h"
#include "game/world/action_asked.h"
#include "game/world/action_tags.h"
#include "game/world/ai_states.h"
#include "game/world/animation_component.h"
#include "game/world/ball_movement.h"
#include "game/world/enemy_life.h"
#include "game/world/enemy_movement.h"
#include "game/world/entity.h"
#include "game/world/entity_lists.h"
#include "game/world/input_component.h"
#include "game/world/ridley_ai.h"
#include "game/world/samus_movement.h"
#include "game/world/script_component.h"

using namespace msr;
using namespace msr::game;

namespace {

uint32_t bits(float value) { return std::bit_cast<uint32_t>(value); }

struct Words {
    std::istringstream line;
    uint32_t next() { uint32_t value = 0; return line >> std::hex >> value, value; }
    float real() { return std::bit_cast<float>(next()); }
    std::string word() { std::string value; return line >> value, value; }
};

const char* const kHis[] = {"Flying", "Turn", "Ignore Attack", "Ridley Lock To Ground", "Ridley Preset Change", "Ridley Stage Cutscene Raw", "Ridley Tweak Preset Change Flying", "Ridley Tweak Preset Change Ground"};
CEntity *his = nullptr, *hers = nullptr;
uint32_t tags = 0, next_random = 0;
bool runs = false, spins = false;

struct Settings : CCharClassRidleyAIComponent {
    using CCharClassRidleyAIComponent::m_presets;
};
struct Ridley : CRidleyAIComponent {
    using CRidleyAIComponent::preset_changed;
};
struct Part : CRidleyAttackComponent {
    bool may_start(const StringId&, uint32_t) const override { return true; }
    bool start_attack(float seconds, const StringId& action, uint32_t flags, bool keeps, int32_t frame) override {
        if (!*action.c_str()) return false;
        std::printf("starts %s %d %u %x %d\n", action.c_str(), flags, uint32_t(frame), bits(seconds), keeps);
        return false;
    }
    void end_attack() override { std::puts("gives up"); }
};
struct Moves : CEnemyMovement {
    bool turn_round(bool only_after) override { return std::printf("turns %d\n", only_after), true; }
};

void say(const char* name, const CCharClassRidleyAttack& its) {
    std::printf("%s '%s' '%s' %d %d %d %d %d", name, its.m_name.c_str(), its.m_action.c_str(), int(its.m_flying), its.m_on_screen, its.m_after_pause, its.m_reaches_target, its.m_hears_actions);
    for (const float each : {its.m_on_screen_for, its.m_after_begin}) std::printf(" %x", bits(each));
    std::printf(" %x", its.m_target_is);
    for (const float each : {its.m_after_2C4, its.m_near_enough, its.m_after_2C8, its.m_after_2CC, its.m_electrified_for, its.m_after_fight_began}) std::printf(" %x", bits(each));
    std::printf(" %x", uint32_t(its.m_left_out));
    for (const float each : {its.m_most_height, its.m_least_distance, its.m_most_distance, its.m_after_hold, its.m_least_to_edge, its.m_target_least_to_edge}) std::printf(" %x", bits(each));
    if (const auto* const balls = dynamic_cast<const CCharClassRidleyFireBallsAttack*>(&its))
        std::printf(" %x %x %x %x %x", bits(balls->m_most_up), bits(balls->m_most_down), bits(balls->m_head_turned), uint32_t(balls->m_balls), bits(balls->m_speed));
    if (const auto* const sweep = dynamic_cast<const CCharClassRidleyFireSweepAttack*>(&its)) std::printf(" %x %x", uint32_t(sweep->m_least_sweeps), uint32_t(sweep->m_most_sweeps));
    if (const auto* const grab = dynamic_cast<const CCharClassRidleyGrabAttack*>(&its)) std::printf(" %x %x %x", bits(grab->m_stops_from_wall), bits(grab->m_goes_past), bits(grab->m_turns_past));
    std::puts("");
    for (int32_t i = 0; const auto* const each = dynamic_cast<const CAttackPreset_Default*>(its.preset(i)); ++i) {
        std::printf("  %d %d %d", each->m_enabled, each->m_looks_to_target, each->m_looks_away);
        for (const float one : {each->m_least_pause, each->m_most_pause, each->m_again_after, each->m_abuse_time, each->m_near, each->m_medium, each->m_far, each->m_abused_near, each->m_abused_medium, each->m_abused_far})
            std::printf(" %x", bits(one));
        std::printf(" %x %x %x\n", each->m_player_is, bits(each->m_at_end_for), bits(each->m_at_end_less_than));
    }
}

void read_values(Words& words, NamedValues& values) {
    for (const char* const each : {"Player On View Dir", "Check Player Not Invulnerable", "Check Player Invulnerable", "Check In Combat"})
        if (const std::string word = words.word(); word != "-") values.set(StringId(each), word != "0");
    for (const char* const each : {"Behavior Preset Min", "Behavior Preset Max", "Frame"})
        if (const std::string word = words.word(); word != "-") values.set(StringId(each), int32_t(std::stoul(word, nullptr, 16)));
    for (const char* const each : {"Probability", "Check Player Max Distance", "Check Player Min Distance", "Check Player Max Up Distance", "Check Player Min Up Distance", "Check NavPath Max Distance", "Check NavPath Min Distance", "Blend Time"})
        if (const std::string word = words.word(); word != "-") values.set(StringId(each), std::bit_cast<float>(uint32_t(std::stoul(word, nullptr, 16))));
    if (const std::string word = words.word(); word != "-") values.set(StringId("Action"), word != "0" ? "Action" : "");
    if (const std::string word = words.word(); word != "-") values.set(StringId("Action Fast"), word != "0" ? "ActionFast" : "");
}

struct State : CAIState {
    void happened(int16_t kind, NamedValues*) override { std::printf("his state hears of %d\n", kind); }
};

int hears(lua_State* L) { return std::printf("calls CurrentScenario.Hears '%s'\n", lua_tostring(L, 1)), 0; }
int told(lua_State* L) { return std::printf("tells %d\n", int(lua_tonumber(L, 2))), 0; }

}  // namespace

int32_t msr::crt::random() { return int32_t(next_random); }
void msr::crt::seed_random(uint32_t) {}
bool msr::game::action_has(const CEntity& entity, const char* tag) {
    if (&entity == hers) return std::string(tag) == "Run" ? runs : std::string(tag) == "Spin Jump" && spins;
    for (size_t i = 0; i < std::size(kHis); ++i)
        if (std::string(tag) == kHis[i]) return tags >> i & 1;
    return false;
}
const ActionCall::Span* msr::game::action_tag(const CEntity&, const char*) { return nullptr; }
bool msr::game::start_action(const CEntity&, const char* name, uint32_t flags, int32_t frame) { return std::printf("plays %s %d %d\n", name, flags, frame), true; }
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
    lua::g_state = lua::new_state();
    lua::open_libraries(lua::g_state);
    script::add_game_to_scripts(lua::g_state);
    lua_newtable(lua::g_state);
    lua_pushcfunction(lua::g_state, told);
    lua_setfield(lua::g_state, -2, "OnRidleyPresetChange");
    lua_pushcfunction(lua::g_state, hears);
    lua_setfield(lua::g_state, -2, "Hears");
    for (const char* const each : {"LaunchRidleyDrainedALeft", "LaunchRidleyDrainedARight", "LaunchRidleyDrainedBLeft", "LaunchRidleyDrainedBRight"}) {
        lua_pushstring(lua::g_state, each);
        lua_pushcclosure(lua::g_state, [](lua_State* L) { return std::printf("script CurrentScenario.%s\n", lua_tostring(L, lua_upvalueindex(1))), 0; }, 1);
        lua_setfield(lua::g_state, -2, each);
    }
    lua_setglobal(lua::g_state, "CurrentScenario");

    his = new CEntity, hers = new CEntity;
    his->on = hers->on = true, his->waits_for_group = hers->waits_for_group = false;
    Settings& settings = *new Settings;
    settings.m_presets = 3, settings.m_drained_first = 0.66f, settings.m_drained_second = 0.33f, settings.m_least_chase = settings.m_most_chase = 0;
    Ridley& ai = *new Ridley;
    ai.take_settings(&settings, false);
    ai.m_placeholder = false;
    auto& life = *new CEnemyLifeComponent;
    auto& moves = *new Moves;
    moves.take_settings(new CCharClassEnemyMovement, false);
    moves.has_states = true;
    auto& part = *new Part;
    for (CComponent* const each : std::initializer_list<CComponent*>{&ai, &life, &moves, &part}) each->entity = his;
    auto& script = *new CScriptComponent;
    script.entity = his;
    AIStateMachine states;
    State state;
    states.m_now = &state;
    auto& samus = *new CSamusMovement;
    auto& ball = *new CMorphBallMovement;
    auto& her_life = *new CEnemyLifeComponent;
    auto& input = *new CInputComponent;
    for (CComponent* const each : std::initializer_list<CComponent*>{&samus, &ball, &her_life, &input}) each->entity = hers;
    his->ways[size_t(Way::kLife)] = &life, his->ways[size_t(Way::kAI)] = &ai, his->ways[size_t(Way::kAIAttack)] = &part, his->ways[size_t(Way::kAnimation)] = new CAnimationComponent;
    for (const Way each : {Way::kMovement, Way::kEnemyMovement}) his->ways[size_t(each)] = &moves;
    hers->ways[size_t(Way::kAnimation)] = new CAnimationComponent, hers->ways[size_t(Way::kInput)] = &input;
    auto& usual = *new Collider;
    auto& flying = *new Collider;
    auto& ground = *new Collider;
    ai.m_usual = &usual, ai.m_flying = &flying;

    struct Row { const char* name; CRidleyAttack& attack; CCharClassRidleyAttack& its; };
    CCharClassRidleyAttack plain[5];
    CCharClassRidleyFireBallsAttack balls[2];
    CCharClassRidleyFireSweepAttack sweep;
    CCharClassRidleyGrabAttack grab;
    grab.m_hears_actions = false;
    Row rows[] = {{"grab", ai.m_grab, grab}, {"air", ai.m_fire_balls_air, balls[0]}, {"ground", ai.m_fire_ball_ground, balls[1]}, {"sweep", ai.m_fire_sweep, sweep}, {"landing", ai.m_landing, plain[0]}, {"takeoff", ai.m_take_off, plain[1]}, {"swipe", ai.m_swipe, plain[2]},
                  {"mega", ai.m_mega_swipe, plain[3]}, {"stomp", ai.m_stomp, plain[4]}};
    balls[0].m_flying = sweep.m_flying = CCharClassAttack::Flying::kOnly, balls[1].m_flying = CCharClassAttack::Flying::kNot;
    for (Row& each : rows) {
        each.its.m_on_screen = each.its.m_after_pause = false;
        each.its.m_name = StringId("NAMED"), each.its.m_action = StringId((std::string("attack") + each.name).c_str());
        each.attack.m_entity = his;
        each.attack.take_settings(&each.its);
    }
    const auto row = [&rows](const std::string& name) -> Row& {
        for (Row& each : rows)
            if (each.name == name) return each;
        std::abort();
    };
    for (std::string line; std::getline(std::cin, line);) {
        Words words{std::istringstream(line)};
        const std::string what = words.word();
        const auto done = [] { std::puts("."), std::fflush(stdout); };
        if (what == "settings") {
            Settings fresh;
            fresh.m_fire_balls_air_speed = 1300, fresh.m_fire_balls_ground_speed = 2100, fresh.m_grab_stops_from_wall = 777, fresh.m_grab_goes_past = 333;
            fresh.add_attacks();
            say("grab", fresh.m_grab), say("air", fresh.m_fire_balls_air), say("ground", fresh.m_fire_ball_ground), say("sweep", fresh.m_fire_sweep), say("landing", fresh.m_landing), say("takeoff", fresh.m_take_off), say("swipe", fresh.m_swipe), say("mega", fresh.m_mega_swipe), say("stomp", fresh.m_stomp);
            done();
            continue;
        }
        if (what == "numbers") {
            for (float* const each : {&settings.m_high_from, &settings.m_flies_at, &settings.m_least_flies_2, &settings.m_most_flies_2, &settings.m_least_walks_2, &settings.m_most_walks_2, &settings.m_least_flies_3,
                                      &settings.m_most_flies_3, &settings.m_least_walks_3, &settings.m_most_walks_3, &settings.m_walks_after_forced, &settings.m_forced_after, &settings.m_sweep_forced_from,
                                      &settings.m_stage_2_from, &settings.m_stage_3_from})
                *each = words.real();
            done();
            continue;
        }
        if (what == "stands") {
            const float x = words.real(), y = words.real();
            his->place.put_at({x, y, 0}), his->place.take_angles({0, words.real(), 0}), moves.look = {words.real(), 0, 0};
            const float x2 = words.real(), y2 = words.real();
            hers->place.put_at({x2, y2, 0});
            for (float* const each : {&ai.m_room.least.x, &ai.m_room.least.y, &ai.m_room.most.x, &ai.m_room.most.y}) *each = words.real();
            tags = words.next(), runs = words.next();
            game_entities().m_player = words.next() ? EntityHandle(hers) : EntityHandle();
            moves.state = CEnemyMovement::State(words.next());
            ai.m_preset = int32_t(words.next()), ai.m_wants = CEnemyMovement::State(words.next()), ai.m_moves_so_for = words.real(), ai.m_is_to_for = words.real(), ai.m_forced_up = words.next();
            ai.m_target_low_for = words.real(), ai.m_target_high_for = words.real(), ai.m_target_stands_for = words.real(), ai.m_has_swept = words.next();
            const uint32_t turned = words.next();
            ai.m810 = int32_t(turned), part.m_attacks = words.next();
            life.m_most = life.m_life = words.real(), life.m_state = words.next() ? CLifeComponent::State::kDead : CLifeComponent::State::kAlive;
            const uint32_t moves_as = words.next();
            samus.real_speed_length = words.real(), samus.in_air = ball.in_air = words.next(), spins = words.next(), samus.space_jumps = spins;
            hers->ways[size_t(Way::kMovement)] = moves_as ? &samus : nullptr, hers->ways[size_t(Way::kSamusMovement)] = moves_as == 1 ? &samus : nullptr;
            hers->ways[size_t(Way::kMorphBallMovement)] = words.next() ? &ball : nullptr;
            ball.kept_touch.m_collider = words.next() ? Handle<Collider>(&ground) : Handle<Collider>();
            ball.kept_touch.m_contact.m_normal = {0.5f, words.real(), 0};
            her_life.m_cannot_be_hurt = words.next(), her_life.m_only_reacts = false;
            ai.m_forced_attack = StringId(words.next() ? "NAMED" : ""), ai.m_stage_was_seen = words.next();
            moves.use_collider(words.next() ? &usual : &flying);
            hers->ways[size_t(Way::kLife)] = words.next() ? &her_life : nullptr;
            ai.m_fights = words.next();
            const uint32_t lines = words.next();
            const float end = words.real(), other_end = words.real();
            ai.m_path.clear();
            for (uint32_t i = 0; i <= lines; ++i) ai.m_path.add({i == 0 ? end : i == lines ? other_end : 1.0f, 0}, GroundPath::Of::kWall);
            input.ignore_all(false, false);
            ball.moves_as = BallWay(words.next()), ball.kept_touch.m_contact.m_normal.x = words.real();
            const float half = words.real();
            for (Collider* const each : {&usual, &flying}) each->m_bounds = {{0, 0}, {half, 10}}, each->m_bounds_are_old = false;
            ai.m_has_swept_fire = words.next(), ai.m_has_grabbed = words.next(), his->was_placed = false;
            done();
            continue;
        }
        if (what == "may") {
            const std::string name = words.word();
            const int32_t stage = int32_t(words.next());
            ai.m1A0 = words.next();
            Row& its = row(name);
            its.its.m_least_to_edge = words.real(), its.its.m_target_least_to_edge = words.real();
            ai.m_fire_balls_air.m_has_shot = ai.m_fire_ball_ground.m_has_shot = words.next(), ai.m_fire_sweep.m_far = words.real();
            life.m_most = words.real();
            const uint32_t drained = words.next();
            ai.m_was_drained[0] = drained & 1, ai.m_was_drained[1] = drained >> 1;
            AttackAsked asked;
            asked.m_own = his;
            std::printf("may %d\n", its.attack.may_be_chosen(asked, stage));
            life.m_most = life.m_life;
            if (name != "takeoff" && name != "swipe" && name != "mega") {
                float least = 0, most = 0;
                its.attack.distances(0, &least, &most);
                std::printf("distances %x %x\n", bits(least), bits(most));
            }
            done();
            continue;
        }
        if (what == "order") {
            const int32_t stage = int32_t(words.next());
            AttackAsked asked;                       // of nobody, so what goes first stays as it is
            for (std::string name; words.line >> name;) asked.m_may.append(&row(name).attack);
            ai.order_attacks(asked, stage, false);
            std::printf("order");
            for (const CAttack* const each : asked.m_may)
                for (const Row& one : rows)
                    if (&one.attack == each) std::printf(" %s", one.name);
            std::puts(asked.m_may.empty() ? " " : "");
            done();
            continue;
        }
        if (what == "begins" || what == "ends") {
            const std::string name = words.word();
            what == "begins" ? row(name).attack.begins() : row(name).attack.ends();
            if (name == "grab") std::printf("at %x placed %d grabbed %d\n", bits(his->place.place().y), his->was_placed, ai.m_has_grabbed);
        }
        else if (what == "is_down") row(words.word()).attack.event_148();
        else if (what == "comes_down") std::printf("could %d\n", ai.can_come_down(words.real()));
        else if (what == "steps") {
            const float delta = words.real();
            next_random = words.next();
            ai.step(delta);
        } else if (what == "stage") {
            next_random = words.next();
            ai.preset_changed();
        } else if (what == "event") {
            const uint32_t kind = words.next();
            next_random = words.next();
            NamedValues values;
            read_values(words, values);
            for (const char* const each : {"CallbackName", "AIState"})
                if (const std::string word = words.word(); word != "-") values.set(StringId(each), word == "''" ? "" : word.c_str());
            his->ways[size_t(Way::kScript)] = words.next() ? &script : nullptr, ai.m_states = words.next() ? &states : nullptr;
            ai.happened(int16_t(kind), &values);
            ai.m_states = nullptr;
        } else if (what == "action_ends") {
            const uint32_t kind = words.next();
            next_random = words.next();
            life.m_most = words.real();
            const uint32_t drained = words.next();
            ai.m_was_drained[0] = drained & 1, ai.m_was_drained[1] = drained >> 1;
            his->was_turned = false;
            NamedValues none;
            ai.happened(int16_t(kind), &none);
            life.m_most = life.m_life;
            std::printf("looks %x %d drained %d %d\n", bits(his->place.angles().y), his->was_turned, ai.m_was_drained[0], ai.m_was_drained[1]);
        } else if (what == "follows") {
            next_random = words.next();
            NamedValues values;
            read_values(words, values);
            std::printf("follows %d\n", ai.may_follow(values));
        }
        std::printf("wants %d for %x of %x forced %d low %x high %x stands %x not_down %x turned %d state %d usual %d deaf %d reacts %d\n", int(ai.m_wants), bits(ai.m_moves_so_for), bits(ai.m_is_to_for), ai.m_forced_up,
                    bits(ai.m_target_low_for), bits(ai.m_target_high_for), bits(ai.m_target_stands_for), bits(ai.m_not_down_for), ai.m810, int(moves.state), moves.collider() == &usual, input.is_input_ignored(), her_life.m_only_reacts);
        done();
    }
}
